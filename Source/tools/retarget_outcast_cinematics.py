#!/usr/bin/env python3
"""Append verified Outcast cinematic motion to the existing JA humanoid GLA.

Requires Python 3 and NumPy. This is an offline asset builder, not runtime code.
It preserves all original frames, bone metadata, and compressed bone records.
The source animations come from xxT65xx/SanguineHipster's JOA v3 release;
see the generated provenance document for input hashes and attribution.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import hashlib
import io
import json
from pathlib import Path
import re
import struct
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ALGORITHM = "obp-jk2-global-joint-retarget-v1"
MARKER_TAG = b"OBPJK2V1"
GLA_PATH = "models/players/_humanoid/_humanoid.gla"
SIDECAR_PATH = "models/players/_humanoid/obp_cinematics.cfg"
LEGACY_GLA_PATH = "models/players/JK2anims/JK2anims.gla"
LEGACY_CFG_PATH = "models/players/JK2anims/animation.cfg"
HEADER_SIZE = 100
MAX_FRAME_COUNT = 65535
MAX_POSITION_ERROR = 0.125
MAX_ROTATION_ERROR = 0.01
EXTRA_TARGET_BONES = {"ltail", "rtail", "lhang_tag_bone"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def fnv1a32(data):
    value = 0x811c9dc5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xffffffff
    return value


@dataclass
class Bone:
    name: str
    parent: int
    base: np.ndarray
    inverse_base: np.ndarray


class Mdxa:
    def __init__(self, data):
        self.data = data
        require(len(data) >= HEADER_SIZE, "Truncated MDXA header")
        require(data[:4] == b"2LGA" and struct.unpack_from("<i", data, 4)[0] == 6,
                "Expected version 6 MDXA data")
        self.scale = struct.unpack_from("<f", data, 72)[0]
        (self.frame_count, self.frames_offset, self.bone_count, self.pool_offset,
         self.skeleton_offset, end) = struct.unpack_from("<6i", data, 76)
        require(0 < self.frame_count <= MAX_FRAME_COUNT and 0 < self.bone_count <= 256,
                "Invalid MDXA frame or bone count")
        frame_end = self.frames_offset + self.frame_count * self.bone_count * 3
        require(HEADER_SIZE + self.bone_count * 4 <= self.skeleton_offset < self.frames_offset
                and frame_end <= self.pool_offset <= end == len(data), "Invalid MDXA offsets")
        require((end - self.pool_offset) % 14 == 0, "Truncated compressed bone pool")
        self.pool = np.frombuffer(data, dtype="<u2", offset=self.pool_offset).reshape(-1, 7)
        packed_indices = np.frombuffer(data, dtype=np.uint8, offset=self.frames_offset,
                                      count=self.frame_count*self.bone_count*3)
        packed_indices = packed_indices.reshape(self.frame_count, self.bone_count, 3).astype(np.uint32)
        self.indices = (packed_indices[..., 0] | packed_indices[..., 1] << 8
                        | packed_indices[..., 2] << 16)
        require(int(self.indices.max()) < len(self.pool), "Bone pool index out of bounds")
        self.bones = []
        offsets = struct.unpack_from("<" + "i"*self.bone_count, data, HEADER_SIZE)
        for relative in offsets:
            offset = HEADER_SIZE + relative
            require(self.skeleton_offset <= offset and offset+172 <= self.frames_offset,
                    "Bone metadata outside skeleton prefix")
            name_data = data[offset:offset+64]
            require(b"\0" in name_data, "Unterminated bone name")
            name = name_data.split(b"\0", 1)[0].decode("ascii")
            parent = struct.unpack_from("<i", data, offset+68)[0]
            require(-1 <= parent < self.bone_count, "Invalid bone parent")
            children = struct.unpack_from("<i", data, offset+168)[0]
            require(0 <= children <= self.bone_count and offset+172+4*children <= self.frames_offset,
                    "Invalid bone children")
            base, inverse = np.eye(4), np.eye(4)
            base[:3] = np.array(struct.unpack_from("<12f", data, offset+72)).reshape(3, 4)
            inverse[:3] = np.array(struct.unpack_from("<12f", data, offset+120)).reshape(3, 4)
            require(np.isfinite(base).all() and np.isfinite(inverse).all(), "Nonfinite bind matrix")
            require(np.max(np.abs(base @ inverse - np.eye(4))) < 0.001,
                    "Invalid skeleton bind inverse")
            self.bones.append(Bone(name, parent, base, inverse))
        self.by_name = {bone.name: i for i, bone in enumerate(self.bones)}
        require(len(self.by_name) == self.bone_count, "Duplicate bone names")
        self.order = []
        visiting = set()

        def visit(index):
            if index in self.order:
                return
            require(index not in visiting, "Cyclic skeleton")
            visiting.add(index)
            parent = self.bones[index].parent
            if parent >= 0:
                visit(parent)
            visiting.remove(index)
            self.order.append(index)

        for index in range(self.bone_count):
            visit(index)
        require(sum(b.parent == -1 for b in self.bones) == 1, "Expected a single skeleton root")

    def local_matrices(self, first, last):
        return decode_records(self.pool[self.indices[first:last]])

    def global_matrices(self, first, last):
        return global_matrices(self.local_matrices(first, last), self)


def decode_records(records):
    """Same quaternion/translation representation as production MC_UnCompressQuat."""
    values = records.astype(np.float64)
    w, x, y, z = np.moveaxis(values[..., :4] / 16383.0 - 2.0, -1, 0)
    matrix = np.zeros((*records.shape[:-1], 4, 4), dtype=np.float64)
    matrix[..., 0, 0] = 1-2*y*y-2*z*z
    matrix[..., 0, 1] = 2*x*y-2*z*w
    matrix[..., 0, 2] = 2*x*z+2*y*w
    matrix[..., 1, 0] = 2*x*y+2*z*w
    matrix[..., 1, 1] = 1-2*x*x-2*z*z
    matrix[..., 1, 2] = 2*y*z-2*x*w
    matrix[..., 2, 0] = 2*x*z-2*y*w
    matrix[..., 2, 1] = 2*y*z+2*x*w
    matrix[..., 2, 2] = 1-2*x*x-2*y*y
    matrix[..., :3, 3] = values[..., 4:] / 64.0 - 512.0
    matrix[..., 3, 3] = 1
    return matrix


def encode_matrices(matrices):
    """Nearest representable unit quaternion; never wrap or clamp translations."""
    require(np.isfinite(matrices).all(), "Nonfinite retargeted transform")
    require(np.max(np.abs(matrices[..., 3, :] - [0, 0, 0, 1])) < 1e-9,
            "Nonaffine retargeted transform")
    shape = matrices.shape[:-2]
    raw = matrices[..., :3, :3].reshape(-1, 3, 3)
    u, singular, vh = np.linalg.svd(raw)
    require(np.max(np.abs(singular-1)) < 0.02, "Unsupported scaled or sheared animation")
    rotations = u @ vh
    require((np.linalg.det(rotations) > 0).all(), "Mirrored animation transform")
    quaternion = np.zeros((len(rotations), 4))
    trace = np.trace(rotations, axis1=1, axis2=2)
    choice = np.where(trace > 0, 0, 1+np.argmax(np.diagonal(rotations, axis1=1, axis2=2), axis=1))
    for axis in range(4):
        mask = choice == axis
        r = rotations[mask]
        if not len(r):
            continue
        q = np.zeros((len(r), 4))
        if axis == 0:
            s = 2*np.sqrt(1 + np.trace(r, axis1=1, axis2=2))
            q[:, 0] = s/4
            q[:, 1] = (r[:, 2, 1]-r[:, 1, 2])/s
            q[:, 2] = (r[:, 0, 2]-r[:, 2, 0])/s
            q[:, 3] = (r[:, 1, 0]-r[:, 0, 1])/s
        else:
            i, j, k = axis-1, axis % 3, (axis+1) % 3
            s = 2*np.sqrt(1+r[:, i, i]-r[:, j, j]-r[:, k, k])
            q[:, 0] = (r[:, k, j]-r[:, j, k])/s
            q[:, i+1] = s/4
            q[:, j+1] = (r[:, j, i]+r[:, i, j])/s
            q[:, k+1] = (r[:, k, i]+r[:, i, k])/s
        quaternion[mask] = q
    quaternion /= np.linalg.norm(quaternion, axis=1)[:, None]
    quaternion[quaternion[:, 0] < 0] *= -1
    encoded = np.empty((*shape, 7), dtype=np.float64)
    encoded[..., :4] = np.rint((quaternion.reshape(*shape, 4)+2)*16383)
    encoded[..., 4:] = np.rint((matrices[..., :3, 3]+512)*64)
    require((encoded >= 0).all() and (encoded <= 65535).all(),
            "Retargeted translation cannot be represented by MDXA; refusing to clamp")
    return encoded.astype("<u2"), float(np.max(np.abs(singular-1)))


def global_matrices(local, skeleton):
    result = np.empty_like(local)
    for index in skeleton.order:
        parent = skeleton.bones[index].parent
        result[:, index] = result[:, parent] @ local[:, index] if parent >= 0 else local[:, index]
    return result


def retarget(source, target, chunk_size=256):
    missing = set(target.by_name) - set(source.by_name)
    require(missing <= EXTRA_TARGET_BONES, "Unknown target-only bones: " + ", ".join(sorted(missing)))
    require(abs(source.scale-target.scale) < 1e-6, "Skeleton build scales differ")
    encoded = np.empty((source.frame_count, target.bone_count, 7), dtype="<u2")
    metrics = {"max_joint_position_error": 0.0, "max_joint_rotation_element_error": 0.0,
               "max_local_rotation_projection": 0.0, "max_encoded_quaternion_norm_error": 0.0,
               "target_only_bones": sorted(missing),
               "verified_frames": source.frame_count, "verified_common_bones": target.bone_count-len(missing)}
    for first in range(0, source.frame_count, chunk_size):
        last = min(first+chunk_size, source.frame_count)
        original = source.global_matrices(first, last)
        actual = np.empty((last-first, target.bone_count, 4, 4))
        for index in target.order:
            bone = target.bones[index]
            if bone.name in source.by_name:
                source_index = source.by_name[bone.name]
                intended_joint = original[:, source_index] @ source.bones[source_index].base
                intended_skin = intended_joint @ bone.inverse_base
                # Compensate the actual quantized parent, rather than accumulating
                # encoder error down the longer JA bone hierarchy.
                local = (np.linalg.solve(actual[:, bone.parent], intended_skin)
                         if bone.parent >= 0 else intended_skin)
            else:
                # JA robe tails and the left hanging-item tag have no JO
                # counterpart: keep their bind-relative transform, so they
                # follow their existing parent bone.
                local = np.broadcast_to(np.eye(4), (last-first, 4, 4))
            record, projection = encode_matrices(local)
            decoded = decode_records(record)
            if bone.name in source.by_name:
                # Projection of slightly nonorthogonal legacy rotations can move
                # a joint whose bind-space pivot is far from the origin. Solve
                # translation against the *encoded* rotation as well, preserving
                # the authored joint position instead of that quantization drift.
                parent = actual[:, bone.parent] if bone.parent >= 0 else None
                local_joint = (np.linalg.solve(parent[:, :3, :3],
                               (intended_joint[:, :3, 3]-parent[:, :3, 3])[..., None])[..., 0]
                               if parent is not None else intended_joint[:, :3, 3])
                local_translation = local_joint - (decoded[:, :3, :3] @ bone.base[:3, 3])
                translation_record = np.rint((local_translation+512)*64)
                require(np.isfinite(translation_record).all() and (translation_record >= 0).all()
                        and (translation_record <= 65535).all(), "Corrected translation exceeds MDXA range")
                record[:, 4:] = translation_record.astype("<u2")
                decoded = decode_records(record)
            encoded[first:last, index] = record
            quaternion_norm_error = float(np.max(np.abs(np.linalg.norm(
                record[:, :4].astype(np.float64)/16383-2, axis=1)-1)))
            require(quaternion_norm_error < 0.0001, "Encoded quaternion exceeds normalization tolerance")
            metrics["max_encoded_quaternion_norm_error"] = max(
                metrics["max_encoded_quaternion_norm_error"], quaternion_norm_error)
            actual[:, index] = actual[:, bone.parent] @ decoded if bone.parent >= 0 else decoded
            metrics["max_local_rotation_projection"] = max(metrics["max_local_rotation_projection"], projection)
            if bone.name in source.by_name:
                rendered_joint = actual[:, index] @ bone.base
                position_error = float(np.max(np.linalg.norm(rendered_joint[:, :3, 3]-intended_joint[:, :3, 3], axis=1)))
                rotation_error = float(np.max(np.abs(rendered_joint[:, :3, :3]-intended_joint[:, :3, :3])))
                metrics["max_joint_position_error"] = max(metrics["max_joint_position_error"], position_error)
                metrics["max_joint_rotation_element_error"] = max(metrics["max_joint_rotation_element_error"], rotation_error)
                require(position_error <= MAX_POSITION_ERROR and rotation_error <= MAX_ROTATION_ERROR,
                        f"Retarget roundtrip exceeds tolerance: {bone.name}, source frames {first}..{last-1}; "
                        f"position {position_error:.6g}, rotation element {rotation_error:.6g}")
    return encoded, metrics


def parse_config(data):
    result = {}
    for line in data.decode("ascii").splitlines():
        parts = line.split("//", 1)[0].split()
        if not parts:
            continue
        require(len(parts) >= 5, "Malformed animation config line")
        name, frame, count, loop, fps = parts[:5]
        result[name] = (int(frame), int(count), int(loop), float(fps))
    return result


def selected_names(path):
    text = path.read_text()
    names = re.findall(r"^OBP_JK2_ANIM\(([A-Z0-9_]+)\)\s*$", text, re.M)
    require(names and len(names) == len(set(names)), "Expected unique OBP_JK2_ANIM entries")
    return sorted(names)


def append_frames(target, records, marker):
    total = target.frame_count+len(records)
    require(total <= MAX_FRAME_COUNT, "Appended animations exceed the unsigned-short frame limit")
    raw_records = records.reshape(-1, 7).view("V14").ravel()
    unique, inverse = np.unique(raw_records, return_inverse=True)
    new_indices = inverse.astype(np.uint32) + len(target.pool)
    require(int(new_indices.max()) < 1 << 24, "MDXA 24-bit bone pool index overflow")
    indices_bytes = np.stack((new_indices & 255, (new_indices >> 8) & 255,
                              new_indices >> 16), axis=-1).astype(np.uint8).tobytes()
    prefix = bytearray(target.data[:target.frames_offset])
    visible_end = prefix.index(0, 8, 72)+1
    require(visible_end+len(MARKER_TAG)+len(marker) <= 72 and not any(prefix[visible_end:72]),
            "MDXA name has no verified unused space for compatibility marker")
    prefix[visible_end:visible_end+len(MARKER_TAG)+len(marker)] = MARKER_TAG+marker
    old_frame_end = target.frames_offset + target.frame_count*target.bone_count*3
    old_frames = target.data[target.frames_offset:old_frame_end]
    old_padding = target.data[old_frame_end:target.pool_offset]
    new_pool_offset = len(prefix)+len(old_frames)+len(indices_bytes)+len(old_padding)
    old_pool = target.data[target.pool_offset:]
    new_pool = unique.tobytes()
    struct.pack_into("<i", prefix, 76, total)
    struct.pack_into("<i", prefix, 88, new_pool_offset)
    struct.pack_into("<i", prefix, 96, new_pool_offset+len(old_pool)+len(new_pool))
    output = bytes(prefix)+old_frames+indices_bytes+old_padding+old_pool+new_pool
    # Validate the resulting file with the same strict reader before packaging.
    check = Mdxa(output)
    require(np.array_equal(check.indices[:target.frame_count], target.indices), "Original frame indices changed")
    require(output[check.pool_offset:check.pool_offset+len(old_pool)] == old_pool, "Original compressed frames changed")
    require(output[HEADER_SIZE:target.frames_offset] == target.data[HEADER_SIZE:target.frames_offset],
            "Original skeleton metadata changed")
    return output


def build(target_data, source_data, config_data, names):
    target, source = Mdxa(target_data), Mdxa(source_data)
    config = parse_config(config_data)
    require(names and len(names) == len(set(names)), "Empty or duplicate selected animation names")
    definitions = []
    for name in sorted(names):
        require(name in config, f"No authoritative source animation for {name}")
        frame, count, loop, fps = config[name]
        require(0 <= frame and count > 0 and frame+count <= source.frame_count
                and -1 <= loop <= count and np.isfinite(fps) and fps != 0,
                "Invalid animation definition: "+name)
        definitions.append({"name": name, "firstFrame": frame, "numFrames": count,
                            "loopFrames": loop, "fps": fps})
    binding = {"algorithm": ALGORITHM, "target_gla_sha256": sha256(target_data),
               "source_gla_sha256": sha256(source_data), "source_config_sha256": sha256(config_data),
               "animations": definitions}
    marker = hashlib.sha256(json.dumps(binding, sort_keys=True, separators=(",", ":")).encode()).digest()[:8]
    records, metrics = retarget(source, target)
    output = append_frames(target, records, marker)
    skeleton_hash = fnv1a32(target_data[HEADER_SIZE:target.frames_offset])
    total = target.frame_count+source.frame_count
    sidecar = [f"OBP_CINEMATICS 1 {target.frame_count} {total} {target.bone_count} {skeleton_hash:08x} {marker.hex()}",
               "// Generated by tools/retarget_outcast_cinematics.py; do not substitute an unretargeted 72-bone GLA.",
               "// Original JO motion and compatibility aliases: xxT65xx / SanguineHipster, JOA v3."]
    for definition in definitions:
        sidecar.append("OBP_JK2_{name} {frame} {numFrames} {loopFrames} {fps:g}".format(
            frame=target.frame_count+definition["firstFrame"], **definition))
    provenance = {**binding, "format": 1, "base_frame_count": target.frame_count,
                  "appended_frame_count": source.frame_count, "total_frame_count": total,
                  "target_bones": target.bone_count, "source_bones": source.bone_count,
                  "skeleton_prefix_fnv1a32": f"{skeleton_hash:08x}", "header_marker": marker.hex(),
                  "output_gla_sha256": sha256(output), "verification": metrics,
                  "source_release": "https://www.moddb.com/downloads/joa-v3-full-version",
                  "source_release_filename": "JOA_v3.zip",
                  "source_release_md5": "b16cf11ad958102d191192a68a67dff0",
                  "source_credit": ["xxT65xx", "SanguineHipster", "Raven Software", "LucasArts"]}
    return output, ("\n".join(sidecar)+"\n").encode("ascii"), provenance


def source_assets(archive_path):
    with ZipFile(archive_path) as archive:
        if LEGACY_GLA_PATH in archive.namelist():
            return archive.read(LEGACY_GLA_PATH), archive.read(LEGACY_CFG_PATH)
        for name in archive.namelist():
            if name.startswith("base/") and name.lower().endswith(".pk3"):
                with ZipFile(io.BytesIO(archive.read(name))) as nested:
                    if LEGACY_GLA_PATH in nested.namelist():
                        return nested.read(LEGACY_GLA_PATH), nested.read(LEGACY_CFG_PATH)
    raise ValueError("The JOA release does not contain its JK2 animation skeleton/config")


def package(path, gla, sidecar, provenance):
    credits = ("Outcast cinematic animation compatibility\n\n"
               "Original motion: Raven Software / LucasArts, Jedi Knight II: Jedi Outcast.\n"
               "JK2anims skeleton and verified cinematic aliases supplied by JOA v3:\n"
               "xxT65xx and SanguineHipster. Their release permits reuse with credit.\n"
               "https://www.moddb.com/downloads/joa-v3-full-version\n"
               "https://jkhub.org/files/file/1860-jedi-academy-outcast/\n\n"
               "The original game ownership requirements still apply. No character models,\n"
               "skins, UI, scripts, weapons, or existing animation definitions are replaced.\n"
               "The humanoid GLA retains all existing frames and skeleton metadata, then\n"
               "adds retargeted cinematic frames with independent animation names.\n"
               "Only header frame/pool/end fields and previously unused bytes after the\n"
               "header name terminator change. The visible header name is preserved.\n"
               "Use with the matching OBP source build and campaign script routing.\n"
               "See obp_cinematics_provenance.json for hashes and decoded-pose checks.\n")
    members = {GLA_PATH: gla, SIDECAR_PATH: sidecar,
               "obp_cinematics_provenance.json": (json.dumps(provenance, indent=2, sort_keys=True)+"\n").encode(),
               "OBP_CINEMATICS_CREDITS.txt": credits.encode()}
    path.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(path, "w", compression=ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(members.items()):
            info = ZipInfo(name, (2026, 11, 28, 0, 0, 0))
            info.compress_type = ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            archive.writestr(info, data, compress_type=ZIP_DEFLATED, compresslevel=9)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target-archive", type=Path, required=True,
                        help="User's current OBPS_Assets_1.zip (or PK3) containing the existing GLA")
    parser.add_argument("--legacy-archive", type=Path, required=True,
                        help="Verified JOA_v3.zip or its base assets PK3")
    parser.add_argument("--animation-names", type=Path, default=ROOT/"game/obp_cinematic_anims.inc")
    parser.add_argument("--output-pk3", type=Path, required=True)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    with ZipFile(args.target_archive) as archive:
        target_data = archive.read(GLA_PATH)
    source_data, config_data = source_assets(args.legacy_archive)
    gla, sidecar, provenance = build(target_data, source_data, config_data, selected_names(args.animation_names))
    package(args.output_pk3, gla, sidecar, provenance)
    if args.report:
        args.report.write_text(json.dumps(provenance, indent=2, sort_keys=True)+"\n")
    print(json.dumps({"output": str(args.output_pk3), "marker": provenance["header_marker"],
                      "frames": provenance["total_frame_count"], "animations": len(provenance["animations"]),
                      "verification": provenance["verification"]}, indent=2))


if __name__ == "__main__":
    main()

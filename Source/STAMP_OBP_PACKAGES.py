#!/usr/bin/env python3
"""Stamp and verify Open Battlefront Project PK3 package manifests.

The fingerprint matches codemp/qcommon/files.cpp: 64-bit FNV-1a over sorted,
canonical ZIP entry name + NUL + CRC32 little-endian + uncompressed size
little-endian. The two manifest entries are excluded, avoiding circular hashes.
"""
from __future__ import annotations

import argparse
import os
import shutil
import struct
import sys
import tempfile
import zipfile
from datetime import datetime, timezone
from pathlib import Path
import re

LIMITS_HEADER = Path(__file__).resolve().parent / "shared" / "qcommon" / "obp_limits.h"


def load_release_constants(path: Path) -> tuple[int, int, int, str, str, str, str, str]:
    text = path.read_text(encoding="utf-8")
    raw: dict[str, str] = {}
    for line in text.splitlines():
        match = re.match(r"^\s*#define\s+([A-Z0-9_]+)\s+(.+?)\s*$", line)
        if match:
            raw[match.group(1)] = match.group(2).split("/*", 1)[0].strip()

    def number(name: str, stack: tuple[str, ...] = ()) -> int:
        if name in stack:
            raise RuntimeError(f"Circular macro reference while reading {name}")
        value = raw.get(name)
        if value is None:
            raise RuntimeError(f"Required release macro is missing: {name}")
        value = value.strip("()")
        if re.fullmatch(r"[0-9]+", value):
            return int(value)
        if re.fullmatch(r"[A-Z0-9_]+", value):
            return number(value, stack + (name,))
        raise RuntimeError(f"Unsupported numeric macro {name}={value!r}")

    def string(name: str) -> str:
        value = raw.get(name)
        if value is None or not (value.startswith('"') and value.endswith('"')):
            raise RuntimeError(f"Required string macro is missing or malformed: {name}")
        return value[1:-1]

    fields = [
        ("R", "OBP_MODULE_COMPATIBILITY_REVISION"),
        ("P", "OBP_PROTOCOL_VERSION"),
        ("C", "OBP_MAX_CLIENTS"),
        ("E", "OBP_MAX_GENTITIES"),
        ("EB", "OBP_GENTITYNUM_BITS"),
        ("MD", "OBP_MAX_MODELS"),
        ("M2B", "OBP_MODELINDEX2_BITS"),
        ("SN", "OBP_MAX_SOUNDS"),
        ("SB", "OBP_SOUND_INDEX_BITS"),
        ("EV", "OBP_EVENTPARM_BITS"),
        ("FX", "OBP_MAX_FX"),
        ("CS", "OBP_MAX_CONFIGSTRINGS"),
        ("GS", "OBP_MAX_GAMESTATE_CHARS"),
        ("ML", "OBP_MAX_MSGLEN"),
        ("SS", "OBP_MAX_ENTITIES_IN_SNAPSHOT"),
        ("RC", "OBP_MAX_RELIABLE_COMMANDS"),
    ]
    signature = "OBP/" + "/".join(f"{label}{number(macro)}" for label, macro in fields)
    return (
        number("OBP_PACKAGE_RELEASE"),
        number("OBP_PROTOCOL_VERSION"),
        number("OBP_PACKAGE_MANIFEST_SCHEMA"),
        signature,
        string("OBP_ENGINE_PACKAGE_BASENAME") + ".pk3",
        string("OBP_ASSETS_PACKAGE_BASENAME") + ".pk3",
        string("OBP_ENGINE_PACKAGE_MANIFEST"),
        string("OBP_ASSETS_PACKAGE_MANIFEST"),
    )


RELEASE, PROTOCOL, SCHEMA, SIGNATURE, ENGINE_PK3, ASSETS_PK3, ENGINE_MANIFEST, ASSETS_MANIFEST = load_release_constants(LIMITS_HEADER)
MANIFESTS = {ENGINE_MANIFEST, ASSETS_MANIFEST}
FNV_OFFSET = 14695981039346656037
FNV_PRIME = 1099511628211
MASK64 = (1 << 64) - 1
MODULE_GROUPS = {
    "x86": ("jampgamex86.dll", "cgamex86.dll", "uix86.dll"),
    "x86_64": ("jampgamex86_64.dll", "cgamex86_64.dll", "uix86_64.dll"),
}
ALL_MODULE_NAMES = {name.lower() for names in MODULE_GROUPS.values() for name in names}


def canonical_name(name: str) -> str:
    normalized = name.replace("\\", "/").lower()
    try:
        normalized.encode("ascii")
    except UnicodeEncodeError as exc:
        raise RuntimeError(f"Non-ASCII PK3 entry cannot be fingerprinted portably: {name!r}") from exc
    return normalized


def fnv_update(value: int, data: bytes) -> int:
    for byte in data:
        value = ((value ^ byte) * FNV_PRIME) & MASK64
    return value


def package_fingerprint(path: Path) -> int:
    with zipfile.ZipFile(path, "r") as archive:
        infos = archive.infolist()
        names = [canonical_name(info.filename) for info in infos]
        if len(names) != len(set(names)):
            duplicates = sorted({name for name in names if names.count(name) > 1})
            raise RuntimeError(f"Duplicate PK3 entries are not allowed: {', '.join(duplicates[:8])}")
        records = []
        for info, name in zip(infos, names):
            if name in MANIFESTS:
                continue
            records.append((name, info.CRC & 0xFFFFFFFF, info.file_size))

    value = FNV_OFFSET
    for name, crc, size in sorted(records, key=lambda item: item[0]):
        value = fnv_update(value, name.encode("ascii"))
        value = fnv_update(value, b"\0")
        value = fnv_update(value, struct.pack("<I", crc))
        value = fnv_update(value, struct.pack("<Q", size))
    return value


def parse_manifest(data: bytes) -> dict[str, str]:
    values: dict[str, str] = {}
    for raw_line in data.decode("utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        if "=" not in line:
            raise RuntimeError(f"Malformed manifest line: {raw_line!r}")
        key, value = line.split("=", 1)
        values[key.strip()] = value.strip()
    return values


def make_manifest(role: str, content_fp: int, assets_fp: int | None = None) -> bytes:
    lines = [
        "# Open Battlefront Project package manifest",
        f"schema={SCHEMA}",
        f"package={role}",
        f"release={RELEASE}",
        f"protocol={PROTOCOL}",
        f"module_signature={SIGNATURE}",
        f"content_fingerprint={content_fp:016x}",
    ]
    if assets_fp is not None:
        lines.append(f"assets_fingerprint={assets_fp:016x}")
    lines.append(f"stamped_utc={datetime.now(timezone.utc).replace(microsecond=0).isoformat()}")
    return ("\n".join(lines) + "\n").encode("utf-8")


def binary_has_signature(data: bytes) -> bool:
    return SIGNATURE.encode("ascii") in data


def copy_zip_info(info: zipfile.ZipInfo) -> zipfile.ZipInfo:
    clone = zipfile.ZipInfo(info.filename, info.date_time)
    clone.compress_type = info.compress_type
    clone.comment = info.comment
    clone.extra = info.extra
    clone.internal_attr = info.internal_attr
    clone.external_attr = info.external_attr
    clone.create_system = info.create_system
    clone.create_version = info.create_version
    clone.extract_version = info.extract_version
    clone.flag_bits = info.flag_bits
    return clone


def current_module_files(mod_dir: Path) -> dict[str, bytes]:
    replacements: dict[str, bytes] = {}
    complete_groups = 0
    for arch, names in MODULE_GROUPS.items():
        present = [mod_dir / name for name in names if (mod_dir / name).is_file()]
        if present and len(present) != len(names):
            missing = [name for name in names if not (mod_dir / name).is_file()]
            raise RuntimeError(f"Incomplete {arch} loose module set; missing: {', '.join(missing)}")
        if len(present) == len(names):
            complete_groups += 1
            for path in present:
                data = path.read_bytes()
                if not binary_has_signature(data):
                    raise RuntimeError(f"{path.name} does not contain the current module signature")
                replacements[path.name.lower()] = data

    if complete_groups == 0:
        raise RuntimeError(
            f"No complete current-release DLL set found in {mod_dir}. Rebuild game, cgame and UI before stamping."
        )

    return replacements


def require_complete_package_module_groups(module_names: set[str], package_name: str) -> None:
    for arch, names in MODULE_GROUPS.items():
        present = module_names.intersection(names)
        if present and len(present) != len(names):
            missing = [name for name in names if name not in present]
            raise RuntimeError(f"{package_name}: incomplete {arch} packaged module set; missing: {', '.join(missing)}")


def validate_engine_module_plan(engine_path: Path, replacements: dict[str, bytes]) -> set[str]:
    """Check retained/replaced architecture groups before either PK3 is rewritten."""
    remove_stale: set[str] = set()
    retained_modules = set(replacements)
    with zipfile.ZipFile(engine_path, "r") as source:
        for info in source.infolist():
            name = canonical_name(info.filename)
            if name in ALL_MODULE_NAMES and name not in replacements:
                data = source.read(info)
                if not binary_has_signature(data):
                    remove_stale.add(name)
                else:
                    retained_modules.add(name)
    require_complete_package_module_groups(retained_modules, engine_path.name)
    return remove_stale


def rewrite_engine_package(engine_path: Path, mod_dir: Path,
                           replacements: dict[str, bytes] | None = None) -> None:
    if replacements is None:
        replacements = current_module_files(mod_dir)

    remove_stale = validate_engine_module_plan(engine_path, replacements)

    fd, temp_name = tempfile.mkstemp(prefix=engine_path.stem + "_", suffix=".pk3", dir=engine_path.parent)
    os.close(fd)
    temp_path = Path(temp_name)
    try:
        written: set[str] = set()
        with zipfile.ZipFile(engine_path, "r") as source, zipfile.ZipFile(temp_path, "w", allowZip64=True) as target:
            for info in source.infolist():
                name = canonical_name(info.filename)
                if name in MANIFESTS or name in remove_stale:
                    continue
                if name in replacements:
                    target.writestr(copy_zip_info(info), replacements[name])
                    written.add(name)
                else:
                    target.writestr(copy_zip_info(info), source.read(info))
            for name, data in replacements.items():
                if name not in written:
                    target.writestr(name, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)

        fingerprint = package_fingerprint(temp_path)
        with zipfile.ZipFile(temp_path, "a", allowZip64=True) as target:
            target.writestr(
                ENGINE_MANIFEST,
                make_manifest("engine", fingerprint, package_fingerprint(mod_dir / ASSETS_PK3)),
                compress_type=zipfile.ZIP_DEFLATED,
                compresslevel=9,
            )
        os.replace(temp_path, engine_path)
    finally:
        temp_path.unlink(missing_ok=True)


def stamp_assets_package(assets_path: Path, restamp: bool) -> int:
    """Update package metadata while preserving every existing asset payload."""
    # Validate the old package before preparing any replacement.
    package_fingerprint(assets_path)
    with zipfile.ZipFile(assets_path, "r") as archive:
        names = {canonical_name(info.filename) for info in archive.infolist()}
    if ASSETS_MANIFEST in names and not restamp:
        raise RuntimeError(
            f"{ASSETS_MANIFEST} already exists. Use --restamp-assets to rewrite the large package intentionally."
        )

    fd, temp_name = tempfile.mkstemp(prefix=assets_path.stem + "_", suffix=".pk3", dir=assets_path.parent)
    os.close(fd)
    temp_path = Path(temp_name)
    try:
        with zipfile.ZipFile(assets_path, "r") as source, zipfile.ZipFile(temp_path, "w", allowZip64=True) as target:
            for info in source.infolist():
                name = canonical_name(info.filename)
                if name == ASSETS_MANIFEST:
                    continue
                target.writestr(copy_zip_info(info), source.read(info))
        fingerprint = package_fingerprint(temp_path)
        with zipfile.ZipFile(temp_path, "a", allowZip64=True) as archive:
            archive.writestr(ASSETS_MANIFEST, make_manifest("assets", fingerprint),
                            compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        verify_package(temp_path, ASSETS_MANIFEST, "assets")
        with zipfile.ZipFile(temp_path) as archive:
            if archive.testzip() is not None:
                raise RuntimeError("Rewritten asset package failed its integrity check")
        os.replace(temp_path, assets_path)
    finally:
        temp_path.unlink(missing_ok=True)
    return fingerprint


def verify_package(path: Path, manifest_name: str, role: str, assets_fp: int | None = None) -> int:
    actual = package_fingerprint(path)
    with zipfile.ZipFile(path, "r") as archive:
        try:
            manifest = parse_manifest(archive.read(manifest_name))
        except KeyError as exc:
            raise RuntimeError(f"{path.name} has no {manifest_name}") from exc

        required = {
            "schema": str(SCHEMA),
            "package": role,
            "release": str(RELEASE),
            "protocol": str(PROTOCOL),
            "module_signature": SIGNATURE,
            "content_fingerprint": f"{actual:016x}",
        }
        if assets_fp is not None:
            required["assets_fingerprint"] = f"{assets_fp:016x}"
        for key, expected in required.items():
            if manifest.get(key) != expected:
                raise RuntimeError(
                    f"{path.name}: manifest {key}={manifest.get(key)!r}, expected {expected!r}"
                )

        if role == "engine":
            modules = [info for info in archive.infolist() if canonical_name(info.filename) in ALL_MODULE_NAMES]
            if not modules:
                raise RuntimeError(f"{path.name} contains no OBP DLLs")
            require_complete_package_module_groups(
                {canonical_name(info.filename) for info in modules}, path.name)
            for info in modules:
                if not binary_has_signature(archive.read(info)):
                    raise RuntimeError(f"{path.name}:{info.filename} lacks the current module signature")
    return actual


def main() -> int:
    source_root = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--gamedata",
        type=Path,
        default=source_root.parent,
        help="GameData directory (default: parent of this source directory)",
    )
    parser.add_argument("--verify-only", action="store_true", help="Do not modify PK3 files")
    parser.add_argument(
        "--restamp-assets",
        action="store_true",
        help="Rewrite OBPS_Assets.pk3 when it already has a manifest (slow)",
    )
    args = parser.parse_args()

    mod_dir = args.gamedata.resolve() / "openbattlefrontproject"
    engine_path = mod_dir / ENGINE_PK3
    assets_path = mod_dir / ASSETS_PK3
    for path in (engine_path, assets_path):
        if not path.is_file():
            raise RuntimeError(f"Required package not found: {path}")

    if args.verify_only:
        assets_fp = verify_package(assets_path, ASSETS_MANIFEST, "assets")
        engine_fp = verify_package(engine_path, ENGINE_MANIFEST, "engine", assets_fp)
    else:
        # Reject missing/mismatched DLLs before modifying either installed package.
        replacements = current_module_files(mod_dir)
        validate_engine_module_plan(engine_path, replacements)
        assets_fp = stamp_assets_package(assets_path, args.restamp_assets)
        # The engine rewrite reads the already-stamped assets package; its fingerprint excludes the manifest.
        rewrite_engine_package(engine_path, mod_dir, replacements)
        assets_fp = verify_package(assets_path, ASSETS_MANIFEST, "assets")
        engine_fp = verify_package(engine_path, ENGINE_MANIFEST, "engine", assets_fp)

    print(f"OBP V{RELEASE} package verification passed")
    print(f"  Engine: {engine_fp:016x}  {engine_path}")
    print(f"  Assets: {assets_fp:016x}  {assets_path}")
    print(f"  Signature: {SIGNATURE}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, zipfile.BadZipFile) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)

#!/usr/bin/env python3
"""Import original Outcast mission text, objective clues and opening crawl assets.

Usage: python tools/import_outcast_support.py PATH_TO_OUTCAST_BASE --mod-dir MOD
PATH may also be one original PK3/ZIP or a loose strip directory. No copyrighted
game data is bundled with this tool. It creates one support PK3, leaving the
source installation and every other OBP package unchanged.
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import stat
import sys
import tempfile
import zipfile

PACKAGE = "OBP_Outcast_Campaign_Support.pk3"
MAX_TEXT = 4 * 1024 * 1024
MAX_ASSET = 32 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024
MAX_FILES = 512
TEXT = re.compile(r"strip/[a-z0-9_-]+\.sp\Z")
IMAGE = re.compile(
    r"(?:menu/video/tc_[a-z0-9_-]+|textures/system/securitycode(?:_red|_green|_blue)?)"
    r"\.(?:tga|jpg|jpeg|png)\Z"
)
MUSIC = re.compile(r"music/cinematic_1\.(?:mp3|wav|ogg)\Z")
SHADER = re.compile(r"shaders/[a-z0-9_.-]+\.shader\Z")
SHADER_NAME = re.compile(
    r"(?:menu/video/tc_[a-z0-9_-]+|textures/system/securitycode(?:_red|_green|_blue)?)\Z"
)
TOKENS = re.compile(r'//[^\r\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|[{}]|[^\s{}"]+', re.S)


class ImportErrorDetail(Exception):
    pass


def selected_kind(name):
    """Whitelist complete game-relative paths; never extract archive paths."""
    name = name.lower()
    if TEXT.fullmatch(name):
        return "text"
    if IMAGE.fullmatch(name) or MUSIC.fullmatch(name):
        return "asset"
    if SHADER.fullmatch(name):
        return "shader"
    return None


def check_text(name, data):
    # The game performs complete bounded .sp parsing. Reject wrong/truncated
    # container headers here before publishing any package; preserve text bytes.
    text = data.decode("latin1").lstrip("\xef\xbb\xbf")
    if not data or b"\0" in data or not re.search(r'(?m)^\s*VERSION\s+"?1"?\s*(?://[^\r\n]*)?$', text):
        raise ImportErrorDetail("Not an original VERSION 1 language package: " + name)
    header = re.split(r"(?m)^\s*INDEX\s+", text, maxsplit=1)[0]
    reference = re.search(r'(?m)^\s*REFERENCE\s+"?([A-Za-z0-9_-]+)"?\s*(?://[^\r\n]*)?$', header)
    count = re.search(r'(?m)^\s*COUNT\s+([0-9]{1,3})\s*(?://[^\r\n]*)?$', header)
    if not reference or not count or not 0 < int(count.group(1)) <= 256 or "}" not in text:
        raise ImportErrorDetail("Incomplete language package header: " + name)
    if name == "strip/objectives.sp" and reference.group(1).upper() != "OBJECTIVES":
        raise ImportErrorDetail("strip/objectives.sp does not declare the OBJECTIVES package")


def shader_blocks(data):
    """Copy only original clue/crawl shader definitions, never complete UI shaders."""
    text = data.decode("latin1")
    tokens = [m for m in TOKENS.finditer(text) if not m.group().startswith(("//", "/*"))]
    at = 0
    result = {}
    while at + 1 < len(tokens):
        name = tokens[at].group().strip('"').lower()
        if tokens[at + 1].group() != "{":
            at += 1
            continue
        opening, end, depth = at, at + 2, 1
        while end < len(tokens) and depth:
            depth += (tokens[end].group() == "{") - (tokens[end].group() == "}")
            end += 1
        if depth:
            if SHADER_NAME.fullmatch(name):
                raise ImportErrorDetail("Unclosed original campaign shader: " + name)
            break
        if SHADER_NAME.fullmatch(name):
            # The renderer uses the first definition of a name within a file.
            result.setdefault(name, text[tokens[opening].start():tokens[end - 1].end()].encode("latin1"))
        at = end
    return result


def read_support(source):
    payloads, shader_files = {}, {}
    total = shader_bytes = shader_count = 0

    def accept(name, data, kind):
        nonlocal total, shader_bytes, shader_count
        name = name.lower()
        if len(data) > (MAX_TEXT if kind in ("text", "shader") else MAX_ASSET):
            raise ImportErrorDetail("Campaign support member is too large: " + name)
        if kind == "shader":
            blocks = shader_blocks(data)
            # A later PK3 or loose override shadows the complete shader file,
            # including definitions removed by the newer version. Preserve
            # input precedence among the remaining winning shader files.
            previous = shader_files.pop(name, {})
            shader_bytes += sum(map(len, blocks.values())) - sum(map(len, previous.values()))
            shader_count += len(blocks) - len(previous)
            if blocks:
                shader_files[name] = blocks
            if shader_count > MAX_FILES or shader_bytes > MAX_TEXT:
                raise ImportErrorDetail("Original campaign shader definitions exceed their limit")
            if total + shader_bytes > MAX_TOTAL:
                raise ImportErrorDetail("Campaign support import exceeds its size/file limit")
            return
        if kind == "text":
            check_text(name, data)
        total += len(data) - len(payloads.get(name, b""))
        payloads[name] = data
        if total + shader_bytes > MAX_TOTAL or len(payloads) > MAX_FILES:
            raise ImportErrorDetail("Campaign support import exceeds its size/file limit")

    def read_archive(path):
        seen = set()
        with zipfile.ZipFile(path) as archive:
            for member in archive.infolist():
                kind = selected_kind(member.filename)
                if not kind:
                    continue
                name = member.filename.lower()
                if name in seen:
                    raise ImportErrorDetail("Duplicate campaign support path in " + str(path) + ": " + name)
                seen.add(name)
                mode = stat.S_IFMT(member.external_attr >> 16)
                if member.is_dir() or mode not in (0, stat.S_IFREG) or member.flag_bits & 1:
                    raise ImportErrorDetail("Campaign member is a link, directory or encrypted file: " + name)
                limit = MAX_TEXT if kind in ("text", "shader") else MAX_ASSET
                if member.file_size <= 0 or member.file_size > limit:
                    raise ImportErrorDetail("Invalid campaign support member size: " + name)
                # ZipFile verifies the member CRC; nothing is extracted to disk.
                accept(name, archive.read(member), kind)

    source = Path(source).absolute()
    if source.is_file():
        read_archive(source)
    elif source.is_dir():
        # Accept either the original GameData directory or its base directory.
        if (source / "base").is_dir():
            source = source / "base"
        archives = sorted((p for p in source.iterdir() if p.is_file() and
                           p.suffix.lower() in (".pk3", ".zip")), key=lambda p: p.name.lower())
        # Higher-named original patch packages override earlier base packages.
        for archive in archives:
            read_archive(archive)
        roots = [(source / "strip", "strip"), (source / "menu/video", "menu/video"),
                 (source / "textures/system", "textures/system"),
                 (source / "music", "music"), (source / "shaders", "shaders")]
        if source.name.lower() == "strip" or (source / "objectives.sp").is_file():
            roots = [(source, "strip")]
        for directory, prefix in roots:
            if not directory.is_dir():
                continue
            for path in sorted(directory.iterdir(), key=lambda p: p.name.lower()):
                name = prefix + "/" + path.name
                kind = selected_kind(name)
                if kind:
                    if path.is_symlink() or not path.is_file():
                        raise ImportErrorDetail("Support input must be a regular file: " + str(path))
                    if path.stat().st_size > (MAX_TEXT if kind in ("text", "shader") else MAX_ASSET):
                        raise ImportErrorDetail("Campaign support member is too large: " + name)
                    accept(name, path.read_bytes(), kind)
    else:
        raise ImportErrorDetail("Original Outcast source does not exist: " + str(source))
    if "strip/objectives.sp" not in payloads:
        raise ImportErrorDetail(
            "No strip/objectives.sp was found. Point to the original Jedi Outcast GameData/base "
            "directory, a PK3 containing strip/*.sp, or its extracted strip directory. "
            "The supplied campaign scripts/videos archive does not contain these language files."
        )
    shaders = {}
    for blocks in shader_files.values():
        shaders.update(blocks)
    if shaders:
        shader_data = (
            b"// Original Outcast objective/crawl shader definitions; imported without other UI shaders.\n"
            + b"\n\n".join(shaders[key] for key in sorted(shaders)) + b"\n"
        )
        if len(shader_data) > MAX_TEXT:
            raise ImportErrorDetail("Original campaign shader definitions exceed their limit")
        if total + len(shader_data) > MAX_TOTAL or len(payloads) + 1 > MAX_FILES:
            raise ImportErrorDetail("Campaign support import exceeds its size/file limit")
        payloads["shaders/obp_outcast_campaign_support.shader"] = shader_data
    return payloads


def write_support(payloads, mod_dir):
    mod = Path(mod_dir).absolute()
    if mod.is_symlink() or (mod.exists() and not mod.is_dir()):
        raise ImportErrorDetail("Destination must be a regular mod directory: " + str(mod))
    output = mod / PACKAGE
    if output.is_symlink() or (output.exists() and not output.is_file()):
        raise ImportErrorDetail("Support package destination is not a regular file: " + str(output))
    mod.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix=".outcast-support-", suffix=".tmp", dir=mod)
    os.close(fd)
    temporary = Path(temporary)
    backup = None
    try:
        with zipfile.ZipFile(temporary, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for name in sorted(payloads):
                info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
                info.external_attr = (stat.S_IFREG | 0o644) << 16
                archive.writestr(info, payloads[name], compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
        if output.exists() and output.read_bytes() == temporary.read_bytes():
            return output, False
        if output.exists():
            backup = output.with_name(output.name + ".bak")
            number = 1
            while backup.exists() or backup.is_symlink():
                backup = output.with_name(output.name + ".bak." + str(number))
                number += 1
            os.replace(output, backup)
        try:
            os.replace(temporary, output)
        except OSError:
            if backup is not None:
                os.replace(backup, output)
            raise
        return output, True
    finally:
        temporary.unlink(missing_ok=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--mod-dir", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        payloads = read_support(args.source)
        output, changed = write_support(payloads, args.mod_dir)
    except (ImportErrorDetail, OSError, zipfile.BadZipFile, RuntimeError) as error:
        print("ERROR: " + str(error), file=sys.stderr)
        return 1
    text_count = sum(bool(TEXT.fullmatch(name)) for name in payloads)
    print(("Installed " if changed else "Already current: ") + str(output))
    print(str(text_count) + " original language packages; " + str(len(payloads) - text_count) + " clue/crawl companion files.")
    missing = []
    if not any(name.startswith("menu/video/tc_") for name in payloads):
        missing.append("opening-crawl artwork (menu/video/tc_*)")
    if not any(name.startswith("music/cinematic_1.") for name in payloads):
        missing.append("opening-crawl music (music/cinematic_1.*)")
    for stem in ("securitycode", "securitycode_red", "securitycode_green", "securitycode_blue"):
        if not any(name.startswith("textures/system/" + stem + ".") for name in payloads):
            missing.append("objective clue " + stem)
    if missing:
        print("Companions not present in this input: " + "; ".join(missing) + ".")
        print("Use the complete original Outcast base directory to include these when available.")
    print("Restart OBP after importing. Native .str translations keep precedence over legacy .sp text.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

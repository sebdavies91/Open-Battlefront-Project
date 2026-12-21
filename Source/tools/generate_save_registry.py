#!/usr/bin/env python3
"""Regenerate committed native-game save callback registration.

Run manually after changing callbacks:
  python3 tools/generate_save_registry.py --compile-commands BUILD/compile_commands.json
No Python or source scanning is used by the normal build. The C preprocessor
resolves the actual game build's conditional code; registration lives inside
each translation unit so private/static callback addresses remain accessible.
"""
from __future__ import annotations
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import pathlib
import re
import shlex
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BEGIN = "/* BEGIN GENERATED CAMPAIGN SAVE REGISTRATION */"
END = "/* END GENERATED CAMPAIGN SAVE REGISTRATION */"
CALLBACK_FIELDS = r"think|reached|blocked|touch|use|pain|die"
VOID_FUNCTION = re.compile(r"(?m)^[ \t]*(?:(?:static|inline|__inline|extern)\s+)*void\s+([A-Za-z_]\w*)\s*\(")
ASSIGNMENT = re.compile(r"(?:->|\.)\s*(?:" + CALLBACK_FIELDS + r")\s*=\s*([A-Za-z_]\w*)\s*;")
# These command helpers are defined only outside FINAL_BUILD in g_cmds.c.
# A registry generated from Debug must also compile in the Release targets.
NON_FINAL_COMMAND_CALLBACKS = {
    "Cmd_DebugSetBodyAnim_f", "Cmd_DebugSetSaberBlock_f", "Cmd_DebugSetSaberMove_f",
}


def source_files() -> list[pathlib.Path]:
    cmake = (ROOT / "game/CMakeLists.txt").read_text()
    sources = cmake.split("set(SDKGAMESOURCES", 1)[1].split("set(SDK", 1)[0]
    # Ignore commented-out files; shared math/support files have no entity callbacks.
    sources = re.sub(r"(?m)^\s*#.*$", "", sources)
    return sorted({ROOT / name for name in re.findall(r'"\$\{SRCDir\}/(game/[^"\n]+\.c)"', sources)
                   if not name.endswith("g_savegame_functions.c")})


def remove_generated(text: str) -> str:
    return re.sub(r"\n*" + re.escape(BEGIN) + r".*?" + re.escape(END) + r"\n*", "\n", text, flags=re.S)


def definitions(text: str) -> tuple[list[str], set[str]]:
    result, all_void = [], set()
    for match in VOID_FUNCTION.finditer(text):
        start, depth, at = match.end(), 1, match.end()
        while at < len(text) and depth:
            if text[at] == "(": depth += 1
            elif text[at] == ")": depth -= 1
            at += 1
        if depth or not re.match(r"\s*\{", text[at:]): continue
        name = match.group(1)
        all_void.add(name)
        parameters = text[start:at - 1].strip()
        # Include every void function whose first argument is an entity, not
        # just literal assignments. This also covers callbacks passed through
        # helpers, local function variables, and copied entity callback fields.
        if re.match(r"(?:const\s+)?(?:gentity_t|struct\s+gentity_s)\s*\*", parameters):
            result.append(name)
    return sorted(set(result)), all_void


def preprocessor(entry: dict, source: pathlib.Path) -> str:
    args = list(entry.get("arguments", ())) or shlex.split(entry["command"])
    old_source = pathlib.Path(entry["file"])
    if not old_source.is_absolute(): old_source = pathlib.Path(entry["directory"]) / old_source
    clean = []
    skip = False
    for token in args:
        if skip:
            skip = False
            continue
        if token in ("-o", "-MF", "-MT", "-MQ"):
            skip = True
            continue
        if token in ("-c", "-MD", "-MMD", "-MP"): continue
        candidate = pathlib.Path(token)
        if not token.startswith("-"):
            if not candidate.is_absolute(): candidate = pathlib.Path(entry["directory"]) / candidate
            if candidate.resolve() == old_source.resolve(): continue
        clean.append(token)
    clean += ["-DOBP_SAVE_REGISTRY_SCAN=1", "-E", "-P", str(source)]
    run = subprocess.run(clean, cwd=entry["directory"], text=True, encoding="latin1", stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if run.returncode:
        raise RuntimeError(f"Preprocessing {source.relative_to(ROOT)} failed:\n{run.stderr}")
    return run.stdout


def write_preserving(path: pathlib.Path, text: str, check: bool) -> bool:
    old = path.read_bytes() if path.exists() else b""
    bom = b"\xef\xbb\xbf" if old.startswith(b"\xef\xbb\xbf") else b""
    newline = "\r\n" if b"\r\n" in old else "\n"
    try:
        old.decode("utf-8-sig")
        encoding = "utf-8"
    except UnicodeDecodeError:
        encoding = "latin1"
    data = bom + text.replace("\r\n", "\n").replace("\n", newline).encode(encoding)
    if old == data: return False
    if not check:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compile-commands", type=pathlib.Path, required=True)
    parser.add_argument("--check", action="store_true", help="check committed registration without writing")
    options = parser.parse_args()
    entries = json.loads(options.compile_commands.read_text())
    by_path = {}
    for entry in entries:
        file = pathlib.Path(entry["file"])
        if not file.is_absolute(): file = pathlib.Path(entry["directory"]) / file
        by_path[file.resolve()] = entry
    template = by_path.get((ROOT / "game/g_main.c").resolve())
    if not template: raise RuntimeError("compile_commands.json must include the native game module")
    files = source_files()
    def scan(source):
        text = preprocessor(by_path.get(source.resolve(), template), source)
        callbacks, all_void = definitions(text)
        return source, callbacks, all_void, set(ASSIGNMENT.findall(text)) - {"NULL", "nullptr"}
    with ThreadPoolExecutor(max_workers=4) as pool:
        scanned = list(pool.map(scan, files))
    names = {name for _, callbacks, _, _ in scanned for name in callbacks}
    all_void = set().union(*(row[2] for row in scanned))
    assigned = set().union(*(row[3] for row in scanned))
    # A literal function assignment with an unrecognized signature is a hard
    # error. Non-function identifiers are callback parameters/aliases and are
    # reported for review instead of being turned into bogus registrations.
    missing = sorted((assigned & all_void) - names)
    if missing: raise RuntimeError("Callback definitions not covered: " + ", ".join(missing))
    aliases = sorted(assigned - all_void)
    groups = [(path, callbacks) for path, callbacks, _, _ in scanned if callbacks]
    count = sum(len(callbacks) for _, callbacks in groups)
    if count >= 2048: raise RuntimeError(f"{count} callbacks exceed the native registry bound")
    inc = ["/* Generated by tools/generate_save_registry.py; do not edit by hand. */",
           "/* Intentionally no include guard: selected once inside each owning translation unit. */",
           '#include "g_savegame.h"', ""]
    dispatcher = ["/* Generated by tools/generate_save_registry.py; no generator is required to build. */",
                  '#include "g_local.h"', '#include "g_savegame.h"', ""]
    symbols = []
    changed = []
    for path, callbacks in groups:
        stem = path.stem
        symbol = "G_SaveRegister_" + stem
        symbols.append(symbol)
        dispatcher.append(f"void {symbol}(void);")
        inc += [f"#ifdef OBP_SAVE_TU_{stem}", f"void {symbol}(void)", "{"]
        for name in callbacks:
            conditional = stem == "g_cmds" and name in NON_FINAL_COMMAND_CALLBACKS
            if conditional: inc.append("#ifndef FINAL_BUILD")
            inc.append(f'\tG_SaveRegisterFunction("{path.relative_to(ROOT).as_posix()}:{name}", (saveFunction_t){name});')
            if conditional: inc.append("#endif")
        inc += ["}", "#endif", ""]
    dispatcher += ["", "void G_SaveRegisterAllFunctions(void)", "{"]
    dispatcher += [f"\t{symbol}();" for symbol in symbols]
    dispatcher += ["}", ""]
    group_paths = {path for path, _ in groups}
    for path in files:
        try:
            original = path.read_text(encoding="utf-8-sig")
        except UnicodeDecodeError:
            original = path.read_text(encoding="latin1")
        text = remove_generated(original)
        if path in group_paths:
            text = text.rstrip() + "\n\n" + BEGIN + f"\n#ifndef OBP_SAVE_REGISTRY_SCAN\n#define OBP_SAVE_TU_{path.stem}\n" + '#include "g_savegame_functions.inc"' + f"\n#undef OBP_SAVE_TU_{path.stem}\n#endif\n" + END + "\n"
        if write_preserving(path, text, options.check): changed.append(path.relative_to(ROOT).as_posix())
    for path, text in [(ROOT / "game/g_savegame_functions.inc", "\n".join(inc)),
                       (ROOT / "game/g_savegame_functions.c", "\n".join(dispatcher))]:
        if write_preserving(path, text, options.check): changed.append(path.relative_to(ROOT).as_posix())
    print(f"Registered {count} entity-argument functions across {len(groups)} game translation units; {len(assigned & all_void)} literal callback names covered.")
    if aliases: print("Callback parameter/alias identifiers reviewed separately: " + ", ".join(aliases))
    if changed: print(("Out of date: " if options.check else "Updated: ") + ", ".join(changed))
    return 1 if options.check and changed else 0

if __name__ == "__main__":
    try: raise SystemExit(main())
    except (OSError, ValueError, RuntimeError) as error:
        print(error, file=sys.stderr)
        raise SystemExit(2)

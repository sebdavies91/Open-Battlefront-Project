#!/usr/bin/env python3
"""Build native engine/game/cgame/UI and record the exact compiled source.

This verifies the Linux dedicated build. It does not claim Windows compilation,
renderer execution or a retail-map playthrough.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def source_snapshot(source):
    return {
        path.relative_to(source).as_posix(): sha(path)
        for path in source.rglob("*")
        if path.is_file()
        and path.relative_to(source).parts[0] not in {"tests", "reports", "historical_manifests"}
        and path.suffix.lower() in {".c", ".cpp", ".h", ".hpp", ".inc", ".inl", ".in"}
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--cmake", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--runtime-dir", type=Path, required=True)
    parser.add_argument("--evidence-dir", type=Path, required=True)
    parser.add_argument("--revision", type=int, required=True)
    parser.add_argument("--parallel", type=int, default=4)
    args = parser.parse_args()
    source, cmake, build, runtime, evidence = (
        path.resolve() for path in (args.source_root, args.cmake, args.build_dir,
                                    args.runtime_dir, args.evidence_dir)
    )
    if build == source or source in build.parents:
        parser.error("The build directory must be outside the source tree")
    if not 1 <= args.parallel <= 32:
        parser.error("--parallel must be between 1 and 32")
    evidence.mkdir(parents=True, exist_ok=True)
    before = source_snapshot(source)
    configure = [
        str(cmake), "-S", str(source), "-B", str(build), "-G", "Unix Makefiles",
        "-DCMAKE_BUILD_TYPE=RelWithDebInfo", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
        "-DCMAKE_C_FLAGS=-DHAVE_UNISTD_H", "-DOBP_ASSUME_UPDATED_ENGINE=ON",
        "-DOBP_GAME_DATA_DIR=" + str(runtime),
        "-DBuildMPDed=ON", "-DBuildMPGame=ON", "-DBuildMPCGame=ON", "-DBuildMPUI=ON",
        "-DBuildMPEngine=OFF", "-DBuildMPRdVanilla=OFF", "-DBuildMPRend2=OFF",
        "-DBuildSPEngine=OFF", "-DBuildSPGame=OFF", "-DBuildSPRdVanilla=OFF",
        "-DUseInternalJPEG=ON", "-DUseInternalPNG=ON", "-DUseInternalZlib=ON",
    ]
    compile_command = [str(cmake), "--build", str(build), "--parallel", str(args.parallel)]
    write_json(evidence / "commands.json", {"configure": configure, "build": compile_command})
    for label, command in (("configure", configure), ("build", compile_command)):
        with (evidence / (label + ".log")).open("w", encoding="utf-8") as log:
            result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT)
        if result.returncode:
            raise RuntimeError(label + " failed:\n" + (evidence / (label + ".log")).read_text()[-10000:])
    if source_snapshot(source) != before:
        raise RuntimeError("Production source changed during this build; no final receipt issued")
    compiled = {}
    for row in json.loads((build / "compile_commands.json").read_text()):
        path = Path(row["file"]).resolve()
        if path.is_relative_to(source):
            rel = path.relative_to(source).as_posix()
            compiled[rel] = before[rel]
    headers = {}
    for dep in build.rglob("*.o.d"):
        for token in dep.read_text().replace("\\\n", " ").split():
            path = Path(token)
            if not path.is_absolute():
                continue
            path = path.resolve()
            if path.is_file() and path.is_relative_to(source):
                rel = path.relative_to(source).as_posix()
                if rel not in compiled:
                    headers[rel] = before[rel]
    modules = []
    for path in sorted((runtime / "openbattlefrontproject").glob("*.so")):
        signatures = sorted(set(x.decode() for x in re.findall(rb"OBP/R[0-9]+/P[0-9]+/[A-Z0-9/]+", path.read_bytes())))
        if len(signatures) != 1 or not signatures[0].startswith(f"OBP/R{args.revision}/P47/"):
            raise RuntimeError("Unexpected module compatibility signature: " + str((path, signatures)))
        preserved = evidence / path.name
        shutil.copyfile(path, preserved)
        modules.append({"path": str(preserved), "runtime_path": str(path), "sha256": sha(path),
                        "bytes": path.stat().st_size, "signature": signatures[0]})
    if len(modules) != 3:
        raise RuntimeError("Expected complete game/cgame/UI module set")
    engine = runtime / "openbattlefrontprojectded"
    if not engine.is_file():
        raise RuntimeError("Dedicated engine build is missing")
    receipt = {
        "native_build_passed": True, "component_revision": args.revision,
        "configure_command": configure, "build_command": compile_command,
        "compiled_sources": dict(sorted(compiled.items())),
        "headers_and_generated_includes": dict(sorted(headers.items())), "modules": modules,
        "dedicated_engine": {"path": str(engine), "sha256": sha(engine), "bytes": engine.stat().st_size},
        "config": "Linux x86_64 RelWithDebInfo; dedicated engine/game/cgame/UI; graphical engine and renderers disabled",
        "limits": ["No Windows/MSVC compilation", "No rendered retail-map gameplay", "Native modules are not sanitizer-instrumented"],
    }
    receipt_path = evidence / "build_receipt.json"
    write_json(receipt_path, receipt)
    game = next(row for row in modules if "jampgame" in row["path"])
    write_json(evidence / "game_module_manifest.json", {
        "module": game["path"], "module_sha256": game["sha256"],
        "compiled_sources": receipt["compiled_sources"],
        "headers_and_generated_includes": receipt["headers_and_generated_includes"],
        "build_receipt": str(receipt_path), "build_receipt_sha256": sha(receipt_path),
    })
    print(json.dumps({"pass": True, "revision": args.revision, "module": game["path"],
                      "module_sha256": game["sha256"], "translation_units": len(compiled),
                      "headers": len(headers)}, indent=2))


if __name__ == "__main__":
    main()

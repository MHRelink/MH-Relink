#!/usr/bin/env python3
"""Build an Android ARM64 or Windows x64 game library with this repository's recompiler."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform", choices=("android", "pc"))
    parser.add_argument("--dump", required=True, type=Path, help="Your decrypted .cci/.3ds file")
    parser.add_argument("--cc", type=Path, help="Existing clang executable; otherwise fetch llvm-mingw into build/")
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 2))
    parser.add_argument("--expect-id", help="Library ID required by the target APK or PC package")
    parser.add_argument("--tools-root", type=Path, default=ROOT / "mh3n",
                        help="Folder containing tools/ and config/ (defaults to this checkout's mh3n/)")
    parser.add_argument("--game-mods", type=Path, help="Game folder's mods/; otherwise build without extra code mods")
    parser.add_argument("--check-only", action="store_true", help="Check paths and ID, print command; do not build/download")
    args = parser.parse_args(argv)
    if sys.version_info < (3, 10):
        parser.error("Python 3.10 or newer is required")
    if ROOT.drive.upper() != "D:":
        parser.error("Keep this checkout on D: so tools, output, caches and temporary files stay on D:")
    if args.jobs < 1:
        parser.error("--jobs must be at least 1")
    dump = args.dump.resolve()
    builder = args.tools_root.resolve() / "tools" / "build_game.py"
    for path in (dump, builder, *([args.cc.resolve()] if args.cc else [])):
        if not path.is_file():
            parser.error(f"File not found: {path}")
    if args.game_mods and not args.game_mods.is_dir():
        parser.error(f"Mods folder not found: {args.game_mods}")

    out = ROOT / "build" / "game-code" / args.platform
    env = os.environ.copy()
    env.update(PYTHONDONTWRITEBYTECODE="1", PYTHONUTF8="1")
    command = [sys.executable, "-B", str(builder)]
    id_command = command + ["--print-id"] + (["--pc"] if args.platform == "pc" else [])
    try:
        library_id = subprocess.check_output(id_command, env=env, text=True, encoding="utf-8").strip()
    except subprocess.CalledProcessError as error:
        return error.returncode
    print(f"{args.platform} library ID: {library_id}", flush=True)
    if args.expect_id and library_id != args.expect_id.strip():
        parser.error(f"Tools produce ID {library_id}; target app requires {args.expect_id}. "
                     "Use the target app's bundled tools with --tools-root, or rebuild the app.")

    command += [f"--{args.platform}", "--native", "--dump", str(dump), "--out", str(out), "-j", str(args.jobs)]
    command += ["--cc", str(args.cc.resolve())] if args.cc else ["--fetch-compiler"]
    command += ["--game-mods", str(args.game_mods.resolve())] if args.game_mods else ["--no-mods"]
    print(subprocess.list2cmdline(command), flush=True)
    print(f"Generated C: {out / 'recomp' / 'src'}", flush=True)
    print(f"Library and matching .id: {out / 'recomp' / args.platform}", flush=True)
    if args.check_only:
        return 0
    for variable, name in (("TEMP", "tmp"), ("TMP", "tmp"),
                           ("ZIG_GLOBAL_CACHE_DIR", "zig-global-cache"), ("ZIG_LOCAL_CACHE_DIR", "zig-local-cache")):
        folder = out / name
        folder.mkdir(parents=True, exist_ok=True)
        env[variable] = str(folder)
    return subprocess.run(command, env=env).returncode


if __name__ == "__main__":
    sys.exit(main())

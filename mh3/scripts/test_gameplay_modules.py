"""Compile the real modules against fake guest memory; verify each source can be excluded independently."""
import argparse
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FEATURES = {"HP": "hp", "SMALL_SYNC": "small_sync", "VILLAGE": "village", "EAT": "eat", "END_WAIT": "end_wait"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", required=True, help="path to the installed Windows clang++")
    args = parser.parse_args()
    out = ROOT / "build" / "module-tests-standalone"
    out.mkdir(parents=True, exist_ok=True)
    includes = ["-I" + str(ROOT / p) for p in (
        "mh3n/port/src", "mh3n/tools/recomp/runtime", "mh3n/native/third_party/fmt/include")]
    common = [args.cxx, "-std=c++20", "-O0", "-DFMT_HEADER_ONLY", *includes]
    objects = {}
    for feature, name in FEATURES.items():
        obj = out / (name + ".o")
        subprocess.run([*common, "-c", str(ROOT / f"mh3n/port/src/mh3u_{name}.cpp"), "-o", str(obj)], check=True)
        objects[feature] = str(obj)
    results = {}
    for disabled in [(), *( (f,) for f in FEATURES ), tuple(FEATURES)]:
        name = "all-on" if not disabled else "without-" + "-".join(disabled).lower()
        flags = [f"-DMH3G_FEATURE_{f}={int(f not in disabled)}" for f in FEATURES]
        exe = out / (name + ".exe")
        subprocess.run([*common, *flags, "-static", str(ROOT / "scripts/test_gameplay_modules.cpp"),
            str(ROOT / "mh3n/port/src/mh3u_online.cpp"),
            *(obj for f, obj in objects.items() if f not in disabled), "-o", str(exe)], check=True)
        result = subprocess.run([str(exe)], check=True, text=True, capture_output=True)
        results[name] = result.stdout.strip()
        print(name + ": " + result.stdout.strip(), flush=True)
    (out / "results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()

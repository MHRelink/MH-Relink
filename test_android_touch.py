"""Exercise touch, regional camera hooks and Android ABI detection without a game or phone."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.getenv("CXX") or shutil.which("g++") or shutil.which("clang++"))
    parser.add_argument("--sdl-include", type=Path, help="directory containing SDL3/SDL.h")
    args = parser.parse_args()
    compiler = shutil.which(args.cxx) if args.cxx else None
    if not compiler:
        parser.error("Provide a C++20 compiler with --cxx.")
    sdl = Path(os.getenv("RELINK_SDL3", BUILD))
    headers = args.sdl_include or next((p for p in (
        sdl / "sdl3/out/include", sdl / "sdl3-win/out/include", Path("/usr/local/include"), Path("/usr/include")
    ) if (p / "SDL3/SDL.h").is_file()), None)
    if not headers or not (headers / "SDL3/SDL.h").is_file():
        parser.error("Provide --sdl-include pointing to the SDL3 headers. No SDL library is linked.")
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="touch-check-", dir=BUILD) as directory:
        env = dict(os.environ, CXX=compiler, TMPDIR=directory, TEMP=directory, TMP=directory)
        env["PATH"] = str(Path(compiler).parent) + os.pathsep + env.get("PATH", "")
        # Give just the ABI test the property API normally supplied by the Android NDK.
        mock = Path(directory) / "mock"
        (mock / "sys").mkdir(parents=True)
        (mock / "sys/system_properties.h").write_text(
            "#define PROP_VALUE_MAX 92\nint __system_property_get(const char*, char*);\n", encoding="ascii")
        for n in (3, 4):
            app = ROOT / f"mh{n}/app_native"
            engine = app.parent / f"mh{n}n"
            port = engine / "port/src"
            includes = [app, port, engine / "tools/recomp/runtime", engine / "native/include",
                        engine / "native/src", engine / "native/third_party/fmt/include",
                        engine / "port/app/third_party/imgui", headers.resolve()]
            flags = [compiler, "-std=c++20", "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections",
                     *("-I" + str(path) for path in includes)]
            work = Path(directory) / f"mh{n}"
            work.mkdir()

            def check(name, *options):
                exe = work / (name + (".exe" if os.name == "nt" else ""))
                subprocess.run([*flags, ROOT / "tests" / (name + ".cpp"), *options, "-o", exe],
                               cwd=work, env=env, check=True)
                subprocess.run([exe], cwd=work, env=env, check=True)

            check("android_abi")
            check("android_abi", "-I" + str(mock), "-D__ANDROID__", "-D__aarch64__")
            check("touch_input", "-O1", f"-DMH_SERIES={n}")
            if n == 3:
                check("mh3g_camera", "-DFMT_HEADER_ONLY", port / "mh3u_qol.cpp", port / "hooks.cpp")
        subprocess.run([sys.executable, "-B", ROOT / "mh4/scripts/test_mh4g_hooks.py"], env=env, check=True)


if __name__ == "__main__":
    main()

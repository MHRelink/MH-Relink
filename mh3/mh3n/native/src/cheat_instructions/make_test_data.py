"""Synthetic ARM/Thumb functions for the instruction-cheat runtime regression test."""
from pathlib import Path
import argparse
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "tools"))
from recomp.analysis import Image
from recomp import build
import recompile

BASE = 0x100000

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--cc", required=True)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    code = bytearray(0x10000)
    entries = {}

    def arm(address, words):
        struct.pack_into("<" + "I" * len(words), code, address - BASE, *words)
        entries[address] = "arm"

    def bl(address, target):
        return 0xEB000000 | (((target - address - 8) >> 2) & 0xFFFFFF)

    arm(BASE, [0xE3A00001, 0xE12FFF1E])  # mov r0,1; bx lr
    arm(BASE + 8, [0xE3A0004D, 0xE12FFF1E])  # adjacent compiled entry can also be a caller's return address
    struct.pack_into("<HH", code, 0x1000, 0x2001, 0x4770)  # Thumb movs r0,1; bx lr
    entries[BASE + 0x1000] = "thumb"
    arm(BASE + 0x2000, [0xE92D4010, 0xE3A00001, 0xEF00007F, 0xE3A00002, 0xE8BD8010])
    arm(BASE + 0x3000, [0xE92D4000, bl(BASE + 0x3004, BASE + 0x8000), 0xE2800001, 0xE8BD8000])
    arm(BASE + 0x4000, [0xE92D4000, 0xE12FFF33, 0xE2800001, 0xE8BD8000])  # blx r3
    arm(BASE + 0x5FFC, [0xE3A00001, 0xE2800002, 0xE12FFF1E])  # block spans two pages
    arm(BASE + 0x7000, [0xE3A00001, 0xE3500002, 0x1AFFFFFC, 0xE12FFF1E])  # loop, yield changes mov
    arm(BASE + 0x8000, [0xE3A00007, 0xE12FFF1E])
    arm(BASE + 0x9000, [0xE3500000, 0x13A00002, 0xE12FFF1E])  # conditional movne
    arm(BASE + 0x9800, [0xE3500002, 0xC3A00004, 0xE12FFF1E])  # cmp r0,2; movgt r0,4; bx lr
    arm(BASE + 0xF000, [0xE3A00006, 0xE12FFF1E])  # compiled mod code outside the original text segment
    (args.out / "code.bin").write_bytes(code)
    recompile.recompile(Image(bytes(code), BASE, 0xA000, extra_code=[(BASE + 0xF000, BASE + 0x10000)]), entries, str(args.out),
                        hooks={BASE + 0x8000: "test_hook"},
                        tunables={BASE + 0x9800: (2, "compare"), BASE + 0x9804: (4, "set")})
    result = build.build(str(args.out), 2, "O1", ["RC_NATIVE"], "instruction_cheats.so",
                         [build.DLL_GLUE], cc=args.cc, extra_flags=["-fvisibility=hidden"])
    assert Path(result).is_file()
    build.build(str(args.out), 2, "O1", ["RC_NATIVE", "RC_NATIVE_DETERMINISTIC"],
                "instruction_cheats_det.so", [build.DLL_GLUE], cc=args.cc, extra_flags=["-fvisibility=hidden"])

if __name__ == "__main__":
    main()

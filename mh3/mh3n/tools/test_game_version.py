#!/usr/bin/env python3
"""Checks the MH3G ACG map without needing either game image."""
from __future__ import annotations

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_game
import game_version
import recompile

ROOT = game_version.ROOT
CONFIG = os.path.join(ROOT, "config")


class MH3GJapaneseMappingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.version = game_version.find("mh3g_jpn_acg", game_version.load_versions())
        cls.shifts = game_version.version_map.Shifts.load(os.path.join(ROOT, cls.version["shifts"]))

    def test_verified_identity_and_hook_entries(self) -> None:
        self.assertEqual(self.version["program_id"], "0004000000048100")
        self.assertEqual(self.version["code_sha1"], "e423ebb70e0fc07827597db25eee472f71a97bb7")
        self.assertEqual(game_version.segments(self.version)["text"], (0x00100000, 0x009F49A0))
        self.assertEqual(self.shifts.translate(0x00267104), 0x002660F0)
        self.assertEqual(self.shifts.translate(0x0026766C), 0x00266658)
        for byte in (0, 6 * 40 - 1):
            self.assertEqual(self.shifts.translate(0x00C3BA80 + byte), 0x00C31BE8 + byte)
        self.assertEqual(self.shifts.translate(0x008AFC28), 0x008A5D48)

    def test_port_map_is_composed_with_japanese_shifts(self) -> None:
        raw = game_version.load_port_map(os.path.join(ROOT, self.version["port_map"]))
        actual = dict(game_version.port_table(self.version, game_version.load_port_addresses()))
        expected = {port: self.shifts.translate(base) for port, base, _ in raw}
        self.assertNotIn(None, expected.values())
        self.assertEqual(actual, expected)
        segments = game_version.segments(self.version).values()
        self.assertTrue(all(any(start <= address < start + size for start, size in segments)
                            for address in actual.values()))
        usa = game_version.find("mh3u_usa_v100", game_version.load_versions())
        self.assertEqual(dict(game_version.port_table(usa, game_version.load_port_addresses())),
                         {port: base for port, base, _ in raw})

    def test_hooks_and_tunables_translate_without_collisions(self) -> None:
        entries = recompile.load_entries(
            os.path.join(CONFIG, "functions.tsv"), [os.path.join(CONFIG, "extra_entries.txt")])
        hooks = recompile.load_hooks(os.path.join(CONFIG, "hooks.txt"))
        tunables = recompile.load_tunables(os.path.join(CONFIG, "tunables.txt"))
        translated_entries, translated_hooks, translated_tunables = build_game.translate_tables(
            self.version, entries, hooks, tunables)
        self.assertGreater(len(translated_entries), 30000)
        self.assertEqual(len(translated_hooks), len(hooks))
        self.assertEqual(len(translated_tunables), len(tunables))
        self.assertIn(0x002660F0, translated_hooks)
        self.assertIn(0x008A5D48, translated_hooks)

    def test_japanese_native_library_has_a_distinct_file_and_elf_identity(self) -> None:
        japanese = 0x0004000000048100
        usa = 0x00040000000AE400
        self.assertEqual(build_game.android_library_name(japanese, native=True), "libmh3g_jpn_code_native.so")
        self.assertEqual(build_game.android_library_name(usa, native=True), "libmh4u_code_native.so")
        self.assertEqual(build_game.rbuild.android_soname(True, False, japanese), "libmh3g_jpn_code_native.so")
        self.assertEqual(build_game.rbuild.android_soname(True, False, usa), "libmh4u_code_native.so")

    def test_pc_library_name_is_distinct_for_japan_and_unchanged_for_usa(self) -> None:
        japanese = 0x0004000000048100
        usa = 0x00040000000AE400
        self.assertEqual(build_game.pc_library_name(program_id=japanese), "mh3g_jpn_code_native.dll")
        self.assertEqual(build_game.pc_library_name(program_id=usa), "mh3u_code_native.dll")

    def test_cross_game_shifts_are_not_runtime_fallbacks(self) -> None:
        same_game = {"key": "eur_v110", "name": "EUR v1.1.0",
                     "shifts": "config/shifts/eur_v110.txt"}
        header = game_version.port_shifts_header([self.version, same_game])
        self.assertNotIn('"mh3g_jpn_acg"', header)
        self.assertNotIn("kShiftsMh3gJpnAcg", header)
        self.assertIn("kShiftsEurV110Text", header)


if __name__ == "__main__":
    unittest.main()

"""Check that the launcher refuses wrong app IDs and preserves paths and compiler failures."""
import contextlib
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build_game_code as launcher


class BuildGameCodeTests(unittest.TestCase):
    def test_build_boundary(self):
        temp_root = launcher.ROOT / "build" / "game-code-tests"
        temp_root.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=temp_root) as temp:
            root = Path(temp)
            dump = root / "test game 中文.cci"
            dump.touch()
            tools = launcher.ROOT / "mh3n"
            for platform in ("android", "pc"):
                with self.subTest(platform=platform), patch.object(launcher, "ROOT", root), \
                        patch.object(launcher.subprocess, "check_output", return_value="verified-id\n"), \
                        patch.object(launcher.subprocess, "run") as compile_process, \
                        contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                    argv = [platform, "--dump", str(dump), "--tools-root", str(tools)]
                    with self.assertRaises(SystemExit) as rejected:
                        launcher.main(argv + ["--expect-id", "wrong-id"])
                    self.assertEqual(rejected.exception.code, 2)
                    compile_process.assert_not_called()
                    self.assertEqual(launcher.main(argv + ["--check-only"]), 0)
                    compile_process.assert_not_called()
                    compile_process.return_value.returncode = 7
                    self.assertEqual(launcher.main(argv + ["--expect-id", "verified-id"]), 7)
                    command = compile_process.call_args.args[0]
                    self.assertEqual(command[command.index("--dump") + 1], str(dump))
                    self.assertIn(f"--{platform}", command)
                    self.assertNotIn("--any-version", command)
                    env = compile_process.call_args.kwargs["env"]
                    for name in ("TEMP", "TMP", "ZIG_GLOBAL_CACHE_DIR", "ZIG_LOCAL_CACHE_DIR"):
                        self.assertTrue(Path(env[name]).is_relative_to(root))


if __name__ == "__main__":
    unittest.main()

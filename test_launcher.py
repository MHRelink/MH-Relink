"""Exercise the real buttons and both folder screens without loading any game data."""
import ctypes as ct
from ctypes import wintypes as wt
import os
from pathlib import Path
import subprocess
import tempfile
import time
import zipfile

import build

user = ct.windll.user32


def click(pid, button):
    @ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def find(window, _):
        owner = wt.DWORD()
        user.GetWindowThreadProcessId(window, ct.byref(owner))
        if owner.value == pid and user.IsWindowVisible(window):
            control = user.GetDlgItem(window, button)
            if control and user.PostMessageW(control, 0x00F5, 0, 0):  # BM_CLICK
                return False
        return True

    for _ in range(100):
        if not user.EnumWindows(find, 0):
            return
        time.sleep(.05)
    raise AssertionError(f'No button {button} in process {pid}')


def test_pc():
    build.setup()
    with tempfile.TemporaryDirectory(dir=build.BUILD/'pc', prefix='启动测试 ') as root:
        folder = Path(root)
        with zipfile.ZipFile(build.OUT/'MH-Relink-Windows.zip') as z:
            z.extractall(folder)
        exe = folder/'MH-Relink/MH-Relink.exe'
        for profile, button in [('mh3u', 103), ('mh4u', 104), ('mh4g', 104)]:
            home = folder/profile
            shot = home/'screen.png'
            log = (home if button == 103 else home/'profiles'/profile)/'log.txt'
            env = {k:v for k,v in os.environ.items() if not k.startswith(('MH4U_', 'MH4G_'))}
            env.update(MH4U_HOME=str(home), MH4U_TEST_LATEST='0.0.0', MH4U_LAUNCHER_PLAY='0',
                       MH4U_LAUNCHER_SHOT=str(shot), MH4U_TEST_NO_EXPLORER='1')
            if button == 104:
                env['MH4G_RELINK_PROFILE'] = profile
            with subprocess.Popen([exe], env=env, cwd=folder) as picker:
                try:
                    click(picker.pid, button)
                    assert picker.wait(10) == 0
                finally:
                    if picker.poll() is None:
                        picker.terminate()
            for _ in range(300):
                if log.is_file() and b'screen saved to' in log.read_bytes():
                    break
                time.sleep(.05)
            assert shot.is_file() and shot.read_bytes().endswith(b'IEND\xaeB`\x82'), log.read_bytes()[-1500:] if log.exists() else profile
            assert b'screen saved to' in log.read_bytes(), profile
            if button == 104:
                assert (home/'last_game.txt').read_text().strip() == profile
            print('PASS', profile, log.relative_to(folder), shot.stat().st_size)
            shot.replace(build.BUILD/f'pc/{profile}.png')
            time.sleep(.25)


if __name__ == '__main__':
    test_pc()

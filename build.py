from pathlib import Path
import mmap
import os
import re
import subprocess
import sys
import shutil
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / 'build'
SDL = Path(os.environ.get('RELINK_SDL3', BUILD)).resolve()
OUT = ROOT / 'dist'
SDK = Path(os.environ.get('RELINK_SDK', 'D:/Android/Sdk'))
NDK = SDK / 'ndk/27.0.12077973'
TC = Path(os.environ.get('LLVM_MINGW', 'D:/Tools/llvm-mingw/llvm-mingw-20241217-ucrt-x86_64'))
JDK = Path(os.environ.get('RELINK_JDK', 'D:/Tools/Java/jdk-17.0.21.9-hotspot'))
HOOKS = ('hook_impl', 'main_hook', 'file_redirect_hook', 'gsl_alloc_hook')
GRADLE = Path(os.environ.get('RELINK_GRADLE', 'D:/Tools/Gradle/gradle-8.12'))
# MH3U's original Android output has the same filename as MH4U's.
GAMES = {
    'mh3u': ('mh3u_code_native', 'mh3u_usa_v100'),
    'mh3g': ('mh3g_jpn_code_native', 'mh3g_jpn_acg'),
    'mh4u': ('mh4u_code_native', 'usa_v130'),
    'mh4g': ('mh4g_code_native', 'jpn_mh4g_v120_cn'),
}
README = """MH-Relink · Windows 和 Android 启动器

Windows：运行 MH-Relink.exe，选择 MH3U / MH3G 或 MH4U / MH4G。完整解压此目录，不要单独移动入口程序。
Android：安装 MH-Relink-Android.apk，从桌面启动后选择 3U 或 4U；4U 入口会接着选择美/欧版或日版。

内置 MH3U 美版 1.0、MH3G 日版 ACG 汉化、MH4U 美版 1.3、MH4G 日版 1.2 汉化的游戏代码。
选择自己的游戏文件夹即可。4U 和 4G 还需同区对应版本的更新。4U 欧版需要另行生成代码库。
优先使用游戏文件夹中匹配的自定义代码库。Windows 请保留两个子目录里的 game-code 文件夹。

两个项目各自使用独立的运行时。3U 使用 mh3/、mh3/mh3n/、libmh3runtime.so 和自己的代码生成工具；
4U 使用 mh4/、mh4/mh4n/、libmain.so 和自己的代码生成工具。游戏本体和密钥不在包里；请准备自己持有的游戏文件。

Windows 文件分别放在 MH3U/ 和 MH4G-Relink/。4U / 4G 的设置、游戏数据与生成工具位于 profiles/mh4u/ 和
profiles/mh4g/；每个版本有各自的文件夹。3U 仍使用项目原来的独立存档位置。

Android 安装包名为 com.mh.relink。应用私有文件位于 Android/data/com.mh.relink/files：3U 使用 games/mh3u/，
4U 使用根目录，4G 使用 games/mh4g/。旧版独立应用的数据不会自动移动；初次使用前请先自行备份旧存档。

从源码仓库根目录运行 python build.py all 可重建 Windows 与 Android 版本；python build.py pc 或 android 可分别构建。
构建需要已配置的 Android SDK/NDK、JDK、Gradle、Ninja、SDL3 和 llvm-mingw；构建说明见源码仓库的 README.md。

许可：本整合版以 GNU 通用公共许可证第 3 版或更高版本发布，见随包 LICENSE；各子项目保留各自目录的附加条款与第三方声明（见各 licenses/ 目录）。
完整对应源码：https://github.com/MHRelink/MH-Relink
"""


def setup():
    if ROOT.drive.upper() != 'D:':
        sys.exit('Keep the project and build outputs on D:')
    temp = Path('D:/Temp/MH-Relink')
    cache = Path(os.environ.get('RELINK_CACHE', 'D:/Caches/MH-Relink')).resolve()
    if cache.drive.upper() != 'D:':
        sys.exit('Keep the build cache on D:')
    for folder in (temp, BUILD, OUT):
        folder.mkdir(parents=True, exist_ok=True)
    os.environ.update(TEMP=str(temp), TMP=str(temp), TMPDIR=str(temp), PYTHONDONTWRITEBYTECODE='1',
                      CLANG_MODULE_CACHE_PATH=str(cache/'clang-modules'), ANDROID_HOME=str(SDK),
                      ANDROID_SDK_ROOT=str(SDK), GRADLE_USER_HOME=str(cache/'Gradle'),
                      ANDROID_USER_HOME=str(cache/'AndroidUser'), JAVA_HOME=str(JDK),
                      JAVA_TOOL_OPTIONS=f'-Djava.io.tmpdir={temp} -Duser.home={cache / "java-home"}')


def run(*args, cwd=ROOT):
    subprocess.run(args, cwd=cwd, check=True)


def library_id(n, pc, *profile):
    cmd = [sys.executable, ROOT/f'mh{n}/mh{n}n/tools/build_game.py', '--print-id', *profile]
    if pc:
        cmd.append('--pc')
    value = subprocess.check_output(cmd, text=True).strip()
    if len(value) != 16 or any(ch not in '0123456789abcdef' for ch in value):
        raise ValueError(f'Invalid MH{n} library id: {value!r}')
    return value


def check_dll(path, expected):
    # Read the exported constants in .rdata without loading the DLL into the build process.
    info = subprocess.check_output([TC/'bin/llvm-readobj.exe', '--sections', '--coff-exports', path], text=True)
    section = re.search(r'Name: \.rdata .*?VirtualAddress: (0x\w+)\s+RawDataSize: (\d+)\s+PointerToRawData: (0x\w+)', info, re.S)
    if 'Format: COFF-x86-64' not in info or not section:
        raise ValueError(f'Expected x64 game DLL: {path}')
    base, size, offset = (int(x, 0) for x in section.groups())
    with path.open('rb') as dll:
        for key, value in expected.items():
            export = re.search(rf'Name: {key}\s+RVA: (0x\w+)', info)
            pos = int(export[1], 0) - base if export else -1
            if not 0 <= pos < size - len(value):
                raise ValueError(f'Missing {key} in {path}')
            dll.seek(offset + pos)
            if dll.read(len(value) + 1) != value.encode('ascii') + b'\0':
                raise ValueError(f'{path}: expected {key}={value}')


def check_so(data, expected):
    from mh4.scripts.verify_android_package import elf, game_metadata
    elf(data)
    actual = game_metadata(data, expected.keys())
    if actual != expected:
        raise ValueError(f'Android game code mismatch: expected {expected}, got {actual}')


def game_code(platform):
    pc = platform == 'pc'
    files = {}
    for profile, (stem, version) in GAMES.items():
        n = int(profile[2])
        folder = BUILD/'game-code'/platform/profile/'recomp'/platform
        name = stem + '.dll' if pc else 'lib' + stem + '.so'
        path = folder/('libmh4u_code_native.so' if not pc and profile == 'mh3u' else name)
        sidecar = path.with_suffix('.id')
        for required in (path, sidecar):
            if not required.is_file():
                raise FileNotFoundError(f'Missing {platform} game code for {profile}: {required}')
        want = library_id(3, pc) if n == 3 else library_id(4, pc, '--profile', profile)
        if sidecar.read_text(encoding='ascii').strip() != want:
            raise ValueError(f'{sidecar}: rebuild {profile} for tools {want}')
        expected = {'rc_library_id': want, 'rc_game_version': version}
        if pc:
            check_dll(path, expected)
            target = Path('MH3U' if n == 3 else 'MH4G-Relink')/'game-code'/name
            files[target] = path
            files[target.with_suffix('.id')] = sidecar
        else:
            with path.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
                check_so(data, expected)
            files[name] = (path, expected)
        print(f'{platform}: {version} ({want}) -> {name}')
    return files


def native(n, pc):
    src = ROOT / f'mh{n}'
    work = BUILD / ('pc' if pc else 'android') / src.name
    sdl = SDL / ('sdl3-win' if pc else 'sdl3') / 'out'
    ninja = shutil.which('ninja')
    if not ninja or not (sdl/'lib/cmake/SDL3/SDL3Config.cmake').is_file():
        sys.exit(f'Ninja and SDL 3.4.18 in {sdl} required. See README.md.')
    flags = [f'-DCMAKE_MAKE_PROGRAM={Path(ninja).as_posix()}',
             f'-DMH4N_DIR={src.as_posix()}/mh{n}n', f'-DSDL3_DIR={sdl.as_posix()}/lib/cmake/SDL3',
             f'-DPython3_EXECUTABLE={Path(sys.executable).as_posix()}']
    prefix = f'-ffile-prefix-map={ROOT.as_posix()}/='
    if pc:
        prefix += f' -ffile-prefix-map={TC.as_posix()}=llvm-mingw'
        cc = 'x86_64-w64-mingw32-clang'
        for key, tool in [('C_COMPILER',cc),('CXX_COMPILER',cc+'++'),('ASM_COMPILER',cc),
                          ('RC_COMPILER','x86_64-w64-mingw32-windres'),('AR','llvm-ar'),('RANLIB','llvm-ranlib')]:
            flags.append(f'-DCMAKE_{key}={TC.as_posix()}/bin/{tool}.exe')
        flags += ['-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_C_FLAGS_RELEASE=-O2 -DNDEBUG',
                  '-DCMAKE_CXX_FLAGS_RELEASE=-O2 -DNDEBUG', '-DCMAKE_EXE_LINKER_FLAGS_RELEASE=-s',
                  '-DCMAKE_SHARED_LINKER_FLAGS_RELEASE=-s', f'-DMH4U_PC_CODE_ID={library_id(n, True)}']
        if n == 4:
            flags.append('-DMH4G_PC_CODE_ID=' + library_id(4, True, '--profile', 'mh4g'))
        targets = [f'MH{n}U', 'zigcc']
    else:
        if n == 3:
            flags.append('-DRELINK=ON')
        prefix += f' -ffile-prefix-map={NDK.as_posix()}/=ndk/'
        flags += [f'-DCMAKE_TOOLCHAIN_FILE={NDK.as_posix()}/build/cmake/android.toolchain.cmake',
                  '-DANDROID_ABI=arm64-v8a', '-DANDROID_PLATFORM=android-28', '-DANDROID_STL=c++_static',
                  '-DCMAKE_BUILD_TYPE=RelWithDebInfo', f'-DCMAKE_ASM_FLAGS={prefix}']
        targets = ['main'] if n == 3 else ['main', *HOOKS, 'pyrun', 'zigcc']
    run('cmake', '-S', src/'app_native', '-B', work, '-G', 'Ninja',
        f'-DCMAKE_C_FLAGS={prefix}', f'-DCMAKE_CXX_FLAGS={prefix}', *flags)
    run('cmake', '--build', work, '--parallel', os.getenv('CMAKE_BUILD_PARALLEL_LEVEL', '10'), '--target', *targets)


def android():
    code = game_code('android')
    stage = BUILD / 'android/relink'
    libs = stage / 'jniLibs/arm64-v8a'
    assets = stage / 'assets'
    icons = stage / 'res/drawable-nodpi'
    for folder in (libs, assets/'mh3u', icons):
        folder.mkdir(exist_ok=True, parents=True)
    for n in (3, 4):
        native(n, False)
        icon = ROOT / f'mh{n}/android/app/src/main/res/mipmap-xxxhdpi/ic_launcher.png'
        shutil.copyfile(icon, icons/f'mh{n}u.png')

    # Both ports vendor the same GPU helpers and compiler runners.
    mh4 = BUILD/'android/mh4'
    binaries = [BUILD/'android/mh3/libmh3runtime.so', mh4/'libmain.so', SDL/'sdl3/out/lib/libSDL3.so',
                mh4/'libpyrun.so', mh4/'libzigcc.so', *(mh4/f'adrenotools/src/hook/lib{h}.so' for h in HOOKS)]
    tools = NDK/'toolchains/llvm/prebuilt/windows-x86_64/bin'
    for binary in binaries:
        run(tools/'llvm-strip.exe', '--strip-unneeded', '-o', libs/binary.name, binary)
    for name, (path, _) in code.items():
        shutil.copyfile(path, libs/name)
    (assets/'licenses').mkdir(exist_ok=True, parents=True)
    shutil.copyfile(ROOT/'LICENSE', assets/'licenses/MH-Relink-GPL-3.0.txt')
    shutil.copyfile(ROOT/'LICENSE-MulanPSL-2.0.txt', assets/'licenses/MH-Relink-MulanPSL-2.0.txt')
    (assets/'licenses/MH-Relink-SOURCE.txt').write_text(
        'MH-Relink source code / 完整对应源码: https://github.com/MHRelink/MH-Relink\n'
        'License / 许可: GNU General Public License v3.0 or later (MH-Relink-GPL-3.0.txt); '
        'root-only original parts also under MulanPSL-2.0 (MH-Relink-MulanPSL-2.0.txt).\n'
        'MH3U / MH4U subprojects keep their additional terms and third-party notices under licenses/.\n',
        encoding='utf-8')
    for n, name in ((3, 'libmh3runtime.so'), (4, 'libmain.so')):
        symbols = subprocess.check_output([tools/'llvm-nm.exe', '-D', '--defined-only', libs/name], text=True)
        assert ' SDL_main' in symbols and f'Java_com_mh{n}u_port_GameActivity_nativeMemoryLow' in symbols, name
        assert f'Java_com_mh{7-n}u_port_' not in symbols, name

    src3 = ROOT/'mh3/android/app/src/main/assets'
    for subdir in ('licenses', 'cheats'):
        shutil.copytree(src3/subdir, assets/'mh3u'/subdir, dirs_exist_ok=True)
    shutil.copytree(src3/'fonts', assets/'fonts', dirs_exist_ok=True)
    shutil.copytree(ROOT/'mh4/android/app/src/mh4u/assets/cheats', assets/'cheats', dirs_exist_ok=True)
    (assets/'mh3u/code_library_id.txt').write_text(library_id(3, False)+'\n', encoding='ascii')
    run(sys.executable, 'mh3/scripts/pack_builder_tools.py', 'mh3/mh3n', assets/'mh3u')
    for profile in ('mh4u', 'mh4g'):
        id_file = assets/f'code_library_id_{profile}.txt'
        id_file.write_text(library_id(4, False, '--profile', profile)+'\n', encoding='ascii')
        run(sys.executable, 'mh4/scripts/pack_builder_tools.py', '--profile', profile, '--id-file', id_file,
            '--out-dir', assets/'builder'/profile, 'mh4/mh4n')

    project = ROOT / 'mh4/android'
    run(GRADLE/'bin/gradle.bat', '--offline', '--no-daemon', ':app:assembleRelinkDebug', cwd=project)
    import xml.etree.ElementTree as ET
    manifest = ET.parse(project/'app/build/intermediates/packaged_manifests/relinkDebug/processRelinkDebugManifestForPackage/AndroidManifest.xml').getroot()
    assert manifest.get('package') == 'com.mh.relink'
    ns = '{http://schemas.android.com/apk/res/android}'
    app = manifest.find('application')
    assert app.get(ns+'extractNativeLibs') == 'true'
    launchers = {a.get(ns+'name') for a in app.findall('activity')
                 if any(f.find("action[@"+ns+"name='android.intent.action.MAIN']") is not None
                        and f.find("category[@"+ns+"name='android.intent.category.LAUNCHER']") is not None
                        for f in a.findall('intent-filter'))}
    assert launchers == {'com.mh4u.port.RelinkActivity'}, launchers
    activities = {a.get(ns+'name'): a for a in app.findall('activity')}
    assert activities['com.mh4u.port.RelinkActivity'].get(ns+'process') == ':launcher'
    assert activities['com.mh3u.port.GameFolderActivity'].get(ns+'process') == ':mh3u'
    assert activities['com.mh3u.port.GameActivity'].get(ns+'process') == ':mh3u'
    assert activities['com.mh4u.port.GameFolderActivity'].get(ns+'process') is None
    assert activities['com.mh4u.port.GameActivity'].get(ns+'process') is None
    apk = project/'app/build/outputs/apk/relink/debug/app-relink-debug.apk'
    bt = SDK/'build-tools/35.0.0'
    run(JDK/'bin/java.exe', '-jar', bt/'lib/apksigner.jar', 'verify', '--verbose', apk)
    with zipfile.ZipFile(apk) as z:
        assert z.testzip() is None
        names = {f.name for f in binaries} | code.keys()
        assert sorted(p for p in z.namelist() if p.endswith('.so')) == sorted('lib/arm64-v8a/'+n for n in names)
        for name, (_, expected) in code.items():
            check_so(z.read('lib/arm64-v8a/'+name), expected)
        for asset in assets.rglob('*'):
            if asset.is_file():
                assert z.read('assets/'+asset.relative_to(assets).as_posix()) == asset.read_bytes(), asset
    shutil.copyfile(apk, OUT/'MH-Relink-Android.apk')


def pc():
    code = game_code('pc')
    for n in (3, 4):
        native(n, True)
    work = BUILD / 'pc'
    bash = Path(os.environ.get('ProgramFiles', 'C:/Program Files'))/'Git/bin/bash.exe'
    with tempfile.TemporaryDirectory(dir=work) as tmp:
        stage = Path(tmp) / 'MH-Relink'
        stage.mkdir()
        run(TC/'bin/x86_64-w64-mingw32-windres.exe', '-c', '65001', 'relink.rc', '-O', 'coff',
            '-o', work/'relink.o', cwd=ROOT/'launcher')
        run(TC/'bin/x86_64-w64-mingw32-clang++.exe', '-std=c++17', '-DWINVER=0x0A00', '-DUNICODE',
            '-municode', '-mwindows', '-O2', '-s', '-static', 'launcher/relink.cpp', work/'relink.o',
            '-lcomctl32', '-o', stage/'MH-Relink.exe')
        for n, game in ((3, 'MH3U'), (4, 'MH4G-Relink')):
            src = ROOT / f'mh{n}'
            dest = Path(tmp)/src.name
            (dest/'bin').mkdir(parents=True)
            for file in (game+'.exe', 'zigcc.exe'):
                shutil.copyfile(work/src.name/'bin'/file, dest/'bin'/file)
            env = dict(os.environ, B=dest.as_posix(), ROOT=src.as_posix(), MH4N=(src/f'mh{n}n').as_posix(),
                       TC=TC.as_posix(), SDL3=(SDL/'sdl3-win/out').as_posix(), PY=Path(sys.executable).as_posix(),
                       ID=library_id(n, True), PACK='0')
            if n == 4:
                env['ID4G'] = library_id(4, True, '--profile', 'mh4g')
            script = (src/'app_native/pc/make_folder.sh').read_bytes().replace(b'\r\n', b'\n')
            subprocess.run([bash, '-s'], input=b'export PATH=/usr/bin:$PATH\n'+script, cwd=dest, env=env, check=True)
            (dest/game).rename(stage/game)

        for target, path in code.items():
            (stage/target).parent.mkdir(exist_ok=True)
            shutil.copyfile(path, stage/target)
        (stage/'README.txt').write_text(README, encoding='utf-8')
        shutil.copyfile(ROOT/'LICENSE', stage/'LICENSE')
        shutil.copyfile(ROOT/'LICENSE-MulanPSL-2.0.txt', stage/'LICENSE-MulanPSL-2.0.txt')
        # Only the fresh package may enter the zip. The installed copy may contain saves and game files.
        archive = Path(tmp) / 'MH-Relink-Windows.zip'
        with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=3) as z:
            for path in sorted(stage.rglob('*')):
                if path.is_file():
                    z.write(path, path.relative_to(tmp))
        with zipfile.ZipFile(archive) as z:
            assert z.testzip() is None
            for target, path in code.items():
                name = 'MH-Relink/' + target.as_posix()
                assert z.getinfo(name).file_size == path.stat().st_size, name
                if target.suffix == '.id':
                    assert z.read(name) == path.read_bytes(), name
            for name in ('README.txt', 'MH-Relink.exe', 'MH3U/MH3U.exe', 'MH4G-Relink/MH4G-Relink.exe',
                         'MH3U/builder_tools.zip', 'MH4G-Relink/builder_tools_mh4u.zip',
                         'MH4G-Relink/builder_tools_mh4g.zip'):
                assert z.getinfo('MH-Relink/'+name).file_size > 0, name
        archive.replace(OUT/archive.name)
        shutil.copytree(stage, OUT/stage.name, dirs_exist_ok=True)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('target', nargs='?', default='all', choices=['pc', 'android', 'all'])
    target = parser.parse_args().target
    setup()
    if target in ('pc', 'all'):
        pc()
    if target in ('android', 'all'):
        android()

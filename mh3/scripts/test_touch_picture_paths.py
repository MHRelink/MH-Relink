"""Exercise the actual touch picture paths with region-specific save-folder files."""
import argparse
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    level = 1
    end = brace + 1
    while level:
        level += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end] + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', required=True)
    args = parser.parse_args()
    source = (ROOT / 'app_native/touch.cpp').read_text(encoding='utf-8')
    android = (ROOT / 'app_native/android_main.cpp').read_text(encoding='utf-8')
    ui = (ROOT / 'app_native/ui.cpp').read_text(encoding='utf-8')
    ui_header = (ROOT / 'app_native/ui.h').read_text(encoding='utf-8')
    init = function(source, 'void touch_init(')
    assert 'const std::string settings_dir = launch.count("settings") ? launch["settings"] : ext;' in android
    assert ('ui_init(window, renderer, settings_dir, settings_dir + '
            '(japanese_user ? "/save_folder_jpn.txt" : "/save_folder.txt"));') in ' '.join(android.split())
    assert 'touch_init(renderer, data_dir, save_folder_file);' in function(ui, 'void ui_init(')
    assert 'const std::string& save_folder_file = {}' in ui_header
    assert 'g_save_folder_file = save_folder_file.empty() ? g_data_dir + "/save_folder.txt" : save_folder_file;' in init
    assert 'read_text(g_save_folder_file, &t)' in function(source, 'std::string profiles_dir(')
    path_init = init[:init.index('    for (int b')] + '}\n'

    out = ROOT / 'build/touch-tests/picture-paths'
    out.mkdir(parents=True, exist_ok=True)
    data = out / 'data'
    data.mkdir(exist_ok=True)
    settings = out / 'separate settings'
    settings.mkdir(exist_ok=True)
    selected_settings = out / 'settings with selection'
    selected_settings.mkdir(exist_ok=True)
    config_home = out / 'app home'
    config_home.mkdir(exist_ok=True)
    usa = out / 'USA save'
    japanese = out / '日版 存档'
    isolated = out / '隔离 save'

    def picture(base, content):
        folder = base / 'layout profiles/images'
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'r.png').write_bytes(content.encode('utf-8'))

    picture(data, 'default')
    picture(settings, 'settings')
    picture(usa, 'usa')
    picture(japanese, 'japanese')
    picture(isolated, 'isolated')
    cases = []

    def case(base, config, expected, chosen, content):
        cases.append('check(' + ', '.join(json.dumps(str(value).replace('\\', '/'), ensure_ascii=False)
                     for value in (base, config, expected, content)) + ', ' + str(chosen).lower() + ');')

    # Empty/missing selections keep pictures in the settings folder.
    (data / 'save_folder.txt').write_text('', encoding='utf-8')
    case(data, '', data, False, 'default')
    case(data, out / 'missing.txt', data, False, 'default')
    usa_config = config_home / 'save_folder.txt'
    usa_config.write_text(usa.as_posix() + '\n', encoding='utf-8')
    case(data, usa_config, usa, True, 'usa')
    japanese_config = config_home / 'save_folder_jpn.txt'
    japanese_config.write_bytes((japanese.as_posix() + '/   \r\nignored second line\r\n').encode('utf-8'))
    case(data, japanese_config, japanese, True, 'japanese')
    # Isolated settings never read the real app's Japanese or legacy USA selection.
    (settings / 'save_folder.txt').write_text(usa.as_posix(), encoding='utf-8')
    isolated_config = settings / 'save_folder_jpn.txt'
    isolated_config.unlink(missing_ok=True)
    case(settings, isolated_config, settings, False, 'settings')
    selected_config = selected_settings / 'save_folder_jpn.txt'
    selected_config.write_text(isolated.as_posix(), encoding='utf-8')
    case(selected_settings, selected_config, isolated, True, 'isolated')
    empty_config = config_home / 'empty.txt'
    empty_config.write_bytes(b'\r\n')
    case(settings, empty_config, settings, False, 'settings')
    # Legacy callers still use the default settings-local configuration.
    case(settings, '', usa, True, 'usa')

    prelude = r'''
#include <cassert>
#include <clocale>
#include <cstdio>
#include <string>
struct SDL_Renderer {};
SDL_Renderer* g_renderer = nullptr;
std::string g_data_dir = ".", g_layout_path, g_save_folder_file;
const char *const PROFILES_FOLDER = "layout profiles";
'''
    checks = r'''
void check(const std::string& data, const std::string& config, const std::string& expected,
           const std::string& content, bool selected) {
    touch_init(nullptr, data, config);
    bool chosen = !selected;
    assert(profiles_dir(&chosen) == expected + "/layout profiles");
    assert(chosen == selected);
    assert(images_dir() == expected + "/layout profiles/images");
    std::string actual;
    assert(read_text(images_dir() + "/r.png", &actual));
    assert(actual == content);
}
int main() {
#ifdef _WIN32
    assert(std::setlocale(LC_ALL, ".UTF8"));
#endif
'''
    unit = out / 'touch-picture-paths.cpp'
    unit.write_text(prelude + function(source, 'bool read_text(') +
                    function(source, 'std::string profiles_dir(') +
                    function(source, 'std::string images_dir(') + path_init + checks +
                    '\n'.join(cases) + '\nstd::puts("Touch picture paths: 8 directory cases and Android initialization chain passed");\n}\n',
                    encoding='utf-8')
    exe = out / 'touch-picture-paths.exe'
    subprocess.run([args.cxx, '-std=c++20', '-O0', '-static', str(unit), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()

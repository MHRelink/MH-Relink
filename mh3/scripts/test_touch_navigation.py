"""Exercise the real D-pad visibility and menu swipe/press code without a phone."""
import argparse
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
    settings = source[source.index('enum { TB_ATTACKS'):source.index('// The layout editor\'s panel:')]
    controls = source[source.index('enum Ctl {'):source.index('const int C_LAID')]
    laid = source[source.index('const int C_LAID'):source.index('// The menu pad (C_MPAD)')]
    definitions = source[source.index('enum Icon {'):source.index('enum { STYLE_PILL')]
    places = source[source.index('const struct { int c; float x, y; } EMU_PLACES'):source.index('Layout defaults(')]
    key_lookup = function(source, 'int ctl_by_key(')
    modes = ''.join(function(source, signature) for signature in (
        'int show_setting(', 'bool is_tab(', 'bool is_dpad(', 'bool of_mpad(',
        'bool mpad_member(', 'bool mpad_menu(', 'bool emu_mode(', 'bool in_mode(', 'bool holdable(', 'bool image_ok('))
    overlap = function(source, 'bool under_mpad(')
    sequences = source[source.index('struct Seq {'):source.index('// The layout editor\'s panel, in two rows')]
    drag = function(source, 'void menu_drag_reset(') + function(source, 'void menu_drag(')
    shortcut = function(source, 'bool dpad_expanded(') + function(source, 'void dpad_toggle(')
    assert 'if (c == C_DPADTOG) dpad_toggle();' in source
    prelude = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <string>
#include "touch_dpad_shortcut.h"
#include "touch_menu_swipe.h"
#include "settings_locale_zh.h"
constexpr uint64_t MS = 1000000;
constexpr int COMBOS = 15;
enum { TOUCH_AUTO };
constexpr uint64_t BTN_L = 1, BTN_RIGHT = 2, BTN_LEFT = 4, BTN_DOWN = 8, BTN_UP = 16;
constexpr uint64_t BTN_A = 32, BTN_B = 64, BTN_X = 128, BTN_Y = 256, BTN_R = 512;
constexpr uint64_t BTN_ZL = 1024, BTN_ZR = 2048, BTN_START = 4096, BTN_SELECT = 8192;
uint64_t g_frames = 0;
bool g_frames_fed = false;
constexpr uint64_t FRAME_WAIT = 1000 * MS;
bool frames_ok(uint64_t f) { return !g_frames_fed || g_frames >= f; }
uint64_t min_press() { return g_frames_fed ? 60 * MS : 150 * MS; }
'''
    mode_setup = r'''
enum { KIND_OURS, KIND_EMU, STYLE_PILL, STYLE_SEPARATE, STYLE_CORNER };
int g_kind = KIND_OURS, g_style = STYLE_SEPARATE;
uint64_t g_off = 0, g_pub_combo[COMBOS]{};
bool g_town_edit = false, ranged = false;
struct { int front_end = -1, place = 2, item_bar_shown = 1; } g_game;
bool ranged_layout() { return ranged; }
bool emu_ctl(int i) { return i >= C_EA && i <= C_EDPAD; }
bool is_ranged(int i) { return i >= C_RFIRE && i <= C_AMMO_DOWN; }
bool is_combo(int i) { return i >= C_COMBO && i <= C_COMBO_END; }
bool town_available() { return true; }
bool weapon_tree_available() { return true; }
bool lock_on_allowed() { return true; }
struct Point { float x = 0, y = 0; };
struct Layout {};
struct Geo { Point c; float r = 1; };
struct Rect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool near(Point, float) { return false; }
};
Rect bounds(const Layout&, int, float, float) { return {}; }
Geo place(const Layout&, int, float, float) { return {}; }
bool covered(const Layout&, int, float, float) { return false; }
int shortcut_saves = 0;
void touch_emu_show(const std::string& key, bool on) {
    assert(key == "dpad");
    if (on) g_off &= ~(1ull << C_EDPAD);
    else g_off |= 1ull << C_EDPAD;
    shortcut_saves++;
}
void touch_set_setting(const std::string& key, const std::string& value) {
    assert(key == "show_dpad" && (value == "0" || value == "1"));
    g_set.show[TB_DPAD] = value == "1";
    shortcut_saves++;
}
'''
    drag_setup = r'''
enum Kind { F_NONE, F_CAMERA, F_ITEM, F_BUTTON };
struct Finger {
    Kind kind = F_CAMERA;
    float swipe = 0, swipe_y = 0;
    bool mouse = false, done = false;
};
struct State {
    float h = 720;
    uint64_t step_ns = 0;
    Seq cursor{};
    Finger f[2];
};
int vibrations = 0;
void haptics_tap() { ++vibrations; }
'''
    checks = r'''
int main() {
    std::copy(std::begin(TB_DEFAULT), std::end(TB_DEFAULT), g_set.show);
    assert(show(TB_DPAD_SHORTCUT) && show(TB_MENU_SWIPE));
    assert(!strcmp(TB_KEY[TB_DPAD_SHORTCUT], "dpad_shortcut_button"));
    for (const char* key : TB_KEY) assert(strcmp(key, "dpad_shortcut")); // old setting does not hide the new button
    assert(C_DPADTOG == 10 && C_TREE == 63 && C_COUNT == 64 && C_DPADTOG < C_LAID);
    assert(ctl_by_key("dpad_toggle") == C_DPADTOG && ctl_by_key("layout") == -1);
    assert(DEFS[C_DPADTOG].icon == I_DPAD && !strcmp(DEFS[C_DPADTOG].name, "D-pad: show / hide"));
    assert(DEFS[C_DPADTOG].buttons == 0);
    float x, y;
    def_place(KIND_OURS, C_DPADTOG, &x, &y); assert(x == .17f && y == .67f);
    def_place(KIND_EMU, C_DPADTOG, &x, &y); assert(x == .065f && y == .78f);
    assert(current::show_setting(C_DPADTOG) == TB_DPAD_SHORTCUT);
    assert(!current::holdable(C_DPADTOG) && current::image_ok(C_DPADTOG));
    int states = 0;
    Layout layout;
    for (int kind : {KIND_OURS, KIND_EMU})
    for (bool menu : {false, true})
    for (bool edit : {false, true})
    for (bool hidden : {false, true})
    for (bool weapon : {false, true})
    for (bool old_dpad : {false, true})
    for (bool old_menu : {false, true}) {
        g_kind = kind; g_town_edit = edit; ranged = weapon;
        g_off = hidden ? 1ull << C_EDPAD : 0;
        g_set.show[TB_DPAD] = old_dpad;
        g_set.show[TB_DPAD_MENUS] = old_menu;
        g_set.show[TB_DPAD_SHORTCUT] = false;
        for (int i = 0; i < C_COUNT; ++i) {
            assert(current::in_mode(i, menu) == original::in_mode(i, menu));
            assert(current::under_mpad(layout, i, 1280, 720) == original::under_mpad(layout, i, 1280, 720));
        }
        g_set.show[TB_DPAD_SHORTCUT] = true;
        const int pad = kind == KIND_EMU ? C_EDPAD : C_HDPAD;
        assert(current::in_mode(C_DPADTOG, menu));
        assert(!original::in_mode(C_DPADTOG, menu));
        assert(current::in_mode(pad, menu) == (kind == KIND_EMU ? edit || !hidden : edit || old_dpad));
        assert(!current::under_mpad(layout, C_DPADTOG, 1280, 720));
        if (old_dpad) assert(!current::under_mpad(layout, pad, 1280, 720));
        for (int i = 0; i < C_COUNT; ++i)
            if (i != pad && i != C_DPADTOG) assert(current::in_mode(i, menu) == original::in_mode(i, menu));
        assert(g_set.show[TB_DPAD] == old_dpad && g_set.show[TB_DPAD_MENUS] == old_menu);
        ++states;
    }
    for (int kind : {KIND_OURS, KIND_EMU})
    for (bool expanded : {false, true}) {
        g_kind = kind; g_town_edit = false;
        g_set.show[TB_DPAD_SHORTCUT] = true;
        g_set.show[TB_DPAD] = expanded;
        g_off = expanded ? 0 : 1ull << C_EDPAD;
        const int pad = kind == KIND_EMU ? C_EDPAD : C_HDPAD;
        const bool old_menus = show(TB_DPAD_MENUS);
        const int saved = shortcut_saves;
        dpad_toggle();
        assert(dpad_expanded() == !expanded && shortcut_saves == saved + 1);
        assert(current::in_mode(pad, false) == !expanded && current::in_mode(pad, true) == !expanded);
        assert(current::in_mode(C_DPADTOG, false) && current::in_mode(C_DPADTOG, true));
        dpad_toggle();
        assert(dpad_expanded() == expanded && shortcut_saves == saved + 2);
        assert(show(TB_DPAD_MENUS) == old_menus);
        if (kind == KIND_EMU) assert(show(TB_DPAD) == expanded);
        else assert(g_off == (expanded ? 0 : 1ull << C_EDPAD));
    }
    g_set.show[TB_DPAD_SHORTCUT] = false;
    State s;
    auto reset = [&] {
        s = {}; s.cursor.press = s.cursor.gap = 70 * MS;
        vibrations = 0; g_frames_fed = false;
    };
    reset();
    menu_drag(s, s.f[0], 53, 0, 1);
    assert(s.cursor.n == 0);
    menu_drag(s, s.f[0], 1000, 0, 2);
    assert(s.cursor.n == 1 && seq_buttons(s.cursor, 2) == BTN_RIGHT && vibrations == 1);
    menu_drag(s, s.f[0], 1000, 0, 100 * MS);
    assert(s.cursor.n == 1 && s.f[0].swipe == 0);
    assert(seq_buttons(s.cursor, 151 * MS) == 0);
    assert(seq_buttons(s.cursor, 221 * MS) == 0 && s.cursor.n == 0);
    menu_drag(s, s.f[0], -1000, 0, 250 * MS);
    assert(seq_buttons(s.cursor, 250 * MS) == BTN_LEFT);
    menu_drag_reset(s);
    assert(s.cursor.n == 0 && s.cursor.phase == 0 && s.step_ns == 0);
    s.f[0].swipe_y = 52; s.f[1].swipe = 51; s.f[1].kind = F_ITEM;
    menu_drag_reset(s);
    assert(s.f[0].swipe_y == 0 && s.f[1].swipe == 51);
    reset();
    menu_drag(s, s.f[0], 0, -100, 1);
    assert(seq_buttons(s.cursor, 1) == BTN_UP);
    menu_drag(s, s.f[0], 0, 100, 200 * MS);
    assert(s.cursor.n == 2);
    menu_drag(s, s.f[0], 100, 0, 400 * MS);
    assert(s.cursor.n == 2 && s.f[0].swipe == 0); // queue bounded under a stalled game
    reset();
    g_frames_fed = true; g_frames = 1;
    menu_drag(s, s.f[0], 0, 100, 1);
    assert(seq_buttons(s.cursor, 200 * MS) == BTN_DOWN);
    g_frames = 3;
    assert(seq_buttons(s.cursor, 200 * MS) == 0);
    reset();
    g_set.show[TB_MENU_SWIPE] = false;
    menu_drag(s, s.f[0], 100, 0, 1);
    assert(s.cursor.n == 0 && vibrations == 0);
    g_set.show[TB_MENU_SWIPE] = true;
    s.f[0].mouse = true;
    menu_drag(s, s.f[0], 100, 0, 1);
    assert(s.cursor.n == 0);
    s.f[0].mouse = false; s.f[0].done = true;
    menu_drag(s, s.f[0], 100, 0, 1);
    assert(s.cursor.n == 0);
    int trajectories = 0;
    for (float height : {360.f, 720.f, 1440.f})
    for (int tick : {8, 16}) {
        reset(); s.h = height;
        uint64_t last = 0;
        for (int t = tick; t <= 1000; t += tick) {
            seq_buttons(s.cursor, t * MS);
            int before = vibrations;
            menu_drag(s, s.f[0], height * .001f * tick, 0, t * MS);
            if (vibrations != before) {
                if (last) assert(t * MS - last >= 170 * MS);
                last = t * MS;
            }
            assert(s.cursor.n <= 2);
        }
        assert(vibrations >= 4 && vibrations <= 6);
        ++trajectories;
    }
    assert(strstr(settings_text_zh(3, "D-pad shortcut button"), "按钮"));
    assert(strstr(settings_text_zh(3, "D-pad: show / hide"), "展开"));
    assert(strstr(settings_text_zh(3, "Swipe in menus"), "滑动"));
    assert(strstr(settings_help_zh("show_dpad_shortcut_button"), "点击展开或收起"));
    assert(settings_help_zh("show_menu_swipe"));
    std::printf("Touch navigation: %d visibility states, screen shortcut toggles/saves, %d timed trajectories, press/release, queue, reset passed\n", states, trajectories);
}
'''
    out = ROOT / 'build/touch-tests'
    out.mkdir(parents=True, exist_ok=True)
    unit = out / 'touch-navigation.cpp'
    unit.write_text(prelude + settings + controls + laid + definitions + mode_setup + places + key_lookup +
                    'namespace original {\n' + modes + overlap + '}\n' +
                    '#define MH3G_DPAD_SHORTCUT 1\nnamespace current {\n' + modes + overlap + '}\n' +
                    shortcut + sequences + drag_setup + drag + checks, encoding='utf-8')
    exe = out / 'touch-navigation.exe'
    subprocess.run([args.cxx, '-std=c++20', '-O0', '-static', '-I' + str(ROOT / 'app_native'),
                    str(unit), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()

"""Compile the actual swipe helper and stick drawing branch with input/draw recorders."""
import argparse
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', required=True)
    args = parser.parse_args()
    source = (ROOT / 'app_native/touch.cpp').read_text(encoding='utf-8')
    first = source.index('void item_drag(')
    swipe = source[first:source.index('\n}', first) + 2]
    first = source.index('void item_bar_drag_open(')
    bar_open = source[first:source.index('// A tap on the bar uses', first)].rstrip()
    first = source.index('void control_face(')
    drawing = source[first:source.index('\n    int mask = 0;', first)] + '\n}\n'
    assert source.count('item_drag(s, *f, now);') == 2
    assert source.count('item_bar_drag_open(s, *f);') == 2
    assert source.index('item_bar_drag_open(s, *f);') < source.index('item_drag(s, *f, now);')
    assert 'f->swipe >= step * .6f' not in source
    assert 'f->swipe <= -step * .6f' not in source
    assert 'if (floating_stick()) s.bx = x, s.by = y;' in source
    prelude = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>
#include "settings_locale_zh.h"
#include "touch_item_swipe.h"
constexpr uint64_t MS = 1000000;
constexpr float LOCK_UP = .8f;
enum { C_STICK, C_RUNLOCK };
struct ImVec2 { float x, y; ImVec2(float x = 0, float y = 0): x(x), y(y) {} };
struct ImFont {};
struct ImDrawList {
    void AddCircle(ImVec2, float, int, int, float) {}
    void AddLine(ImVec2, ImVec2, int, float) {}
};
struct Layout { char knob[1]{}; };
struct Geo { ImVec2 c{100, 200}; float r = 40; };
struct State {
    float h = 720;
    struct { int n = 0; } item;
    int item_dir = 0; uint64_t item_flash = 0;
    uint64_t latched = 0;
    bool bar_open = false; int bar_finger = -1;
    bool stick_on = false, edit = false, run_free = false, run = false;
    bool run_lock = false, run_over = false, run_can = false;
    float bx = 110, by = 210, kx = 120, ky = 220, fx = 120, fy = 220;
};
struct Finger { int id = 0; float swipe = 0, swipe_y = 0; uint64_t rep = 0; bool done = false, moved = false; };
bool direct = true, floating = false;
int steps = 0, direct_steps = 0, direction = 0, vibrations = 0, sticks = 0, locks = 0;
ImVec2 last_base;
namespace Port::Hooks { void ScrollItemBar(int n) { direct_steps += n; } }
bool item_direct() { return direct; }
bool floating_stick() { return floating; }
void item_swipe(State&, int dir) { steps++; direction = dir; }
void haptics_tap() { vibrations++; }
Geo place(const Layout&, int, float, float) { return {}; }
Geo lock_geo(const Layout&, const State&, float, float) { return {}; }
void* pic_of(const Layout&, int) { return nullptr; }
void* pic_texture(const char*) { return nullptr; }
int GLOW = 0;
int fade(int, float) { return 0; }
void stick_of(ImDrawList*, const Layout&, ImVec2 base, ImVec2, float, float, bool, bool) {
    sticks++; last_base = base;
}
void lock_draw(ImDrawList*, const Layout&, ImVec2, float, float alpha, bool, bool locked) {
    if (alpha > 0 && locked) locks++;
}
'''
    checks = r'''
int main() {
    State s;
    Finger f;
    f.swipe = 53; item_drag(s, f, 0); assert(direct_steps == 0 && f.swipe == 53);
    f.swipe = 54 * 4; item_drag(s, f, 0);
    assert(direct_steps == -4 && f.swipe == 0 && vibrations == 1); // crossed slots move together
    item_drag(s, f, 600 * MS); assert(direct_steps == -4); // stop/release has no delayed movement
    f.swipe = -54 * 2; item_drag(s, f, 600 * MS);
    assert(direct_steps == -2 && f.swipe == 0); // reverse immediately
    f.done = true; f.swipe = 1000; item_drag(s, f, 700 * MS);
    assert(direct_steps == -2); f.done = false;
    f.swipe = 0;
    direct = false; s.item.n = 2; item_drag(s, f, 600 * MS);
    assert(direct_steps == -2 && f.swipe == 0);
    s.item.n = 1; f.swipe = 1000; item_drag(s, f, 600 * MS);
    assert(steps == 1);
    direct = true;
    int trajectories = 0;
    for (float height : {360.f, 720.f, 1440.f})
    for (int tick : {8, 16}) {
        s.h = height; f = {}; steps = direct_steps = vibrations = 0;
        std::vector<uint64_t> at;
        for (int t = tick; t <= 1000; t += tick) {
            f.swipe += height * .00073f * tick;
            int before = direct_steps;
            item_drag(s, f, t * MS);
            if (direct_steps != before) at.push_back(t * MS);
        }
        assert(direct_steps == -9 && vibrations == 9);
        for (size_t i = 1; i < at.size(); ++i) assert(at[i] - at[i - 1] < 170 * MS);
        trajectories++;
    }
    float remainder = 27;
    assert(touch_item_swipe::steps(remainder, 720) == 0 && remainder == 27);
    remainder -= 40; assert(touch_item_swipe::steps(remainder, 720) == 0);
    remainder -= 50; assert(touch_item_swipe::steps(remainder, 720) == -1 && std::abs(remainder + 9) < .01f);
    remainder = std::numeric_limits<float>::infinity();
    assert(touch_item_swipe::steps(remainder, 720) == 0 && remainder == 0);
    State bar; Finger drag; drag.id = 7; direct = false; drag.moved = true; drag.swipe = 90;
    item_bar_drag_open(bar, drag); assert(!bar.bar_open);
    direct = true; drag.moved = false; item_bar_drag_open(bar, drag); assert(!bar.bar_open);
    drag.moved = true; drag.swipe_y = 100; item_bar_drag_open(bar, drag); assert(!bar.bar_open); // vertical/ammo gesture
    drag.swipe_y = 0; drag.done = true; item_bar_drag_open(bar, drag); assert(!bar.bar_open);
    drag.done = false; item_bar_drag_open(bar, drag); assert(bar.bar_open && bar.bar_finger == 7);
    drag.id = 9; item_bar_drag_open(bar, drag); assert(bar.bar_finger == 7); // keep the opening finger as owner
    int states = 0;
    for (bool mode : {false, true})
    for (bool editing : {false, true})
    for (bool touching : {false, true})
    for (bool locked : {false, true}) {
        floating = mode; s.edit = editing; s.stick_on = touching;
        s.run_free = s.run_lock = locked;
        sticks = locks = 0;
        ImDrawList draw; Layout layout;
        control_face(&draw, nullptr, layout, C_STICK, 1280, 720, s, 1);
        bool visible = !mode || editing || touching;
        assert(sticks == int(visible));
        if (visible && (editing || (!touching && !locked)))
            assert(last_base.x == 100 && last_base.y == 200);
        if (visible && !editing && (touching || locked))
            assert(last_base.x == s.bx && last_base.y == s.by);
        if (mode && !editing && !touching && locked) assert(locks == 1);
        states++;
    }
    const char* help = "On: the movement stick appears where your thumb lands near it and hides when you lift it. Off: it stays visible at its saved position.";
    assert(strstr(settings_text_zh(3, help), "松手后隐藏"));
    assert(strstr(settings_text_zh(3, help), "固定位置"));
    std::printf("Touch controls: continuous item swipe/release passed, %d sampled trajectories, %d stick display states passed\n", trajectories, states);
}
'''
    out = ROOT / 'build/touch-tests'
    out.mkdir(parents=True, exist_ok=True)
    unit = out / 'touch-controls.cpp'
    unit.write_text(prelude + swipe + bar_open + drawing + checks, encoding='utf-8')
    exe = out / 'touch-controls.exe'
    subprocess.run([args.cxx, '-std=c++20', '-O0', '-static', '-I' + str(ROOT / 'app_native'),
                    str(unit), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    main()

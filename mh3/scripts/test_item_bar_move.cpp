// Standalone: clang++ -std=c++20 -Iapp_native -I<SDL include> scripts/test_item_bar_move.cpp
#include "item_bar_move.h"
#include "settings_locale_zh.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(float a, float b) { return std::fabs(a - b) < .001f; }
static void inside(const SDL_FRect& f, const SDL_FRect& viewport) {
    assert(f.w > 0 && f.h > 0);
    assert(f.x >= viewport.x && f.y >= viewport.y);
    assert(f.x + f.w <= viewport.x + viewport.w + .001f);
    assert(f.y + f.h <= viewport.y + viewport.h + .001f);
}

int main() {
    const SDL_FRect viewport{80, 30, 1200, 720}, item{900, 560, 160, 140};
    const auto f = item_bar_move_frame(item, viewport, 720);
    inside(f, viewport);
    assert(near(f.x + f.w * .5f, item.x + item.w * .5f));
    assert(f.y + f.h < item.y);
    const auto moved = item_bar_move_frame({item.x - 100, item.y - 200, item.w, item.h}, viewport, 720);
    assert(near(moved.x, f.x - 100) && near(moved.y, f.y - 200));
    const auto fixed = item_bar_move_frame({800, 360, 160, 140}, viewport, 720);
    assert(near(fixed.x, moved.x) && near(fixed.y, moved.y));
    const auto restored = item_bar_move_frame(item, viewport, 720);
    assert(near(restored.x, f.x) && near(restored.y, f.y));
    for (float x : {-1000.f, 80.f, 1200.f, 3000.f}) {
        for (float y : {-1000.f, 30.f, 700.f, 3000.f})
            inside(item_bar_move_frame({x, y, item.w, item.h}, viewport, 720), viewport);
    }
    const SDL_FRect narrow{3, 7, 40, 20};
    inside(item_bar_move_frame(item, narrow, 720), narrow);
    const auto scaled = item_bar_move_frame({1800, 1120, 320, 280}, {160, 60, 2400, 1440}, 1440);
    assert(near(scaled.x, f.x * 2) && near(scaled.y, f.y * 2));
    assert(near(scaled.w, f.w * 2) && near(scaled.h, f.h * 2));
    assert(item_bar_move_frame({}, viewport, 720).w == 0);
    assert(item_bar_move_frame(item, {}, 720).w == 0);
    assert(item_bar_move_frame(item, viewport, 0).w == 0);
    assert(strcmp(settings_text_zh(3, "Move item bar"), "道具栏移动框") == 0);
    assert(strcmp(settings_text_zh(0, "Move item bar"), "Move item bar") == 0);
    std::puts("Item bar move frame: follow, release position, restore, bounds, scale and Chinese passed");
}

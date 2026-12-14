#include "mh3u_touch_layout.h"
#include "hunt_bars_avoidance.h"
#include <cassert>
#include <cstdio>
#include <limits>

int main() {
    using Port::Mh3u::Hud::MapTouchShift;
    const float map[4] = {304, 106, 400, 154};
    assert(MapTouchShift(false, 20.f/9, 520, 520, 1, map) == 0);
    assert(MapTouchShift(true, 0, 0, 0, 1, map) == 0);
    assert(MapTouchShift(true, std::numeric_limits<float>::quiet_NaN(), 0, 0, 1, map) == 0);
    assert(MapTouchShift(true, 5.f/3, 0, 0, 1, map) == 0);
    assert(MapTouchShift(true, 16.f/9, 0, 0, 1, map) == 0);
    const float jp = MapTouchShift(true, 20.f/9, 0, 0, 1, map);
    assert(jp > 88 && jp < 89);
    assert(map[0] - jp >= 200 && map[2] - jp <= 400 - .49f * 400 / (20.f/9) + .001f);
    const float small_map[4] = {348, 100, 400, 148};
    const float usa = MapTouchShift(true, 20.f/9, 520, 520, 1, small_map);
    assert(usa > 114 && usa < 115);
    assert(468 - usa >= 260);
    const float low_map[4] = {348, 170, 400, 218};
    assert(MapTouchShift(true, 20.f/9, 520, 520, 1, low_map) == 0);
    const float bars[4] = {300, 10, 500, 40}, overlapping[4] = {400, 5, 520, 30};
    const float beside[4] = {100, 5, 250, 30}, above[4] = {300, 0, 500, 9}, touching[4] = {500, 10, 520, 30};
    assert(hunt_bars_below_overlay(bars, overlapping, 0, 5) == 35);
    assert(hunt_bars_below_overlay(bars, overlapping, 50, 5) == 50);
    assert(hunt_bars_below_overlay(bars, beside, 0, 5) == 0);
    assert(hunt_bars_below_overlay(bars, above, 0, 5) == 0);
    assert(hunt_bars_below_overlay(bars, touching, 0, 5) == 0);
    std::puts("HUD avoidance: 15 checks passed (Japan 400px / USA wide / FPS overlap)");
}

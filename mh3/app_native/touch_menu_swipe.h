// Turn a finger drag into one menu-cursor step. Input buttons and the item bar keep their own paths.
#pragma once
#include <cstdint>

namespace touch_menu_swipe {
enum Direction { NONE, RIGHT, LEFT, DOWN, UP };

constexpr Direction step(float& x, float& y, float distance, std::uint64_t now, std::uint64_t& next,
                         unsigned queued, std::uint64_t interval) {
    if (distance <= 0) return NONE;
    const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if ((ax > ay ? ax : ay) < distance) return NONE;
    const bool horizontal = ax > ay;
    const Direction out = horizontal ? (x > 0 ? RIGHT : LEFT) : (y > 0 ? DOWN : UP);
    x = y = 0;  // A fast drag never queues its excess distance for later.
    if (now < next || queued >= 2) return NONE;
    next = now + interval;
    return out;
}

static_assert([] {
    float x = 20, y = 0;
    std::uint64_t next = 0;
    return step(x, y, 10, 1, next, 0, 170) == RIGHT && x == 0 && y == 0 && next == 171 &&
           step(x, y, 10, 2, next, 0, 170) == NONE;
}());
}  // namespace touch_menu_swipe

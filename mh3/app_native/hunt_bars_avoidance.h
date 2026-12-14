#pragma once
#include <algorithm>

inline float hunt_bars_below_overlay(const float bars[4], const float plate[4], float below, float margin) {
    return bars[0] < plate[2] && bars[2] > plate[0] && bars[1] < plate[3] && bars[3] > plate[1]
        ? std::max(below, plate[3] + margin) : below;
}

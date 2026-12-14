#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Port::Mh3u::Hud {
// A zero width is the original 400-pixel framebuffer, also used by the Japanese build.
inline float MapTouchShift(bool enabled, float aspect, std::uint32_t wide, std::uint32_t edge, float size, const float box[4]) {
    if (!enabled || !std::isfinite(aspect) || aspect <= 0.0f || !std::isfinite(size) || size <= 0.0f) return 0.0f;
    const float width = wide ? static_cast<float>(wide) : 400.0f;
    const float column = 0.49f * width / aspect;
    const float out = edge ? (static_cast<float>(edge) - 400.0f) * 0.5f : 0.0f;
    const float ax = (width - 400.0f) * 0.5f + out + 400.0f, ay = 0.55f * 240.0f;
    const float left = ax + (box[0] - 400.0f) * size, right = ax + (box[2] - 400.0f) * size;
    const float top = ay + (box[1] - ay) * size, bottom = ay + (box[3] - ay) * size;
    const float need = right - (width - column);
    return need > 0.0f && top < 0.51f * 240.0f && bottom > 0.15f * 240.0f && left - need >= 0.5f * width ? need : 0.0f;
}
}

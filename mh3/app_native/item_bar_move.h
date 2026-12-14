#pragma once
#include <SDL3/SDL_rect.h>
#include <algorithm>

// The editor's drag handle follows the actual HUD bounds; position and saving stay with the HUD editor.
inline SDL_FRect item_bar_move_frame(const SDL_FRect& item, const SDL_FRect& viewport, float screen_height) {
    if (!(item.w > 0 && item.h > 0 && viewport.w > 0 && viewport.h > 0 && screen_height > 0)) return {};
    const float w = std::min(.24f * screen_height, viewport.w);
    const float h = std::min(.055f * screen_height, viewport.h);
    return {std::clamp(item.x + (item.w - w) * .5f, viewport.x, viewport.x + viewport.w - w),
            std::clamp(item.y - h - .006f * screen_height, viewport.y, viewport.y + viewport.h - h), w, h};
}

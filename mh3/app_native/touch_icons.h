#pragma once

#include <string>
#include <vector>

inline constexpr int kTouchIconImageName = 48;
inline constexpr int kTouchIconChoiceCount = 16;  // default plus fifteen GU-style built-ins

struct TouchIconSelection {
    int builtin;
    char image[kTouchIconImageName];
};
struct TouchIconButton {
    const char* key;
    const char* label;
};
enum class TouchIconGlyph {
    Attack, Dodge, Shield, Burst, Target, Camera, Menu, Map, Settings, Sheathe, Run, Crosshair, Shot, Bow, Lock
};

int touch_icon_button_count();
const TouchIconButton* touch_icon_button(int index);
bool touch_icon_button_supported(const char* key);
int touch_icon_builtin_count();
const char* touch_icon_choice_name(int choice);
bool touch_icon_choice_glyph(int choice, TouchIconGlyph* glyph);
bool touch_icon_image_name_valid(const char* name);

// Layout-backed state and the existing profile image folder; callers remain on the UI thread.
bool touch_icon_get(const char* key, int* choice, std::string* image);
bool touch_icon_set(const char* key, int choice, const std::string& image);
void touch_icon_refresh_images();
const std::vector<std::string>& touch_icon_images();

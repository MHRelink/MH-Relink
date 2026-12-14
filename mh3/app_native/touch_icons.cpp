#include "touch_icons.h"

#include <cstring>

namespace {
constexpr TouchIconButton kButtons[] = {
    {"heavy", "Heavy attack"}, {"light", "Light attack"}, {"dodge", "Evade"},
    {"sheathe", "Sheathe"}, {"guard", "Guard / dash"}, {"camera", "Camera"},
    {"target", "Target"}, {"zr", "Kick"}, {"start", "Menu"}, {"run_button", "Run"},
    {"ammo_up", "Next ammo"}, {"map_toggle", "Map"}, {"dpad_hunt", "D-pad"},
    {"settings", "Settings"}, {"combo1", "Combined button 1"}, {"combo2", "Combined button 2"},
    {"combo3", "Combined button 3"}, {"combo4", "Combined button 4"}, {"combo5", "Combined button 5"},
    {"combo6", "Combined button 6"}, {"ammo_down", "Previous ammo"}, {"lock_on", "Lock-on"},
    {"screen", "Touch screen"}, {"town", "Town actions"}, {"select_hunt", "SELECT"},
};
struct Builtin { const char* name; TouchIconGlyph glyph; };
constexpr Builtin kBuiltins[] = {
    {"Sword", TouchIconGlyph::Attack}, {"Dodge", TouchIconGlyph::Dodge}, {"Shield", TouchIconGlyph::Shield},
    {"Burst", TouchIconGlyph::Burst}, {"Target", TouchIconGlyph::Target}, {"Camera", TouchIconGlyph::Camera},
    {"Menu", TouchIconGlyph::Menu}, {"Map", TouchIconGlyph::Map}, {"Settings", TouchIconGlyph::Settings},
    {"Sheathe", TouchIconGlyph::Sheathe}, {"Run", TouchIconGlyph::Run}, {"Crosshair", TouchIconGlyph::Crosshair},
    {"Shot", TouchIconGlyph::Shot}, {"Bow", TouchIconGlyph::Bow}, {"Lock", TouchIconGlyph::Lock},
};
constexpr bool equal(const char* a, const char* b) {
    while (*a && *b && *a == *b) ++a, ++b;
    return *a == *b;
}
constexpr bool unique_button_keys() {
    for (int i = 0; i < static_cast<int>(sizeof kButtons / sizeof *kButtons); ++i)
        for (int j = i + 1; j < static_cast<int>(sizeof kButtons / sizeof *kButtons); ++j)
            if (equal(kButtons[i].key, kButtons[j].key)) return false;
    return true;
}
constexpr size_t text_length(const char* text) { size_t n = 0; while (text[n]) ++n; return n; }
constexpr bool valid_image_name(const char* name) {
    if (!name || !*name || name[0] == '.') return false;
    size_t length = 0;
    for (const char* p = name; *p; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (++length >= kTouchIconImageName ||
            !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
            return false;
    }
    auto ends_with = [&](const char* extension) {
        const size_t n = text_length(extension);
        if (length <= n) return false;
        const char* suffix = name + length - n;
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = static_cast<unsigned char>(suffix[i]);
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (c != extension[i]) return false;
        }
        return true;
    };
    return ends_with(".png") || ends_with(".bmp") || ends_with(".jpg") ||
           ends_with(".jpeg") || ends_with(".webp") || ends_with(".gif");
}
static_assert(sizeof kBuiltins / sizeof *kBuiltins + 1 == kTouchIconChoiceCount);
static_assert(unique_button_keys());
static_assert(valid_image_name("icon.png"));
static_assert(valid_image_name("icon.JPEG"));
static_assert(!valid_image_name("../icon.png"));
static_assert(!valid_image_name("icon.png/other"));
static_assert(!valid_image_name(".hidden.png"));
}  // namespace

int touch_icon_button_count() { return static_cast<int>(sizeof kButtons / sizeof *kButtons); }
const TouchIconButton* touch_icon_button(int index) {
    return index >= 0 && index < touch_icon_button_count() ? &kButtons[index] : nullptr;
}
bool touch_icon_button_supported(const char* key) {
    if (!key) return false;
    for (const auto& button : kButtons) if (std::strcmp(button.key, key) == 0) return true;
    return false;
}
int touch_icon_builtin_count() { return static_cast<int>(sizeof kBuiltins / sizeof *kBuiltins); }
const char* touch_icon_choice_name(int choice) {
    return choice == 0 ? "Default icon" : choice > 0 && choice < kTouchIconChoiceCount ? kBuiltins[choice - 1].name : "";
}
bool touch_icon_choice_glyph(int choice, TouchIconGlyph* glyph) {
    if (!glyph || choice <= 0 || choice >= kTouchIconChoiceCount) return false;
    *glyph = kBuiltins[choice - 1].glyph;
    return true;
}
bool touch_icon_image_name_valid(const char* name) { return valid_image_name(name); }

// MH3G Japan ACG, code SHA-1 e423ebb70e0fc07827597db25eee472f71a97bb7.
// State, GUI and camera addresses for the Japanese profile. Unknown globals fail closed.
#pragma once

#include <cstdint>

namespace Port::Mh3u::Jpn {

inline constexpr std::uint64_t kTitle = 0x0004000000048100ull;

// getDTI slot 5 checked against all 218 classes in this release. The two USA language menus are absent.
constexpr std::uint32_t UsaVtable(std::uint32_t vtable) {
    if (vtable >= 0x00b41c7c && vtable <= 0x00b49f64) return vtable + 0xb050;
    if (vtable >= 0x00b4a7c4 && vtable <= 0x00b53fe8) return vtable + 0xb05c;
    if (vtable >= 0x00b540f8 && vtable <= 0x00b551dc) return vtable + 0xb16c;
    if (vtable >= 0x00b552ec && vtable <= 0x00b5ed0c) return vtable + 0xb27c;
    return 0;
}

// Singleton globals confirmed in title and village memory snapshots; unknown entries fail closed.
constexpr std::uint32_t Global(std::uint32_t usa) {
    switch (usa) {
    case 0x00ca8910: return 0x00c9e860;  // sArea
    case 0x00ca898c: return 0x00c9e8dc;  // sUnit
    case 0x00c406a0: return 0x00c36808;  // sID
    case 0x00c40738: return 0x00c368a0;  // sPlayer
    case 0x00c3b978: return 0x00c31ae0;  // sGame
    case 0x00c3ba80: return 0x00c31be8;  // land camera heights (6 entries, config/shifts/mh3g_jpn_acg.txt)
    case 0x00ca8914: return 0x00c9e864;  // sCamera
    case 0x00ca8924: return 0x00c9e874;  // screen numbers
    default: return 0;
    }
}

struct GuiHook {
    const char* name;
    std::uint32_t address;
};
inline constexpr GuiHook kGuiHooks[] = {
    {"mh3u:uGUI::draw", 0x00540b58},
    {"mh3u:cGUIInstance::draw", 0x00294504},
    {"mh3u:nGUI::Draw::begin", 0x00530ff8},
};

}  // namespace Port::Mh3u::Jpn

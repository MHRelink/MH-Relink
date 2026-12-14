// The screen shortcut keeps an expanded D-pad available in game menus too.
#pragma once

namespace touch_dpad_shortcut {
constexpr bool keep_in_menus(bool enabled, bool expanded) { return enabled && expanded; }
}  // namespace touch_dpad_shortcut

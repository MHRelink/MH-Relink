#pragma once

#include <string>

inline constexpr int kTouchTemplateCount = 40;

// Named, portable snapshots independent of the ten active control-profile slots.
void touch_templates_refresh();
bool touch_template_info(int slot, std::string& name);
bool touch_template_save(int slot, const std::string& name);
bool touch_template_apply(int slot);
bool touch_template_clear(int slot);

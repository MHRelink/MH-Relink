// Visibility of the screen button that expands or collapses the touch D-pad.
void rows_controls_touch_dpad(std::vector<Row>& r) {
    Row row;
    row.id = "touch.dpad_shortcut", row.title = tr("D-pad shortcut button"), row.key = "show_dpad_shortcut_button";
    row.value = tr(s.draft.dpad_shortcut ? "On" : "Off");
    row.toggle = s.draft.dpad_shortcut;
    row.adjust = [](int d) { s.draft.dpad_shortcut = d > 0; };
    row.activate = []() { s.draft.dpad_shortcut = !s.draft.dpad_shortcut; };
    r.push_back(std::move(row));
}
void reset_controls_touch_dpad() { s.draft.dpad_shortcut = defaults().dpad_shortcut; }

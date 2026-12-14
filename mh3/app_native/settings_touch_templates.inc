int s_touch_template = 1;
std::string s_touch_template_arm, s_touch_template_said;

void touch_templates_row(std::vector<Row>& r) {
    action(r, "touch.templates", tr("Custom touch templates"), []() {
        s_touch_template_said.clear(), s_touch_template_arm.clear();
        touch_templates_refresh();
        push(View::TouchTemplates, "tt.1");
    });
    r.back().help = tr("Save and apply up to 40 named touch layouts separately from the ten active control profiles. Templates include button images, HUD positions and combined buttons.");
}
MENU_ENTRY("controls/touch", 72, touch_templates_row);
void touch_template_rows(std::vector<Row>& r) {
    for (int n = 1; n <= kTouchTemplateCount; ++n) {
        std::string name;
        const bool saved = touch_template_info(n, name);
        action(r, "tt." + std::to_string(n), fmt("Template %d", n), [n]() {
            s_touch_template = n, s_touch_template_arm.clear(), s_touch_template_said.clear();
            push(View::TouchTemplateSlot, "tts.save");
        });
        r.back().value = saved ? name : tr("Empty");
    }
    note(r, "tt.where", tr("Each template is stored separately from the active control profiles and can be applied without replacing another slot."));
    action(r, "tt.back", tr("Back"), []() { s_touch_template_arm.clear(); pop(); });
    r.back().arrow = false;
}
std::string touch_template_title(int n) {
    std::string name;
    if (!touch_template_info(n, name)) name = tr("Empty");
    return fmt(tr("Template %d/40: %s"), n, name.c_str());
}
void touch_template_slot_rows(std::vector<Row>& r) {
    const int n = s_touch_template;
    std::string name;
    const bool saved = touch_template_info(n, name);
    if (!saved) name = fmt(tr("Template %d"), n);
    note(r, "tts.name", name);
    const bool save_armed = s_touch_template_arm == "save";
    action(r, "tts.save", tr(saved && save_armed ? "Tap again to replace it" : "Save current layout to this slot"), [n, saved, name]() {
        if (saved && s_touch_template_arm != "save") {
            s_touch_template_arm = "save";
            return;
        }
        s_touch_template_arm.clear();
        open_keyboard(tr("Template name"), name, KB_ANY, 96, tr("Enter a template name on one line."),
                      [n](const std::string& typed, std::string& error) {
                          if (!touch_template_save(n, typed)) {
                              error = tr("Could not save this template. Check that the files folder is writable and try again.");
                              return false;
                          }
                          s_touch_template_said = fmt(tr("Saved template %d/40: %s"), n, typed.c_str());
                          return true;
                      });
    });
    r.back().arrow = false;
    r.back().help = tr("Saves a complete copy of the current layout, its button images, HUD positions and combined-button settings in this template slot.");
    if (saved) {
        const bool apply_armed = s_touch_template_arm == "apply";
        action(r, "tts.apply", tr(apply_armed ? "Tap again to apply this template" : "Apply selected template"), [n, name]() {
            if (s_touch_template_arm != "apply") {
                s_touch_template_arm = "apply";
                return;
            }
            s_touch_template_arm.clear();
            s_touch_template_said = touch_template_apply(n)
                                        ? fmt(tr("Applied template %d/40: %s"), n, name.c_str())
                                        : tr("Could not apply this template. Check its file and the files folder, then try again.");
        });
        r.back().arrow = false;
        r.back().help = tr("Applies this snapshot to the currently active control profile. Other profiles and templates are unchanged.");
        const bool clear_armed = s_touch_template_arm == "clear";
        action(r, "tts.clear", tr(clear_armed ? "Tap again to empty it" : "Clear"), [n]() {
            if (s_touch_template_arm != "clear") {
                s_touch_template_arm = "clear";
                return;
            }
            s_touch_template_arm.clear();
            s_touch_template_said = tr(touch_template_clear(n) ? "Template cleared." : "Could not clear this template.");
        });
        r.back().arrow = false;
    }
    if (!s_touch_template_said.empty()) note(r, "tts.said", s_touch_template_said);
    action(r, "tts.back", tr("Back"), []() { s_touch_template_arm.clear(); pop(); });
    r.back().arrow = false;
}

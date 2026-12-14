int s_touch_icon_button = 0;
std::string s_touch_icon_said;

void touch_icons_row(std::vector<Row>& r) {
    action(r, "touch.icons", tr("Touch button icons"), []() {
        touch_icon_refresh_images();
        s_touch_icon_said.clear();
        push(View::TouchIcons, "ti.0");
    });
    r.back().help = tr("Choose a default, built-in or custom image icon for each touch button. Original 3U button pictures keep priority.");
}
[[maybe_unused]] const bool menu_entry_touch_icons = menu_entry("controls/touch", 74, touch_icons_row);

void touch_icon_rows(std::vector<Row>& r) {
    for (int i = 0; i < touch_icon_button_count(); ++i) {
        const TouchIconButton* button = touch_icon_button(i);
        int choice = 0;
        std::string image;
        touch_icon_get(button->key, &choice, &image);
        action(r, std::string("ti.") + button->key, tr(button->label), [i]() {
            s_touch_icon_button = i;
            s_touch_icon_said.clear();
            touch_icon_refresh_images();
            push(View::TouchIconEdit, "tie.default");
        });
        r.back().value = !image.empty() ? image : tr(touch_icon_choice_name(choice));
    }
    note(r, "ti.defaultnote", tr("Default keeps the original 3U icon. A button image assigned in the layout editor takes priority."));
    action(r, "ti.back", tr("Back"), []() { pop(); });
    r.back().arrow = false;
}

void touch_icon_edit_rows(std::vector<Row>& r) {
    const TouchIconButton* button = touch_icon_button(s_touch_icon_button);
    if (!button) return;
    int current = 0;
    std::string image;
    touch_icon_get(button->key, &current, &image);
    header(r, "tie.button", tr(button->label));
    if (!s_touch_icon_said.empty()) note(r, "tie.notice", s_touch_icon_said);
    auto save = [button](int choice, const std::string& custom) {
        s_touch_icon_said = tr(touch_icon_set(button->key, choice, custom)
                                   ? "Icon saved to the current layout."
                                   : "Could not save this icon. The previous icon was kept.");
    };
    action(r, "tie.default", tr("Default icon"), [save]() { save(0, {}); });
    r.back().current = current == 0 && image.empty();
    for (int choice = 1; choice < kTouchIconChoiceCount; ++choice) {
        action(r, std::string("tie.builtin.") + std::to_string(choice), tr(touch_icon_choice_name(choice)), [save, choice]() { save(choice, {}); });
        r.back().current = current == choice && image.empty();
    }
    action(r, "tie.import", tr("Import button images"), []() { app_call_activity("importPictures"); });
    r.back().help = tr("Imports PNG or BMP files into the existing touch-button images folder. Return here and refresh the list to assign one as an icon.");
    action(r, "tie.refresh", tr("Refresh custom images"), []() { touch_icon_refresh_images(); });
    r.back().arrow = false;
    const auto& images = touch_icon_images();
    if (images.empty()) {
        note(r, "tie.none", tr("No custom images found. Import a picture, then refresh this list."));
    } else {
        note(r, "tie.custom", tr("Custom image"));
        for (const std::string& name : images) {
            action(r, std::string("tie.image.") + name, name, [save, name]() { save(0, name); });
            r.back().current = image == name;
        }
    }
    action(r, "tie.back", tr("Back"), []() { s_touch_icon_said.clear(); pop(); });
    r.back().arrow = false;
}

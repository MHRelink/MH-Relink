// Independent switch for drag-to-step navigation in game menus and shops.
void rows_controls_touch_swipe(std::vector<Row>& r) {
    Row row;
    row.id = "touch.menu_swipe", row.title = tr("Swipe in menus"), row.key = "show_menu_swipe";
    row.value = tr(s.draft.menu_swipe ? "On" : "Off");
    row.toggle = s.draft.menu_swipe;
    row.adjust = [](int d) { s.draft.menu_swipe = d > 0; };
    row.activate = []() { s.draft.menu_swipe = !s.draft.menu_swipe; };
    r.push_back(std::move(row));
}
void reset_controls_touch_swipe() { s.draft.menu_swipe = defaults().menu_swipe; }

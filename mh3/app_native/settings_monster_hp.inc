// Multiplayer > Monster health (MHGU's [Monster HP] rows, mh3n port/src/mh3u_online.cpp): the large monsters' health in
// Port Tanzia's quests by the number of hunters on the quest, from the next quest on; in someone else's port its
// host's values are used (the host sends them to the others: only between players of this app)
std::string factor_text(const std::string& v) {
    const float f = std::strtof(v.c_str(), nullptr);
    return fmt("x%.2f", f >= 0.05f && f <= 20.0f ? f : 1.0f);
}
void add_factor(std::vector<Row>& rows, const char* id, const std::string& name, std::string* value, const char* key,
                const std::string& help) {
    Row r;
    r.id = id, r.title = name, r.key = key;
    r.value = factor_text(*value);
    r.number = true;
    r.adjust = [value](int d) {
        float f = std::strtof(value->c_str(), nullptr);
        if (!(f >= 0.05f && f <= 20.0f)) f = 1.0f;
        f = std::clamp(std::round((f + 0.05f * d) * 20.0f) / 20.0f, 0.05f, 20.0f);
        *value = fmt("%.2f", f);
    };
    r.help = help;
    rows.push_back(std::move(r));
}
std::string monster_health_summary() {
    const Draft& c = s.draft;
    bool game = true;
    for (const std::string& f : c.monster_hp) game = game && factor_text(f) == "x1.00";
    if (game) return en_es("The game's", "La del juego");
    return factor_text(c.monster_hp[0]) + " " + factor_text(c.monster_hp[1]) + " " + factor_text(c.monster_hp[2]) + " " +
           factor_text(c.monster_hp[3]);
}
MENU_PAGE("multiplayer/health", "Monster health", "multiplayer", 45, [] { return game_has("monster_hp_1"); }, [](Row& r) {
    r.value = monster_health_summary();
    r.help = settings_chinese() ? settings_help_zh("monster_hp") : en_es("The health of the large monsters in Port Tanzia's quests, by the number of hunters on the quest.",
                   "La vida de los monstruos grandes en las misiones de Puerto Tanzia, según la cantidad de cazadores en la misión.");
});
void rows_multiplayer_health_10(std::vector<Row>& r) {
    Draft& c = s.draft;
    const std::string help = settings_chinese() ? settings_help_zh("monster_hp") : en_es(
        "The health of the large monsters in Port Tanzia's quests (Low, High and G Rank, the Arena, challenges and events) "
        "when this many hunters set off on the quest: x1.00 is the game's, x2.00 twice as much. It applies from the next "
        "quest on. In someone else's port its host's values are used, so everyone fights the same monster (only between "
        "players of this app). Moga's quests in Moga keep the game's; one played from Port Tanzia gets Moga quests in the port first.",
        "La vida de los monstruos grandes en las misiones de Puerto Tanzia (rango bajo, alto y G, la Arena, desafíos y "
        "eventos) cuando salen a la misión tantos cazadores: x1.00 es la del juego, x2.00 el doble. Se aplica desde la "
        "próxima misión. En el puerto de otro se usan los valores de su anfitrión, así todos pelean contra el mismo "
        "monstruo (solo entre jugadores de esta app). Las misiones de Moga en Moga quedan como en el juego; una jugada desde Puerto Tanzia lleva primero Misiones de Moga en el puerto.");
    static const char* const ids[] = {"net.hp1", "net.hp2", "net.hp3", "net.hp4"};
    static const char* const keys[] = {"monster_hp_1", "monster_hp_2", "monster_hp_3", "monster_hp_4"};
    for (int i = 0; i < 4; ++i)
        add_factor(r, ids[i], i == 0 ? en_es("1 hunter", "1 cazador") : fmt(en_es("%d hunters", "%d cazadores"), i + 1),
                   &c.monster_hp[i], keys[i], help);
    if (is_on(c.village_in_hub))
        add_factor(r, "net.hpvillage", en_es("Moga quests in the port", "Misiones de Moga en el puerto"), &c.monster_hp_village, "monster_hp_village",
                   settings_chinese() ? settings_help_zh("monster_hp_village") : en_es("A Moga quest played from Port Tanzia first multiplies the large monsters' health by this, then by the factor for its hunters.",
                         "Una misión de Moga jugada desde Puerto Tanzia primero multiplica la vida de los monstruos grandes por este valor, y después por el de sus cazadores."));
}
void reset_multiplayer_health_10() {
    const Draft d = defaults();
    for (int i = 0; i < 4; ++i) s.draft.monster_hp[i] = d.monster_hp[i];
    s.draft.monster_hp_village = d.monster_hp_village;
}
MENU_ENTRY("multiplayer/health", 10, rows_multiplayer_health_10, reset_multiplayer_health_10);

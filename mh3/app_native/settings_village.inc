// (MHGU's VillageQuestsInHub, mh3n port/src/mh3u_online.cpp): L or R on a level's list at the counter switches its quests;
// on as MHGU's comes
void rows_multiplayer_44(std::vector<Row>& r) {
    if (!game_has("village_in_hub")) return;
    add_switch(r, "net.village", en_es("Moga quests in Port Tanzia", "Misiones de Moga en Puerto Tanzia"), &s.draft.village_in_hub, "village_in_hub");
    r.back().help = settings_chinese() ? settings_help_zh("village_in_hub") : en_es("In Port Tanzia, L or R on a level's quest list at the counter shows that level's Moga village quests your save has unlocked, to play them with others; L or R again, the port's. Those who join one need nothing more. Their monsters' health: Monster health.",
                          "En Puerto Tanzia, L o R en la lista de misiones de un nivel en el mostrador muestra las misiones de la aldea Moga de ese nivel que tu partida tiene desbloqueadas, para jugarlas con otros; L o R otra vez, las del puerto. Los que se unen no necesitan nada más. La vida de sus monstruos: Vida de los monstruos.");
}
void reset_multiplayer_44() { s.draft.village_in_hub = defaults().village_in_hub; }
MENU_ENTRY("multiplayer", 44, rows_multiplayer_44, reset_multiplayer_44);

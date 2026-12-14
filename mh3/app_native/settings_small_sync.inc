// (MHGU's SyncSmallMonsters, mh3n port/src/mh3u_online.cpp): the small monsters of an area the same for every hunter in
// it; on as MHGU's comes
void rows_multiplayer_46(std::vector<Row>& r) {
    if (!game_has("sync_small_monsters")) return;
    add_switch(r, "net.small_sync", en_es("Sync small monsters", "Sincronizar monstruos chicos"), &s.draft.sync_small_monsters,
               "sync_small_monsters");
    r.back().help = settings_chinese() ? settings_help_zh("sync_small_monsters") : en_es(
        "In a quest with others, the small monsters of an area are run by the first hunter there and the others see the "
        "same ones in the same places (the game runs them on each console apart). Everyone needs this on.",
        "En una misión con otros, los monstruos chicos de una zona los mueve el primer cazador que llega y los demás ven "
        "los mismos en los mismos lugares (el juego los mueve aparte en cada consola). Todos necesitan esto activado.");
}
void reset_multiplayer_46() { s.draft.sync_small_monsters = defaults().sync_small_monsters; }
MENU_ENTRY("multiplayer", 46, rows_multiplayer_46, reset_multiplayer_46);

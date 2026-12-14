#include "settings_locale_zh.h"
#include <cassert>
#include <cstdio>

int main() {
    const char* titles[] = {
        "Monster health", "The game's", "1 hunter", "%d hunters", "Moga quests in the port",
        "Moga quests in Port Tanzia", "Sync small monsters", "Eat and drink faster",
        "As Speed Eating", "Faster still", "Mipmaps", "Move the HUD for touch"
    };
    for (const char* text : titles) {
        assert(strcmp(settings_text_zh(3, text), text) != 0);
        assert(strcmp(settings_text_zh(0, text), text) == 0);
    }
    const char* keys[] = {
        "monster_hp", "monster_hp_village", "village_in_hub", "sync_small_monsters", "eat_fast", "Mipmaps", "MoveHUD"
    };
    for (const char* key : keys) {
        const char* help = settings_help_zh(key);
        assert(help && *help);
        assert(static_cast<unsigned char>(*help) >= 0x80);
    }
    assert(strstr(settings_text_zh(3, "%d hunters"), "%d"));
    assert(strstr(settings_help_zh("MoveHUD"), "地图"));
    std::puts("Feature Chinese: 40 checks passed (titles, explanations, format specifiers)");
}

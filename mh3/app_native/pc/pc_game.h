// The shared PC launcher supports the USA MH3U release and the verified Japan ACG MH3G release.
#pragma once

#include <string>

#define PC_GAME "MH3U"
#define PC_GAME_TITLE "Monster Hunter 3 Ultimate / 3G"
#define PC_GAME_REPO "3u-native"

struct PcGameInfo {
    unsigned long long title_id;
    const char* program;
    const char* update_program;
    const char* save_title;
    const char* extdata;
    const char* jksm;
    const char* app_name;
    const char* title;
    const char* region_en;
    const char* region_zh;
    const char* library;
    const char* library_id;
    bool widescreen;
    bool presence;
    bool touch_actions;
    bool weapon_tree;
    bool pad_actions;
    bool kick;
    bool town_actions;
    bool item_shortcuts;
    bool item_pouch_key;
    bool item_bar;
};

const PcGameInfo& pc_game_info(unsigned long long program_id = 0);
void pc_game_set_active(unsigned long long program_id);
bool pc_game_title(unsigned long long low);

constexpr bool kPcGameHasUpdate = false;
constexpr unsigned char kPcGameSaveMetadata[16] = {0, 0, 4, 0, 0x20, 0, 0, 0, 0x20, 0, 0, 0, 1, 0, 0, 0};
constexpr unsigned long long kPcGameSystemSize = 12288, kPcGameUserSize = 35328;
constexpr const char* kPcOtherSaveTitles[] = {"00126300", "00126100", "0011d700"};
constexpr const char* kPcOtherExtdata[] = {"00001263", "00001261", "000011d7"};
constexpr const char* kPcGameRomfsTop[] = {"arc", "quest", "sound", "pop", "movie", "GUI", "system", "LtUserShader"};

std::string pc_game_describe(const std::string& path, unsigned long long* program = nullptr);
std::string pc_game_prepare(const std::string& base, const std::string& update, const std::string& folder);

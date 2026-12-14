// Adapted from khorne-hub/3u-native 4762faf (GPL-3.0); independent feature.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <fmt/format.h>
#include "mh3u_village.h"
namespace Port::Mh3uVillage {
using namespace Mh3uFeatureGame;
namespace {
constexpr u32 SGAME = 0x00c3b978;            // sGame*: + 0x44 (s32) the quest chosen and played
// Moga's quests at Port Tanzia's counter
constexpr u32 SGAME_PORT = 0x41;           // u8: 1 in Port Tanzia (0x0058e194), 0 in Moga: the quests' lists follow it
constexpr u32 SLOBBY = 0x00c406c0;         // sLobby*: + 0x6248 the counter's list (+ 0x12 the level, + 0x18 how many)
constexpr u32 LOBBY_LIST = 0x6248, LIST_LEVEL = 0x12, LIST_COUNT = 0x18, LIST_QUESTS = 0x1a;
// (the block's + 0 u8: 1 the levels, 3 a level's list; + 1 u8: 1 a quest's card over it; + 0x2c the page shown, + 0x2e
// how many; + 0x1ac the page to go to, 0xff none: the list's step (0x005d7798) makes that page 8 frames later, as the
// D-pad's left and right do)
constexpr u32 LIST_SCREEN = 0x0, LIST_CARD = 0x1, LIST_PAGE = 0x2c, LIST_GO_PAGE = 0x1ac;
constexpr u32 SAPPPAD = 0x00c1bcb0;        // sAppPad*: + 0xdc the buttons pressed this frame (L 0x8, R 0x80)
constexpr u32 PAD_PRESSED = 0xdc, PAD_L = 0x8, PAD_R = 0x80;

struct State {
    Platform* platform = nullptr;
    LogFn log = nullptr;
    bool village_in_hub = true, view_moga = false, remake = false;
};
State st;
void Log(const std::string& line) {
    if (st.log != nullptr) st.log(line);
}

}  // namespace
void Reset() { st = State{}; }
void Install(Platform* platform, LogFn log) { st.platform = platform; st.log = log; }
bool SetOption(const std::string& key, const std::string& value) {
    if (key != "village_in_hub") return false;
    st.village_in_hub = IsOn(value);
    if (!st.village_in_hub && st.view_moga) st.view_moga = false, st.remake = true;
    return true;
}
void ListBuild(RCtx* ctx, RFunc original) {
    // (0x00614bbc(?, list, page, ?): the counter's list of a level, a page of 8, from sQuest's lists of the port's or
    // Moga's quests as sGame + 0x41 says (0x00632650 how many, 0x0062b63c which, the save's unlocks of that town): with
    // Moga's shown, it is made as Moga's counter makes it)
    const u32 game = rd32(ctx, Address(SGAME));
    const bool moga = st.village_in_hub && st.view_moga && HeapPointer(game) && rd8(ctx, game + SGAME_PORT) == 1;
    if (!moga) {
        original(ctx);
        return;
    }
    const u32 list = ctx->r[1];
    wr8(ctx, game + SGAME_PORT, 0);
    original(ctx);
    wr8(ctx, game + SGAME_PORT, 1);
    if (HeapPointer(list)) {
        const u16 n = rd16(ctx, list + LIST_COUNT);
        Log(fmt::format("Moga quests: the counter's level {} list made of Moga's: {} on this page{}", rd16(ctx, list + LIST_LEVEL) + 1,
                        n, n ? fmt::format(", the first {}", rd16(ctx, list + LIST_QUESTS)) : std::string()));
    }
}

void Frame(RCtx* ctx) {
    const Place place = CurrentPlace(ctx);
    if (place == PORT && (st.village_in_hub || st.remake)) {
        // L or R on a level's list at the counter (the receptionist's talk with the touch screen's list over the talk
        // box; not on its card, where the cursor's quest is taken, nor on the levels, where nothing would show it: L and R
        // do nothing there in the game, the D-pad changes the rank's tab)
        // switches between the port's quests and Moga's: the list made again from its first page by the game's own page
        // change, and the next levels' lists the same until the hunter leaves the port
        const u32 pad = rd32(ctx, Address(SAPPPAD));
        const u32 pressed = HeapPointer(pad) ? rd32(ctx, pad + PAD_PRESSED) : 0;
        const u32 lobby = rd32(ctx, Address(SLOBBY));
        const u32 list = HeapPointer(lobby) ? lobby + LOBBY_LIST : 0;
        if ((pressed & (PAD_L | PAD_R)) || st.remake) {
            const Hooks::GameState gs = Mh3u::State();
            const bool shown = list != 0 && gs.touch_menu == 1 && gs.touch_menu_place == 4 && rd8(ctx, list + LIST_SCREEN) == 3 &&
                               rd8(ctx, list + LIST_CARD) == 0;
            if (shown) {
                if (!st.remake) st.view_moga = !st.view_moga;
                // (the list's names are drawn again only for another page than the one shown: from the first page, the
                // shown one is made the second for those frames)
                if (rd16(ctx, list + LIST_PAGE) == 0) wr16(ctx, list + LIST_PAGE, 1);
                wr16(ctx, list + LIST_GO_PAGE, 0);
                Log(fmt::format("Moga quests: the counter shows {} quests", st.view_moga ? "Moga's" : "the port's"));
            }
            st.remake = false;
        }
    } else if (place != PORT && place != OTHER && st.view_moga) {
        st.view_moga = false;  // (out of the port: its own quests the next time)
    }
}

}  // namespace Port::Mh3uVillage

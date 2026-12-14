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
#include "mh3u_small_sync.h"
namespace Port::Mh3uSmallSync {
using namespace Mh3uFeatureGame;
namespace {
constexpr u32 SGAME = 0x00c3b978;            // sGame*: + 0x44 (s32) the quest chosen and played
constexpr u32 SENEMY = 0x00c1bff8;           // sEnemy*: 32 monster slots at +0x14
constexpr u32 SPLAYER = 0x00c40738;          // sPlayer*: the hunters' units, 8 slots at +0x20
constexpr u32 ENEMY_SLOTS = 0x14, ENEMY_SLOT_COUNT = 32, UNIT_KIND = 0x04;
constexpr u32 SPLAYER_UNITS = 0x20;
constexpr std::uint8_t MESSAGE_GAME = 3;
constexpr std::uint32_t CLAIM_MAGIC = 0x59534d34;  // "4MSY": a small monsters' claim (MH4U's layout, the game byte 3)
constexpr u32 STATUS = 0xd60;              // a monster's status block (in the unit)
constexpr u32 ST_NET_ID = 0x1c;            // u16: the network id (0xffff none)
constexpr u32 ST_FLAGS = 0x8c;             // u32: 1 large, 8 synced
constexpr u32 ST_RUNS_HERE = 0xef;         // u8: 1 this console is its master
constexpr u32 ST_MASTER = 0xf1;            // s8: its master's player number
constexpr u32 F_LARGE = 1, F_SYNCED = 8;
constexpr u32 SGAME_PLAYER = 0x2b;         // s8: this console's player number (the receive's sender)
constexpr u32 HUNTER_STATE = 0xd5c;        // a hunter's state block*: + 0x56 its area of the map (mh3u_qol.cpp)
constexpr u32 HUNTER_AREA = 0x56;
constexpr double STABLE_S = 0.7, CLAIM_STALE_S = 2.5;
// Moga's quests at Port Tanzia's counter
// (the block's + 0 u8: 1 the levels, 3 a level's list; + 1 u8: 1 a quest's card over it; + 0x2c the page shown, + 0x2e
// how many; + 0x1ac the page to go to, 0xff none: the list's step (0x005d7798) makes that page 8 frames later, as the
// D-pad's left and right do)

struct State {
    Platform* platform = nullptr;
    LogFn log = nullptr;
    int trace = 0;
    // the small monsters' sync
    bool sync_small = true;
    int area = -1;            // this console's area while it takes part (-1: not)
    bool master = false;      // master of the area's small monsters
    bool claiming = false;    // our claim (kept while we stay in the area)
    int sync_state = -1;      // 0 alone (the game's way), 1 runs them, 2 follows (the last said)
    int me = -1;
    double sync_last = 0, claim_sent_at = 0;
    int sent_area = -2, sent_claim = -1;
    struct SlotArea {
        int stable = -1, cand = -1;
        double since = 0;
    };
    std::array<SlotArea, 4> slot_areas{};
    struct Claim {
        double at = -1e9;
        int area = -1;
        bool claim = false;
    };
    std::array<Claim, 4> claims{};
    struct Mark {
        u32 status = 0;
        u16 id = 0xffff;
        u8 runs = 0, master = 0, wrote_runs = 0, wrote_master = 0;
    };
    std::array<Mark, ENEMY_SLOT_COUNT> marks{};
};
State st;
void Log(const std::string& line) {
    if (st.log != nullptr) st.log(line);
}

double NowS() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

/// The unit's status block if it is a small monster with a network id, else 0.
u32 SmallStatus(RCtx* ctx, u32 unit) {
    if (!HeapPointer(unit)) return 0;
    const u32 kind = rd32(ctx, unit + UNIT_KIND) & 7;
    if (kind == 0 || kind > 2) return 0;
    const u32 status = unit + STATUS;
    if (rd8(ctx, status) == 0 || (rd32(ctx, status + ST_FLAGS) & F_LARGE) != 0) return 0;
    return rd16(ctx, status + ST_NET_ID) != 0xffff ? status : 0;
}

void MarkSmall(RCtx* ctx, State::Mark& old, u32 status, int state, int master_slot) {
    const u16 id = status ? rd16(ctx, status + ST_NET_ID) : 0xffff;
    if (old.status != status || old.id != id) old = {};
    if (!status) return;
    const u32 flags = rd32(ctx, status + ST_FLAGS);
    if (state == 0) {
        if (old.status) {
            if (flags & F_SYNCED) wr32(ctx, status + ST_FLAGS, flags & ~F_SYNCED);
            if (rd8(ctx, status + ST_RUNS_HERE) == old.wrote_runs) wr8(ctx, status + ST_RUNS_HERE, old.runs);
            if (rd8(ctx, status + ST_MASTER) == old.wrote_master) wr8(ctx, status + ST_MASTER, old.master);
        }
        old = {};
        return;
    }
    if (!old.status) {
        if (flags & F_SYNCED) return;  // The game's existing ownership has priority.
        old.status = status; old.id = id;
        old.runs = rd8(ctx, status + ST_RUNS_HERE); old.master = rd8(ctx, status + ST_MASTER);
    }
    if (!(flags & F_SYNCED)) wr32(ctx, status + ST_FLAGS, flags | F_SYNCED);
    const u8 runs = state == 2 ? 0 : 1;
    if (rd8(ctx, status + ST_RUNS_HERE) != runs) wr8(ctx, status + ST_RUNS_HERE, runs);
    const u8 master = static_cast<u8>(state == 2 ? master_slot : st.me);
    if (rd8(ctx, status + ST_MASTER) != master) wr8(ctx, status + ST_MASTER, master);
    old.wrote_runs = runs; old.wrote_master = master;
}

void ForEachSmall(RCtx* ctx, int state, int master_slot) {
    const u32 sen = rd32(ctx, Address(SENEMY));
    for (u32 k = 0; HeapPointer(sen) && k < ENEMY_SLOT_COUNT; ++k) {
        const u32 status = SmallStatus(ctx, rd32(ctx, sen + ENEMY_SLOTS + 4 * k));
        MarkSmall(ctx, st.marks[k], status, state, master_slot);
    }
}

void ClaimsIn() {
    std::vector<std::pair<std::array<std::uint8_t, 6>, std::vector<std::uint8_t>>> in;
    st.platform->TakePortMessages(&in);
    const std::array<std::uint8_t, 6> host = st.platform->LocalWirelessHost();
    for (const auto& [from, m] : in) {
        std::uint32_t magic = 0;
        if (m.size() < 16) continue;
        std::memcpy(&magic, m.data(), 4);
        // (magic, version, game, the sender's player number, area, claim, its network's host: another group's are left)
        if (magic != CLAIM_MAGIC || m[4] < 1 || m[5] != MESSAGE_GAME || m[6] > 3 ||
            std::memcmp(m.data() + 10, host.data(), 6) != 0) {
            continue;
        }
        st.claims[m[6]] = {NowS(), m[7] == 0xff ? -1 : static_cast<int>(m[7]), m[8] != 0};
    }
}

void SendClaim(int me, int area, bool claim) {
    std::vector<std::uint8_t> m(16, 0);
    std::memcpy(m.data(), &CLAIM_MAGIC, 4);
    m[4] = 1, m[5] = MESSAGE_GAME, m[6] = static_cast<std::uint8_t>(me);
    m[7] = static_cast<std::uint8_t>(area < 0 ? 0xff : area), m[8] = claim ? 1 : 0;
    const std::array<std::uint8_t, 6> host = st.platform->LocalWirelessHost();
    std::memcpy(m.data() + 10, host.data(), 6);
    st.platform->SendHostMessage(m);
}

/// Once a frame (at most every 33 ms): every hunter's area (debounced 0.7 s), who runs this area's small monsters, and
/// their marks.
void SyncFrame(RCtx* ctx, bool in_quest) {
    const double now = NowS();
    if (st.sync_small && now - st.sync_last < 0.033 && now >= st.sync_last) return;
    st.sync_last = now;
    const bool online = st.platform != nullptr && st.platform->LocalWirelessRole() != 0;
    if (st.platform != nullptr) ClaimsIn();
    if (!st.sync_small || !online || !in_quest) {
        if (st.area >= 0 && st.sync_state > 0) {
            ForEachSmall(ctx, 0, st.me);  // (turned off in a quest: back to the game's own way)
            Log("small monsters: as the game runs them again");
        }
        st.area = -1, st.claiming = st.master = false, st.sync_state = -1, st.sent_area = -2, st.sent_claim = -1;
        st.slot_areas = {}; st.claims = {}; st.marks = {};
        return;
    }
    const u32 game = rd32(ctx, Address(SGAME)), sp = rd32(ctx, Address(SPLAYER));
    const int me = HeapPointer(game) ? static_cast<s8>(rd8(ctx, game + SGAME_PLAYER)) : -1;
    if (me < 0 || me > 3 || !HeapPointer(sp)) return;  // (keep the last state: a passing glitch)
    st.me = me;
    for (int i = 0; i < 4; ++i) {
        const u32 unit = rd32(ctx, sp + SPLAYER_UNITS + 4 * static_cast<u32>(i));
        const u32 state = HeapPointer(unit) ? rd32(ctx, unit + HUNTER_STATE) : 0;
        const int v = HeapPointer(state) ? rd8(ctx, state + HUNTER_AREA) : -1;
        State::SlotArea& a = st.slot_areas[static_cast<std::size_t>(i)];
        if (v == a.stable) {
            a.cand = v;
        } else if (v != a.cand) {
            a.cand = v, a.since = now;
        } else if (now - a.since >= STABLE_S) {
            a.stable = v;
        }
    }
    const int area = st.slot_areas[static_cast<std::size_t>(me)].stable;
    const bool in_area = area >= 0 && area < 0x40;
    if (area != st.area) st.claiming = false;  // (a new area: claims start over)
    int here = 0, master_slot = -1;
    bool lower_claim = false;
    for (int i = 0; i < 4; ++i) {
        if (!in_area || st.slot_areas[static_cast<std::size_t>(i)].stable != area) continue;
        ++here;
        const State::Claim& c = st.claims[static_cast<std::size_t>(i)];
        if (i != me && c.claim && c.area == area && now - c.at < CLAIM_STALE_S) {
            if (master_slot < 0) master_slot = i;
            if (i < me) lower_claim = true;
        }
    }
    if (st.claiming && lower_claim) st.claiming = false;  // (arrived together: the lower player number keeps it)
    if (!st.claiming && master_slot < 0 && in_area) st.claiming = true;  // nobody runs this area: we do
    if (st.claiming != (st.sent_claim == 1) || area != st.sent_area || now - st.claim_sent_at > 0.5) {
        SendClaim(me, area, st.claiming);
        st.sent_area = area, st.sent_claim = st.claiming, st.claim_sent_at = now;
    }
    st.area = area, st.master = st.claiming;
    const int state = here <= 1 || !in_area ? 0 : st.master ? 1 : master_slot >= 0 ? 2 : 0;
    if (state != st.sync_state) {
        Log(fmt::format("small monsters: player {}, area {}, {} hunter(s) here: {}", me, area, here,
                        state == 0 ? "local (as the game runs them)"
                        : state == 1 ? "run here, sent to the others"
                                     : fmt::format("follow player {}", master_slot)));
        st.sync_state = state;
    }
    ForEachSmall(ctx, state, master_slot);
}

}  // namespace
void Reset() { st = State{}; }
void Install(Platform* platform, LogFn log) { st.platform = platform; st.log = log; }
bool SetOption(const std::string& key, const std::string& value) {
    if (key != "sync_small_monsters") return false;
    st.sync_small = IsOn(value);
    return true;
}
void Frame(RCtx* ctx) { SyncFrame(ctx, CurrentPlace(ctx) == QUEST); }
void EmReceive(RCtx* ctx, RFunc original) {
    if (st.sync_small && st.area >= 0 && st.sync_state > 0 && DataPointer(ctx->r[2])) {
        const u32 sen = rd32(ctx, Address(SENEMY));
        const u16 id = rd16(ctx, ctx->r[2] + 4);
        for (u32 k = 0; HeapPointer(sen) && id != 0xffff && k < ENEMY_SLOT_COUNT; ++k) {
            const u32 status = SmallStatus(ctx, rd32(ctx, sen + ENEMY_SLOTS + 4 * k));
            if (status == 0 || rd16(ctx, status + ST_NET_ID) != id) continue;
            if (st.marks[k].status != status || st.marks[k].id != id) continue;
            const int sender = static_cast<int>(ctx->r[1]);
            if (st.master || sender < 0 || sender > 3 ||
                st.slot_areas[static_cast<std::size_t>(sender)].stable != st.area) {
                if (st.trace >= 2) Log(fmt::format("small monsters: a message from player {} dropped", sender));
                rc_hook_return(ctx);
                return;
            }
            break;
        }
    }
    original(ctx);
}


}  // namespace Port::Mh3uSmallSync

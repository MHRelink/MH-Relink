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
#include "mh3u_hp.h"
namespace Port::Mh3uHp {
using namespace Mh3uFeatureGame;
namespace {
constexpr u32 DIFFICULTY_LIST = 0x00c394a0;  // the difficulty tables*: [0] the one table (0x00c384a0)
constexpr u32 SGAME = 0x00c3b978;            // sGame*: + 0x44 (s32) the quest chosen and played
constexpr u32 SGAME_QUEST = 0x44;
constexpr u32 SENEMY = 0x00c1bff8;           // sEnemy*: 32 monster slots at +0x14
constexpr u32 SPLAYER = 0x00c40738;          // sPlayer*: the hunters' units, 8 slots at +0x20
constexpr u32 ENEMY_SLOTS = 0x14, ENEMY_SLOT_COUNT = 32, UNIT_KIND = 0x04;
constexpr u32 SPLAYER_UNITS = 0x20, PLAYER_COUNT = 8;
constexpr u32 MONSTER_FLAGS = 0xdec;         // u32 (+ 0x8c): bit 0 a large monster
constexpr u32 MONSTER_HEALTH = 0x1558;       // s32 (+ 0x7f8); + 4 its maximum
constexpr u32 ROW_SIZE = 32, ROWS_MAX = 128;
constexpr float FACTOR_MIN = 0.05f, FACTOR_MAX = 20.0f;
constexpr std::uint32_t MESSAGE_MAGIC = 0x50484d34;  // "4MHP" (MH4U's too; the game byte tells them apart)
constexpr std::uint8_t MESSAGE_VERSION = 1, MESSAGE_GAME = 3;
// Moga's quests at Port Tanzia's counter
constexpr u32 SGAME_PORT = 0x41;           // u8: 1 in Port Tanzia (0x0058e194), 0 in Moga: the quests' lists follow it
// (the block's + 0 u8: 1 the levels, 3 a level's list; + 1 u8: 1 a quest's card over it; + 0x2c the page shown, + 0x2e
// how many; + 0x1ac the page to go to, 0xff none: the list's step (0x005d7798) makes that page 8 frames later, as the
// D-pad's left and right do)
constexpr double SEND_EVERY_S = 2.0;
constexpr u32 WATCH_FRAMES = 300;  // (the quest's first 5 s: the hunters' count settled)

struct Settings {
    std::array<float, 4> hp{1.0f, 1.0f, 1.0f, 1.0f};
    float village = 2.0f;
    bool operator==(const Settings& o) const { return hp == o.hp && village == o.village; }
};

struct State {
    Settings own, host;
    bool have_host = false;
    int trace = 0;
    Platform* platform = nullptr;
    void (*log)(const std::string&) = nullptr;
    u32 table = 0;
    std::vector<u32> original, written;
    float factor = 1.0f;
    Place last_town = OTHER, was = OTHER;
    s32 quest_done = 0;  // the quest the table was set for at its area's start (0: none yet)
    int hunters = 0;     // the count the table was scaled for (0: none)
    u32 watch = 0;       // frames still watched for another count
    bool village_quest = false;
    double last_send = -1e9;
    u32 frames = 0;
};
State st;
void Log(const std::string& line) {
    if (st.log != nullptr) st.log(line);
}

const Settings& Effective() {
    return st.have_host ? st.host : st.own;
}

// ── The table (as MH4U's online.cpp)

std::vector<u32> ReadHealthFloats(RCtx* ctx, u32 table) {
    std::vector<u32> out;
    for (u32 r = 0; r < ROWS_MAX; ++r) {
        // (a row is 8 factors, each from 0 to 100 and the health's and attack's at least 0.01: the data after the table
        // isn't, and a pointer read as a float is a tiny number)
        bool row = true;
        for (u32 c = 0; c < 8 && row; ++c) {
            const float f = AsFloat(rd32(ctx, table + r * ROW_SIZE + 4 * c));
            row = std::isfinite(f) && f >= (c < 2 ? 0.01f : 0.0f) && f <= 100.0f;
        }
        if (!row) break;
        out.push_back(rd32(ctx, table + r * ROW_SIZE));
    }
    return out;
}

void Restore(RCtx* ctx, const char* why) {
    if (st.table == 0 || st.written.empty()) return;
    u32 back = 0;
    for (std::size_t r = 0; r < st.written.size(); ++r) {
        const u32 a = st.table + static_cast<u32>(r) * ROW_SIZE;
        if (rd32(ctx, a) == st.written[r]) {
            wr32(ctx, a, st.original[r]);
            ++back;
        }
    }
    if (why != nullptr) Log(fmt::format("monster health: the game's again ({}; {} rows put back)", why, back));
    st.written.clear();
    st.factor = 1.0f;
}

bool Apply(RCtx* ctx, float factor) {
    const u32 table = rd32(ctx, Address(DIFFICULTY_LIST));
    if (!DataPointer(table)) return false;
    if (table != st.table) {
        Restore(ctx, nullptr);
        st.table = table;
        st.written.clear();
    }
    if (!st.written.empty()) Restore(ctx, nullptr);
    st.original = ReadHealthFloats(ctx, table);
    if (st.original.empty()) return false;
    st.factor = factor;
    if (factor == 1.0f) return true;
    st.written.resize(st.original.size());
    for (std::size_t r = 0; r < st.original.size(); ++r) {
        st.written[r] = AsWord(AsFloat(st.original[r]) * factor);
        wr32(ctx, table + static_cast<u32>(r) * ROW_SIZE, st.written[r]);
    }
    return true;
}

/// How many hunters play the quest whose area is up: sPlayer's units (0 if none yet).
int Hunters(RCtx* ctx) {
    const u32 sp = rd32(ctx, Address(SPLAYER));
    if (!HeapPointer(sp)) return 0;
    int n = 0;
    for (u32 i = 0; i < PLAYER_COUNT; ++i) n += HeapPointer(rd32(ctx, sp + SPLAYER_UNITS + 4 * i)) ? 1 : 0;
    return n;
}

float FactorFor(int hunters, bool village) {
    const Settings& s = Effective();
    return s.hp[static_cast<std::size_t>(std::clamp(hunters, 1, 4) - 1)] * (village ? s.village : 1.0f);
}

/// The large monsters already made: their health and maximum times `ratio`. Returns how many.
int RescaleLarge(RCtx* ctx, float ratio) {
    const u32 sen = rd32(ctx, Address(SENEMY));
    if (!HeapPointer(sen)) return 0;
    int done = 0;
    for (u32 k = 0; k < ENEMY_SLOT_COUNT; ++k) {
        const u32 unit = rd32(ctx, sen + ENEMY_SLOTS + 4 * k);
        if (!HeapPointer(unit)) continue;
        const u32 kind = rd32(ctx, unit + UNIT_KIND) & 7;
        if (kind == 0 || kind > 2 || (rd32(ctx, unit + MONSTER_FLAGS) & 1) == 0) continue;
        for (const u32 at : {MONSTER_HEALTH, MONSTER_HEALTH + 4}) {
            const s32 v = static_cast<s32>(rd32(ctx, unit + at));
            if (v > 0) wr32(ctx, unit + at, static_cast<u32>(std::max(1, static_cast<int>(std::lround(v * ratio)))));
        }
        ++done;
    }
    return done;
}

// ── The host's message (MH4U's layout, the game byte 3)

std::vector<std::uint8_t> Encode(const Settings& s) {
    std::vector<std::uint8_t> m(28, 0);
    std::memcpy(m.data(), &MESSAGE_MAGIC, 4);
    m[4] = MESSAGE_VERSION;
    m[5] = MESSAGE_GAME;
    for (int i = 0; i < 4; ++i) std::memcpy(m.data() + 8 + 4 * i, &s.hp[static_cast<std::size_t>(i)], 4);
    std::memcpy(m.data() + 24, &s.village, 4);
    return m;
}

bool Decode(const std::vector<std::uint8_t>& m, Settings* out) {
    std::uint32_t magic = 0;
    if (m.size() < 28) return false;
    std::memcpy(&magic, m.data(), 4);
    if (magic != MESSAGE_MAGIC || m[4] < 1 || m[5] != MESSAGE_GAME) return false;
    Settings s;
    for (int i = 0; i < 4; ++i) std::memcpy(&s.hp[static_cast<std::size_t>(i)], m.data() + 8 + 4 * i, 4);
    std::memcpy(&s.village, m.data() + 24, 4);
    for (const float f : s.hp) {
        if (!SaneFactor(f)) return false;
    }
    if (!SaneFactor(s.village)) return false;
    *out = s;
    return true;
}

void Messages() {
    if (st.platform == nullptr) return;
    const int role = st.platform->LocalWirelessRole();
    if (role == 1) {
        const double now = st.platform->GameSeconds();
        if (now - st.last_send >= SEND_EVERY_S || now < st.last_send) {
            st.last_send = now;
            st.platform->SendHostMessage(Encode(st.own));
        }
    }
    std::vector<std::uint8_t> m;
    if (role == 2 && st.platform->TakeHostMessage(&m, MESSAGE_MAGIC)) {
        Settings s;
        if (Decode(m, &s) && (!st.have_host || !(s == st.host))) {
            Log(fmt::format("monster health: the port's host's values apply: x{:.2f} / {:.2f} / {:.2f} / {:.2f} for 1-4 "
                            "hunters, Moga quests x{:.2f} first",
                            s.hp[0], s.hp[1], s.hp[2], s.hp[3], s.village));
            st.host = s;
            st.have_host = true;
        }
    }
    if (role != 2 && st.have_host) {
        st.have_host = false;
        Log("monster health: out of the port: this console's own values again");
    }
}

}  // namespace
void Reset() { st = State{}; }
void Install(Platform* platform, LogFn log) { st.platform = platform; st.log = log; }
bool SetOption(const std::string& key, const std::string& value) {
    float* to = nullptr;
    if (key.size() == 12 && key.compare(0, 11, "monster_hp_") == 0 && key[11] >= '1' && key[11] <= '4')
        to = &st.own.hp[static_cast<std::size_t>(key[11] - '1')];
    else if (key == "monster_hp_village") to = &st.own.village;
    else return false;
    char* end = nullptr;
    const float f = std::strtof(value.c_str(), &end);
    *to = end != value.c_str() && *end == 0 && std::isfinite(f) ? std::clamp(f, FACTOR_MIN, FACTOR_MAX) : 1.0f;
    st.last_send = -1e9;
    return true;
}
void Frame(RCtx* ctx) {
    ++st.frames;
    Messages();
    const u32 game = rd32(ctx, Address(SGAME));
    Place place = CurrentPlace(ctx);
    // (a town: Port Tanzia or Moga by sGame + 0x41, which the game's own lists follow; the solo port's Tavern is an
    // aVillageSquare as Moga's square is)
    if ((place == MOGA || place == PORT) && HeapPointer(game)) place = rd8(ctx, game + SGAME_PORT) == 1 ? PORT : MOGA;
    const s32 quest = HeapPointer(game) ? static_cast<s32>(rd32(ctx, game + SGAME_QUEST)) : 0;
    if (place == MOGA || place == PORT) {
        st.last_town = place;
        st.quest_done = 0;
        st.hunters = 0;
        st.watch = 0;
        if (!st.written.empty()) Restore(ctx, "back in town");
    }
    if (place == QUEST && st.watch > 0) {
        --st.watch;
        const int n = Hunters(ctx);
        if (n >= 1 && n <= 4 && n != st.hunters) {
            // the quest's units came after its area: the right factor, for the table and the monsters made since
            const float before = st.factor, f = FactorFor(n, st.village_quest);
            if (Apply(ctx, f)) {
                const int moved = before > 0.0f ? RescaleLarge(ctx, f / before) : 0;
                Log(fmt::format("monster health: quest {}, {} hunter(s) after all: large monsters x{:.2f} ({} made "
                                "already, {} frames in)",
                                st.quest_done, n, f, moved, WATCH_FRAMES - st.watch));
            }
            st.hunters = n;
        }
    }
    if (place == QUEST && st.was != QUEST && quest > 0 && quest != st.quest_done) {
        // a quest's area came up: its monsters are made after this
        st.quest_done = quest;
        const bool village = quest < 10000;  // (Moga's: 0xxxx; Port Tanzia's 11101 and up, events 60000 and up)
        const bool port = st.last_town == PORT;
        const int counted = Hunters(ctx);
        const int n = counted >= 1 && counted <= 4 ? counted : 1;  // (none yet, or the Tavern's 4 still: the watch)
        const float f = village && !port ? 1.0f : FactorFor(n, village);
        st.watch = 0;
        if (village && !port) {
            Restore(ctx, nullptr);
            Log(fmt::format("monster health: quest {} is Moga's: the game's", quest));
        } else if (!Apply(ctx, f)) {
            Log(fmt::format("monster health: quest {}: the difficulty table isn't where it should be, the game's", quest));
        } else {
            st.hunters = counted;
            st.village_quest = village;
            st.watch = WATCH_FRAMES;
            Log(fmt::format("monster health: quest {}, {} hunter(s): large monsters x{:.2f}{}{} ({} rows)", quest, counted, f,
                            village ? " (a Moga quest in Port Tanzia)" : "", st.have_host ? " (the port's host's values)" : "",
                            st.original.size()));
        }
    }
    st.was = place;
}

}  // namespace Port::Mh3uHp

// MH3U / MH3G item selection, consumed together at the next safe game frame.
#pragma once
#include <atomic>
#include "mh3u_game.h"
#include "mh3g_jpn.h"
extern "C" {
#include "recomp.h"
}

namespace Port::Mh3u::ItemScroll {
inline std::atomic<int> pending{0};
inline std::atomic<bool> held{false};

inline void Reset() { pending = 0; held = false; }
inline void Scroll(int steps) { pending.fetch_add(steps, std::memory_order_relaxed); }
inline void Hold(bool open) { held.store(open, std::memory_order_relaxed); }

inline bool Allowed(const Hooks::GameState& s) {
    return s.place == Hooks::GameState::PLACE_QUEST && s.menu == 0 && s.item_bar_shown == 1;
}

// After the original input mapper: command 0xb opens the native row; command 0 (camera reset) stays untouched.
inline void AfterInput(RCtx* ctx, u32 hunter) {
    if (!held.load(std::memory_order_relaxed) || !Allowed(State())) return;
    const u32 game = rd32(ctx, Japanese() ? Jpn::Global(0x00c3b978) : 0x00c3b978);
    const u32 players = rd32(ctx, Japanese() ? Jpn::Global(0x00c40738) : 0x00c40738);
    if (!Guest::Heap(game) || !Guest::Heap(players)) return;
    const u32 id = rd32(ctx, Japanese() ? Jpn::Global(0x00c406a0) : 0x00c406a0);
    if (!Guest::Heap(id) || rd32(ctx, id + 0x18) || (rd8(ctx, id + (Japanese() ? 0x36a : 0x39a)) & 1)) return;
    const int me = static_cast<signed char>(rd8(ctx, game + 0x2b));
    if (me < 0 || me >= 8 || !Guest::Heap(hunter) || hunter != rd32(ctx, players + 0x20 + 4 * me)) return;
    // The original input call just used this live state; never retain it across frames.
    const u32 state = rd32(ctx, hunter + 0xd5c);
    if (!Guest::Heap(state)) return;
    const u8 mode = rd8(ctx, state + 0x3e);
    const u16 action = rd16(ctx, state + 0x40);
    if (mode == 8 || mode == 9 || (mode == 6 && (action == 0x1b || action == 0x23))) return;
    // Keep the original input blocker's live action/dialogue restrictions (USA 008F0604 / Japan 008E6434).
    if (rd8(ctx, state + 0xb9e) || rd8(ctx, state + 0xb9f) || rd8(ctx, state + 0xba0) ||
        (mode == 0 && (action == 0xa6 || action == 0xb1)) || (mode == 0xc && action == 0xb)) return;
    // The next input step rebuilds +0x1c0 from +0x1c4, so releasing needs no stale-pointer restoration.
    wr32(ctx, state + 0x1c0, rd32(ctx, state + 0x1c0) | 0x800u);
}

inline void PlayerInput(RCtx* ctx, RFunc original) {
    const u32 hunter = ctx->r[0];
    original(ctx);
    AfterInput(ctx, hunter);
}

inline void Frame(const Guest& g, const Hooks::GameState& s) {
    const int steps = pending.exchange(0, std::memory_order_relaxed);
    const u32 game = g.R32(Japanese() ? Jpn::Global(0x00c3b978) : 0x00c3b978);
    const u32 players = g.R32(Japanese() ? Jpn::Global(0x00c40738) : 0x00c40738);
    const int me = Guest::Heap(game) ? static_cast<signed char>(g.R8(game + 0x2b)) : -1;
    const u32 hunter = Guest::Heap(players) && me >= 0 && me < 8 ? g.R32(players + 0x20 + 4 * me) : 0;
    const u32 state = Guest::Heap(hunter) ? g.R32(hunter + 0xd5c) : 0;
    const bool allowed = Allowed(s);
    if (!Guest::Heap(state) || !g.Ok(state + 0x3e, 4) || !g.Ok(state + 0x70, 4)) return;
    if (!steps || !allowed || !g.Ok(state + 0x4d0, 27 * 4)) return;
    const u8 mode = g.R8(state + 0x3e);
    const u16 action = g.R16(state + 0x40);
    if (mode == 8 || mode == 9 || (mode == 6 && (action == 0x1b || action == 0x23))) return;
    // Same 27-slot filter as USA 008CE098 / Japan 008C41B8; no translated game call is needed.
    const u32 table = g.R32(Japanese() ? 0x00caf8a4 : 0x00cb9954);
    if (!g.Ok(table, 0x5fd * 20)) return;
    int choices[27], count = 0;
    for (int i = 0; i < 27; ++i) {
        const u32 item = g.R16(state + 0x4d0 + 4 * i);
        const int quantity = static_cast<std::int16_t>(g.R16(state + 0x4d2 + 4 * i));
        if (!item || item >= 0x5fd || quantity <= 0) continue;
        const u32 data = table + 20 * item;
        if (!g.Ok(data, 3)) return;
        const u8 type = g.R8(data);
        if ((g.R8(data + 2) & 8) && type != 1 && type != 4) choices[count++] = i;
    }
    const int selected = g.R16(state + 0x560);
    if (!count || selected >= 27) return;
    const int dir = steps > 0 ? 1 : -1;
    int index = 0;
    if (dir > 0) {
        while (index < count && choices[index] <= selected) ++index;
        if (index == count) index = 0;
    } else {
        index = count - 1;
        while (index >= 0 && choices[index] >= selected) --index;
        if (index < 0) index = count - 1;
    }
    const auto distance = steps > 0 ? std::int64_t(steps) : -std::int64_t(steps);
    index = (index + dir * int((distance - 1) % count) + count) % count;
    if (!g.Ok(state + 0x560, 8)) return;
    // W32 preserves the adjacent two bytes, which belong to other item state.
    if (!g.W32(state + 0x560, (g.R32(state + 0x560) & 0xffff0000u) | u32(choices[index]))) return;
    const u32 word = g.R32(state + 0x564);
    g.W32(state + 0x564, word | (u32(dir > 0 ? 2 : 4) << 24));
}
}  // namespace Port::Mh3u::ItemScroll

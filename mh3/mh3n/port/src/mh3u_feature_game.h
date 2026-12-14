// Shared regional addresses, not feature state. Unknown addresses fail closed.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include "mh3u.h"
#include "platform.h"
extern "C" {
#include "recomp.h"
}
namespace Port::Mh3uFeatureGame {
using LogFn = void (*)(const std::string&);
enum Place { OTHER, MOGA, PORT, QUEST, FREE_HUNT };

// ACG Japan SHA-1 e423ebb70e0fc07827597db25eee472f71a97bb7.
// Verified against original ARM instructions and class DTIs; see docs/feature-modules.md.
constexpr u32 AddressFor(bool japanese, u32 usa) {
    if (!japanese) return usa;
    switch (usa) {
    case 0x00c394a0: return 0x00c2f608;  // difficulty table list
    case 0x00c3b978: return 0x00c31ae0;  // sGame
    case 0x00c1bff8: return 0x00c12160;  // sEnemy
    case 0x00c40738: return 0x00c368a0;  // sPlayer
    case 0x00c409d0: return 0x00c36b38;  // sQuest
    case 0x00ca8910: return 0x00c9e860;  // sArea
    case 0x00c406c0: return 0x00c36828;  // sLobby
    case 0x00c1bcb0: return 0x00c11e18;  // sAppPad
    case 0x005920b0: return 0x005899d0;  // frame timing
    case 0x002dbc8c: return 0x002d95cc;  // monster network receive
    case 0x00614bbc: return 0x0060bd60;  // quest list builder
    case 0x0062a374: return 0x00621334;  // offline quest-complete research hook
    case 0x00b6892c: return 0x00b5d6b0;
    case 0x00b54fb4: return 0x00b49f64;
    case 0x00b51248: return 0x00b461f8;
    case 0x00b52f00: return 0x00b47eb0;
    case 0x00b67d10: return 0x00b5ca94;
    case 0x00b51210: return 0x00b461c0;
    case 0x00b52ec8: return 0x00b47e78;
    case 0x00b63b90: return 0x00b58914;
    case 0x00b63bc8: return 0x00b5894c;
    case 0x00b4cd3c: return 0x00b41cec;
    case 0x00b4cd04: return 0x00b41cb4;
    case 0x00b54f7c: return 0x00b49f2c;
    default: return 0;
    }
}
inline u32 Address(u32 usa) { return AddressFor(Mh3u::Japanese(), usa); }
inline bool HeapPointer(u32 p) {
    return (p & 3) == 0 && ((p >= 0x08000000 && p < 0x10000000) ||
        (p >= 0x14000000 && p < 0x1c000000) || (p >= 0x30000000 && p < 0x38000000));
}
inline bool DataPointer(u32 p) {
    return (p & 3) == 0 && ((p >= 0x00100000 && p < 0x01000000) || HeapPointer(p));
}
inline bool IsOn(const std::string& v) { return v == "1" || v == "true" || v == "on" || v == "yes"; }
inline float AsFloat(u32 v) { float f; std::memcpy(&f, &v, 4); return f; }
inline u32 AsWord(float f) { u32 v; std::memcpy(&v, &f, 4); return v; }
inline bool SaneFactor(float f) { return std::isfinite(f) && f >= 0.05f && f <= 20.0f; }
inline Place CurrentPlace(RCtx* ctx) {
    const u32 area = rd32(ctx, Address(0x00ca8910));
    if (!HeapPointer(area)) return OTHER;
    const u32 count = std::min<u32>(rd32(ctx, area + 0x3818), 8);
    static constexpr struct { u32 vtable; Place place; } areas[] = {
        {0x00b6892c, MOGA}, {0x00b54fb4, MOGA}, {0x00b51248, MOGA}, {0x00b52f00, MOGA},
        {0x00b67d10, PORT}, {0x00b51210, PORT}, {0x00b52ec8, PORT}, {0x00b63b90, PORT},
        {0x00b63bc8, QUEST}, {0x00b4cd3c, QUEST}, {0x00b4cd04, FREE_HUNT}, {0x00b54f7c, FREE_HUNT}};
    for (u32 i = count; i-- > 0;) {
        const u32 a = rd32(ctx, area + 0x3820 + 4 * i);
        if (!HeapPointer(a)) continue;
        const u32 vtable = rd32(ctx, a);
        for (const auto& c : areas) if (Address(c.vtable) == vtable) {
            const u32 game = rd32(ctx, Address(0x00c3b978));
            if ((c.place == PORT || c.place == MOGA) && HeapPointer(game))
                return rd8(ctx, game + 0x41) == 1 ? PORT : MOGA;
            return c.place;
        }
    }
    return OTHER;
}
inline u32 LocalState(RCtx* ctx) {
    const u32 game = rd32(ctx, Address(0x00c3b978)), sp = rd32(ctx, Address(0x00c40738));
    if (!HeapPointer(game) || !HeapPointer(sp)) return 0;
    const int me = static_cast<s8>(rd8(ctx, game + 0x2b));
    if (me < 0 || me >= 8) return 0;
    const u32 hunter = rd32(ctx, sp + 0x20 + 4 * static_cast<u32>(me));
    const u32 state = HeapPointer(hunter) ? rd32(ctx, hunter + 0xd5c) : 0;
    return HeapPointer(state) ? state : 0;
}
}  // namespace Port::Mh3uFeatureGame

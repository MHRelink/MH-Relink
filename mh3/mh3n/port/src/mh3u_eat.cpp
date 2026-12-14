// The former built-in eating cheats as an independent, reversible option.
#include "mh3u_eat.h"
namespace Port::Mh3uEat {
using namespace Mh3uFeatureGame;
namespace {
int level = 0;
u32 owned_state = 0, speed_written = 0;
u16 speed_action = 0;
bool skill_written = false;
constexpr u32 LAST_SKILL = 0xe0e, MOTION_SPEED = 0x600;
constexpr u16 SPEED_EATING = 0xb1;
bool Eating(RCtx* ctx, u32 state) {
    const u16 action = rd16(ctx, state + 0x40);
    return rd8(ctx, state + 0x3e) == 0 && (action == 0x35 || action == 0x37);
}
void RestoreSpeed(RCtx* ctx, u32 state) {
    if (speed_written && Eating(ctx, state) && rd16(ctx, state + 0x40) == speed_action &&
        rd32(ctx, state + MOTION_SPEED) == speed_written) wr32(ctx, state + MOTION_SPEED, AsWord(1.0f));
    speed_written = 0;
}
}
void Reset() { level = 0; owned_state = speed_written = 0; skill_written = false; speed_action = 0; }
bool SetOption(const std::string& key, const std::string& value) {
    if (key != "eat_fast") return false;
    level = value == "faster" || value == "2" ? 2 : IsOn(value) ? 1 : 0;
    return true;
}
void Frame(RCtx* ctx) {
    const u32 state = LocalState(ctx);
    if (state != owned_state) {
        // A different hunter/state may already have been freed; never write through its old pointer.
        owned_state = state; skill_written = false; speed_written = 0;
    }
    if (!state) return;
    if (!level) {
        if (skill_written && rd16(ctx, state + LAST_SKILL) == SPEED_EATING) wr16(ctx, state + LAST_SKILL, 0);
        skill_written = false;
        RestoreSpeed(ctx, state);
        return;
    }
    bool has_skill = false;
    for (u32 i = 0; i < 10; ++i) {
        const u16 skill = rd16(ctx, state + 0xdfc + 2 * i);
        has_skill |= skill == SPEED_EATING || skill == 0xb2;
    }
    if (!has_skill && rd16(ctx, state + LAST_SKILL) == 0) {
        wr16(ctx, state + LAST_SKILL, SPEED_EATING);
        skill_written = true;
    }
    if (!Eating(ctx, state)) { speed_written = 0; return; }
    const u16 action = rd16(ctx, state + 0x40);
    const u32 want = AsWord(level == 2 ? 2.5f : 1.8f);
    const u32 now = rd32(ctx, state + MOTION_SPEED);
    if (now == AsWord(1.0f) || (speed_written && action == speed_action && now == speed_written)) {
        wr32(ctx, state + MOTION_SPEED, want);
        speed_written = want; speed_action = action;
    }
}
}

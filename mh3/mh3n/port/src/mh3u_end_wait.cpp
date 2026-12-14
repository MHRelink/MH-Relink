// Quest-end voting, independent of the other convenience and online modules.
#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <string_view>
#include <fmt/format.h>
#include "mh3u_end_wait.h"
namespace Port::Hooks {
std::uint32_t Mh3uHostTriggers();
void Mh3uEndSkip(bool offered, float hold, bool requested);
}
namespace Port::Mh3uEndWait {
using namespace Mh3uFeatureGame;
namespace {
constexpr u32 SQUEST=0x00c409d0, SGAME=0x00c3b978, SAPPPAD=0x00c1bcb0;
constexpr u32 SQUEST_BLOCK=0xaf98, Q_WAIT=0x24, Q_STATE=0x2c, Q_COUNTING=0x2d, Q_WAIT_REAL=0x86b0;
constexpr u32 SGAME_RESULT=0x16e, PAD_HELD=0xd4, FN_QUEST_COMPLETE=0x0062a374;
constexpr u64 PAD_ZL=1ull<<32, PAD_ZR=1ull<<33;
struct Options { u64 skip_end=PAD_ZL|PAD_ZR; float skip_end_hold=1.0f; bool trace=false, test_complete=false; } options;
Platform* platform=nullptr;
LogFn log_fn=nullptr;
void Log(const std::string& line) { if (log_fn) log_fn(line); }
double GameSeconds() { return platform ? platform->GameSeconds() : 0.0; }
u64 PadBits(std::string v) {
    static constexpr std::pair<std::string_view, u64> names[] = {
        {"A", 0x20},      {"L", 0x8},       {"R", 0x80},     {"RIGHT", 0x400}, {"LEFT", 0x800},
        {"DOWN", 0x1000}, {"UP", 0x2000},   {"ZL", PAD_ZL},  {"ZR", PAD_ZR}};
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    u64 bits = 0;
    size_t start = 0;
    while (start <= v.size()) {
        const size_t plus = v.find('+', start);
        const std::string_view name = std::string_view(v).substr(start, plus == std::string::npos ? std::string::npos : plus - start);
        for (const auto& [n, b] : names) {
            if (n == name) bits |= b;
        }
        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    return bits;
}

u64 HeldButtons(RCtx* ctx) {
    const u32 pad = rd32(ctx, Address(SAPPPAD));
    u64 held = HeapPointer(pad) ? rd32(ctx, pad + PAD_HELD) : 0;
    const u32 host = Hooks::Mh3uHostTriggers();  // (hooks.cpp's: ZL 0x400 and ZR 0x800, MH4U's pad word's)
    if (host & 0x400) held |= PAD_ZL;
    if (host & 0x800) held |= PAD_ZR;
    return held;
}

u32 CallGame(RCtx* ctx, u32 function, std::initializer_list<u32> args) {
    function = Address(function);
    u32 regs[16];
    std::memcpy(regs, ctx->r, sizeof regs);
    const u32 flags[4] = {ctx->fn, ctx->fz, ctx->fc, ctx->fv};
    const u32 expect_next = ctx->expect_next;
    ctx->expect_next = 0;
    int i = 0;
    for (const u32 a : args) ctx->r[i++] = a;
    ctx->r[14] = function;  // (any address: the call ends when the function returns)
    rc_call(ctx, function);
    const u32 result = ctx->r[0];
    std::memcpy(ctx->r, regs, sizeof regs);
    ctx->fn = flags[0], ctx->fz = flags[1], ctx->fc = flags[2], ctx->fv = flags[3];
    ctx->expect_next = expect_next;
    return result;
}

double end_hold_since = 0;
bool end_requested = false, end_cut = false;
u32 quest_seen = 0;  // the quest block whose wait ran (a new quest: everything again)
void ClearVote() {
    if (end_requested && platform) platform->VoteEndSkip(false);
    quest_seen = 0;
    end_requested = end_cut = false;
    end_hold_since = 0;
    Hooks::Mh3uEndSkip(false, 0.0f, false);
}

void EndWaitStep(RCtx* ctx) {
    const u32 quest = rd32(ctx, Address(SQUEST));
    const u32 block = HeapPointer(quest) ? rd32(ctx, quest + SQUEST_BLOCK) : 0;
    const u32 game = rd32(ctx, Address(SGAME));
    if (quest_seen && block != quest_seen) ClearVote();
    if (options.test_complete && HeapPointer(block) && static_cast<s8>(rd8(ctx, block + Q_STATE)) == 1) {
        // (tests: what the quest's update calls when its objectives are met offline, 0x00633178)
        options.test_complete = false;
        CallGame(ctx, FN_QUEST_COMPLETE, {quest});
        Log("mh3u test: the quest completed by its own function");
    }
    if (!HeapPointer(block) || !HeapPointer(game)) {
        ClearVote();
        return;
    }
    const s32 left = static_cast<s32>(rd32(ctx, block + Q_WAIT));
    const bool offered = static_cast<s8>(rd8(ctx, block + Q_STATE)) == 2 && rd8(ctx, block + Q_COUNTING) != 0 &&
                         rd8(ctx, game + SGAME_RESULT) == 3 && left > 0;
    if (!offered) {
        if (quest_seen && static_cast<s8>(rd8(ctx, block + Q_STATE)) != 2) {  // (the wait is over: the next quest anew)
            ClearVote();
        }
        Hooks::Mh3uEndSkip(false, end_requested ? 1.0f : 0.0f, end_requested);
        return;
    }
    if (!quest_seen) {
        quest_seen = block;
        if (options.trace) Log(fmt::format("mh3u: the quest is complete, the wait before the return is {} (1/60 s)", left));
    }
    float hold = end_requested ? 1.0f : 0.0f;
    const u64 combo = options.skip_end;
    if (combo && !end_requested && (HeldButtons(ctx) & combo) == combo) {
        const double now = GameSeconds();
        if (end_hold_since == 0) end_hold_since = now;
        hold = std::min(1.0f, static_cast<float>((now - end_hold_since) / options.skip_end_hold));
        if (hold >= 1.0f) {
            end_requested = true;
            if (platform) platform->VoteEndSkip(true);
            Log("skip: the buttons held: asking to end the wait");
        }
    } else if (!end_requested) {
        end_hold_since = 0;
    }
    Hooks::Mh3uEndSkip(true, hold, end_requested);
    if (end_requested && !end_cut && (!platform || platform->EndSkipAgreed())) {
        wr32(ctx, block + Q_WAIT, 0);
        const double zero = 0.0;
        u32 words[2];
        std::memcpy(words, &zero, 8);
        wr32(ctx, block + Q_WAIT_REAL, words[0]);
        wr32(ctx, block + Q_WAIT_REAL + 4, words[1]);
        end_cut = true;
        Log(fmt::format("skip: everyone asked; the wait ended with {} units left", left));
    }
}


}  // namespace
void Reset() { options={}; end_hold_since=0; end_requested=end_cut=false; quest_seen=0; platform=nullptr; log_fn=nullptr; }
void Install(Platform* p, LogFn log) { platform=p; log_fn=log; }
bool SetOption(const std::string& key, const std::string& value) {
    if (key=="skip_end") {
        const u64 combo=PadBits(value);
        if (combo!=options.skip_end) ClearVote();
        options.skip_end=combo;
    }
    else if (key=="skip_end_hold") {
        const float n=std::strtof(value.c_str(),nullptr);
        options.skip_end_hold=std::isfinite(n)?std::clamp(n,0.2f,10.0f):1.0f;
    } else if (key=="mh3u_test_complete") options.test_complete=IsOn(value);
    else return false;
    return true;
}
void Frame(RCtx* ctx) { EndWaitStep(ctx); }
}

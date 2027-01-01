// Use the actual camera hook and turn queue with synthetic guest memory. No game files required.
#include "hooks.h"
#include "mh3g_jpn.h"
#include "mh3u_qol.h"
extern "C" {
#include "recomp.h"
}
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

constexpr u32 entry = 0x002660f0;
static RHookFn camera;
static int calls;

static void check_install() {
    using namespace Port::Mh3uQol;
    Reset();
    RCodeInfo info{};
    const char* names[] = {"uGameCamera::turnByInput", "uGameCamera::turnByInput"};
    const u32 addresses[] = {entry, entry};
    info.title_id = Port::Mh3u::Jpn::kTitle;
    info.text_base = 0x100000;
    info.text_size = 0x009f49a0;
    info.hook_names = names;
    info.hook_addrs = addresses;
    info.hook_count = 1;
    info.set_hook = [](u32 address, RHookFn hook) {
        assert(address == entry);
        camera = hook;
        return 1;
    };
    auto bad = info;
    bad.title_id ^= 1;
    assert(!InstallJapaneseCamera(bad));
    bad = info; bad.text_size++;
    assert(!InstallJapaneseCamera(bad));
    bad = info; bad.hook_count = 2;
    assert(!InstallJapaneseCamera(bad));
    const u32 usa[] = {0x00267104};
    bad = info; bad.hook_addrs = usa;
    assert(!InstallJapaneseCamera(bad));
    bad = info; bad.hook_names = nullptr;
    assert(!InstallJapaneseCamera(bad));
    bad = info; bad.set_hook = [](u32, RHookFn) { return 0; };
    assert(!InstallJapaneseCamera(bad) && !camera);
    assert(InstallJapaneseCamera(info) && camera && !Active());
}

int main() {
    check_install();
    using namespace Port::Hooks;
    constexpr u32 game = 0x08000000, players = game + 0x1000, hunter = game + 0x2000;
    constexpr u32 state = game + 0x4000, data = game + 0x5000;
    constexpr u32 table = 0x00c31be8, us_table = 0x00c3ba80;
    std::vector<u8> memory(data + 0x1000);
    RCtx ctx{};
    ctx.mem = memory.data();
    const auto run = [&](u32 block, u32 player) {
        ctx.r[1] = block;
        ctx.r[2] = player;
        const int before = calls;
        camera(&ctx, [](RCtx* c) {
            ++calls;
            c->r[0] = 99;
            c->r[1] = c->r[2] = 0;
        });
        assert(calls == before + 1 && ctx.r[0] == 99);
    };
    wr32(&ctx, 0x00c31ae0, game);
    wr32(&ctx, 0x00c368a0, players);
    wr8(&ctx, game + 0x2b, 1);
    wr32(&ctx, players + 0x24, hunter);
    wr32(&ctx, hunter + 0xd5c, state);
    for (u32 i = 0; i < 6; ++i) {
        const float eye = 400.f - i * 60.f, distance = 300, look = 150;
        std::memcpy(ctx.mem + table + i * 40 + 4, &eye, 4);
        std::memcpy(ctx.mem + table + i * 40 + 8, &distance, 4);
        std::memcpy(ctx.mem + table + i * 40 + 20, &look, 4);
    }
    wr8(&ctx, data + 0xa8, 2);
    wr32(&ctx, data + 0xac, us_table + 80);
    run(data, hunter);
    assert(!CameraTurnActive());  // a different camera's table
    wr32(&ctx, data + 0xac, table + 80);
    run(data, hunter + 16);
    run(data, 0);
    run(0, hunter);
    assert(!CameraTurnActive());
    AddCameraTurn(45, 45);  // old input from before a hunt
    run(data, hunter);
    assert(CameraTurnActive() && !rd32(&ctx, data + 0x94));
    AddCameraTurn(90, 5);
    run(data, hunter);
    assert(rd32(&ctx, data + 0x94) == 0xc000 && rd32(&ctx, data + 0x9c) == 0xc000);
    assert(!rd32(&ctx, data + 0x90) && !rd32(&ctx, data + 0x98));
    float eye;
    std::memcpy(&eye, ctx.mem + table + 84, 4);
    assert(eye < 280 && eye > 220);  // interpolated land camera
    assert(!rd32(&ctx, us_table + 84));
    wr8(&ctx, state + 0x3d, 3);
    AddCameraTurn(-90, 22.5);
    run(data, hunter);
    std::memcpy(&eye, ctx.mem + table + 84, 4);
    assert(eye == 280);  // restored on entering water
    assert(!rd32(&ctx, data + 0x94) && !rd32(&ctx, data + 0x9c));
    assert(rd32(&ctx, data + 0x90) == 4096 && rd32(&ctx, data + 0x98) == 4096);
    assert(rd8(&ctx, data + 0x110) == 1);
    run(data, hunter);
    assert(rd32(&ctx, data + 0x90) == 4096);
    constexpr float half = 180.f / 65536.f;
    AddCameraTurn(half, half);
    run(data, hunter);
    assert(!rd32(&ctx, data + 0x94) && rd32(&ctx, data + 0x90) == 4096);
    AddCameraTurn(half, half);
    run(data, hunter);
    assert(rd32(&ctx, data + 0x94) == 0xffff && rd32(&ctx, data + 0x90) == 4097);
    std::puts("MH3G camera registration, hunter checks, land and underwater turns passed");
}

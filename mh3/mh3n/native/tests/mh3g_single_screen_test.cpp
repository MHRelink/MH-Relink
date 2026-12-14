#include <doctest/doctest.h>

#include "mh3g_jpn.h"
#include "mh3u.h"

extern "C" {
#include "recomp.h"
}

namespace {
int HookPresent(std::uint32_t, RHookFn) { return 1; }
}

TEST_CASE("Japan ACG single screen requires all three named regional GUI hooks") {
    const char* names[] = {"mh3u:uGUI::draw", "mh3u:cGUIInstance::draw", "mh3u:nGUI::Draw::begin"};
    std::uint32_t addresses[] = {0x00540b58, 0x00294504, 0x00530ff8};
    RCodeInfo info{};
    info.title_id = Port::Mh3u::Jpn::kTitle;
    info.hook_names = names;
    info.hook_addrs = addresses;
    info.hook_count = 3;
    info.set_hook = HookPresent;
    std::vector<std::string> log;
    Port::Mh3u::Install(info, log);
    CHECK(Port::Mh3u::Active());
    CHECK(Port::Mh3u::Japanese());

    info.hook_count = 2;
    Port::Mh3u::Install(info, log);
    CHECK_FALSE(Port::Mh3u::Active());
    info.hook_count = 3;
    addresses[0] = 0x00549748;  // USA draw address with Japan's title must not enable guest writes.
    Port::Mh3u::Install(info, log);
    CHECK_FALSE(Port::Mh3u::Active());
    addresses[0] = 0x00540b58;
    info.hook_names = nullptr;
    Port::Mh3u::Install(info, log);
    CHECK_FALSE(Port::Mh3u::Active());

    info.title_id = Port::Mh3u::kTitle;
    Port::Mh3u::Install(info, log);
    CHECK(Port::Mh3u::Active());
    CHECK_FALSE(Port::Mh3u::Japanese());
    info.title_id = 0x0004000000126300ull;
    Port::Mh3u::Install(info, log);
    CHECK_FALSE(Port::Mh3u::Active());
    CHECK_FALSE(Port::Mh3u::Japanese());
}

TEST_CASE("Japan ACG menu and scene classes normalize across the removed language menus") {
    using Port::Mh3u::Jpn::UsaVtable;
    CHECK(UsaVtable(0x00b41d5c) == 0x00b4cdac);  // title scene
    CHECK(UsaVtable(0x00b5d6b0) == 0x00b6892c);  // village scene
    CHECK(UsaVtable(0x00b4ad14) == 0x00b55d70);  // common help and item panel
    CHECK(UsaVtable(0x00b4b8c8) == 0x00b56924);  // touch buttons
    CHECK(UsaVtable(0x00b53610) == 0x00b5e66c);  // New Game
    CHECK(UsaVtable(0x00b54850) == 0x00b5f9bc);  // Continue
    CHECK(UsaVtable(0x00b540f8) == 0x00b5f264);  // Playing Settings
    CHECK(UsaVtable(0x00b55d68) == 0x00b60fe4);  // quest board
    CHECK(UsaVtable(0x00b565e4) == 0x00b61860);  // title help frame
    CHECK(UsaVtable(0) == 0);
    CHECK(UsaVtable(0x08000000) == 0);
    CHECK(UsaVtable(0x00b4a000) == 0);
}

TEST_CASE("Japan ACG globals are explicit and unknown globals stay unmapped") {
    using Port::Mh3u::Jpn::Global;
    CHECK(Global(0x00ca8910) == 0x00c9e860);
    CHECK(Global(0x00ca898c) == 0x00c9e8dc);
    CHECK(Global(0x00c406a0) == 0x00c36808);
    CHECK(Global(0x00ca8924) == 0x00c9e874);
    CHECK(Global(0) == 0);
    CHECK(Global(0x00c40000) == 0);
}

TEST_CASE("Item HUD offsets reach both regional draw paths") {
    using namespace Port::Mh3u;
    struct ItemUnit { std::uint32_t usa, japan; };
    // getDTI and vtable slot 5 verified in both supplied games.
    const ItemUnit units[] = {{0x00b55820, 0x00b4a7c4}, {0x00b59170, 0x00b4e114},
                              {0x00b59390, 0x00b4e334}, {0x00b53e68, 0x00b48e18}};
    const char* names[] = {"mh3u:uGUI::draw", "mh3u:cGUIInstance::draw", "mh3u:nGUI::Draw::begin"};
    std::uint32_t addresses[] = {0x00540b58, 0x00294504, 0x00530ff8};
    std::uint8_t unmapped = 0;
    Memory memory{&unmapped, [](void*, std::uint32_t, std::uint32_t) { return false; }, nullptr};
    for (bool japan : {false, true}) {
        RCodeInfo info{};
        info.title_id = japan ? Jpn::kTitle : kTitle;
        info.hook_names = names;
        info.hook_addrs = addresses;
        info.hook_count = 3;
        info.set_hook = HookPresent;
        std::vector<std::string> log;
        Install(info, log);
        REQUIRE(Active());
        for (float move : {-90.f, 40.f, 0.f}) {
            Settings settings;
            settings.hud_dx[6] = move;
            settings.hud_dy[6] = move * .5f;
            Configure(settings);
            Frame(memory, 1);
            for (const auto& unit : units) {
                const auto vtable = japan ? unit.japan : unit.usa;
                for (bool gui : {false, true}) {
                    float size = -1, dx = -999, dy = -999, ax = -1, ay = -1;
                    bool hidden = true;
                    const bool moved = gui ? HudGuiDraw(0x08001000, vtable, false, 0, 0, &size, &dx, &dy, &ax, &ay, &hidden)
                                           : HudDraw(vtable, &size, &dx, &dy, &ax, &ay, &hidden);
                    CAPTURE(japan);
                    CAPTURE(vtable);
                    CAPTURE(gui);
                    CAPTURE(move);
                    CHECK(moved == (move != 0));
                    CHECK(dx == move);
                    CHECK(dy == move * .5f);
                    CHECK(size == 1.f);
                    CHECK(ax == 400.f);
                    CHECK(ay == 240.f);
                    CHECK_FALSE(hidden);
                }
            }
        }
    }
    CHECK(unmapped == 0);
}

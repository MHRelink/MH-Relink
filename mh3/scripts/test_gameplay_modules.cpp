// Standalone test of the real feature sources, using an isolated guest-memory image (no game/phone required).
#include <cassert>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>
#include "mh3u_online.h"
#include "mh3u_hp.h"
#include "mh3u_small_sync.h"
#include "mh3u_village.h"
#include "mh3u_eat.h"
#include "mh3u_end_wait.h"
#include "mh3u_item_scroll.h"
#ifndef MH3G_FEATURE_END_WAIT
#define MH3G_FEATURE_END_WAIT 1
#endif
#ifndef MH3G_FEATURE_HP
#define MH3G_FEATURE_HP 1
#endif
#ifndef MH3G_FEATURE_SMALL_SYNC
#define MH3G_FEATURE_SMALL_SYNC 1
#endif
#ifndef MH3G_FEATURE_VILLAGE
#define MH3G_FEATURE_VILLAGE 1
#endif
#ifndef MH3G_FEATURE_EAT
#define MH3G_FEATURE_EAT 1
#endif
namespace {
bool japanese = false;
Port::Hooks::GameState ui_state;
int checks = 0, original_calls = 0;
u32 triggers = 0;
bool skip_offered = false, skip_requested = false;
}
namespace Port::Mh3u {
bool Japanese() { return japanese; }
bool Active() { return true; }
Hooks::GameState State() { return ui_state; }
}
namespace Port::Hooks {
u32 Mh3uHostTriggers() { return triggers; }
void Mh3uEndSkip(bool offered, float, bool requested) { skip_offered=offered; skip_requested=requested; }
}
extern "C" void rc_call(RCtx*, u32) { assert(false && "research-only quest completion must not run"); }
#define CHECK(x) do { ++checks; assert(x); } while (false)
using namespace Port;
using namespace Port::Mh3uFeatureGame;
namespace {
struct Host : Platform {
    int role = 0;
    double seconds = 10;
    std::vector<std::uint8_t> incoming, sent;
    bool agreed = true, voted = false;
    void Log(LogLevel, const std::string&) override {}
    std::string UserDir() override { return {}; }
    void SetRefreshRate(double) override {}
    void SetTopScreenRows(std::uint32_t) override {}
    double GameSeconds() override { return seconds; }
    bool IsRunning() override { return true; }
    void RefreshScreenLayout() override {}
    void SetScreenOverlay(const ScreenOverlay&) override {}
    void SetTopScreenWidth(std::uint32_t) override {}
    bool SetOption(const std::string&, const std::string&) override { return false; }
    std::string GetOption(const std::string&) override { return {}; }
    void InstallNetSync(NetSyncMode, double, std::vector<std::string>&) override {}
    void VoteEndSkip(bool vote) override { voted=vote; }
    bool EndSkipAgreed() override { return agreed; }
    int LocalWirelessRole() override { return role; }
    void SendHostMessage(const std::vector<std::uint8_t>& m) override { sent = m; }
    bool TakeHostMessage(std::vector<std::uint8_t>* m, std::uint32_t) override {
        if (incoming.empty()) return false;
        m->swap(incoming); incoming.clear(); return true;
    }
};
struct Fixture {
    std::vector<u8> bytes = std::vector<u8>(0x08100000);
    RCtx ctx{};
    Host host;
    static constexpr u32 game=0x08000000, players=0x08001000, hunter=0x08002000, state=0x08004000;
    static constexpr u32 area=0x08008000, top_area=0x0800c000, enemy=0x08010000, monster=0x08012000;
    static constexpr u32 lobby=0x08020000, pad=0x08028000, table=0x00c00000;
    explicit Fixture(bool jp) {
        japanese=jp; ui_state={}; ctx.mem=bytes.data(); Mh3uOnline::Reset();
        wr32(&ctx, Address(0xc3b978),game); wr32(&ctx, Address(0xc40738),players);
        wr32(&ctx, players+0x20,hunter); wr32(&ctx,hunter+0xd5c,state);
        wr32(&ctx, Address(0xca8910),area); wr32(&ctx,area+0x3818,1); wr32(&ctx,area+0x3820,top_area);
        wr32(&ctx, Address(0xc1bff8),enemy); wr32(&ctx,enemy+0x14,monster);
        wr32(&ctx, Address(0xc394a0),table); wr32(&ctx,Address(0xc406c0),lobby); wr32(&ctx,Address(0xc1bcb0),pad);
        std::vector<std::string> lines; Mh3uOnline::Install(&host,nullptr,lines);
    }
    void Town(bool port) {
        wr32(&ctx,top_area,Address(0xb54fb4)); wr8(&ctx,game+0x41,port?1:0);
    }
    void Quest(int id=11101) { wr32(&ctx,top_area,Address(0xb63bc8)); wr32(&ctx,game+0x44,id); }
};
void Original(RCtx* ctx) { ++original_calls; rc_hook_return(ctx); }
void VillageOriginal(RCtx* ctx) {
    CHECK(rd8(ctx,Fixture::game+0x41)==0); ++original_calls;
    wr16(ctx,ctx->r[1]+0x18,1); rc_hook_return(ctx);
}
bool ItemMemoryMapped(void* user, u32 address, u32 size) {
    const auto* f = static_cast<const Fixture*>(user);
    return address >= 0x00100000 && std::uint64_t(address) + size <= f->bytes.size();
}
void ItemInputOriginal(RCtx* ctx) {
    const u32 state = rd32(ctx, ctx->r[0] + 0xd5c);
    // Original USA 008AFC60..6C / Japan 008A5D80..8C rebuilds the command word here.
    wr32(ctx, state + 0x1c0, rd32(ctx, state + 0x1c4));
    ctx->r[0] = 0x1234;
}
void CheckItemScroll(bool jp) {
    Fixture f(jp); auto* c = &f.ctx;
    Mh3u::Memory memory{c->mem, ItemMemoryMapped, &f}; Mh3u::Guest g(memory);
    constexpr u32 id = 0x08007000;
    wr32(c, jp ? 0x00c36808 : 0x00c406a0, id);
    constexpr u32 table = 0x00c00000;
    wr32(c, jp ? 0x00caf8a4 : 0x00cb9954, table);
    auto pouch = [&](int slot, u16 id, int quantity) {
        wr16(c, f.state + 0x4d0 + 4 * slot, id);
        wr16(c, f.state + 0x4d2 + 4 * slot, quantity);
    };
    auto item = [&](u16 id, u8 type, u8 flags) {
        wr8(c, table + 20 * id, type); wr8(c, table + 20 * id + 2, flags);
    };
    pouch(2, 10, 5); item(10, 0, 8);
    pouch(6, 11, 1); item(11, 0, 0);       // no selectable flag
    pouch(8, 12, 0); item(12, 0, 8);       // empty
    pouch(9, 0x5fd, 1);                    // invalid metadata index
    pouch(10, 13, 1); item(13, 1, 8);      // excluded type
    pouch(12, 14, 1); item(14, 4, 8);      // excluded type
    pouch(14, 15, 1); item(15, 0, 8);
    pouch(20, 16, 1); item(16, 0, 8);
    Hooks::GameState s{}; s.place = Hooks::GameState::PLACE_QUEST; s.menu = 0; s.item_bar_shown = 1;
    Mh3u::ItemScroll::Reset();
    wr32(c, f.state + 0x560, 0xbeef0002); wr32(c, f.state + 0x564, 0x11223300);
    const u32 pouch_before = rd32(c, f.state + 0x4d0 + 4 * 2);
    Mh3u::ItemScroll::Scroll(1); Mh3u::ItemScroll::Frame(g, s);
    CHECK(rd16(c, f.state + 0x560) == 14); CHECK(rd32(c, f.state + 0x560) >> 16 == 0xbeef);
    CHECK(rd32(c, f.state + 0x564) == 0x13223300); CHECK(rd32(c, f.state + 0x4d0 + 4 * 2) == pouch_before);
    Mh3u::ItemScroll::Scroll(1); Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 20);
    Mh3u::ItemScroll::Scroll(4); Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 2); // wraps and consumes all steps
    Mh3u::ItemScroll::Scroll(-1); Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 20);
    Mh3u::ItemScroll::Scroll(-2); Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 2);
    Mh3u::ItemScroll::Scroll(1); s.menu = 1; Mh3u::ItemScroll::Frame(g, s);
    s.menu = 0; Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 2); // blocked input is discarded
    for (int block = 0; block < 4; ++block) {
        if (block == 0) wr8(c, f.state + 0x3e, 8);
        if (block == 1) wr8(c, f.state + 0x3e, 6), wr16(c, f.state + 0x40, 0x1b);
        if (block == 2) s.item_bar_shown = 0, wr8(c, f.state + 0x3e, 0);
        if (block == 3) s.place = Hooks::GameState::PLACE_TOWN, s.item_bar_shown = 1;
        Mh3u::ItemScroll::Scroll(1); Mh3u::ItemScroll::Frame(g, s);
        s = Hooks::GameState{}; s.place = Hooks::GameState::PLACE_QUEST; s.menu = 0; s.item_bar_shown = 1;
        wr8(c, f.state + 0x3e, 0); wr16(c, f.state + 0x40, 0);
        Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 2);
    }
    ui_state = s;
    auto input = [&] { c->r[0] = f.hunter; Mh3u::ItemScroll::PlayerInput(c, ItemInputOriginal); };
    wr32(c, f.state + 0x70, 0x8000); wr32(c, f.state + 0x1c4, 0x20000);
    Mh3u::ItemScroll::Hold(true); input();
    CHECK(rd32(c, f.state + 0x1c0) == 0x20800); // native row, no camera-reset command 0
    CHECK(rd32(c, f.state + 0x1c4) == 0x20000); // original input source is never changed
    CHECK(rd32(c, f.state + 0x70) == 0x8000);   // never select the other item layout (bit 20)
    CHECK(c->r[0] == 0x1234);                  // keep the original call's result
    Mh3u::ItemScroll::Hold(false); input(); CHECK(rd32(c, f.state + 0x1c0) == 0x20000);
    wr32(c, f.state + 0x1c4, 0x20801); // a real L/camera input must survive
    Mh3u::ItemScroll::Hold(true); input(); CHECK(rd32(c, f.state + 0x1c0) == 0x20801);
    Mh3u::ItemScroll::Hold(false); input(); CHECK(rd32(c, f.state + 0x1c0) == 0x20801);
    wr32(c, f.state + 0x1c4, 0); Mh3u::ItemScroll::Hold(true);
    for (int block = 0; block < 15; ++block) {
        if (block == 0) ui_state.menu = 1;
        if (block == 1) ui_state.place = Hooks::GameState::PLACE_TOWN;
        if (block == 2) ui_state.item_bar_shown = 0;
        if (block == 3) wr8(c, f.state + 0x3e, 8);
        if (block == 4) wr8(c, f.state + 0x3e, 9);
        if (block == 5) wr8(c, f.state + 0x3e, 6), wr16(c, f.state + 0x40, 0x1b);
        if (block == 6) wr8(c, f.state + 0x3e, 6), wr16(c, f.state + 0x40, 0x23);
        if (block >= 7 && block <= 9) wr8(c, f.state + 0xb9e + block - 7, 1);
        if (block == 10) wr16(c, f.state + 0x40, 0xa6);
        if (block == 11) wr16(c, f.state + 0x40, 0xb1);
        if (block == 12) wr8(c, f.state + 0x3e, 0xc), wr16(c, f.state + 0x40, 0xb);
        if (block == 13) wr32(c, id + 0x18, 0x08008000); // a menu opened since the HUD snapshot
        if (block == 14) wr8(c, id + (jp ? 0x36a : 0x39a), 1);
        input(); CHECK(rd32(c, f.state + 0x1c0) == 0);
        ui_state = s; wr8(c, f.state + 0x3e, 0); wr16(c, f.state + 0x40, 0);
        wr8(c, f.state + 0xb9e, 0); wr8(c, f.state + 0xb9f, 0); wr8(c, f.state + 0xba0, 0);
        wr32(c, id + 0x18, 0); wr8(c, id + (jp ? 0x36a : 0x39a), 0);
    }
    Mh3u::ItemScroll::AfterInput(c, f.hunter + 4); CHECK(rd32(c, f.state + 0x1c0) == 0); // other player
    wr8(c, f.game + 0x2b, 8); input(); CHECK(rd32(c, f.state + 0x1c0) == 0);
    wr8(c, f.game + 0x2b, 0);
    wr32(c, f.hunter + 0xd5c, 0); Mh3u::ItemScroll::AfterInput(c, f.hunter);
    CHECK(rd32(c, f.state + 0x1c0) == 0); wr32(c, f.hunter + 0xd5c, f.state);
    wr32(c, jp ? 0x00caf8a4 : 0x00cb9954, 0xfffffff0);
    Mh3u::ItemScroll::Scroll(1); Mh3u::ItemScroll::Frame(g, s); CHECK(rd16(c, f.state + 0x560) == 2);
    Mh3u::ItemScroll::Reset();
}
void CheckRegion(bool jp) {
    Fixture f(jp); auto* c=&f.ctx;
    CHECK(AddressFor(true,0xc394a0)==0xc2f608);
    CHECK(AddressFor(true,0xdeadbeef)==0);
    f.Town(true); CHECK(CurrentPlace(c)==PORT);
    f.Town(false); CHECK(CurrentPlace(c)==MOGA);
    f.Quest(); CHECK(CurrentPlace(c)==QUEST);
    CHECK(Mh3uOnline::Supports("monster_hp_1")==bool(MH3G_FEATURE_HP));
    CHECK(Mh3uOnline::Supports("sync_small_monsters")==bool(MH3G_FEATURE_SMALL_SYNC));
    CHECK(Mh3uOnline::Supports("village_in_hub")==bool(MH3G_FEATURE_VILLAGE));
    CHECK(Mh3uOnline::Supports("eat_fast")==bool(MH3G_FEATURE_EAT));
    CHECK(Mh3uOnline::Supports("skip_end")==bool(MH3G_FEATURE_END_WAIT));
#if MH3G_FEATURE_END_WAIT
    constexpr u32 quest_system=0x08030000, block=0x08040000;
    wr32(c,Address(0xc409d0),quest_system); wr32(c,quest_system+0xaf98,block);
    wr8(c,block+0x2c,2); wr8(c,block+0x2d,1); wr32(c,block+0x24,3600); wr8(c,f.game+0x16e,3);
    wr32(c,block+0x86b0,0x123); wr32(c,block+0x86b4,0x456);
    f.host.agreed=false; triggers=0xc00; Mh3uEndWait::Frame(c);
    CHECK(skip_offered && !skip_requested); f.host.seconds+=1.1; Mh3uEndWait::Frame(c);
    CHECK(f.host.voted && skip_requested); CHECK(rd32(c,block+0x24)==3600);
    f.host.agreed=true; Mh3uEndWait::Frame(c); CHECK(rd32(c,block+0x24)==0);
    CHECK(rd32(c,block+0x86b0)==0 && rd32(c,block+0x86b4)==0);
    wr8(c,block+0x2c,0); Mh3uEndWait::Frame(c); CHECK(!f.host.voted);
    wr8(c,block+0x2c,2); wr32(c,block+0x24,3600); f.host.agreed=false;
    Mh3uEndWait::Frame(c); f.host.seconds+=1.1; Mh3uEndWait::Frame(c); CHECK(f.host.voted);
    CHECK(Mh3uOnline::SetOption("skip_end","off")); CHECK(!f.host.voted);
    f.host.agreed=true; Mh3uEndWait::Frame(c); CHECK(rd32(c,block+0x24)==3600);
    CHECK(Mh3uOnline::SetOption("skip_end","ZL+ZR")); f.host.agreed=false;
    Mh3uEndWait::Frame(c); f.host.seconds+=1.1; Mh3uEndWait::Frame(c); CHECK(f.host.voted);
    wr32(c,quest_system+0xaf98,0); Mh3uEndWait::Frame(c); CHECK(!f.host.voted);
    wr32(c,quest_system+0xaf98,block); triggers=0; Mh3uEndWait::Frame(c); CHECK(!f.host.voted);
    CHECK(Mh3uOnline::SetOption("skip_end","off")); triggers=0; wr8(c,block+0x2c,2); wr32(c,block+0x24,3600);
    Mh3uEndWait::Frame(c); f.host.seconds+=2; Mh3uEndWait::Frame(c); CHECK(rd32(c,block+0x24)==3600);
    wr8(c,block+0x2c,0); Mh3uEndWait::Frame(c);
#else
    CHECK(!Mh3uOnline::SetOption("skip_end","ZL+ZR"));
#endif
#if MH3G_FEATURE_HP
    for (u32 r=0;r<128;++r) for(u32 n=0;n<8;++n) wr32(c,f.table+r*32+n*4,AsWord(n<2?1.0f:0.0f));
    CHECK(Mh3uOnline::SetOption("monster_hp_1","2.00"));
    CHECK(Mh3uOnline::SetOption("monster_hp_2","3.00"));
    f.Town(true); Mh3uHp::Frame(c); f.Quest(); Mh3uHp::Frame(c);
    CHECK(AsFloat(rd32(c,f.table))==2.0f);
    CHECK(AsFloat(rd32(c,f.table+127*32))==2.0f);
    CHECK(AsFloat(rd32(c,f.table+4))==1.0f);  // attack and other columns stay unchanged
    wr32(c,f.monster+4,2); wr32(c,f.monster+0xdec,1); wr32(c,f.monster+0x1558,50); wr32(c,f.monster+0x155c,100);
    wr32(c,f.players+0x24,f.hunter); Mh3uHp::Frame(c);
    CHECK(AsFloat(rd32(c,f.table))==3.0f);
    CHECK(rd32(c,f.monster+0x1558)==75 && rd32(c,f.monster+0x155c)==150);
    wr32(c,f.table+32,AsWord(7.0f));  // a user's independent edit must survive restoration
    f.Town(true); Mh3uHp::Frame(c);
    CHECK(AsFloat(rd32(c,f.table))==1.0f); CHECK(AsFloat(rd32(c,f.table+32))==7.0f);
    f.Town(false); Mh3uHp::Frame(c); f.Quest(101); Mh3uHp::Frame(c);
    CHECK(AsFloat(rd32(c,f.table))==1.0f);  // a village quest in its own village is never scaled
    f.Town(true); Mh3uHp::Frame(c); f.Quest(101); Mh3uHp::Frame(c);
    CHECK(AsFloat(rd32(c,f.table))==6.0f);  // independent village factor, not a call to the village module
    f.Town(true); Mh3uHp::Frame(c);
    CHECK(Mh3uOnline::SetOption("monster_hp_1","nan"));
    CHECK(Mh3uOnline::SetOption("monster_hp_2","1.00"));
    wr32(c,f.players+0x24,0); f.Quest(); Mh3uHp::Frame(c); CHECK(AsFloat(rd32(c,f.table))==1.0f);
    f.Town(true); Mh3uHp::Frame(c); f.host.role=1; f.host.seconds+=3; Mh3uHp::Frame(c);
    CHECK(f.host.sent.size()==28); auto packet=f.host.sent;
    f.host.role=2; const float three=3.0f; std::memcpy(packet.data()+8,&three,4); f.host.incoming=packet;
    Mh3uHp::Frame(c); f.Quest(); Mh3uHp::Frame(c); CHECK(AsFloat(rd32(c,f.table))==3.0f);
    f.Town(true); Mh3uHp::Frame(c); packet[5]=4; f.host.incoming=packet; f.host.role=0; Mh3uHp::Frame(c);
    f.host.role=2; f.Quest(); Mh3uHp::Frame(c); CHECK(AsFloat(rd32(c,f.table))==1.0f);
    f.host.role=0; f.Town(true); Mh3uHp::Frame(c);
#else
    CHECK(!Mh3uOnline::SetOption("monster_hp_1","2"));
#endif
#if MH3G_FEATURE_EAT
    CHECK(Mh3uOnline::SetOption("eat_fast","on"));
    wr16(c,f.state+0x40,0x35); wr32(c,f.state+0x600,AsWord(1.0f)); Mh3uEat::Frame(c);
    CHECK(rd16(c,f.state+0xe0e)==0xb1); CHECK(AsFloat(rd32(c,f.state+0x600))==1.8f);
    Mh3uOnline::SetOption("eat_fast","faster"); Mh3uEat::Frame(c); CHECK(AsFloat(rd32(c,f.state+0x600))==2.5f);
    Mh3uOnline::SetOption("eat_fast","off"); Mh3uEat::Frame(c);
    CHECK(rd16(c,f.state+0xe0e)==0); CHECK(AsFloat(rd32(c,f.state+0x600))==1.0f);
    wr16(c,f.state+0xdfc,0xb1); Mh3uOnline::SetOption("eat_fast","on"); Mh3uEat::Frame(c);
    CHECK(rd16(c,f.state+0xe0e)==0); Mh3uOnline::SetOption("eat_fast","off"); Mh3uEat::Frame(c);
    CHECK(rd16(c,f.state+0xdfc)==0xb1);  // never remove an existing real skill
    wr16(c,f.state+0xdfc,0); Mh3uOnline::SetOption("eat_fast","on"); Mh3uEat::Frame(c);
    wr16(c,f.state+0xe0e,0x123); wr32(c,f.state+0x600,AsWord(4.0f));
    Mh3uOnline::SetOption("eat_fast","off"); Mh3uEat::Frame(c);
    CHECK(rd16(c,f.state+0xe0e)==0x123); CHECK(AsFloat(rd32(c,f.state+0x600))==4.0f);
    wr32(c,f.hunter+0xd5c,0); Mh3uEat::Frame(c); CHECK(LocalState(c)==0); wr32(c,f.hunter+0xd5c,f.state);
#else
    CHECK(!Mh3uOnline::SetOption("eat_fast","on"));
#endif
#if MH3G_FEATURE_VILLAGE
    f.Town(true); ui_state.touch_menu=1; ui_state.touch_menu_place=4;
    const u32 list=f.lobby+0x6248; wr8(c,list,3); wr8(c,list+1,0); wr32(c,f.pad+0xdc,8);
    Mh3uVillage::Frame(c); CHECK(rd16(c,list+0x1ac)==0);
    c->r[1]=list; Mh3uOnline::ListBuild(c,VillageOriginal); CHECK(rd8(c,f.game+0x41)==1);
    wr32(c,f.pad+0xdc,0); Mh3uOnline::SetOption("village_in_hub","off"); Mh3uVillage::Frame(c);
    int before=original_calls; Mh3uOnline::ListBuild(c,Original); CHECK(original_calls==before+1);
    CHECK(rd8(c,f.game+0x41)==1);
#else
    CHECK(!Mh3uOnline::SetOption("village_in_hub","on"));
    int before=original_calls; Mh3uOnline::ListBuild(c,Original); CHECK(original_calls==before+1);
#endif
#if MH3G_FEATURE_SMALL_SYNC
    f.Quest(); f.host.role=1; wr32(c,f.players+0x24,f.hunter);
    wr8(c,f.state+0x56,1); wr32(c,f.monster+4,2); const u32 status=f.monster+0xd60;
    wr8(c,status,1); wr16(c,status+0x1c,32); wr32(c,status+0x8c,0); wr8(c,status+0xef,1); wr8(c,status+0xf1,7);
    Mh3uSmallSync::Frame(c); std::this_thread::sleep_for(std::chrono::milliseconds(760)); Mh3uSmallSync::Frame(c);
    CHECK(rd32(c,status+0x8c)==8); CHECK(rd8(c,status+0xf1)==0);
    c->r[2]=f.pad; wr16(c,f.pad+4,32); c->r[1]=1;
    int before_small=original_calls; Mh3uOnline::EmReceive(c,Original); CHECK(original_calls==before_small);
    Mh3uOnline::SetOption("sync_small_monsters","off"); Mh3uSmallSync::Frame(c);
    CHECK(rd32(c,status+0x8c)==0); CHECK(rd8(c,status+0xef)==1); CHECK(rd8(c,status+0xf1)==7);
    Mh3uOnline::EmReceive(c,Original); CHECK(original_calls==before_small+1);
    // Naturally synchronized monsters are owned by the game, not by this module.
    wr32(c,status+0x8c,8); wr8(c,status+0xf1,2); Mh3uOnline::SetOption("sync_small_monsters","on");
    std::this_thread::sleep_for(std::chrono::milliseconds(40)); Mh3uSmallSync::Frame(c);
    std::this_thread::sleep_for(std::chrono::milliseconds(760)); Mh3uSmallSync::Frame(c);
    CHECK(rd8(c,status+0xf1)==2); before_small=original_calls; Mh3uOnline::EmReceive(c,Original);
    CHECK(original_calls==before_small+1);
    Mh3uOnline::SetOption("sync_small_monsters","off"); Mh3uSmallSync::Frame(c); CHECK(rd32(c,status+0x8c)==8);
#else
    CHECK(!Mh3uOnline::SetOption("sync_small_monsters","on"));
    int before_small=original_calls; Mh3uOnline::EmReceive(c,Original); CHECK(original_calls==before_small+1);
#endif
}
}
int main() {
    CheckRegion(false); CheckRegion(true);
    CheckItemScroll(false); CheckItemScroll(true);
    std::printf("gameplay modules: %d checks passed (USA and Japan; HP=%d small=%d village=%d eat=%d end=%d)\n",
        checks,MH3G_FEATURE_HP,MH3G_FEATURE_SMALL_SYNC,MH3G_FEATURE_VILLAGE,MH3G_FEATURE_EAT,MH3G_FEATURE_END_WAIT);
}

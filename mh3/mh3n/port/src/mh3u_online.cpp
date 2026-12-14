#include "mh3u_online.h"
#include "mh3u_feature_game.h"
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
#ifndef MH3G_FEATURE_END_WAIT
#define MH3G_FEATURE_END_WAIT 1
#endif
#if MH3G_FEATURE_END_WAIT
#include "mh3u_end_wait.h"
#endif
#if MH3G_FEATURE_HP
#include "mh3u_hp.h"
#endif
#if MH3G_FEATURE_SMALL_SYNC
#include "mh3u_small_sync.h"
#endif
#if MH3G_FEATURE_VILLAGE
#include "mh3u_village.h"
#endif
#if MH3G_FEATURE_EAT
#include "mh3u_eat.h"
#endif
namespace Port::Mh3uOnline {
void Reset() {
#if MH3G_FEATURE_END_WAIT
    Mh3uEndWait::Reset();
#endif
#if MH3G_FEATURE_HP
    Mh3uHp::Reset();
#endif
#if MH3G_FEATURE_SMALL_SYNC
    Mh3uSmallSync::Reset();
#endif
#if MH3G_FEATURE_VILLAGE
    Mh3uVillage::Reset();
#endif
#if MH3G_FEATURE_EAT
    Mh3uEat::Reset();
#endif
}
bool SetOption(const std::string& key, const std::string& value) {
#if MH3G_FEATURE_END_WAIT
    if (Mh3uEndWait::SetOption(key, value)) return true;
#endif
#if MH3G_FEATURE_HP
    if (Mh3uHp::SetOption(key, value)) return true;
#endif
#if MH3G_FEATURE_SMALL_SYNC
    if (Mh3uSmallSync::SetOption(key, value)) return true;
#endif
#if MH3G_FEATURE_VILLAGE
    if (Mh3uVillage::SetOption(key, value)) return true;
#endif
#if MH3G_FEATURE_EAT
    if (Mh3uEat::SetOption(key, value)) return true;
#endif
    (void)key; (void)value;
    return false;
}
bool Supports(const std::string& key) {
    if (key == "skip_end" || key == "skip_end_hold") return MH3G_FEATURE_END_WAIT;
    if (key.compare(0, 11, "monster_hp_") == 0) return MH3G_FEATURE_HP;
    if (key == "sync_small_monsters") return MH3G_FEATURE_SMALL_SYNC;
    if (key == "village_in_hub") return MH3G_FEATURE_VILLAGE;
    if (key == "eat_fast") return MH3G_FEATURE_EAT;
    return true;
}
void Install(Platform* platform, Mh3uFeatureGame::LogFn log, std::vector<std::string>& lines) {
#if MH3G_FEATURE_END_WAIT
    Mh3uEndWait::Install(platform, log);
#endif
#if MH3G_FEATURE_HP
    Mh3uHp::Install(platform, log);
#endif
#if MH3G_FEATURE_SMALL_SYNC
    Mh3uSmallSync::Install(platform, log);
#endif
#if MH3G_FEATURE_VILLAGE
    Mh3uVillage::Install(platform, log);
#endif
    (void)platform; (void)log;
    lines.push_back("MH3U/MH3G: independent health / small-sync / village / eating / quest-end modules configured");
}
void Frame(RCtx* ctx) {
    if (!Mh3u::Active()) return;
#if MH3G_FEATURE_END_WAIT
    Mh3uEndWait::Frame(ctx);
#endif
#if MH3G_FEATURE_HP
    Mh3uHp::Frame(ctx);
#endif
#if MH3G_FEATURE_SMALL_SYNC
    Mh3uSmallSync::Frame(ctx);
#endif
#if MH3G_FEATURE_VILLAGE
    Mh3uVillage::Frame(ctx);
#endif
#if MH3G_FEATURE_EAT
    Mh3uEat::Frame(ctx);
#endif
    (void)ctx;
}
void EmReceive(RCtx* ctx, RFunc original) {
#if MH3G_FEATURE_SMALL_SYNC
    Mh3uSmallSync::EmReceive(ctx, original);
#else
    original(ctx);
#endif
}
void ListBuild(RCtx* ctx, RFunc original) {
#if MH3G_FEATURE_VILLAGE
    Mh3uVillage::ListBuild(ctx, original);
#else
    original(ctx);
#endif
}
}

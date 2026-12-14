#pragma once
#include "mh3u_feature_game.h"
namespace Port::Mh3uEndWait {
void Reset();
bool SetOption(const std::string& key, const std::string& value);
void Install(Platform* platform, Mh3uFeatureGame::LogFn log);
void Frame(RCtx* ctx);
}

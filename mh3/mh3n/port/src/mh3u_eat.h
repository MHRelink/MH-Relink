#pragma once
#include "mh3u_feature_game.h"
namespace Port::Mh3uEat {
void Reset();
bool SetOption(const std::string& key, const std::string& value);
void Frame(RCtx* ctx);
}

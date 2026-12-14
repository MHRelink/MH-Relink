// Entry points only; each feature owns its state and has a separate CMake switch.
#pragma once
#include <string>
#include <vector>
struct RCtx;
namespace Port { class Platform; }
namespace Port::Mh3uOnline {
void Reset();
bool SetOption(const std::string& key, const std::string& value);
bool Supports(const std::string& key);
void Install(Platform* platform, void (*log)(const std::string&), std::vector<std::string>& lines);
void Frame(RCtx* ctx);
void EmReceive(RCtx* ctx, void (*original)(RCtx*));
void ListBuild(RCtx* ctx, void (*original)(RCtx*));
}

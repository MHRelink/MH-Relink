// Optional decorator: ordinary data cheats keep using their original target.
#pragma once

#include <memory>
#include "cheats/gateway_cheat.h"

namespace mh4n {
class CodeHost;
namespace cheats {
std::shared_ptr<CheatTarget> WithInstructionCheats(std::shared_ptr<CheatTarget> target,
                                                 CodeHost& host, volatile u32* preempt_flag);
}  // namespace cheats
}  // namespace mh4n

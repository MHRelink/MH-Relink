#include "instruction_cheats.h"

#if __has_include("recomp.h") && defined(MH4N_INTERP_AVAILABLE) && defined(MH4N_INSTRUCTION_CHEATS_AVAILABLE)
#include <utility>
#include <vector>
#include "cpu/interp/interp.h"
#include "mh4n/log.h"
#include "cpu/recomp_c.h"  // last: short macros

namespace mh4n::cheats {
namespace {
class InstructionTarget final : public CheatTarget {
public:
    InstructionTarget(std::shared_ptr<CheatTarget> target, CodeHost& host, volatile u32* flag,
                      RSetInstructionCheats bind, RInstructionCheatIsCode is_code, RInstructionCheatStep step)
        : target_(std::move(target)), interpreter_(host, flag, ""), bind_(bind), is_code_(is_code), step_(step) {}
    ~InstructionTarget() override {
        if (!pages_.empty()) bind_(nullptr, nullptr, nullptr);
    }
    u8 Read8(u32 address) override { return target_->Read8(address); }
    u16 Read16(u32 address) override { return target_->Read16(address); }
    u32 Read32(u32 address) override { return target_->Read32(address); }
    void Write8(u32 address, u8 value) override {
        const auto before = Read8(address);
        target_->Write8(address, value);
        if (Read8(address) != before) Changed(address, 1);
    }
    void Write16(u32 address, u16 value) override {
        const auto before = Read16(address);
        target_->Write16(address, value);
        if (Read16(address) != before) Changed(address, 2);
    }
    void Write32(u32 address, u32 value) override {
        const auto before = Read32(address);
        target_->Write32(address, value);
        if (Read32(address) != before) Changed(address, 4);
    }
    u32 PadState() override { return target_->PadState(); }

private:
    void Changed(u32 address, u32 size) {
        const u64 end = u64(address) + size;
        bool first = false;
        for (u64 page = u64(address) >> 12; page <= (end - 1) >> 12 && page < (1u << 20); ++page) {
            if (!is_code_(static_cast<u32>(page))) continue;
            if (pages_.empty()) { pages_.resize(1u << 20); first = true; }
            pages_[page] = 1;
        }
        if (first) {
            bind_(pages_.data(), Run, this);
            MH4N_LOG(Info, "Cheats", "instruction writes active at {:08X}; executing changed code from memory", address);
        }
    }
    static void Run(void* user, RCtx* ctx, u32 pc, u32 return_to, u32 return_sp, u32 prepaid) {
        auto& self = *static_cast<InstructionTarget*>(user);
        self.interpreter_.RunPatched(*ctx, pc, return_to, return_sp, prepaid, self.step_);
    }

    std::shared_ptr<CheatTarget> target_;
    Interpreter interpreter_;
    RSetInstructionCheats bind_;
    RInstructionCheatIsCode is_code_;
    RInstructionCheatStep step_;
    std::vector<u8> pages_;
};
}  // namespace

std::shared_ptr<CheatTarget> WithInstructionCheats(std::shared_ptr<CheatTarget> target,
                                                 CodeHost& host, volatile u32* preempt_flag) {
    if (const auto* library = host.Library()) {
        auto bind = reinterpret_cast<RSetInstructionCheats>(library->Symbol("rc_set_instruction_cheats"));
        auto is_code = reinterpret_cast<RInstructionCheatIsCode>(library->Symbol("rc_instruction_cheat_is_code"));
        auto step = reinterpret_cast<RInstructionCheatStep>(library->Symbol("rc_instruction_cheat_tunable"));
        if (bind && is_code && step)
            return std::make_shared<InstructionTarget>(std::move(target), host, preempt_flag, bind, is_code, step);
        MH4N_LOG(Warning, "Cheats", "code library has no instruction-cheat bridge; rebuild it to run instruction cheats");
    }
    return target;
}
}  // namespace mh4n::cheats
#else
namespace mh4n::cheats {
std::shared_ptr<CheatTarget> WithInstructionCheats(std::shared_ptr<CheatTarget> target, CodeHost&, volatile u32*) {
    return target;
}
}  // namespace mh4n::cheats
#endif

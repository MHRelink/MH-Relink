// Real generated native functions + Gateway engine + interpreter; all program bytes are synthetic.
#include <doctest/doctest.h>

#if !defined(MH4N_INSTRUCTION_CHEATS_TEST_DIR) || !defined(MH4N_INTERP_AVAILABLE) || !defined(MH4N_INSTRUCTION_CHEATS_AVAILABLE)
TEST_CASE("instruction cheats need their synthetic code library" * doctest::skip()) {}
#else
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include "cheat_instructions/instruction_cheats.h"
#include "cheats/cheat_engine.h"
#include "cpu/interp/interp.h"
#include "mh4n/memory.h"
#include "cpu/recomp_c.h"  // last: short macros

using namespace mh4n;
using namespace mh4n::cheats;

namespace {
constexpr u32 kCode = 0x100000, kStack = 0x210000, kReturn = 0x180000;
int hook_calls;
void Hook(RCtx* ctx, RFunc original) { ++hook_calls; original(ctx); ctx->r[0] += 10; }

struct MemoryTarget final : CheatTarget {
    GuestMemory& memory;
    u32 pad = 0;
    explicit MemoryTarget(GuestMemory& memory) : memory(memory) {}
    u8 Read8(u32 a) override { return memory.Read<u8>(a).value_or(0); }
    u16 Read16(u32 a) override { return memory.Read<u16>(a).value_or(0); }
    u32 Read32(u32 a) override { return memory.Read<u32>(a).value_or(0); }
    void Write8(u32 a, u8 v) override { memory.Write(a, v); }
    void Write16(u32 a, u16 v) override { memory.Write(a, v); }
    void Write32(u32 a, u32 v) override { memory.Write(a, v); }
    u32 PadState() override { return pad; }
};

struct Machine {
    volatile u32 preempt = 0;
    std::unique_ptr<GuestMemory> memory = GuestMemory::Create();
    std::unique_ptr<CodeHost> host;
    std::unique_ptr<Interpreter> missing;
    std::shared_ptr<MemoryTarget> raw;
    std::shared_ptr<CheatTarget> target;
    std::unique_ptr<GuestThread> thread;
    CheatEngine engine;
    std::function<void()> on_svc, on_budget;
    bool done = false;

    explicit Machine(bool deterministic = false) {
        REQUIRE(memory);
        REQUIRE(IsSuccess(memory->Map(kCode, 0x10000, MemPerm::ReadWriteExecute, MemState::Code)));
        REQUIRE(IsSuccess(memory->Map(kStack - 0x10000, 0x10000, MemPerm::ReadWrite, MemState::Private)));
        std::ifstream input(std::string(MH4N_INSTRUCTION_CHEATS_TEST_DIR) + "/code.bin", std::ios::binary);
        const std::string code{std::istreambuf_iterator<char>(input), {}};
        REQUIRE(code.size() == 0x10000);
        REQUIRE(memory->WriteBlock(kCode, code.data(), static_cast<u32>(code.size())));
        host = std::make_unique<CodeHost>(*memory);
        std::string error;
        auto library = CodeLibrary::Load(std::string(MH4N_INSTRUCTION_CHEATS_TEST_DIR) +
                                         (deterministic ? "/instruction_cheats_det.so" : "/instruction_cheats.so"),
                                         deterministic, &preempt, &error);
        REQUIRE_MESSAGE(library, error);
        REQUIRE(library->Symbol("rc_set_instruction_cheats"));
        host->SetLibrary(std::move(library));
        host->SetSvcHandler([this](RCtx&, u32, u32) { if (on_svc) on_svc(); });
        host->SetBudgetHandler([this](RCtx&) {
            preempt = 0;
            if (on_budget) on_budget();
            thread->Yield();
        });
        missing = std::make_unique<Interpreter>(*host, &preempt, "");
        missing->Install();
        raw = std::make_shared<MemoryTarget>(*memory);
        target = WithInstructionCheats(raw, *host, &preempt);
    }
    void Apply(const std::string& codes, bool enabled = true) {
        // The build directory is on the same drive as the checkout. No user game files are used.
        const auto file = std::filesystem::path(MH4N_INSTRUCTION_CHEATS_TEST_DIR) / "fixture-cheats.txt";
        std::ofstream(file) << "[Test]\n" << codes;
        REQUIRE(engine.Import(file.string()) == 1);
        std::filesystem::remove(file);
        REQUIRE(engine.SetEnabled(0, enabled));
        engine.Run(*target);
    }
    u32 Call(u32 address = kCode, u32 r0 = 0, u32 return_to = kReturn) {
        done = false;
        thread = host->NewThread(1, [this, address](GuestThread& t) {
            host->Call(t, address);
            done = true;
            t.Yield();
        });
        auto& ctx = thread->Context();
        ctx.r[0] = r0; ctx.r[3] = kCode + 0x8000; ctx.r[13] = kStack; ctx.r[14] = return_to;
        ctx.budget = 1000;
        for (int i = 0; i < 100 && !done && !host->Failure(); ++i) host->Enter(*thread);
        REQUIRE_MESSAGE(!host->Failure(), (host->Failure() ? host->Failure()->message : ""));
        REQUIRE(done);
        CHECK(ctx.r[15] == return_to);
        CHECK(ctx.r[13] == kStack);
        return ctx.r[0];
    }
};
}  // namespace

TEST_CASE("instruction cheats execute actual ARM/Thumb writes, including E patches and data writes") {
    Machine m;
    CHECK(m.Call() == 1);
    SUBCASE("word") { m.Apply("00100000 E3A00009\n"); CHECK(m.Call() == 9); }
    SUBCASE("return to an adjacent compiled entry is not another call") {
        m.Apply("00100000 E3A00009\n");
        CHECK(m.Call(kCode, 0, kCode + 8) == 9);
    }
    SUBCASE("register and offset based write") {
        m.Apply("D3000000 00100000\nD5000000 E3A0000C\nD6000000 00000000\nD2000000 00000000\n");
        CHECK(m.Call() == 12);
    }
    SUBCASE("halfword") { m.Apply("10101000 0000200A\n"); CHECK(m.Call(0x101001) == 10); }
    SUBCASE("byte") { m.Apply("20100000 0000000B\n"); CHECK(m.Call() == 11); }
    SUBCASE("compiled mod code outside text") {
        CHECK(m.Call(0x10F000) == 6);
        m.Apply("0010F000 E3A00009\n");
        CHECK(m.Call(0x10F000) == 9);
    }
    SUBCASE("new code cave") {
        m.Apply("E010B000 00000008\nE3A0002A E12FFF1E\n00100000 EA002BFE\n");
        CHECK(m.Call() == 42);
    }
    SUBCASE("data and unmapped writes") {
        m.Apply("00200000 00000063\n0FFFFFF0 E3A00009\n");
        CHECK(m.raw->Read32(0x200000) == 99);
        CHECK(m.Call() == 1);
    }
    SUBCASE("a block whose last instruction is on another page") {
        m.Apply("00106000 E2800003\n");
        CHECK(m.Call(0x105FFC) == 4);
    }
    SUBCASE("conditional instruction still checks the guest flags") {
        m.Apply("00109004 13A00009\n");
        CHECK(m.Call(0x109000, 0) == 0);
        CHECK(m.Call(0x109000, 5) == 9);
    }
}

TEST_CASE("instruction cheats honor enabled state, Joker triggers and explicit restoration") {
    Machine m;
    m.Apply("DD000000 00000200\n00100000 E3A00009\nD2000000 00000000\n", false);
    CHECK(m.Call() == 1);
    REQUIRE(m.engine.SetEnabled(0, true));
    m.engine.Run(*m.target);
    CHECK(m.Call() == 1);
    m.raw->pad = 0x200;
    m.engine.Run(*m.target);
    CHECK(m.Call() == 9);
    REQUIRE(m.engine.SetEnabled(0, false));
    m.raw->pad = 0;
    m.engine.Run(*m.target);
    CHECK(m.Call() == 9);  // disabling stops writes; it does not invent a restore code
    m.Apply("00100000 E3A00001\n");
    CHECK(m.Call() == 1);
}

TEST_CASE("instruction changes apply after a system call and after preemption inside an active function") {
    Machine m;
    SUBCASE("after SVC, with the original caller frame preserved") {
        m.on_svc = [&] { m.Apply("0010200C E3A00009\n"); };
        CHECK(m.Call(0x102000) == 9);
    }
    SUBCASE("resume after budget yield") {
        m.on_budget = [&] { m.Apply("00107000 E3A00002\n"); };
        m.preempt = 1;
        CHECK(m.Call(0x107000) == 2);
    }
}

TEST_CASE("translated direct calls, cached indirect calls and native hooks remain usable") {
    Machine m;
    hook_calls = 0;
    REQUIRE(m.host->Library()->Info().set_hook(0x108000, Hook));
    SUBCASE("a patched caller calls a clean native hook") {
        m.Apply("00103008 E2800002\n");
        CHECK(m.Call(0x103000) == 19);
        CHECK(hook_calls == 1);
    }
    SUBCASE("direct call into a patched callee") {
        m.Apply("00108000 E3A00009\n");
        CHECK(m.Call(0x103000) == 20);
        CHECK(hook_calls == 1);
    }
    SUBCASE("an already populated inline cache enters patched code") {
        CHECK(m.Call(0x104000) == 18);
        m.Apply("00108000 E3A00009\n");
        CHECK(m.Call(0x104000) == 20);
        CHECK(hook_calls == 2);
    }
    SUBCASE("patch after a direct call returns to its already active caller") {
        m.host->SetSvcHandler([](RCtx&, u32, u32) {});
        // Native hook runs while the caller is suspended and writes its next instruction.
        static CheatTarget* write_target;
        write_target = m.target.get();
        REQUIRE(m.host->Library()->Info().set_hook(0x108000, +[](RCtx* ctx, RFunc original) {
            original(ctx); write_target->Write32(0x103008, 0xE2800003);
        }));
        CHECK(m.Call(0x103000) == 10);
    }
}

TEST_CASE("the instruction-cheat bridge is passive until a changed code write, and detaches cleanly") {
    Machine m;
    REQUIRE(m.memory->Write(kCode, u32(0xE3A00009)));
    m.target->Write32(kCode, 0xE3A00009); // unchanged write: keep the compiled fast path
    CHECK(m.Call() == 1);
    m.target->Write8(kCode, 10);
    CHECK(m.Call() == 10);
    m.target.reset();
    CHECK(m.Call() == 1);
}

TEST_CASE("unchanged tunable instructions retain the port settings on a patched page") {
    Machine m;
    auto& info = m.host->Library()->Info();
    REQUIRE(info.tunable_count == 2);
    info.tunables[0] = 1;
    info.tunables[1] = 12;
    CHECK(m.Call(0x109800, 2) == 12);
    m.Apply("00109808 E1A0F00E\n");  // equivalent return, on the same page as the tuned instructions
    CHECK(m.Call(0x109800, 2) == 12);
    CHECK(m.Call(0x109800, 0) == 0);
    m.Apply("00109804 C3A00009\n");  // an explicit cheat replaces this tuned instruction
    CHECK(m.Call(0x109800, 2) == 9);
}

TEST_CASE("deterministic execution does not charge the translated block twice") {
    Machine m(true);
    SUBCASE("already patched at entry") {
        m.Apply("00100000 E3A00009\n");
        CHECK(m.Call() == 9);
        CHECK(m.thread->Context().budget == 998);
    }
    SUBCASE("changed during SVC in an already charged block") {
        m.on_svc = [&] { m.Apply("0010200C E3A00009\n"); };
        CHECK(m.Call(0x102000) == 9);
        CHECK(m.thread->Context().budget == 995);
    }
}
#endif

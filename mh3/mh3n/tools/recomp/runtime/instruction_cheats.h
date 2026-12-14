/* Optional instruction-cheat bridge. Unbound libraries keep running translated code. */
#ifndef RC_INSTRUCTION_CHEATS_H
#define RC_INSTRUCTION_CHEATS_H

typedef void (*RInstructionCheat)(void *user, RCtx *ctx, u32 pc, u32 return_to, u32 return_sp, u32 prepaid);
typedef void (*RSetInstructionCheats)(const u8 *pages, RInstructionCheat run, void *user);
typedef int (*RInstructionCheatIsCode)(u32 page);
typedef int (*RInstructionCheatStep)(RCtx *ctx);

#ifdef RC_NATIVE
extern const u8 *rc_instruction_cheat_pages;
void rc_instruction_cheat_run(RCtx *ctx, u32 pc, u32 return_to, u32 return_sp, u32 prepaid);

RC_INLINE int rc_instruction_cheat_dirty(u32 first, u32 last) {
    if (!rc_instruction_cheat_pages) return 0;
    for (u32 page = first; page <= last; ++page)
        if (rc_instruction_cheat_pages[page]) return 1;
    return 0;
}

#define RC_INSTRUCTION_ENTRY() const u32 rc_instruction_entry_sp = ctx->r[13]
#define RC_INSTRUCTION_BLOCK(pc, last, prepaid) do { \
    if (__builtin_expect(rc_instruction_cheat_dirty((pc) >> 12, (last) >> 12), 0)) { \
        RC_FLUSH(); rc_instruction_cheat_run(ctx, (pc), rc_entry_lr, rc_instruction_entry_sp, (prepaid)); return; \
    } \
} while (0)
#else
#define RC_INSTRUCTION_ENTRY() ((void)0)
#define RC_INSTRUCTION_BLOCK(pc, last, prepaid) ((void)0)
#endif

#endif

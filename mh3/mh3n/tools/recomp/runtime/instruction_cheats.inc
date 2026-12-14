/* Kept separate from rc_dll.c so the bridge can be unbound without touching dispatch or hooks. */
#ifdef RC_NATIVE
const u8 *rc_instruction_cheat_pages;
static RInstructionCheat rc_instruction_cheat_handler;
static void *rc_instruction_cheat_user;
extern const u32 rc_instruction_code_pages[], rc_instruction_code_page_count;
int rc_instruction_cheat_tunable_impl(RCtx *ctx);

RC_EXPORT int rc_instruction_cheat_tunable(RCtx *ctx) {
    return rc_instruction_cheat_tunable_impl(ctx);
}

RC_EXPORT int rc_instruction_cheat_is_code(u32 page) {
    u32 first = 0, last = rc_instruction_code_page_count;
    while (first < last) {
        u32 middle = first + (last - first) / 2;
        if (rc_instruction_code_pages[middle] < page) first = middle + 1;
        else last = middle;
    }
    return first < rc_instruction_code_page_count && rc_instruction_code_pages[first] == page;
}

RC_EXPORT void rc_set_instruction_cheats(const u8 *pages, RInstructionCheat run, void *user) {
    rc_instruction_cheat_handler = run;
    rc_instruction_cheat_user = user;
    rc_instruction_cheat_pages = run ? pages : 0;
}

void rc_instruction_cheat_run(RCtx *ctx, u32 pc, u32 return_to, u32 return_sp, u32 prepaid) {
    rc_instruction_cheat_handler(rc_instruction_cheat_user, ctx, pc, return_to, return_sp, prepaid);
}
#endif

// Standalone policy regression; compile with app_native and SDL3 include paths.
#include "game_screen.h"

static_assert(!game_screen_code_mod_conflict(0x0004000000048100ull, true));
static_assert(!game_screen_code_mod_conflict(0x0004000000048100ull, false));
static_assert(!game_screen_code_mod_conflict(0x00040000000AE400ull, true));
static_assert(!game_screen_code_mod_conflict(0x00040000000AE400ull, false));
static_assert(game_screen_code_mod_conflict(0x0004000000126300ull, true));
static_assert(!game_screen_code_mod_conflict(0x0004000000126300ull, false));
static_assert(game_screen_code_mod_conflict(0x0004000000126100ull, true));
static_assert(!game_screen_code_mod_conflict(0x0004000000126100ull, false));

int main() {}

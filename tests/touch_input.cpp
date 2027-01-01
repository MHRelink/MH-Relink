// Run the app's real touch layout, hit testing, SDL event handling and frame output on a host.
// Renderer, settings backend and unrelated game UI are not needed for these input checks.
#include "touch.cpp"
#include <cassert>
#include <strings.h>

static Uint64 ticks = 2'000'000'000ull;
static bool camera_live = true;
static int camera_checks, camera_clears;
static float gyro_yaw, gyro_pitch;
Uint64 SDLCALL SDL_GetTicksNS() { return ticks; }
bool SDLCALL SDL_GetRenderOutputSize(SDL_Renderer*, int*, int*) { return false; }
int SDLCALL SDL_strcasecmp(const char* a, const char* b) { return strcasecmp(a, b); }
namespace mh4n::detail {
[[noreturn]] void DuplicateRegistration(const char*, std::string_view) { std::abort(); }
}
namespace Port::Hooks {
bool CameraTurnActive() { ++camera_checks; return camera_live; }
void ClearCameraTurn() { ++camera_clears; }
void HoldItemBarOpen(bool) {}
void ScrollItemBar(int) {}
void SetLockOn(bool) {}
bool LockOn() { return false; }
}
namespace chat {
bool bubble_shown() { return false; }
bool bubble_down(float, float) { return false; }
void bubble_finger(bool, float, float) {}
}
void app_call_activity(const char*) {}
unsigned app_settings_version() { return 0; }
bool app_settings_save(std::string*) { return true; }
bool app_setting_bool(const char*, const char*, bool fallback) { return fallback; }
void app_setting_set(const char*, const char*, const std::string&) {}
bool game_option_set(const std::string&, const std::string&) { return true; }
bool game_option_preview(const std::string&, const std::string&) { return true; }
std::string game_option_get(const std::string&, const std::string& fallback) { return fallback; }
void ui_open_settings() { touch_reset(); }
bool town_available() { return false; }
void town_open(bool) {}
bool weapon_tree_available() { return false; }
void weapon_tree_open(bool) {}
bool perfstats_rect(float*) { return false; }
bool hunt_bars_rect(float*) { return false; }
void hunt_bars_drag(const SDL_FRect&, const float*, float, float, float*, float*) {}
float hunt_bars_grip(float k, const float*, float, float, float, float) { return k; }
float hunt_bars_size(float k) { return k; }
bool quick_items_rect(float*) { return false; }
void quick_items_drag(float, float, const float*, float, float, float*, float*) {}
float quick_items_grip(float k, const float*, float, float, float, float) { return k; }
float quick_items_size(float k) { return k; }
bool quick_items_hit(float, float) { return false; }
std::string controls_real_pad_name() { return {}; }
bool controls_gyro(bool, float* yaw, float* pitch) {
    *yaw = gyro_yaw;
    *pitch = gyro_pitch;
    return *yaw || *pitch;
}
std::uint32_t controls_buttons() { return 0; }
#if MH_SERIES == 3
bool settings_spanish() { return false; }
bool settings_chinese() { return false; }
void settings_panel_notice(const std::string&, const std::string&, double) {}
int touch_icon_button_count() { return 0; }
const TouchIconButton* touch_icon_button(int) { return nullptr; }
bool touch_icon_button_supported(const char*) { return false; }
bool touch_icon_image_name_valid(const char*) { return false; }
#else
int settings_language() { return 0; }
void settings_panel_notice(const std::string&, const std::string&, double, const std::string&) {}
#endif

static UiInput frame(bool pad = false, Uint64 ms = 16) {
    ticks += ms * MS;
    UiInput result;
    frame_input(g_s, pad, result);
    return result;
}
static ImVec2 center(int ctl) { return place(g_s.layout, ctl, g_s.w, g_s.h).c; }
static void send(Uint32 type, ImVec2 point, SDL_FingerID id = 1) {
    SDL_Event event{};
    event.type = type;
    event.tfinger.fingerID = id;
    event.tfinger.x = point.x / g_s.w;
    event.tfinger.y = point.y / g_s.h;
    assert(finger_event(event));
}
static void tap(int ctl, SDL_FingerID id = 1) {
    send(SDL_EVENT_FINGER_DOWN, center(ctl), id);
    send(SDL_EVENT_FINGER_UP, center(ctl), id);
}
static void start(float height = 1000) {
    touch_reset();
    State& s = g_s;
    s.loaded = true;
    s.w = 2 * height;
    s.h = height;
    seq_setup(s);
    g_game = {};
    g_game.menu = 0;
    g_game.place = 2;
    camera_live = true;
    parse_layout("controls on\nattack_style 1\ncombo 15 ZL+ZR\n", &s.layout, true);
    publish(s.layout);
    s.saved = s.layout;
    g_set.show[TB_MENU_SWIPE] = true;
    frame();
    assert(s.visible && !s.menu);
}

static void check_buttons() {
    start();
    State& s = g_s;
    // Old files use the same "hold" lines. Ignore non-button controls even in imported layouts.
    Layout imported;
    parse_layout("hold stick\nhold settings\nhold dpad_hunt\nhold aim\nhold guard\nhold combo15\n", &imported, false);
    assert(imported.hold == ((1ull << C_R) | (1ull << C_COMBO_END)));
    for (int i = C_COMBO; i <= C_COMBO_END; ++i) assert(holdable(i));
    for (int i : {C_HEAVY, C_LIGHT, C_DODGE, C_SHEATHE, C_R, C_L, C_ZL, C_ZR, C_MENU, C_HSELECT, C_RUN})
        assert(holdable(i));
    for (int i : {-1, int(C_STICK), int(C_SCREEN), int(C_MPAD), int(C_SETTINGS), int(C_LOCKON), int(C_TREE), int(C_COUNT)})
        assert(!holdable(i));
    const ImVec2 r = center(C_R);
    const ImVec2 blank{1060, 245};
    // The same editor action used by the selected control in both games.
    edit_begin(s);
    for (int ctl : {C_R, C_HEAVY, C_LIGHT, C_COMBO_END, C_STICK, C_MPAD, C_SETTINGS}) {
        s.sel = ctl;
        edit_button(s, E_HOLD, nullptr, ticks, -1);
    }
    const auto mask = (1ull << C_R) | (1ull << C_HEAVY) | (1ull << C_LIGHT) | (1ull << C_COMBO_END);
    assert(s.layout.hold == mask);
    edit_end(s, true);
    Layout saved;
    assert(load_layout(&saved) && saved.hold == mask);
    edit_begin(s);
    s.sel = C_R;
    edit_button(s, E_HOLD, nullptr, ticks, -1);
    assert(!(s.layout.hold & (1ull << C_R)));
    edit_end(s, false);
    assert(s.layout.hold == mask);

    send(SDL_EVENT_FINGER_DOWN, r);
    assert(frame().buttons == 0);
    send(SDL_EVENT_FINGER_MOTION, blank);
    send(SDL_EVENT_FINGER_UP, blank);
    assert(frame().buttons == 0 && !s.latched);
    send(SDL_EVENT_FINGER_DOWN, r);
    send(SDL_EVENT_FINGER_CANCELED, r);
    assert(frame().buttons == 0 && !s.latched);

    // Last finger up decides exactly once. A second tap releases immediately without a pulse.
    send(SDL_EVENT_FINGER_DOWN, r);
    send(SDL_EVENT_FINGER_DOWN, r, 2);
    send(SDL_EVENT_FINGER_UP, r);
    assert(frame().buttons == 0);
    send(SDL_EVENT_FINGER_UP, r, 2);
    assert(frame().buttons == BTN_R);
    send(SDL_EVENT_FINGER_DOWN, r);
    send(SDL_EVENT_FINGER_CANCELED, r);
    assert(frame().buttons == BTN_R);
    tap(C_R);
    assert(frame().buttons == 0);
    tap(C_R);
    tap(C_R);
    assert(frame().buttons == 0);

    tap(C_HEAVY);
    tap(C_R);
    assert(frame().buttons == (BTN_A | BTN_R));
    tap(C_HEAVY);
    assert(frame().buttons == BTN_R);
    send(SDL_EVENT_FINGER_DOWN, center(C_DODGE));
    assert(frame().buttons == (BTN_R | BTN_B));
    ticks += 350 * MS;
    send(SDL_EVENT_FINGER_UP, center(C_DODGE));
    assert(frame().buttons == BTN_R);
    tap(C_R);
    tap(C_COMBO_END);
    const UiInput combo = frame();
    assert(combo.zl && combo.zr && !combo.buttons);
    touch_set_setting("combo15", "A+X");
    const UiInput cleared = frame();
    assert(!cleared.zl && !cleared.zr && !cleared.buttons && !s.latched);
    tap(C_COMBO_END);
    assert(frame().buttons == (BTN_A | BTN_X));
    tap(C_COMBO_END);
    assert(frame().buttons == 0);

    ImVec2 seam;
    float size;
    assert(separate_seam(s.layout, s.w, s.h, &seam, &size));
    send(SDL_EVENT_FINGER_DOWN, seam);
    assert(frame().buttons == (BTN_A | BTN_X));
    ticks += 350 * MS;
    send(SDL_EVENT_FINGER_UP, seam);
    assert(frame().buttons == 0 && !s.latched);

    tap(C_R);
    g_set.controls = TOUCH_AUTO;
    assert(frame(true).buttons == 0 && !s.latched);
    assert(frame().buttons == 0);
    tap(C_R);
    send(SDL_EVENT_FINGER_DOWN, center(C_HEAVY));
    g_game.menu = 1;
    frame();
    send(SDL_EVENT_FINGER_UP, center(C_HEAVY));
    g_game.menu = 0;
    assert(frame().buttons == 0 && !s.latched);
    tap(C_R);
    const int cleared_at = camera_clears;
    touch_reset();
    assert(camera_clears > cleared_at && frame().buttons == 0 && !s.latched);
    tap(C_R);
    assert(frame().buttons == BTN_R);
    Layout other = s.layout;
    other.profile = 2;
    profile_in_use(s, other, "test profile switch");
    assert(!frame().buttons && !s.latched && s.layout.hold == mask);
    tap(C_R);
    edit_begin(s);
    assert(!s.latched && !s.held);
    edit_end(s, false);
    assert(!frame().buttons);
#if MH_SERIES == 3
    g_set.show[TB_RANGED] = g_set.show[TB_FIRE] = true;
    g_game.ranged = 2;
    g_game.weapon_drawn = 1;
    s.layout.hold |= 1ull << C_RFIRE;
    frame();
    tap(C_RFIRE);
    assert(frame().buttons == BTN_A);
    g_game.ranged = 0;
    assert(!frame().buttons && !s.latched);
#endif
}

static void expect_turn(const UiInput& out, float yaw, float pitch) {
    assert(!out.cstick_x && !out.cstick_y);
    assert(std::fabs(out.cam_yaw - yaw) < .001f && std::fabs(out.cam_pitch - pitch) < .001f);
}
static void check_camera() {
    for (float height : {720.f, 1080.f, 1440.f}) {
        start(height);
        const ImVec2 start_at{height, height * .3f}, end_at{height * 1.25f, height * .175f};
        for (float speed : {.2f, 1.f, 5.f}) {
            g_set.camera = speed;
            send(SDL_EVENT_FINGER_DOWN, start_at);
            send(SDL_EVENT_FINGER_UP, end_at);
            const UiInput result = frame();
            expect_turn(result, 23 * speed, 11.5f * speed);
            assert(!result.buttons);
            expect_turn(frame(), 0, 0);
            send(SDL_EVENT_FINGER_DOWN, start_at);
            send(SDL_EVENT_FINGER_MOTION, {height * 1.125f, height * .3f});
            expect_turn(frame(false, 33), 11.5f * speed, 0);
            send(SDL_EVENT_FINGER_UP, end_at);
            expect_turn(frame(false, 8), 11.5f * speed, 11.5f * speed);
        }
    }
    start();
    touch_set_setting("camera_speed", "20");
    assert(g_set.camera == 5);
    touch_set_setting("camera_speed", "0");
    assert(g_set.camera == .2f);
    touch_set_setting("camera_speed", "nan");
    assert(g_set.camera == 1);
    touch_set_setting("camera_speed", "1.75");
    g_set.camera = 0;
    Layout saved;
    assert(load_layout(&saved) && g_set.camera == 1.75f);
    g_set.camera = 1;
    const ImVec2 from{1050, 350}, to{1300, 225};
    // Touch adds to gyro and unconsumed UI movement. Physical axes are never synthesized or overwritten.
    g_set.camera = 2.f;
    gyro_yaw = 3.f;
    gyro_pitch = -1.f;
    send(SDL_EVENT_FINGER_DOWN, from);
    camera_checks = 0;
    send(SDL_EVENT_FINGER_UP, to);
    assert(camera_checks == 1);
    UiInput mixed;
    mixed.cam_yaw = 1.f;
    mixed.cam_pitch = 2.f;
    mixed.cstick_x = 120;
    mixed.cstick_y = -35;
    ticks += 16 * MS;
    frame_input(g_s, true, mixed);
    assert(mixed.cstick_x == 120 && mixed.cstick_y == -35);
    assert(std::fabs(mixed.cam_yaw - 50) < .001f && std::fabs(mixed.cam_pitch - 24) < .001f);
    camera_live = false;
    frame_input(g_s, true, mixed);
    assert(!mixed.cam_yaw && !mixed.cam_pitch && mixed.cstick_x == 120 && mixed.cstick_y == -35);
    gyro_yaw = gyro_pitch = 0.f;
    camera_live = true;
    g_set.camera = 1.f;
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_CANCELED, to);
    expect_turn(frame(), 0, 0);
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_DOWN, from, 2);
    send(SDL_EVENT_FINGER_UP, to, 2);
    send(SDL_EVENT_FINGER_UP, to);
    expect_turn(frame(), 23, 11.5f);
    g_set.show[TB_CAMRIGHT] = true;
    send(SDL_EVENT_FINGER_DOWN, {900, 350});
    send(SDL_EVENT_FINGER_UP, to);
    expect_turn(frame(), 0, 0);
    send(SDL_EVENT_FINGER_DOWN, center(C_STICK), 2);
    send(SDL_EVENT_FINGER_MOTION, {center(C_STICK).x + 60, center(C_STICK).y}, 2);
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    const UiInput both = frame();
    expect_turn(both, 23, 11.5f);
    assert(both.circle_x > 0);
    send(SDL_EVENT_FINGER_UP, center(C_STICK), 2);

    camera_live = false;
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    const UiInput inactive = frame();
    expect_turn(inactive, 0, 0);
    assert(!inactive.buttons);
    camera_live = true;
    expect_turn(frame(), 0, 0);
    g_game.menu = 1;
    frame();
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    const UiInput menu = frame();
    expect_turn(menu, 0, 0);
    assert(menu.buttons & BTN_RIGHT);
    g_game.menu = 0;
    assert(!frame().buttons);
    g_game.menu = -1;
#if MH_SERIES == 4
    camera_live = false;
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    assert(frame().buttons & BTN_RIGHT);
    camera_live = true;
#endif
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    const UiInput unknown = frame();
    assert(!unknown.buttons);
    expect_turn(unknown, 23, 11.5f);
    g_set.smooth = .5f;
    send(SDL_EVENT_FINGER_DOWN, from);
    send(SDL_EVENT_FINGER_UP, to);
    UiInput total;
    for (int i = 0; i < 80; ++i) {
        auto step = frame();
        total.cam_yaw += step.cam_yaw;
        total.cam_pitch += step.cam_pitch;
    }
    expect_turn(total, 23, 11.5f);
    for (int mode : {0, 1, 2}) {
        send(SDL_EVENT_FINGER_DOWN, from);
        send(SDL_EVENT_FINGER_UP, to);
        const float first = frame().cam_yaw;
        assert(first > 0 && first < 23);
        if (mode == 0) touch_reset();
        if (mode == 1) camera_live = false;
        if (mode == 2) g_game.menu = 1;
        expect_turn(frame(), 0, 0);
        camera_live = true;
        g_game.menu = 0;
        expect_turn(frame(), 0, 0);
    }
}
int main() {
    check_buttons();
    check_camera();
    std::printf("MH%d touch events, saved toggle modes, swipes and camera angles passed\n", MH_SERIES);
}

#include "ui_font.h"

#include <climits>
#include <cstdio>
#include <string>

#include <SDL3/SDL.h>
#include "imgui.h"

namespace {
ImFont* g_default_font = nullptr;
ImFont* g_zh_font = nullptr;
void* g_zh_data = nullptr;
bool g_zh_load_attempted = false;

void load_zh_font() {
    if (g_zh_load_attempted) return;
    g_zh_load_attempted = true;
    size_t size = 0;
#ifdef __ANDROID__
    g_zh_data = SDL_LoadFile("fonts/JetBrainsMapleMono-SC.ttf", &size);
#else
    const char* base = SDL_GetBasePath();
    const std::string path = std::string(base ? base : "") + "fonts/JetBrainsMapleMono-SC.ttf";
    g_zh_data = SDL_LoadFile(path.c_str(), &size);
#endif
    if (!g_zh_data || size == 0 || size > static_cast<size_t>(INT_MAX)) {
        SDL_free(g_zh_data);
        g_zh_data = nullptr;
        std::fprintf(stderr, "[Info] App: Simplified Chinese font unavailable; using the system font\n");
        return;
    }
    ImFontConfig cfg;
    cfg.SizePixels = 32.0f;
    cfg.FontDataOwnedByAtlas = false;
    g_zh_font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(g_zh_data, static_cast<int>(size), cfg.SizePixels, &cfg);
    if (!g_zh_font) std::fprintf(stderr, "[Info] App: Simplified Chinese font could not be registered\n");
}
}  // namespace

void ui_font_set_default(ImFont* font) { g_default_font = font; }

void ui_font_select(bool simplified_chinese) {
    ImGuiIO& io = ImGui::GetIO();
    if (simplified_chinese) load_zh_font();
    io.FontDefault = simplified_chinese && g_zh_font ? g_zh_font : g_default_font;
}

void ui_font_shutdown() {
    SDL_free(g_zh_data);
    g_zh_data = nullptr;
    g_zh_font = g_default_font = nullptr;
    g_zh_load_attempted = false;
}

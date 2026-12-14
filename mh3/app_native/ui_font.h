#pragma once

struct ImFont;

// The bundled Simplified Chinese font is independent of the system UI font.
void ui_font_set_default(ImFont* font);
void ui_font_select(bool simplified_chinese);
void ui_font_shutdown();

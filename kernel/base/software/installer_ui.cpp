#include <stdint.h>
extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern "C" int c_installer_format_and_install(void);
extern "C" void c_system_reboot(void);
extern "C" void gui_set_installed();
extern void desktop_add_app(int32_t app_id);
static int32_t install_state = 0;

static void box(uint32_t* fb, uint32_t st, int32_t sx, int32_t sy, int32_t w, int32_t h, uint32_t col) {
    for (int32_t y = sy; y < sy + h; y++)
        for (int32_t x = sx; x < sx + w; x++) fb[y * st + x] = col;
}

void installer_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t, int32_t) {
    font_draw_text(fb, st, mw, mh, wx + 14, wy + 38, "HXOS2 APP STORE (DOWNLOAD TO DESKTOP)", 0x000F172A);
    box(fb, st, wx + 14, wy + 58, 120, 28, 0x0016A34A); font_draw_text(fb, st, mw, mh, wx + 22, wy + 68, "DL SNAKE", 0x00FFFFFF);
    box(fb, st, wx + 142, wy + 58, 120, 28, 0x002563EB); font_draw_text(fb, st, mw, mh, wx + 150, wy + 68, "DL CALC", 0x00FFFFFF);
    box(fb, st, wx + 270, wy + 58, 130, 28, 0x000F172A); font_draw_text(fb, st, mw, mh, wx + 278, wy + 68, "DL MATRIX", 0x0022C55E);
    font_draw_text(fb, st, mw, mh, wx + 14, wy + 102, "CLICK LOGO ON WALLPAPER OR START MENU!", 0x00334155);
    box(fb, st, wx + 14, wy + 130, 210, 28, 0x00DC2626); font_draw_text(fb, st, mw, mh, wx + 22, wy + 140, "INSTALL GRUB + FULL OS", 0x00FFFFFF);
    box(fb, st, wx + 234, wy + 130, 120, 28, 0x002563EB); font_draw_text(fb, st, mw, mh, wx + 250, wy + 140, "REBOOT NOW", 0x00FFFFFF);
    if (install_state == 1) font_draw_text(fb, st, mw, mh, wx + 14, wy + 168, "INSTALLED TO DISK0!", 0x00059669);
    else if (install_state == 2) font_draw_text(fb, st, mw, mh, wx + 14, wy + 168, "NO ATA DISK0 DETECTED", 0x00B91C1C);
}

bool installer_on_click(int32_t cx, int32_t cy, int32_t wx, int32_t wy) {
    if (cy >= wy + 58 && cy <= wy + 86) {
        if (cx >= wx + 14 && cx <= wx + 134) { desktop_add_app(8); return true; }
        if (cx >= wx + 142 && cx <= wx + 262) { desktop_add_app(9); return true; }
        if (cx >= wx + 270 && cx <= wx + 400) { desktop_add_app(10); return true; }
    }
    if (cx >= wx + 234 && cx <= wx + 354 && cy >= wy + 130 && cy <= wy + 158) { c_system_reboot(); return true; }
    if (cx >= wx + 14 && cx <= wx + 224 && cy >= wy + 130 && cy <= wy + 158) {
        install_state = c_installer_format_and_install() ? 1 : 2; if (install_state == 1) gui_set_installed(); return true;
    }
    return false;
}

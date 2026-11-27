#include <stdint.h>
extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern uint32_t style_color256(uint8_t idx);
extern const char* user_get_name(int idx);
extern int user_get_active();
extern int gui_get_visual_mode();
extern int gui_get_alpha_pct();

static int32_t tb_pos = 0, tb_thick = 38;
static uint8_t sb_grad = 74, tb_grad = 29;
static bool start_open = false, net_open = false, sm_xp = true, eth_link = true;

void taskbar_next_pos() { tb_pos = (tb_pos + 1) % 4; }
int32_t taskbar_get_pos() { return tb_pos; }
int32_t taskbar_get_thick() { return tb_thick; }
void taskbar_next_size() { tb_thick = (tb_thick == 28) ? 38 : ((tb_thick == 38) ? 52 : 28); }
void taskbar_next_grad() { tb_grad = (uint8_t)(tb_grad + 17); }
void taskbar_set_grad(uint8_t idx) { tb_grad = idx; }
void startmenu_set_grad(uint8_t idx) { sb_grad = idx; }
void startmenu_next_grad() { sb_grad = (uint8_t)(sb_grad + 19); }
void startmenu_toggle_style() { sm_xp = !sm_xp; }

static void box(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t col) {
    for (int32_t yy = y; yy < y + h; yy++) if (yy >= 0 && yy < (int32_t)mh)
        for (int32_t xx = x; xx < x + w; xx++) if (xx >= 0 && xx < (int32_t)mw) fb[yy * st + xx] = col;
}
static void grad_bar(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t base) {
    int m = gui_get_visual_mode(); uint32_t a = (m == 1) ? (uint32_t)((gui_get_alpha_pct() * 255) / 100) : 255, ia = 256 - a;
    for (int32_t yy = 0; yy < h; yy++) if (y + yy >= 0 && y + yy < (int32_t)mh) {
        uint32_t c = style_color256((uint8_t)(base + (yy * 16) / (h > 0 ? h : 1)));
        uint32_t sr = (c >> 16) & 255, sg = (c >> 8) & 255, sb = c & 255;
        for (int32_t xx = x; xx < x + w; xx++) if (xx >= 0 && xx < (int32_t)mw) {
            if (a >= 250) fb[(y + yy) * st + xx] = c;
            else {
                uint32_t bg = fb[(y + yy) * st + xx];
                fb[(y + yy) * st + xx] = ((((sr * a + ((bg >> 16) & 255) * ia) >> 8) << 16) | (((sg * a + ((bg >> 8) & 255) * ia) >> 8) << 8) | ((sb * a + (bg & 255) * ia) >> 8));
            }
        }
    }
    if (m == 0) { box(fb, st, mw, mh, x, y, w, 2, 0x00FFFFFF); box(fb, st, mw, mh, x, y + h - 2, w, 2, 0x00334155); }
    else if (m == 1) box(fb, st, mw, mh, x, y, w, 1, 0x00E0F2FE);
    else if (m == 2) box(fb, st, mw, mh, x, y, w, 2, 0x0038BDF8);
}
static void tb_rect(uint32_t w, uint32_t h, int32_t* tx, int32_t* ty, int32_t* tw, int32_t* th) {
    if (tb_pos == 0) { *tx = 0; *ty = (int32_t)h - tb_thick; *tw = (int32_t)w; *th = tb_thick; }
    else if (tb_pos == 1) { *tx = 0; *ty = 0; *tw = (int32_t)w; *th = tb_thick; }
    else if (tb_pos == 2) { *tx = 0; *ty = 0; *tw = tb_thick + 50; *th = (int32_t)h; }
    else { *tx = (int32_t)w - (tb_thick + 50); *ty = 0; *tw = tb_thick + 50; *th = (int32_t)h; }
}

void taskbar_draw(uint32_t* fb, uint32_t st, uint32_t w, uint32_t h) {
    int32_t tx, ty, tw, th; tb_rect(w, h, &tx, &ty, &tw, &th);
    grad_bar(fb, st, w, h, tx, ty, tw, th, tb_grad);
    grad_bar(fb, st, w, h, tx + 6, ty + 5, 76, th > 60 ? 28 : th - 10, start_open ? (uint8_t)(sb_grad + 6) : sb_grad);
    font_draw_text(fb, st, w, h, tx + 20, ty + 14, "START", 0x00FFFFFF);

    // Network Tray Button (Ethernet / IPv4 / IPv6)
    int32_t nx = (tb_pos < 2) ? (int32_t)w - 128 : tx + 6;
    int32_t ny = (tb_pos < 2) ? ty + 5 : (int32_t)h - 34;
    box(fb, st, w, h, nx, ny, 120, 26, eth_link ? 0x00059669 : 0x00DC2626);
    font_draw_text(fb, st, w, h, nx + 10, ny + 9, eth_link ? "ETH0: IPv4/6" : "NET: OFF", 0x00FFFFFF);

    if (net_open) {
        int32_t pmw = 270, pmh = 188;
        int32_t pmx = (tb_pos == 2) ? tw + 4 : (int32_t)w - pmw - 8;
        int32_t pmy = (tb_pos == 1) ? tb_thick + 4 : (int32_t)h - tb_thick - pmh - 4;
        box(fb, st, w, h, pmx, pmy, pmw, pmh, 0x000F172A);
        grad_bar(fb, st, w, h, pmx + 2, pmy + 2, pmw - 4, 24, sb_grad);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 10, "HXOS2 NETWORKING (E1000)", 0x00FFFFFF);
        box(fb, st, w, h, pmx + 10, pmy + 32, 120, 20, eth_link ? 0x00059669 : 0x00DC2626);
        font_draw_text(fb, st, w, h, pmx + 18, pmy + 38, eth_link ? "ETHERNET: ON" : "ETHERNET: OFF", 0x00FFFFFF);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 60, "IPv4: 10.0.2.15 (GW .2)", 0x0038BDF8);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 76, "IPv6: fe80::1 / 2606:4700", 0x00A78BFA);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 94, "1. ETH0-LAN [CONNECTED]", 0x0022C55E);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 110, "2. HOME-WIFI [WPA2-PSK]", 0x00CBD5E1);
        font_draw_text(fb, st, w, h, pmx + 10, pmy + 126, "3. YT-RELAY [10.0.2.2:8080]", 0x00FACC15);
        box(fb, st, w, h, pmx + 10, pmy + 150, 250, 26, 0x002563EB);
        font_draw_text(fb, st, w, h, pmx + 34, pmy + 159, "OPEN NETWORK WINDOW", 0x00FFFFFF);
    }

    if (!start_open) return;
    int32_t mw = sm_xp ? 290 : 176, mh = sm_xp ? 248 : 342;
    int32_t mx = (tb_pos == 3) ? (int32_t)w - tw - mw - 2 : ((tb_pos == 2) ? tw + 2 : 6);
    int32_t my = (tb_pos == 0) ? (int32_t)h - tb_thick - mh - 2 : ((tb_pos == 1) ? tb_thick + 2 : 6);
    box(fb, st, w, h, mx, my, mw, mh, 0x000F172A);
    grad_bar(fb, st, w, h, mx + 2, my + 2, mw - 4, 28, sb_grad);
    font_draw_text(fb, st, w, h, mx + 10, my + 11, user_get_name(user_get_active()), 0x00FFFFFF);
    const char* nms[12] = {"FILES","TEXT EDIT","PAINT","3D CUBE","FREEDOOM","STYLE XP","TERMINAL","HYPERBROWSE","XTERM+GCC","SOUND MAKER","USERS","REBOOT"};
    const uint32_t cols[12] = {0x002563EB,0x00059669,0x00D97706,0x007C3AED,0x00DC2626,0x000891B2,0x0010B981,0x000284C7,0x00F43F5E,0x007C3AED,0x000284C7,0x00DC2626};
    if (sm_xp) {
        box(fb, st, w, h, mx + 2, my + 30, 152, mh - 32, 0x00FFFFFF);
        box(fb, st, w, h, mx + 154, my + 30, mw - 156, mh - 32, 0x00DBEAFE);
        for (int i = 0; i < 8; i++) { box(fb,st,w,h,mx+8,my+36+i*26,14,14,cols[i]); font_draw_text(fb,st,w,h,mx+28,my+39+i*26,nms[i],0x000F172A); }
        for (int i = 8; i < 12; i++) { box(fb,st,w,h,mx+160,my+36+(i-8)*26,14,14,cols[i]); font_draw_text(fb,st,w,h,mx+180,my+39+(i-8)*26,nms[i],0x001E3A8A); }
    } else {
        for (int i = 0; i < 12; i++) { box(fb,st,w,h,mx+8,my+34+i*25,14,14,cols[i]); font_draw_text(fb,st,w,h,mx+28,my+37+i*25,nms[i],0x00F8FAFC); }
    }
}

int taskbar_hit_test(int32_t cx, int32_t cy, uint32_t w, uint32_t h) {
    int32_t tx, ty, tw, th; tb_rect(w, h, &tx, &ty, &tw, &th);
    if (cx >= tx + 6 && cx <= tx + 82 && cy >= ty + 5 && cy <= ty + 35) { start_open = !start_open; net_open = false; return 0; }
    int32_t nx = (tb_pos < 2) ? (int32_t)w - 128 : tx + 6;
    int32_t ny = (tb_pos < 2) ? ty + 5 : (int32_t)h - 34;
    if (cx >= nx && cx <= nx + 110 && cy >= ny && cy <= ny + 26) { net_open = !net_open; start_open = false; return 0; }

    if (net_open) {
        int32_t pmw = 270, pmh = 188;
        int32_t pmx = (tb_pos == 2) ? tw + 4 : (int32_t)w - pmw - 8;
        int32_t pmy = (tb_pos == 1) ? tb_thick + 4 : (int32_t)h - tb_thick - pmh - 4;
        if (cx >= pmx + 10 && cx <= pmx + 130 && cy >= pmy + 32 && cy <= pmy + 52) { eth_link = !eth_link; return 0; }
        if (cx >= pmx + 10 && cx <= pmx + 260 && cy >= pmy + 150 && cy <= pmy + 176) { net_open = false; return 18; }
        net_open = false; return 0;
    }

    if (!start_open) return 0;
    int32_t mw = sm_xp ? 290 : 176, mh = sm_xp ? 248 : 342;
    int32_t mx = (tb_pos == 3) ? (int32_t)w - tw - mw - 2 : ((tb_pos == 2) ? tw + 2 : 6);
    int32_t my = (tb_pos == 0) ? (int32_t)h - tb_thick - mh - 2 : ((tb_pos == 1) ? tb_thick + 2 : 6);
    const int32_t ids[12] = {1,2,3,4,5,6,11,17,19,20,15,13};
    start_open = false;
    if (sm_xp) {
        if (cx >= mx + 2 && cx <= mx + 154 && cy >= my + 34 && cy <= my + 242) return ids[(cy - (my + 34)) / 26];
        if (cx >= mx + 154 && cx <= mx + mw && cy >= my + 34 && cy <= my + 138) return ids[8 + (cy - (my + 34)) / 26];
    } else if (cx >= mx && cx <= mx + mw && cy >= my + 32 && cy <= my + 332) return ids[(cy - (my + 32)) / 25];
    return 0;
}

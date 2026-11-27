#include <stdint.h>

extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern "C" int c_installer_format_and_install(void);
extern "C" int c_ata_write_sector(uint32_t lba, const uint8_t* buffer);
extern "C" int c_ata_read_sector(uint32_t lba, uint8_t* buffer);
extern "C" void gui_set_installed();
extern "C" void gui_mark_installed_boot();

static char users[4][16] = {"ADMIN", "", "", ""};
static char passes[4][16] = {"", "", "", ""};
static int u_count = 1, active_u = 0, field = 0;
static char new_u[16] = "", new_p[16] = "";
static int nu_l = 0, np_l = 0;
static char status_msg[44] = "USERS SAVED TO DISK0 (LBA 49150)";

static void set_msg(const char* m) {
    int i = 0; while (m[i] && i < 42) { status_msg[i] = m[i]; i++; } status_msg[i] = 0;
}

void user_save_disk() {
    uint8_t sec[512] = {0};
    const char* sig = "HXUSER2!";
    for (int i = 0; i < 8; i++) sec[i] = (uint8_t)sig[i];
    sec[8] = (uint8_t)u_count;
    for (int u = 0; u < 4; u++) for (int c = 0; c < 16; c++) {
        sec[16 + u * 32 + c] = (uint8_t)users[u][c];
        sec[16 + u * 32 + 16 + c] = (uint8_t)passes[u][c];
    }
    c_ata_write_sector(49150, sec);
}

void user_load_disk() {
    uint8_t sec[512] = {0};
    if (!c_ata_read_sector(49150, sec)) return;
    if (sec[0]=='H' && sec[1]=='X' && sec[2]=='U' && sec[3]=='S' && sec[4]=='E' && sec[5]=='R') {
        u_count = (sec[8] >= 1 && sec[8] <= 4) ? sec[8] : 1;
        for (int u = 0; u < 4; u++) for (int c = 0; c < 16; c++) {
            users[u][c] = (char)sec[16 + u * 32 + c];
            passes[u][c] = (char)sec[16 + u * 32 + 16 + c];
        }
        gui_mark_installed_boot();
    }
}

int user_get_count() { return u_count; }
int user_get_active() { return active_u; }
const char* user_get_name(int idx) { return (idx >= 0 && idx < u_count) ? users[idx] : "ADMIN"; }
const char* user_get_pass(int idx) { return (idx >= 0 && idx < u_count) ? passes[idx] : ""; }
void user_select_idx(int idx) { if (idx >= 0 && idx < u_count) active_u = idx; }

extern "C" void user_sync_primary(const char* u, const char* p) {
    int i = 0; while (u[i] && i < 15) { users[active_u][i] = u[i]; i++; } users[active_u][i] = 0;
    i = 0; while (p[i] && i < 15) { passes[active_u][i] = p[i]; i++; } passes[active_u][i] = 0;
    user_save_disk();
}

static void box(uint32_t* fb, uint32_t st, int32_t sx, int32_t sy, int32_t w, int32_t h, uint32_t col) {
    for (int32_t y = sy; y < sy + h; y++)
        for (int32_t x = sx; x < sx + w; x++) fb[y * st + x] = col;
}

void user_on_key(char c) {
    char* b = (field == 0) ? new_u : new_p;
    int* l = (field == 0) ? &nu_l : &np_l;
    if (c == '\b' || c == 127) { if (*l > 0) b[--(*l)] = 0; }
    else if (c >= 32 && c < 127 && *l < 14) { b[(*l)++] = c; b[*l] = 0; }
}

void user_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    box(fb, st, wx + 12, wy + 36, 118, 22, (field == 0) ? 0x00FEF08A : 0x00FFFFFF);
    font_draw_text(fb, st, mw, mh, wx + 16, wy + 43, nu_l ? new_u : "NEW USER...", 0x000F172A);
    box(fb, st, wx + 134, wy + 36, 100, 22, (field == 1) ? 0x00FEF08A : 0x00FFFFFF);
    font_draw_text(fb, st, mw, mh, wx + 138, wy + 43, np_l ? new_p : "PASS...", 0x000F172A);
    box(fb, st, wx + 238, wy + 36, 66, 22, 0x00059669);
    font_draw_text(fb, st, mw, mh, wx + 246, wy + 43, "+ ADD", 0x00FFFFFF);
    box(fb, st, wx + 308, wy + 36, 62, 22, 0x002563EB);
    font_draw_text(fb, st, mw, mh, wx + 316, wy + 43, "SAVE", 0x00FFFFFF);

    box(fb, st, wx + 12, wy + 64, ww - 24, 84, 0x00FFFFFF);
    for (int i = 0; i < u_count; i++) {
        int32_t ry = wy + 68 + i * 20;
        if (i == active_u) box(fb, st, wx + 14, ry - 1, ww - 28, 18, 0x00DBEAFE);
        font_draw_text(fb, st, mw, mh, wx + 20, ry + 3, users[i], 0x000F172A);
        box(fb, st, wx + 220, ry, 58, 16, 0x002563EB);
        font_draw_text(fb, st, mw, mh, wx + 226, ry + 4, (i == active_u) ? "ACTIVE" : "USE", 0x00FFFFFF);
        if (i > 0) {
            box(fb, st, wx + 284, ry, 46, 16, 0x00DC2626);
            font_draw_text(fb, st, mw, mh, wx + 294, ry + 4, "DEL", 0x00FFFFFF);
        }
    }

    box(fb, st, wx + 12, wy + 154, 175, 24, 0x002563EB);
    font_draw_text(fb, st, mw, mh, wx + 20, wy + 162, "REPAIR DISK0 OS", 0x00FFFFFF);
    box(fb, st, wx + 195, wy + 154, 175, 24, 0x007C3AED);
    font_draw_text(fb, st, mw, mh, wx + 214, wy + 162, "LOCK / LOGIN", 0x00FFFFFF);

    box(fb, st, wx + 12, wy + wh - 28, ww - 24, 20, 0x001E293B);
    font_draw_text(fb, st, mw, mh, wx + 18, wy + wh - 22, status_msg, 0x0038BDF8);
}

bool user_on_click(int32_t cx, int32_t cy, int32_t wx, int32_t wy) {
    if (cy >= wy + 36 && cy <= wy + 58) {
        if (cx >= wx + 12 && cx <= wx + 130) { field = 0; return true; }
        if (cx >= wx + 134 && cx <= wx + 234) { field = 1; return true; }
        if (cx >= wx + 238 && cx <= wx + 304 && nu_l > 0 && u_count < 4) {
            for (int i = 0; i <= nu_l; i++) users[u_count][i] = new_u[i];
            for (int i = 0; i <= np_l; i++) passes[u_count][i] = new_p[i];
            active_u = u_count++; nu_l = 0; np_l = 0; new_u[0] = 0; new_p[0] = 0;
            user_save_disk(); set_msg("USER ADDED & SAVED TO DISK0!");
            return true;
        }
        if (cx >= wx + 308 && cx <= wx + 370) {
            user_save_disk(); set_msg("ALL USERS SAVED TO DISK0!");
            return true;
        }
    }
    if (cy >= wy + 68 && cy <= wy + 148) {
        int idx = (cy - (wy + 68)) / 20;
        if (idx >= 0 && idx < u_count) {
            if (cx >= wx + 284 && cx <= wx + 330 && idx > 0) {
                for (int k = idx; k < u_count - 1; k++) {
                    for (int c = 0; c < 16; c++) { users[k][c] = users[k+1][c]; passes[k][c] = passes[k+1][c]; }
                }
                u_count--; if (active_u >= u_count) active_u = u_count - 1;
                user_save_disk(); set_msg("USER DELETED & SAVED!");
                return true;
            }
            active_u = idx; set_msg("SWITCHED ACTIVE USER");
            return true;
        }
    }
    if (cy >= wy + 154 && cy <= wy + 178) {
        if (cx >= wx + 12 && cx <= wx + 187) {
            int ok = c_installer_format_and_install();
            if (ok) user_save_disk();
            set_msg(ok ? "DISK0 OS + USERS SAVED!" : "DISK0 WRITE ERROR");
            return true;
        }
        if (cx >= wx + 195 && cx <= wx + 370) { gui_set_installed(); return true; }
    }
    return true;
}

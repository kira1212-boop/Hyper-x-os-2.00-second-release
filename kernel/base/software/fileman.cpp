#include <stdint.h>

extern void font_draw_text(uint32_t* fb, uint32_t stride, uint32_t max_w, uint32_t max_h,
                           int32_t x, int32_t y, const char* str, uint32_t color);
extern int hxfs_get_count();
extern const char* hxfs_get_name(int index);
extern const char* hxfs_get_content(int index);
extern "C" int documents_make_new(void);
extern "C" int hxfs_add_entry(const char*, const char*, bool);
extern void hxfs_delete_index(int idx);
extern void hxfs_del(int idx);

static int selected_idx = 0;

static void box(uint32_t* fb, uint32_t stride, int32_t sx, int32_t sy, int32_t w, int32_t h, uint32_t col) {
    for (int32_t y = sy; y < sy + h; y++) {
        for (int32_t x = sx; x < sx + w; x++) {
            fb[y * stride + x] = col;
        }
    }
}

void fileman_draw(uint32_t* fb, uint32_t stride, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    box(fb, stride, wx + 12, wy + 40, 90, 24, 0x002563EB);
    font_draw_text(fb, stride, mw, mh, wx + 20, wy + 48, "+ FILE", 0x00FFFFFF);
    box(fb, stride, wx + 110, wy + 40, 76, 24, 0x00059669); font_draw_text(fb, stride, mw, mh, wx + 118, wy + 48, "+ DIR", 0x00FFFFFF);
    box(fb, stride, wx + 194, wy + 40, 68, 24, 0x00DC2626); font_draw_text(fb, stride, mw, mh, wx + 204, wy + 48, "DEL", 0x00FFFFFF);
    box(fb, stride, wx + 110, wy + 40, 80, 24, 0x00DC2626);
    font_draw_text(fb, stride, mw, mh, wx + 122, wy + 48, "DELETE", 0x00FFFFFF);

    box(fb, stride, wx + 12, wy + 72, ww - 24, wh - 115, 0x00FFFFFF);

    int count = hxfs_get_count();
    for (int i = 0; i < count && i < 6; i++) {
        int32_t ry = wy + 78 + i * 20;
        if (i == selected_idx) box(fb, stride, wx + 16, ry - 2, ww - 32, 16, 0x00DBEAFE);
        font_draw_text(fb, stride, mw, mh, wx + 22, ry + 2, hxfs_get_name(i), 0x00111827);
    }

    box(fb, stride, wx + 12, wy + wh - 36, ww - 24, 24, 0x00E2E8F0);
    font_draw_text(fb, stride, mw, mh, wx + 18, wy + wh - 28, hxfs_get_content(selected_idx), 0x001E293B);
}

bool fileman_on_click(int32_t cx, int32_t cy, int32_t wx, int32_t wy, int32_t ww) {
    if (cx >= wx + 110 && cx <= wx + 190 && cy >= wy + 40 && cy <= wy + 64) { hxfs_del(selected_idx); return true; }
    if (cy >= wy + 40 && cy <= wy + 64) {
        if (cx >= wx + 12 && cx <= wx + 102) { hxfs_add_entry("PROG.HC", "SAY \"RING 0\"", false); return true; }
        if (cx >= wx + 110 && cx <= wx + 186) { hxfs_add_entry("NEW_DIR", "DIR", true); return true; }
        if (cx >= wx + 194 && cx <= wx + 262) { hxfs_delete_index(selected_idx); return true; }
    }
    int count = hxfs_get_count();
    for (int i = 0; i < count && i < 6; i++) {
        int32_t ry = wy + 78 + i * 20;
        if (cx >= wx + 16 && cx <= wx + ww - 16 && cy >= ry - 2 && cy <= ry + 14) {
            selected_idx = i;
            return true;
        }
    }
    return false;
}

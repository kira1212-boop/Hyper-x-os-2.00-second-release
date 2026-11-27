#include <stdint.h>
#include <stddef.h>

extern "C" void* rust_kmalloc(size_t size);
extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern void wallpaper_set_custom(uint32_t* pixels, int32_t w, int32_t h);

static uint32_t* canvas = nullptr;
static const int32_t CW = 256, CH = 160;
static uint8_t sel_idx = 0xE0;
static int32_t tool = 0; // 0=Brush, 1=Eraser, 2=Rect, 3=Circle, 4=3D Cube

static uint32_t color256(uint8_t idx) {
    uint8_t r = ((idx >> 5) & 0x07) * 36;
    uint8_t g = ((idx >> 2) & 0x07) * 36;
    uint8_t b = (idx & 0x03) * 85;
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static void init_canvas() {
    if (!canvas) {
        canvas = (uint32_t*)rust_kmalloc(CW * CH * 4);
        for (int32_t i = 0; i < CW * CH; i++) *(canvas + i) = 0x00FFFFFF;
    }
}

static void pset(int32_t x, int32_t y, uint32_t c) {
    if (x >= 0 && x < CW && y >= 0 && y < CH) *(canvas + y * CW + x) = c;
}

static void draw_cube_stamp(int32_t cx, int32_t cy, uint32_t c) {
    for (int32_t y = -12; y <= 12; y++)
        for (int32_t x = -12; x <= 12; x++) {
            pset(cx + x, cy + y, c);
            pset(cx + x + 8, cy + y - 8, c ^ 0x00303030);
        }
}

void paint_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t, int32_t) {
    init_canvas();
    const char* labels = "BRSH ERAS RECT CIRC CUBE WALL";
    font_draw_text(fb, st, mw, mh, wx + 12, wy + 38, labels, 0x001E293B);

    // 256-color palette strip (32x8 grid)
    for (int32_t py = 0; py < 8; py++) {
        for (int32_t px = 0; px < 32; px++) {
            uint8_t idx = (uint8_t)(py * 32 + px);
            uint32_t col = color256(idx);
            for (int32_t dy = 0; dy < 3; dy++)
                for (int32_t dx = 0; dx < 8; dx++)
                    *(fb + (wy + 52 + py * 3 + dy) * st + (wx + 12 + px * 8 + dx)) = col;
        }
    }

    // Canvas
    for (int32_t y = 0; y < CH; y++)
        for (int32_t x = 0; x < CW; x++)
            *(fb + (wy + 82 + y) * st + (wx + 12 + x)) = *(canvas + y * CW + x);
}

bool paint_on_mouse(int32_t cx, int32_t cy, bool pressed, int32_t wx, int32_t wy) {
    init_canvas();
    if (!pressed) return false;

    // Tool row [wy+34..wy+50]
    if (cy >= wy + 34 && cy <= wy + 50) {
        int32_t rx = cx - (wx + 12);
        if (rx >= 0 && rx < 44) tool = 0;
        else if (rx >= 45 && rx < 88) tool = 1;
        else if (rx >= 90 && rx < 132) tool = 2;
        else if (rx >= 135 && rx < 178) tool = 3;
        else if (rx >= 180 && rx < 222) tool = 4;
        else if (rx >= 225 && rx < 270) wallpaper_set_custom(canvas, CW, CH);
        return true;
    }

    // 256-color picker [wy+52..wy+76]
    if (cy >= wy + 52 && cy < wy + 76 && cx >= wx + 12 && cx < wx + 268) {
        int32_t px = (cx - (wx + 12)) / 8;
        int32_t py = (cy - (wy + 52)) / 3;
        sel_idx = (uint8_t)(py * 32 + px);
        return true;
    }

    // Drawing on canvas [wy+82..wy+242]
    int32_t lx = cx - (wx + 12), ly = cy - (wy + 82);
    if (lx >= 0 && lx < CW && ly >= 0 && ly < CH) {
        uint32_t col = (tool == 1) ? 0x00FFFFFF : color256(sel_idx);
        if (tool <= 1) {
            for (int32_t dy = -2; dy <= 2; dy++)
                for (int32_t dx = -2; dx <= 2; dx++) pset(lx + dx, ly + dy, col);
        } else if (tool == 2) {
            for (int32_t dy = -12; dy <= 12; dy++)
                for (int32_t dx = -16; dx <= 16; dx++) pset(lx + dx, ly + dy, col);
        } else if (tool == 3) {
            for (int32_t dy = -12; dy <= 12; dy++)
                for (int32_t dx = -12; dx <= 12; dx++)
                    if (dx * dx + dy * dy <= 144) pset(lx + dx, ly + dy, col);
        } else if (tool == 4) {
            draw_cube_stamp(lx, ly, col);
        }
        return true;
    }
    return false;
}

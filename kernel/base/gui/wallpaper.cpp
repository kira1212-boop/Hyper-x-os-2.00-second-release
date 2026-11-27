#include <stdint.h>
#include <stddef.h>

extern "C" void* rust_kmalloc(size_t size);
static uint32_t* wp_cache = nullptr;
static int32_t cur_theme = 0, cached_theme = -1, cached_w = 0, cached_h = 0;
static uint32_t* custom_buf = nullptr;
static int32_t custom_w = 0, custom_h = 0;

// 256-color UI palette helper
uint32_t style_color256(uint8_t idx) {
    uint32_t seg = idx / 43, rem = (idx % 43) * 6;
    uint32_t r = 0, g = 0, b = 0;
    if (seg == 0) { r = 255; g = rem; b = 40; }
    else if (seg == 1) { r = 255 - rem; g = 255; b = 40; }
    else if (seg == 2) { r = 40; g = 255; b = rem; }
    else if (seg == 3) { r = 40; g = 255 - rem; b = 255; }
    else if (seg == 4) { r = rem; g = 40; b = 255; }
    else { r = 255; g = 40; b = (rem > 215) ? 40 : (255 - rem); }
    if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
    return (r << 16) | (g << 8) | b;
}

// Desktop downloaded apps registry
static int32_t dl_apps[8], dl_cnt = 0;
void desktop_add_app(int32_t id) {
    for (int32_t i = 0; i < dl_cnt; i++) if (dl_apps[i] == id) return;
    if (dl_cnt < 8) dl_apps[dl_cnt++] = id;
}
int32_t desktop_dl_count() { return dl_cnt; }
int32_t desktop_dl_get(int32_t i) { return (i >= 0 && i < dl_cnt) ? dl_apps[i] : 0; }
const char* desktop_dl_name(int32_t i) {
    int32_t id = desktop_dl_get(i);
    if (id == 8) return "DOOM.EXE";
    if (id == 9) return "CUBE3D.EXE";
    if (id == 10) return "FILES.EXE";
    return "APP.EXE";
}
uint32_t desktop_dl_color(int32_t i) {
    int32_t id = desktop_dl_get(i);
    return (id == 8) ? 0x00DC2626 : ((id == 9) ? 0x007C3AED : 0x002563EB);
}
int32_t desktop_icon_hit_test(int32_t cx, int32_t cy) {
    if (cx >= 18 && cx <= 74 && cy >= 20 && cy <= 76) return 11;
    if (cx >= 18 && cx <= 74 && cy >= 92 && cy <= 148) return 10;
    if (cx >= 18 && cx <= 74 && cy >= 164 && cy <= 220) return 14;
    if (cx >= 18 && cx <= 274 && cy >= 236 && cy <= 292) return 12;
    if (cx >= 18 && cx <= 82 && cy >= 304 && cy <= 362) return 7;
    if (cx >= 18 && cx <= 274 && cy >= 372 && cy <= 426) return 19;
    if (cx >= 18 && cx <= 274 && cy >= 368 && cy <= 424) return 20;
    if (cx >= 18 && cx <= 74 && cy >= 308 && cy <= 364) return 7;
    return 0;
}

void wallpaper_set_id(int32_t id) { cur_theme = id & 0xFF; cached_theme = -1; }
void wallpaper_next_theme() { cur_theme = (cur_theme + 1) & 0xFF; cached_theme = -1; }
void wallpaper_set_custom(uint32_t* src, int32_t w, int32_t h) {
    if (!src || w <= 0 || h <= 0) return;
    if (!custom_buf) custom_buf = (uint32_t*)rust_kmalloc(640 * 480 * 4);
    custom_w = (w > 640) ? 640 : w; custom_h = (h > 480) ? 480 : h;
    for (int32_t y = 0; y < custom_h; y++)
        for (int32_t x = 0; x < custom_w; x++) custom_buf[y * custom_w + x] = src[y * w + x];
    cur_theme = 256; cached_theme = -1;
}

static uint32_t lerp_col(uint32_t c1, uint32_t c2, int32_t t, int32_t max_t) {
    if (t <= 0) return c1;
    if (t >= max_t) return c2;
    int32_t r1 = (c1 >> 16) & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = c1 & 0xFF;
    int32_t r2 = (c2 >> 16) & 0xFF, g2 = (c2 >> 8) & 0xFF, b2 = c2 & 0xFF;
    return ((uint32_t)(r1 + ((r2 - r1) * t) / max_t) << 16) |
           ((uint32_t)(g1 + ((g2 - g1) * t) / max_t) << 8) |
           (uint32_t)(b1 + ((b2 - b1) * t) / max_t);
}

static int32_t ridge(int32_t x, int32_t s, int32_t amp) {
    int32_t a = ((x + s * 97) % 240) - 120; if (a < 0) a = -a;
    int32_t b = ((x * 2 + s * 53) % 140) - 70; if (b < 0) b = -b;
    return (a * amp) / 120 + (b * amp) / 220;
}

static uint32_t hash256(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16); n = n + (n << 3); n = n ^ (n >> 4);
    n = n * 0x27D4EB2Du; return n ^ (n >> 15);
}

static void bake_wallpaper(int32_t w, int32_t h) {
    if (!wp_cache) wp_cache = (uint32_t*)rust_kmalloc(1920 * 1080 * 4);
    if (cur_theme == 256 && custom_buf) {
        for (int32_t y = 0; y < h; y++)
            for (int32_t x = 0; x < w; x++)
                wp_cache[y * w + x] = custom_buf[((y * custom_h) / h) * custom_w + ((x * custom_w) / w)];
        cached_theme = cur_theme; cached_w = w; cached_h = h; return;
    }
    int32_t t_id = cur_theme & 0xFF;
    static const uint32_t top5[5] = {0x001D4ED8, 0x00090D16, 0x00311042, 0x000F172A, 0x00065F46};
    static const uint32_t bot5[5] = {0x0093C5FD, 0x001E293B, 0x00F97316, 0x00312E81, 0x006EE7B7};
    uint32_t c_top = (t_id < 5) ? top5[t_id] : (hash256((uint32_t)t_id * 3u + 1u) & 0x00FFFFFFu);
    uint32_t c_bot = (t_id < 5) ? bot5[t_id] : (hash256((uint32_t)t_id * 7u + 2u) & 0x00FFFFFFu);
    int32_t horizon = (h * 62) / 100;

    for (int32_t y = 0; y < h; y++) {
        for (int32_t x = 0; x < w; x++) {
            if (t_id >= 5) {
                wp_cache[y * w + x] = lerp_col(c_top, c_bot, (y * 3 + x) / 4, (h * 3 + w) / 4);
                continue;
            }
            uint32_t col = lerp_col(c_top, c_bot, y, (y < horizon) ? horizon : h);
            if (t_id == 0) {
                int32_t dx = x - (w * 74) / 100, dy = y - (h * 22) / 100, d2 = dx * dx + dy * dy;
                if (d2 < 850) col = 0x00FEF08A;
                else if (d2 < 3200) col = lerp_col(0x00FDE047, col, d2 - 850, 2350);
                int32_t my = horizon - 12 - ridge(x, 2, 85);
                if (y >= horizon) col = lerp_col(0x0022C55E, 0x0015803D, y - horizon, h - horizon);
                else if (y >= my) col = (y < my + 11) ? 0x00F8FAFC : 0x00334155;
            } else if (t_id == 1) {
                if (((x * 73 + y * 139) & 1023) == 7 && y < horizon) col = 0x00F8FAFC;
                int32_t dx = x - (w * 24) / 100, dy = y - (h * 20) / 100;
                if (dx * dx + dy * dy < 625) col = 0x00E2E8F0;
                int32_t my = horizon - 20 - ridge(x, 5, 90);
                if (y >= my) col = 0x00020617;
            } else if (t_id == 2) {
                int32_t sx = w / 2, dx = x - sx, dy = y - horizon;
                if (y < horizon && dx * dx + dy * dy < 2200) col = 0x00FDE047;
                if (y >= horizon) {
                    col = lerp_col(0x00EA580C, 0x001E1B4B, y - horizon, h - horizon);
                    int32_t band = 18 + (y - horizon) / 4;
                    if ((dx < 0 ? -dx : dx) < band && ((y + ridge(x, 3, 6)) & 3) == 0) col = 0x00FDBA74;
                }
            } else if (t_id == 3) {
                if (y >= horizon) {
                    col = 0x00090D16;
                    int32_t rel_y = y - horizon + 1;
                    if ((rel_y % 18) == 0 || (((x - w / 2) * 24) / rel_y) % 28 == 0) col = 0x0038BDF8;
                }
            } else {
                int32_t f1 = horizon - 30 - ridge(x, 1, 70), f2 = horizon + 10 - ridge(x, 4, 50);
                if (y >= f2) col = 0x00022C22; else if (y >= f1) col = 0x00064E3B;
            }
            wp_cache[y * w + x] = col;
        }
    }
    cached_theme = cur_theme; cached_w = w; cached_h = h;
}

void wallpaper_draw(uint32_t* fb, uint32_t stride, uint32_t w, uint32_t h) {
    if (!wp_cache || cached_theme != cur_theme || cached_w != (int32_t)w || cached_h != (int32_t)h) bake_wallpaper((int32_t)w, (int32_t)h);
    for (uint32_t y = 0; y < h; y++) {
        uint32_t* dst = fb + y * stride; const uint32_t* src = wp_cache + y * w; uint32_t cnt = w;
        __asm__ volatile("rep movsl" : "+D"(dst), "+S"(src), "+c"(cnt) :: "memory");
    }
}

extern "C" void hx_play_boot_chime(void);
#include <stdint.h>
extern void font_draw_text(uint32_t*,uint32_t,uint32_t,uint32_t,int32_t,int32_t,const char*,uint32_t);
extern "C" void hx_boot_step(uint32_t* fb, uint32_t pitch, uint32_t w, uint32_t h, int step, const char* msg) {
    uint32_t st = pitch / 4;
    if (!fb || w < 560 || h < 560) return;
    int32_t bx = (int32_t)(w - 560) / 2, by = (int32_t)(h - 560) / 2;
    if (step == 0) { hx_play_boot_chime();
        for (int32_t y = by; y < by + 560; y++)
            for (int32_t x = bx; x < bx + 560; x++)
                fb[y * st + x] = (x==bx||x==bx+559||y==by||y==by+559) ? 0x0022C55E : 0x000B111E;
        for (int32_t y = by + 1; y < by + 26; y++)
            for (int32_t x = bx + 1; x < bx + 559; x++) fb[y * st + x] = 0x001E293B;
        font_draw_text(fb, st, w, h, bx + 12, by + 9, "HYPER X OS 2.00 - RING-0 KERNEL INIT", 0x0038BDF8);
    }
    font_draw_text(fb, st, w, h, bx + 16, by + 44 + step * 20, msg, 0x0022C55E);
    int32_t pw = ((step + 1) * 520) / 6;
    for (int32_t y = by + 516; y < by + 542; y++)
        for (int32_t x = bx + 20; x < bx + 20 + pw; x++) {
            uint32_t r = ((x - bx) * 255) / 560, g = 215, b = 255 - r;
            fb[y * st + x] = (r << 16) | (g << 8) | b;
        }
}

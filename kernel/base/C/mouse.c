#include <stdint.h>
static inline uint8_t inb(uint16_t p) { uint8_t r; __asm__ volatile("inb %1,%0":"=a"(r):"Nd"(p)); return r; }
static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static void m_wait(uint8_t t) {
    for (int i = 0; i < 4000; i++) {
        if (t == 0 && (inb(0x64) & 1)) return;
        if (t == 1 && !(inb(0x64) & 2)) return;
        __asm__ volatile("outb %%al, $0x80" : : "a"(0));
    }
}
static void m_write(uint8_t d) { m_wait(1); outb(0x64, 0xD4); m_wait(1); outb(0x60, d); }

void kernel_mouse_init(void) {
    while (inb(0x64) & 1) inb(0x60);
    m_wait(1); outb(0x64, 0xA8);
    m_wait(1); outb(0x64, 0x20); m_wait(0); uint8_t st = (inb(0x60) | 2) & ~0x20;
    m_wait(1); outb(0x64, 0x60); m_wait(1); outb(0x60, st);
    m_write(0xF6); m_wait(0); inb(0x60);
    m_write(0xF4); m_wait(0); inb(0x60);
}

int kernel_mouse_poll(int32_t* dx, int32_t* dy, uint8_t* left_btn) {
    static uint8_t pkt[3] = {0}, idx = 0;
    uint8_t st = inb(0x64);
    if ((st & 0x21) != 0x21) return 0;
    uint8_t b = inb(0x60);
    if (idx == 0 && ((b & 0x08) == 0 || (b & 0xC0) != 0)) return 0;
    pkt[idx++] = b;
    if (idx < 3) return 0;
    idx = 0;
    int32_t x = (int32_t)pkt[1] - ((pkt[0] & 0x10) ? 256 : 0);
    int32_t y = (int32_t)pkt[2] - ((pkt[0] & 0x20) ? 256 : 0);
    if (x > 120 || x < -120 || y > 120 || y < -120) return 0;
    *dx = x; *dy = -y; *left_btn = pkt[0] & 0x01;
    return 1;
}

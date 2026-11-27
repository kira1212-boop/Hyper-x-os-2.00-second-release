extern void c_kernel_boot_hyperos(void);
#include <stdint.h>

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

char kernel_keyboard_poll(void) {
    static uint8_t shift_l = 0, shift_r = 0, caps_lock = 0, ctrl_down = 0, alt_down = 0, ext_e0 = 0;
    uint8_t status = inb(0x64);
    if ((status & 0x01) == 0 || (status & 0x20) != 0) return 0;

    uint8_t sc = inb(0x60);
    if (sc == 0xE0) { ext_e0 = 1; return 0; }
    if (ext_e0) { ext_e0 = 0; return 0; }

    if (sc == 0x2A) { shift_l = 1; return 0; }
    if (sc == 0xAA) { shift_l = 0; return 0; }
    if (sc == 0x36) { shift_r = 1; return 0; }
    if (sc == 0xB6) { shift_r = 0; return 0; }
    if (sc == 0x3A) { caps_lock ^= 1; return 0; }
    if (sc == 0x1D) { ctrl_down = 1; return 0; }
    if (sc == 0x9D) { ctrl_down = 0; return 0; }
    if (sc == 0x38) { alt_down = 1; return 0; }
    if (sc == 0xB8) { alt_down = 0; return 0; }
    if (!(sc & 0x80) && ctrl_down && alt_down && (shift_l || shift_r) && sc == 0x2E) { c_kernel_boot_hyperos(); return 0; }
    if ((sc & 0x80) || alt_down) return 0;

    uint8_t sh = shift_l | shift_r;
    char c = 0;
    switch (sc) {
        case 0x02: c = sh ? '!' : '1'; break; case 0x03: c = sh ? '@' : '2'; break;
        case 0x04: c = sh ? '#' : '3'; break; case 0x05: c = sh ? '$' : '4'; break;
        case 0x06: c = sh ? '%' : '5'; break; case 0x07: c = sh ? '^' : '6'; break;
        case 0x08: c = sh ? '&' : '7'; break; case 0x09: c = sh ? '*' : '8'; break;
        case 0x0A: c = sh ? '(' : '9'; break; case 0x0B: c = sh ? ')' : '0'; break;
        case 0x0C: c = sh ? '_' : '-'; break; case 0x0D: c = sh ? '+' : '='; break;
        case 0x0E: return '\b'; case 0x1C: return '\n'; case 0x39: return ' ';
        case 0x10: c = 'q'; break; case 0x11: c = 'w'; break; case 0x12: c = 'e'; break;
        case 0x13: c = 'r'; break; case 0x14: c = 't'; break; case 0x15: c = 'y'; break;
        case 0x16: c = 'u'; break; case 0x17: c = 'i'; break; case 0x18: c = 'o'; break;
        case 0x19: c = 'p'; break; case 0x1A: c = sh ? '{' : '['; break;
        case 0x1B: c = sh ? '}' : ']'; break;
        case 0x1E: c = 'a'; break; case 0x1F: c = 's'; break; case 0x20: c = 'd'; break;
        case 0x21: c = 'f'; break; case 0x22: c = 'g'; break; case 0x23: c = 'h'; break;
        case 0x24: c = 'j'; break; case 0x25: c = 'k'; break; case 0x26: c = 'l'; break;
        case 0x27: c = sh ? ':' : ';'; break; case 0x28: c = sh ? '"' : '\''; break;
        case 0x29: c = sh ? '~' : '`'; break; case 0x2B: c = sh ? '|' : '\\'; break;
        case 0x2C: c = 'z'; break; case 0x2D: c = 'x'; break; case 0x2E: c = 'c'; break;
        case 0x2F: c = 'v'; break; case 0x30: c = 'b'; break; case 0x31: c = 'n'; break;
        case 0x32: c = 'm'; break; case 0x33: c = sh ? '<' : ','; break;
        case 0x34: c = sh ? '>' : '.'; break; case 0x35: c = sh ? '?' : '/'; break;
        default: return 0;
    }
    if (ctrl_down && c >= 'a' && c <= 'z') return (char)(c - 'a' + 1);
    if (c >= 'a' && c <= 'z' && (sh ^ caps_lock)) c -= 32;
    return c;
}

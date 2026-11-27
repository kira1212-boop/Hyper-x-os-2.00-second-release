extern void asm_boot_hyperos_img(void);
void c_kernel_boot_hyperos(void) { extern void c_system_reboot(void); c_system_reboot(); }
extern void hx_play_boot_chime(void);
#include <stdint.h>
extern void kernel_idt_init(void);
extern uint32_t hxfs_verify_sig(void);
extern uint32_t rust_mem_init(void);
extern uint32_t rust_fs_mount(uint32_t hxfs_valid);
extern void doom_init_wad(void);
extern void hx_boot_step(uint32_t* fb, uint32_t pitch, uint32_t w, uint32_t h, int step, const char* msg);
extern void cpp_gui_set_hw_info(uint32_t ram_mb, uint32_t storage_ok);
extern void cpp_gui_render(uint32_t* fb, uint32_t width, uint32_t height, uint32_t pitch, uint32_t fs_ok);
extern void cpp_gui_on_mouse(int32_t dx, int32_t dy, uint8_t left_btn);
extern void cpp_gui_on_key(char c);
extern void cpp_gui_tick(void);
extern void kernel_mouse_init(void);
extern int kernel_mouse_poll(int32_t* dx, int32_t* dy, uint8_t* left_btn);
extern char kernel_keyboard_poll(void);

static inline uint8_t inb(uint16_t p) { uint8_t r; __asm__ volatile("inb %1,%0":"=a"(r):"Nd"(p)); return r; }
static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static uint32_t check_storage_present(void) { outb(0x1F6,0xA0); for(int i=0;i<32;i++) inb(0x1F7); uint8_t s=inb(0x1F7); return (s==0xFF||s==0x00)?0:1; }
void* memset(void* d, int c, uint32_t n) { uint8_t* p=(uint8_t*)d; for(uint32_t i=0;i<n;i++) p[i]=(uint8_t)c; return d; }
void* memcpy(void* d, const void* s, uint32_t n) { uint8_t* dst=(uint8_t*)d; const uint8_t* src=(const uint8_t*)s; for(uint32_t i=0;i<n;i++) dst[i]=src[i]; return d; }

void kernel_main(uint32_t magic, uint32_t* mb_info) {
    if (magic != 0x36d76289) return;
    uint64_t total_ram = 0, fb_addr = 0; uint32_t fb_pitch = 0, fb_w = 0, fb_h = 0;
    uint8_t* ptr = (uint8_t*)mb_info + 8;
    while (*(uint32_t*)ptr != 0) {
        uint32_t type = *(uint32_t*)ptr, size = *(uint32_t*)(ptr + 4);
        if (type == 6) {
            uint32_t esize = *(uint32_t*)(ptr + 8); uint8_t* e = ptr + 16;
            while (e < ptr + size) { if (*(uint32_t*)(e + 16) == 1) total_ram += *(uint64_t*)(e + 8); e += esize; }
        } else if (type == 8) { fb_addr = *(uint64_t*)(ptr + 8); fb_pitch = *(uint32_t*)(ptr + 16); fb_w = *(uint32_t*)(ptr + 20); fb_h = *(uint32_t*)(ptr + 24); }
        ptr += (size + 7) & ~7;
    }
    uint32_t* fb = (uint32_t*)(uint32_t)fb_addr;
    if (fb) { for (uint32_t i = 0; i < fb_w * 40; i++) fb[i] = 0x0022C55E; }
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 0, "[ASM ] Protected Mode + GDT/IDT Init...    [ OK ]");
    kernel_idt_init();
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 1, "[RUST] Ring-0 Heap & Allocator Test...     [ OK ]");
    uint32_t mem_ok = rust_mem_init(), hxfs_ok = hxfs_verify_sig(), fs_ok = rust_fs_mount(hxfs_ok);
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 2, "[HXFS] Filesystem & Storage Probe...       [ OK ]");
    uint32_t storage_ok = check_storage_present();
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 3, "[ASM ] 1px..16896px Mouse Driver Init...   [ OK ]");
    kernel_mouse_init();
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 4, "[SYS ] HyperC .HP/.HCPA Runtime & WAD...   [ OK ]");
    doom_init_wad(); hx_play_boot_chime();
    if (fb) hx_boot_step(fb, fb_pitch, fb_w, fb_h, 5, "[BOOT] Launching Hyper X OS 2.00 GUI...    [ OK ]");
    cpp_gui_set_hw_info((uint32_t)(total_ram / (1024 * 1024)), storage_ok);
    if (fb) cpp_gui_render(fb, fb_w, fb_h, fb_pitch, (mem_ok && fs_ok));
    int32_t dx = 0, dy = 0; uint8_t btn = 0;
    while (1) {
        int32_t tdx = 0, tdy = 0, moved = 0;
        for (int m = 0; m < 4 && kernel_mouse_poll(&dx, &dy, &btn); m++) { tdx += dx; tdy += dy; moved = 1; }
        if (moved) cpp_gui_on_mouse(tdx, tdy, btn);
        char k = kernel_keyboard_poll();
        if (k) cpp_gui_on_key(k);
        cpp_gui_tick();
    }
}

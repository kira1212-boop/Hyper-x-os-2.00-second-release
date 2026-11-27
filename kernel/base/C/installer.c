#include <stdint.h>
extern const uint8_t grub_disk_data[];
extern const uint8_t grub_disk_end[];
extern void rust_format_hxfs_superblock(uint8_t* buf);
extern int c_ata_write_sector(uint32_t lba, const uint8_t* buffer);
extern void gui_install_tick(uint32_t cur, uint32_t tot);

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t r; __asm__ volatile("inb %1,%0":"=a"(r):"Nd"(p)); return r; }

void c_system_reboot(void) {
    __asm__ volatile("cli");
    for (int i = 0; i < 10000; i++) if (!(inb(0x64) & 2)) break;
    outb(0x64, 0xFE);
    uint8_t cf9 = inb(0xCF9) & ~6;
    outb(0xCF9, cf9 | 2);
    outb(0xCF9, cf9 | 6);
    for (;;) __asm__ volatile("hlt");
}

int c_installer_format_and_install(void) {
    uint32_t total_bytes = (uint32_t)(grub_disk_end - grub_disk_data);
    uint32_t sectors = (total_bytes + 511) / 512;
    if (sectors < 10) return 0;

    // 1. Write the ENTIRE bootable GRUB (BIOS MBR + UEFI ESP + hxos2.bin) image to LBA 0..sectors-1
    for (uint32_t lba = 0; lba < sectors; lba++) {
        if ((lba & 255) == 0) gui_install_tick(lba, sectors);
        if (!c_ata_write_sector(lba, grub_disk_data + (lba * 512))) return 0;
    }

    // 2. Write HXFS 2.0 Superblock right after the GRUB partition
    uint8_t sb[512];
    rust_format_hxfs_superblock(sb);
    c_ata_write_sector(sectors + 1, sb);
    uint8_t us[512] = {'H','X','U','S','E','R','2','!',1,0,0,0,0,0,0,0,'A','D','M','I','N'}; c_ata_write_sector(49150, us); return 1;
}

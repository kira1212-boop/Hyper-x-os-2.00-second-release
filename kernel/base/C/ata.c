#include <stdint.h>

extern void* rust_kmalloc(uint32_t size);
extern void asm_ata_write_words(uint16_t port, const void* buf);
extern void asm_ata_read_words(uint16_t port, void* buf);

static inline void outb(uint16_t p, uint8_t v) { __asm__ volatile ("outb %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint8_t inb(uint16_t p) { uint8_t r; __asm__ volatile ("inb %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static inline void outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }

static int storage_mode = 0; // 0=unprobed, 1=AHCI, 2=IDE
static volatile uint32_t* abar = 0;
static volatile uint32_t* port_mmio = 0;
static uint8_t* ahci_mem = 0;
static uint16_t ide_base = 0x1F0;
static uint8_t ide_drv = 0xE0;

static void probe_storage(void) {
    if (storage_mode != 0) return;
    // 1. Scan PCI bus for AHCI SATA Controller (Class 0x01, Subclass 0x06)
    for (uint32_t b = 0; b < 8; b++) for (uint32_t d = 0; d < 32; d++) for (uint32_t f = 0; f < 8; f++) {
        uint32_t a = 0x80000000u | (b << 16) | (d << 11) | (f << 8);
        outl(0xCF8, a); if ((inl(0xCFC) & 0xFFFF) == 0xFFFF) continue;
        outl(0xCF8, a | 0x08); uint32_t cls = inl(0xCFC) >> 16;
        if (cls == 0x0106) {
            outl(0xCF8, a | 0x04); outl(0xCFC, inl(0xCFC) | 0x06); // Bus Master + Memory Space
            outl(0xCF8, a | 0x24); uint32_t bar5 = inl(0xCFC) & ~0xFu;
            if (bar5) {
                abar = (volatile uint32_t*)bar5;
                abar[0x04/4] |= (1u << 31); // AE: Enable AHCI
                uint32_t pi = abar[0x0C/4];
                for (int p = 0; p < 32; p++) if (pi & (1u << p)) {
                    volatile uint32_t* pm = (volatile uint32_t*)(bar5 + 0x100 + p * 0x80);
                    uint32_t ssts = pm[0x28/4];
                    if ((ssts & 0x0F) == 3 && ((ssts >> 8) & 0x0F) == 1) {
                        port_mmio = pm;
                        ahci_mem = (uint8_t*)(((uint32_t)rust_kmalloc(8192) + 1023) & ~1023u);
                        for (int i = 0; i < 4096; i++) ahci_mem[i] = 0;
                        pm[0x18/4] &= ~0x11u; // Stop CMD.ST and CMD.FRE
                        for (volatile int w = 0; w < 50000; w++);
                        pm[0x00/4] = (uint32_t)ahci_mem;        // CLB
                        pm[0x04/4] = 0;
                        pm[0x08/4] = (uint32_t)(ahci_mem + 1024); // FB
                        pm[0x0C/4] = 0;
                        pm[0x10/4] = 0xFFFFFFFFu; // Clear IS
                        pm[0x18/4] |= 0x11u;      // Start FRE + ST
                        storage_mode = 1;
                        return;
                    }
                }
            }
        }
    }
    // 2. Fallback: Probe Legacy/PCI IDE ports 0x1F0 and 0x170 (Master & Slave)
    uint16_t bases[2] = {0x1F0, 0x170};
    uint8_t drvs[2] = {0xE0, 0xF0};
    for (int bi = 0; bi < 2; bi++) for (int di = 0; di < 2; di++) {
        uint16_t bp = bases[bi]; uint8_t dv = drvs[di];
        outb(bp + 6, dv);
        for (volatile int k = 0; k < 2000; k++);
        uint8_t st = inb(bp + 7);
        if (st != 0xFF && st != 0x00) { ide_base = bp; ide_drv = dv; storage_mode = 2; return; }
    }
    storage_mode = 2;
}

static int ahci_rw(uint32_t lba, void* buf, int write) {
    uint8_t* dma_buf = ahci_mem + 3072;
    if (write) { const uint8_t* s = (const uint8_t*)buf; for (int i = 0; i < 512; i++) dma_buf[i] = s[i]; }
    uint32_t* cmd_hdr = (uint32_t*)ahci_mem;
    uint8_t* cmd_tbl = ahci_mem + 2048;
    for (int i = 0; i < 256; i++) cmd_tbl[i] = 0;
    cmd_hdr[0] = (5u) | (write ? (1u << 6) : 0u) | (1u << 16); // CFL=5 DWORDs, W bit, 1 PRDT
    cmd_hdr[1] = 0;
    cmd_hdr[2] = (uint32_t)cmd_tbl; cmd_hdr[3] = 0;
    // PRDT entry at cmd_tbl + 0x80
    *(uint32_t*)(cmd_tbl + 0x80) = (uint32_t)dma_buf;
    *(uint32_t*)(cmd_tbl + 0x8C) = 511; // 512 bytes - 1
    // Host-to-Device Register FIS (0x27)
    cmd_tbl[0] = 0x27; cmd_tbl[1] = 0x80;
    cmd_tbl[2] = write ? 0x35 : 0x25; // WRITE DMA EXT / READ DMA EXT
    cmd_tbl[4] = (uint8_t)lba; cmd_tbl[5] = (uint8_t)(lba >> 8); cmd_tbl[6] = (uint8_t)(lba >> 16);
    cmd_tbl[7] = 0x40; // LBA mode
    cmd_tbl[8] = (uint8_t)(lba >> 24);
    cmd_tbl[12] = 1; // 1 sector
    port_mmio[0x10/4] = 0xFFFFFFFFu;
    port_mmio[0x38/4] = 1; // Issue slot 0 (CI)
    for (uint32_t t = 0; t < 1000000; t++) {
        if ((port_mmio[0x38/4] & 1) == 0) {
            if (!write) { uint8_t* d = (uint8_t*)buf; for (int i = 0; i < 512; i++) d[i] = dma_buf[i]; }
            return 1;
        }
        if (port_mmio[0x10/4] & (1u << 30)) return 0; // Task file error
    }
    return 0;
}

static int ata_wait_ready(void) {
    for (uint32_t i = 0; i < 500000; i++) {
        uint8_t st = inb(ide_base + 7);
        if ((st & 0x80) == 0 && (st & 0x08) != 0) return 1;
    }
    return 0;
}

int c_ata_write_sector(uint32_t lba, const uint8_t* buf) {
    probe_storage();
    if (storage_mode == 1) return ahci_rw(lba, (void*)buf, 1);
    outb(ide_base + 6, ide_drv | ((lba >> 24) & 0x0F));
    outb(ide_base + 2, 1);
    outb(ide_base + 3, (uint8_t)(lba & 0xFF));
    outb(ide_base + 4, (uint8_t)((lba >> 8) & 0xFF));
    outb(ide_base + 5, (uint8_t)((lba >> 16) & 0xFF));
    outb(ide_base + 7, 0x30);
    if (!ata_wait_ready()) return 0;
    asm_ata_write_words(ide_base, buf);
    outb(ide_base + 7, 0xE7);
    for (int i = 0; i < 10000; i++) if ((inb(ide_base + 7) & 0x80) == 0) break;
    return 1;
}

int c_ata_read_sector(uint32_t lba, uint8_t* buf) {
    probe_storage();
    if (storage_mode == 1) return ahci_rw(lba, buf, 0);
    outb(ide_base + 6, ide_drv | ((lba >> 24) & 0x0F));
    outb(ide_base + 2, 1);
    outb(ide_base + 3, (uint8_t)(lba & 0xFF));
    outb(ide_base + 4, (uint8_t)((lba >> 8) & 0xFF));
    outb(ide_base + 5, (uint8_t)((lba >> 16) & 0xFF));
    outb(ide_base + 7, 0x20);
    if (!ata_wait_ready()) return 0;
    asm_ata_read_words(ide_base, buf);
    return 1;
}

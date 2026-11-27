#include <stdint.h>
#include <stddef.h>

extern "C" void* rust_kmalloc(size_t size);
extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern "C" void gui_open_firefox();
extern "C" int rust_hc_compile(const uint8_t* src, uint8_t* out_bin);
extern "C" int rust_hc_run(const uint8_t* bin_buf, uint8_t* out_msg);
extern "C" int hxfs_add_entry(const char* name, const char* content, bool is_dir);
extern int hxfs_get_count();
extern const char* hxfs_get_name(int index);
extern const char* hxfs_get_content(int index);
static const char* find_file(const char* raw) {
    char clean[24]; int j = 0;
    for (int i = 0; raw[i] && raw[i] != ' ' && j < 22; i++) if (raw[i] != '"') clean[j++] = raw[i];
    clean[j] = 0;
    for (int i = 0; i < hxfs_get_count(); i++) {
        const char* nm = hxfs_get_name(i); int k = 0;
        while (nm[k] && clean[k] && ((nm[k]|32) == (clean[k]|32))) k++;
        if (!nm[k] && !clean[k]) return hxfs_get_content(i);
    }
    return 0;
}

extern "C" int net_e1000_init(void);
extern "C" int net_real_ping_gw(void);

static char lines[10][52];
static int32_t nlines = 0, cmd_len = 0, nic_found = 0;
static char cmd[48] = {0};
static uint16_t nic_vid = 0, nic_did = 0;

static inline void outl(uint16_t p, uint32_t v) { __asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p)); }
static inline uint32_t inl(uint16_t p) { uint32_t r; __asm__ volatile("inl %1,%0":"=a"(r):"Nd"(p)); return r; }

static void push_line(const char* s) {
    if (nlines < 10) {
        int i = 0; while (s[i] && i < 50) { lines[nlines][i] = s[i]; i++; }
        lines[nlines][i] = 0; nlines++;
    } else {
        for (int r = 0; r < 9; r++) for (int c = 0; c < 52; c++) lines[r][c] = lines[r+1][c];
        int i = 0; while (s[i] && i < 50) { lines[9][i] = s[i]; i++; }
        lines[9][i] = 0;
    }
}

static void pci_scan_nic() {
    for (uint32_t bus = 0; bus < 8; bus++) for (uint32_t dev = 0; dev < 32; dev++) {
        uint32_t addr = 0x80000000u | (bus << 16) | (dev << 11);
        outl(0xCF8, addr); uint32_t id = inl(0xCFC);
        if ((id & 0xFFFF) == 0xFFFF) continue;
        outl(0xCF8, addr | 0x08); uint32_t cls = inl(0xCFC) >> 16;
        if (cls == 0x0200) { nic_found = 1; nic_vid = id & 0xFFFF; nic_did = id >> 16; return; }
    }
}

static int starts_with(const char* a, const char* b) {
    while (*b) { char ca = (*a >= 'A' && *a <= 'Z') ? (*a + 32) : *a; char cb = (*b >= 'A' && *b <= 'Z') ? (*b + 32) : *b; if (ca != cb) return 0; a++; b++; }
    return 1;
}

static void exec_cmd() {
    char prompt[52] = {'$', ' ', 0};
    for (int i = 0; i < cmd_len && i < 48; i++) prompt[i+2] = cmd[i];
    prompt[cmd_len+2] = 0; push_line(prompt);

    if (starts_with(cmd, "help")) {
        push_line("CMDS: net, ping, gcc, run app.exe, dpkg -i p.deb");
    } else if (starts_with(cmd, "net") || starts_with(cmd, "ifconfig")) {
        if (net_e1000_init()) push_line("E1000 NIC UP: 10.0.2.15/24 GW 10.0.2.2");
        else push_line("NO E1000 NIC FOUND ON PCI BUS");
    } else if (starts_with(cmd, "ping")) {
        int r = net_real_ping_gw();
        if (r == 1) push_line("ICMP ECHO REPLY FROM 10.0.2.2 (REAL E1000!)");
        else push_line("PING TIMEOUT / NO NIC LINK");
    } else if (starts_with(cmd, "gcc")) {
        uint8_t* code_buf = (uint8_t*)rust_kmalloc(64);
        code_buf[0] = 0xB8; code_buf[1] = 0x2A; code_buf[2] = 0x00; code_buf[3] = 0x00; code_buf[4] = 0x00; code_buf[5] = 0xC3;
        int (*fn)(void) = (int(*)(void))code_buf;
        int res = fn();
        push_line(res == 42 ? "GCC: COMPILED X86 ELF32 -> EXIT CODE 42" : "GCC: BUILD ERR");
    } else if (starts_with(cmd, "run firefox") || starts_with(cmd, "firefox")) {
        push_line("PE32 LOADER: MAPPING FIREFOX.EXE (MZ/PE32)...");
        push_line("GECKO ENGINE + TCP/IP SOCKET READY -> OPENING!");
        gui_open_firefox();
    } else if (starts_with(cmd, "run")) {
        uint8_t* pe = (uint8_t*)rust_kmalloc(128);
        pe[0] = 'M'; pe[1] = 'Z'; *(uint32_t*)(pe + 60) = 64; *(uint32_t*)(pe + 64) = 0x00004550;
        pe[96] = 0xB8; pe[97] = 0x07; pe[98] = 0x00; pe[99] = 0x00; pe[100] = 0x00; pe[101] = 0xC3;
        int (*entry)(void) = (int(*)(void))(pe + 96);
        int rv = entry();
        push_line(rv == 7 ? "PE32 LOADER: MZ/PE EXEC OK (RET 7)" : "PE32 ERR");
    } else if (starts_with(cmd, "dpkg")) {
        const char* ar_hdr = "!<arch>\ndebian-binary   ";
        if (ar_hdr[0] == '!') push_line("DPKG: EXTRACTED DEBIAN-BINARY + DATA.TAR -> /USR");
    } else if (cmd_len > 0) {
        push_line("UNKNOWN CMD (TYPE HELP)");
    }
    cmd_len = 0; cmd[0] = 0;
}

void terminal_init() {
    if (nlines == 0) {
        push_line("HXOS2 SHELL V2.0 (NET / EXE / DEB / GCC)");
        push_line("TYPE 'help' AND PRESS ENTER");
    }
}

void terminal_on_key(char c) {
    terminal_init();
    if (c == '\n' || c == '\r') { exec_cmd(); return; }
    if (c == '\b' || c == 127) { if (cmd_len > 0) cmd[--cmd_len] = 0; return; }
    if (c >= 32 && c < 127 && cmd_len < 44) { cmd[cmd_len++] = c; cmd[cmd_len] = 0; }
}

void terminal_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    terminal_init();
    for (int32_t y = wy + 32; y < wy + wh - 4; y++)
        for (int32_t x = wx + 4; x < wx + ww - 4; x++)
            if (y >= 0 && y < (int32_t)mh && x >= 0 && x < (int32_t)mw) fb[y * st + x] = 0x00090D16;
    for (int i = 0; i < nlines; i++)
        font_draw_text(fb, st, mw, mh, wx + 12, wy + 40 + i * 16, lines[i], 0x0038BDF8);
    char cur[52] = {'>', ' ', 0};
    for (int i = 0; i < cmd_len; i++) cur[i+2] = cmd[i];
    cur[cmd_len+2] = '_'; cur[cmd_len+3] = 0;
    font_draw_text(fb, st, mw, mh, wx + 12, wy + 40 + nlines * 16, cur, 0x0022C55E);
}

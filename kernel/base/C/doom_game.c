#include <stdint.h>
extern const uint8_t* doom_asm_wad_ptr(void);
extern uint32_t doom_asm_wad_size(void);
extern int32_t doom_asm_find_lump(const char* name8);
extern int32_t doom_asm_fast_dist(int32_t dx, int32_t dy);
extern int32_t doom_asm_sin(int32_t angle);
extern int32_t doom_asm_cos(int32_t angle);

struct __attribute__((packed)) wad_lump { uint32_t filepos, size, name_lo, name_hi; };
struct __attribute__((packed)) wad_vert { int16_t x, y; };
struct __attribute__((packed)) wad_line { uint16_t v1, v2, flags, special, tag, s1, s2; };
struct __attribute__((packed)) wad_thing { int16_t x, y, angle, type, options; };
struct __attribute__((packed)) patch_hdr { int16_t w, h, left, top; };
struct Ent { int32_t x, y, hp, kind; };

static const uint8_t* g_wad = 0; static const struct wad_lump* g_dir = 0;
struct __attribute__((packed)) wad_side { int16_t xoff, yoff; char top[8], bot[8], mid[8]; uint16_t sec; };
struct __attribute__((packed)) wad_sec { int16_t fh, ch; char fpic[8], cpic[8]; int16_t light, spec, tag; };
static const struct wad_side* sides = 0; static struct wad_sec* secs = 0;
static int32_t nsides = 0, nsecs = 0, pain = 0;
static uint32_t tex_hash[64] = {0}; static const uint8_t* tex_cache[64] = {0};
static const struct wad_vert* verts = 0; static const struct wad_line* lines = 0;

static int32_t menu_sel = 0, pain_tic = 0;
static const uint8_t *p_mitem[5] = {0}, *p_walk[4] = {0}, *p_die[4] = {0};
static const uint8_t *p_skull[2] = {0}, *p_mnew = 0, *p_mopt = 0, *p_mquit = 0, *p_ep1 = 0;
static const uint8_t *p_mdead[4] = {0};

static int32_t nverts = 0, nlines = 0, nents = 0, level_idx = 1, menu_open = 1;
static uint32_t pal[256]; static int32_t zbuf[1024];
static const uint8_t *p_title=0, *p_logo=0, *p_stbar=0, *p_pct=0, *p_fl=0, *p_cl=0, *p_dead=0, *p_clip=0, *p_med=0;
static const uint8_t *p_face[3]={0}, *p_num[10]={0}, *p_gun[3]={0}, *p_gunf[3]={0}, *p_mob[4]={0};
static int32_t px=1056, py=-3616, ang=256, wep=2, fire=0, bob=0, tic=0, ammo=50, hp=100, armor=25, frags=0;
static struct Ent ents[48];

static const uint8_t* lump_ptr(const char* n8) { int32_t i = doom_asm_find_lump(n8); return (i >= 0) ? (g_wad + g_dir[i].filepos) : 0; }
static void draw_patch(uint32_t* fb, uint32_t st, const uint8_t* p, int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t cx0, int32_t cy0, int32_t cx1, int32_t cy1) {
    if (!p || dw <= 0 || dh <= 0) return;
    const struct patch_hdr* h = (const struct patch_hdr*)p;
    if (h->w <= 0 || h->h <= 0 || h->w > 1024 || h->h > 512) return;
    const uint32_t* cofs = (const uint32_t*)(p + 8);
    for (int32_t sx = 0; sx < dw; sx++) {
        int32_t x = dx + sx; if (x < cx0 || x >= cx1) continue;
        const uint8_t* col = p + cofs[(sx * h->w) / dw];
        while (*col != 0xFF) {
            uint8_t top = col[0], len = col[1]; const uint8_t* pix = col + 3;
            for (int32_t k = 0; k < len; k++) {
                int32_t y0 = dy + ((top + k) * dh) / h->h, y1 = dy + ((top + k + 1) * dh) / h->h;
                if (y1 <= y0) y1 = y0 + 1;
                uint32_t rgb = pal[pix[k]];
                for (int32_t y = y0; y < y1; y++) if (y >= cy0 && y < cy1) fb[y * st + x] = rgb;
            }
            col += len + 4;
        }
    }
}

static void draw_num(uint32_t* fb, uint32_t st, int32_t v, int32_t rx, int32_t y, int32_t dw, int32_t dh, int32_t cx0, int32_t cy0, int32_t cx1, int32_t cy1) {
    if (v < 0) v = 0;
    draw_patch(fb, st, p_num[v % 10], rx - dw, y, dw, dh, cx0, cy0, cx1, cy1);
    if (v >= 10) draw_patch(fb, st, p_num[(v / 10) % 10], rx - dw * 2, y, dw, dh, cx0, cy0, cx1, cy1);
    if (v >= 100) draw_patch(fb, st, p_num[(v / 100) % 10], rx - dw * 3, y, dw, dh, cx0, cy0, cx1, cy1);
}
void doom_load_level(int32_t m) {
    if (m < 1 || m > 9) m = 1; level_idx = m;
    char map8[8] = {'E','1','M',(char)('0'+m),0,0,0,0};
    int32_t idx = doom_asm_find_lump(map8); if (idx < 0) return; nents = 0;
    const struct wad_thing* th = (const struct wad_thing*)(g_wad + g_dir[idx+1].filepos);
    int32_t nth = g_dir[idx+1].size / sizeof(struct wad_thing);
    for (int32_t i = 0; i < nth; i++) {
        int16_t t = th[i].type;
        if (t == 1) { px = th[i].x; py = th[i].y; ang = (th[i].angle * 1024) / 360; }
        else if ((t == 3004 || t == 9 || t == 3001) && nents < 48) { int32_t k = (t==3004)?1:(t==9)?2:3; ents[nents++] = (struct Ent){th[i].x, th[i].y, k*20, k}; }
        else if ((t == 2007 || t == 2008 || t == 2011 || t == 2012) && nents < 48) ents[nents++] = (struct Ent){th[i].x, th[i].y, 1, (t==2007||t==2008)?4:5};
    }
    lines = (const struct wad_line*)(g_wad + g_dir[idx+2].filepos); nlines = g_dir[idx+2].size / sizeof(struct wad_line);
    verts = (const struct wad_vert*)(g_wad + g_dir[idx+4].filepos);     sides = (const struct wad_side*)(g_wad + g_dir[idx+3].filepos); nsides = g_dir[idx+3].size / sizeof(struct wad_side);
    
    nverts = g_dir[idx+4].size / sizeof(struct wad_vert);
    sides = (const struct wad_side*)(g_wad + g_dir[idx+3].filepos); nsides = g_dir[idx+3].size / sizeof(struct wad_side);
    static struct wad_sec sec_buf[256];
    const struct wad_sec* rsec = (const struct wad_sec*)(g_wad + g_dir[idx+8].filepos);
    nsecs = g_dir[idx+8].size / sizeof(struct wad_sec); if (nsecs > 256) nsecs = 256;
    for (int32_t s = 0; s < nsecs; s++) sec_buf[s] = rsec[s];
    secs = sec_buf;
}
void doom_init_wad(void) {
    g_wad = doom_asm_wad_ptr(); if (doom_asm_wad_size() < 16 || *(const uint32_t*)g_wad != 0x44415749) return;
    g_dir = (const struct wad_lump*)(g_wad + *(const uint32_t*)(g_wad + 8));
    const uint8_t* rgb = lump_ptr("PLAYPAL\0");
    if (rgb) for (int i = 0; i < 256; i++) pal[i] = ((uint32_t)rgb[i*3]<<16) | ((uint32_t)rgb[i*3+1]<<8) | rgb[i*3+2];
    p_title = lump_ptr("TITLEPIC"); p_logo = lump_ptr("M_DOOM\0\0"); p_stbar = lump_ptr("STBAR\0\0\0"); p_pct = lump_ptr("STTPRCNT");
    p_fl = lump_ptr("FLOOR5_2"); p_cl = lump_ptr("CEIL5_1\0");
    for (int d = 0; d < 10; d++) { char b[8] = {'S','T','T','N','U','M',(char)('0'+d),0}; p_num[d] = lump_ptr(b); }
    for (int f = 0; f < 3; f++) { char b[8] = {'S','T','F','S','T','0',(char)('0'+f),0}; p_face[f] = lump_ptr(b); }
    p_gun[0] = lump_ptr("PUNGA0\0\0"); p_gunf[0] = lump_ptr("PUNGB0\0\0");
    p_gun[1] = lump_ptr("PISGA0\0\0"); p_gunf[1] = lump_ptr("PISFA0\0\0");
    p_gun[2] = lump_ptr("SHTGA0\0\0"); p_gunf[2] = lump_ptr("SHTFA0\0\0");
    if (!p_gun[2]) { p_gun[2] = p_gun[1]; p_gunf[2] = p_gunf[1]; }
    p_mob[1] = lump_ptr("POSSA1\0\0"); p_mob[2] = lump_ptr("SPOSA1\0\0"); p_mob[3] = lump_ptr("TROOA1\0\0");
    if (!p_mob[2]) p_mob[2] = p_mob[1]; if (!p_mob[3]) p_mob[3] = p_mob[1];
    p_dead = lump_ptr("POSSH0\0\0"); p_clip = lump_ptr("CLIPA0\0\0"); p_med = lump_ptr("MEDIA0\0\0");
        p_mitem[0] = lump_ptr("M_NGAME\0"); p_mitem[1] = lump_ptr("M_OPTION");
    p_mitem[2] = lump_ptr("M_LOADG\0"); p_mitem[3] = lump_ptr("M_SAVEG\0"); p_mitem[4] = lump_ptr("M_QUITG\0");
    p_walk[0] = lump_ptr("POSSA1\0\0"); p_walk[1] = lump_ptr("POSSB1\0\0"); p_walk[2] = lump_ptr("POSSC1\0\0"); p_walk[3] = lump_ptr("POSSD1\0\0");
    p_die[0]  = lump_ptr("POSSH0\0\0"); p_die[1]  = lump_ptr("POSSI0\0\0"); p_die[2]  = lump_ptr("POSSJ0\0\0"); p_die[3]  = lump_ptr("POSSL0\0\0");
    p_skull[0] = lump_ptr("M_SKULL1"); p_skull[1] = lump_ptr("M_SKULL2");
    p_mnew = lump_ptr("M_NGAME\0"); p_mopt = lump_ptr("M_OPTION"); p_mquit = lump_ptr("M_QUITG\0"); p_ep1 = lump_ptr("M_EPI1\0\0");
    p_mdead[1] = lump_ptr("POSSH0\0\0"); p_mdead[2] = lump_ptr("SPOSH0\0\0"); p_mdead[3] = lump_ptr("TROOH0\0\0");
    if (!p_mdead[2]) p_mdead[2] = p_mdead[1]; if (!p_mdead[3]) p_mdead[3] = p_mdead[1];
    doom_load_level(1);
}

static int32_t can_step(int32_t nx, int32_t ny) {
    for (int32_t i = 0; i < nlines; i++) {
        if (lines[i].s2 != 0xFFFF) continue;
        int32_t x1=verts[lines[i].v1].x, y1=verts[lines[i].v1].y, vx=verts[lines[i].v2].x-x1, vy=verts[lines[i].v2].y-y1;
        int32_t l2=vx*vx+vy*vy; if (!l2) continue;
        int32_t t=(nx-x1)*vx+(ny-y1)*vy; if (t<0) t=0; else if (t>l2) t=l2;
        if (doom_asm_fast_dist(nx-(x1+(int32_t)(((int64_t)t*vx)/l2)), ny-(y1+(int32_t)(((int64_t)t*vy)/l2))) < 22) return 0;
    }
    return 1;
}
void kernel_doom_on_key(char c) {
    if (c == 27 || c == '\t') { menu_open = !menu_open; return; }
    if (menu_open) {
        if (c == 'W' || c == 'w') { menu_sel = (menu_sel + 4) % 5; return; }
        if (c == 'S' || c == 's') { menu_sel = (menu_sel + 1) % 5; return; }
        if (c >= '1' && c <= '9') { doom_load_level(c - '0'); menu_open = 0; return; }
        if (c == 10 || c == 13 || c == 32) {
            if (menu_sel == 0) { doom_load_level(1); hp = 100; ammo = 50; frags = 0; menu_open = 0; }
            else if (menu_sel == 2) { doom_load_level((level_idx % 9) + 1); menu_open = 0; }
            else menu_open = 0;
        }
        return;
    }
    if (menu_open) { if (c>='1'&&c<='9') { doom_load_level(c-'0'); menu_open=0; } else if (c==10||c==13||c==32) menu_open=0; return; }
    if (c=='E'||c=='e') { for (int32_t s=0; s<nsecs; s++) if (secs[s].ch <= secs[s].fh + 8) secs[s].ch = secs[s].fh + 128; return; }
    if (c>='1'&&c<='3') { wep=c-'1'; return; }
    int32_t dx=(doom_asm_cos(ang)*30)>>8, dy=(doom_asm_sin(ang)*30)>>8;
    if ((c=='W'||c=='w') && can_step(px+dx,py+dy)) { px+=dx; py+=dy; bob+=64; }
    else if ((c=='S'||c=='s') && can_step(px-dx,py-dy)) { px-=dx; py-=dy; bob+=64; }
    else if (c=='A'||c=='a') ang=(ang+32)&1023; else if (c=='D'||c=='d') ang=(ang-32)&1023;
    else if ((c==' '||c=='\n') && (wep==0||ammo>0)) {
        fire=5; if (wep>0) ammo--;
        int32_t ca=doom_asm_cos(ang), sa=doom_asm_sin(ang);
        for (int32_t i=0; i<nents; i++) if (ents[i].kind>=1 && ents[i].kind<=3) {
            int32_t ex=ents[i].x-px, ey=ents[i].y-py, fwd=(ex*ca+ey*sa)>>8, sd=(ex*sa-ey*ca)>>8;
            if (fwd>12 && fwd<(wep==0?120:1200) && (sd<0?-sd:sd)<64) { ents[i].hp-=(wep==2?35:15); if (ents[i].hp<=0) { ents[i].kind = -4; frags++; } break; }
        }
    }
}
void kernel_doom_on_mouse(int32_t mdx, uint8_t btn) { if (menu_open) { if (btn) menu_open=0; return; } ang=(ang-mdx)&1023; if (btn) kernel_doom_on_key(' '); }
void kernel_doom_tick(void) {
    if (fire>0) fire--; if (pain>0) pain--; tic++; if (menu_open) return;
    int32_t alive=0;
    for (int32_t i=0; i<nents; i++) {
        int32_t d=doom_asm_fast_dist(ents[i].x-px, ents[i].y-py);
        if (ents[i].kind < 0 && ents[i].kind > -4 && (tic & 3) == 0) ents[i].kind++;
        if (ents[i].kind>=1 && ents[i].kind<=3) { alive++;
            if (d < 420 && (tic & 31) == 0 && hp > 0) { hp -= 6; pain_tic = 4; if (hp <= 0) { hp = 100; ammo = 50; doom_load_level(level_idx); } }
            if (d>72 && d<900 && (tic&3)==0) {
            int32_t vx=(px>ents[i].x)?4:-4, vy=(py>ents[i].y)?4:-4;
            if (can_step(ents[i].x+vx, ents[i].y+vy)) { ents[i].x+=vx; ents[i].y+=vy; }
        } } else if (ents[i].kind>=4 && d<56) { if (ents[i].kind==4) ammo+=10; else hp=(hp+15>100?100:hp+15); ents[i].kind=0; }
    }
    if (!alive && nents>0) doom_load_level((level_idx%9)+1);
}


static const uint8_t* resolve_wall_patch(const char* tname) {
    if (!tname || tname[0] == '-' || tname[0] == 0) return 0;
    uint32_t h = 2166136261u;
    for (int i = 0; i < 8 && tname[i]; i++) { char ch = tname[i]; if (ch >= 'a' && ch <= 'z') ch -= 32; h = (h ^ (uint8_t)ch) * 16777619u; }
    int32_t slot = h & 63;
    if (tex_hash[slot] == h && tex_cache[slot]) return tex_cache[slot];
    const uint8_t* tx1 = lump_ptr("TEXTURE1"); const uint8_t* pnm = lump_ptr("PNAMES\0\0");
    if (!tx1 || !pnm) return 0;
    int32_t ntex = *(const int32_t*)tx1; const int32_t* tofs = (const int32_t*)(tx1 + 4);
    for (int32_t t = 0; t < ntex; t++) {
        const uint8_t* td = tx1 + tofs[t]; int ok = 1;
        for (int i = 0; i < 8; i++) {
            char a = td[i], b = tname[i];
            if (a >= 'a' && a <= 'z') a -= 32; if (b >= 'a' && b <= 'z') b -= 32;
            if (a != b) { ok = 0; break; } if (!a) break;
        }
        if (ok) {
            int16_t pidx = *(const int16_t*)(td + 26);
            int32_t np = *(const int32_t*)pnm;
            if (pidx >= 0 && pidx < np) {
                const uint8_t* res = lump_ptr((const char*)(pnm + 4 + pidx * 8));
                tex_hash[slot] = h; tex_cache[slot] = res; return res;
            }
        }
    }
    return 0;
}

static inline uint32_t shade(uint32_t c, int32_t z) {
    int32_t s = 255 - (z >> 3); if (s < 55) s = 55; if (s > 255) s = 255;
    return (((((c>>16)&255)*s)>>8)<<16) | (((((c>>8)&255)*s)>>8)<<8) | (((c&255)*s)>>8);
}
void kernel_doom_render(uint32_t* fb, uint32_t st, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    if (ww <= 8 || wh <= 36) return;
    int32_t vw = ww - 8, vh = wh - 36, ox = wx + 4, oy = wy + 32;
    if (menu_open) {
        if (p_title) draw_patch(fb, st, p_title, ox, oy, vw, vh, ox, oy, ox + vw, oy + vh);
        if (p_logo)  draw_patch(fb, st, p_logo, ox + (vw * 94) / 320, oy + (vh * 6) / 200, (vw * 132) / 320, (vh * 56) / 200, ox, oy, ox + vw, oy + vh);
        int32_t mx = ox + (vw * 97) / 320, my0 = oy + (vh * 72) / 200, step_y = (vh * 18) / 200;
        for (int32_t k = 0; k < 5; k++)
            if (p_mitem[k]) draw_patch(fb, st, p_mitem[k], mx, my0 + k * step_y, (vw * 126) / 320, (vh * 14) / 200, ox, oy, ox + vw, oy + vh);
        const uint8_t* sk = p_skull[(tic >> 3) & 1];
        if (sk) draw_patch(fb, st, sk, mx - (vw * 26) / 320, my0 + menu_sel * step_y - 2, (vw * 20) / 320, (vh * 18) / 200, ox, oy, ox + vw, oy + vh);
        return;
    }
    int32_t hud_h = (vh * 32) / 200; if (hud_h < 28) hud_h = 28; int32_t view_h = vh - hud_h;
    for (int32_t zi = 0; zi < vw && zi < 1024; zi++) zbuf[zi] = 32767;
    for (int32_t y = 0; y < view_h; y++) {
        int32_t dy = y - (view_h >> 1), row = ((y + (py >> 3)) & 63) << 6;
        const uint8_t* fl = (dy < 0) ? p_cl : p_fl; uint32_t base = (dy < 0) ? 0x001E293B : 0x003F352C;
        for (int32_t x = 0; x < vw; x++) fb[(oy + y) * st + ox + x] = fl ? pal[fl[row | ((x + (px >> 3)) & 63)]] : base;
    }
    int32_t ca = doom_asm_cos(ang), sa = doom_asm_sin(ang);
    for (int32_t i = 0; i < nlines; i++) {
        int32_t v1 = lines[i].v1, v2 = lines[i].v2; if (v1 >= nverts || v2 >= nverts) continue;
        int32_t x1 = verts[v1].x - px, y1 = verts[v1].y - py, x2 = verts[v2].x - px, y2 = verts[v2].y - py;
        int32_t tz1 = (x1 * ca + y1 * sa) >> 8, tx1 = (x1 * sa - y1 * ca) >> 8, tz2 = (x2 * ca + y2 * sa) >> 8, tx2 = (x2 * sa - y2 * ca) >> 8;
        if (tz1 <= 16 && tz2 <= 16) continue;
        if (tz1 <= 16) { tx1 += ((16 - tz1) * (tx2 - tx1)) / (tz2 - tz1 + 1); tz1 = 16; }
        if (tz2 <= 16) { tx2 += ((16 - tz2) * (tx1 - tx2)) / (tz1 - tz2 + 1); tz2 = 16; }
        int32_t sx1 = (vw >> 1) + (tx1 * (vw >> 1)) / tz1, sx2 = (vw >> 1) + (tx2 * (vw >> 1)) / tz2; if (sx1 == sx2) continue;
        int32_t step = (sx1 < sx2) ? 1 : -1; uint16_t s1 = lines[i].s1; const uint8_t* wpatch = (s1 < nsides) ? resolve_wall_patch(lines[i].s2 == 0xFFFF ? sides[s1].mid : sides[s1].top) : 0;
        const struct patch_hdr* wp = (const struct patch_hdr*)wpatch;
        uint32_t base = (lines[i].s2 == 0xFFFF) ? pal[64 + (i & 15)] : pal[168 + (i & 7)];
        for (int32_t sx = sx1; sx != sx2; sx += step) {
            if (sx < 0 || sx >= vw || sx >= 1024) continue;
            int32_t z = tz1 + ((sx - sx1) * (tz2 - tz1)) / (sx2 - sx1); if (z < 16) z = 16;
            if (z >= zbuf[sx]) continue; zbuf[sx] = z;
            uint16_t s1 = lines[i].s1;
            int32_t fh = (s1 < nsides && sides[s1].sec < nsecs) ? secs[sides[s1].sec].fh : 0;
            int32_t ch = (s1 < nsides && sides[s1].sec < nsecs) ? secs[sides[s1].sec].ch : 128;
            int32_t sec_h = (ch - fh > 16) ? (ch - fh) : 96;
            int32_t h = (view_h * sec_h) / z; if (h > view_h * 2) h = view_h * 2;
            int32_t y0 = (view_h - h) >> 1, y1 = y0 + h, sy0 = (y0 < 0) ? 0 : y0, sy1 = (y1 > view_h) ? view_h : y1;
            uint32_t wc = shade(base, (fire > 0 && z > 80) ? (z - 60) : z);
            int32_t u = ((sx - sx1) * 64) / ((sx2 - sx1) ? (sx2 - sx1) : 1); if (u < 0) u = -u;
            for (int32_t y = sy0; y < sy1; y++) {
                int32_t v = ((y - y0) * 128) / (h > 0 ? h : 1);
                uint32_t trim = (((u & 15) == 0) || ((v & 31) == 0)) ? 0x00161616 : 0;
                fb[(oy + y) * st + (ox + sx)] = (wc > trim) ? (wc - trim) : wc;
            }
        }
    }
    for (int32_t i = 0; i < nents; i++) {
        if (ents[i].kind == 0) continue;
        int32_t dx = ents[i].x - px, dy = ents[i].y - py, fwd = (dx * ca + dy * sa) >> 8, side = (dx * sa - dy * ca) >> 8;
        if (fwd <= 32 || fwd >= 2000) continue;
        int32_t sx = (vw >> 1) + (side * (vw >> 1)) / fwd; if (sx >= 0 && sx < 1024 && fwd >= zbuf[sx]) continue;
        const uint8_t* sp = (ents[i].kind < 0) ? p_die[4 + ents[i].kind] : ((ents[i].kind <= 3) ? p_walk[(tic >> 2) & 3] : ((ents[i].kind == 4) ? p_clip : p_med));
        if (!sp) sp = p_mob[1];
        int32_t eh = (view_h * (ents[i].kind <= 3 ? 74 : 26)) / fwd, ew = (eh * 3) / 4;
        int32_t sy = (ents[i].kind <= 3) ? (oy + (view_h >> 1) - (eh >> 3)) : (oy + (view_h >> 1) + (eh >> 1));
        if (sp) draw_patch(fb, st, sp, ox + sx - (ew >> 1), sy, ew, eh, ox, oy, ox + vw, oy + view_h);
    }
    int32_t by = doom_asm_sin(bob) >> 6, gw = (vw * 96) / 320, gh = (view_h * 84) / 168;
    int32_t gx = ox + (vw >> 1) - (gw >> 1), gy = oy + view_h - gh + by;
    if (fire > 0 && p_gunf[wep]) draw_patch(fb, st, p_gunf[wep], gx, gy - (gh >> 4), gw, gh, ox, oy, ox + vw, oy + view_h);
    if (p_gun[wep]) draw_patch(fb, st, p_gun[wep], gx, gy, gw, gh, ox, oy, ox + vw, oy + view_h);
    if (pain > 0) for (int32_t y=0; y<view_h; y++) for (int32_t x=0; x<vw; x+=2) fb[(oy+y)*st+ox+x] |= 0x00550000;
    if (pain_tic > 0) { pain_tic--; for (int32_t y=0; y<view_h; y++) for (int32_t x=0; x<vw; x+=2) fb[(oy+y)*st+ox+x] |= 0x00660000; }
    if (p_stbar) draw_patch(fb, st, p_stbar, ox, oy + view_h, vw, hud_h, ox, oy + view_h, ox + vw, oy + vh);
    const uint8_t* fc = p_face[(tic >> 4) % 3]; if (!fc) fc = p_face[1];
    if (fc) draw_patch(fb, st, fc, ox + (vw * 143) / 320, oy + view_h + 2, (vw * 32) / 320, hud_h - 4, ox, oy + view_h, ox + vw, oy + vh);
    int32_t ndw = (vw * 14) / 320, ndh = (hud_h * 16) / 32, ny = oy + view_h + (hud_h * 3) / 32;
    draw_num(fb, st, ammo, ox + (vw * 44) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
    draw_num(fb, st, hp, ox + (vw * 90) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
    if (p_pct) draw_patch(fb, st, p_pct, ox + (vw * 90) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
    draw_num(fb, st, frags, ox + (vw * 138) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
    draw_num(fb, st, armor, ox + (vw * 221) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
    if (p_pct) draw_patch(fb, st, p_pct, ox + (vw * 221) / 320, ny, ndw, ndh, ox, oy + view_h, ox + vw, oy + vh);
}

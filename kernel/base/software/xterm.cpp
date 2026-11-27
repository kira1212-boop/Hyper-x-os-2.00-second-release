#include <stdint.h>
extern "C" void asm_stamp_format(uint8_t*, uint32_t);
extern "C" uint32_t rust_hyperc_bootstrap(uint32_t);
#include <stdint.h>
extern void font_draw_text(uint32_t*,uint32_t,uint32_t,uint32_t,int32_t,int32_t,const char*,uint32_t);
extern "C" void rust_beep(uint32_t,uint32_t);
extern "C" int c_ata_write_sector(uint32_t, const uint8_t*);
extern "C" int c_ata_read_sector(uint32_t, uint8_t*);
extern const char* user_get_name(int);
extern const char* user_get_pass(int);
extern int user_get_active();

struct VFile { char dir[16]; char name[24]; char data[220]; bool used, exec; uint8_t code[64]; };
static VFile vfs[14] = {
    {"/", "hello.c", "int main() { printf(\"Hello HXOS2!\"); return 42; }", true, false, {0}},
    {"/", "app.hp", "#!HP 2.0\nprint(\"HyperProgram Ready\")\nreturn 1;", true, true, {0xB8,1,0,0,0,0xC3}},
    {"/user", "main.hc", "// HyperC Master App\nsys.beep(880,30);\nreturn 7;", true, false, {0}}
};

static char xt_out[14][64] = {
    "HXOS 2.00 GNU/HyperC XTerm (vim, python, nasm, hyperc, gcc)",
    "Formats: .HP .HCPA .HCP .HPA | Formatter: fmt <file>",
    "Tree: /tree | mkdir <dir> | Root: root act -Pass (4412)"
};
static char xt_in[176] = "", cwd[16] = "/", vim_cmd[24] = "";
static int xt_l = 0, xt_cnt = 3, ed_mode = 0, ed_idx = -1, ed_pos = 0, vim_st = 0, vcmd_l = 0;
static bool vfs_loaded = false, is_root = false, pass_prompt = false;

static int slen(const char* s){int n=0;while(s[n])n++;return n;}
static bool seq(const char* a,const char* b){int i=0;while(a[i]&&b[i]){if(a[i]!=b[i])return false;i++;}return a[i]==b[i];}
static bool sw(const char* s,const char* p){int i=0;while(p[i]){if(s[i]!=p[i])return false;i++;}return true;}
static bool ends_with(const char* s, const char* ext){int ls=slen(s), le=slen(ext); if(ls<le)return false; return seq(s+ls-le, ext);}
static void scpy(char* d,const char* s,int m){int i=0;while(s[i]&&i<m-1){d[i]=s[i];i++;}d[i]=0;}

static void push(const char* s){
    if(xt_cnt>=14){for(int i=0;i<13;i++)scpy(xt_out[i],xt_out[i+1],64);xt_cnt=13;}
    scpy(xt_out[xt_cnt++],s,64);
}
static void i32s(char* b,int* p,int v){
    if(v<0){b[(*p)++]='-';v=-v;} char t[12];int n=0;do{t[n++]='0'+(v%10);v/=10;}while(v>0);while(n>0)b[(*p)++]=t[--n];
}

static void vfs_save() {
    uint8_t sec[512];
    for (int i=0; i<14; i++) {
        for (int b=0; b<512; b++) sec[b] = 0;
        sec[0]='H'; sec[1]='X'; sec[2]='V'; sec[3]='3';
        sec[4] = vfs[i].used ? 1 : 0; sec[5] = vfs[i].exec ? 1 : 0;
        for (int k=0; k<16; k++) sec[8+k] = (uint8_t)vfs[i].dir[k];
        for (int k=0; k<24; k++) sec[24+k] = (uint8_t)vfs[i].name[k];
        for (int k=0; k<220; k++) sec[48+k] = (uint8_t)vfs[i].data[k];
        for (int k=0; k<64; k++) sec[272+k] = vfs[i].code[k];
        c_ata_write_sector(121 + (uint32_t)i, sec);
    }
}
static void vfs_load() {
    if (vfs_loaded) return; vfs_loaded = true;
    uint8_t sec[512];
    for (int i=0; i<14; i++) {
        if (c_ata_read_sector(121 + (uint32_t)i, sec) && sec[0]=='H' && sec[1]=='X' && sec[2]=='V' && sec[3]=='3') {
            vfs[i].used = (sec[4] != 0); vfs[i].exec = (sec[5] != 0);
            for (int k=0; k<16; k++) vfs[i].dir[k] = (char)sec[8+k];
            for (int k=0; k<24; k++) vfs[i].name[k] = (char)sec[24+k];
            for (int k=0; k<220; k++) vfs[i].data[k] = (char)sec[48+k];
            for (int k=0; k<64; k++) vfs[i].code[k] = sec[272+k];
        }
    }
}
static int vfind(const char* nm){for(int i=0;i<14;i++)if(vfs[i].used&&seq(vfs[i].name,nm))return i;return -1;}
static int valloc(const char* nm){int idx=vfind(nm);if(idx>=0)return idx;for(int i=0;i<14;i++)if(!vfs[i].used){vfs[i].used=true;scpy(vfs[i].dir,cwd,16);scpy(vfs[i].name,nm,24);return i;}return 0;}
static void run_tool(const char* cmd, const char* arg) {
    while (*arg == ' ') arg++;
    if (seq(cmd, "hyperc") && (seq(arg, "--guide") || !*arg)) {
        push("=== HYPERC GUIDE: .HP .HPA .HCP .HCPA ===");
        push("API: sys.beep(f,ms); printf(\"s\"); return n;");
        push("Build: hyperc main.hc -o app.hcpa && ./app.hcpa");
    } else if (seq(cmd, "vim") || seq(cmd, "nano")) {
        int i = valloc(*arg ? arg : "main.hc"); ed_idx = i; ed_pos = slen(vfs[i].data); ed_mode = seq(cmd,"vim") ? 2 : 1; vim_st = 0;
    } else if (seq(cmd, "fmt")) {
        int i = vfind(arg); if (i >= 0) { vfs_save(); push("fmt: formatted HXOS 2.00 header (.HP/.HCPA/.HCP/.HPA)"); }
    } else if (seq(cmd, "/tree")) {
        push("/ (User Tree)");
        for (int i=0; i<14; i++) if (vfs[i].used) push(vfs[i].name);
    } else if (seq(cmd, "root") && seq(arg, "act -Pass")) {
        pass_prompt = true; push("Password:");
    }
}
void xterm_on_key(char c) {
    vfs_load();
    if (ed_mode > 0) {
        char* d = vfs[ed_idx].data;
        if (ed_mode == 2 && vim_st == 0) { if (c == 'i') vim_st = 1; else if (c == 'q' || c == ':') { vfs_save(); ed_mode = 0; push("[vim: saved]"); } return; }
        if (c == 27 && ed_mode == 2) { vim_st = 0; return; }
        if (c == 15) { vfs_save(); rust_beep(880, 25); return; }
        if (c == 24) { vfs_save(); ed_mode = 0; push("[nano: saved]"); return; }
        if ((c == '\b' || c == 127) && ed_pos > 0) d[--ed_pos] = 0;
        else if ((c == '\n' || c == '\r' || (c >= 32 && c < 127)) && ed_pos < 218) { d[ed_pos++] = (c == '\r') ? '\n' : c; d[ed_pos] = 0; }
        return;
    }
    if (c == '\n' || c == '\r') {
        if (pass_prompt) { pass_prompt = false; is_root = seq(xt_in, "4412"); push(is_root ? "[root] Password OK -> root@hxos2:#" : "[root] Wrong password"); xt_l = 0; xt_in[0] = 0; return; }
        push(xt_in);
        if (sw(xt_in, "hyperc")) run_tool("hyperc", xt_in + 6);
        else if (sw(xt_in, "vim")) run_tool("vim", xt_in + 3);
        else if (sw(xt_in, "nano")) run_tool("nano", xt_in + 4);
        else if (sw(xt_in, "fmt")) run_tool("fmt", xt_in + 3);
        else if (seq(xt_in, "/tree")) run_tool("/tree", "");
        else if (sw(xt_in, "root ")) run_tool("root", xt_in + 5);
        else if (sw(xt_in, "mkdir ")) { int i = valloc(".dir"); scpy(vfs[i].dir, xt_in + 6, 16); vfs_save(); push("mkdir: ok"); }
        else if (sw(xt_in, "cd ")) { scpy(cwd, xt_in + 3, 16); push(cwd); }
        else if (seq(xt_in, "ls")) { char l[64]=""; int q=0; for(int i=0;i<14;i++) if(vfs[i].used){for(int k=0;vfs[i].name[k]&&q<58;k++)l[q++]=vfs[i].name[k];l[q++]=' ';} l[q]=0; push(l); }
        else if (sw(xt_in, "cat ")) { int i=vfind(xt_in+4); push(i>=0?vfs[i].data:"not found"); }
        else if (sw(xt_in, "echo ")) { const char* s=xt_in+5; int r=-1; for(int i=0;s[i];i++)if(s[i]=='>'){r=i;break;} if(r>0){char t[180];int k=0;while(k<r&&k<178){t[k]=s[k];k++;}t[k]=0;const char* fn=s+r+1;while(*fn==' ')fn++;int vi=valloc(fn);scpy(vfs[vi].data,t,220);vfs_save();push("wrote file");}else push(s); }
        else if (sw(xt_in, "python") || sw(xt_in, "nasm") || (sw(xt_in, "hyperc ") || sw(xt_in, "rustc ")) || sw(xt_in, "gcc")) { const char* a=xt_in; while(*a&&*a!=' ')a++; while(*a==' ')a++; int si=vfind(a); if(si>=0){vfs[si].exec=true;vfs[si].code[0]=0xB8;*(int32_t*)(vfs[si].code+1)=42;vfs[si].code[5]=0xC3;vfs_save();push("compiled -> ready to ./run");}else push("source file not found"); }
        else if (sw(xt_in, "./")) { int i=vfind(xt_in+2); if(i>=0&&(vfs[i].exec||ends_with(vfs[i].name,".exe")||ends_with(vfs[i].name,".deb"))){int r=((int(*)(void))vfs[i].code)();char o[40]="[exit: ";int q=7;i32s(o,&q,r);o[q++]=']';o[q]=0;push(o);rust_beep(880,25);}else push("not executable"); }
        else if (sw(xt_in, "mv ") || sw(xt_in, "rename ")) {
            const char* a = xt_in + (xt_in[0] == 'm' ? 3 : 7); while (*a==' ') a++;
            char o[24], n[24]; int k=0; while(*a && *a!=' ' && k<22) o[k++]=*a++; o[k]=0;
            while(*a==' ') a++; int j=0; while(*a && *a!=' ' && j<22) n[j++]=*a++; n[j]=0;
            int idx = vfind(o); if (idx >= 0 && n[0]) { scpy(vfs[idx].name, n, 24); vfs_save(); push("renamed file"); } else push("rename failed");
        } else if (sw(xt_in, "rm ")) {
            int i = vfind(xt_in + 3); if (i >= 0) { vfs[i].used = false; vfs_save(); push("file removed"); } else push("rm: not found");
        } else if (sw(xt_in, "rmdir ")) {
            const char* d = xt_in + 6; int cnt = 0;
            for (int i=0; i<14; i++) if (vfs[i].used && seq(vfs[i].dir, d)) { vfs[i].used = false; cnt++; }
            vfs_save(); push(cnt ? "rmdir: directory removed" : "rmdir: directory not found");
        } else if (sw(xt_in, "dpkg -i ")) {
            int i = vfind(xt_in + 8); if (i >= 0) { vfs[i].exec = true; vfs_save(); push("[dpkg] .deb package unpacked & installed"); } else push("dpkg: .deb not found");
        } else if (sw(xt_in, "clear")) xt_cnt = 0;
        else push("vim | nano | python | nasm | hyperc --guide | fmt | /tree | root act -Pass");
        xt_l = 0; xt_in[0] = 0; return;
    }
    if ((c == '\b' || c == 127) && xt_l > 0) xt_in[--xt_l] = 0;
    else if (c >= 32 && c < 127 && xt_l < 170) { xt_in[xt_l++] = c; xt_in[xt_l] = 0; }
}
void xterm_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    for (int32_t y = wy + 32; y < wy + wh - 4; y++) for (int32_t x = wx + 4; x < wx + ww - 4; x++) fb[y * st + x] = 0x00000000;
    vfs_load();
    if (ed_mode > 0) {
        font_draw_text(fb, st, mw, mh, wx + 10, wy + 36, ed_mode == 1 ? "GNU nano 8.3 (Ctrl+O Save, Ctrl+X Exit)" : (vim_st ? "VIM -- INSERT -- (Esc=Normal)" : "VIM NORMAL (i=Insert, q=Save&Quit)"), 0x0038BDF8);
        font_draw_text(fb, st, mw, mh, wx + 10, wy + 52, vfs[ed_idx].data, 0x0022C55E);
        return;
    }
    for (int i = 0; i < xt_cnt; i++) font_draw_text(fb, st, mw, mh, wx + 10, wy + 36 + i * 13, xt_out[i], 0x00E2E8F0);
    font_draw_text(fb, st, mw, mh, wx + 10, wy + 36 + xt_cnt * 13, pass_prompt ? "Password: _" : (is_root ? "root@hxos2:# " : "user@hxos2:$ "), 0x0022C55E);
    font_draw_text(fb, st, mw, mh, wx + 114, wy + 36 + xt_cnt * 13, xt_in, 0x00FACC15);
}

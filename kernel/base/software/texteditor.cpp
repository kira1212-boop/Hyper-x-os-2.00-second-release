#include <stdint.h>
extern void font_draw_text(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t x, int32_t y, const char* s, uint32_t c);
extern "C" int hxfs_add_entry(const char* name, const char* content, bool is_dir);
static char fn[20] = "PROG.HC", body[120] = "SAY \"HELLO RING 0\"";
static int fn_l = 7, bd_l = 18, ed_fn = 0;
static void box(uint32_t* fb, uint32_t st, int32_t sx, int32_t sy, int32_t w, int32_t h, uint32_t col) {
    for (int32_t y=sy; y<sy+h; y++) for (int32_t x=sx; x<sx+w; x++) fb[y*st+x]=col;
}
void texteditor_on_key(char c) {
    char* b = ed_fn ? fn : body; int* l = ed_fn ? &fn_l : &bd_l; int mx = ed_fn ? 18 : 110;
    if (c=='\b'||c==127) { if (*l>0) b[--(*l)]=0; }
    else if (c>=32 && c<127 && *l<mx) { b[(*l)++]=c; b[*l]=0; }
}
void texteditor_draw(uint32_t* fb, uint32_t st, uint32_t mw, uint32_t mh, int32_t wx, int32_t wy, int32_t ww, int32_t wh) {
    box(fb,st,wx+12,wy+38,140,22,ed_fn?0x00FEF08A:0x00FFFFFF); font_draw_text(fb,st,mw,mh,wx+18,wy+45,fn,0x000F172A);
    box(fb,st,wx+160,wy+38,70,22,0x00059669); font_draw_text(fb,st,mw,mh,wx+172,wy+45,"SAVE",0x00FFFFFF);
    box(fb,st,wx+12,wy+66,ww-24,wh-78,0x00FFFFFF); font_draw_text(fb,st,mw,mh,wx+18,wy+76,body,0x00111827);
}
bool texteditor_on_click(int32_t cx, int32_t cy, int32_t wx, int32_t wy) {
    if (cy>=wy+38 && cy<=wy+60 && cx>=wx+12 && cx<=wx+152) { ed_fn=1; return true; }
    if (cy>=wy+38 && cy<=wy+60 && cx>=wx+160 && cx<=wx+230) { hxfs_add_entry(fn,body,false); ed_fn=0; return true; }
    ed_fn=0; return true;
}
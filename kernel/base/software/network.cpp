#include <stdint.h>
extern void font_draw_text(uint32_t*,uint32_t,uint32_t,uint32_t,int32_t,int32_t,const char*,uint32_t);
extern "C" int net_e1000_init(void); extern "C" int net_dhcp_discover(void); extern "C" int net_real_ping_gw(void);
extern "C" int net_ping_host(const char*, uint8_t*);
extern "C" void net_set_ipv4(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
static int sel=0, fld=0, nl=8, pl=0; static char ssid[32]="HOME-LAN", pass[32]="", st_msg[46]="READY: CLICK DHCP AUTO OR PING GOOGLE";
static void box(uint32_t* f,uint32_t s,int32_t x,int32_t y,int32_t w,int32_t h,uint32_t c){for(int32_t yy=y;yy<y+h;yy++)for(int32_t xx=x;xx<x+w;xx++)f[yy*s+xx]=c;}
static void u8s(char* o,int* p,uint8_t v){if(v>=100)o[(*p)++]='0'+v/100;if(v>=10)o[(*p)++]='0'+(v/10)%10;o[(*p)++]='0'+v%10;}
void netmgr_on_key(char c){char* b=fld?pass:ssid;int* l=fld?&pl:&nl;if((c=='\b'||c==127)&&*l>0)b[--(*l)]=0;else if(c>=32&&c<127&&*l<24){b[(*l)++]=c;b[*l]=0;}}
void netmgr_draw(uint32_t* fb,uint32_t st,uint32_t mw,uint32_t mh,int32_t wx,int32_t wy,int32_t ww,int32_t wh){
    int up=net_e1000_init(); font_draw_text(fb,st,mw,mh,wx+12,wy+36,up?"INTEL E1000/I219 NIC: ONLINE":"NIC NOT FOUND",up?0x00059669:0x00DC2626);
    const char* pr[4]={"1. HOME 192.168.1.50 (GW .1)","2. HOME 192.168.0.50 (GW .1)","3. FIBER 10.0.0.50 (GW .1)","4. QEMU NAT 10.0.2.15 (GW .2)"};
    for(int i=0;i<4;i++){box(fb,st,wx+10,wy+56+i*22,ww-20,19,sel==i?0x00DBEAFE:0x00FFFFFF);font_draw_text(fb,st,mw,mh,wx+16,wy+61+i*22,pr[i],0x000F172A);}
    box(fb,st,wx+10,wy+150,175,20,fld==0?0x00FEF08A:0x00FFFFFF);font_draw_text(fb,st,mw,mh,wx+16,wy+156,nl?ssid:"NET NAME...",0x000F172A);
    box(fb,st,wx+192,wy+150,175,20,fld==1?0x00FEF08A:0x00FFFFFF);font_draw_text(fb,st,mw,mh,wx+198,wy+156,pl?pass:"PASSWORD...",0x000F172A);
    box(fb,st,wx+10,wy+176,105,22,0x00059669);font_draw_text(fb,st,mw,mh,wx+18,wy+183,"DHCP AUTO",0x00FFFFFF);
    box(fb,st,wx+121,wy+176,115,22,0x002563EB);font_draw_text(fb,st,mw,mh,wx+132,wy+183,"PING ROUTER",0x00FFFFFF);
    box(fb,st,wx+242,wy+176,125,22,0x00EA580C);font_draw_text(fb,st,mw,mh,wx+252,wy+183,"PING GOOGLE",0x00FFFFFF);
    box(fb,st,wx+10,wy+wh-26,ww-20,18,0x001E293B);font_draw_text(fb,st,mw,mh,wx+16,wy+wh-21,st_msg,0x0038BDF8);
}
void netmgr_on_click(int32_t cx,int32_t cy,int32_t wx,int32_t wy){
    auto s=[](const char* m){int i=0;while(m[i]&&i<44){st_msg[i]=m[i];i++;}st_msg[i]=0;};
    if(cy>=wy+56&&cy<=wy+144){sel=(cy-(wy+56))/22;if(sel==0)net_set_ipv4(192,168,1,50,192,168,1,1);else if(sel==1)net_set_ipv4(192,168,0,50,192,168,0,1);else if(sel==2)net_set_ipv4(10,0,0,50,10,0,0,1);else net_set_ipv4(10,0,2,15,10,0,2,2);s("SUBNET APPLIED!");}
    else if(cy>=wy+150&&cy<=wy+170)fld=(cx<wx+188)?0:1;
    else if(cy>=wy+176&&cy<=wy+198){
        if(cx<wx+118)s(net_dhcp_discover()>0?"DHCP IP ASSIGNED!":"NO DHCP SERVER");
        else if(cx<wx+238)s(net_real_ping_gw()>0?"ROUTER ONLINE!":"ROUTER UNREACHABLE");
        else{uint8_t ip[4]={0};int r=net_ping_host("google.com",ip);if(r>=0){char b[46]="GOOGLE.COM: ";int p=12;for(int i=0;i<4;i++){u8s(b,&p,ip[i]);if(i<3)b[p++]='.';}const char* t=r>0?" (PING OK)":" (DNS OK)";for(int k=0;t[k];k++)b[p++]=t[k];b[p]=0;s(b);}else s("GOOGLE.COM DNS FAILED");}
    }
}

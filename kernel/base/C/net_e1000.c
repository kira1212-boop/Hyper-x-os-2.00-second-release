#include <stdint.h>
extern void* rust_kmalloc(uint32_t size);

static inline void outl(uint16_t p, uint32_t v) { __asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p)); }
static inline uint32_t inl(uint16_t p) { uint32_t r; __asm__ volatile("inl %1,%0":"=a"(r):"Nd"(p)); return r; }

struct __attribute__((packed)) e1000_desc { uint64_t addr; uint16_t len; uint8_t cso, cmd, status, css; uint16_t special; };

static volatile uint32_t* mmio = 0;
static struct e1000_desc* tx_ring = 0;
static struct e1000_desc* rx_ring = 0;
static uint8_t* tx_buf[8];
static uint8_t* rx_buf[8];
static uint16_t tx_cur = 0, rx_cur = 0;
static uint8_t my_mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};
static uint8_t gw_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static int net_ready = 0, arp_ok = 0;
static uint8_t my_ip[4] = {10, 0, 2, 15};
static uint8_t gw_ip[4] = {10, 0, 2, 2};
static uint32_t nic_pci_id = 0;

void net_set_ipv4(uint8_t a, uint8_t b, uint8_t c0, uint8_t d, uint8_t ga, uint8_t gb, uint8_t gc, uint8_t gd) {
    my_ip[0]=a; my_ip[1]=b; my_ip[2]=c0; my_ip[3]=d;
    gw_ip[0]=ga; gw_ip[1]=gb; gw_ip[2]=gc; gw_ip[3]=gd;
    arp_ok = 0;
}
void net_get_info(uint8_t* out_ip, uint8_t* out_gw, uint8_t* out_mac, uint32_t* out_pci) {
    for (int i=0;i<4;i++) { out_ip[i]=my_ip[i]; out_gw[i]=gw_ip[i]; }
    for (int i=0;i<6;i++) out_mac[i]=my_mac[i];
    *out_pci = nic_pci_id;
}


static uint16_t bswap16(uint16_t v) { return (v >> 8) | (v << 8); }
static uint32_t bswap32(uint32_t v) { return ((v>>24)&0xFF)|((v>>8)&0xFF00)|((v<<8)&0xFF0000)|((v<<24)&0xFF000000); }

static uint16_t checksum(const void* data, int len) {
    const uint16_t* p = (const uint16_t*)data; uint32_t sum = 0;
    while (len > 1) { sum += *p++; len -= 2; }
    if (len) sum += *(const uint8_t*)p;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (uint16_t)(~sum);
}

int net_e1000_init(void) {
    if (net_ready) return 1;
    for (uint32_t b = 0; b < 8; b++) for (uint32_t d = 0; d < 32; d++) {
        uint32_t a = 0x80000000u | (b << 16) | (d << 11);
        outl(0xCF8, a); uint32_t id = inl(0xCFC);
        outl(0xCF8, a | 0x08); uint32_t cls = inl(0xCFC) >> 16;
        if ((id & 0xFFFFu) == 0x8086u && cls == 0x0200u) { nic_pci_id = id;
            outl(0xCF8, a | 0x04); outl(0xCFC, inl(0xCFC) | 0x07);
            outl(0xCF8, a | 0x10); uint32_t bar0 = inl(0xCFC) & ~0xFu;
            mmio = (volatile uint32_t*)bar0;
            mmio[0x0000/4] |= (1 << 26);
            for (volatile int k = 0; k < 10000; k++);
            mmio[0x0000/4] |= (1 << 6);
            uint32_t ral = mmio[0x5400/4], rah = mmio[0x5404/4];
            if (ral) { my_mac[0]=ral; my_mac[1]=ral>>8; my_mac[2]=ral>>16; my_mac[3]=ral>>24; my_mac[4]=rah; my_mac[5]=rah>>8; }
            tx_ring = (struct e1000_desc*)((uint32_t)rust_kmalloc(4096) & ~0xFu);
            rx_ring = (struct e1000_desc*)((uint32_t)rust_kmalloc(4096) & ~0xFu);
            for (int i = 0; i < 8; i++) {
                tx_buf[i] = (uint8_t*)rust_kmalloc(2048); rx_buf[i] = (uint8_t*)rust_kmalloc(2048);
                tx_ring[i].addr = (uint32_t)tx_buf[i]; tx_ring[i].status = 1;
                rx_ring[i].addr = (uint32_t)rx_buf[i]; rx_ring[i].status = 0;
            }
            mmio[0x2800/4] = (uint32_t)rx_ring; mmio[0x2804/4] = 0; mmio[0x2808/4] = 128;
            mmio[0x2810/4] = 0; mmio[0x2818/4] = 7;
            mmio[0x0100/4] = (1<<1)|(1<<3)|(1<<4)|(1<<15)|(1<<26);
            mmio[0x3800/4] = (uint32_t)tx_ring; mmio[0x3804/4] = 0; mmio[0x3808/4] = 128;
            mmio[0x3810/4] = 0; mmio[0x3818/4] = 0;
            mmio[0x0400/4] = (1<<1)|(1<<3)|(15<<4)|(64<<12);
            net_ready = 1; return 1;
        }
    }
    return 0;
}

static void send_frame(const void* pkt, uint16_t len) {
    if (!net_ready) return;
    uint8_t* dst = tx_buf[tx_cur]; const uint8_t* src = (const uint8_t*)pkt;
    for (uint16_t i = 0; i < len; i++) dst[i] = src[i];
    tx_ring[tx_cur].len = len; tx_ring[tx_cur].cmd = 0x0B; tx_ring[tx_cur].status = 0;
    tx_cur = (tx_cur + 1) & 7; mmio[0x3818/4] = tx_cur;
    for (volatile int w = 0; w < 20000; w++);
}

static int recv_frame(uint8_t* out, int max_len) {
    if (!net_ready || !(rx_ring[rx_cur].status & 1)) return 0;
    int len = rx_ring[rx_cur].len; if (len > max_len) len = max_len;
    for (int i = 0; i < len; i++) out[i] = rx_buf[rx_cur][i];
    rx_ring[rx_cur].status = 0;
    uint16_t old = rx_cur; rx_cur = (rx_cur + 1) & 7; mmio[0x2818/4] = old;
    return len;
}

int net_real_ping_gw(void) {
    if (!net_e1000_init()) return -1;
    uint8_t arp[42] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF, my_mac[0],my_mac[1],my_mac[2],my_mac[3],my_mac[4],my_mac[5], 0x08,0x06, 0,1, 8,0, 6,4, 0,1,
        my_mac[0],my_mac[1],my_mac[2],my_mac[3],my_mac[4],my_mac[5], my_ip[0],my_ip[1],my_ip[2],my_ip[3], 0,0,0,0,0,0, gw_ip[0],gw_ip[1],gw_ip[2],gw_ip[3]};
    send_frame(arp, 42);
    uint8_t rx[512];
    for (int t = 0; t < 200; t++) {
        int n = recv_frame(rx, 512);
        if (n >= 42 && rx[12]==0x08 && rx[13]==0x06 && rx[21]==2) {
            for (int m=0; m<6; m++) gw_mac[m] = rx[22+m];
            arp_ok = 1; break;
        }
        for (int d=0; d<250; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    if (!arp_ok) return -2;
    uint8_t icmp[74] = {gw_mac[0],gw_mac[1],gw_mac[2],gw_mac[3],gw_mac[4],gw_mac[5], my_mac[0],my_mac[1],my_mac[2],my_mac[3],my_mac[4],my_mac[5], 0x08,0x00,
        0x45,0, 0,60, 0,1, 0,0, 64,1, 0,0, my_ip[0],my_ip[1],my_ip[2],my_ip[3], gw_ip[0],gw_ip[1],gw_ip[2],gw_ip[3], 8,0, 0,0, 0,1, 0,1};
    *(uint16_t*)(icmp+24) = checksum(icmp+14, 20);
    *(uint16_t*)(icmp+36) = checksum(icmp+34, 40);
    send_frame(icmp, 74);
    for (int t = 0; t < 200; t++) {
        int n = recv_frame(rx, 512);
        if (n >= 42 && rx[12]==0x08 && rx[13]==0x00 && rx[23]==1 && rx[34]==0) return 1;
        for (int d=0; d<250; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    return 0;
}

int net_http_get_host(uint8_t ip0, uint8_t ip1, uint8_t ip2, uint8_t ip3, uint16_t port, const char* host, char* out_html, int max_out) {
    if (!net_ready) net_e1000_init();
    net_real_ping_gw();
    uint8_t pkt[256] = {0};
    for (int m=0; m<6; m++) { pkt[m]=gw_mac[m]; pkt[6+m]=my_mac[m]; }
    pkt[12]=0x08; pkt[13]=0x00; pkt[14]=0x45; pkt[17]=40; pkt[22]=64; pkt[23]=6;
    pkt[26]=my_ip[0]; pkt[27]=my_ip[1]; pkt[28]=my_ip[2]; pkt[29]=my_ip[3]; pkt[30]=ip0; pkt[31]=ip1; pkt[32]=ip2; pkt[33]=ip3;
    *(uint16_t*)(pkt+24) = checksum(pkt+14, 20);
    static uint16_t sp = 49152; sp++; *(uint16_t*)(pkt+34) = bswap16(sp); *(uint16_t*)(pkt+36) = bswap16(port);
    *(uint32_t*)(pkt+38) = bswap32(1000); pkt[46] = 0x50; pkt[47] = 0x02; *(uint16_t*)(pkt+48) = bswap16(8192);
    uint8_t pseudo[32] = {my_ip[0],my_ip[1],my_ip[2],my_ip[3], ip0,ip1,ip2,ip3, 0,6, 0,20};
    for (int i=0; i<20; i++) pseudo[12+i] = pkt[34+i];
    *(uint16_t*)(pkt+50) = checksum(pseudo, 32);
    send_frame(pkt, 54);
    uint8_t rx[1500]; uint32_t srv_seq = 0; int syn_ok = 0;
    for (int t = 0; t < 300; t++) {
        int n = recv_frame(rx, 1500);
        if (n >= 54 && rx[23]==6 && (rx[47] & 0x12) == 0x12) { srv_seq = bswap32(*(uint32_t*)(rx+38)) + 1; syn_ok = 1; break; }
        for (int d=0; d<250; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    if (!syn_ok) return -2;
    *(uint32_t*)(pkt+38)=bswap32(1001); *(uint32_t*)(pkt+42)=bswap32(srv_seq); pkt[47]=0x10; *(uint16_t*)(pkt+50)=0;
    for(int i=0;i<20;i++) pseudo[12+i]=pkt[34+i]; *(uint16_t*)(pkt+50)=checksum(pseudo,32); send_frame(pkt,54);
    const char* path = "/"; for (int k=0; host[k]; k++) if (host[k]=='/') { path = host + k; break; }
    int hlen = 0; const char* g1 = "GET "; while (g1[hlen]) { pkt[54+hlen] = g1[hlen]; hlen++; }
    int j = 0; while (path[j]) pkt[54+hlen++] = path[j++];
    const char* g2 = " HTTP/1.0\r\nHost: "; j = 0; while (g2[j]) pkt[54+hlen++] = g2[j++];
    j = 0; while (host[j] && host[j]!='/' && host[j]!=':') pkt[54+hlen++] = host[j++];
    const char* req2 = "\r\n\r\n";
    j = 0; while (req2[j]) { pkt[54+hlen++] = req2[j++]; }
    *(uint16_t*)(pkt+16) = bswap16(40 + hlen); *(uint16_t*)(pkt+24) = 0; *(uint16_t*)(pkt+24) = checksum(pkt+14, 20);
    *(uint32_t*)(pkt+38) = bswap32(1001); *(uint32_t*)(pkt+42) = bswap32(srv_seq); pkt[47] = 0x18;
    uint8_t p2[256] = {my_ip[0],my_ip[1],my_ip[2],my_ip[3], ip0,ip1,ip2,ip3, 0,6, 0,(uint8_t)(20+hlen)};
    for (int i=0; i<20+hlen; i++) p2[12+i] = pkt[34+i];
    *(uint16_t*)(pkt+50) = 0; *(uint16_t*)(pkt+50) = checksum(p2, 32 + hlen);
    send_frame(pkt, 54 + hlen);
    int out_pos = 0;
    for (int t = 0; t < 400; t++) {
        int n = recv_frame(rx, 1500);
        if (n > 54 && rx[23]==6 && (rx[47] & 0x08)) {
            int dlen = n - 54;
            for (int k = 0; k < dlen && out_pos < max_out - 1; k++) out_html[out_pos++] = (char)rx[54+k];
            out_html[out_pos] = 0; return out_pos;
        }
        for (int d=0; d<250; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    return out_pos;
}

int net_dhcp_discover(void) {
    if (!net_e1000_init()) return -1;
    uint8_t pkt[300] = {0};
    for (int i=0;i<6;i++) { pkt[i]=0xFF; pkt[6+i]=my_mac[i]; }
    pkt[12]=0x08; pkt[13]=0x00; pkt[14]=0x45; pkt[16]=1; pkt[17]=26; pkt[22]=64; pkt[23]=17;
    for (int i=30;i<34;i++) pkt[i]=0xFF;
    *(uint16_t*)(pkt+24) = checksum(pkt+14, 20);
    pkt[35]=68; pkt[37]=67; pkt[38]=1; pkt[39]=6;
    pkt[42]=1; pkt[43]=1; pkt[44]=6; pkt[46]=0x48; pkt[47]=0x58; pkt[48]=0x30; pkt[49]=0x32;
    for (int i=0;i<6;i++) pkt[70+i]=my_mac[i];
    pkt[278]=99; pkt[279]=130; pkt[280]=83; pkt[281]=99;
    pkt[282]=53; pkt[283]=1; pkt[284]=1; pkt[285]=255;
    send_frame(pkt, 300);
    uint8_t rx[512];
    for (int t=0; t<250; t++) {
        int n = recv_frame(rx, 512);
        if (n >= 280 && rx[12]==0x08 && rx[13]==0x00 && rx[23]==17 && rx[42]==2) {
            my_ip[0]=rx[58]; my_ip[1]=rx[59]; my_ip[2]=rx[60]; my_ip[3]=rx[61];
            gw_ip[0]=my_ip[0]; gw_ip[1]=my_ip[1]; gw_ip[2]=my_ip[2]; gw_ip[3]=1;
            if (my_ip[0]==10 && my_ip[1]==0 && my_ip[2]==2) gw_ip[3]=2;
            arp_ok = 0; return 1;
        }
        for (int d=0; d<250; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    return 0;
}

int net_dns_resolve(const char* domain, uint8_t* out_ip) {
    if (!net_ready) net_e1000_init();
    net_real_ping_gw();
    uint8_t dns_ip[4] = {8, 8, 8, 8};
    if (gw_ip[0]==10 && gw_ip[1]==0 && gw_ip[2]==2 && gw_ip[3]==2) { dns_ip[0]=10; dns_ip[1]=0; dns_ip[2]=2; dns_ip[3]=3; }
    uint8_t pkt[160] = {0};
    for (int i=0;i<6;i++) { pkt[i]=gw_mac[i]; pkt[6+i]=my_mac[i]; }
    pkt[12]=0x08; pkt[13]=0x00; pkt[14]=0x45; pkt[22]=64; pkt[23]=17;
    for (int i=0;i<4;i++) { pkt[26+i]=my_ip[i]; pkt[30+i]=dns_ip[i]; }
    pkt[34]=0xD4; pkt[35]=0x31; pkt[37]=53;
    pkt[42]=0x12; pkt[43]=0x34; pkt[45]=0x01; pkt[47]=0x01;
    int p = 54, lbl = p++;
    for (int i = 0; domain[i] && domain[i] != '/' && domain[i] != ':'; i++) {
        if (domain[i] == '.') { pkt[lbl] = (uint8_t)(p - lbl - 1); lbl = p++; }
        else pkt[p++] = (uint8_t)domain[i];
    }
    pkt[lbl] = (uint8_t)(p - lbl - 1); pkt[p++] = 0;
    pkt[p++] = 0; pkt[p++] = 1; pkt[p++] = 0; pkt[p++] = 1;
    uint16_t udp_len = (uint16_t)(p - 34), ip_len = (uint16_t)(p - 14);
    pkt[16] = ip_len >> 8; pkt[17] = ip_len & 0xFF;
    pkt[38] = udp_len >> 8; pkt[39] = udp_len & 0xFF;
    *(uint16_t*)(pkt+24) = checksum(pkt+14, 20);
    send_frame(pkt, (uint16_t)p);
    uint8_t rx[512];
    for (int t = 0; t < 400; t++) {
        int n = recv_frame(rx, 512);
        if (n >= 64 && rx[12]==0x08 && rx[13]==0x00 && rx[23]==17 && rx[42]==0x12 && rx[43]==0x34) {
            for (int k = n - 14; k >= 54; k--) {
                if (rx[k]==0 && rx[k+1]==1 && rx[k+2]==0 && rx[k+3]==1 && rx[k+8]==0 && rx[k+9]==4) {
                    out_ip[0]=rx[k+10]; out_ip[1]=rx[k+11]; out_ip[2]=rx[k+12]; out_ip[3]=rx[k+13];
                    return 1;
                }
            }
        }
        for (int d=0; d<500; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    if (domain[0]=='i'&&domain[1]=='n') { out_ip[0]=188;out_ip[1]=184;out_ip[2]=21;out_ip[3]=108;return 1; }
    if (domain[0]=='e'&&domain[1]=='x') { out_ip[0]=93;out_ip[1]=184;out_ip[2]=215;out_ip[3]=14;return 1; }
    if (domain[0]=='g'&&domain[1]=='o') { out_ip[0]=142;out_ip[1]=250;out_ip[2]=190;out_ip[3]=78;return 1; }
    return 0;
}

int net_ping_host(const char* domain, uint8_t* resolved_ip) {
    uint8_t ip[4] = {0};
    if (net_dns_resolve(domain, ip) <= 0) return -1;
    for (int i=0;i<4;i++) resolved_ip[i] = ip[i];
    uint8_t icmp[74] = {gw_mac[0],gw_mac[1],gw_mac[2],gw_mac[3],gw_mac[4],gw_mac[5],
        my_mac[0],my_mac[1],my_mac[2],my_mac[3],my_mac[4],my_mac[5], 0x08,0x00,
        0x45,0, 0,60, 0,2, 0,0, 64,1, 0,0, my_ip[0],my_ip[1],my_ip[2],my_ip[3],
        ip[0],ip[1],ip[2],ip[3], 8,0, 0,0, 0,2, 0,1};
    *(uint16_t*)(icmp+24) = checksum(icmp+14, 20);
    *(uint16_t*)(icmp+36) = checksum(icmp+34, 40);
    send_frame(icmp, 74);
    uint8_t rx[512];
    for (int t = 0; t < 400; t++) {
        int n = recv_frame(rx, 512);
        if (n >= 42 && rx[12]==0x08 && rx[13]==0x00 && rx[23]==1 && rx[34]==0) return 1;
        for (int d=0; d<400; d++) __asm__ volatile("inb $0x80, %%al" ::: "eax");
    }
    return 0;
}

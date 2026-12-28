/* Local Discord scope for GoodbyeDPI 0.2.3rc3. Unrelated traffic must pass unchanged. */
#pragma once
#include <stdint.h>
#include "blackwhitelist.h"

/* Keep ACKs, bulk transfers, games, QUIC, voice and video out of the queue.
   Only the initial TLS record or a DNS question / resolver reply can be selected. */
#define DISCORD_TLS_FILTER "(!impostor and !loopback and outbound and tcp and tcp.DstPort == 443 and tcp.PayloadLength >= 44 and tcp.Payload16[0] == 0x1603 and tcp.Payload[5] == 1)"
#define QUAD_DNS_FILTER " or (!impostor and !loopback and udp and udp.PayloadLength >= 17 and udp.Payload16[2] == 1 and ((outbound and udp.DstPort == 53 and udp.Payload[2] < 128) or (inbound and udp.SrcPort == 9953 and (ip.SrcAddr == 9.9.9.10 or ipv6.SrcAddr == 2620:fe::10) and udp.Payload[2] >= 128)))"
#define DISCORD_DNS_FILTER " or (!impostor and !loopback and udp and udp.PayloadLength >= 17 and udp.Payload16[2] == 1 and ((outbound and udp.DstPort == 53 and udp.Payload[2] < 128) or (inbound and udp.SrcPort == 1253 and (ip.SrcAddr == 77.88.8.8 or ipv6.SrcAddr == 2a02:6b8::feed:0ff) and udp.Payload[2] >= 128)))"

/* Decode exactly one ordinary DNS question. Do not follow compression pointers,
   guess a host from arbitrary data or edit malformed or non-matching packets. */
static int discord_question(const void *buf, unsigned n) {
    const uint8_t *p = (const uint8_t*)buf;
    unsigned i=12, k=0;
    char name[254];
    if (!buf || n<17 || (p[2]&0x78) || p[4] || p[5]!=1) return 0;
    while (i<n && p[i]) {
        unsigned size=p[i++];
        if (size>63 || size>n-i || k+(k!=0)+size>253) return 0;
        if (k) name[k++]='.';
        while (size--) {
            uint8_t c=p[i++];
            if (c>='A' && c<='Z') c+='a'-'A';
            if (!(c>='a' && c<='z') && !(c>='0' && c<='9') && c!='-' && c!='_') return 0;
            name[k++]=(char)c;
        }
    }
    if (!k || i+5>n || p[i]!=0 || p[i+3]!=0 || p[i+4]!=1) return 0;
    name[k]=0;
    return blackwhitelist_check_hostname(name,k);
}

/* Follow TLS lengths to the SNI extension. Unknown/hidden names pass through. */
static int get_discord_sni(const char *input, unsigned n, char **host, unsigned *length) {
    const uint8_t *p=(const uint8_t*)input;
    if (n < 44 || p[0]!=22 || p[1]!=3 || p[5]!=1 || p[43]>32) return 0;
    unsigned pos=44+p[43];
    if (pos+2>n) return 0;
    pos+=2+((unsigned)p[pos]<<8)+p[pos+1];
    if (pos>=n) return 0;
    pos+=1+p[pos];
    if (pos+2>n) return 0;
    unsigned end=pos+2+((unsigned)p[pos]<<8)+p[pos+1];
    if (end>n) end=n;
    pos+=2;
    while (pos+4<=end) {
        unsigned type=((unsigned)p[pos]<<8)+p[pos+1];
        unsigned len=((unsigned)p[pos+2]<<8)+p[pos+3];
        pos+=4;
        if (pos+len>end) return 0;
        if (type==0) {
            if (len<6 || p[pos+2]!=0 || ((unsigned)p[pos]<<8)+p[pos+1]+2!=len) return 0;
            unsigned bytes=((unsigned)p[pos+3]<<8)+p[pos+4];
            if (bytes+5!=len || bytes>253 || bytes<3) return 0;
            for (unsigned j=0;j<bytes;j++) {
                unsigned c=p[pos+5+j];
                if (!(c>='a' && c<='z') && !(c>='A' && c<='Z') &&
                    !(c>='0' && c<='9') && c!='-' && c!='.') return 0;
            }
            *host=(char*)p+pos+5;
            *length=bytes;
            return 1;
        }
        pos+=len;
    }
    return 0;
}



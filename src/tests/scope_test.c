#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include "windivert.h"
#include "goodbyedpi.h"
#include "dnsredir.h"
#include "discord_scope.h"
static unsigned checks;
#define TEST(c) do { checks++; if (!(c)) { printf("line %d: %s\n", __LINE__, #c); exit(1); } } while (0)
int main(int argc, char **argv) {
    char filter[]=DISCORD_TLS_FILTER DISCORD_DNS_FILTER;
    const char *error=NULL;
    UINT pos=0;
    if (!WinDivertHelperCompileFilter(filter,WINDIVERT_LAYER_NETWORK,NULL,0,&error,&pos)) {
        printf("Filter error: %s (%u)\n",error,pos); return 1;
    }
    TEST(WinDivertHelperCompileFilter(DISCORD_TLS_FILTER QUAD_DNS_FILTER,WINDIVERT_LAYER_NETWORK,NULL,0,&error,&pos));
    const int only=argc==2 && strcmp(argv[1],"--roblox")==0;
    const int combined=argc==2 && strcmp(argv[1],"--combined")==0;
    TEST(blackwhitelist_load_list(only?"roblox.txt":combined?"discord-roblox.txt":"discord.txt"));
    const char *robloxHosts[]={"roblox.com","www.roblox.com","clientsettingscdn.roblox.com","clientsettings.roblox.com","apis.roblox.com","gamejoin.roblox.com","auth.roblox.com","ASSETDELIVERY.ROBLOX.COM","notroblox.com","roblox.com.example.com","rbxcdn.com","setup.rbxcdn.com","example.com"};
    for(unsigned i=0;i<sizeof(robloxHosts)/sizeof(*robloxHosts);i++){
        const char *h=robloxHosts[i];
        const int match=(only||combined) && (i<8||i==10||i==11);
        TEST(blackwhitelist_check_hostname(h,strlen(h))==match);
        unsigned char q[512]={0};unsigned k=12;q[5]=1;
        while(*h){
            unsigned l=(unsigned)strcspn(h,".");
            q[k++]=l;memcpy(q+k,h,l);k+=l;h+=l;if(*h)++h;
        }
        k++;q[k+1]=1;q[k+3]=1;k+=4;
        TEST(discord_question(q,k)==match);
    }
    const char *names[]={"discord.com","canary.discord.com","ptb.discord.com","updates.discord.com","gateway.discord.gg","cdn.discordapp.com","MeDia.DiscordAPP.net","update.discord.com","discord.media","voice.discord.media","discord-attachments-uploads-prd.storage.googleapis.com","example.com","notdiscord.com","discord.com.invalid","googleapis.com","storage.googleapis.com","discord.gg.example.org","otherdiscordapp.com","discord.app","discord","x.example"};
    for (unsigned i=0;i<sizeof(names)/sizeof(*names);i++){
        unsigned k=12, L=(unsigned)strlen(names[i]);
        unsigned char q[512]={0}; q[5]=1; q[0]=5;
        const char *c=names[i];
        while(*c) {
            unsigned l=(unsigned)strcspn(c,".");
            q[k++]=l; memcpy(q+k,c,l);k+=l;c+=l;if(*c)c++;
        }
        k++; q[k+1]=1;q[k+3]=1;k+=4;
        TEST(discord_question(q,k)==(!only && i<11));
        for(unsigned z=0;z<k;z++) TEST(!discord_question(q,z));
        q[2]=0x81; TEST(discord_question(q,k)==(!only && i<11));
        q[12]=0xc0; TEST(!discord_question(q,k));
        unsigned char h[512]={0};h[0]=22;h[1]=3;h[2]=1;h[5]=1;
        h[45]=2;h[48]=1;h[51]=9+L;h[55]=5+L;h[57]=3+L;h[60]=L; memcpy(h+61,names[i],L);
        char *host=NULL; unsigned len=0;
        TEST(get_discord_sni((char*)h,61+L,&host,&len));
        TEST(blackwhitelist_check_hostname(host,len)==(!only && i<11));
        for(unsigned z=0;z<61+L;z++) TEST(!get_discord_sni((char*)h,z,&host,&len));
    }
    /* 2.6 list additions: Discord short links/status and the Roblox login captcha. */
    const char *discordExtra[]={"dis.gd","discordstatus.com","status.discordstatus.com","discord.gift","discord.new","discord.dev","discord.co","discord.store"};
    for(unsigned i=0;i<sizeof(discordExtra)/sizeof(*discordExtra);i++)
        TEST(blackwhitelist_check_hostname(discordExtra[i],strlen(discordExtra[i]))==!only);
    const char *robloxExtra[]={"roblox-api.arkoselabs.com","arkoselabs.com","ecsv2.rbxtrk.com","robloxlabs.com"};
    for(unsigned i=0;i<sizeof(robloxExtra)/sizeof(*robloxExtra);i++)
        TEST(blackwhitelist_check_hostname(robloxExtra[i],strlen(robloxExtra[i]))==(only||combined));
    WINDIVERT_ADDRESS a={0}; a.Outbound=1;
    unsigned char pkt[1500]={0}; pkt[0]=0x45;pkt[2]=5;pkt[3]=220;pkt[8]=64;pkt[9]=6;pkt[22]=1;pkt[23]=187;pkt[32]=0x50;pkt[33]=0x10;
    pkt[40]=0x17;pkt[41]=3;pkt[42]=3;pkt[45]=1;
    TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    pkt[40]=0x16; TEST(WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    a.Outbound=0;TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));a.Outbound=1;
    pkt[22]=0;pkt[23]=80;TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    pkt[9]=17;pkt[24]=5;pkt[25]=200;pkt[32]=0;pkt[33]=1;
    pkt[22]=1;pkt[23]=187;TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    pkt[22]=0xc3;pkt[23]=0x55;TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    pkt[22]=0;pkt[23]=53;TEST(WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    a.Outbound=0;pkt[20]=4;pkt[21]=229;pkt[30]=128;TEST(!WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    pkt[12]=77;pkt[13]=88;pkt[14]=8;pkt[15]=8;TEST(WinDivertHelperEvalFilter(filter,pkt,1500,&a));
    uint32_t src[4]={123,0,0,0},dst[4]={567,0,0,0}; char dns[64]={0};conntrack_info_t out;
    TEST(dns_handle_outgoing(src,55,dst,53,dns,64,0));
    dns[2]=0x81; dns[1]=2;TEST(!dns_handle_incoming(src,55,dns,64,&out,0));
    dns[1]=0;TEST(dns_handle_incoming(src,55,dns,64,&out,0));
    TEST(out.dstip[0]==567&&out.dstport==53);
    TEST(!dns_handle_incoming(src,55,dns,64,&out,0));
    TEST(blackwhitelist_load_list("lovell:example.org,my.example.net"));
    TEST(blackwhitelist_check_hostname("sub.example.org",15));
    TEST(!blackwhitelist_check_hostname("example.net",11));
    TEST(!blackwhitelist_load_list("lovell:--malicious /"));
    printf("All %u scope checks passed.\n",checks);
    return 0;
}



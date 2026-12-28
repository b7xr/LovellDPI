#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include "windivert.h"
#include "lovell_apps.h"
int main(void) {
    WSADATA w; if (WSAStartup(MAKEWORD(2,2),&w)) return 1;
    SOCKET listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP), client=INVALID_SOCKET, server=INVALID_SOCKET;
    struct sockaddr_in addr={0},local={0};int len=sizeof(addr),ll=sizeof(local),result=1;
    addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(listener==INVALID_SOCKET || bind(listener,(struct sockaddr*)&addr,sizeof(addr)) ||
       getsockname(listener,(struct sockaddr*)&addr,&len) || listen(listener,1)) goto done;
    client=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(client==INVALID_SOCKET || connect(client,(struct sockaddr*)&addr,sizeof(addr)) ||
       getsockname(client,(struct sockaddr*)&local,&ll)) goto done;
    server=accept(listener,NULL,NULL);
    if(server==INVALID_SOCKET) goto done;
    wchar_t path[501];DWORD n=501;
    if(!QueryFullProcessImageNameW(GetCurrentProcess(),0,path,&n) || n>500) goto done;
    char encoded[2010];const char hex[]="0123456789ABCDEF";unsigned j=0;
    for(unsigned i=0;i<n;i++)for(int shift=12;shift>=0;shift-=4)encoded[j++]=hex[(path[i]>>shift)&15];
    for(int i=0;i<4;i++)encoded[j++]='0';encoded[j]=0;
    WINDIVERT_IPHDR ip={0};WINDIVERT_TCPHDR tcp={0};
    ip.SrcAddr=local.sin_addr.s_addr;ip.DstAddr=addr.sin_addr.s_addr;
    tcp.SrcPort=local.sin_port;tcp.DstPort=addr.sin_port;
    if(lovell_app_matches(&ip,NULL,&tcp)) goto done;
    if(!lovell_parse_apps(encoded) || !lovell_app_matches(&ip,NULL,&tcp)) goto done;
    lovell_app_count=0;
    if(lovell_parse_apps("0043003A005C0061002E006500780065") ||
       lovell_parse_apps("0043003A005C0061002E0065007800650000BAD")) goto done;
    result=0;puts("Local TCP owner matching and path validation passed.");
done:
    if(server!=INVALID_SOCKET) closesocket(server);
    if(client!=INVALID_SOCKET) closesocket(client);
    if(listener!=INVALID_SOCKET) closesocket(listener);
    WSACleanup();return result;
}


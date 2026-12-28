#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windns.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <atomic>
#pragma comment(lib, "dnsapi.lib")
#pragma comment(lib, "iphlpapi.lib")
namespace diag {
// Short, manual ICMP test to a chosen endpoint. This is not Discord call telemetry.
constexpr int total=25;
struct Sample {
 unsigned sent=0,received=0,ms=0;
 bool failed=false;
};
inline IPAddr lookup(const wchar_t* host){
 PDNS_RECORDW answer=nullptr;
 if(DnsQuery_W(host,DNS_TYPE_A,DNS_QUERY_STANDARD,nullptr,&answer,nullptr)!=0)return 0;
 IPAddr ip=0;
 for(auto rr=answer;rr;rr=rr->pNext){
    if(rr->wType!=DNS_TYPE_A)continue;
    IPAddr v=rr->Data.A.IpAddress;
    BYTE a=(BYTE)v,b=(BYTE)(v>>8);
    if(a==0||a==10||a==127||a>=224||(a==169&&b==254)||(a==192&&b==168)||
        (a==172&&b>=16&&b<=31)||(a==100&&b>=64&&b<=127))continue;
    ip=v;break;
 }
 if(answer)DnsRecordListFree(answer,DnsFreeRecordList);
 return ip;
}
inline IPAddr gateway(){
 MIB_IPFORWARDROW route{};
 if(GetBestRoute(0x01010101,0,&route)!=NO_ERROR||route.dwForwardType!=MIB_IPROUTE_TYPE_INDIRECT)return 0;
 IPAddr ip=route.dwForwardNextHop;
 BYTE a=(BYTE)ip;
 if(a==0||a==127||a>=224||ip==0xffffffff)return 0;
 return ip;
}
inline void measure(HWND hwnd,UINT message,const std::atomic<UINT>& token,UINT generation,unsigned target=0){
 auto post=[&](unsigned sent,unsigned got,unsigned time,unsigned last=0){
    LPARAM bits=((LPARAM)last<<32)|((LPARAM)sent<<24)|((LPARAM)got<<16)|(time&0xffff);
    if(token.load()==generation) PostMessageW(hwnd,message,generation,bits);
 };
 IPAddr ip=target==3?gateway():target==2?0x01010101:lookup(target==1?L"www.roblox.com":L"discord.com");
 if(!ip){post(0,0,0);return;}
 HANDLE channel=IcmpCreateFile();
 if(channel==INVALID_HANDLE_VALUE){post(0,0,0);return;}
 unsigned got=0,ms=0;
 for(unsigned i=0;i<total && token.load()==generation;i++){
    alignas(ICMP_ECHO_REPLY) BYTE reply[sizeof(ICMP_ECHO_REPLY)+128]{};
    BYTE probe[32]{};probe[0]=(BYTE)i;
    DWORD n=IcmpSendEcho(channel,ip,probe,sizeof(probe),nullptr,reply,sizeof(reply),1000);
    const auto r=(PICMP_ECHO_REPLY)reply;
    if(n && r->Status==IP_SUCCESS && r->Address==ip){++got;ms+=r->RoundTripTime;}
    // No replies can mean ICMP is unsupported. Do not label this as voice loss.
    if(i==4 && !got){post(0,0,0);break;}
    post(i+1,got,got?(ms+got/2)/got:0,n && r->Status==IP_SUCCESS && r->Address==ip?r->RoundTripTime+1:0);
    if(i+1<total)Sleep(200);
 }
 IcmpCloseHandle(channel);
}
}






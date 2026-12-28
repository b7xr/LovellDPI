#pragma once
#include <winhttp.h>
#include <string>
#include <array>
#include <thread>
#include <algorithm>
#include <utility>
#pragma comment(lib,"winhttp.lib")
namespace net {
struct Link { const wchar_t *title,*host,*path; };
static constexpr Link links[]={
 {L"Giriş sayfası",L"discord.com",L"/login"},
 {L"Uygulama API’si",L"discord.com",L"/api/v10/gateway"},
 {L"Canlı bağlantı",L"gateway.discord.gg",L"/?v=10&encoding=json"},
 {L"Güncellemeler",L"updates.discord.com",L"/distributions/app/manifests/latest?channel=stable&platform=win&arch=x64"},
 {L"Medya",L"cdn.discordapp.com",L"/embed/avatars/0.png"},
 {L"Discord PTB",L"ptb.discord.com",L"/login"},
 {L"PTB güncellemesi",L"updates.discord.com",L"/distributions/app/manifests/latest?channel=ptb&platform=win&arch=x64"},
 {L"Roblox web sitesi",L"www.roblox.com",L"/"},
 {L"Roblox başlatıcısı",L"clientsettingscdn.roblox.com",L"/v2/client-version/WindowsPlayer"},
 {L"Roblox Creator",L"create.roblox.com",L"/"}
};
constexpr unsigned count=sizeof(links)/sizeof(links[0]);
struct Result { bool ok=false; DWORD ms=0,status=0,error=0; };
using Results=std::array<Result,count>;
struct Internet {
 HINTERNET h;
 Internet(HINTERNET value=nullptr):h(value) {}
 Internet(const Internet&)=delete;
 Internet& operator=(const Internet&)=delete;
 ~Internet(){if(h) WinHttpCloseHandle(h);}
 operator HINTERNET() const {return h;}
};
inline Result check(unsigned i) {
 ULONGLONG start=GetTickCount64();
 DWORD status=0;
 auto done=[&](bool ok,DWORD e=0)->Result {return {ok,(DWORD)std::max<ULONGLONG>(1,GetTickCount64()-start),status,e};};
 if(i>=count) return done(false,ERROR_INVALID_PARAMETER);
 const auto &link=links[i];
 Internet session(WinHttpOpen(L"LovellDPI/2.3 (Windows connectivity test)", WINHTTP_ACCESS_TYPE_NO_PROXY, NULL,NULL,0));
 if(!session) return done(false,GetLastError());
 WinHttpSetTimeouts(session,3000,4000,4000,8500);
 DWORD one=1;
 WinHttpSetOption(session,WINHTTP_OPTION_CONNECT_RETRIES,&one,sizeof(one));
 Internet site(WinHttpConnect(session,link.host,INTERNET_DEFAULT_HTTPS_PORT,0));
 if(!site) return done(false,GetLastError());
 Internet req(WinHttpOpenRequest(site,L"GET",link.path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
 if(!req) return done(false,GetLastError());
 DWORD disabled=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
 if(!WinHttpSetOption(req,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled))) return done(false,GetLastError());
 if(i==2 && !WinHttpSetOption(req,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,NULL,0))return done(false,GetLastError());
 if(!WinHttpSendRequest(req,WINHTTP_NO_ADDITIONAL_HEADERS,0,WINHTTP_NO_REQUEST_DATA,0,0,0) ||
    !WinHttpReceiveResponse(req,NULL)) return done(false,GetLastError());
 DWORD len=sizeof(status);
 if(!WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&status,&len,NULL))return done(false,GetLastError());
 if(i==2) {
    if(status!=101) return done(false);
    Internet ws(WinHttpWebSocketCompleteUpgrade(req,0));
    if(!ws)return done(false,GetLastError());
    // The HTTP 101 upgrade is all the UI needs. No identify, account, or chat data.
    WinHttpWebSocketShutdown(ws,WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS,NULL,0);
    return done(true);
 }
 if(status!=200) return done(false);
 char buf[4096]; DWORD read=0;
 do {
    DWORD received=0;
    if(!WinHttpReadData(req,buf+read,sizeof(buf)-read,&received))return done(false,GetLastError());
    if(!received)break;
    read+=received;
    if(i==4 && read>=8)break;
    if(i!=1&&i!=4&&i!=8)break;
    if((i==1||i==8)&&std::string(buf,read).find(i==1?"gateway.discord.gg":"clientVersionUpload")!=std::string::npos)break;
 }while(read<sizeof(buf));
 if(read==0)return done(false,ERROR_INVALID_DATA);
 std::string data(buf,read);
 if(i==1 && data.find("gateway.discord.gg")==std::string::npos)return done(false,ERROR_INVALID_DATA);
 if(i==4 && (read<8 || memcmp(buf,"\x89PNG\r\n\x1a\n",8))) return done(false,ERROR_INVALID_DATA);
 if(i==8 && data.find("clientVersionUpload")==std::string::npos)return done(false,ERROR_INVALID_DATA);
 return done(true);
}
using Targets=std::array<bool,count>;
// Channel 0 checks both desktop clients, 1 stable only, 2 PTB only.
inline Targets required(bool discord,bool roblox,int channel){
 return {discord&&channel!=2,discord,discord,discord&&channel!=2,false,
         discord&&channel!=1,discord&&channel!=1,roblox,roblox,false};
}
inline Results probeTargets(const Targets& targets) {
 Results r{};
 std::array<std::thread,count> threads;
 for (unsigned i=0;i<count;++i) {
    if(!targets[i])continue;
    try { threads[i]=std::thread([&,i]{try{r[i]=check(i);}catch(...){r[i].error=ERROR_NOT_ENOUGH_MEMORY;}}); }
    catch(...){r[i].error=ERROR_NOT_ENOUGH_MEMORY;}
 }
 for(auto &t:threads) if(t.joinable()) t.join();
 return r;
}
inline Results all(){Targets t{};t.fill(true);return probeTargets(t);}
inline bool core(const Results &r,bool discord=true,bool roblox=true){
 auto t=required(discord,roblox,0);
 for(unsigned i=0;i<count;i++)if(t[i]&&!r[i].ok)return false;
 return discord||roblox;
}
enum class Verdict { Pass, Fail, Limited, Server };
// Targets whose host is discord.com: the "kusursuz" (flawless) criterion of the search.
inline Targets strictDiscord(const Targets& pending){
 Targets t{};
 for(unsigned i=0;i<count;i++)t[i]=pending[i]&&!wcscmp(links[i].host,L"discord.com");
 return t;
}
// A target passes with two successes in at most three rounds.
// ms (optional) receives the mean response time of every successful probe.
// With strict and perfect set, the strict targets are probed in all three rounds and
// *perfect tells whether every one of those probes succeeded.
template<class Probe> Verdict verify(Targets pending,Probe probe,DWORD* ms=nullptr,
                                     const Targets* strict=nullptr,bool* perfect=nullptr){
 if(ms)*ms=0;
 if(perfect)*perfect=false;
 if(std::none_of(pending.begin(),pending.end(),[](bool b){return b;}))return Verdict::Fail;
 const Targets wanted=pending;
 std::array<unsigned,count> hits{};
 ULONGLONG total=0,samples=0;
 for(unsigned round=0;round<3;++round){
    auto r=probe(pending,round);
    bool failed=false;
    for(unsigned i=0;i<count;i++)if(pending[i]){
       if(r[i].status==429)return Verdict::Limited;
       if(r[i].status>=500&&r[i].status<600)return Verdict::Server;
       if(r[i].ok){++hits[i];total+=r[i].ms;++samples;if(ms)*ms=(DWORD)(total/samples);}
       bool keep=strict&&perfect&&(*strict)[i];
       pending[i]=keep?round<2:hits[i]<2;
       if(hits[i]+2-round<2)failed=true;
    }
    if(failed)return Verdict::Fail;
    if(std::none_of(pending.begin(),pending.end(),[](bool b){return b;}))break;
 }
 for(unsigned i=0;i<count;i++)if(wanted[i]&&hits[i]<2)return Verdict::Fail;
 if(perfect){
    bool all=true;
    for(unsigned i=0;i<count;i++)if(strict&&(*strict)[i]&&wanted[i]&&hits[i]<3)all=false;
    *perfect=all;
 }
 return Verdict::Pass;
}
}



#pragma once
#include <winsvc.h>
#include <shlobj.h>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
#include <psapi.h>
#include <winternl.h>
#include <bcrypt.h>
#include <vector>
#include <memory>
#include <string>
#include <algorithm>
#include "network.hpp"
#include "tunnel.hpp"
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"psapi.lib")

namespace ctl {
using std::wstring;
// Files are installed and owned exclusively by Windows Installer.
inline wstring installDirectory(){
 wchar_t path[32768]{};
 DWORD n=GetModuleFileNameW(nullptr,path,(DWORD)std::size(path));
 if(!n || n>=std::size(path))return {};
 wstring exe(path,n);auto pos=exe.find_last_of(L"\\");
 if(pos==wstring::npos)return {};
 wstring moduleDir=exe.substr(0,pos);
 // A copied panel can still control the MSI-installed engine.
 if(GetFileAttributesW((moduleDir+L"\\LovellEngine.exe").c_str())!=INVALID_FILE_ATTRIBUTES)
    return moduleDir;
 wchar_t programFiles[MAX_PATH]{};
 if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROGRAM_FILES,nullptr,SHGFP_TYPE_CURRENT,programFiles))){
    wstring installed=wstring(programFiles)+L"\\LovellDPI";
    if(GetFileAttributesW((installed+L"\\LovellEngine.exe").c_str())!=INVALID_FILE_ATTRIBUTES)
       return installed;
 }
 return moduleDir;
}
const wstring dest=installDirectory();
const char *const shaDll="6110BFA44667405179C3E15E12AF1B62037E447ED59B054B19042032995E6C7E";
const char *const shaSys="E69B5BA3F0CD6CFB2983E442636E7F0B342B61B15264B0328317D4559C82CF50";
enum Code:DWORD { UNKNOWN_PROFILE=60001,INTEGRITY,NOT_READY,ROLLBACK,RETRY_LATER,NO_FILES,INVALID_ACTION };
struct Failure {DWORD code;};
[[noreturn]] void fail(DWORD c=GetLastError()){throw Failure{c?c:ERROR_GEN_FAILURE};}
struct Handle {
 HANDLE h;
 explicit Handle(HANDLE t):h(t){}
 Handle(const Handle&)=delete;
 ~Handle(){if(h && h!=INVALID_HANDLE_VALUE) CloseHandle(h);}
};
struct ServiceHandle {
 SC_HANDLE h;
 explicit ServiceHandle(SC_HANDLE value):h(value) {if(!h)fail();}
 ServiceHandle(const ServiceHandle&)=delete;
 ~ServiceHandle(){if(h)CloseServiceHandle(h);}
 operator SC_HANDLE()const{return h;}
};
// Reading a LocalSystem process handle can be denied. Fall back to the
// Windows statistics snapshot and retain only the service PID's working set.
DWORD workingSet(DWORD pid) {
 Handle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
 PROCESS_MEMORY_COUNTERS pmc{};
 if(proc.h && GetProcessMemoryInfo(proc.h,&pmc,sizeof(pmc))) return (DWORD)(pmc.WorkingSetSize/1024);
 auto sym=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQuerySystemInformation");
 decltype(&NtQuerySystemInformation) query{};memcpy(&query,&sym,sizeof(query));
 if(!query)return 0;
 ULONG n=0;query(SystemProcessInformation,nullptr,0,&n);
 if(!n || n>32*1024*1024)return 0;
 n+=65536;
 BYTE *data=(BYTE*)VirtualAlloc(nullptr,n,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
 if(!data)return 0;
 DWORD kib=0;
 if(query(SystemProcessInformation,data,n,nullptr)>=0){
    for(ULONG i=0;i+sizeof(SYSTEM_PROCESS_INFORMATION)<=n;){
       const auto p=(PSYSTEM_PROCESS_INFORMATION)(data+i);
       #ifdef __MINGW32__
       if((ULONG_PTR)p->UniqueProcessId==pid){kib=(DWORD)(p->VirtualMemoryCounters.WorkingSetSize/1024);break;}
#else
       if((ULONG_PTR)p->UniqueProcessId==pid){kib=(DWORD)(p->WorkingSetSize/1024);break;}
#endif
       if(!p->NextEntryOffset || p->NextEntryOffset>n-i)break;
       i+=p->NextEntryOffset;
    }
 }
 VirtualFree(data,0,MEM_RELEASE);
 return kib;
}
bool matches(const wchar_t* actual,const wstring& expected){
 if(!actual || dest.empty())return false;
 int a=0,b=0;
 auto argv=CommandLineToArgvW(actual,&a);
 auto want=CommandLineToArgvW(expected.c_str(),&b);
 bool ok=argv&&want&&a==b&&b>0;
 for(int i=0;ok&&i<b;i++)ok=CompareStringOrdinal(argv[i],-1,want[i],-1,TRUE)==CSTR_EQUAL;
 if(argv)LocalFree(argv);
 if(want)LocalFree(want);
 return ok;
}

constexpr auto serviceName=L"LovellDPI";
inline bool legacy=false;
inline wstring oldDir;
void detect(){
 legacy=false;
 ServiceHandle sc(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));
 auto a=OpenServiceW(sc,serviceName,SERVICE_QUERY_STATUS);
 if(a){CloseServiceHandle(a);return;}
 if(GetLastError()!=ERROR_SERVICE_DOES_NOT_EXIST)return;
 auto b=OpenServiceW(sc,L"GoodbyeDPI",SERVICE_QUERY_STATUS);
 if(!b)return;
 CloseServiceHandle(b);
 wchar_t path[MAX_PATH]={};
 if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROGRAM_FILES,nullptr,SHGFP_TYPE_CURRENT,path))){
   oldDir=wstring(path)+L"\\DiscordAnahtari";legacy=true;
 }
}
constexpr auto cancelName=L"Local\\LovellDPI.CancelFind.F7F3556F";
constexpr auto cancelled=60036UL,rateLimited=60037UL,serverDown=60038UL;
constexpr auto conflict=60030UL, noWinner=60031UL, noMore=60032UL;
// Profiles 0-4 are unchanged from 2.5 so saved slots keep their meaning.
// 5-7 follow the Turkish ISP results collected by SplitWire-Turkey and zapret
// (short fake TTL, split at the SNI) and the GoodbyeDPI master ClientHello fake.
constexpr const wchar_t *methods[]={L"Dengeli",L"SplitWire",L"Sıra numarası",L"Sağlama toplamı",L"Birleşik",
 L"Kısa TTL",L"SNI bölme",L"Tarayıcı taklidi"};
constexpr const wchar_t *args[]={L"-5 --set-ttl 7",L"-5 --set-ttl 5",L"-6",L"-7",L"-8",
 L"-5 --set-ttl 4",L"-5 --set-ttl 3 --frag-by-sni",
 L"-5 --set-ttl 4 --frag-by-sni --fake-with-sni www.google.com --fake-resend 2"};
constexpr const wchar_t *hints[]={L"-5 · TTL 7",L"-5 · TTL 5",L"-6 · yanlış SEQ",L"-7 · yanlış toplam",L"-8 · SEQ + toplam",
 L"-5 · TTL 4",L"-5 · TTL 3 · SNI",L"-5 · TTL 4 · ClientHello"};
constexpr int methodCount=(int)std::size(methods);
static_assert(std::size(args)==std::size(methods)&&std::size(hints)==std::size(methods),"profile tables");
// The 2.x GoodbyeDPI-Discord engine predates --frag-by-sni and --fake-with-sni.
constexpr int legacyMethods=6;
// Published LovellEngine 2.2 builds parse --frag-by-sni but not --fake-with-sni.
constexpr int oldEngineMethods=7;
inline bool oldEngine=false;
inline int methodLimit(){return legacy?legacyMethods:oldEngine?oldEngineMethods:methodCount;}
// "Otomatik bul" result: fastest passing profile and its mean response time.
constexpr DWORD noScore=MAXDWORD;
inline int foundMethod=-1;
inline DWORD foundMs=0;
inline bool foundPerfect=false;
// Profiles where discord.com answered every probe always rank above the others.
constexpr DWORD imperfect=1000000;
constexpr const wchar_t *dnsNames[]={L"Windows",L"Yandex",L"Quad9"};
constexpr const wchar_t *dnsArgs[]={L"",L" --dns-addr 77.88.8.8 --dns-port 1253 --dnsv6-addr 2a02:6b8::feed:0ff --dnsv6-port 1253",L" --dns-addr 9.9.9.10 --dns-port 9953 --dnsv6-addr 2620:fe::10 --dnsv6-port 9953"};
constexpr const wchar_t *files[]={L"",L"discord.txt",L"roblox.txt",L"discord-roblox.txt"};
constexpr const wchar_t *groups[]={L"Özel",L"Discord",L"Roblox",L"Discord + Roblox"};
struct Config {
 int mask=3,method=0,dns=1;
 wstring sites,apps;
 bool discord() const{return (mask&1)!=0;}
 bool roblox() const{return (mask&2)!=0;}
 bool operator==(const Config& o)const{return mask==o.mask&&method==o.method&&dns==o.dns&&sites==o.sites&&apps==o.apps;}
 bool operator!=(const Config& o)const{return !(*this==o);}
};
bool goodHost(const wstring& h){
 if(h.size()<4||h.size()>253||h.front()==L'.'||h.back()==L'.'||h.find(L'.')==wstring::npos)return false;
 unsigned size=0;wchar_t last=0;bool suffix=false;
 for(auto c:h){
   if(c==L'.'){if(!size||last==L'-')return false;size=0;suffix=false;}
   else{
     bool alpha=c>=L'a'&&c<=L'z';
     if(!alpha&&!(c>=L'0'&&c<=L'9')&&!(size&&c==L'-'))return false;
     if(++size>63)return false;
     suffix|=alpha;
   }
   last=c;
 }
 return size>=2 && suffix && last!=L'-';
}
bool validSites(const wstring& sites){
 if(sites.empty())return true;
 if(sites.size()>1024 || sites.back()==L',')return false;
 unsigned cnt=0;
 for(size_t pos=0;pos<sites.size();){
    auto end=sites.find(L',',pos);
    if(++cnt>16 || !goodHost(sites.substr(pos,end-pos)))return false;
    if(end==wstring::npos)break;
    pos=end+1;
 }
 return true;
}
// Each path is UTF-16 encoded as four hex digits per code unit, separated by 0000.
inline wstring encodeApps(const std::vector<wstring>& paths){
 const wchar_t hex[]=L"0123456789ABCDEF";wstring out;
 for(const auto& path:paths){
    for(wchar_t ch:path)for(int shift=12;shift>=0;shift-=4)out+=hex[(ch>>shift)&15];
    out+=L"0000";
 }
 return out;
}
inline std::vector<wstring> decodeApps(const wstring& encoded){
 std::vector<wstring> paths;wstring path;
 if(encoded.size()%4||encoded.size()>10020)return {};
 for(size_t i=0;i<encoded.size();i+=4){
    unsigned n=0;
    for(size_t j=0;j<4;j++){
       wchar_t c=encoded[i+j];unsigned v=c>=L'0'&&c<=L'9'?c-L'0':c>=L'A'&&c<=L'F'?c-L'A'+10:16;
       if(v>15)return {};n=n*16+v;
    }
    if(!n){
       if(path.size()<4||path.size()>500||path[1]!=L':'||path[2]!=L'\\'||
          path.size()<4||_wcsicmp(path.c_str()+path.size()-4,L".exe"))return {};
       paths.push_back(path);path.clear();if(paths.size()>5)return {};
    }else {if(n<32||n==L'"'||n==L'|')return {};path+=(wchar_t)n;}
 }
 if(!path.empty())return {};
 return paths;
}
bool valid(const Config& c){
 return c.mask>=0&&c.mask<=3&&(c.mask!=0||!c.sites.empty()||!c.apps.empty())&&c.method>=0&&c.method<methodLimit()&&c.dns>=0&&c.dns<3&&validSites(c.sites)&&(c.apps.empty()||(!legacy&&!decodeApps(c.apps).empty()))&&
     (!legacy||(c.mask>=1&&c.discord()&&c.dns!=2&&c.sites.empty()));
}
wstring serialize(const Config& c){
 if(!valid(c))return {};
 return std::to_wstring(c.mask)+std::to_wstring(c.method)+std::to_wstring(c.dns)+L"-"+c.sites+(c.apps.empty()?L"":L"~"+c.apps);
}
bool deserialize(const wstring& x,Config& c){
 if(x.size()<4||x[3]!=L'-')return false;
 auto sep=x.find(L'~',4);
 Config a{x[0]-L'0',x[1]-L'0',x[2]-L'0',x.substr(4,sep==wstring::npos?wstring::npos:sep-4),sep==wstring::npos?L"":x.substr(sep+1)};
 if(!valid(a))return false;
 c=a;return true;
}
wstring commandLine(const Config& c) {
 if(!valid(c))fail(INVALID_ACTION);
 const auto& directory=legacy?oldDir:dest;
 return L"\""+directory+(legacy?L"\\GoodbyeDPI-Discord.exe\" ":L"\\LovellEngine.exe\" ")+args[c.method]+(c.mask?L" --blacklist \""+directory+L"\\"+files[c.mask]+L"\"":L" --blacklist lovell:"+(c.sites.empty()?wstring(L"lovell.invalid"):c.sites))+
   (c.sites.empty()||!c.mask?L"":L" --blacklist lovell:"+c.sites)+(c.apps.empty()?L"":L" --lovell-apps "+c.apps)+dnsArgs[c.dns];
}
bool decode(const wchar_t* raw,Config& c){
 if(!raw)return false;
 wstring line(raw),custom;
 const wstring prefix=L" --blacklist lovell:";
 size_t i=line.find(prefix);
 if(i!=wstring::npos){
    i+=prefix.size();custom=line.substr(i,line.find(L' ',i)-i);
    if(custom==L"lovell.invalid")custom.clear();
    else if(custom.empty()||!validSites(custom))return false;
 }
 wstring apps;const wstring ap=L" --lovell-apps ";
 auto ai=line.find(ap);if(ai!=wstring::npos){ai+=ap.size();apps=line.substr(ai,line.find(L' ',ai)-ai);if(decodeApps(apps).empty())return false;}
 for(int m=0;m<4;m++)for(int p=0;p<methodCount;p++)for(int d=0;d<3;d++){
    Config a{m,p,d,custom,apps};
    if(valid(a)&&matches(raw,commandLine(a))){c=a;return true;}
 }
 return false;
}
struct State {
 Config cfg;
 bool running=false,automatic=false,busy=false;
 DWORD error=0,pid=0,ramKiB=0;
};
enum class Act{Invalid,On,Off,Auto,Manual,Apply,Restore,Find,Restart,ExternalOn,ExternalOff};
struct Request{Act act=Act::Invalid;Config cfg{};int index=0;};
constexpr const wchar_t* otherNames[]={L"zapret",L"zapret2",L"ByeDPI",L"ProxiFyreService",L"wiresock-client-service",L"GoodbyeDPI",L"DiscordRobloxAnahtari"};
constexpr const wchar_t* otherLabels[]={L"Zapret",L"Zapret 2",L"ByeDPI",L"ProxiFyre",L"WireSock",L"GoodbyeDPI",L"Discord ve Roblox Anahtarı"};
constexpr int otherCount=(int)std::size(otherNames);
using Other=std::array<int,otherCount>;
Other others(){
 Other r{};
 SC_HANDLE sc=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT);
 if(!sc){r.fill(-1);return r;}
 for(int i=0;i<otherCount;i++){
    if(legacy && i==5)continue;
    SC_HANDLE h=OpenServiceW(sc,otherNames[i],SERVICE_QUERY_STATUS);
    if(!h){if(GetLastError()!=ERROR_SERVICE_DOES_NOT_EXIST)r[i]=-1;continue;}
    SERVICE_STATUS st{};
    if(!QueryServiceStatus(h,&st))r[i]=-1;
    else r[i]=st.dwCurrentState==SERVICE_RUNNING?2:st.dwCurrentState==SERVICE_STOPPED?1:3;
    CloseServiceHandle(h);
 }
 CloseServiceHandle(sc);
 return r;
}
bool overlap(const Other& st,int except=-1){
 for(int i=0;i<otherCount;i++){
    if(i==except||((except==2||except==3)&&(i==2||i==3)))continue;
    if(st[i]>=2)return true;
 }
 return false;
}
wstring flag(const Request& r){
 switch(r.act){
 case Act::On:return L"--on";case Act::Off:return L"--off";
 case Act::Auto:return L"--auto";case Act::Manual:return L"--manual";
 case Act::Restore:return L"--restore";
 case Act::Find:return r.index==1?L"--find-stable":r.index==2?L"--find-ptb":L"--find";
 case Act::Restart:return L"--restart";
 case Act::Apply:return L"--apply="+serialize(r.cfg);
 case Act::ExternalOn:case Act::ExternalOff:
    if(r.index>=0&&r.index<=7)return (r.act==Act::ExternalOn?L"--start=":L"--stop=")+std::to_wstring(r.index);
    break;
 default:break;
 }return {};
}
Request parse(const wstring& s){
 if(s==L"--find-stable")return {Act::Find,{},1};
 if(s==L"--find-ptb")return {Act::Find,{},2};
 for(auto a:{Act::On,Act::Off,Act::Auto,Act::Manual,Act::Restore,Act::Find,Act::Restart})
    if(flag({a})==s)return {a};
 for(auto a:{Act::ExternalOn,Act::ExternalOff})for(int i:{0,1,2,3,4,5,6,7})
    if(flag({a,{},i})==s)return {a,{},i};
 Config c;
 if(s.rfind(L"--apply=",0)==0 && deserialize(s.substr(8),c))return {Act::Apply,c};
 return {};
}
struct Service {
 ServiceHandle scm,svc;
 explicit Service(bool edit=false):scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT)),
  svc(OpenServiceW(scm,legacy?L"GoodbyeDPI":serviceName,SERVICE_QUERY_CONFIG|SERVICE_QUERY_STATUS|
      (edit?(SERVICE_START|SERVICE_STOP|SERVICE_CHANGE_CONFIG):0))) {}
 SERVICE_STATUS_PROCESS status() const {
    SERVICE_STATUS_PROCESS result{};DWORD bytes=0;
    if(!QueryServiceStatusEx(svc,SC_STATUS_PROCESS_INFO,(BYTE*)&result,sizeof(result),&bytes))fail();
    return result;
 }
 State state() const {
    alignas(QUERY_SERVICE_CONFIGW) BYTE storage[8192]{}; DWORD bytes=0;
    QUERY_SERVICE_CONFIGW *cfg=(QUERY_SERVICE_CONFIGW*)storage;
    if(!QueryServiceConfigW(svc,cfg,sizeof(storage),&bytes))fail();
    State r;
    auto p=status(); r.pid=p.dwProcessId;r.running=p.dwCurrentState==SERVICE_RUNNING;
    r.busy=!r.running && p.dwCurrentState!=SERVICE_STOPPED;
    if(cfg->dwServiceType!=SERVICE_WIN32_OWN_PROCESS || !cfg->lpBinaryPathName ||
       !cfg->lpServiceStartName || _wcsicmp(cfg->lpServiceStartName,L"LocalSystem") ||
       (cfg->dwStartType!=SERVICE_AUTO_START && cfg->dwStartType!=SERVICE_DEMAND_START))
      fail(UNKNOWN_PROFILE);
    r.automatic=(cfg->dwStartType==SERVICE_AUTO_START);
    if(!decode(cfg->lpBinaryPathName,r.cfg))r.error=UNKNOWN_PROFILE;
    if(r.running && r.pid) r.ramKiB=workingSet(r.pid);
    return r;
 }
 void wait(DWORD expected) const{
    ULONGLONG until=GetTickCount64()+13000;
    for(;;){
       auto p=status();
       if(p.dwCurrentState==expected)return;
       if(p.dwCurrentState==SERVICE_STOPPED && expected==SERVICE_RUNNING)
          fail(p.dwWin32ExitCode?p.dwWin32ExitCode:NOT_READY);
       if(GetTickCount64()>=until)fail(ERROR_TIMEOUT);
       Sleep(100);
    }
 }
 void stop()const {
    auto p=status();
    if(p.dwCurrentState==SERVICE_STOPPED)return;
    if(p.dwCurrentState==SERVICE_START_PENDING)wait(SERVICE_RUNNING);
    if(p.dwCurrentState!=SERVICE_STOP_PENDING){
       SERVICE_STATUS st{};
       if(!ControlService(svc,SERVICE_CONTROL_STOP,&st) && GetLastError()!=ERROR_SERVICE_NOT_ACTIVE)fail();
    }
    wait(SERVICE_STOPPED);
    Sleep(170);
 }
 void start()const{
    if(!StartServiceW(svc,0,nullptr) && GetLastError()!=ERROR_SERVICE_ALREADY_RUNNING)fail();
    wait(SERVICE_RUNNING);
    Sleep(220); // engine reports RUNNING only after the WinDivert filter is open
    if(status().dwCurrentState!=SERVICE_RUNNING) fail(NOT_READY);
 }
 void set(const Config& c,bool automatic)const {
    const wstring cmd=commandLine(c);
    if(!ChangeServiceConfigW(svc,SERVICE_NO_CHANGE,automatic?SERVICE_AUTO_START:SERVICE_DEMAND_START,
        SERVICE_NO_CHANGE,cmd.c_str(),nullptr,nullptr,nullptr,nullptr,nullptr,nullptr)) fail();
 }
};
State inspect() noexcept {
 try{return Service().state();}
 catch(const Failure &e){State s;s.error=e.code;return s;}
 catch(...){State s;s.error=ERROR_GEN_FAILURE;return s;}
}
using Bytes=std::vector<BYTE>;
Bytes readFile(const wstring &path) {
 Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 if(f.h==INVALID_HANDLE_VALUE)fail();
 BY_HANDLE_FILE_INFORMATION info{};
 if(!GetFileInformationByHandle(f.h,&info))fail();
 if((info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
    info.nFileSizeHigh || info.nFileSizeLow>4*1024*1024 || info.nFileSizeLow==0) fail(INTEGRITY);
 Bytes b(info.nFileSizeLow);DWORD got=0;
 if(!ReadFile(f.h,b.data(),(DWORD)b.size(),&got,nullptr)||got!=b.size())fail(INTEGRITY);
 return b;
}
std::string sha256(const Bytes &b) {
 BCRYPT_ALG_HANDLE alg=nullptr;BYTE raw[32]{};
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)fail(INTEGRITY);
 NTSTATUS rc=BCryptHash(alg,nullptr,0,(PUCHAR)b.data(),(ULONG)b.size(),raw,sizeof(raw));
 BCryptCloseAlgorithmProvider(alg,0);
 if(rc<0)fail(INTEGRITY);
 std::string hash;
 for(auto n:raw){const char *hex="0123456789ABCDEF"; hash+=hex[n>>4];hash+=hex[n&15];}
 return hash;
}
Bytes resource(int id) {
 HRSRC data=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
 if(!data)fail(NO_FILES);
 DWORD n=SizeofResource(nullptr,data);
 HGLOBAL loaded=LoadResource(nullptr,data);
 if(!loaded||!n)fail(NO_FILES);
 BYTE *p=(BYTE*)LockResource(loaded);
 if(!p)fail(NO_FILES);
 return Bytes(p,p+n);
}

inline bool isOldEngine(const std::string& hash){
 return hash=="3D8401E8D8535739AB3ECBD93A8E00D38E21463008549123B2D208053ED550BD"||
        hash=="DED0424E628000A6397596C7233B66AB175921E8028305355023C0D2DBFEAD4C";
}
// Called once at start so profile validation already knows the engine generation.
inline void detectEngine()noexcept{
 try{
    oldEngine=false;
    if(legacy||dest.empty())return;
    auto engine=readFile(dest+L"\\LovellEngine.exe");
    if(engine!=resource(101))oldEngine=isOldEngine(sha256(engine));
 }catch(...){}
}
void validateInstall(){
 if(dest.empty())fail(INTEGRITY);
 auto get=[](const wchar_t* file){return readFile((legacy?oldDir:dest)+L"\\"+file);};
 if(sha256(get(L"WinDivert.dll"))!=shaDll||sha256(get(L"WinDivert64.sys"))!=shaSys)fail(INTEGRITY);
 if(legacy) {
    if(sha256(get(L"GoodbyeDPI-Discord.exe"))!="FC07826021EE83531504A942E1097244C918CBC567081B6A195AA9E8FDAB5AFA" ||
       sha256(get(L"discord.txt"))!="1F8FC10230922825B56522D45CEA7175C05749D004F9D5F26CF8665B44180B5F" ||
       sha256(get(L"discord-roblox.txt"))!="3AFBF3E7766733A5ABAC3113B8CC39F06BF0BE731FACC197E051012F706B5FE8")fail(INTEGRITY);
    return;
 }
 auto engine=get(L"LovellEngine.exe");
 oldEngine=false;
 if(engine!=resource(101)){
    // Standalone panels can also pair with the two published 2.2 builds.
    // Those engines lack --fake-with-sni, so the last profile is hidden for them.
    if(!isOldEngine(sha256(engine)))fail(INTEGRITY);
    oldEngine=true;
 }
 if(get(files[1])!=resource(102)||get(files[3])!=resource(103)||get(files[2])!=resource(104))fail(INTEGRITY);
}
DWORD checkFiles()noexcept{try{validateInstall();return 0;}catch(const Failure& e){return e.code;}catch(...){return ERROR_GEN_FAILURE;}}
void refreshNames(){
 // Do not flush unrelated DNS entries or change the adapter's resolver.
 HMODULE dll=LoadLibraryExW(L"dnsapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!dll)return;
 using Flush=BOOL (WINAPI*)(LPCWSTR);
 auto fn=GetProcAddress(dll,"DnsFlushResolverCacheEntry_W");
 Flush flush{};memcpy(&flush,&fn,sizeof(flush));
 if(flush)for(auto name:{L"discord.com",L"www.discord.com",L"discord.gg",L"gateway.discord.gg",L"cdn.discordapp.com",
   L"media.discordapp.net",L"updates.discord.com",L"canary.discord.com",L"ptb.discord.com",L"discordapp.com",
   L"dl.discordapp.net",L"stable.discord.com",L"api.discord.com",L"status.discord.com",
   L"roblox.com",L"www.roblox.com",L"create.roblox.com",L"clientsettingscdn.roblox.com",L"clientsettings.roblox.com",
   L"apis.roblox.com",L"auth.roblox.com",L"roblox-api.arkoselabs.com",L"ecsv2.roblox.com",L"assetdelivery.roblox.com",L"gamejoin.roblox.com",L"setup.rbxcdn.com",L"www.rbxcdn.com"})flush(name);
 FreeLibrary(dll);
}

void outside(const Request& r,const State& state){
 const bool on=r.act==Act::ExternalOn;
 int i=r.index;
 if(i<0||i>7||(legacy&&i==5))fail(INVALID_ACTION);
 if(on && (state.running||state.automatic||overlap(others(),i)))fail(conflict);
 if(i==7){int stateNow=-1;auto err=tunnel::process(on?2:1,stateNow);if(err)fail(err);return;}
 if(on&&tunnel::status()>=2)fail(conflict);
 ServiceHandle sc(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));
 ServiceHandle h(OpenServiceW(sc,otherNames[i],SERVICE_QUERY_STATUS|(on?SERVICE_START:SERVICE_STOP)|(!on&&(i==5||i==6)?SERVICE_CHANGE_CONFIG:0)));
 SERVICE_STATUS st{};
 if(!QueryServiceStatus(h,&st))fail();
 if(st.dwServiceType!=SERVICE_WIN32_OWN_PROCESS)fail(UNKNOWN_PROFILE);
 auto finish=[&](){if(!on&&(i==5||i==6)&&!ChangeServiceConfigW(h,SERVICE_NO_CHANGE,SERVICE_DEMAND_START,SERVICE_NO_CHANGE,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr))fail();};
  if(st.dwCurrentState==DWORD(on?SERVICE_RUNNING:SERVICE_STOPPED)){finish();return;}
 if(on){if(!StartServiceW(h,0,nullptr))fail();}
 else if(!ControlService(h,SERVICE_CONTROL_STOP,&st))fail();
 for(int k=0;k<100;k++){
    if(!QueryServiceStatus(h,&st))fail();
    if(st.dwCurrentState==DWORD(on?SERVICE_RUNNING:SERVICE_STOPPED)){finish();return;}
    if(on&&st.dwCurrentState==SERVICE_STOPPED)fail(NOT_READY);
    Sleep(125);
 }
 fail(ERROR_TIMEOUT);
}
struct Plan{Config cfg;bool active=false,boot=false,restart=false;};
Plan plan(const State& s,const Request& r){
 Plan p{s.cfg,s.running,s.automatic};
 switch(r.act){
 case Act::On:p.active=true;break;
 case Act::Off:p.active=false;p.boot=false;break;
 case Act::Auto:p.boot=true;break;
 case Act::Manual:p.boot=false;break;
 case Act::Restart:p.active=true;p.restart=true;break;
 case Act::Restore:p.cfg={};break;
 case Act::Apply:p.cfg=r.cfg;break;
 case Act::Find:if(!s.cfg.mask||r.index<0||r.index>2)fail(INVALID_ACTION);p.active=true;break;
 default:fail(INVALID_ACTION);
 }
 if(!valid(p.cfg))fail(INVALID_ACTION);
 return p;
}
// Apply one configuration atomically and restore the previous running state on failure.
// This template is also exercised against a fault-injecting in-memory service in ctl.cpp.
template<class S,class Refresh,class Probe> DWORD transition(S& svc,const State& before,const Request& req,Refresh refresh,Probe check){
 Plan next=plan(before,req);
 auto apply=[&](Plan p){
    State now=svc.state();
    if(now.error||now.busy)fail(RETRY_LATER);
    bool cycle=p.restart||now.cfg!=p.cfg;
    if(now.running&&(!p.active||cycle))svc.stop();
    if(now.cfg!=p.cfg||now.automatic!=p.boot)svc.set(p.cfg,p.boot);
    if(p.active&&(!now.running||cycle))svc.start();
    if(cycle||now.running!=p.active)refresh();
    auto s=svc.state();
    if(s.error||s.busy||s.cfg!=p.cfg||s.running!=p.active||s.automatic!=p.boot)fail(NOT_READY);
 };
 try{
    if(req.act==Act::Find){
       // Measure every profile and keep the one with the lowest response time.
       // A 429/5xx after a winner was found ends the search early instead of failing.
       int first=next.cfg.method,total=methodLimit(),best=-1;DWORD bestMs=noScore;
       foundMethod=-1;foundMs=0;
       for(int k=0;k<total;++k){
          next.cfg.method=(first+k)%total;
          apply(next);
          DWORD ms=noScore;
          try{ms=check(next.cfg);}
          catch(const Failure& e){
             if(best<0||(e.code!=rateLimited&&e.code!=serverDown))throw;
             break;
          }
          if(ms!=noScore&&ms<bestMs){best=next.cfg.method;bestMs=ms;}
       }
       if(best<0)fail(noWinner);
       if(next.cfg.method!=best){next.cfg.method=best;apply(next);}
       foundMethod=best;foundPerfect=bestMs<imperfect;foundMs=foundPerfect?bestMs:bestMs-imperfect;
       return 0;
    }
    apply(next);
    return 0;
 }catch(...){
    try{
       svc.stop();
       svc.set(before.cfg,before.automatic);
       if(before.running)svc.start();
       refresh();
       auto last=svc.state();
       if(last.error||last.busy||last.cfg!=before.cfg||last.automatic!=before.automatic||last.running!=before.running)return ROLLBACK;
    }catch(...){return ROLLBACK;}
    throw;
 }
}
DWORD change(const Request& req) {
 if(req.act==Act::Invalid)return INVALID_ACTION;
 Handle lock(CreateMutexW(nullptr,FALSE,L"Global\\LovellDPI.Change.F275570D"));
 if(!lock.h)fail();
 DWORD wait=WaitForSingleObject(lock.h,0);
 if(wait!=WAIT_OBJECT_0 && wait!=WAIT_ABANDONED)return RETRY_LATER;
 struct Release{ HANDLE h;~Release(){ReleaseMutex(h);} } release{lock.h};
 Service svc(true);State s=svc.state();
 if(s.error||s.busy)return s.error?s.error:RETRY_LATER;
 if(req.act==Act::ExternalOn||req.act==Act::ExternalOff){outside(req,s);return 0;}
 auto p=plan(s,req);
 if((p.active||p.boot)&&req.act!=Act::Manual&&(overlap(others())||tunnel::status()>=2))return conflict;
 if(req.act!=Act::Off&&req.act!=Act::Manual)validateInstall();
 Handle stopEvent(req.act==Act::Find?OpenEventW(SYNCHRONIZE,FALSE,cancelName):nullptr);
 auto checkCancelled=[&]{if(stopEvent.h&&WaitForSingleObject(stopEvent.h,0)==WAIT_OBJECT_0)fail(cancelled);};
 DWORD result=transition(svc,s,req,refreshNames,[&](const Config& c)->DWORD{
    checkCancelled();
    DWORD ms=0;bool perfect=false;
    auto need=net::required(c.discord(),c.roblox(),req.index);
    auto strict=net::strictDiscord(need);
    auto v=net::verify(need,
      [&](const net::Targets& targets,unsigned round){
         if(round)Sleep(250);
         checkCancelled();
         auto r=net::probeTargets(targets);
         checkCancelled();return r;
      },&ms,&strict,&perfect);
    if(v==net::Verdict::Limited)fail(rateLimited);
    if(v==net::Verdict::Server)fail(serverDown);
    if(v!=net::Verdict::Pass)return noScore;
    ms=std::min<DWORD>(std::max<DWORD>(ms,1),imperfect-1);
    return perfect?ms:ms+imperfect;
 });
 // The elevated helper reports the winner to the panel through the user's settings key.
 if(!result&&req.act==Act::Find&&foundMethod>=0){
    wstring v=std::to_wstring(foundMethod)+L"|"+std::to_wstring(foundMs)+(foundPerfect?L"|1":L"|0");
    RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\LovellDPI\\Panel",L"LastFind",REG_SZ,v.c_str(),DWORD((v.size()+1)*sizeof(wchar_t)));
 }
 return result;
}
DWORD run(const Request& r)noexcept{
 try{return change(r);}catch(const Failure &e){return e.code;}catch(...){return ERROR_GEN_FAILURE;}
}
wstring errorText(DWORD e){
 switch(e) {
 case tunnel::notMatched:return L"TUN görevi farklı bir kurulum kullanıyor. SplitWire içinden yönet.";
 case cancelled:return L"Arama iptal edildi. Önceki hizmet durumu geri yüklendi.";
 case rateLimited:return L"İstek sınırı (429). Önceki ayarlar geri yüklendi. Daha sonra tekrar dene.";
 case serverDown:return L"Sunucu hatası (5xx). Önceki ayarlar geri yüklendi. Daha sonra tekrar dene.";
 case conflict:return L"Başka bir bağlantı hizmeti etkin. Önce Hizmetler bölümünü kontrol et.";
 case noWinner:return L"Hiçbir profil testleri geçemedi. Önceki ayar geri yüklendi.";
 case INVALID_ACTION:return L"Geçersiz ayar. Uygulamaları ve alan adlarını kontrol et.";
 case ERROR_CANCELLED:return L"Windows onayı iptal edildi. Ayar değişmedi.";
 case ERROR_ACCESS_DENIED:return L"Hizmet için Windows yönetici izni gerekiyor.";
 case ERROR_SERVICE_DOES_NOT_EXIST:return L"Hizmet bulunamadı. MSI paketinden Onar seçeneğini kullan.";
 case UNKNOWN_PROFILE:return L"Hizmet ayarı değişmiş. Mevcut yapılandırma korunuyor.";
 case INTEGRITY:return L"Dosya bütünlüğü doğrulanamadı. MSI ile onar.";
 case NOT_READY:return L"Hizmet hazır değil. Sürücü durumunu kontrol et.";
 case ROLLBACK:return L"Önceki ayara dönülemedi. Hizmeti kontrol et.";
 case RETRY_LATER:return L"Hizmet meşgul. Birazdan tekrar dene.";
 case NO_FILES:case ERROR_FILE_NOT_FOUND:case ERROR_PATH_NOT_FOUND:return L"Paketin dosyaları eksik. MSI ile onar.";
 default:return L"İşlem tamamlanamadı. Windows hata kodu "+std::to_wstring(e)+L".";
 }
}
}










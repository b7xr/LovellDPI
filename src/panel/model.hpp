#pragma once
#include "desktop.hpp"
namespace view {
using std::wstring;
using std::to_wstring;
constexpr int W=1040,H=704;
enum Id:int{ First=100,Home=First,Apps,Profiles,Tests,Services,LinkPage,Settings,Journal,Guide,Minimize,Close,Refresh,
 Power,Discord,Roblox,Probe,Test,Copy,Target,TargetR,TargetCf,TargetGw,Startup,Theme,Tray,AutoTest,Integrity,Restore,Restart,Find,
 SaveSites,ClearSites,Domains,Back,Split,Web,More,OpenLogs,Reset,ClearLog,CopyLog,ShowProfile,ShowTest,
 M0,M1,M2,M3,M4,M5,M6,M7,D0,D1,D2,Load0,Load1,Load2,Save0,Save1,Save2,
 Ext0,Ext1,Ext2,Ext3,Ext4,Ext5,Ext6,Tun,CancelFind,Help,AddApp,AddSite,SaveUrl,
 AppOpen0,AppOpen1,AppOpen2,AppOpen3,AppOpen4,
 AppRemove0,AppRemove1,AppRemove2,AppRemove3,AppRemove4,
 SiteOpen0,SiteOpen1,SiteOpen2,SiteOpen3,SiteOpen4,
 SiteRemove0,SiteRemove1,SiteRemove2,SiteRemove3,SiteRemove4,Channel,StableOnly,PtbOnly,GoLinks,FilterFailed,Last};
constexpr int editID=300,siteEditID=301;
constexpr const wchar_t* titles[]={L"Genel bakış",L"Uygulamalar",L"Profiller",L"Bağlantı testi",L"Hizmetler",L"Bağlantılarım",L"Ayarlar",L"İşlem geçmişi"};
constexpr const wchar_t* presets[]={L"Ev",L"İş",L"Mobil"};
constexpr const wchar_t* slotKeys[]={L"Home",L"Work",L"Mobile"};
constexpr const wchar_t* pingNames[]={L"Discord",L"Roblox",L"1.1.1.1",L"Ağ geçidi"};
struct RectI{int x=0,y=0,w=0,h=0;};
struct Button{RectI r;wstring name;bool enabled=false;};
constexpr RectI editRect{270,480,713,84};
constexpr RectI siteRect{693,210,256,22};
struct Data {
 ctl::State s{};
 ctl::Other others{};
 desk::Adapter nic;
 int tun=0;
 wstring sw;
 int page=Home,hot=0,down=0,focus=0;
 bool failedOnly=false,black=true,tray=false,autoTest=false,testing=false,tested=false,pinging=false;
 int target=0;
 int channel=0;
 UINT version=0;
 DWORD guiRam=0;
 ctl::Request pending{};
 net::Results tests{};
 diag::Sample sample{};
 std::array<unsigned,diag::total> values{};
 std::array<Button,Last-First> btn{};
 std::array<wstring,3> slots{};
 std::vector<wstring> extraApps,extraSites,managedDomains;
 std::deque<wstring> log;
 wstring message,testTime,current,siteDraft;
 bool cancelling=false;
 bool warn=false,domainView=false;
 void preferences(){
    black=desk::read(L"Black")!=L"0";tray=desk::read(L"Tray")==L"1";autoTest=desk::read(L"Test")==L"1";
    for(int i=0;i<3;i++){auto v=desk::read(slotKeys[i]);ctl::Config c;slots[i]=ctl::deserialize(v,c)?v:L"";}
    extraApps=desk::loadItems(L"Apps");extraSites=desk::loadItems(L"Websites");
    managedDomains=desk::loadItems(L"WebsiteDomains");
    loadFind();
 }
 void note(const wstring& msg){
    log.push_front(desk::clockText()+L"    "+msg);
    if(log.size()>60)log.pop_back();
 }
 bool changing()const{return pending.act!=ctl::Act::Invalid;}
 bool busy()const{return changing()||s.busy;}
 bool ready()const{return !s.error&&!busy()&&!testing;}
 bool standby()const{return !busy()&&!testing;}
 int successes()const{return (int)std::count_if(tests.begin(),tests.end(),[](auto& item){return item.ok;});}
 wstring score()const{
    return testing?L"Ölçülüyor…":tested?to_wstring(successes())+L" / "+to_wstring(net::count)+L" başarılı":L"Testi başlat";
 }
 // Best-profile search result written by the elevated helper: method|ms|perfect.
 int findMethod=-1;unsigned findMs=0;
 void loadFind(){
    findMethod=-1;findMs=0;
    auto r=desk::read(L"LastFind");auto a=r.find(L'|');
    if(a==wstring::npos||!a)return;
    auto b=r.find(L'|',a+1);
    int m=_wtoi(r.substr(0,a).c_str());unsigned ms=(unsigned)_wtoi(r.substr(a+1,b==wstring::npos?wstring::npos:b-a-1).c_str());
    if(m>=0&&m<ctl::methodCount&&ms){findMethod=m;findMs=ms;}
 }
 // Ping statistics from the per-packet values (value = RTT+1, 0 = lost).
 struct Stats{unsigned min=0,max=0,jitter=0;bool any=false;};
 Stats stats()const{
    Stats st;unsigned prev=0,steps=0,sum=0;
    for(unsigned i=0;i<sample.sent&&i<diag::total;i++){
       unsigned v=values[i];if(!v)continue;unsigned rtt=v-1;
       if(!st.any){st.min=st.max=rtt;st.any=true;}else{st.min=std::min(st.min,rtt);st.max=std::max(st.max,rtt);}
       if(prev){sum+=rtt>prev-1?rtt-(prev-1):(prev-1)-rtt;++steps;}
       prev=v;
    }
    st.jitter=steps?(sum+steps/2)/steps:0;
    return st;
 }
 // 0 good, 1 fair, 2 poor. Thresholds follow common VoIP/gaming guidance.
 static int grade(unsigned ms){return ms<=60?0:ms<=120?1:2;}
 int quality()const{
    if(!sample.received)return -1;
    unsigned lossPct=(100*(sample.sent-sample.received))/std::max(1u,sample.sent);
    int g=grade(sample.ms);
    auto st=stats();
    if(st.jitter>30||lossPct>=5)g=std::max(g,2);else if(st.jitter>15||lossPct>=1)g=std::max(g,1);
    return g;
 }
 static const wchar_t* gradeName(int g){return g==0?L"İyi":g==1?L"Orta":g==2?L"Zayıf":L"";}
 wstring jitterText()const{
    auto st=stats();
    if(!st.any)return L"—";
    return to_wstring(st.jitter)+L" ms";
 }
 wstring spreadText()const{
    auto st=stats();
    if(!st.any)return L"";
    return L"min "+to_wstring(st.min)+L"  ·  maks "+to_wstring(st.max)+L" ms";
 }
 wstring latency() const{return sample.received?to_wstring(sample.ms)+L" ms":L"—";}
 wstring loss() const{
    if(!sample.received)return L"—";
    return L"%"+to_wstring((100*(sample.sent-sample.received)+sample.sent/2)/sample.sent);
 }
 wstring pingTitle()const{
    if(sample.failed)return L"ICMP yanıtı alınamadı";
    return wstring(pingNames[target])+L"  ·  "+(sample.sent?to_wstring(sample.received)+L" / "+to_wstring(sample.sent)+L" yanıt":L"25 paket");
 }
 wstring report(bool journal)const{
    wstring r=L"LovellDPI 2.7.0  |  "+desk::clockText()+L"\r\n";
    if(journal){for(const auto& line:log)r+=line+L"\r\n";return r;}
    r+=s.error?ctl::errorText(s.error):s.running?L"Hizmet açık":L"Hizmet kapalı";
    r+=L"  |  "+wstring(ctl::groups[s.cfg.mask])+L"  |  "+ctl::methods[s.cfg.method]+L"  |  DNS "+ctl::dnsNames[s.cfg.dns]+L"\r\n";
    r+=L"Bağlantı hızı "+nic.link+L"  |  MTU "+nic.mtu+L"  |  Hizmet RAM "+desk::memory(s.ramKiB)+L"\r\n";
    if(tested){
       r+=testTime+L"  |  "+score()+L"\r\n";
       if(tests[0].ok&&!tests[3].ok)r+=L"Discord web girişi yanıt verdi. Masaüstü güncelleme adresini kontrol et.\r\n";
       if(!tests[5].ok||!tests[6].ok)r+=L"PTB için Profiller ekranında test kanalını PTB seçip Otomatik bul seçeneğini dene.\r\n";
       if(tests[8].ok&&!tests[7].ok)r+=L"Roblox başlatıcı adresi yanıt verdi. Web erişimini ayrıca kontrol et.\r\n";
       if(!tests[9].ok)r+=L"Roblox Creator testi başarısız. Bu sonuç otomatik seçimde kullanılmaz.\r\n";
       for(unsigned i=0;i<net::count;i++){
          auto &res=tests[i];
          r+=wstring(net::links[i].title)+L"  "+net::links[i].host+L"  "+desk::result(res)+L"  "+to_wstring(res.ms)+L" ms\r\n";
       }
    }
    if(sample.sent||sample.failed){
       r+=pingTitle()+L"  |  Ortalama "+latency()+L"  |  Jitter "+jitterText()+L"  |  ICMP kaybı "+loss();
       if(stats().any)r+=L"  |  "+spreadText()+L"  |  Kalite "+gradeName(quality());
       r+=L"\r\n";
    }
    return r;
 }
};
}








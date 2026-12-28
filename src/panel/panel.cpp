#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include "ping.hpp"
#include <shellapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <commctrl.h>
#include <dwmapi.h>
#include "controller.hpp"
#include "view.hpp"
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"dwmapi.lib")
using std::wstring;
namespace {
using namespace view;

using namespace Gdiplus;
struct GraphicsSession {
 ULONG_PTR handle=0;
 GraphicsSession(){
    GdiplusStartupInput info;
    if(GdiplusStartup(&handle,&info,nullptr)==Ok){
       auto icon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(10),IMAGE_ICON,128,128,LR_DEFAULTCOLOR);
       if(icon){logo=Bitmap::FromHICON(icon);DestroyIcon(icon);}
    }
 }
 ~GraphicsSession(){heroCache.reset();fontCache.clear();delete logo;logo=nullptr;if(handle)GdiplusShutdown(handle);}
};
const wchar_t *title=L"LovellDPI";
const wchar_t *windowClass=L"LovellDPI.Window.B7E71";
constexpr auto style=WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
const UINT testReady=WM_APP+2,actionDone=WM_APP+3,pingUpdate=WM_APP+4,trayMessage=WM_APP+5;
UINT restartExplorer=0;
std::atomic<UINT> generation{0};
HINSTANCE app;
HWND win,buttons[Last-First]{},editor,siteEditor;
HDC cache;
HBITMAP baseImage,oldImage;
HFONT editFont;
HBRUSH editBackground;
float scale=1;
Data model;
HANDLE cancelEvent=nullptr;
bool sitePending=false,selfTesting=false;
int findStart=0;
constexpr auto firstRunVersion=L"2.7.0";
// First launch after installing or upgrading: search the fastest profile unprompted.
bool firstRunPending(){
 if(selfTesting||ctl::legacy||desk::read(L"FirstFind")==firstRunVersion)return false;
 return !model.s.error&&(model.s.cfg.discord()||model.s.cfg.roblox());
}
int restartPage=0;
ctl::Handle* instanceLock=nullptr;
wstring pendingUrl;
bool appAdded=false;
std::vector<wstring> previousSites,previousManaged;
bool dirty=true,kb=false,modal=false,inTray=false,animating=false;
ULONGLONG animTick=0;
void refreshTray();
int px(int i){return (int)std::lround(i*scale);}
RECT rect(RectI b){return {px(b.x),px(b.y),px(b.x+b.w),px(b.y+b.h)};}
RECT box(int i){return rect(model.btn[i-First].r);}
void buttonBounds(HWND h,RECT r){
 SetWindowPos(h,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOREDRAW);
}
void sizeEditor(){
 HFONT f=CreateFontW(-px(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Consolas");
 SendMessageW(editor,WM_SETFONT,(WPARAM)f,FALSE);SendMessageW(siteEditor,WM_SETFONT,(WPARAM)f,FALSE);
 if(editFont)DeleteObject(editFont);editFont=f;buttonBounds(editor,rect(editRect));
 buttonBounds(siteEditor,rect(siteRect));
}
void fillSites(){
 wstring t;
 for(auto c:model.s.cfg.sites)if(c==L',')t+=L"\r\n";else t+=c;
 SetWindowTextW(editor,t.c_str());
}
void release(){
 if(cache){SelectObject(cache,oldImage);DeleteObject(baseImage);DeleteDC(cache);cache=nullptr;}
}
void render(){
 if(!cache){
   HDC screen=GetDC(win);
   cache=CreateCompatibleDC(screen);
   baseImage=CreateCompatibleBitmap(screen,px(W),px(H));
   oldImage=(HBITMAP)SelectObject(cache,baseImage);
   ReleaseDC(win,screen);dirty=true;
 }
 if(!dirty)return;
 Graphics g(cache);g.ScaleTransform(scale,scale);
 Paint(g,model).draw();dirty=false;
 // Run the frame timer only while an animation is still moving.
 if(view::anim.moving()&&!animating&&!inTray&&!IsIconic(win)){animating=true;animTick=GetTickCount64();SetTimer(win,4,15,nullptr);}
}
void redraw(){
 dirty=true;
 RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}

void sync(){
 dirty=true;render();
 for(int i=First;i<Last;i++){
    auto b=buttons[i-First];if(!b)continue;
    auto &a=model.btn[i-First];
    if(!a.r.w){ShowWindow(b,SW_HIDE);continue;}
    buttonBounds(b,box(i));SetWindowTextW(b,a.name.c_str());
    EnableWindow(b,a.enabled);
    if(!(GetWindowLongPtrW(b,GWL_STYLE)&WS_VISIBLE))ShowWindow(b,SW_SHOWNA);
 }
 ShowWindow(editor,model.page==Apps&&!model.domainView&&!ctl::legacy?SW_SHOWNA:SW_HIDE);
 EnableWindow(editor,model.ready());
 ShowWindow(siteEditor,model.page==LinkPage?SW_SHOWNA:SW_HIDE);
 EnableWindow(siteEditor,model.page==LinkPage&&model.ready()&&!ctl::legacy&&model.extraSites.size()<5);
 if(GetActiveWindow()==win&&!GetFocus())SetFocus(win);
 RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
void tell(const wstring& text,bool error=false){
 model.message=text;model.warn=error;model.note(text);SetTimer(win,2,error?4900:2850,nullptr);sync();
}
void notify(const wstring& t,UINT icon=MB_ICONINFORMATION){
 modal=true;MessageBoxW(win,t.c_str(),title,MB_OK|icon);modal=false;
}
bool confirm(const wstring& msg){
 modal=true;auto ans=MessageBoxW(win,msg.c_str(),title,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION);modal=false;
 return ans==IDYES;
}
void stopProbe(){
 ++generation;model.pinging=false;model.sample={};model.values={};
}
void update(bool force=false){
 if(selfTesting){sync();return;}
 auto before=model.s;
 if(ctl::legacy&&!model.changing())ctl::detect();
 auto now=ctl::inspect();
 bool changed=before.pid!=now.pid||before.cfg!=now.cfg||before.running!=now.running||before.error!=now.error;
 model.s=now;
 model.extraApps=ctl::decodeApps(now.cfg.apps);
 if(changed){
    ++model.version;stopProbe();model.tested=false;model.tests={};model.testTime.clear();
    if(before.cfg.sites!=now.cfg.sites)fillSites();
 }
 if(force||changed)model.nic=desk::adapter();
 if(force||model.page==Services){
    model.others=ctl::others();
    if(model.page==Services){model.sw=desk::splitApp();model.tun=tunnel::status();}
 }
 if(force||model.page==Settings)model.guiRam=ctl::workingSet(GetCurrentProcessId());
 if(changed)refreshTray();
 if(force||changed||model.page==Services||model.page==Settings||now.busy!=before.busy||now.automatic!=before.automatic||before.ramKiB!=now.ramKiB)sync();
}
void page(int p){
 if(model.page!=p)view::anim.from(view::KeyPage,0);
 model.page=p;model.message.clear();model.warn=false;
 model.hot=model.focus=model.down=0;SetFocus(win);
 if(p==Apps&&ctl::legacy)model.domainView=true;
 if(p==LinkPage){model.extraApps=ctl::decodeApps(model.s.cfg.apps);model.extraSites=desk::loadItems(L"Websites");model.managedDomains=desk::loadItems(L"WebsiteDomains");}
 if(p==Services||p==Settings)update(true);else {sizeEditor();sync();}
}
void startTest(){
 if(!model.standby())return;
 model.failedOnly=false;model.testing=true;model.tested=false;model.message.clear();sync();
 try{
    std::thread([v=model.version]{
       auto result=new(std::nothrow) net::Results;
       if(result){try{*result=net::all();}catch(...){delete result;result=nullptr;}}
       if(!PostMessageW(win,testReady,v,(LPARAM)result))delete result;
    }).detach();
 }catch(...){model.testing=false;tell(L"Bağlantı testi başlatılamadı.",true);}
}
void probe(){
 if(model.pinging){stopProbe();sync();return;}
 stopProbe();model.pinging=true;model.message.clear();sync();
 try{std::thread([token=generation.load(),t=model.target]{diag::measure(win,pingUpdate,generation,token,(unsigned)t);}).detach();}
 catch(...){model.pinging=false;tell(L"Ping testi başlatılamadı.",true);}
}
DWORD launch(const ctl::Request& a){
 wchar_t file[32768]{};
 if(!GetModuleFileNameW(nullptr,file,(DWORD)std::size(file)))return GetLastError();
 if(IsUserAnAdmin())return ctl::run(a);
 wstring arg=ctl::flag(a);if(arg.empty())return ctl::INVALID_ACTION;
 SHELLEXECUTEINFOW se{}; se.cbSize=sizeof(se);
 se.hwnd=win; se.lpFile=file;se.lpVerb=L"runas";se.lpParameters=arg.c_str();
 se.nShow=SW_SHOWNORMAL;
 se.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
 if(!ShellExecuteExW(&se))return GetLastError();
 if(!se.hProcess)return ERROR_GEN_FAILURE;
 ctl::Handle proc(se.hProcess);
 if(WaitForSingleObject(proc.h,INFINITE)!=WAIT_OBJECT_0)return ERROR_GEN_FAILURE;
 DWORD result=0;if(!GetExitCodeProcess(proc.h,&result))return GetLastError();
 return result;
}

void restartPanel(int target){
 if(selfTesting)return;
 wchar_t path[32768]{};
 if(!GetModuleFileNameW(nullptr,path,(DWORD)std::size(path))){tell(L"Kaydedildi. Paneli yeniden aç.",true);return;}
 wstring args=L"\""+wstring(path)+(target==Apps?L"\" --saved-domains":L"\" --saved-site");
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(instanceLock&&instanceLock->h){CloseHandle(instanceLock->h);instanceLock->h=nullptr;}
 if(!CreateProcessW(path,args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
    if(instanceLock)instanceLock->h=CreateMutexW(nullptr,FALSE,L"Local\\LovellDPI.Window.B7E71");
    tell(L"Kaydedildi. Panel yeniden açılamadı.",true);return;
 }
 CloseHandle(pi.hThread);CloseHandle(pi.hProcess);DestroyWindow(win);
}
void finishSiteChange(bool success){
 if(!success&&!pendingUrl.empty())SetWindowTextW(siteEditor,pendingUrl.c_str());
 pendingUrl.clear();restartPage=0;
 if(!sitePending)return;
 if(!success){
    desk::saveItems(L"Websites",previousSites);
    desk::saveItems(L"WebsiteDomains",previousManaged);
    model.extraSites=previousSites;model.managedDomains=previousManaged;
 }
 sitePending=false;previousSites.clear();previousManaged.clear();
}
void request(ctl::Request req){
 if(!model.ready())return;
 if(selfTesting){model.pending=req;return;}
 model.message.clear();model.warn=false;
 if(req.act==ctl::Act::Find){
    cancelEvent=CreateEventW(nullptr,TRUE,FALSE,ctl::cancelName);
    if(!cancelEvent){tell(L"Profil araması başlatılamadı.",true);return;}
    ResetEvent(cancelEvent);model.cancelling=false;model.current=L"Test hazırlanıyor…";SetTimer(win,3,900,nullptr);
 }
 stopProbe();model.pending=req;model.focus=model.hot=model.down=0;sync();
 try{
    std::thread([req]{
      HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
      DWORD code=launch(req);
      if(SUCCEEDED(hr))CoUninitialize();
      PostMessageW(win,actionDone,code,0);
    }).detach();
 }catch(...){appAdded=false;finishSiteChange(false);if(cancelEvent){CloseHandle(cancelEvent);cancelEvent=nullptr;KillTimer(win,3);}model.pending={};tell(L"İşlem başlatılamadı.",true);}
}
void open(const wstring& path){
 if((INT_PTR)ShellExecuteW(win,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)tell(L"Dosya veya bağlantı açılamadı.",true);
}

bool containsValue(const std::vector<wstring>& values,const wstring& value){
 return std::find(values.begin(),values.end(),value)!=values.end();
}
std::vector<wstring> splitHosts(const wstring& text){
 std::vector<wstring> result;size_t start=0;
 while(start<text.size()){
    auto end=text.find(L',',start);
    result.push_back(text.substr(start,end==wstring::npos?wstring::npos:end-start));
    if(end==wstring::npos)break;
    start=end+1;
 }
 return result;
}
wstring joinHosts(const std::vector<wstring>& hosts){
 wstring out;
 for(auto& host:hosts){if(!out.empty())out+=L",";out+=host;}
 return out;
}
void addApp(wstring path={}){
 if(ctl::legacy||!model.ready()){tell(L"Uygulama kapsamı için güncel LovellDPI hizmeti gerekir.",true);return;}
 auto paths=ctl::decodeApps(model.s.cfg.apps);
 if(paths.size()>=5){tell(L"En fazla beş uygulama ekleyebilirsin.",true);return;}
 if(path.empty()){
    modal=true;HRESULT hr=desk::pickApp(win,path);modal=false;
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return;
    if(FAILED(hr)){tell(L"Dosya seçici açılamadı. EXE dosyasını pencereye bırak.",true);return;}
 }
 if(!desk::appPath(path)){tell(L"Yerel diskte geçerli bir EXE veya EXE kısayolu seç.",true);return;}
 for(const auto& old:paths)if(!_wcsicmp(old.c_str(),path.c_str())){tell(L"Bu uygulama zaten kapsamda.");return;}
 paths.push_back(path);auto cfg=model.s.cfg;cfg.apps=ctl::encodeApps(paths);
 if(!ctl::valid(cfg)){tell(L"Bu uygulamanın yolu desteklenmiyor.",true);return;}
 appAdded=true;request({ctl::Act::Apply,cfg});
}
void removeApp(int index){
 auto paths=ctl::decodeApps(model.s.cfg.apps);
 if(index<0||index>=(int)paths.size())return;
 paths.erase(paths.begin()+index);auto cfg=model.s.cfg;cfg.apps=ctl::encodeApps(paths);
 if(!ctl::valid(cfg)){tell(L"En az bir uygulama veya site kapsamda kalmalı.",true);return;}
 request({ctl::Act::Apply,cfg});
}
void addSite(){
 wchar_t raw[2050]{};
 GetWindowTextW(siteEditor,raw,(int)std::size(raw));
 wstring url(raw),host;
 auto first=url.find_first_not_of(L" \t\r\n");
 if(first!=wstring::npos){
    url=url.substr(first,url.find_last_not_of(L" \t\r\n")-first+1);
    if(url.find(L"://")==wstring::npos)url=L"https://"+url;
 }
 if(!desk::siteHost(url,host)){
    tell(L"Geçerli bir HTTP veya HTTPS adresi yaz. Kullanıcı adı ve parola içeren bağlantılar kaydedilmez.",true);return;
 }
 for(auto& old:model.extraSites)if(!_wcsicmp(old.c_str(),url.c_str())){
    tell(L"Bu site bağlantısı zaten listede.");return;
 }
 if(model.extraSites.size()>=5){tell(L"En fazla beş site bağlantısı ekleyebilirsin.",true);return;}
 auto oldSites=model.extraSites;
 auto updated=model.extraSites;updated.push_back(url);
 auto oldManaged=model.managedDomains;
 auto managed=oldManaged;
 auto cfg=model.s.cfg;
 if(!ctl::legacy&&!containsValue(splitHosts(cfg.sites),host)){
    managed.push_back(host);
    auto hosts=splitHosts(cfg.sites);hosts.push_back(host);
    cfg.sites=joinHosts(hosts);
    if(!ctl::valid(cfg)){tell(L"Alan adı sınırı dolu. Önce Uygulamalar ekranında listeden bir adres çıkar.",true);return;}
 }
 if(managed!=oldManaged&&!desk::saveItems(L"WebsiteDomains",managed)){
    tell(L"Site alan adı kaydedilemedi.",true);return;
 }
 if(!desk::saveItems(L"Websites",updated)){
    if(managed!=oldManaged)desk::saveItems(L"WebsiteDomains",oldManaged);
    tell(L"Site listesi kaydedilemedi.",true);return;
 }
 model.extraSites=std::move(updated);
 model.managedDomains=std::move(managed);
 pendingUrl=url;restartPage=LinkPage;
 model.siteDraft.clear();SetWindowTextW(siteEditor,L"");sync();
 if(cfg!=model.s.cfg||model.s.running){
    previousSites=oldSites;previousManaged=oldManaged;sitePending=true;
    request({cfg==model.s.cfg?ctl::Act::Restart:ctl::Act::Apply,cfg});
    return;
 }
 finishSiteChange(true);restartPanel(LinkPage);
}
void removeSite(int index){
 if(index<0||index>=(int)model.extraSites.size())return;
 wstring removedHost;desk::siteHost(model.extraSites[index],removedHost);
 auto oldSites=model.extraSites;auto oldManaged=model.managedDomains;
 auto updated=model.extraSites;updated.erase(updated.begin()+index);
 auto managed=model.managedDomains;
 auto cfg=model.s.cfg;
 bool remains=false;
 for(const auto& value:updated){wstring host;if(desk::siteHost(value,host)&&host==removedHost)remains=true;}
 bool owned=containsValue(managed,removedHost)&&!remains;
 if(owned){
    managed.erase(std::remove(managed.begin(),managed.end(),removedHost),managed.end());
    if(!ctl::legacy&&!model.s.error){
       auto hosts=splitHosts(cfg.sites);
       hosts.erase(std::remove(hosts.begin(),hosts.end(),removedHost),hosts.end());
       cfg.sites=joinHosts(hosts);
    }
 }
 if(!desk::saveItems(L"Websites",updated)){tell(L"Site listesi kaydedilemedi.",true);return;}
 if(!desk::saveItems(L"WebsiteDomains",managed)){
    desk::saveItems(L"Websites",model.extraSites);
    tell(L"Site ayarları kaydedilemedi.",true);return;
 }
 model.extraSites=std::move(updated);model.managedDomains=std::move(managed);
 if(!ctl::legacy&&!model.s.error&&cfg!=model.s.cfg){previousSites=oldSites;previousManaged=oldManaged;sitePending=true;request({ctl::Act::Apply,cfg});return;}
 tell(L"Site kısayolu kaldırıldı.");
}

void applySites(ctl::Config c){
 wchar_t value[1400]{};GetWindowTextW(editor,value,(int)std::size(value));
 wstring list;
 std::wistringstream input(value);
 bool added=false;auto existing=splitHosts(c.sites);
 for(wstring item;input>>item;){
    if(item.find(L"://")!=wstring::npos){wstring host;if(!desk::siteHost(item,host)){tell(L"Geçersiz site bağlantısı.",true);return;}item=host;}
    for(auto& ch:item)if(ch>=L'A'&&ch<=L'Z')ch+=32;
    if(!ctl::goodHost(item)){tell(L"Geçerli bir alan adı veya tam URL yaz.",true);return;}
    if(containsValue(splitHosts(list),item))continue;
    if(!containsValue(existing,item))added=true;
    if(!list.empty())list+=L",";
    list+=item;
 }
 if(!ctl::validSites(list)){tell(L"En çok 16 alan adı ve toplam 1024 karakter eklenebilir.",true);return;}
 c.sites=list;
 auto owned=model.managedDomains;
 owned.erase(std::remove_if(owned.begin(),owned.end(),[&](const wstring& host){return !containsValue(splitHosts(list),host);}),owned.end());
 if(!ctl::valid(c)){tell(L"En az bir uygulama, site veya yerleşik grup seçili olmalı.",true);return;}
 if(owned!=model.managedDomains){
    if(!desk::saveItems(L"WebsiteDomains",owned)){tell(L"Alan adı sahipliği kaydedilemedi.",true);return;}
    previousSites=model.extraSites;previousManaged=model.managedDomains;sitePending=true;model.managedDomains=owned;
 }
 if(c==model.s.cfg){finishSiteChange(true);tell(L"Liste güncel.");return;}
 if(added)restartPage=Apps;
 request({ctl::Act::Apply,c});
}
void prefToggle(const wchar_t* key,bool& setting){
 if(!desk::write(key,setting?L"0":L"1")){tell(L"Tercih kaydedilemedi.",true);return;}
 setting=!setting;model.note(L"Panel tercihi güncellendi.");sync();
}

void command(int id){
 using A=ctl::Act;
 if(id<First||id>=Last||modal)return;
 if(!model.message.empty()&&model.btn[id-First].r.y>=600){model.message.clear();model.warn=false;sync();return;}
 auto &b=model.btn[id-First];if(!b.enabled||!b.r.w)return;
 if(id>=Home&&id<=Journal){page(id);return;}
 auto c=model.s.cfg;
 if(id>=M0&&id<M0+ctl::methodCount){c.method=id-M0;request({A::Apply,c});return;}
 if(id>=D0&&id<=D2){c.dns=id-D0;if(c!=model.s.cfg)request({A::Apply,c});return;}
 if(id>=Load0&&id<=Load2){
    if(ctl::deserialize(model.slots[id-Load0],c)&&c!=model.s.cfg)request({A::Apply,c});
    return;
 }
 if(id>=Save0&&id<=Save2){
    int i=id-Save0;
    if(!model.slots[i].empty()&&!confirm(wstring(presets[i])+L" profili güncel ayarlarla değiştirilsin mi?"))return;
    auto val=ctl::serialize(c);
    if(desk::write(slotKeys[i],val)){model.slots[i]=val;tell(wstring(presets[i])+L" profili kaydedildi.");}
    else tell(L"Profil kaydedilemedi.",true);
    return;
 }
 if(id>=AppOpen0&&id<=AppOpen4){int i=id-AppOpen0;if(i<(int)model.extraApps.size()&&!desk::open(model.extraApps[i]))tell(L"Uygulama açılamadı.",true);return;}
 if(id>=AppRemove0&&id<=AppRemove4){removeApp(id-AppRemove0);return;}
 if(id>=SiteOpen0&&id<=SiteOpen4){int i=id-SiteOpen0;if(i<(int)model.extraSites.size()&&!desk::open(model.extraSites[i]))tell(L"Site açılamadı.",true);return;}
 if(id>=SiteRemove0&&id<=SiteRemove4){removeSite(id-SiteRemove0);return;}
 if(id==AddApp){addApp();return;}
 if(id==SaveUrl){addSite();return;}
 if((id>=Ext0&&id<=Ext6)||id==Tun){
    int i=id==Tun?7:id-Ext0;bool on=(id==Tun?model.tun:model.others[i])==1;
    if(on&&(model.s.running||model.s.automatic||ctl::overlap(model.others,i))){tell(ctl::errorText(ctl::conflict),true);return;}
    if(confirm(wstring(i==7?L"SplitWire TUN":ctl::otherLabels[i])+(on?L" hizmeti başlatılsın mı?":L" hizmeti durdurulsun mu?")+(!on&&(i==5||i==6)?L"\n\nWindows ile otomatik başlatma da kapatılacak. Bağlantı değişebilir.":L"\n\nBağlantı değişebilir. Hizmetin başlangıç ayarı korunacak.")))request({on?A::ExternalOn:A::ExternalOff,{},i});
    return;
 }
 switch(id){
 case Close:PostMessageW(win,WM_CLOSE,0,0);break;
 case Minimize:ShowWindow(win,SW_MINIMIZE);break;
 case Refresh:update(true);tell(L"Hizmet ve ağ bilgileri güncellendi.");break;
 case Power:request({model.s.running?A::Off:A::On});break;
 case Restart:request({A::Restart});break;
 case Startup:request({model.s.automatic?A::Manual:A::Auto});break;
 case Discord:case Roblox:
    c.mask^=id==Discord?1:2;
    if(!ctl::valid(c)){tell(L"En az bir uygulama, site veya yerleşik grup seçili olmalı.",true);return;}
    request({A::Apply,c});break;
 case CancelFind:
    if(cancelEvent&&SetEvent(cancelEvent)){model.cancelling=true;model.current=L"Test durduruluyor. Önceki ayarlar geri yükleniyor…";sync();}
    break;
 case Channel:case StableOnly:case PtbOnly:model.channel=id-Channel;sync();break;
 case FilterFailed:model.failedOnly=!model.failedOnly;sync();break;
 case GoLinks:page(LinkPage);break;
 case Find:
    if(!model.s.cfg.discord()&&!model.s.cfg.roblox()){tell(L"Otomatik arama için Discord veya Roblox grubunu seç. Özel uygulamalar için profili elle seç.",true);break;}
    if(confirm(L"En hızlı profil bulunsun mu?\n\nTüm profiller sırayla denenir ve bağlantı testini geçenler arasından en düşük ms değerini veren profil açık kalır. Bu işlem yaklaşık bir dakika sürebilir ve hizmet birkaç kez yeniden başlar. İptal veya hata durumunda önceki ayarlar geri yüklenir."))
       {findStart=c.method;request({A::Find,{},c.discord()?model.channel:0});}
    break;
 case Restore:
    if(confirm(L"Discord, Roblox, Dengeli profil ve Yandex DNS geri yüklensin mi?\n\nÖzel EXE ve alan kuralları kaldırılacak. Hizmetin açık veya kapalı olması ve Windows başlangıç tercihi korunacak."))request({A::Restore});break;
 case Probe:probe();break;
 case Target:case TargetR:case TargetCf:case TargetGw:
    if(model.target!=id-Target){stopProbe();model.target=id-Target;sync();}break;
 case ShowProfile:page(Profiles);break;
 case More:page(Apps);break;
 case ShowTest:page(Tests);if(!model.tested&&!model.testing)startTest();break;
 case Test:startTest();break;
 case ClearSites:SetWindowTextW(editor,L"");SetFocus(editor);break;
 case SaveSites:applySites(c);break;
 case Domains:model.domainView=!model.domainView;sync();break;
 case Theme:prefToggle(L"Black",model.black);break;
 case Tray:prefToggle(L"Tray",model.tray);break;
 case AutoTest:prefToggle(L"Test",model.autoTest);break;
 case Reset:
    if(confirm(L"Panel tercihleri ve üç kayıtlı profil silinsin mi?\n\nÇalışan hizmet ve ağ ayarları korunacak.")){
       bool ok=true;for(auto k:{L"Black",L"Tray",L"Test",L"Home",L"Work",L"Mobile",L"Apps",L"Websites",L"WebsiteDomains"}){
          LONG e=RegDeleteKeyValueW(HKEY_CURRENT_USER,desk::pref,k);if(e&&e!=ERROR_FILE_NOT_FOUND)ok=false;
       }
       model.preferences();tell(ok?L"Panel tercihleri sıfırlandı.":L"Bazı tercihler sıfırlanamadı.",!ok);
    }break;
 case Integrity:{
    auto e=ctl::checkFiles();tell(e?ctl::errorText(e):L"Hizmet, WinDivert ve alan listeleri doğrulandı.",e!=0);break;
 }
 case Copy:case CopyLog:{
    bool ok=desk::copy(win,model.report(id==CopyLog));tell(ok?L"Rapor panoya kopyalandı.":L"Panoya erişilemedi.",!ok);break;
 }
 case ClearLog:model.log.clear();model.message.clear();sync();break;
 case Web:open(L"https://github.com/cagritaskn/SplitWire-Turkey");break;
 case Split:{
    wstring exe=desk::splitApp();
    if(!exe.empty()&&!IsUserAnAdmin())open(exe);
    else if(!exe.empty())notify(L"SplitWire-Turkey uygulamasını Başlat menüsünden açabilirsin.");
    else open(L"https://github.com/cagritaskn/SplitWire-Turkey/releases/latest");
    break;
 }
 case Help:notify(L"LovellDPI  2.7.0  •  Windows x64\n\nAlan adı bazlı bağlantı yönetimi.\n\nGoodbyeDPI 0.2.3rc3 + master yamaları  •  Apache 2.0\nWinDivert 2.2  •  LGPLv3\nSplitWire-Turkey  •  MIT  •  Çağrı Taşkın\n\nAyrıntılar kurulum dizinindeki Lisanslar klasöründe.");break;
 case Guide:{
    auto file=ctl::dest+L"\\Kullanim.txt";
    if(!ctl::legacy && GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES)open(file);
    else notify(L"LovellDPI  •  Hızlı başlangıç\n\nGüç düğmesi hizmeti açar veya kapatır. Kapatmak otomatik başlatmayı da kapatır. Pencereyi kapatmak hizmeti durdurmaz.\n\nProfiller bölümünde DNS seçebilir, ağın için çalışan profili arayabilir ve üç konuma kaydedebilirsin. Bağlantı testi Discord PTB ve Roblox başlatıcıya erişimi de denetler.\n\nUyumluluk modunda eski hizmetin dosyaları korunur. Özel alan adları, Quad9 ve tek başına Roblox yeni MSI paketinde bulunur.");
    break;
 }
 }
}

wstring trayTip(){
 auto& s=model.s;
 wstring t=L"LovellDPI  ·  ";
 t+=s.error?L"Hizmet hatası":s.running?L"Koruma açık":L"Kapalı";
 if(!s.error)t+=wstring(L"\n")+ctl::methods[s.cfg.method]+L"  ·  DNS "+ctl::dnsNames[s.cfg.dns];
 if(model.sample.received)t+=L"\nPing "+model.latency()+L"  ·  jitter "+model.jitterText();
 if(t.size()>=127)t.resize(127);
 return t;
}
NOTIFYICONDATAW trayInfo(){
 NOTIFYICONDATAW n{};n.cbSize=sizeof(n);n.hWnd=win;n.uID=1;
 n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;n.uCallbackMessage=trayMessage;
 n.hIcon=(HICON)LoadImageW(app,MAKEINTRESOURCEW(10),IMAGE_ICON,16,16,LR_SHARED);
 wcsncpy_s(n.szTip,trayTip().c_str(),_TRUNCATE);return n;
}
void refreshTray(){
 if(!inTray)return;
 auto n=trayInfo();n.uFlags=NIF_TIP;Shell_NotifyIconW(NIM_MODIFY,&n);
}
bool trayIcon(bool show){
 auto n=trayInfo();
 if(show){inTray=Shell_NotifyIconW(NIM_ADD,&n)!=0;return inTray;}
 if(inTray)Shell_NotifyIconW(NIM_DELETE,&n);
 inTray=false;return true;
}
void reveal(){
 trayIcon(false);ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);update(true);
}
void trayMenu(){
 update(true);
 POINT pt;GetCursorPos(&pt);HMENU m=CreatePopupMenu();
 AppendMenuW(m,MF_STRING,1,L"LovellDPI’yi aç");
 AppendMenuW(m,MF_STRING|(model.ready()?MF_ENABLED:MF_GRAYED),2,model.s.running?L"Hizmeti kapat":L"Hizmeti aç");
 bool canFind=model.ready()&&(model.s.cfg.discord()||model.s.cfg.roblox());
 AppendMenuW(m,MF_STRING|(canFind?MF_ENABLED:MF_GRAYED),4,L"En hızlı profili bul");
 AppendMenuW(m,MF_SEPARATOR,0,nullptr);
 AppendMenuW(m,MF_STRING,3,L"Panelden çık");
 SetForegroundWindow(win);
 int click=TrackPopupMenu(m,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,win,nullptr);
 DestroyMenu(m);PostMessageW(win,WM_NULL,0,0);
 if(click==1)reveal();
 if(click==2){reveal();page(Home);command(Power);}
 if(click==4){reveal();page(Profiles);command(Find);}
 if(click==3&&!model.changing())DestroyWindow(win);
}
LRESULT CALLBACK child(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR){
 int i=(int)id;
 switch(msg){
  case WM_MOUSEMOVE:
    if(model.hot!=i){
      TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,h,0};TrackMouseEvent(&event);
      model.hot=i;redraw();
    }
    break;
  case WM_MOUSELEAVE: if(model.hot==i) {model.hot=0;redraw();} break;
  case WM_LBUTTONDOWN: kb=false;model.focus=0;model.down=i;redraw();break;
  case WM_CAPTURECHANGED:case WM_LBUTTONUP:
    if(model.down){model.down=0;redraw();}break;
  case WM_SETCURSOR:
    if(IsWindowEnabled(h)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
  case WM_SETFOCUS: model.focus=kb?i:0;redraw();break;
  case WM_KILLFOCUS: model.focus=0;redraw();break;
  case WM_ERASEBKGND:return TRUE;
  case WM_NCDESTROY:RemoveWindowSubclass(h,child,id);break;
 }
 return DefSubclassProc(h,msg,w,l);
}
RECT dimensions(UINT dpi,HMONITOR monitor){
 MONITORINFO info{};info.cbSize=sizeof(info);GetMonitorInfoW(monitor,&info);
 RECT r=info.rcWork;
 scale=std::min({dpi/96.f,(r.right-r.left-32)/(float)W,(r.bottom-r.top-(int)(24*dpi/96))/(float)H});
 scale=std::max(.6f,scale);
 RECT whole={0,0,px(W),px(H)};
 AdjustWindowRectExForDpi(&whole,style,FALSE,0,dpi);
 LONG width=whole.right-whole.left,height=whole.bottom-whole.top;
 LONG x=r.left+(r.right-r.left-width)/2,y=r.top+(r.bottom-r.top-height)/2;
 return RECT{x,y,x+width,y+height};
}

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==restartExplorer&&restartExplorer&&inTray){
    inTray=false;if(!trayIcon(true))reveal();return 0;
 }
 switch(msg){
 case WM_CREATE:{
    win=h;model.preferences();model.s=ctl::inspect();model.extraApps=ctl::decodeApps(model.s.cfg.apps);model.nic=desk::adapter();model.others=ctl::others();
    for(int i=First;i<Last;i++){
       auto b=CreateWindowExW(0,L"BUTTON",L"",WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,
         0,0,1,1,h,(HMENU)(INT_PTR)i,app,nullptr);
       if(!b)return -1;
       buttons[i-First]=b;SetWindowSubclass(b,child,i,0);
    }
    editor=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL|WS_VSCROLL,0,0,1,1,h,(HMENU)(INT_PTR)editID,app,nullptr);
    if(!editor)return -1;
    siteEditor=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,h,(HMENU)(INT_PTR)siteEditID,app,nullptr);
    if(!siteEditor)return -1;
    editBackground=CreateSolidBrush(RGB(12,12,12));sizeEditor();SendMessageW(editor,EM_SETLIMITTEXT,1200,0);fillSites();SendMessageW(siteEditor,EM_SETLIMITTEXT,2048,0);SendMessageW(siteEditor,EM_SETCUEBANNER,TRUE,(LPARAM)L"example.org");
    DWORD corner=2;BOOL dark=TRUE;
    DwmSetWindowAttribute(h,20,&dark,sizeof(dark));DwmSetWindowAttribute(h,33,&corner,sizeof(corner));
    restartExplorer=RegisterWindowMessageW(L"TaskbarCreated");
    model.note(ctl::legacy?L"Mevcut hizmet algılandı. Uyumluluk modu açıldı.":L"LovellDPI paneli açıldı.");
    if(model.s.error)model.note(ctl::errorText(model.s.error));
    else if(ctl::overlap(model.others))model.note(L"Başka bir bağlantı hizmeti çalışıyor.");
    view::anim.from(view::KeyPage,0);sync();SetTimer(h,1,6000,nullptr);
    if(firstRunPending())PostMessageW(h,WM_APP+7,0,0);
    else if(model.autoTest&&!selfTesting)PostMessageW(h,WM_APP+6,0,0);
    return 0;
 }
 case WM_APP+6:if(!inTray)startTest();return 0;
 case WM_APP+7:{
    update(true);
    if(inTray||!firstRunPending()||!model.ready())return 0;
    page(Profiles);
    model.note(L"İlk kullanım: profiller tek tek deneniyor.");
    findStart=model.s.cfg.method;
    request({ctl::Act::Find,{},model.s.cfg.discord()?model.channel:0});
    return 0;
 }
 case WM_DROPFILES:{
    HDROP drop=(HDROP)w;
    wchar_t file[512]{};auto count=DragQueryFileW(drop,0xffffffff,nullptr,0);
    auto n=DragQueryFileW(drop,0,file,(UINT)std::size(file));DragFinish(drop);
    if(modal||model.changing())return 0;
    if(count!=1||!n||n>=511){tell(L"Her seferinde tek bir EXE veya kısayol bırak.",true);return 0;}
    addApp(file);return 0;
 }
 case WM_NCHITTEST:{
    POINT p{(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);
    if(p.x>=0&&p.y>=0&&p.y<px(98)){
       for(auto& i:model.btn)if(i.r.w){auto r=rect(i.r);if(PtInRect(&r,p))return HTCLIENT;}
       return HTCAPTION;
    }
    return HTCLIENT;
 }
 case WM_NCLBUTTONDBLCLK:return 0;
 case WM_CTLCOLOREDIT:
    if((HWND)l==editor||(HWND)l==siteEditor){SetBkColor((HDC)w,RGB(12,12,12));SetTextColor((HDC)w,RGB(240,244,246));return (LRESULT)editBackground;}break;
 case WM_DPICHANGED:{
    auto suggested=(RECT*)l;auto r=dimensions(HIWORD(w),MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST));
    release();
    SetWindowPos(h,nullptr,suggested->left,suggested->top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
    sizeEditor();sync();return 0;
 }
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
    PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);render();
    BitBlt(dc,0,0,px(W),px(H),cache,0,0,SRCCOPY);EndPaint(h,&ps);return 0;
 }
 case WM_DRAWITEM:{
    auto item=(DRAWITEMSTRUCT*)l;
    if(item&&item->CtlType==ODT_BUTTON&&item->CtlID>=First&&item->CtlID<Last){
       render();auto r=box((int)item->CtlID);
       BitBlt(item->hDC,0,0,r.right-r.left,r.bottom-r.top,cache,r.left,r.top,SRCCOPY);
       return TRUE;
    }break;
 }
 case WM_COMMAND:
    if(LOWORD(w)==siteEditID&&HIWORD(w)==EN_CHANGE){wchar_t text[2050]{};GetWindowTextW(siteEditor,text,(int)std::size(text));model.siteDraft=text;return 0;}
    if(HIWORD(w)==BN_CLICKED)command(LOWORD(w));return 0;
 case WM_TIMER:
    if(w==4){
       auto now=GetTickCount64();float dt=std::min(.05f,(now-animTick)/1000.f);animTick=now;
       if(inTray||IsIconic(h)||!view::anim.step(dt)){KillTimer(h,4);animating=false;}
       if(!inTray)redraw();
       return 0;
    }
    if(w==3){
       if(cancelEvent&&!model.cancelling){
          auto active=ctl::inspect();
          if(!active.error&&active.running){
             int total=ctl::methodLimit(),step=(active.cfg.method-findStart+total)%total+1;
             auto t=wstring(ctl::methods[active.cfg.method])+L"   •   "+std::to_wstring(step)+L" / "+std::to_wstring(total)+L"   •   ms ölçülüyor…";
             if(t!=model.current){model.current=t;if(!inTray)redraw();}
          }
       }
    }
    else if(w==2){KillTimer(h,2);model.message.clear();model.warn=false;if(!inTray)sync();}
    else if(!model.changing()&&!IsIconic(h)&&!inTray&&!modal)update();
    return 0;
 case WM_ACTIVATE:if(LOWORD(w)!=WA_INACTIVE&&!model.busy()&&!modal)update();break;
 case pingUpdate:{
    if(w!=generation.load()||!model.pinging)return 0;
    unsigned n=(unsigned)((l>>24)&255);
    if(n>diag::total)return 0;
    model.sample={n,(unsigned)((l>>16)&255),(unsigned)(l&0xffff),n==0};
    if(n)model.values[n-1]=(unsigned)(l>>32);
    if(!n||n==diag::total){
       model.pinging=false;model.note(model.pingTitle()+L"   •   "+model.latency()+L"   •   jitter "+model.jitterText()+L"   •   "+model.loss());refreshTray();
       if(!inTray)sync();
    }else if(!inTray)redraw();
    return 0;
 }
 case testReady:{
    std::unique_ptr<net::Results> r((net::Results*)l);
    model.testing=false;
    if(w==model.version&&r){
       model.tested=true;model.tests=*r;model.testTime=desk::clockText();model.note(L"Bağlantı testi tamamlandı. "+model.score());
    }else model.note(L"Bağlantı testi iptal edildi.");
    if(!inTray)sync();return 0;
 }
 case actionDone:{
    int reopen=restartPage;bool addedApp=appAdded;appAdded=false;
    finishSiteChange(w==0);
    auto req=model.pending;
    if(cancelEvent){CloseHandle(cancelEvent);cancelEvent=nullptr;KillTimer(win,3);}
    model.pending={};update(true);
    if(req.act==ctl::Act::Find)model.loadFind();
    // The first-run search is done once per version, unless it failed for a
    // temporary reason (busy service, conflicting tool, 429/5xx): then it retries next launch.
    if(req.act==ctl::Act::Find&&(w==0||w==ctl::noWinner||w==ctl::cancelled||w==ERROR_CANCELLED))desk::write(L"FirstFind",firstRunVersion);
    if(w){tell(ctl::errorText((DWORD)w),true);return 0;}
    if(reopen){restartPanel(reopen);return 0;}
    if(addedApp){
       page(LinkPage);
       if(model.s.cfg.apps!=req.cfg.apps)tell(L"Uygulama kaydı doğrulanamadı.",true);
       else tell(L"Uygulama eklendi. Yeni bağlantılar için uygulamayı yeniden aç.");
       return 0;
    }
    using A=ctl::Act;
    wstring text;
    switch(req.act){
    case A::Find:{
       // LastFind = method|ms|perfect, written by the elevated helper.
       auto r=desk::read(L"LastFind");auto a=r.find(L'|'),b=a==wstring::npos?a:r.find(L'|',a+1);
       bool ours=a!=wstring::npos&&r.substr(0,a)==std::to_wstring(model.s.cfg.method);
       bool perfect=ours&&b!=wstring::npos&&r.substr(b+1)==L"1";
       text=wstring(ctl::methods[model.s.cfg.method])+(perfect?L" seçildi. discord.com tüm denemelerde açıldı":L" en hızlı profil olarak seçildi");
       if(ours)text+=L"  ·  ortalama "+r.substr(a+1,b==wstring::npos?wstring::npos:b-a-1)+L" ms";
       break;}
    case A::Apply:text=L"Ayarlar kaydedildi. "+wstring(ctl::groups[model.s.cfg.mask])+L"  ·  "+ctl::methods[model.s.cfg.method]+L"  ·  DNS "+ctl::dnsNames[model.s.cfg.dns];break;
    case A::Auto:case A::Manual:text=model.s.automatic?L"Windows ile başlatma açıldı.":L"Windows ile başlatma kapatıldı.";break;
    case A::ExternalOn:case A::ExternalOff:text=wstring(req.index==7?L"SplitWire TUN":ctl::otherLabels[req.index])+(req.act==A::ExternalOn?L" başlatıldı.":L" durduruldu.");break;
    case A::Off:text=L"Hizmet ve otomatik başlatma kapatıldı.";break;
    case A::Restore:text=L"Başlangıç profili geri yüklendi.";fillSites();break;
    default:text=L"Hizmet çalışıyor.";break;
    }
    tell(text);return 0;
 }
 case trayMessage:
    if(l==WM_LBUTTONUP)reveal();
    if(l==WM_RBUTTONUP)trayMenu();
    return 0;
 case WM_CLOSE:
    if(model.changing()){MessageBeep(MB_ICONINFORMATION);return 0;}
    if(model.tray&&trayIcon(true)){ShowWindow(h,SW_HIDE);release();return 0;}
    DestroyWindow(h);return 0;
 case WM_DESTROY:
    ++generation;KillTimer(h,1);KillTimer(h,2);trayIcon(false);release();
    if(editFont)DeleteObject(editFont);if(editBackground)DeleteObject(editBackground);
    PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
#ifdef PREVIEW
#include "previews.hpp"
#endif
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
 SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
 SetDllDirectoryW(L"");app=instance;
 int argc=0;
 auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
 if(!argv)return (int)ctl::INVALID_ACTION;
 wstring arg=argc==2?argv[1]:L"";LocalFree(argv);
 try{ctl::detect();}catch(...){}
 ctl::detectEngine();
 if(argc==2&&arg==L"--check-install"){
    auto state=ctl::inspect();
    return (int)(state.error?state.error:ctl::checkFiles());
 }
 bool self=argc==2&&arg==L"--self-test";
 selfTesting=self;
 int restored=arg==L"--saved-site"?LinkPage:arg==L"--saved-domains"?Apps:0;
 if(argc>1&&!self&&!restored){
    auto req=ctl::parse(arg);
    if(req.act==ctl::Act::Invalid)return (int)ctl::INVALID_ACTION;
    if(!IsUserAnAdmin())return ERROR_ACCESS_DENIED;
    return (int)ctl::run(req);
 }
 struct Session{HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);~Session(){if(SUCCEEDED(hr))CoUninitialize();}} com;
 GraphicsSession graphics;
 if(!graphics.handle||!logo||logo->GetLastStatus()!=Ok)return 1;
 #ifdef PREVIEW
 return previews();
 #endif
 ctl::Handle singleton(self?nullptr:CreateMutexW(nullptr,FALSE,L"Local\\LovellDPI.Window.B7E71"));
 if(singleton.h&&GetLastError()==ERROR_ALREADY_EXISTS){
    if(auto prev=FindWindowW(windowClass,nullptr))PostMessageW(prev,trayMessage,1,WM_LBUTTONUP);
    return 0;
 }
 instanceLock=&singleton;
 INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&icc);
 WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.hInstance=instance;wc.lpfnWndProc=proc;wc.lpszClassName=windowClass;
 wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(10));
 wc.hIconSm=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(10),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
 if(!RegisterClassExW(&wc))return 1;
 RECT pos=dimensions(GetDpiForSystem(),MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY));
 HWND h=CreateWindowExW(0,windowClass,title,style,
   pos.left,pos.top,pos.right-pos.left,pos.bottom-pos.top,nullptr,nullptr,instance,nullptr);
 if(!h)return 1;

 if(self){
    int failure=0;
    model.autoTest=false;
    if(!logo||logo->GetWidth()<32)return 31;
    // Exercise the same app-selection path without issuing any service command.
    auto prior=model.s;bool compatibility=ctl::legacy;
    ctl::legacy=false;model.s={};model.extraApps.clear();
    wchar_t current[1024]{};GetModuleFileNameW(nullptr,current,1024);
    page(Apps);
    if(!model.btn[AddApp-First].enabled)return 740+(int)!model.ready();
    addApp(current);
    auto candidate=model.pending;
    if(candidate.act!=ctl::Act::Apply||ctl::decodeApps(candidate.cfg.apps)!=std::vector<wstring>{current}||
       ctl::parse(ctl::flag(candidate)).cfg!=candidate.cfg)if(!failure)failure=__LINE__;
    if(!iconCache.get(0,current))if(!failure)failure=__LINE__;
    model.pending={};appAdded=false;
    model.managedDomains.clear();SetWindowTextW(editor,L"https://example.org/path\r\nexample.org");
    applySites(model.s.cfg);
    if(restartPage!=Apps||model.pending.cfg.sites!=L"example.org")if(!failure)failure=__LINE__;
    model.pending={};restartPage=0;model.s=prior;ctl::legacy=compatibility;
    fillSites();page(Home);
    for(int p=Home;p<=Journal;p++){
       SendMessageW(buttons[p-First],BM_CLICK,0,0);
       if(model.page!=p)if(!failure)failure=__LINE__;
       for(int i=First;i<Last;i++){
           auto r=model.btn[i-First].r;
           if(r.w&&!(GetWindowLongPtrW(buttons[i-First],GWL_STYLE)&WS_VISIBLE))if(!failure)failure=__LINE__;
           if(r.w<0||r.h<0||r.x<0||r.y<0||r.x+r.w>W||r.y+r.h>H)if(!failure)failure=__LINE__;
       }
       for(auto &b:model.btn)if(b.r.w&&b.name.empty())if(!failure)failure=__LINE__;
    }
    page(Home);command(GoLinks);
    if(model.page!=LinkPage||!model.btn[AddApp-First].r.w||!model.btn[SaveUrl-First].r.w)if(!failure)failure=__LINE__;
    SetWindowTextW(siteEditor,L"example.org");page(Home);page(LinkPage);
    if(model.siteDraft!=L"example.org")if(!failure)failure=__LINE__;
    SetWindowTextW(siteEditor,L"");
    page(Tests);model.tested=true;sync();command(FilterFailed);
    if(!model.failedOnly)if(!failure)failure=__LINE__;
    command(FilterFailed);model.tested=false;
    page(Profiles);
    if(model.btn[Channel-First].enabled){
       for(int i=1;i<=3;i++){command(Channel+i%3);if(model.channel!=i%3)if(!failure)failure=__LINE__;}
    }
    page(Tests);
    for(int i=0;i<4;i++){command(Target+i);if(model.target!=i)if(!failure)failure=__LINE__;}
    page(Home);
    for(int id:{Power,Discord,Roblox,Probe,ShowProfile,More,Startup,ShowTest})if(!model.btn[id-First].r.w)if(!failure)failure=__LINE__;
    if(ctl::legacy&&(!model.s.error&&ctl::checkFiles()!=0))if(!failure)failure=__LINE__;
    if(GetFileAttributesW((ctl::dest+L"\\LovellEngine.exe").c_str())!=INVALID_FILE_ATTRIBUTES){
      ctl::legacy=false;if(ctl::checkFiles())if(!failure)failure=__LINE__;
    }
    DestroyWindow(h);return failure;
 }
 DragAcceptFiles(h,TRUE);
 if(restored){page(restored);tell(L"Adres kaydedildi. Panel yeniden açıldı.");}
 ShowWindow(h,show);UpdateWindow(h);
 MSG msg{};
 while(GetMessageW(&msg,nullptr,0,0)>0){
    if(msg.message==WM_KEYDOWN){
       if((GetKeyState(VK_CONTROL)&0x8000)&&!modal&&!model.changing()){
          constexpr int pages[]={Home,Apps,LinkPage,Profiles,Tests};
          if(msg.wParam>='1'&&msg.wParam<='5'){page(pages[msg.wParam-'1']);continue;}
          if(msg.wParam=='K'){page(LinkPage);if(IsWindowEnabled(siteEditor))SetFocus(siteEditor);continue;}
          if(msg.wParam=='F'){page(Profiles);command(Find);continue;}
          if(msg.wParam=='T'){page(Tests);if(model.standby())startTest();continue;}
          if(msg.wParam=='P'){if(model.page!=Tests)page(Home);if(model.btn[Probe-First].enabled)probe();continue;}
          if(msg.wParam=='E'){if(model.page!=Services)page(Home);if(model.ready())command(Power);continue;}
       }
       if(msg.wParam==VK_ESCAPE){
          if(GetFocus()==editor)SetFocus(h);else PostMessageW(h,WM_CLOSE,0,0);
          continue;
       }
       if(msg.wParam==VK_F5){if(!model.busy())update(true);continue;}
       if(msg.wParam==VK_TAB){
          kb=true;
          HWND next=GetNextDlgTabItem(h,GetFocus()==h?nullptr:GetFocus(),GetKeyState(VK_SHIFT)<0);
          if(next)SetFocus(next);continue;
       }
       if(msg.wParam==VK_RETURN&&GetFocus()==siteEditor){command(SaveUrl);continue;}
       if(msg.wParam==VK_RETURN&&IsChild(h,GetFocus())&&GetFocus()!=editor&&GetFocus()!=siteEditor){
          SendMessageW(GetFocus(),BM_CLICK,0,0);continue;
       }
       if(GetFocus()==editor&&msg.wParam=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(editor,EM_SETSEL,0,-1);continue;}
    }
    TranslateMessage(&msg);DispatchMessageW(&msg);
 }
 return 0;
}









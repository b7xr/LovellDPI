#pragma once
#include <taskschd.h>
#include <wrl/client.h>
#include <commdlg.h>
#include <shobjidl.h>
#pragma comment(lib,"uuid.lib")
#include <sstream>
#include <deque>
#include <vector>
#include <iterator>
#pragma comment(lib,"taskschd.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"normaliz.lib")
namespace desk {
using std::wstring;
using std::vector;
using std::to_wstring;
constexpr auto pref=L"Software\\LovellDPI\\Panel";
wstring read(const wchar_t *name){
 wchar_t buf[12000]{};DWORD n=sizeof(buf);
 if(RegGetValueW(HKEY_CURRENT_USER,pref,name,RRF_RT_REG_SZ,nullptr,buf,&n)!=ERROR_SUCCESS)return {};
 return buf;
}
bool write(const wchar_t *name,const wstring& value){
 return RegSetKeyValueW(HKEY_CURRENT_USER,pref,name,REG_SZ,value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
vector<wstring> loadItems(const wchar_t* name){
 DWORD bytes=0;
 LSTATUS status=RegGetValueW(HKEY_CURRENT_USER,pref,name,RRF_RT_REG_MULTI_SZ,nullptr,nullptr,&bytes);
 if(status==ERROR_FILE_NOT_FOUND)return {};
 if(status!=ERROR_SUCCESS||bytes<2*sizeof(wchar_t)||bytes>1048576)return {};
 vector<wchar_t> buf(bytes/sizeof(wchar_t)+2,L'\0');
 DWORD size=DWORD(buf.size()*sizeof(wchar_t));
 status=RegGetValueW(HKEY_CURRENT_USER,pref,name,RRF_RT_REG_MULTI_SZ,nullptr,buf.data(),&size);
 vector<wstring> out;
 if(status!=ERROR_SUCCESS)return {};
 // 2.4 wrote two leading NULs instead of a final terminator.
 size_t begin=buf.size()>4&&!buf[0]&&!buf[1]&&buf[2]?2:0;
 for(size_t i=begin;i<buf.size()&&buf[i];){
    size_t n=wcsnlen_s(buf.data()+i,buf.size()-i);
    if(!n||n>(!_wcsicmp(name,L"Apps")?32767:2048)||n==buf.size()-i)return {};
    out.emplace_back(buf.data()+i,n);
    i+=n+1;
    if(out.size()>5)return {};
 }
 return out;
}
bool saveItems(const wchar_t* name,const vector<wstring>& values){
 if(values.size()>5)return false;
 vector<wchar_t> buf;
 for(const auto& value:values){
    if(value.empty()||value.size()>32767)return false;
    buf.insert(buf.end(),value.begin(),value.end());
    buf.push_back(L'\0');
 }
 buf.push_back(0);if(values.empty())buf.push_back(0);
 if(buf.size()>524288)return false;
 return RegSetKeyValueW(HKEY_CURRENT_USER,pref,name,REG_MULTI_SZ,buf.data(),DWORD(buf.size()*sizeof(wchar_t)))==ERROR_SUCCESS;
}
wstring splitApp(){
 for(auto folder:{CSIDL_PROGRAM_FILES,CSIDL_PROGRAM_FILESX86}){
    wchar_t path[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,folder,nullptr,SHGFP_TYPE_CURRENT,path)))continue;
    auto exe=wstring(path)+L"\\SplitWire-Turkey\\SplitWire-Turkey.exe";
    auto att=GetFileAttributesW(exe.c_str());
    if(att!=INVALID_FILE_ATTRIBUTES&&!(att&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return exe;
 }
 return {};
}
wstring clockText(){
 SYSTEMTIME t{};GetLocalTime(&t);
 wchar_t buf[16];swprintf_s(buf,L"%02d:%02d:%02d",t.wHour,t.wMinute,t.wSecond);return buf;
}
struct Adapter {
 wstring name=L"Çevrimdışı",link=L"Ağ bulunamadı",mtu=L"—";
};
Adapter adapter(){
 DWORD index=0;
 if(GetBestInterface(0x01010101,&index)!=NO_ERROR)return {};
 MIB_IF_ROW2 r{};r.InterfaceIndex=index;
 if(GetIfEntry2(&r)!=NO_ERROR||r.OperStatus!=IfOperStatusUp)return {};
 auto mbps=r.TransmitLinkSpeed/1000000;
 wstring speed=mbps>0&&mbps<10000000?(mbps%1000?to_wstring(mbps)+L" Mbps":to_wstring(mbps/1000)+L" Gbps"):L"Bağlı";
 MIB_IPINTERFACE_ROW ip{};InitializeIpInterfaceEntry(&ip);ip.Family=AF_INET;ip.InterfaceIndex=index;
 ULONG mtu=GetIpInterfaceEntry(&ip)==NO_ERROR?ip.NlMtu:r.Mtu;
 return {r.Alias,speed,to_wstring(mtu)};
}
wstring memory(DWORD n){
 if(!n)return L"—";
 wchar_t b[40];swprintf_s(b,L"%.1f MB",n/1024.0);
 wstring t=b;std::replace(t.begin(),t.end(),L'.',L',');return t;
}
bool copy(HWND w,const wstring& line){
 auto bytes=(line.size()+1)*sizeof(wchar_t);
 auto m=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!m)return false;
 auto p=GlobalLock(m);if(!p){GlobalFree(m);return false;}
 memcpy(p,line.c_str(),bytes);GlobalUnlock(m);
 bool done=false;
 if(OpenClipboard(w)){
    if(EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,m))done=true;
    CloseClipboard();
 }
 if(!done)GlobalFree(m);
 return done;
}
bool siteHost(const wstring& url,wstring& result){
 result.clear();
 if(url.empty()||url.size()>2048)return false;
 for(wchar_t ch:url)if(ch<=0x20||ch==0x7f||ch==0x22)return false;
 std::array<wchar_t,16> scheme{};
 std::array<wchar_t,256> host{},user{},password{};
 URL_COMPONENTS c{};c.dwStructSize=sizeof(c);
 c.lpszScheme=scheme.data();c.dwSchemeLength=(DWORD)scheme.size();
 c.lpszHostName=host.data();c.dwHostNameLength=(DWORD)host.size();
 c.lpszUserName=user.data();c.dwUserNameLength=(DWORD)user.size();
 c.lpszPassword=password.data();c.dwPasswordLength=(DWORD)password.size();
 if(!WinHttpCrackUrl(url.c_str(),(DWORD)url.size(),0,&c)||
    (c.nScheme!=INTERNET_SCHEME_HTTP&&c.nScheme!=INTERNET_SCHEME_HTTPS)||
    !c.dwHostNameLength||c.dwHostNameLength>=host.size()||c.dwUserNameLength||c.dwPasswordLength)return false;
 std::array<wchar_t,256> ascii{};
 int count=IdnToAscii(IDN_USE_STD3_ASCII_RULES,host.data(),(int)c.dwHostNameLength,ascii.data(),(int)ascii.size());
 if(count<1||count>=int(ascii.size()))return false;
 wstring domain(ascii.data(),count);
 std::transform(domain.begin(),domain.end(),domain.begin(),[](wchar_t ch){return wchar_t(towlower(ch));});
 if(domain.back()==L'.')domain.pop_back();
 if(domain.size()>253)return false;
 unsigned label=0,last=0;bool suffix=false;
 for(wchar_t ch:domain){
    if(ch==L'.'){if(!label||last==L'-')return false;label=0;suffix=false;}
    else{
      bool a=ch>=L'a'&&ch<=L'z';
      if(!a&&!(ch>=L'0'&&ch<=L'9')&&!(label&&ch==L'-'))return false;
      if(++label>63)return false;suffix|=a;
    }
    last=(unsigned)ch;
 }
 if(label<2||!suffix||last==L'-'||domain.find(L'.')==wstring::npos)return false;
 result=domain;return true;
}
wstring fileName(const wstring& path){
 auto p=path.find_last_of(L"\\/");
 return p==wstring::npos?path:path.substr(p+1);
}
bool appPath(wstring& path){
 auto suffix=[&](const wchar_t* ext){return path.size()>4&&!_wcsicmp(path.c_str()+path.size()-4,ext);};
 auto local=[&](){return path.size()>3&&path[1]==L':'&&path[2]==L'\\'&&GetDriveTypeW(path.substr(0,3).c_str())==DRIVE_FIXED;};
 if(!local())return false;
 if(suffix(L".lnk")){
    Microsoft::WRL::ComPtr<IShellLinkW> link;
    Microsoft::WRL::ComPtr<IPersistFile> file;
    wchar_t target[MAX_PATH]{};
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))||
       FAILED(link.As(&file))||FAILED(file->Load(path.c_str(),STGM_READ))||
       link->GetPath(target,MAX_PATH,nullptr,0)!=S_OK)return false;
    path=target;
 }
 if(!local()||!suffix(L".exe")||path.size()>500)return false;
 auto attr=GetFileAttributesW(path.c_str());
 return attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY);
}
HRESULT pickApp(HWND owner,wstring& result){
 Microsoft::WRL::ComPtr<IFileOpenDialog> dlg;
 HRESULT hr=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dlg));
 if(FAILED(hr))return hr;
 COMDLG_FILTERSPEC types[]={{L"Uygulama veya kısayol",L"*.exe;*.lnk"},{L"Uygulama",L"*.exe"}};
 dlg->SetFileTypes(2,types);dlg->SetTitle(L"Bağlantıyı açan uygulamayı seç");
 dlg->SetOptions(FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR|FOS_DONTADDTORECENT|FOS_NODEREFERENCELINKS);
 if(FAILED(hr=dlg->Show(owner)))return hr;
 Microsoft::WRL::ComPtr<IShellItem> item;
 if(FAILED(hr=dlg->GetResult(&item)))return hr;
 PWSTR value=nullptr;
 if(FAILED(hr=item->GetDisplayName(SIGDN_FILESYSPATH,&value)))return hr;
 result=value;CoTaskMemFree(value);return S_OK;
}
bool open(const wstring& path){
 return (INT_PTR)ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}
wstring result(const net::Result& r){
 if(r.status==429)return L"İstek sınırı (429)";
 if(r.status>=500)return L"Sunucu "+to_wstring(r.status);
 if(r.error==ERROR_WINHTTP_NAME_NOT_RESOLVED)return L"DNS hatası";
 if(r.error==ERROR_WINHTTP_TIMEOUT)return L"Zaman aşımı";
 if(r.error==ERROR_WINHTTP_SECURE_FAILURE)return L"TLS hatası";
 if(r.error==ERROR_WINHTTP_CANNOT_CONNECT)return L"Bağlanamadı";
 if(r.error==ERROR_INVALID_DATA)return L"Yanıt geçersiz";
 if(r.error)return L"Hata "+to_wstring(r.error);
 return wstring(r.status==101?L"WS ":L"HTTP ")+to_wstring(r.status);
}
}






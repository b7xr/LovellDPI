#pragma once
#include <taskschd.h>
#include <wrl/client.h>
#pragma comment(lib,"taskschd.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"ole32.lib")
namespace tunnel {
using Microsoft::WRL::ComPtr;
struct ComApartment {
 HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 ~ComApartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
constexpr DWORD notMatched=60035UL;
bool standard(IRegisteredTask* task){
 ComPtr<ITaskDefinition> def;ComPtr<IActionCollection> actions;
 ComPtr<IAction> entry;ComPtr<IExecAction> launch;long count=0;
 if(FAILED(task->get_Definition(&def))||FAILED(def->get_Actions(&actions))||
    FAILED(actions->get_Count(&count))||count!=1||FAILED(actions->get_Item(1,&entry))||
    FAILED(entry.As(&launch)))return false;
 BSTR path=nullptr;
 if(FAILED(launch->get_Path(&path))||!path)return false;
 std::wstring exe(path);SysFreeString(path);
 if(exe.size()>=2&&exe.front()==L'"'&&exe.back()==L'"')exe=exe.substr(1,exe.size()-2);
 for(auto f:{CSIDL_PROGRAM_FILES,CSIDL_PROGRAM_FILESX86}){
    wchar_t folder[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,f,nullptr,SHGFP_TYPE_CURRENT,folder)))continue;
    auto want=std::wstring(folder)+L"\\SplitWire-Turkey\\res\\singbox\\sing-box.exe";
    if(!_wcsicmp(exe.c_str(),want.c_str()))return true;
 }
 return false;
}
// Operate only the existing, single-action SplitWire TUN task. Never register or edit it.
DWORD process(int request,int& state){
 ComApartment com;
 state=-1;
 ComPtr<ITaskService> service;
 HRESULT hr=CoCreateInstance(CLSID_TaskScheduler,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&service));
 if(FAILED(hr))return HRESULT_CODE(hr);
 VARIANT v{};hr=service->Connect(v,v,v,v);if(FAILED(hr))return HRESULT_CODE(hr);
 ComPtr<ITaskFolder> folder;BSTR root=SysAllocString(L"\\");
 hr=service->GetFolder(root,&folder);SysFreeString(root);
 if(FAILED(hr))return HRESULT_CODE(hr);
 ComPtr<IRegisteredTask> task;BSTR name=SysAllocString(L"SplitWire-Turkey TUN");
 hr=folder->GetTask(name,&task);SysFreeString(name);
 if(FAILED(hr)){
   if(hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)||hr==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND))state=0;
   return HRESULT_CODE(hr);
 }
 auto read=[&]{
    TASK_STATE s=TASK_STATE_UNKNOWN;
    if(FAILED(task->get_State(&s))||s==TASK_STATE_UNKNOWN)return -1;
    return s==TASK_STATE_RUNNING?2:s==TASK_STATE_QUEUED?3:1;
 };
 state=read();
 if(!request)return 0;
 if(!standard(task.Get()))return notMatched;
 if(state==request)return 0;
 if(state!=1&&state!=2)return ERROR_BUSY;
 if(request==2){
    ComPtr<IRunningTask> session;
    hr=task->Run(v,&session);
 }else hr=task->Stop(0);
 if(FAILED(hr))return HRESULT_CODE(hr);
 for(int i=0;i<90;i++){Sleep(125);state=read();if(state==request)return 0;}
 return ERROR_TIMEOUT;
}
int status(){int s=-1;process(0,s);return s;}
}


#pragma once
#include <cstdio>
int previews(){
 using namespace view;
 CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
 ctl::legacy=false;anim.instant=true;
 if(ctl::checkFiles())return 9;
 Data d;d.nic.name=L"Ethernet";d.nic.link=L"1 Gbps";d.nic.mtu=L"1500";
 d.s.running=true;d.s.ramKiB=5632;ctl::State state=d.s;
 wchar_t sys[MAX_PATH]{};GetSystemDirectoryW(sys,MAX_PATH);
 d.extraApps={wstring(sys)+L"\\notepad.exe",wstring(sys)+L"\\cmd.exe"};
 // Sample measurements so the latency, jitter and quality widgets are rendered.
 {unsigned rtt[diag::total]={31,29,34,30,0,36,41,33,29,30,72,31,35,30,29,28,33,95,31,30,32,29,30,34,31};
  unsigned got=0,sum=0;for(unsigned i=0;i<diag::total;i++){d.values[i]=rtt[i]?rtt[i]+1:0;if(rtt[i]){++got;sum+=rtt[i];}}
  d.sample={diag::total,got,(sum+got/2)/got,false};}
 d.findMethod=5;d.findMs=48;d.tested=true;
 for(unsigned i=0;i<net::count;i++){d.tests[i].ok=i!=9;d.tests[i].ms=120+i*70;d.tests[i].status=200;}
 for(int i=0;i<11;i++){
    d.page=i<7?Home+i:Home;
    if(i==7){d.s.running=false;d.s.automatic=false;d.tested=false;d.sample={};d.values={};d.s.ramKiB=0;}
    if(i==8){d.page=Apps;d.domainView=true;}
    if(i==9){d.page=Home;d.s.error=ERROR_SERVICE_DOES_NOT_EXIST;}
    if(i==10){d.page=Home;d.s=state;ctl::legacy=true;}
    float k=i==10?1.25f:1.f;
    Bitmap bmp((int)(W*k),(int)(H*k),PixelFormat32bppARGB);
    {Graphics g(&bmp);g.ScaleTransform(k,k);Paint(g,d).draw();}
    for(auto& item:d.btn)if(item.r.x<0||item.r.y<0||item.r.x+item.r.w>W||item.r.y+item.r.h>H)return 14;
    auto path=L"view"+std::to_wstring(i)+L".png";
    if(bmp.Save(path.c_str(),&png,nullptr)!=Ok)return 1;
 }
 return 0;
}


#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include "controller.hpp"
#include <cstdio>
#include <utility>
using namespace ctl;
struct Fake{
 State s;
 bool failed=false;
 int starts=0,stops=0;
 State state(){return s;}
 void set(const Config& c,bool b){s.cfg=c;s.automatic=b;}
 void stop(){stops++;s.running=false;}
 void start(){if(failed){failed=false;fail(NOT_READY);}s.running=true;starts++;}
};
int tests=0;
#define VERIFY(c) do{tests++;if(!(c)){printf("Failure %d: %s\n",__LINE__,#c);return 1;}}while(0)
int main(){
 using net::Verdict;
 auto stable=net::required(true,false,1),ptb=net::required(true,false,2),rb=net::required(false,true,0);
 VERIFY(stable[0]&&stable[3]&&!stable[5]&&!stable[6]&&!stable[7]);
 VERIFY(!ptb[0]&&!ptb[3]&&ptb[5]&&ptb[6]&&ptb[1]&&ptb[2]);
 VERIFY(rb[7]&&rb[8]&&!rb[9]&&!rb[1]);
 for(int channel=0;channel<=2;channel++){
    auto a=parse(flag({Act::Find,{},channel}));
    VERIFY(a.act==Act::Find&&a.index==channel);
 }
 int rounds=0;net::Targets last{};
 auto simulate=[&](int scenario){
    rounds=0;
    return net::verify(stable,[&](net::Targets t,unsigned round){
       ++rounds;last=t;net::Results r{};
       for(unsigned j=0;j<net::count;j++)r[j].ok=t[j];
       if(scenario==1&&round==0)r[3]={};
       if(scenario==2&&round!=0)r[3]={};
       if(scenario>=400)r[3]={false,0,(DWORD)scenario};
       return r;
    });
 };
 VERIFY(simulate(0)==Verdict::Pass&&rounds==2);
 VERIFY(simulate(1)==Verdict::Pass&&rounds==3&&last[3]&&!last[0]);
 VERIFY(simulate(2)==Verdict::Fail&&rounds==3);
 VERIFY(simulate(429)==Verdict::Limited&&rounds==1);
 VERIFY(simulate(503)==Verdict::Server&&rounds==1);
 VERIFY(simulate(403)==Verdict::Fail&&rounds==2);
 { // "Kusursuz": discord.com targets must answer in all three rounds.
    auto strict=net::strictDiscord(stable);
    VERIFY(strict[0]&&strict[1]&&!strict[2]&&!strict[3]);
    auto flawless=[&](int miss){
       bool perfect=false;rounds=0;
       auto v=net::verify(stable,[&](net::Targets t,unsigned round){
          ++rounds;net::Results r{};
          for(unsigned j=0;j<net::count;j++){r[j].ok=t[j];r[j].ms=50;}
          if(miss>=0&&round==1)r[miss]={};
          return r;},nullptr,&strict,&perfect);
       return std::make_pair(v,perfect);
    };
    auto a=flawless(-1);VERIFY(a.first==Verdict::Pass&&a.second&&rounds==3);
    auto b=flawless(0);VERIFY(b.first==Verdict::Pass&&!b.second);
    auto c=flawless(3);VERIFY(c.first==Verdict::Pass&&c.second);
 }
 for(int mask=1;mask<=3;++mask)for(int m=0;m<methodCount;++m)for(int d=0;d<3;++d)
 for(auto x:{L"",L"foo.example.org,x.dev"}){
    Config c{mask,m,d,x},a;
    auto cmd=commandLine(c);
    VERIFY(decode(cmd.c_str(),a)&&a==c);
    VERIFY(!decode((cmd+L" extra").c_str(),a));
    auto r=parse(flag({Act::Apply,c}));VERIFY(r.act==Act::Apply && r.cfg==c);
    for(int i=0;i<4;i++){
       Fake f;f.s.running=i%2!=0;f.s.automatic=i>=2;
       auto s=f.s;
       VERIFY(!transition(f,s,r,[]{},[](Config)->DWORD{return noScore;}));
       VERIFY(f.s.running==s.running&&f.s.automatic==s.automatic&&f.s.cfg==c);
    }
 }
 VERIFY(methodCount==8&&parse(L"--apply=371-").act==Act::Apply&&parse(L"--apply=381-").act==Act::Invalid);
 legacy=true;
 VERIFY(valid(Config{1,5,1})&&!valid(Config{1,6,1})&&!valid(Config{1,7,0}));
 legacy=false;
 Config custom{0,0,1,L"",encodeApps({L"C:\\Program Files\\Example\\app.exe",L"C:\\Games\\player.exe"})},back;
 VERIFY(valid(custom));VERIFY(decode(commandLine(custom).c_str(),back)&&back==custom);
 VERIFY(deserialize(serialize(custom),back)&&back==custom);
 VERIFY(decodeApps(custom.apps).size()==2);
 custom.sites=L"example.org";VERIFY(decode(commandLine(custom).c_str(),back)&&back==custom);
 custom.apps=L"123";VERIFY(!valid(custom));
 for(auto s:{L"--apply=001-",L"--apply=311-,",L"--apply=311-.com",L"--apply=301-1.1.1.1",L"--apply=302-abc,xyz",L"--apply=301-a.com --foo",L"--apply=301-a...com",L"--apply=301-x.org/dir",L"--start=8",L"--stop=GoodbyeDPI",L"--restore-now",L"--apply=301-A.io",L"--apply=301-foo.b-",L"--apply=301-x.-ab",L"--apply=399-"}){
    VERIFY(parse(s).act==Act::Invalid);
 }
 for(auto a:{Act::On,Act::Off,Act::Auto,Act::Manual,Act::Restore,Act::Restart,Act::Find,Act::ExternalOff,Act::ExternalOn})VERIFY(parse(flag({a})).act==a);
 Fake f;f.s.running=true;f.s.automatic=true;
 auto run=[&](Request r,int winner=-1){auto before=f.s;return transition(f,before,r,[]{},[&](Config c)->DWORD{return c.method==winner?120:noScore;});};
 VERIFY(!run({Act::Off})&&!f.s.running&&!f.s.automatic);
 VERIFY(!run({Act::Auto})&&!f.s.running&&f.s.automatic);
 VERIFY(!run({Act::On})&&f.s.running&&f.s.automatic);
 VERIFY(!run({Act::Find},3)&&f.s.cfg.method==3&&f.s.running);
 VERIFY(!run({Act::Find},2)&&f.s.cfg.method==2&&f.s.running&&foundMethod==2&&foundMs==120); // wraps through all eight profiles
 { // Several profiles pass: the lowest mean response time wins, not the first.
    const DWORD ms[]={300,noScore,90,250,noScore,40,70,55};auto before=f.s;
    VERIFY(!transition(f,before,{Act::Find},[]{},[&](Config c){return ms[c.method];})&&f.s.cfg.method==5&&foundMs==40&&f.s.running);
 }
 { // 429 after a winner keeps the best profile found so far.
    auto before=f.s;int seen=0;
    VERIFY(!transition(f,before,{Act::Find},[]{},[&](Config c)->DWORD{if(++seen==3)fail(rateLimited);return c.method==6?80:noScore;})&&f.s.cfg.method==6);
 }
 { // 429 before any winner restores the previous profile.
    auto before=f.s;
    try{transition(f,before,{Act::Find},[]{},[](Config)->DWORD{fail(rateLimited);});return 5;}
    catch(Failure e){VERIFY(e.code==rateLimited&&f.s.cfg==before.cfg&&f.s.running==before.running);}
 }
 oldEngine=true;VERIFY(methodLimit()==7&&valid(Config{3,6,1})&&!valid(Config{3,7,1}));oldEngine=false; VERIFY(!run({Act::Find},3)&&f.s.cfg.method==3);
 try{run({Act::Find});return 2;}catch(Failure e){VERIFY(e.code==noWinner&&f.s.cfg.method==3&&f.s.running&&f.s.automatic);}
 f.failed=true;try{run({Act::Restore});return 3;}catch(Failure e){VERIFY(e.code==NOT_READY&&f.s.cfg.method==3&&f.s.running&&f.s.automatic);}
 VERIFY(!run({Act::Restore})&&f.s.cfg==Config{});
 auto state=f.s;
 try{
    transition(f,state,{Act::Find},[]{},[](Config)->DWORD{fail(cancelled);});return 4;
 }catch(Failure e){VERIFY(e.code==cancelled&&f.s.cfg==state.cfg&&f.s.running==state.running);}
 for(int i:{0,1,2,3,4,5,6,7})for(auto a:{Act::ExternalOn,Act::ExternalOff}){
    auto req=parse(flag({a,{},i}));VERIFY(req.act==a&&req.index==i);
 }
 printf("%d offline controller checks passed.\n",tests);
 return 0;
}




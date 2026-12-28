#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include "network.hpp"
#include <cstdio>
int main(int argc,char** argv) {
 if(argc==2&&!strcmp(argv[1],"--verify")){
    auto v=net::verify(net::required(true,true,0),[](const net::Targets& t,unsigned round){
       if(round)Sleep(600);
       auto r=net::probeTargets(t);
       for(unsigned i=0;i<net::count;i++)if(t[i])printf("round=%u target=%u ok=%d status=%lu error=%lu\n",round+1,i,r[i].ok,r[i].status,r[i].error);
       return r;
    });
    return v==net::Verdict::Pass?0:1;
 }
 auto r=net::all();
 for(unsigned i=0; i<r.size();i++) printf("%d success=%d HTTP=%lu winerr=%lu duration=%lums\n",i,r[i].ok,r[i].status,r[i].error,r[i].ms);
 return net::core(r)?0:1;
}


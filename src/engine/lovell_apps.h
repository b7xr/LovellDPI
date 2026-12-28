/* Match selected application paths against the owner of a TCP connection. */
#pragma once
#include <windows.h>
#include <iphlpapi.h>
#include <tcpmib.h>
#include <stdlib.h>
#include <wchar.h>

static wchar_t lovell_apps[5][501];
static unsigned lovell_app_count;
static int lovell_parse_apps(const char *s) {
    unsigned row=0, pos=0, digit=0, value=0;
    if (!s || !*s) return 0;
    for (; *s; ++s) {
        unsigned c=(unsigned char)*s;
        unsigned v=c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:16;
        if (v>15) return 0;
        value=value*16+v;
        if (++digit!=4) continue;
        if (row>=5) return 0;
        if (!value) {
            if (pos<4) return 0;
            lovell_apps[row][pos]=0;
            if (lovell_apps[row][1]!=L':' || lovell_apps[row][2]!=L'\\' ||
                _wcsicmp(lovell_apps[row]+pos-4,L".exe")) return 0;
            ++row; pos=0;
        } else {
            if (value<32 || value==L'"' || value==L'|' || pos>=500) return 0;
            lovell_apps[row][pos++]=(wchar_t)value;
        }
        digit=0;value=0;
    }
    if (digit || pos || !row) return 0;
    lovell_app_count=row;return 1;
}
/* LovellDPI 2.7: a browser or game opens many TLS connections from one process.
   Remember the verdict per PID for a few seconds so the packet loop does not open
   the process and read its image path for every ClientHello. Entries expire quickly,
   so a reused PID is re-checked. */
#define LOVELL_PID_SLOTS 32
#define LOVELL_PID_TTL_MS 8000
static struct { DWORD pid; int match; ULONGLONG until; } lovell_pid_cache[LOVELL_PID_SLOTS];
static unsigned lovell_pid_next;
static int lovell_pid_lookup(DWORD pid) {
    wchar_t name[32768];DWORD n=32768;
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if (!p) return 0;
    BOOL ok=QueryFullProcessImageNameW(p,0,name,&n);
    CloseHandle(p);
    if (!ok) return 0;
    for (unsigned i=0;i<lovell_app_count;i++)
        if (!_wcsicmp(name,lovell_apps[i])) return 1;
    return 0;
}
static int lovell_pid_matches(DWORD pid) {
    ULONGLONG now=GetTickCount64();
    for (unsigned i=0;i<LOVELL_PID_SLOTS;i++)
        if (lovell_pid_cache[i].pid==pid && lovell_pid_cache[i].until>now)
            return lovell_pid_cache[i].match;
    int match=lovell_pid_lookup(pid);
    unsigned slot=lovell_pid_next++%LOVELL_PID_SLOTS;
    lovell_pid_cache[slot].pid=pid;
    lovell_pid_cache[slot].match=match;
    lovell_pid_cache[slot].until=now+LOVELL_PID_TTL_MS;
    return match;
}
static int lovell_app_matches(const WINDIVERT_IPHDR *v4,const WINDIVERT_IPV6HDR *v6,
                              const WINDIVERT_TCPHDR *tcp) {
    if (!lovell_app_count || !tcp) return 0;
    /* One reusable buffer: a single table query per new TLS connection in the
       common case, no allocation on the packet path. */
    static void *table;
    static ULONG capacity;
    ULONG family=v4?AF_INET:AF_INET6, size=capacity;
    DWORD rc=table?GetExtendedTcpTable(table,&size,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0):ERROR_INSUFFICIENT_BUFFER;
    for (int tries=0; rc==ERROR_INSUFFICIENT_BUFFER && tries<3; tries++) {
        if (table==NULL) GetExtendedTcpTable(NULL,&size,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0);
        if (!size || size>16*1024*1024) return 0;
        size+=size/4+4096;
        void *grown=realloc(table,size);
        if (!grown) return 0;
        table=grown;capacity=size;
        rc=GetExtendedTcpTable(table,&size,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0);
    }
    DWORD pid=0;
    if (rc==NO_ERROR) {
        if (v4) {
            MIB_TCPTABLE_OWNER_PID *t=(MIB_TCPTABLE_OWNER_PID*)table;
            for (DWORD i=0;i<t->dwNumEntries;i++) {
                MIB_TCPROW_OWNER_PID *r=&t->table[i];
                if (r->dwLocalAddr==v4->SrcAddr && r->dwRemoteAddr==v4->DstAddr &&
                    (UINT16)r->dwLocalPort==tcp->SrcPort && (UINT16)r->dwRemotePort==tcp->DstPort) {
                    pid=r->dwOwningPid;break;
                }
            }
        } else if (v6) {
            MIB_TCP6TABLE_OWNER_PID *t=(MIB_TCP6TABLE_OWNER_PID*)table;
            for (DWORD i=0;i<t->dwNumEntries;i++) {
                MIB_TCP6ROW_OWNER_PID *r=&t->table[i];
                if (!memcmp(r->ucLocalAddr,v6->SrcAddr,16) && !memcmp(r->ucRemoteAddr,v6->DstAddr,16) &&
                    (UINT16)r->dwLocalPort==tcp->SrcPort && (UINT16)r->dwRemotePort==tcp->DstPort) {
                    pid=r->dwOwningPid;break;
                }
            }
        }
    }
    return pid && lovell_pid_matches(pid);
}


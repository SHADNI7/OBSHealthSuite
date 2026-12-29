#include "gpu_system_math.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace doctor::detail;
static GpuReading read(std::wstring_view name,double pct){
 auto row=parseGpuInstance(name);assert(row);return {row->key,row->pid,pct};
}
int main(){
 auto parsed=parseGpuInstance(L"pid_4294967295_luid_0xABCDEF12_0x0000053F_phys_3_eng_27_engtype_VideoEncode#2");
 assert(parsed&&parsed->pid==4294967295u&&parsed->key.luidHigh==0xABCDEF12u&&parsed->key.luidLow==0x53fu&&parsed->key.physical==3&&parsed->key.engine==27&&parsed->type==L"VideoEncode");
 assert(parseGpuInstance(L"PID_0_LUID_0X0_0x1_PHYS_0_ENG_0_ENGTYPE_3D"));
 for(auto name:{L"",L"_Total",L"pid_4294967296_luid_0x0_0x1_phys_0_eng_0_engtype_3D",L"pid_1_luid_0x100000000_0x1_phys_0_eng_0_engtype_3D",
    L"pid_1_luid_0x0_0x1_phys_0_engtype_3D",L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_",L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D#x"})assert(!parseGpuInstance(name));
 auto a=read(L"pid_1_luid_0x0_0x1_phys_0_eng_0_engtype_3D",20);
 auto b=read(L"pid_2_luid_0x0_0x1_phys_0_eng_0_engtype_3D",40);
 auto c=read(L"pid_3_luid_0x0_0x1_phys_0_eng_1_engtype_3D",50); // same type != same engine
 auto d=read(L"pid_4_luid_0x0_0x1_phys_1_eng_0_engtype_3D",45); // physical adapter distinct
 auto e=read(L"pid_1_luid_0x1_0x1_phys_0_eng_0_engtype_3D",55); // LUID high distinct
 auto f=read(L"pid_4_luid_0x0_0x2_phys_0_eng_0_engtype_VideoEncode",80); // LUID low distinct
 std::vector<GpuReading> rows{d,c,b,e,a};
 assert(systemGpuPercent(rows)==60.);
 rows.push_back(f);assert(systemGpuPercent(rows)==80.);
 b.percent=90.;rows={a,b,c};assert(systemGpuPercent(rows)==100.);
 rows={a,a,b};b.percent=40.;rows={a,a,b};assert(systemGpuPercent(rows)==60.); // no duplicate sum
 auto conflict=a;conflict.percent=22.;rows={a,conflict};assert(!systemGpuPercent(rows));
 rows={a};assert(!systemGpuPercent(rows,false));rows.clear();assert(!systemGpuPercent(rows));
 a.percent=0;rows={a};assert(systemGpuPercent(rows)==0.);
 for(double invalid:{-1.,101.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}){
  a.percent=invalid;rows={a};assert(!systemGpuPercent(rows));
 }
 a.percent=0.;rows.assign(maxGpuInstances+1,a);assert(!systemGpuPercent(rows));
 std::cout<<"PASS GPU Engine identity (PID/LUID/phys/eng), same-engine process sum, busiest engine/adapters, duplicate/invalid/incomplete/no-data handling, valid zero, bounds. Synthetic; no live Windows/OBS polling.\n";
}

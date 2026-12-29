#include "metrics.h"
#include <QCoreApplication>
#include <chrono>
#include <thread>
#include <iostream>
#include <iomanip>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);using doctor::detail::diskActiveFromIdle;
 CHECK(diskActiveFromIdle(100.041832423)==0.);
 CHECK(diskActiveFromIdle(100.5)==0.&&diskActiveFromIdle(-.5)==100.);
 CHECK(diskActiveFromIdle(0.)==100.&&diskActiveFromIdle(100.)==0.&&diskActiveFromIdle(33.)==67.);
 CHECK(!diskActiveFromIdle(100.50001)&&!diskActiveFromIdle(-.50001)&&!diskActiveFromIdle(101.)&&!diskActiveFromIdle(-1.));
 CHECK(!diskActiveFromIdle(std::numeric_limits<double>::quiet_NaN())&&!diskActiveFromIdle(std::numeric_limits<double>::infinity()));
#ifdef _WIN32
 PDH_HQUERY query{};PDH_HCOUNTER counter{};
 CHECK(PdhOpenQueryW(nullptr,0,&query)==ERROR_SUCCESS);
 if(PdhAddEnglishCounterW(query,LR"(\PhysicalDisk(_Total)\% Idle Time)",0,&counter)!=ERROR_SUCCESS){PdhCloseQuery(query);std::cerr<<"No PDH disk counter\n";return 1;}
 CHECK(PdhCollectQueryData(query)==ERROR_SUCCESS);
 int accepted=0,invalid=0,boundary=0;
 for(int i=0;i<12;++i){
  std::this_thread::sleep_for(std::chrono::milliseconds(1000));
  PDH_FMT_COUNTERVALUE v{};
  const auto status=PdhCollectQueryData(query);
  if(status!=ERROR_SUCCESS||PdhGetFormattedCounterValue(counter,PDH_FMT_DOUBLE|PDH_FMT_NOSCALE|PDH_FMT_NOCAP100,nullptr,&v)!=ERROR_SUCCESS||
     (v.CStatus!=PDH_CSTATUS_VALID_DATA&&v.CStatus!=PDH_CSTATUS_NEW_DATA)||!std::isfinite(v.doubleValue)){
   ++invalid;std::cout<<"sample "<<i+1<<" invalid (left N/A)\n";continue;
  }
  const auto active=diskActiveFromIdle(v.doubleValue);
  if(!active){++invalid;std::cout<<"sample "<<i+1<<" large anomaly "<<std::setprecision(12)<<v.doubleValue<<" (left N/A)\n";continue;}
  CHECK(*active>=0.&&*active<=100.);
  if(v.doubleValue<0.||v.doubleValue>100.)++boundary;
  ++accepted;std::cout<<"sample "<<i+1<<" idle="<<std::setprecision(12)<<v.doubleValue<<" active="<<*active<<"\n";
 }
 PdhCloseQuery(query);CHECK(accepted>0);
 std::cout<<"PASS native read-only PDH samples accepted="<<accepted<<" boundary="<<boundary<<" unavailable="<<invalid<<"; exact synthetic measured idle=100.041832423 accepted as 0\n";
#endif
 return 0;
}
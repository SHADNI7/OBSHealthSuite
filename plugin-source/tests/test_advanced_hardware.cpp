#include "advanced_hardware.h"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace doctor;using namespace doctor::detail;
int main(){
 CHECK(physicalDiskNumber(L"0 C:")==0);CHECK(physicalDiskNumber(L"12 D: E:")==12);CHECK(physicalDiskNumber(L"31")==31);CHECK(!physicalDiskNumber(L"_Total"));CHECK(!physicalDiskNumber(L"32 C:"));CHECK(!physicalDiskNumber(L"0#1"));CHECK(!physicalDiskNumber(L"C:"));CHECK(!physicalDiskNumber(L"99999999999999999999"));
 CHECK(advancedBytesToMBs(12345678.).value()==12.345678);CHECK(advancedBytesToMBs(0.)==0.);CHECK(!advancedBytesToMBs(-1.));CHECK(!advancedBytesToMBs(std::numeric_limits<double>::quiet_NaN()));
 CHECK(advancedRawInterval(100,100,100,200));CHECK(!advancedRawInterval(200,100,100,200));CHECK(!advancedRawInterval(100,200,100,100));CHECK(!advancedRawInterval(100,200,100,99));
 CHECK(meanCurrentMhz({{1,4200},{0,2000}},2)==3100.);CHECK(!meanCurrentMhz({{0,4200},{0,2000}},2));CHECK(!meanCurrentMhz({{0,4200},{1,0}},2));CHECK(!meanCurrentMhz({{0,4200}},2));CHECK(!meanCurrentMhz({},0));
 Sample s;const auto key=advancedDiskKey(3,false);advancedValue(s,key,0.,"unused");CHECK(metric(s,key)==0.&&!s.unavailable.contains(key));advancedValue(s,key,{},"missing");CHECK(!metric(s,key)&&s.unavailable.contains(key));
 AdvancedHardwarePoll p;p.start(false,false);Sample disabled;p.sample(disabled);CHECK(disabled.values.isEmpty());p.stop();
#ifndef _WIN32
 p.start(true,true);Sample unavailable;p.sample(unavailable);CHECK(!metric(unavailable,"cpu_current_mhz")&&unavailable.unavailable.contains("cpu_current_mhz"));
#endif
 std::cout<<"Advanced hardware parser, decimal units, raw reset, complete CPU mean, missing/disabled PASS\n";
}

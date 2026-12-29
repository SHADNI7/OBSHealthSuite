#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>
#include <vector>

// Windows GPU Engine counter names encode the process and hardware identity.
// No Windows/Qt headers are required for these parsing and aggregation tests.
namespace doctor::detail {
constexpr std::size_t maxGpuInstances=8192;
constexpr std::size_t maxGpuInstanceName=512;
inline wchar_t asciiLower(wchar_t c){return c>=L'A'&&c<=L'Z'?c+(L'a'-L'A'):c;}
inline bool gpuAsciiEqual(std::wstring_view a,std::wstring_view b){
 return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](auto x,auto y){return asciiLower(x)==asciiLower(y);});
}
inline bool consume(std::wstring_view &s,std::wstring_view prefix){
 if(s.size()<prefix.size()||!gpuAsciiEqual(s.substr(0,prefix.size()),prefix))return false;
 s.remove_prefix(prefix.size());return true;
}
inline bool uintField(std::wstring_view &s,uint32_t &out,bool hex=false){
 if(hex&&!consume(s,L"0x"))return false;
 uint64_t value=0;std::size_t n=0;
 const uint64_t base=hex?16:10;
 while(n<s.size()){
  auto c=asciiLower(s[n]);unsigned d=0;
  if(c>=L'0'&&c<=L'9')d=unsigned(c-L'0');
  else if(hex&&c>=L'a'&&c<=L'f')d=unsigned(c-L'a'+10);
  else break;
  if(d>=base||n>=(hex?8u:10u))return false;
  value=value*base+d;if(value>UINT32_MAX)return false;
  ++n;
 }
 if(!n)return false;
 out=uint32_t(value);s.remove_prefix(n);return true;
}
struct GpuEngineKey{
 uint32_t luidHigh=0,luidLow=0,physical=0,engine=0;
 auto asTuple()const{return std::tie(luidHigh,luidLow,physical,engine);}
 bool operator==(const GpuEngineKey&o)const{return asTuple()==o.asTuple();}
 bool operator<(const GpuEngineKey&o)const{return asTuple()<o.asTuple();}
};
struct GpuInstance{
 uint32_t pid=0;
 GpuEngineKey key;
 std::wstring_view type; // borrowed from the input; never exported
};
inline std::optional<GpuInstance> parseGpuInstance(std::wstring_view name){
 if(name.empty()||name.size()>maxGpuInstanceName)return std::nullopt;
 GpuInstance r;
 if(!consume(name,L"pid_")||!uintField(name,r.pid)||
    !consume(name,L"_luid_")||!uintField(name,r.key.luidHigh,true)||!consume(name,L"_")||
    !uintField(name,r.key.luidLow,true)||!consume(name,L"_phys_")||!uintField(name,r.key.physical)||
    !consume(name,L"_eng_")||!uintField(name,r.key.engine)||!consume(name,L"_engtype_"))return std::nullopt;
 // PerfLib may append an instance disambiguation suffix (#n). It is not
 // a hardware engine id. Two conflicting readings for a PID/engine are
 // treated as incoherent, rather than counted as two processes.
 auto suffix=name.find(L'#');
 if(suffix!=std::wstring_view::npos){
  auto tail=name.substr(suffix+1);uint32_t index=0;
  if(!uintField(tail,index)||!tail.empty())return std::nullopt;
  name=name.substr(0,suffix);
 }
 if(name.empty()||name.size()>64)return std::nullopt;
 for(auto c:name)if(!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'_'))return std::nullopt;
 r.type=name;return r;
}
struct GpuReading{
 GpuEngineKey key;
 uint32_t pid=0;
 double percent=0.;
};
inline bool validGpuPercent(double v){return std::isfinite(v)&&v>=0.&&v<=100.;}
// System summary is the busiest physical engine across all adapters. Sum
// different process contributions only on that engine, not across engines.
// Identical duplicate samples are de-duplicated; inconsistent duplicates or
// incomplete data are N/A. A valid observed zero is different from no sample.
inline std::optional<double> systemGpuPercent(std::vector<GpuReading>& rows,bool complete=true){
 if(!complete||rows.empty()||rows.size()>maxGpuInstances)return std::nullopt;
 for(const auto&r:rows)if(!validGpuPercent(r.percent))return std::nullopt;
 std::sort(rows.begin(),rows.end(),[](const auto&a,const auto&b){
  if(a.key==b.key)return a.pid<b.pid;
  return a.key<b.key;
 });
 double maximum=0.,busy=0.,previous=0.;
 GpuEngineKey current=rows.front().key;
 uint32_t previousPid=rows.front().pid;
 bool first=true;
 for(const auto&r:rows){
  if(!(r.key==current)){
   maximum=std::max(maximum,std::min(busy,100.));
   current=r.key;busy=0.;first=true;
  }
  if(!first&&r.pid==previousPid){
   if(std::abs(r.percent-previous)>1e-6)return std::nullopt;
   continue;
  }
  busy+=r.percent;previousPid=r.pid;previous=r.percent;first=false;
 }
 return std::max(maximum,std::min(busy,100.));
}
} // namespace doctor::detail

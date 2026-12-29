#pragma once
#include "model.h"
#include <array>
#include <vector>
#include <string_view>
#include <cstdint>
#include <optional>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <powrprof.h>
#endif

namespace doctor::detail {
// Fixed, bounded public schema. Only the numeric Windows physical disk index
// is exposed; Windows can reassign it on hardware/topology changes.
inline constexpr int maxAdvancedDiskIndex=31,maxAdvancedDiskCount=32;
inline std::optional<int> physicalDiskNumber(std::wstring_view name){
 if(name.empty()||name.size()>256||name.front()<L'0'||name.front()>L'9')return {};
 int n=0;size_t p=0;while(p<name.size()&&name[p]>=L'0'&&name[p]<=L'9'){
  const int digit=int(name[p++]-L'0');if(n>(maxAdvancedDiskIndex-digit)/10)return {};n=n*10+digit;if(n>maxAdvancedDiskIndex)return {};
 }
 if(p<name.size()&&name[p]!=L' ')return {}; // never infer from volume names or _Total
 return n;
}
inline std::optional<double> advancedBytesToMBs(double bytesPerSecond){
 if(!std::isfinite(bytesPerSecond)||bytesPerSecond<0.)return {};return bytesPerSecond/1000000.;
}
// Raw monotonic counter deltas are checked even when PDH could supply a
// formatted wildcard rate. Counter resets/hotplug must never look like idle.
inline bool advancedRawInterval(qint64 oldBytes,qint64 newBytes,qint64 oldTicks,qint64 newTicks){
 return oldBytes>=0&&newBytes>=oldBytes&&oldTicks>=0&&newTicks>oldTicks;
}
struct CpuFrequencyReading{unsigned number;unsigned currentMhz;};
inline std::optional<double> meanCurrentMhz(const std::vector<CpuFrequencyReading>& values,unsigned expected){
 if(!expected||expected>1024||values.size()!=expected)return {};
 std::array<bool,1024> seen{};double sum=0.;for(const auto &v:values){
  if(v.number>=expected||seen[v.number]||v.currentMhz==0||v.currentMhz>100000)return {};
  seen[v.number]=true;sum+=v.currentMhz;
 }return sum/double(expected);
}
inline QString advancedDiskKey(int number,bool write){return QStringLiteral("disk_%1_%2_mbps").arg(number).arg(write?QStringLiteral("write"):QStringLiteral("read"));}
inline void advancedValue(Sample &s,const QString &key,std::optional<double> value,const QString &reason){
 s.values[key]=value&&std::isfinite(*value)&&*value>=0.?QJsonValue(*value):QJsonValue(QJsonValue::Null);
 if(s.values.value(key).isDouble())s.unavailable.remove(key);else s.unavailable[key]=reason;
}
class AdvancedHardwarePoll {
 bool disks_=false,cpu_=false;
#ifdef _WIN32
 struct RawEntry{PDH_RAW_COUNTER counter{};std::uint64_t identity=0;bool present=false,valid=false;};
 using RawArray=std::array<RawEntry,maxAdvancedDiskCount>;
 PDH_HQUERY query_=nullptr;PDH_HCOUNTER read_=nullptr,write_=nullptr;
 RawArray previousRead_{},previousWrite_{};std::array<bool,maxAdvancedDiskCount> known_{};
 QByteArray buffer_;
 // Use the documented six-ULONG output layout. Some Windows SDKs do not
 // expose a public PROCESSOR_POWER_INFORMATION typedef.
 struct CpuPowerInfo{ULONG Number,MaxMhz,CurrentMhz,MhzLimit,MaxIdleState,CurrentIdleState;};
 static_assert(sizeof(CpuPowerInfo)==6*sizeof(ULONG),"Unexpected CPU power record layout");
 using PowerFn=LONG (WINAPI*)(POWER_INFORMATION_LEVEL,PVOID,ULONG,PVOID,ULONG);
 HMODULE powerDll_=nullptr;PowerFn power_=nullptr;
 std::vector<CpuPowerInfo> cpuBuffer_;
 std::vector<CpuFrequencyReading> frequencies_;
 static bool good(DWORD status){return status==PDH_CSTATUS_VALID_DATA||status==PDH_CSTATUS_NEW_DATA;}
 std::wstring_view boundedName(const wchar_t *name)const{
  if(!name)return {};const auto begin=reinterpret_cast<std::uintptr_t>(buffer_.constData()),ptr=reinterpret_cast<std::uintptr_t>(name);
  if(ptr<begin||ptr-begin>=size_t(buffer_.size())||ptr%alignof(wchar_t))return {};
  const size_t max=std::min<size_t>(257,(size_t(buffer_.size())-(ptr-begin))/sizeof(wchar_t));for(size_t n=0;n<max;++n)if(name[n]==L'\0')return {name,n};return {};
 }
 static std::uint64_t hashInstance(std::wstring_view name){
  // Ephemeral change detector, never emitted, logged or persisted. Does not
  // expose volume letters or provider instance strings in telemetry.
  std::uint64_t h=14695981039346656037ull;for(auto c:name){h^=std::uint64_t(c);h*=1099511628211ull;}return h;
 }
 RawArray rawArray(PDH_HCOUNTER counter){
  RawArray out{};if(!counter)return out;DWORD bytes=0,count=0;
  if(PdhGetRawCounterArrayW(counter,&bytes,&count,nullptr)!=PDH_MORE_DATA||!bytes||bytes>1024*1024)return out;
  buffer_.resize(int(bytes));auto *items=reinterpret_cast<PDH_RAW_COUNTER_ITEM_W*>(buffer_.data());
  if(PdhGetRawCounterArrayW(counter,&bytes,&count,items)!=ERROR_SUCCESS||count>256||count>DWORD(buffer_.size()/sizeof(PDH_RAW_COUNTER_ITEM_W)))return out;
  for(DWORD i=0;i<count;++i){const auto name=boundedName(items[i].szName);auto number=physicalDiskNumber(name);if(!number)continue;
   const auto &v=items[i].RawValue;auto &entry=out[size_t(*number)];if(v.CStatus==PDH_CSTATUS_NO_INSTANCE)continue;
   if(entry.present){entry.valid=false;continue;} // ambiguous duplicate index
   entry.present=true;entry.counter=v;entry.identity=hashInstance(name);entry.valid=good(v.CStatus)&&v.FirstValue>=0&&v.SecondValue>=0;
  }return out;
 }
 static std::optional<double> rate(PDH_HCOUNTER counter,RawEntry &now,RawEntry &old){
  if(!counter||!now.valid||!old.valid||now.identity!=old.identity||!advancedRawInterval(old.counter.FirstValue,now.counter.FirstValue,old.counter.SecondValue,now.counter.SecondValue))return {};
  PDH_FMT_COUNTERVALUE v{}; // MSDN rawValue2 is the OLDER raw value.
  if(PdhCalculateCounterFromRawValue(counter,PDH_FMT_DOUBLE|PDH_FMT_NOSCALE|PDH_FMT_NOCAP100,&now.counter,&old.counter,&v)!=ERROR_SUCCESS||!good(v.CStatus))return {};
  return advancedBytesToMBs(v.doubleValue);
 }
 void sampleDisks(Sample &s){
  const bool collected=query_&&(read_||write_)&&PdhCollectQueryData(query_)==ERROR_SUCCESS;
  RawArray readNow=collected?rawArray(read_):RawArray{},writeNow=collected?rawArray(write_):RawArray{};
  for(int n=0;n<maxAdvancedDiskCount;++n){const size_t index=size_t(n);auto &r=readNow[index];auto &w=writeNow[index];known_[index]=known_[index]||r.present||w.present;if(!known_[index])continue;
   // If both arrays identify the same index differently, reject both; retain
   // no mismatched baseline. A missing side does not invalidate the other.
   if(r.present&&w.present&&r.identity!=w.identity){r.valid=w.valid=false;}
   auto rv=rate(read_,r,previousRead_[index]),wv=rate(write_,w,previousWrite_[index]);
   auto why=[&](const RawEntry &current,const RawEntry &before){
    if(!collected||!current.present||!current.valid)return QString::fromUtf8("Windows не предоставил этот счётчик физического диска; устройство может быть отключено.");
    if(!before.valid||current.identity!=before.identity)return QString::fromUtf8("Первый снимок или изменился экземпляр диска; ожидается следующий интервал.");
    return QString::fromUtf8("Сброс, некорректный интервал или ошибка счётчика PDH; значение недоступно.");
   };
   advancedValue(s,advancedDiskKey(n,false),rv,why(r,previousRead_[index]));advancedValue(s,advancedDiskKey(n,true),wv,why(w,previousWrite_[index]));
  }
  previousRead_=readNow;previousWrite_=writeNow;
 }
 void sampleCpu(Sample &s){
  // CurrentMhz is Windows' reported frequency, not cycle-level measurement.
  // Do not substitute MaxMhz or MhzLimit if it is missing. On some modern CPUs
  // Windows may report policy nominal values and miss short boost transitions.
  std::optional<double> average;
  const DWORD count=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
  if(power_&&count&&count<=1024){
   cpuBuffer_.assign(count,CpuPowerInfo{});frequencies_.clear();frequencies_.reserve(count);
   const auto bytes=ULONG(count*sizeof(CpuPowerInfo));
   if(power_(ProcessorInformation,nullptr,0,cpuBuffer_.data(),bytes)==0){
    for(const auto &v:cpuBuffer_)frequencies_.push_back({unsigned(v.Number),unsigned(v.CurrentMhz)});
    average=meanCurrentMhz(frequencies_,unsigned(count));
   }
  }
  advancedValue(s,QStringLiteral("cpu_current_mhz"),average,QString::fromUtf8("Windows не предоставил полный набор корректных CurrentMhz логических процессоров."));
 }
#endif
public:
 AdvancedHardwarePoll()=default;AdvancedHardwarePoll(const AdvancedHardwarePoll&)=delete;AdvancedHardwarePoll&operator=(const AdvancedHardwarePoll&)=delete;~AdvancedHardwarePoll(){stop();}
 void start(bool perDisk,bool cpuFreq){
  stop();disks_=perDisk;cpu_=cpuFreq;
#ifdef _WIN32
  if(disks_&&PdhOpenQueryW(nullptr,0,&query_)==ERROR_SUCCESS){
   if(PdhAddEnglishCounterW(query_,LR"(\PhysicalDisk(*)\Disk Read Bytes/sec)",0,&read_)!=ERROR_SUCCESS)read_=nullptr;
   if(PdhAddEnglishCounterW(query_,LR"(\PhysicalDisk(*)\Disk Write Bytes/sec)",0,&write_)!=ERROR_SUCCESS)write_=nullptr;
   if(read_||write_){if(PdhCollectQueryData(query_)==ERROR_SUCCESS){previousRead_=rawArray(read_);previousWrite_=rawArray(write_);for(size_t n=0;n<known_.size();++n)known_[n]=previousRead_[n].present||previousWrite_[n].present;}}
   else{PdhCloseQuery(query_);query_=nullptr;}
  }else query_=nullptr;
  if(cpu_){powerDll_=LoadLibraryExW(L"powrprof.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(powerDll_)power_=reinterpret_cast<PowerFn>(GetProcAddress(powerDll_,"CallNtPowerInformation"));}
#endif
 }
 void stop(){
  disks_=cpu_=false;
#ifdef _WIN32
  if(query_)PdhCloseQuery(query_);query_=nullptr;read_=write_=nullptr;previousRead_={};previousWrite_={};known_={};buffer_.clear();
  power_=nullptr;if(powerDll_)FreeLibrary(powerDll_);powerDll_=nullptr;std::vector<CpuPowerInfo>().swap(cpuBuffer_);std::vector<CpuFrequencyReading>().swap(frequencies_);
#endif
 }
 void sample(Sample &s){
#ifdef _WIN32
  if(disks_)sampleDisks(s);if(cpu_)sampleCpu(s);
#else
  if(cpu_)advancedValue(s,QStringLiteral("cpu_current_mhz"),{},QString::fromUtf8("Счётчик CurrentMhz доступен только в Windows."));
#endif
 }
};
}

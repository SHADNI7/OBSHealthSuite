#pragma once
#include "model.h"
#include "vram_math.h"
#include <QtCore/QByteArray>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <dxgi.h>
#endif

namespace doctor::detail {
// Read-only dedicated VRAM usage for each confirmed hardware DXGI adapter.
// Windows PDH reports adapter-wide dedicated usage; DXGI describes physical
// dedicated capacity. QueryVideoMemoryInfo would instead be a process budget
// and is deliberately not used. No graphics device, WMI or benchmark.
class VramPoll {
 bool enabled_=false;
 VramSlots slots_;
#ifdef _WIN32
 HMODULE dxgi_=nullptr;
 IDXGIFactory1 *factory_=nullptr;
 using CreateFactory=HRESULT (WINAPI*)(REFIID,void**);
 CreateFactory factoryProc_=nullptr;
 PDH_HQUERY query_=nullptr;
 PDH_HCOUNTER usage_=nullptr;
 QByteArray buffer_;
 std::vector<VramReading> readings_;
 unsigned tick_=0,queryFailures_=0;
 static constexpr DWORD maxBuffer=256*1024;
 void closeQuery(){
  if(query_)PdhCloseQuery(query_);
  query_=nullptr;usage_=nullptr;queryFailures_=0;
 }
 void openQuery(){
  if(query_)return;
  if(PdhOpenQueryW(nullptr,0,&query_)!=ERROR_SUCCESS){query_=nullptr;return;}
  if(PdhAddEnglishCounterW(query_,LR"(\GPU Adapter Memory(*)\Dedicated Usage)",0,&usage_)!=ERROR_SUCCESS){closeQuery();return;}
 }
 void refreshAdapters(){
  if(factory_){factory_->Release();factory_=nullptr;}
  slots_.update({},false);
  if(!dxgi_)dxgi_=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dxgi_)return;
  if(!factoryProc_)factoryProc_=reinterpret_cast<CreateFactory>(GetProcAddress(dxgi_,"CreateDXGIFactory1"));
  if(!factoryProc_||FAILED(factoryProc_(__uuidof(IDXGIFactory1),reinterpret_cast<void**>(&factory_)))||!factory_)return;
  std::vector<VramCapacity> capacities;capacities.reserve(maxVramAdapters);
  bool complete=false;
  for(UINT i=0;i<maxVramRows;++i){
   IDXGIAdapter1 *adapter=nullptr;const auto hr=factory_->EnumAdapters1(i,&adapter);
   if(hr==DXGI_ERROR_NOT_FOUND){complete=true;break;}
   if(FAILED(hr)||!adapter){if(adapter)adapter->Release();break;}
   DXGI_ADAPTER_DESC1 desc{};const auto dh=adapter->GetDesc1(&desc);adapter->Release();
   if(FAILED(dh))break;
   if(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)continue;
   capacities.push_back({{static_cast<uint32_t>(desc.AdapterLuid.HighPart),static_cast<uint32_t>(desc.AdapterLuid.LowPart)},static_cast<uint64_t>(desc.DedicatedVideoMemory)});
  }
  slots_.update(capacities,complete);
  if(!complete){factory_->Release();factory_=nullptr;}
 }
 std::wstring_view name(const wchar_t *ptr)const{
  if(!ptr)return {};
  const auto base=reinterpret_cast<std::uintptr_t>(buffer_.constData()),p=reinterpret_cast<std::uintptr_t>(ptr);
  if(p<base||p-base>=std::size_t(buffer_.size())||p%alignof(wchar_t))return {};
  const auto limit=std::min(maxGpuInstanceName+1,(std::size_t(buffer_.size())-(p-base))/sizeof(wchar_t));
  for(size_t n=0;n<limit;++n)if(ptr[n]==L'\0')return {ptr,n};
  return {};
 }
 bool collect(){
  readings_.clear();
  if(!query_||!usage_)return false;
  if(PdhCollectQueryData(query_)!=ERROR_SUCCESS){if(++queryFailures_>=5)closeQuery();return false;}
  queryFailures_=0;
  DWORD bytes=0,count=0;
  constexpr DWORD flags=PDH_FMT_LARGE|PDH_FMT_NOSCALE|PDH_FMT_NOCAP100;
  if(PdhGetFormattedCounterArrayW(usage_,flags,&bytes,&count,nullptr)!=PDH_MORE_DATA||!bytes||bytes>maxBuffer)return false;
  buffer_.resize(int(bytes));
  auto items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buffer_.data());
  if(PdhGetFormattedCounterArrayW(usage_,flags,&bytes,&count,items)!=ERROR_SUCCESS||bytes>DWORD(buffer_.size())||
     count>maxVramRows||count>DWORD(buffer_.size()/sizeof(PDH_FMT_COUNTERVALUE_ITEM_W)))return false;
  readings_.reserve(count);
  for(DWORD i=0;i<count;++i){
   const auto &item=items[i];const auto key=name(item.szName);
   if(gpuAsciiEqual(key,L"_Total"))continue;
   if(item.FmtValue.CStatus==PDH_CSTATUS_NO_INSTANCE)continue;
   auto instance=parseVramInstance(key);
   if(!instance)return false; // unknown identity: do not infer a match
   std::optional<uint64_t> measured;
   if((item.FmtValue.CStatus==PDH_CSTATUS_VALID_DATA||item.FmtValue.CStatus==PDH_CSTATUS_NEW_DATA)&&
      item.FmtValue.largeValue>=0&&uint64_t(item.FmtValue.largeValue)<=maxExactVramBytes)
    measured=uint64_t(item.FmtValue.largeValue);
   readings_.push_back({*instance,measured});
  }
  return !readings_.empty();
 }
#endif
 static void assign(Sample &s,const QString &key,std::optional<double> result,const QString &why){
  if(result){s.values[key]=*result;s.unavailable.remove(key);}
  else{s.values[key]=QJsonValue::Null;s.unavailable[key]=why;}
 }
 static void row(Sample &s,size_t slot,VramMeasures measures,const QString &why,const QString &capWhy){
  const auto prefix=QStringLiteral("gpu_")+QString::number(qulonglong(slot))+QStringLiteral("_vram_");
  assign(s,prefix+"used_gib",measures.usedGiB,why);
  assign(s,prefix+"capacity_gib",measures.capacityGiB,capWhy);
  assign(s,prefix+"pct",measures.percent,why);
 }
public:
 VramPoll()=default;
 VramPoll(const VramPoll&)=delete;VramPoll& operator=(const VramPoll&)=delete;
 ~VramPoll(){stop();}
 void start(bool enabled){
  stop();enabled_=enabled;
#ifdef _WIN32
  if(enabled_){refreshAdapters();openQuery();}
#endif
 }
 void stop(){
  enabled_=false;slots_.clear();
#ifdef _WIN32
  closeQuery();
  if(factory_)factory_->Release();
  factory_=nullptr;factoryProc_=nullptr;
  if(dxgi_)FreeLibrary(dxgi_);
  dxgi_=nullptr;buffer_.clear();std::vector<VramReading>().swap(readings_);tick_=0;
#endif
 }
 void sample(Sample &s){
  if(!enabled_)return;
  const auto noDedicated=QString::fromUtf8("DXGI не предоставил положительный объём выделенной видеопамяти. Общая ОЗУ не учитывается.");
#ifdef _WIN32
  // IsCurrent checks for insertion/removal without re-enumerating normally.
  // Unsupported/temporarily unavailable providers retry at most every 10 ticks.
  ++tick_;
  if((factory_&&!factory_->IsCurrent())||(!factory_&&tick_%10==0))refreshAdapters();
  if(!query_&&tick_%10==0)openQuery();
  const bool complete=collect();
  const auto unsupported=QString::fromUtf8("Нет согласованной пары Windows GPU Adapter Memory Dedicated Usage и DXGI по LUID; общая память, бюджеты и неоднозначные GPU-узлы исключены.");
  const auto removed=QString::fromUtf8("Графический адаптер отсутствует или изменился; ожидается подтверждённая конфигурация.");
  bool any=false;
  for(size_t i=0;i<slots_.entries().size();++i){
   const auto &slot=slots_.entries()[i];if(!slot.assigned)continue;any=true;
   if(!slot.present){row(s,i,{},removed,removed);continue;}
   const auto result=matchVram({slot.luid,slot.capacity},readings_,complete);
   row(s,i,result,slot.capacity?unsupported:noDedicated,noDedicated);
  }
  if(!any)row(s,0,{},QString::fromUtf8("Windows не предоставил подтверждённые аппаратные графические адаптеры."),noDedicated);
#else
  row(s,0,{},QString::fromUtf8("Выделенная видеопамять системно измеряется только в Windows."),noDedicated);
#endif
 }
};
} // namespace doctor::detail

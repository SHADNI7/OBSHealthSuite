#pragma once
#include "network_provider.h"
#include "model.h"
#include "metrics_math.h"
#include "advanced_hardware.h"
#include "vram_provider.h"
#include "gpu_system_math.h"
#include "mic_provider.h"
#include <obs.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include <QtCore/QSysInfo>
#include <QtCore/QSettings>
#include <QtCore/QString>
#include <QtCore/QJsonObject>
#include <QtWidgets/QWidget>
#include <deque>
#include <memory>
#include <atomic>
#include <limits>
#include <cmath>
#include <cstring>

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
#include <psapi.h>
#pragma comment(lib,"pdh.lib")
#endif

#ifdef HEALTH_SUITE
#include "telemetry.h"
inline auto suiteCpuStart(){return health_suite::cpuStart();}
inline double suiteCpuQuery(os_cpu_usage_info_t* h){return health_suite::cpuQuery(h);}
inline void suiteCpuStop(os_cpu_usage_info_t* h){health_suite::cpuStop(h);}
inline double suiteFps(){return health_suite::fps();}
#else
inline auto suiteCpuStart(){return os_cpu_usage_info_start();}
inline double suiteCpuQuery(os_cpu_usage_info_t* h){return os_cpu_usage_info_query(h);}
inline void suiteCpuStop(os_cpu_usage_info_t* h){os_cpu_usage_info_destroy(h);}
inline double suiteFps(){return obs_get_active_fps();}
#endif
namespace doctor {
namespace detail {
inline void value(Sample &s,const char *key,double v){
 if(std::isfinite(v)){s.values[QString::fromLatin1(key)]=v;s.unavailable.remove(QString::fromLatin1(key));}
 else{s.values[QString::fromLatin1(key)]=QJsonValue(QJsonValue::Null);s.unavailable[QString::fromLatin1(key)]=QString::fromUtf8("Некорректное значение счётчика.");}
}
inline void missing(Sample &s,const char *key,const QString &why){
 s.values[QString::fromLatin1(key)]=QJsonValue(QJsonValue::Null);s.unavailable[QString::fromLatin1(key)]=why;
}
// Fixed mask schema: disabled values are not zero and never disappear from
// reports. Shared contextual metrics belong to either relevant selected group.
inline void markUnavailableSchema(Sample &s,quint32 mask,bool stopped){
 const auto disabled=QString::fromUtf8("Показатель отключён в настройках.");
 const auto notRunning=QString::fromUtf8("Измерение не запущено.");
 auto group=[&](quint32 bits,std::initializer_list<const char*> keys){
  if(!(mask&bits)){for(auto key:keys)missing(s,key,disabled);}
  else if(stopped){for(auto key:keys)missing(s,key,notRunning);}
 };
 group(MetricFps,{"fps","frame_ms_avg","frame_ms_max","fps_1low","fps_01low",
  "render_frame_ms_avg","target_frame_ms","display_frame_ms","tick_samples","tick_samples_dropped"});
 group(MetricBitrate,{"bitrate_kbps","target_kbps","record_bitrate_kbps","congestion_pct","reconnecting"});
 group(MetricDrops,{"render_total_delta","render_lag_delta","render_lag_pct","encode_total_delta","encode_lag_delta","encode_lag_pct",
  "network_total_delta","network_drop_delta","network_drop_pct"});
 group(MetricCpu,{"obs_cpu_pct","system_cpu_pct"});
 group(MetricGpu,{"gpu_3d_pct","gpu_encode_pct","system_gpu_pct"});
 group(MetricAudio,{"audio_sample_rate_hz","audio_max_buffer_ms","audio_fixed_buffering","audio_buffer_ms","audio_dropped","audio_sync_ms","mic_peak_dbfs","mic_clip_active","mic_clip_events","mic_last_clip_ms"});
 group(MetricDisk,{"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms"});
 group(MetricRam,{"ram_load_pct","ram_available_gib","ram_total_gib","ram_commit_total_gib","ram_commit_limit_gib","ram_commit_pct","ram_page_reads_per_sec"});
 group(MetricSystemNetwork,{"system_net_down_mbps","system_net_up_mbps"});
 group(MetricBitrate|MetricDrops,{"streaming","recording"});
 group(MetricCpu|MetricGpu,{"temperature_c","throttling"});
 group(MetricAll,{"sample_interval_ms","ac_power","obs_minimized"});
}
inline QString text(const char *s){return s?QString::fromUtf8(s):QString{};}
inline QString safeLabel(QString s){
 // Reports contain no settings blobs, URLs, paths, stream credentials or
 // control bytes. Scene labels are short; probable path/credential labels
 // are omitted rather than trying to infer what is sensitive.
 const auto lower=s.toLower();
 if(s.contains("://")||s.contains('\\')||s.contains('/')||lower.contains("token=")||lower.contains("key=")||lower.contains("password"))
  return QString::fromUtf8("[скрыто]");
 QString out;out.reserve(std::min(qsizetype(96),s.size()));
 for(auto c:s){if(c.isPrint())out+=c;if(out.size()>=96)break;}
 return out;
}
inline QString outputId(obs_output_t *o){return o?text(obs_output_get_id(o)):QString{};}
inline bool knownBytes(const QString &id){
 // OBS 33.0.3 stock outputs with public get_total_bytes implementations.
 static const QStringList ids={"rtmp_output","ffmpeg_hls_muxer","ffmpeg_mpegts_muxer","whip_output","whip_output_video","whip_output_audio",
  "ffmpeg_muxer","ffmpeg_output","mp4_output","mov_output"};
 return ids.contains(id);
}
inline bool knownDrops(const QString &id){return id=="rtmp_output"||id=="ffmpeg_hls_muxer";}
inline bool knownCongestion(const QString &id){return id=="rtmp_output";}
using OutputRef=std::unique_ptr<obs_output_t,decltype(&obs_output_release)>;
using SourceRef=std::unique_ptr<obs_source_t,decltype(&obs_source_release)>;
inline OutputRef outputRef(obs_output_t *s){return OutputRef(s,obs_output_release);}
inline SourceRef sourceRef(obs_source_t *s){return SourceRef(s,obs_source_release);}
struct OutputIdentity {
 obs_weak_output_t *weak=nullptr;
 ~OutputIdentity(){clear();}
 void clear(){if(weak){obs_weak_output_release(weak);weak=nullptr;}}
 bool change(obs_output_t *o){
  if(weak&&o&&obs_weak_output_references_output(weak,o))return false;
  if(!weak&&!o)return false;
  clear();if(o)weak=obs_output_get_weak_output(o);return true;
 }
};
inline void pairValues(Sample &s,const std::optional<PairDelta> &d,const char *total,const char *bad,const char *percent,const QString &why){
 if(!d){missing(s,total,why);missing(s,bad,why);missing(s,percent,why);return;}
 value(s,total,double(d->total));value(s,bad,double(d->bad));
 if(auto pct=d->percent())value(s,percent,*pct);
 else missing(s,percent,d->total?QString::fromUtf8("Несогласованные снимки счётчиков; интервал исключён из процента."):QString::fromUtf8("За интервал нет кадров для вычисления процента."));
}
inline void copyOutputMeta(QJsonObject &m,const QString &prefix,obs_output_t *o){
 if(!o){m[prefix+"_output_id"]=QJsonValue(QJsonValue::Null);return;}
 m[prefix+"_output_id"]=safeLabel(outputId(o));
 if(auto enc=obs_output_get_video_encoder(o)){
  m[prefix+"_video_encoder_id"]=safeLabel(text(obs_encoder_get_id(enc)));
  m[prefix+"_video_codec"]=safeLabel(text(obs_encoder_get_codec(enc)));
  auto w=obs_encoder_get_width(enc),h=obs_encoder_get_height(enc);
  if(w&&h){m[prefix+"_encoder_width"]=double(w);m[prefix+"_encoder_height"]=double(h);}
 }
}
// Pure conversions, used by the Windows provider and synthetic tests.
inline std::optional<double> nonnegativeFinite(double raw,double multiplier=1.){
 if(!std::isfinite(raw)||raw<0.||!std::isfinite(multiplier)||multiplier<=0.)return std::nullopt;
 const double v=raw*multiplier;
 return std::isfinite(v)&&v>=0.?std::optional<double>(v):std::nullopt;
}
inline std::optional<double> diskActiveFromIdle(double idle){
 // PDH CStatus can be valid while time-based floating-point idle drifts
 // a fraction of a percentage point beyond its physical [0,100] range.
 // Correct only the small boundary error; missing/invalid and large
 // anomalies still represent unavailable measurements, never fake zero.
 constexpr double tolerance=.5;
 if(!std::isfinite(idle)||idle<-tolerance||idle>100.+tolerance)return std::nullopt;
 idle=std::clamp(idle,0.,100.);
 return 100.-idle;
}
inline std::optional<double> diskBytesToMBs(double bytesPerSecond){return nonnegativeFinite(bytesPerSecond,1.e-6);}
inline std::optional<double> diskSecondsToMs(double seconds){return nonnegativeFinite(seconds,1000.);}
inline std::optional<double> bytesToGiB(double bytes){return nonnegativeFinite(bytes,1./1073741824.);}
inline std::optional<double> commitRatio(double usedPages,double limitPages){
 if(!std::isfinite(usedPages)||!std::isfinite(limitPages)||usedPages<0.||limitPages<=0.||usedPages>limitPages)return std::nullopt;
 return 100.*(usedPages/limitPages);
}
class SystemPoll {
 bool wantCpu=false,wantGpu=false,wantDisk=false,wantRam=false,wantNet=false;
#ifdef _WIN32
 WindowsNetworkPoll networkPoll;
 std::optional<NetTrafficScope> lastNetworkScope;
 PDH_HQUERY query{};
 PDH_HCOUNTER cpu{},gpu{},diskIdle{},diskRead{},diskWrite{},diskQueue{},diskLatency{},diskTransfers{},pageReads{};
 bool pdhBaseline=false;
 QByteArray gpuBuffer;
 std::vector<GpuReading> gpuReadings;
 DWORD pid=0;
 static bool finiteValue(const PDH_FMT_COUNTERVALUE &v){
  return (v.CStatus==PDH_CSTATUS_VALID_DATA||v.CStatus==PDH_CSTATUS_NEW_DATA)&&
   std::isfinite(v.doubleValue)&&v.doubleValue>=0.;
 }
 static bool percentValue(const PDH_FMT_COUNTERVALUE &v){return finiteValue(v)&&v.doubleValue<=100.;}
 bool anyCounter()const{return cpu||gpu||diskIdle||diskRead||diskWrite||diskQueue||diskLatency||diskTransfers||pageReads;}
 void add(PDH_HCOUNTER &counter,const wchar_t *path){
  if(PdhAddEnglishCounterW(query,path,0,&counter)!=ERROR_SUCCESS)counter=nullptr;
 }
 static std::optional<double> scalar(PDH_HCOUNTER counter,bool signedBoundary=false){
  if(!counter)return std::nullopt;
  PDH_FMT_COUNTERVALUE v{};
  // Preserve native counter units (not PerfMon display scaling), and
  // do not let PDH cap out-of-range percentages to a misleading 100%.
  if(PdhGetFormattedCounterValue(counter,PDH_FMT_DOUBLE|PDH_FMT_NOSCALE|PDH_FMT_NOCAP100,nullptr,&v)!=ERROR_SUCCESS)return std::nullopt;
  const bool valid=(v.CStatus==PDH_CSTATUS_VALID_DATA||v.CStatus==PDH_CSTATUS_NEW_DATA)&&std::isfinite(v.doubleValue);
  if(!valid||(!signedBoundary&&v.doubleValue<0.))return std::nullopt;
  return v.doubleValue;
 }
 static void ramSnapshot(Sample &s){
  auto invalid=[&](const char *key){missing(s,key,QString::fromUtf8("Windows не предоставил корректный системный показатель памяти."));};
  MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
  if(GlobalMemoryStatusEx(&memory)){
   if(memory.dwMemoryLoad<=100)value(s,"ram_load_pct",double(memory.dwMemoryLoad));else invalid("ram_load_pct");
   const auto total=bytesToGiB(double(memory.ullTotalPhys)),avail=bytesToGiB(double(memory.ullAvailPhys));
   if(total&&*total>0.)value(s,"ram_total_gib",*total);else invalid("ram_total_gib");
   if(total&&avail&&*total>0.&&*avail<=*total)value(s,"ram_available_gib",*avail);else invalid("ram_available_gib");
  }else for(auto key:{"ram_load_pct","ram_available_gib","ram_total_gib"})invalid(key);
  // Commit is system-wide committed virtual memory, not physical RAM usage
  // or page-file bytes. GetPerformanceInfo returns page counts/page size.
  PERFORMANCE_INFORMATION commit{};commit.cb=sizeof(commit);
  if(GetPerformanceInfo(&commit,sizeof(commit))&&commit.PageSize>0&&commit.CommitLimit>0){
   const auto used=bytesToGiB(double(commit.CommitTotal)*double(commit.PageSize));
   const auto limit=bytesToGiB(double(commit.CommitLimit)*double(commit.PageSize));
   if(used)value(s,"ram_commit_total_gib",*used);else invalid("ram_commit_total_gib");
   if(limit&&*limit>0.)value(s,"ram_commit_limit_gib",*limit);else invalid("ram_commit_limit_gib");
   if(auto pct=commitRatio(double(commit.CommitTotal),double(commit.CommitLimit)))value(s,"ram_commit_pct",*pct);else invalid("ram_commit_pct");
  }else for(auto key:{"ram_commit_total_gib","ram_commit_limit_gib","ram_commit_pct"})invalid(key);
 }
 void diskSnapshot(Sample &s){
  if(auto raw=scalar(diskIdle,true))if(auto v=diskActiveFromIdle(*raw))value(s,"disk_active_pct",*v);
  if(auto raw=scalar(diskRead))if(auto v=diskBytesToMBs(*raw))value(s,"disk_read_mbps",*v);
  if(auto raw=scalar(diskWrite))if(auto v=diskBytesToMBs(*raw))value(s,"disk_write_mbps",*v);
  if(auto raw=scalar(diskQueue))value(s,"disk_queue_depth",*raw);
  // Average latency without any completed transfers is not an observed zero.
  // An extra scalar Disk Transfers/sec verifies there was activity.
  auto transfers=scalar(diskTransfers);
  if(transfers&&*transfers>0.){
   if(auto raw=scalar(diskLatency))if(auto v=diskSecondsToMs(*raw))value(s,"disk_latency_ms",*v);
  }else missing(s,"disk_latency_ms",QString::fromUtf8("Нет подтверждённых дисковых операций за интервал для оценки средней задержки."));
 }
 // The wildcard provider returns all process/engine records in a single
 // bounded buffer. Check name bounds before interpreting provider pointers.
 std::wstring_view gpuName(const wchar_t *name)const{
  if(!name)return {};
  const auto base=reinterpret_cast<std::uintptr_t>(gpuBuffer.constData()),ptr=reinterpret_cast<std::uintptr_t>(name);
  if(ptr<base||ptr-base>=std::size_t(gpuBuffer.size())||ptr%alignof(wchar_t))return {};
  const auto limit=std::min(maxGpuInstanceName+1,(std::size_t(gpuBuffer.size())-(ptr-base))/sizeof(wchar_t));
  for(std::size_t n=0;n<limit;n++)if(name[n]==L'\0')return {name,n};
  return {};
 }
 void networkSnapshot(Sample &s){
  auto r=networkPoll.sample();
  if(r.scope!=lastNetworkScope){
   if(r.scope==NetTrafficScope::DefaultRoute)s.events<<QString::fromUtf8("Сеть системы: физический адаптер маршрута по умолчанию.");
   else if(r.scope==NetTrafficScope::PhysicalAggregate)s.events<<QString::fromUtf8("Сеть системы: суммарно по активным физическим Ethernet/Wi-Fi адаптерам.");
   else s.events<<QString::fromUtf8("Сеть системы: подтверждённые физические адаптеры недоступны.");
   lastNetworkScope=r.scope;
  }
  if(r.rate){
   value(s,"system_net_down_mbps",r.rate->downMbps);value(s,"system_net_up_mbps",r.rate->upMbps);return;
  }
  const char* why;
  switch(r.status){
   case NetPollStatus::NoPhysical:why="Нет подтверждённых активных физических Ethernet/Wi-Fi адаптеров.";break;
   case NetPollStatus::AdapterChanged:why="Изменилась область измерения или набор физических адаптеров; ожидается новый интервал.";break;
   case NetPollStatus::CounterReset:why="Счётчики байтов одного из адаптеров уменьшились или сброшены; весь интервал исключён.";break;
   case NetPollStatus::TimeInvalid:why="Некорректный или слишком длинный интервал счётчиков адаптера; ожидается новый интервал.";break;
   case NetPollStatus::Baseline:why="Первый снимок счётчиков физических адаптеров; ожидается второй снимок.";break;
   default:why="Windows не предоставил согласованный набор счётчиков физических интерфейсов.";break;
  }
  missing(s,"system_net_down_mbps",QString::fromUtf8(why));missing(s,"system_net_up_mbps",QString::fromUtf8(why));
 }
 void gpuSnapshot(Sample &s){
  if(!gpu)return;
  DWORD bytes=0,count=0;
  constexpr DWORD flags=PDH_FMT_DOUBLE|PDH_FMT_NOSCALE|PDH_FMT_NOCAP100;
  const auto malformed=QString::fromUtf8("Неполная или некорректная выборка GPU Engine Windows PDH.");
  if(PdhGetFormattedCounterArrayW(gpu,flags,&bytes,&count,nullptr)!=PDH_MORE_DATA||!bytes||bytes>4*1024*1024)return;
  gpuBuffer.resize(int(bytes));
  auto items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(gpuBuffer.data());
  if(PdhGetFormattedCounterArrayW(gpu,flags,&bytes,&count,items)!=ERROR_SUCCESS||
     !count||count>maxGpuInstances||count>DWORD(gpuBuffer.size()/sizeof(PDH_FMT_COUNTERVALUE_ITEM_W))){
   missing(s,"system_gpu_pct",malformed);return;
  }
  gpuReadings.clear();gpuReadings.reserve(count);
  bool complete=true;
  double three=-1,encode=-1;
  for(DWORD i=0;i<count;i++){
   auto &item=items[i];
   // A process which disappeared between samples no longer occupies an
   // engine. Other invalid states (e.g. missing rate baseline) make the
   // system snapshot incomplete instead of silently turning into 0%.
   if(item.FmtValue.CStatus==PDH_CSTATUS_NO_INSTANCE)continue;
   const auto name=gpuName(item.szName);
   if(gpuAsciiEqual(name,L"_Total"))continue; // never sum a composite counter
   const auto instance=parseGpuInstance(name);
   if(!percentValue(item.FmtValue)){complete=false;continue;}
   const double val=item.FmtValue.doubleValue;
   if(instance)gpuReadings.push_back({instance->key,instance->pid,val});
   else complete=false;
   // Preserve the established OBS process-specific by-engine-type metric
   // even on providers whose names lack a full parseable hardware identity.
   // That fallback is never used for system aggregation.
   std::wstring_view type;
   if(instance){if(instance->pid!=pid)continue;type=instance->type;}
   else{
    auto fallback=name;uint32_t process=0;
    if(!consume(fallback,L"pid_")||!uintField(fallback,process)||process!=pid||fallback.empty()||fallback.front()!=L'_')continue;
    for(std::size_t k=0;k<fallback.size();++k){auto part=fallback.substr(k);if(consume(part,L"_engtype_")){type=part;break;}}
   }
   if(consume(type,L"3D"))three=std::max(three,val);
   else if(consume(type,L"VideoEncode"))encode=std::max(encode,val);
  }
  if(three>=0.)value(s,"gpu_3d_pct",three);
  else missing(s,"gpu_3d_pct",QString::fromUtf8("PDH не сообщает 3D-движок процесса OBS."));
  if(encode>=0.)value(s,"gpu_encode_pct",encode);
  else missing(s,"gpu_encode_pct",QString::fromUtf8("PDH не сообщает VideoEncode-движок процесса OBS (это не равно 0%)."));
  if(auto total=systemGpuPercent(gpuReadings,complete))value(s,"system_gpu_pct",*total);
  else missing(s,"system_gpu_pct",complete&&gpuReadings.empty()?QString::fromUtf8("Нет подтверждённых экземпляров GPU Engine за интервал (это не равно 0%)."):malformed);
 }
#endif
 public:
 void start(bool cpuEnabled,bool gpuEnabled,bool diskEnabled,bool ramEnabled,bool networkEnabled=false){
  stop();
  wantCpu=cpuEnabled;wantGpu=gpuEnabled;wantDisk=diskEnabled;wantRam=ramEnabled;wantNet=networkEnabled;
  if(!wantCpu&&!wantGpu&&!wantDisk&&!wantRam)return;
#ifdef _WIN32
  if(wantGpu)pid=GetCurrentProcessId();
  if(PdhOpenQueryW(nullptr,0,&query)!=ERROR_SUCCESS){query=nullptr;return;}
  if(wantCpu)add(cpu,LR"(\Processor(_Total)\% Processor Time)");
  if(wantGpu)add(gpu,LR"(\GPU Engine(*)\Utilization Percentage)");
  if(wantDisk){
   add(diskIdle,LR"(\PhysicalDisk(_Total)\% Idle Time)");
   add(diskRead,LR"(\PhysicalDisk(_Total)\Disk Read Bytes/sec)");
   add(diskWrite,LR"(\PhysicalDisk(_Total)\Disk Write Bytes/sec)");
   add(diskQueue,LR"(\PhysicalDisk(_Total)\Current Disk Queue Length)");
   add(diskLatency,LR"(\PhysicalDisk(_Total)\Avg. Disk sec/Transfer)");
   add(diskTransfers,LR"(\PhysicalDisk(_Total)\Disk Transfers/sec)");
  }
  if(wantRam)add(pageReads,LR"(\Memory\Page Reads/sec)");
  if(anyCounter())pdhBaseline=PdhCollectQueryData(query)==ERROR_SUCCESS; // warm-up only
#endif
 }
 void stop(){
  wantCpu=wantGpu=wantDisk=wantRam=wantNet=false;
#ifdef _WIN32
  networkPoll.reset();lastNetworkScope.reset();
  if(query)PdhCloseQuery(query);
  query=nullptr;cpu=gpu=diskIdle=diskRead=diskWrite=diskQueue=diskLatency=diskTransfers=pageReads=nullptr;
  pdhBaseline=false;gpuBuffer.clear();std::vector<GpuReading>().swap(gpuReadings);pid=0;
#endif
 }
 ~SystemPoll(){stop();}
 void sample(Sample &s){
#ifdef _WIN32
  if(wantNet)networkSnapshot(s); // independent of PDH; no traffic generated
  const auto pdhWhy=QString::fromUtf8("Счётчик Windows PDH недоступен или ещё не накопил данные.");
  if(wantCpu)missing(s,"system_cpu_pct",pdhWhy);
  if(wantGpu)for(auto key:{"gpu_3d_pct","gpu_encode_pct","system_gpu_pct"})missing(s,key,pdhWhy);
  if(wantDisk)for(auto key:{"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms"})missing(s,key,pdhWhy);
  if(wantRam){
   missing(s,"ram_page_reads_per_sec",pdhWhy);
   ramSnapshot(s); // independent of PDH validity; no extra per-process query
  }
  if(!query||!anyCounter())return;
  if(PdhCollectQueryData(query)!=ERROR_SUCCESS){pdhBaseline=false;return;}
  if(!pdhBaseline){pdhBaseline=true;return;} // a second valid snapshot is needed for rates
  if(wantCpu)if(auto v=scalar(cpu);v&&*v<=100.)value(s,"system_cpu_pct",*v);
  if(wantDisk)diskSnapshot(s);
  if(wantRam)if(auto v=scalar(pageReads))value(s,"ram_page_reads_per_sec",*v);
  if(wantGpu)gpuSnapshot(s);
#else
  const auto why=QString::fromUtf8("Системные счётчики доступны только в Windows.");
  if(wantNet)for(auto key:{"system_net_down_mbps","system_net_up_mbps"})missing(s,key,why);
  if(wantCpu)missing(s,"system_cpu_pct",why);
  if(wantGpu)for(auto key:{"gpu_3d_pct","gpu_encode_pct","system_gpu_pct"})missing(s,key,why);
  if(wantDisk)for(auto key:{"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms"})missing(s,key,why);
  if(wantRam)for(auto key:{"ram_load_pct","ram_available_gib","ram_total_gib","ram_commit_total_gib","ram_commit_limit_gib","ram_commit_pct","ram_page_reads_per_sec"})missing(s,key,why);
#endif
 }
 static int acPower(){
#ifdef _WIN32
  SYSTEM_POWER_STATUS p{};
  if(GetSystemPowerStatus(&p)&&p.ACLineStatus<=1)return int(p.ACLineStatus);
#endif
  return -1;
 }
};
} // namespace detail

class Collector {
 detail::TickRing<4096> ticks;
 std::deque<std::pair<qint64,detail::U64>> recentTicks;
 std::atomic<detail::U64> streamEpoch{0},recordEpoch{0},videoEpoch{0};
 detail::U64 oldStreamEpoch=0,oldRecordEpoch=0,oldVideoEpoch=0;
 detail::PairCounter renderCounters,encodeCounters,networkCounters,networkTotals;
 detail::ByteCounter streamBytes,recordBytes;
 detail::OutputIdentity streamIdentity,recordIdentity;
 detail::SystemPoll system;
 detail::AdvancedHardwarePoll advancedHardware;detail::VramPoll vram;
 bool advancedDisk=false,advancedCpuFrequency=false,advancedVram=false;
 detail::MicMonitor microphone;
 os_cpu_usage_info_t *cpu=nullptr;
 quint32 enabled=MetricAll; // immutable while callbacks are registered
 bool running=false,tickRegistered=false,eventsRegistered=false;
 bool hadState=false,hadContext=false,oldStreaming=false,oldRecording=false,oldReconnect=false,oldPaused=false,oldMinimized=false;
 bool has(quint32 bits)const{return (enabled&bits)!=0;}
 int oldPower=-1;
 video_t *videoIdentity=nullptr; // compare only; never dereference a past pointer
 uint32_t oldWidth=0,oldHeight=0,oldFpsNum=0,oldFpsDen=0;
 bool videoWasValid=false,streamByteSupport=false,recordByteSupport=false;
 qint64 lastElapsed=-1;
 QJsonObject meta;
 // OBS executes this on its video thread once per tick. No Qt objects, locks,
 // allocations, source/object queries or system telemetry here.
 static void tick(void *opaque,float /*scheduledSeconds*/){
  static_cast<Collector*>(opaque)->ticks.tick(os_gettime_ns());
 }
 static void frontend(obs_frontend_event e,void *opaque){
  auto *p=static_cast<Collector*>(opaque);
  switch(e){
   case OBS_FRONTEND_EVENT_STREAMING_STARTED:case OBS_FRONTEND_EVENT_STREAMING_STOPPED:if(p->has(MetricBitrate|MetricDrops))p->streamEpoch.fetch_add(1,std::memory_order_relaxed);break;
   case OBS_FRONTEND_EVENT_RECORDING_STARTED:case OBS_FRONTEND_EVENT_RECORDING_STOPPED:case OBS_FRONTEND_EVENT_RECORDING_PAUSED:case OBS_FRONTEND_EVENT_RECORDING_UNPAUSED:if(p->has(MetricBitrate|MetricDrops))p->recordEpoch.fetch_add(1,std::memory_order_relaxed);break;
   case OBS_FRONTEND_EVENT_PROFILE_CHANGED:case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:if(p->has(MetricFps|MetricDrops))p->videoEpoch.fetch_add(1,std::memory_order_relaxed);break;
   default:break;
  }
 }
 void resetCounters(){
  renderCounters.reset();encodeCounters.reset();networkCounters.reset();networkTotals.reset();streamBytes.reset();recordBytes.reset();
  streamIdentity.clear();recordIdentity.clear();videoIdentity=nullptr;videoWasValid=false;
  oldWidth=oldHeight=oldFpsNum=oldFpsDen=0;
  streamByteSupport=recordByteSupport=false;
 }
 void collectMic(Sample &s){
  using namespace detail;
  const auto m=microphone.sample();
  const char*message;
  switch(m.status){
   case MicSelectionStatus::Ambiguous:message="Найдено несколько входов микрофона. Выберите конкретный источник в настройках.";break;
   case MicSelectionStatus::ExplicitUnavailable:message="Выбранный аудиовход недоступен или удалён.";break;
   case MicSelectionStatus::TooMany:message="Слишком много аудиоисточников для безопасного автоматического выбора. Выберите вход вручную.";break;
   case MicSelectionStatus::AttachFailed:message="Не удалось подключить измеритель уровня OBS к выбранному входу.";break;
   case MicSelectionStatus::Selected:message="За интервал нет подтверждённых пиков входного сигнала OBS (не равно тишине).";break;
   default:message="Поддерживаемый вход микрофона OBS не найден.";break;
  }
  const auto why=QString::fromUtf8(message);
  if(m.status==MicSelectionStatus::Selected&&m.reading.peakDbfs)value(s,"mic_peak_dbfs",*m.reading.peakDbfs);
  else missing(s,"mic_peak_dbfs",why);
  if(m.clipActive)value(s,"mic_clip_active",*m.clipActive?1.:0.);
  else missing(s,"mic_clip_active",why);
  if(m.reading.everSeen)value(s,"mic_clip_events",double(m.reading.clipEvents));
  else missing(s,"mic_clip_events",why);
  if(m.lastClipMs)value(s,"mic_last_clip_ms",*m.lastClipMs);
  else missing(s,"mic_last_clip_ms",QString::fromUtf8("За сеанс не наблюдалось приближения входного пика к 0 dBFS."));
 }
 void captureMeta(){
  using namespace detail;
  meta={{"obs_version",text(obs_get_version_string())},{"os",QSysInfo::prettyProductName()},
        {"os_kernel",QSysInfo::kernelVersion()},{"enabled_metrics_mask",double(enabled)},
        {"fps_method","obs_get_active_fps: OBS video-loop reported FPS"},
        {"frame_cadence_method","os_gettime_ns between actual obs_add_tick_callback invocations; scheduling/callback cadence, not GPU completion, game FPS, display scanout or encoder latency"},
        {"render_frame_ms_method","obs_get_average_frame_time_ns: OBS graphics loop elapsed work, excludes video_sleep; not GPU-only timing"},
        {"low_fps_method","Approximation: 1000 / mean ms of slowest ceil(1% or 0.1%) callback intervals, rolling up to 60s or 8192 intervals. Minimum 100 / 1000 intervals; gaps/overflow invalidate estimates"},
        {"delta_method","Counter deltas between GUI samples; reset/decrease/output replacement invalidates the first delta. Percent uses interval lost / interval total; cumulative observed frame counts add valid interval deltas only; passed = paired total - paired lost; paired percent excludes unpaired intervals; inactive/reset/invalid current sample remains unavailable"},
        {"encode_method","video_output_get_total_frames/skipped_frames on main OBS video output pipeline; global raw/texture consumers, not a particular encoder latency"},
        {"network_method","Active streaming video output only; known stock RTMP/HLS dropped-frame counters, congestion RTMP only; unsupported outputs report unavailable, not zero"},
        {"bitrate_method","Output total byte counter delta * 8 / actual elapsed milliseconds; includes audio/transport/container overhead if output reports it. recording separate from streaming"},
        {"target_bitrate_method","Configured positive video encoder bitrate setting (kb/s), not guaranteed actual bitrate or CBR"},
        {"obs_cpu_method","os_cpu_usage_info_query: OBS process CPU normalized by logical CPUs, not per-core percent"},
        {"system_cpu_method","Windows PDH Processor(_Total) % Processor Time"},
        {"gpu_method","Windows PDH current OBS PID GPU Engine: maximum reported 3D / VideoEncode instance utilization, not total physical GPU utilization"},
        {"system_gpu_method","Windows PDH GPU Engine(*) all PID instances; group by LUID + physical adapter + engine, sum distinct PID busy percentages per engine (cap 100), take busiest engine per adapter and max across adapters. Not average or sum across engines. Incomplete/invalid snapshots are unavailable; not an exact Task Manager replica."},
        {"system_network_method","Windows local physical Ethernet/Wi-Fi interface counters. Prefer a confirmed physical default route (IPv4 preferred, IPv6 if no connected IPv4 default); otherwise sum all active confirmed physical interfaces from GetIfTable2, excluding virtual/VPN/bridge/tunnel/loopback/filter/endpoint interfaces. Includes LAN and VPN traffic at underlying physical adapters; scope changes recorded as events. InOctets/OutOctets deltas over actual monotonic interval in decimal Mbps. Topology/scope/counter reset invalidates the whole interval; no partial totals, no active probes or OBS bitrate inference."},
        {"audio_method","Optional selected capture input OBS obs_volmeter sample peaks, pre-source-volume input_peak dBFS; no audio configuration or buffer query. Display range -120..+120 (silence floored), 0.1 dB quantized; near-full-scale threshold >= -0.1 dBFS, event per observed below-to-threshold run, last hot callback latches 4 seconds; cumulative session count. Not hardware ADC clipping, true peak, buffer fill or PCM recording. No source names or UUIDs exported."},
        {"disk_method","Windows PDH PhysicalDisk(_Total) aggregate across disks: active %=100 - % Idle Time; read/write decimal MB/s (bytes/s / 1e6); Current Disk Queue Length snapshot; Avg. Disk sec/Transfer * 1000, only when transfers/sec confirms activity. Not per-drive maximum or OBS process I/O."},
        {"ram_method","Windows system-wide GlobalMemoryStatusEx physical memory load and available/total GiB (bytes / 2^30); GetPerformanceInfo commit total/limit page counts * page size, commit ratio. Memory Page Reads/sec counts disk read operations for hard faults; not pagefile alone, pages/sec or OBS process memory."},
        {"metadata_at","Start of test; later output/scene changes are recorded as observations where detectable."},{"privacy","No streaming keys, URLs, profile settings blobs, file paths or device IDs are exported."}};
if(has(MetricCpu)){
   meta["cpu_arch"]=QSysInfo::currentCpuArchitecture();
   meta["cpu_logical_cores"]=os_get_logical_cores();meta["cpu_physical_cores"]=os_get_physical_cores();
#ifdef _WIN32
  QSettings processor("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",QSettings::NativeFormat);
  auto model=safeLabel(processor.value("ProcessorNameString").toString().trimmed());
  if(!model.isEmpty())meta["cpu_model"]=model;
#endif
  }
  if(!has(MetricFps))for(auto key:{"fps_method","frame_cadence_method","render_frame_ms_method","low_fps_method"})meta.remove(key);
  if(!has(MetricDrops))for(auto key:{"delta_method","encode_method","network_method"})meta.remove(key);
  if(!has(MetricBitrate))for(auto key:{"bitrate_method","target_bitrate_method"})meta.remove(key);
  if(!has(MetricCpu))for(auto key:{"obs_cpu_method","system_cpu_method"})meta.remove(key);
  if(!has(MetricGpu)){meta.remove("gpu_method");meta.remove("system_gpu_method");}
  if(!has(MetricAudio))meta.remove("audio_method");
  if(!has(MetricDisk))meta.remove("disk_method");
  if(!has(MetricRam))meta.remove("ram_method");
  if(!has(MetricSystemNetwork))meta.remove("system_network_method");
  struct obs_video_info vi{};
  if(has(MetricFps|MetricDrops|MetricBitrate|MetricGpu)&&obs_get_video_info(&vi)){
   meta["base_width"]=double(vi.base_width);meta["base_height"]=double(vi.base_height);
   meta["output_width"]=double(vi.output_width);meta["output_height"]=double(vi.output_height);
   meta["fps_num"]=double(vi.fps_num);meta["fps_den"]=double(vi.fps_den);
   if(vi.fps_den)meta["configured_fps"]=double(vi.fps_num)/vi.fps_den;
   meta["graphics_backend"]=safeLabel(text(vi.graphics_module));meta["graphics_adapter_index"]=double(vi.adapter);
   // One optional, read-only snapshot at test start; never query on the tick.
   if(has(MetricGpu)){
   obs_enter_graphics();
   QString renderer=text(gs_get_renderer()),driver=text(gs_get_driver_version());
   struct Adapter {uint32_t index;QString name;};Adapter selected{vi.adapter,{}};
   if(renderer.isEmpty())gs_enum_adapters([](void *opaque,const char *name,uint32_t id){
    auto &a=*static_cast<Adapter*>(opaque);if(id!=a.index)return true;a.name=text(name);return false;
   },&selected);
   obs_leave_graphics();
   if(renderer.isEmpty())renderer=selected.name;
   meta["gpu_model"]=renderer.isEmpty()?QJsonValue(QJsonValue::Null):QJsonValue(safeLabel(renderer));
   meta["gpu_driver"]=driver.isEmpty()?QJsonValue(QJsonValue::Null):QJsonValue(safeLabel(driver));
   }
  }
  auto scene=sourceRef(obs_frontend_get_current_scene());
  meta["scene"]=scene?QJsonValue(safeLabel(text(obs_source_get_name(scene.get())))):QJsonValue(QJsonValue::Null);
  if(has(MetricBitrate|MetricDrops)){
   auto stream=outputRef(obs_frontend_get_streaming_output());copyOutputMeta(meta,"stream",stream.get());
   if(has(MetricBitrate)){auto record=outputRef(obs_frontend_get_recording_output());copyOutputMeta(meta,"record",record.get());}
  }
 }
 void cadence(Sample &s){
  using namespace detail;
  auto batch=ticks.drain();
  value(s,"tick_samples",double(batch.intervals.size()));value(s,"tick_samples_dropped",double(batch.dropped));
  if(batch.dropped||batch.discontinuities){
   recentTicks.clear();
   s.events<<QString::fromUtf8("Разрыв/переполнение измерений видеотиков: оценки кадрового ритма за интервал недоступны.");
   for(auto key:{"frame_ms_avg","frame_ms_max","fps_1low","fps_01low"})missing(s,key,QString::fromUtf8("Неполная последовательность видеотиков; интервал исключён."));
   return;
  }
  if(batch.intervals.empty()){
   for(auto key:{"frame_ms_avg","frame_ms_max","fps_1low","fps_01low"})missing(s,key,QString::fromUtf8("За интервал не получены новые интервалы видеотиков."));
   while(!recentTicks.empty()&&s.elapsedMs-recentTicks.front().first>60000)recentTicks.pop_front();
   return;
  }
  long double sum=0;detail::U64 maxNs=0;
  for(auto n:batch.intervals){sum+=n;maxNs=std::max(maxNs,n);recentTicks.emplace_back(s.elapsedMs,n);}
  value(s,"frame_ms_avg",double(sum/batch.intervals.size()/1000000.L));value(s,"frame_ms_max",double(maxNs)/1000000.);
  while(!recentTicks.empty()&&(recentTicks.size()>8192||s.elapsedMs-recentTicks.front().first>60000))recentTicks.pop_front();
  std::vector<detail::U64> times;times.reserve(recentTicks.size());for(auto &entry:recentTicks)times.push_back(entry.second);
  if(auto low=tailFps(times,.01,100))value(s,"fps_1low",*low);
  else missing(s,"fps_1low",QString::fromUtf8("Нужно не менее 100 интервалов для оценки 1% low."));
  if(auto low=tailFps(times,.001,1000))value(s,"fps_01low",*low);
  else missing(s,"fps_01low",QString::fromUtf8("Нужно не менее 1000 интервалов для оценки 0,1% low."));
 }
 void collectVideo(Sample &s,bool resetVideo){
  using namespace detail;
  const bool wantFps=has(MetricFps),wantDrops=has(MetricDrops);
  if(!wantFps&&!wantDrops)return;
  struct obs_video_info vi{};
  bool valid=obs_get_video_info(&vi);
  auto current=valid&&wantDrops?obs_get_video():nullptr;
  bool changed=resetVideo||valid!=videoWasValid||current!=videoIdentity||
    (valid&&(vi.output_width!=oldWidth||vi.output_height!=oldHeight||vi.fps_num!=oldFpsNum||vi.fps_den!=oldFpsDen));
  if(changed){renderCounters.reset();encodeCounters.reset();}
  videoWasValid=valid;videoIdentity=current;
  if(valid){oldWidth=vi.output_width;oldHeight=vi.output_height;oldFpsNum=vi.fps_num;oldFpsDen=vi.fps_den;}
  if(!valid){
   const auto why=QString::fromUtf8("Видеопайплайн OBS не инициализирован.");
   if(wantFps)for(auto key:{"fps","render_frame_ms_avg","target_frame_ms"})missing(s,key,why);
   if(wantDrops)for(auto key:{"render_total_delta","render_lag_delta","render_lag_pct","encode_total_delta","encode_lag_delta","encode_lag_pct"})missing(s,key,why);
   return;
  }
  if(wantFps){
   const double fps=suiteFps();if(std::isfinite(fps)&&fps>0.)value(s,"fps",fps);else missing(s,"fps",QString::fromUtf8("OBS ещё не накопил измерение FPS."));
   auto avg=obs_get_average_frame_time_ns(),interval=obs_get_frame_interval_ns();
   if(avg)value(s,"render_frame_ms_avg",double(avg)/1000000.);else missing(s,"render_frame_ms_avg",QString::fromUtf8("OBS ещё не накопил среднее время графического цикла."));
   if(interval)value(s,"target_frame_ms",double(interval)/1000000.);else missing(s,"target_frame_ms",QString::fromUtf8("Целевой интервал видеопайплайна недоступен."));
  }
  if(!wantDrops)return;
  auto r=renderCounters.step(obs_get_total_frames(),obs_get_lagged_frames());
  const auto baseline=QString::fromUtf8("Первый интервал, смена видеопайплайна или сброс счётчика.");
  pairValues(s,r,"render_total_delta","render_lag_delta","render_lag_pct",baseline);
  // OBS33 video_output_active() reports only raw_active, not hardware
  // texture encoders. Include active frontend output consumers as well.
  bool hasConsumer=current&&(video_output_active(current)||obs_frontend_streaming_active()||
   obs_frontend_recording_active()||obs_frontend_replay_buffer_active()||obs_frontend_virtualcam_active());
  if(hasConsumer){
   auto e=encodeCounters.step(video_output_get_total_frames(current),video_output_get_skipped_frames(current));
   pairValues(s,e,"encode_total_delta","encode_lag_delta","encode_lag_pct",baseline);
  }else{
   encodeCounters.reset();
   pairValues(s,std::nullopt,"encode_total_delta","encode_lag_delta","encode_lag_pct",QString::fromUtf8("Нет активного потребителя основного видеовыхода OBS."));
  }
 }
 void collectContext(Sample &s){
  using namespace detail;
  int power=SystemPoll::acPower();
  auto window=static_cast<QWidget*>(obs_frontend_get_main_window());bool minimized=window&&window->isMinimized();
  if(hadContext){
   if(power!=oldPower&&power>=0)s.events<<(power?QString::fromUtf8("Питание от сети."):QString::fromUtf8("Питание от батареи."));
   if(window&&minimized!=oldMinimized)s.events<<(minimized?QString::fromUtf8("Главное окно OBS свёрнуто."):QString::fromUtf8("Главное окно OBS восстановлено."));
  }
  oldPower=power;oldMinimized=minimized;hadContext=true;
  if(power>=0)value(s,"ac_power",double(power));else missing(s,"ac_power",QString::fromUtf8("Источник питания недоступен."));
  if(window)value(s,"obs_minimized",minimized?1.:0.);else missing(s,"obs_minimized",QString::fromUtf8("Главное окно OBS недоступно."));
 }
 void collectOutputs(Sample &s){
  using namespace detail;
  const bool wantBitrate=has(MetricBitrate),wantDrops=has(MetricDrops);
  if(!wantBitrate&&!wantDrops)return;
  auto stream=outputRef(obs_frontend_get_streaming_output());
  auto record=outputRef(wantBitrate?obs_frontend_get_recording_output():nullptr);
  bool streaming=obs_frontend_streaming_active(),recording=obs_frontend_recording_active();
  bool reconnect=stream&&obs_output_reconnecting(stream.get());
  bool paused=wantBitrate&&recording&&obs_frontend_recording_paused();
  auto se=streamEpoch.load(std::memory_order_relaxed),re=recordEpoch.load(std::memory_order_relaxed);
  bool newStream=streamIdentity.change(stream.get())||se!=oldStreamEpoch||streaming!=oldStreaming||reconnect!=oldReconnect;
  bool newRecord=wantBitrate&&(recordIdentity.change(record.get())||re!=oldRecordEpoch||recording!=oldRecording||paused!=oldPaused);
  if(newStream){networkCounters.reset();networkTotals.reset();streamBytes.reset();streamByteSupport=false;}
  if(newRecord){recordBytes.reset();recordByteSupport=false;}
  if(hadState){
   if(streaming!=oldStreaming)s.events<<(streaming?QString::fromUtf8("Трансляция активирована."):QString::fromUtf8("Трансляция остановлена."));
   else if(se!=oldStreamEpoch)s.events<<QString::fromUtf8("Состояние трансляции изменилось между выборками.");
   if(recording!=oldRecording)s.events<<(recording?QString::fromUtf8("Запись активирована."):QString::fromUtf8("Запись остановлена."));
   else if(wantBitrate&&paused!=oldPaused)s.events<<(paused?QString::fromUtf8("Запись на паузе."):QString::fromUtf8("Запись продолжена."));
   if(wantBitrate&&reconnect!=oldReconnect)s.events<<(reconnect?QString::fromUtf8("OBS сообщает переподключение к серверу."):QString::fromUtf8("Состояние переподключения завершено."));
  }
  oldStreamEpoch=se;oldRecordEpoch=re;oldStreaming=streaming;oldRecording=recording;oldReconnect=reconnect;
  oldPaused=paused;hadState=true;
  value(s,"streaming",streaming?1.:0.);value(s,"recording",recording?1.:0.);
  if(wantBitrate){if(stream||!streaming)value(s,"reconnecting",reconnect?1.:0.);else missing(s,"reconnecting",QString::fromUtf8("Активный выход трансляции недоступен."));}
  const auto inactive=QString::fromUtf8("Нет активной трансляции.");const auto retry=QString::fromUtf8("Переподключение: текущий интервал сброшен.");
  if(stream&&streaming&&!reconnect){
   const QString id=outputId(stream.get());
   if(wantDrops){
   bool videoOut=(obs_output_get_flags(stream.get())&OBS_OUTPUT_VIDEO)!=0;
   int total=videoOut?obs_output_get_total_frames(stream.get()):-1;
   int dropped=videoOut&&knownDrops(id)?obs_output_get_frames_dropped(stream.get()):-1;
   // Optional API returns zero for unsupported outputs: whitelist documented
   // stock implementations instead of representing unknown congestion/drop as zero.
   const auto baseline=QString::fromUtf8("Первый интервал или сброс счётчика трансляции.");
   std::optional<PairDelta> all;
   if(total>=0)all=networkTotals.step(detail::U64(total),0);else networkTotals.reset();
   if(total>=0&&dropped>=0){
    auto d=networkCounters.step(detail::U64(total),detail::U64(dropped));
    pairValues(s,d,"network_total_delta","network_drop_delta","network_drop_pct",baseline);
   }else{
    networkCounters.reset();
    if(all)value(s,"network_total_delta",double(all->total));
    else missing(s,"network_total_delta",total>=0?baseline:QString::fromUtf8("Выход не сообщает общее число видеокадров."));
    for(auto key:{"network_drop_delta","network_drop_pct"})missing(s,key,QString::fromUtf8("Этот выход не предоставляет подтверждённый счётчик потерь кадров."));
   }
   }
   if(wantBitrate){
   if(knownCongestion(id)){float c=obs_output_get_congestion(stream.get());if(std::isfinite(c)&&c>=0.f&&c<=1.f)value(s,"congestion_pct",100.*c);
    else missing(s,"congestion_pct",QString::fromUtf8("Некорректный счётчик переполнения выхода."));}
   else missing(s,"congestion_pct",QString::fromUtf8("Этот тип выхода не предоставляет подтверждённый счётчик congestion."));
   auto bytes=obs_output_get_total_bytes(stream.get());streamByteSupport|=knownBytes(id)||bytes>0;
   if(streamByteSupport){if(auto b=streamBytes.step(bytes,s.elapsedMs))value(s,"bitrate_kbps",*b);else missing(s,"bitrate_kbps",QString::fromUtf8("Первый интервал или сброс счётчика байтов."));}
   else{streamBytes.reset();missing(s,"bitrate_kbps",QString::fromUtf8("Выход не предоставляет подтверждённый счётчик байтов."));}
   if(auto enc=obs_output_get_video_encoder(stream.get())){
    auto d=obs_encoder_get_settings(enc);
    long long target=d?obs_data_get_int(d,"bitrate"):0;
    if(d)obs_data_release(d);
    if(target>0&&target<=100000000)value(s,"target_kbps",double(target));
    else missing(s,"target_kbps",QString::fromUtf8("Кодировщик не сообщает положительный настроенный bitrate."));
   }else missing(s,"target_kbps",QString::fromUtf8("Видеокодировщик трансляции недоступен."));
   }
  }else{
   networkCounters.reset();networkTotals.reset();streamBytes.reset();streamByteSupport=false;
   const auto why=reconnect?retry:streaming?QString::fromUtf8("Активный выход трансляции недоступен."):inactive;
   if(wantDrops)for(auto key:{"network_total_delta","network_drop_delta","network_drop_pct"})missing(s,key,why);
   if(wantBitrate)for(auto key:{"bitrate_kbps","target_kbps","congestion_pct"})missing(s,key,why);
  }
  if(!wantBitrate)return;
  if(record&&recording&&!paused){
   auto bytes=obs_output_get_total_bytes(record.get());recordByteSupport|=knownBytes(outputId(record.get()))||bytes>0;
   if(recordByteSupport){if(auto b=recordBytes.step(bytes,s.elapsedMs))value(s,"record_bitrate_kbps",*b);else missing(s,"record_bitrate_kbps",QString::fromUtf8("Первый интервал или сброс счётчика записи."));}
   else{recordBytes.reset();missing(s,"record_bitrate_kbps",QString::fromUtf8("Выход записи не предоставляет подтверждённый счётчик байтов."));}
  }else{recordBytes.reset();recordByteSupport=false;missing(s,"record_bitrate_kbps",paused?QString::fromUtf8("Запись на паузе."):QString::fromUtf8("Нет активного выхода записи."));}
 }
 public:
 Collector()=default;
 Collector(const Collector&)=delete;Collector& operator=(const Collector&)=delete;
 ~Collector(){stop();}
 void start(quint32 mask=MetricAll,const QString &micSourceUuid={},bool perDisk=false,bool cpuFrequency=false,bool dedicatedVram=false){
  stop();enabled=mask&MetricAll;advancedDisk=perDisk;advancedCpuFrequency=cpuFrequency;advancedVram=dedicatedVram;meta={};ticks.reset();recentTicks.clear();resetCounters();hadState=hadContext=false;oldStreaming=oldRecording=oldReconnect=oldPaused=oldMinimized=false;oldPower=-1;lastElapsed=-1;
  streamEpoch.store(0);recordEpoch.store(0);videoEpoch.store(0);oldStreamEpoch=oldRecordEpoch=oldVideoEpoch=0;
  if(!enabled&&!advancedDisk&&!advancedCpuFrequency&&!advancedVram){meta["enabled_metrics_mask"]=0;meta["error"]="No metrics enabled";return;}
  if(!obs_initialized()){meta["error"]="OBS is not initialized";return;}
  captureMeta();
  meta["advanced_disk_enabled"]=advancedDisk;meta["advanced_cpu_frequency_enabled"]=advancedCpuFrequency;meta["advanced_vram_enabled"]=advancedVram;
  if(advancedDisk)meta["advanced_disk_method"]="Windows PDH per physical disk number actual read/write Bytes/sec divided by 1000000, not benchmark; missing/removed counters unavailable.";
  if(advancedCpuFrequency)meta["advanced_cpu_frequency_method"]="Windows OS-reported current MHz, average of available logical CPU reports; not base/max or a per-core sensor.";
  if(advancedVram)meta["advanced_vram_method"]="Windows PDH GPU Adapter Memory Dedicated Usage matched to DXGI adapter LUID DedicatedVideoMemory capacity; physical dedicated memory, not shared or process budget; unavailable if mapping/denominator unconfirmed.";
  if(advancedDisk||advancedCpuFrequency)advancedHardware.start(advancedDisk,advancedCpuFrequency);if(advancedVram)vram.start(true);
  if(has(MetricCpu))cpu=suiteCpuStart();
  if(has(MetricAudio))microphone.start(micSourceUuid);
  if(has(MetricCpu|MetricGpu|MetricDisk|MetricRam|MetricSystemNetwork))system.start(has(MetricCpu),has(MetricGpu),has(MetricDisk),has(MetricRam),has(MetricSystemNetwork));
  if(has(MetricFps|MetricBitrate|MetricDrops)){obs_frontend_add_event_callback(frontend,this);eventsRegistered=true;}
  if(has(MetricFps)){obs_add_tick_callback(tick,this);tickRegistered=true;}
  running=true;
 }
 void stop(){
  if(running){
   if((tickRegistered||eventsRegistered)&&obs_initialized()){
    if(tickRegistered)obs_remove_tick_callback(tick,this);
    if(eventsRegistered)obs_frontend_remove_event_callback(frontend,this);
   }
   running=tickRegistered=eventsRegistered=false;
  }
  if(cpu){suiteCpuStop(cpu);cpu=nullptr;}
  microphone.stop();system.stop();advancedHardware.stop();vram.stop();advancedDisk=advancedCpuFrequency=advancedVram=false;resetCounters();recentTicks.clear();ticks.reset();hadState=hadContext=false;
 }
 quint32 metricMask()const{return enabled;}
 QJsonObject metadata()const{return meta;}
 Sample collect(qint64 elapsedMs){
  Sample s;s.elapsedMs=elapsedMs;
  using namespace detail;
  const bool stopped=!running||(!enabled&&!advancedDisk&&!advancedCpuFrequency&&!advancedVram)||!obs_initialized();
  markUnavailableSchema(s,enabled,stopped);
  if(stopped)return s;
  if(lastElapsed>=0&&elapsedMs>lastElapsed)value(s,"sample_interval_ms",double(elapsedMs-lastElapsed));
  else{missing(s,"sample_interval_ms",QString::fromUtf8("Первый интервал или сброс времени."));if(lastElapsed>=0){resetCounters();recentTicks.clear();}}
  lastElapsed=elapsedMs;
  const auto epoch=videoEpoch.load(std::memory_order_relaxed);
  bool resetVideo=epoch!=oldVideoEpoch;oldVideoEpoch=epoch;
  if(resetVideo){recentTicks.clear();if(has(MetricFps))ticks.drain();s.events<<QString::fromUtf8("Профиль или коллекция сцен изменились; базовые счётчики сброшены.");}
  if(has(MetricFps))cadence(s);
  if(has(MetricFps|MetricDrops))collectVideo(s,resetVideo);
  if(has(MetricBitrate|MetricDrops))collectOutputs(s);
  collectContext(s);
  if(has(MetricCpu)){
  if(cpu){double c=suiteCpuQuery(cpu);if(std::isfinite(c)&&c>=0.&&c<=100.)value(s,"obs_cpu_pct",c);else missing(s,"obs_cpu_pct",QString::fromUtf8("OBS не предоставил корректный интервал ЦП."));}
  else missing(s,"obs_cpu_pct",QString::fromUtf8("Счётчик ЦП процесса OBS недоступен."));
  }
  if(has(MetricCpu|MetricGpu|MetricDisk|MetricRam|MetricSystemNetwork))system.sample(s);
  if(advancedDisk||advancedCpuFrequency)advancedHardware.sample(s);if(advancedVram)vram.sample(s);
  if(has(MetricAudio)){
   collectMic(s);
   // Legacy keys stay explicit unavailable only for compatibility with the
   // disabled schema / old readers. Do not query OBS audio configuration,
   // buffer size, buffering mode, drift or loss; these aren't measured.
   for(auto key:{"audio_sample_rate_hz","audio_max_buffer_ms","audio_fixed_buffering","audio_buffer_ms","audio_dropped","audio_sync_ms"})
    missing(s,key,QString::fromUtf8("Устаревший показатель отключён; измеряется только входной пик микрофона OBS."));
  }
  if(has(MetricCpu|MetricGpu)){
   missing(s,"temperature_c",QString::fromUtf8("Нет надёжного публичного датчика температуры в OBS/PDH без дополнительных поставщиков."));
   missing(s,"throttling",QString::fromUtf8("Нет надёжного публичного счётчика аппаратного троттлинга в OBS/PDH."));
  }
  if(has(MetricFps))missing(s,"display_frame_ms",QString::fromUtf8("OBS не измеряет реальные интервалы вывода кадров дисплеем; целевой интервал видео указан отдельно."));
  return s;
 }
};
} // namespace doctor

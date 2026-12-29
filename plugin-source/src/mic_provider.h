#pragma once
#include "mic_math.h"
#include <obs.h>
#include <obs-audio-controls.h>
#include <util/platform.h>
#include <QtCore/QPair>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <memory>
#include <vector>

namespace doctor::detail {
// Exact OBS 33.0.3 frontend mapping: Desktop channels 1-2, Mic/Aux 3-6.
// OBSBasicSettings::SaveAudioSettings in frontend/settings/OBSBasicSettings.cpp;
// stock input source IDs in frontend/OBSApp.cpp and respective plugins.
// Only known audio capture input IDs, never desktop/output/media sources.
struct MicSourceRelease{void operator()(obs_source_t*s)const{if(s)obs_source_release(s);}};
using MicSourceRef=std::unique_ptr<obs_source_t,MicSourceRelease>;
inline bool eligibleMic(obs_source_t*s){
 if(!s||obs_source_removed(s)||obs_source_get_type(s)!=OBS_SOURCE_TYPE_INPUT||!(obs_source_get_output_flags(s)&OBS_SOURCE_AUDIO))return false;
 const char*id=obs_source_get_unversioned_id(s),*uuid=obs_source_get_uuid(s);
 return id&&uuid&&*uuid&&micInputType(id);
}
struct MicCandidates {
 static constexpr std::size_t maxEnumerated=1024,maxEligible=128;
 std::vector<MicSourceRef> sources;
 std::size_t enumerated=0;
 bool overflow=false;
 void add(MicSourceRef s){
  if(!eligibleMic(s.get()))return;
  for(const auto&old:sources)if(old.get()==s.get())return; // aliases of same OBS source not duplicate inputs
  if(sources.size()>=maxEligible){overflow=true;return;}
  sources.push_back(std::move(s));
 }
 void globals(){
  for(uint32_t channel=3;channel<=6;++channel)add(MicSourceRef(obs_get_output_source(channel)));
 }
 void enumerate(){
  obs_enum_sources([](void*opaque,obs_source_t*s){
   auto &self=*static_cast<MicCandidates*>(opaque);
   if(++self.enumerated>maxEnumerated){self.overflow=true;return false;}
   if(eligibleMic(s))self.add(MicSourceRef(obs_source_get_ref(s)));
   return !self.overflow;
  },this);
 }
};
// Local UI helper; must run on the GUI thread after OBS is initialized.
// Names and UUIDs never enter metrics or reports.
inline QVector<QPair<QString,QString>> micSourceChoices(){
 QVector<QPair<QString,QString>> out;
 if(!obs_initialized())return out;
 MicCandidates c;c.globals();c.enumerate();
 for(const auto&s:c.sources){
  const auto *uuid=obs_source_get_uuid(s.get()),*name=obs_source_get_name(s.get());
  if(!uuid||!*uuid)continue;
  const QString key=QString::fromUtf8(uuid);
  bool already=false;
  for(const auto&p:out)if(p.first==key){already=true;break;}
  if(already)continue;
  out.append({key,(name?QString::fromUtf8(name):QString{}).left(128)});
 }
 return out;
}
enum class MicSelectionStatus { Selected, Disabled, NoSource, Ambiguous, ExplicitUnavailable, TooMany, AttachFailed };
struct MicSelection {MicSourceRef source;MicSelectionStatus status=MicSelectionStatus::NoSource;};
inline MicSelection resolveMicSource(const QString &requested){
 if(!obs_initialized())return {};
 if(!requested.isEmpty()){
  MicSourceRef s(obs_get_source_by_uuid(requested.toUtf8().constData()));
  if(!eligibleMic(s.get()))return {{},MicSelectionStatus::ExplicitUnavailable};
  return {std::move(s),MicSelectionStatus::Selected};
 }
 MicCandidates c;c.globals();
 // A unique global Mic/Aux input has priority. Multiple globals require
 // explicit choice; do not silently select the first or the loudest.
 if(c.sources.empty())c.enumerate();
 if(c.overflow)return {{},MicSelectionStatus::TooMany};
 if(c.sources.size()>1)return {{},MicSelectionStatus::Ambiguous};
 if(c.sources.empty())return {};
 return {std::move(c.sources.front()),MicSelectionStatus::Selected};
}
struct MicSnapshot {
 MicSelectionStatus status=MicSelectionStatus::Disabled;
 MicReading reading;
 std::optional<double> lastClipMs;
 std::optional<bool> clipActive;
};
// GUI-thread lifecycle owner. obs_volmeter itself calculates sample peaks;
// only the pre-source-volume input_peak values reach our atomics callback.
class MicMonitor{
 MicPeakMailbox mailbox;
 MicSourceRef source;
 obs_volmeter_t *meter=nullptr;
 bool enabled=false;
 QString requested;
 MicSelectionStatus status=MicSelectionStatus::Disabled;
 std::uint64_t startNs=0;
 static void levels(void*opaque,const float[],const float[],const float input_peak[MAX_AUDIO_CHANNELS]){
  static_assert(MAX_AUDIO_CHANNELS<=micMaxChannels);
  if(input_peak)static_cast<MicPeakMailbox*>(opaque)->push({input_peak,MAX_AUDIO_CHANNELS},os_gettime_ns());
 }
 void detach(){
  if(meter){
   // OBS 33.0.3 volmeter_remove_callback synchronizes through callback_mutex;
   // detach removes the source capture callback under source audio_cb_mutex.
   // Keep source alive until that synchronization completes; afterwards
   // no callback can access the mailbox during reset/destruction.
   obs_volmeter_remove_callback(meter,levels,&mailbox);
   obs_volmeter_detach_source(meter);
   obs_volmeter_destroy(meter);meter=nullptr;
  }
  source.reset();mailbox.clearAttachment();
 }
 void refresh(){
  auto next=resolveMicSource(requested);
  if(next.status!=MicSelectionStatus::Selected){
   if(source||meter)detach();
   status=next.status;return;
  }
  if(meter&&source.get()==next.source.get()&&!obs_source_removed(source.get())){status=MicSelectionStatus::Selected;return;}
  detach();
  source=std::move(next.source);
  meter=obs_volmeter_create(OBS_FADER_LOG);
  if(meter){
   obs_volmeter_set_peak_meter_type(meter,SAMPLE_PEAK_METER); // no true-peak oversampling
   obs_volmeter_add_callback(meter,levels,&mailbox);
   if(obs_volmeter_attach_source(meter,source.get())){status=MicSelectionStatus::Selected;return;}
  }
  detach();status=MicSelectionStatus::AttachFailed;
 }
public:
 MicMonitor()=default;
 MicMonitor(const MicMonitor&)=delete;MicMonitor& operator=(const MicMonitor&)=delete;
 ~MicMonitor(){stop();}
 void start(const QString&uuid){
  stop();enabled=true;requested=uuid;startNs=os_gettime_ns();refresh();
 }
 void stop(){
  detach();enabled=false;requested.clear();mailbox.resetSession();startNs=0;status=MicSelectionStatus::Disabled;
 }
 MicSnapshot sample(){
  if(!enabled)return {};
  refresh(); // GUI thread; revalidate auto ambiguity / source removal / UUID recreation
  const auto reading=mailbox.drain();const auto now=os_gettime_ns();
  MicSnapshot s{status,reading,micLastClipMs(startNs,reading.lastHotNs,now),std::nullopt};
  if(micClipLatched(reading.lastHotNs,now))s.clipActive=true;
  else if(reading.peakDbfs&&status==MicSelectionStatus::Selected)s.clipActive=false;
  // No valid callback in this interval is N/A, not a healthy zero.
  return s;
 }
};
} // namespace doctor::detail

// Actual Collector with a narrow fake OBS public API facade; no OBS is loaded.
// This exercises lifecycle, cadence, stream/record separation, N/A and reset logic.
#include "metrics.h"
#include <QtCore/QCoreApplication>
#include <cassert>
#include <iostream>
struct obs_encoder {long long bitrate=6000;};
struct obs_data {long long bitrate=6000;};
struct obs_output {const char* id="rtmp_output";uint64_t bytes=0;int frames=0,dropped=0;bool reconnect=false;float congestion=.25f;obs_encoder encoder;};
struct obs_weak_output {obs_output_t *output;};
struct obs_source {const char* name="Test scene";const char* uuid="scene";const char* id="scene";obs_source_type type=OBS_SOURCE_TYPE_SCENE;uint32_t flags=0;bool removed=false;int refs=0;};
struct obs_volmeter {obs_source_t *source=nullptr;obs_volmeter_updated_t callback=nullptr;void *param=nullptr;};
static obs_source micA{"Private Mic A","mic-a","wasapi_input_capture",OBS_SOURCE_TYPE_INPUT,OBS_SOURCE_AUDIO},micB{"Private Mic B","mic-b","wasapi_input_capture",OBS_SOURCE_TYPE_INPUT,OBS_SOURCE_AUDIO},desktop{"Desktop","desktop","wasapi_output_capture",OBS_SOURCE_TYPE_INPUT,OBS_SOURCE_AUDIO};
static bool globalA=true,globalB=false,registerA=true,registerB=false;
static obs_volmeter *fakeMeter=nullptr;
static int meterCreated=0,meterDestroyed=0,meterAttached=0,meterDetached=0,callbackAdded=0,callbackRemoved=0;

struct video_output {};
struct os_cpu_usage_info {};
static obs_output stream,record;static obs_source scene;static video_output video;
static os_cpu_usage_info cpu;
static bool streaming=false,recording=false,paused=false,rawActive=false;
static uint32_t renderTotal=0,renderLost=0,encodeTotal=0,encodeLost=0;
static uint64_t fakeNs=1;
static void (*tickCb)(void*,float)=nullptr;static void *tickArg=nullptr;
static obs_frontend_event_cb eventCb=nullptr;static void* eventArg=nullptr;
static int registrations=0,removals=0,cpuQueries=0,weakCreated=0,weakReleased=0;
struct Calls {
 int initialized=0,cpuStart=0,cpuCores=0,videoInfo=0,videoPtr=0,fps=0,frameTime=0,renderCounters=0,encodeCounters=0,
 streamOut=0,recordOut=0,byteCounters=0,dropCounters=0,congestion=0,encoderSettings=0,audio=0,graphics=0,scene=0,window=0,micGlobal=0,micEnum=0,micLookup=0;
};
static Calls calls;

bool obs_initialized(){++calls.initialized;return true;}
const char* obs_get_version_string(){return "33.0.3";}
int os_get_logical_cores(){++calls.cpuCores;return 28;}
int os_get_physical_cores(){++calls.cpuCores;return 16;}
uint64_t os_gettime_ns(){return fakeNs;}
os_cpu_usage_info_t* os_cpu_usage_info_start(){++calls.cpuStart;return &cpu;}
void os_cpu_usage_info_destroy(os_cpu_usage_info_t*){}
double os_cpu_usage_info_query(os_cpu_usage_info_t*){++cpuQueries;return 7.5;}
bool obs_get_video_info(obs_video_info* v){++calls.videoInfo;*v={};v->base_width=1920;v->base_height=1080;v->output_width=1280;v->output_height=720;v->fps_num=60;v->fps_den=1;v->graphics_module="libobs-d3d11";return true;}
video_t* obs_get_video(){++calls.videoPtr;return &video;}
double obs_get_active_fps(){++calls.fps;return 60.;}
uint64_t obs_get_average_frame_time_ns(){++calls.frameTime;return 4000000;}
uint64_t obs_get_frame_interval_ns(){++calls.frameTime;return 16666667;}
uint32_t obs_get_total_frames(){++calls.renderCounters;return renderTotal;}
uint32_t obs_get_lagged_frames(){++calls.renderCounters;return renderLost;}
bool video_output_active(const video_t*){return rawActive;}
uint32_t video_output_get_total_frames(const video_t*){++calls.encodeCounters;return encodeTotal;}
uint32_t video_output_get_skipped_frames(const video_t*){++calls.encodeCounters;return encodeLost;}
void obs_enter_graphics(){++calls.graphics;}
void obs_leave_graphics(){}
const char* gs_get_renderer(){return "Fake GPU";}
const char* gs_get_driver_version(){return "Fake driver";}
void gs_enum_adapters(bool (*cb)(void*,const char*,uint32_t),void *p){cb(p,"Fake GPU",0);}
obs_source_t* obs_frontend_get_current_scene(){++calls.scene;return &scene;}
const char* obs_source_get_name(const obs_source_t*s){return s->name;}
void obs_source_release(obs_source_t*s){if(s&&s!=&scene){assert(s->refs>0);--s->refs;}}
bool obs_source_removed(const obs_source_t*s){return s&&s->removed;}
enum obs_source_type obs_source_get_type(const obs_source_t*s){return s->type;}
uint32_t obs_source_get_output_flags(const obs_source_t*s){return s->flags;}
const char* obs_source_get_unversioned_id(const obs_source_t*s){return s->id;}
const char* obs_source_get_uuid(const obs_source_t*s){return s->uuid;}
obs_source_t* obs_source_get_ref(obs_source_t*s){if(s&&s!=&scene)++s->refs;return s;}
obs_source_t* obs_get_output_source(uint32_t channel){
 ++calls.micGlobal;
 if(channel==3&&globalA)return obs_source_get_ref(&micA);
 if(channel==4&&globalB)return obs_source_get_ref(&micB);
 return nullptr;
}
obs_source_t* obs_get_source_by_uuid(const char*uuid){
 ++calls.micLookup;
 for(auto*s:{&micA,&micB,&desktop})if(std::strcmp(s->uuid,uuid)==0&&!s->removed)return obs_source_get_ref(s);
 return nullptr;
}
void obs_enum_sources(bool (*cb)(void*,obs_source_t*),void*p){
 ++calls.micEnum;
 if(registerA&&!cb(p,&micA))return;
 if(registerB&&!cb(p,&micB))return;
 cb(p,&desktop);
}
obs_volmeter_t* obs_volmeter_create(enum obs_fader_type type){assert(type==OBS_FADER_LOG&&!fakeMeter);++meterCreated;return (fakeMeter=new obs_volmeter);}
void obs_volmeter_set_peak_meter_type(obs_volmeter_t*m,enum obs_peak_meter_type type){assert(m==fakeMeter&&type==SAMPLE_PEAK_METER);}
void obs_volmeter_add_callback(obs_volmeter_t*m,obs_volmeter_updated_t cb,void*p){assert(!m->callback);m->callback=cb;m->param=p;++callbackAdded;}
void obs_volmeter_remove_callback(obs_volmeter_t*m,obs_volmeter_updated_t cb,void*p){assert(m->callback==cb&&m->param==p);m->callback=nullptr;m->param=nullptr;++callbackRemoved;}
bool obs_volmeter_attach_source(obs_volmeter_t*m,obs_source_t*s){assert(m==fakeMeter&&!m->source&&s->refs>0);m->source=s;++meterAttached;return true;}
void obs_volmeter_detach_source(obs_volmeter_t*m){assert(m==fakeMeter);if(m->source){m->source=nullptr;++meterDetached;}}
void obs_volmeter_destroy(obs_volmeter_t*m){assert(m==fakeMeter&&!m->source&&!m->callback);fakeMeter=nullptr;delete m;++meterDestroyed;}
static void fakeMicPeak(float db){
 assert(fakeMeter&&fakeMeter->callback);
 float values[MAX_AUDIO_CHANNELS];
 for(float &v:values)v=-std::numeric_limits<float>::infinity();
 values[0]=db;fakeMeter->callback(fakeMeter->param,values,values,values);
}
obs_output_t* obs_frontend_get_streaming_output(){++calls.streamOut;return &stream;}
obs_output_t* obs_frontend_get_recording_output(){++calls.recordOut;return &record;}
void obs_output_release(obs_output_t*){}
const char* obs_output_get_id(const obs_output_t*o){return o->id;}
uint32_t obs_output_get_flags(const obs_output_t*){return OBS_OUTPUT_VIDEO|OBS_OUTPUT_ENCODED;}
obs_encoder_t* obs_output_get_video_encoder(const obs_output_t*o){return const_cast<obs_encoder_t*>(&o->encoder);}
const char* obs_encoder_get_id(const obs_encoder_t*){return "mock_encoder";}
const char* obs_encoder_get_codec(const obs_encoder_t*){return "h264";}
uint32_t obs_encoder_get_width(const obs_encoder_t*){return 1280;}
uint32_t obs_encoder_get_height(const obs_encoder_t*){return 720;}
obs_data_t* obs_encoder_get_settings(const obs_encoder_t* e){++calls.encoderSettings;return new obs_data{e->bitrate};}
long long obs_data_get_int(obs_data_t*d,const char*){return d->bitrate;}
void obs_data_release(obs_data_t*d){delete d;}
obs_weak_output_t* obs_output_get_weak_output(obs_output_t*o){++weakCreated;return new obs_weak_output{o};}
bool obs_weak_output_references_output(obs_weak_output_t*w,obs_output_t*o){return w&&w->output==o;}
void obs_weak_output_release(obs_weak_output_t*w){++weakReleased;delete w;}
bool obs_frontend_streaming_active(){return streaming;}
bool obs_frontend_recording_active(){return recording;}
bool obs_frontend_recording_paused(){return paused;}
bool obs_frontend_replay_buffer_active(){return false;}
bool obs_frontend_virtualcam_active(){return false;}
bool obs_output_reconnecting(const obs_output_t*o){return o->reconnect;}
uint64_t obs_output_get_total_bytes(const obs_output_t*o){++calls.byteCounters;return o->bytes;}
int obs_output_get_total_frames(const obs_output_t*o){++calls.dropCounters;return o->frames;}
int obs_output_get_frames_dropped(const obs_output_t*o){++calls.dropCounters;return o->dropped;}
float obs_output_get_congestion(obs_output_t*o){++calls.congestion;return o->congestion;}
void* obs_frontend_get_main_window(){++calls.window;return nullptr;}
bool obs_get_audio_info2(obs_audio_info2*a){++calls.audio;*a={};a->samples_per_sec=48000;a->max_buffering_ms=960;return true;}
void obs_add_tick_callback(void (*cb)(void*,float),void *p){assert(!tickCb);tickCb=cb;tickArg=p;++registrations;}
void obs_remove_tick_callback(void (*cb)(void*,float),void *p){assert(cb==tickCb&&p==tickArg);tickCb=nullptr;tickArg=nullptr;++removals;}
void obs_frontend_add_event_callback(obs_frontend_event_cb cb,void *p){eventCb=cb;eventArg=p;}
void obs_frontend_remove_event_callback(obs_frontend_event_cb cb,void *p){assert(cb==eventCb&&p==eventArg);eventCb=nullptr;eventArg=nullptr;}
static void frames(int n){for(int i=0;i<n;++i){fakeNs+=16666667;tickCb(tickArg,.016f);}}
static bool missing(const doctor::Sample&s,const char*k){return s.values.value(k).isNull()&&s.unavailable.contains(k);}
static double read(const doctor::Sample&s,const char*k){assert(s.values.value(k).isDouble());return s.values.value(k).toDouble();}
int main(int argc,char**argv){
 QCoreApplication app(argc,argv);doctor::Collector c;
 auto off=c.collect(0);assert(missing(off,"fps")&&!tickCb&&cpuQueries==0);
 streaming=true;recording=true;record.id="ffmpeg_muxer";c.start();assert(tickCb&&eventCb&&registrations==1);
 assert(c.metadata().value("obs_version").toString()=="33.0.3");
 frames(61);renderTotal=100;renderLost=2;encodeTotal=100;encodeLost=1;stream.frames=100;stream.bytes=100000;stream.dropped=1;record.bytes=50000;
 fakeMicPeak(-12.4f);auto first=c.collect(1000);
 assert(missing(first,"render_total_delta")&&missing(first,"encode_total_delta")&&missing(first,"bitrate_kbps"));
 assert(read(first,"fps")==60.&&missing(first,"audio_sample_rate_hz")&&missing(first,"audio_max_buffer_ms")&&calls.audio==0&&std::abs(read(first,"mic_peak_dbfs")+12.4)<1e-8&&read(first,"mic_clip_active")==0.&&read(first,"mic_clip_events")==0.);
 assert(missing(first,"audio_buffer_ms")&&missing(first,"audio_dropped")&&missing(first,"audio_sync_ms")&&missing(first,"temperature_c")&&missing(first,"display_frame_ms"));
 frames(60);renderTotal+=60;renderLost+=3;encodeTotal+=60;encodeLost+=6;stream.frames+=60;stream.dropped+=12;stream.bytes+=750000;record.bytes+=125000;
 auto second=c.collect(2000);
 assert(read(second,"render_lag_pct")==5.&&read(second,"encode_lag_pct")==10.); // rawActive=false, hardware output still handled
 assert(read(second,"network_total_delta")==60.&&read(second,"network_drop_pct")==20.);
 assert(read(second,"bitrate_kbps")==6000.&&read(second,"record_bitrate_kbps")==1000.&&read(second,"target_kbps")==6000.);
 assert(read(second,"congestion_pct")==25.&&read(second,"reconnecting")==0.);
 assert(read(second,"frame_ms_avg")>16.&&read(second,"frame_ms_max")<17.&&read(second,"fps_1low")>59.&&missing(second,"fps_01low"));
 stream.reconnect=true;frames(60);auto retry=c.collect(3000);assert(read(retry,"reconnecting")==1.&&missing(retry,"bitrate_kbps")&&!retry.events.isEmpty());
 stream.reconnect=false;stream.bytes=10;stream.frames=1;stream.dropped=0;frames(60);
 auto resumed=c.collect(4000);assert(missing(resumed,"bitrate_kbps")&&missing(resumed,"network_drop_pct"));
 // Unsupported third-party output: total frames still available, optional
 // dropped/congestion methods must not fabricate healthy zero values.
 stream.id="third_party";stream.bytes+=100;stream.frames+=60;frames(60);
 auto unknown=c.collect(5000);assert(read(unknown,"network_total_delta")==60.&&missing(unknown,"network_drop_pct")&&missing(unknown,"congestion_pct"));
 streaming=false;eventCb(OBS_FRONTEND_EVENT_STREAMING_STOPPED,eventArg);record.bytes+=125000;frames(60);
 auto recordOnly=c.collect(6000);assert(missing(recordOnly,"bitrate_kbps")&&read(recordOnly,"record_bitrate_kbps")==1000.);
 paused=true;eventCb(OBS_FRONTEND_EVENT_RECORDING_PAUSED,eventArg);frames(60);auto pause=c.collect(7000);assert(missing(pause,"record_bitrate_kbps"));
 // Counter reset and insufficient samples cannot report fake zero percentages.
 renderTotal=1;renderLost=0;frames(60);auto reset=c.collect(8000);assert(missing(reset,"render_lag_pct"));
 c.stop();assert(!tickCb&&!eventCb&&removals==1&&weakCreated==weakReleased);
 int cpuCount=cpuQueries;assert(missing(c.collect(9000),"fps")&&cpuQueries==cpuCount);
 c.start();assert(registrations==2);c.stop();assert(removals==2);
 // V1.1.3: assert actual acquisition calls, not only filtered output.
 using namespace doctor;
 auto isDisabled=[](const Sample &s,const char *key){
  return s.values.value(key).isNull()&&s.unavailable.value(key).toString()==disabledMetricReason();
 };
 auto clearCalls=[&](){calls={};};
 auto schema=second.values.keys();
 // all-off unknown high bits sanitize to zero, no OBS calls at all.
 clearCalls();c.start(0x80000000u);auto allOff=c.collect(1000);
 assert(c.metricMask()==0&&!tickCb&&!eventCb&&calls.micGlobal==0&&calls.micEnum==0&&calls.micLookup==0&&!fakeMeter&&calls.initialized==0&&calls.videoInfo==0&&calls.streamOut==0&&calls.audio==0&&calls.window==0);
 for(const auto &key:schema)assert(allOff.values.value(key).isNull()&&allOff.unavailable.value(key).toString()==disabledMetricReason());
 assert(allOff.events.isEmpty());c.stop();
 auto samplePair=[&](Collector &collector,bool ticksOn){
  if(ticksOn)frames(61);auto a=collector.collect(1000);
  renderTotal+=60;renderLost+=3;encodeTotal+=60;encodeLost+=6;stream.frames+=60;stream.dropped+=12;
  stream.bytes+=750000;record.bytes+=125000;
  if(ticksOn)frames(60);return collector.collect(2000);
 };
 stream.id="rtmp_output";streaming=true;recording=true;paused=false;stream.reconnect=false;
 int beforeCpu=cpuQueries;
 clearCalls();c.start(MetricFps);assert(c.metricMask()==MetricFps&&tickCb&&eventCb);
 assert(calls.cpuStart==0&&calls.graphics==0&&calls.streamOut==0&&calls.recordOut==0&&calls.audio==0&&calls.videoInfo==1);
 clearCalls();auto fpsOnly=samplePair(c,true);
 assert(calls.micGlobal==0&&calls.micEnum==0&&calls.micLookup==0&&!fakeMeter&&calls.videoInfo==2&&calls.fps==2&&calls.frameTime==4&&calls.videoPtr==0&&calls.renderCounters==0&&calls.encodeCounters==0&&calls.streamOut==0&&calls.recordOut==0&&calls.audio==0&&cpuQueries==beforeCpu);
 assert(read(fpsOnly,"fps")==60.&&isDisabled(fpsOnly,"render_lag_pct")&&isDisabled(fpsOnly,"bitrate_kbps")&&isDisabled(fpsOnly,"obs_cpu_pct")&&isDisabled(fpsOnly,"gpu_3d_pct")&&isDisabled(fpsOnly,"audio_sample_rate_hz"));
 c.stop();assert(!tickCb&&!eventCb);
 clearCalls();c.start(MetricBitrate);assert(!tickCb&&eventCb&&calls.cpuStart==0&&calls.graphics==0&&calls.audio==0&&calls.streamOut==1&&calls.recordOut==1);
 clearCalls();auto bitrateOnly=samplePair(c,false);
 assert(calls.videoInfo==0&&calls.videoPtr==0&&calls.fps==0&&calls.renderCounters==0&&calls.encodeCounters==0&&calls.dropCounters==0);
 assert(calls.streamOut==2&&calls.recordOut==2&&calls.byteCounters==4&&calls.congestion==2&&calls.encoderSettings==2&&calls.audio==0&&cpuQueries==beforeCpu);
 assert(read(bitrateOnly,"bitrate_kbps")==6000.&&read(bitrateOnly,"record_bitrate_kbps")==1000.&&isDisabled(bitrateOnly,"network_drop_pct")&&isDisabled(bitrateOnly,"fps")&&isDisabled(bitrateOnly,"tick_samples"));
 c.stop();
 clearCalls();c.start(MetricDrops);assert(!tickCb&&eventCb&&calls.streamOut==1&&calls.recordOut==0&&calls.graphics==0&&calls.cpuStart==0&&calls.audio==0);
 clearCalls();auto dropsOnly=samplePair(c,false);
 assert(calls.videoInfo==2&&calls.videoPtr==2&&calls.fps==0&&calls.frameTime==0&&calls.renderCounters==4&&calls.encodeCounters==4);
 assert(calls.streamOut==2&&calls.recordOut==0&&calls.dropCounters==4&&calls.byteCounters==0&&calls.congestion==0&&calls.encoderSettings==0&&cpuQueries==beforeCpu);
 assert(read(dropsOnly,"render_lag_pct")==5.&&read(dropsOnly,"encode_lag_pct")==10.&&read(dropsOnly,"network_drop_pct")==20.);
 assert(isDisabled(dropsOnly,"bitrate_kbps")&&isDisabled(dropsOnly,"congestion_pct")&&isDisabled(dropsOnly,"reconnecting")&&isDisabled(dropsOnly,"fps"));c.stop();
 clearCalls();c.start(MetricCpu);assert(!tickCb&&!eventCb&&calls.cpuStart==1&&calls.cpuCores==2&&calls.videoInfo==0&&calls.graphics==0&&calls.streamOut==0&&calls.audio==0);
 clearCalls();auto cpuOnly=c.collect(1000);
 assert(cpuQueries==beforeCpu+1&&calls.videoInfo==0&&calls.streamOut==0&&calls.audio==0&&calls.graphics==0);
 assert(read(cpuOnly,"obs_cpu_pct")==7.5&&isDisabled(cpuOnly,"gpu_3d_pct")&&isDisabled(cpuOnly,"fps")&&isDisabled(cpuOnly,"audio_sample_rate_hz"));c.stop();
 beforeCpu=cpuQueries;
 clearCalls();c.start(MetricGpu);assert(!tickCb&&!eventCb&&calls.cpuStart==0&&calls.cpuCores==0&&calls.graphics==1&&calls.streamOut==0&&calls.audio==0);
 clearCalls();auto gpuOnly=c.collect(1000);
 assert(cpuQueries==beforeCpu&&calls.videoInfo==0&&calls.streamOut==0&&calls.graphics==0&&calls.audio==0);
 assert(isDisabled(gpuOnly,"obs_cpu_pct")&&isDisabled(gpuOnly,"system_cpu_pct")&&!isDisabled(gpuOnly,"gpu_3d_pct"));c.stop();
 clearCalls();c.start(MetricAudio);assert(!tickCb&&!eventCb&&calls.cpuStart==0&&calls.cpuCores==0&&calls.videoInfo==0&&calls.graphics==0&&calls.streamOut==0);
 clearCalls();auto audioOnly=c.collect(1000);
 assert(calls.audio==0&&calls.micGlobal==4&&calls.micEnum==0&&calls.videoInfo==0&&calls.streamOut==0&&calls.recordOut==0&&cpuQueries==beforeCpu);
 assert(missing(audioOnly,"audio_sample_rate_hz")&&missing(audioOnly,"mic_peak_dbfs")&&isDisabled(audioOnly,"fps")&&isDisabled(audioOnly,"gpu_encode_pct")&&isDisabled(audioOnly,"bitrate_kbps"));c.stop();
 // Combined selection should not reactivate omitted collectors.
 clearCalls();c.start(MetricFps|MetricAudio);assert(tickCb&&eventCb&&calls.cpuStart==0&&calls.streamOut==0);
 clearCalls();auto combo=samplePair(c,true);
 assert(calls.fps==2&&calls.audio==0&&calls.micGlobal==8&&calls.micEnum==0&&calls.renderCounters==0&&calls.dropCounters==0&&calls.byteCounters==0&&calls.streamOut==0&&cpuQueries==beforeCpu);
 assert(read(combo,"fps")==60.&&missing(combo,"audio_sample_rate_hz")&&isDisabled(combo,"render_lag_pct")&&isDisabled(combo,"bitrate_kbps"));c.stop();
 // V1.2: disk/RAM are separate system-wide categories. Pure unit and
 // validity math is tested on all platforms; no fake PDH readings on Linux.
 using namespace doctor::detail;
 const double nan=std::numeric_limits<double>::quiet_NaN(),inf=std::numeric_limits<double>::infinity();
 assert(diskActiveFromIdle(0.)==100.&&diskActiveFromIdle(100.)==0.&&diskActiveFromIdle(33.)==67.);
 assert(diskActiveFromIdle(100.041832423)==0.&&diskActiveFromIdle(100.5)==0.&&diskActiveFromIdle(-.5)==100.);assert(!diskActiveFromIdle(-.51)&&!diskActiveFromIdle(100.51)&&!diskActiveFromIdle(-1.)&&!diskActiveFromIdle(101.)&&!diskActiveFromIdle(nan)&&!diskActiveFromIdle(inf));
 assert(diskBytesToMBs(2500000.)&&std::abs(*diskBytesToMBs(2500000.)-2.5)<1e-12);
 assert(!diskBytesToMBs(-1.)&&!diskBytesToMBs(inf));
 assert(diskSecondsToMs(.0125)&&std::abs(*diskSecondsToMs(.0125)-12.5)<1e-12&&!diskSecondsToMs(-1.)&&!diskSecondsToMs(inf));
 assert(bytesToGiB(1073741824.)==1.&&!bytesToGiB(-1.)&&commitRatio(500.,1000.)==50.);
 assert(!commitRatio(1.,0.)&&!commitRatio(1001.,1000.)&&!commitRatio(-1.,1000.)&&!commitRatio(nan,1000.));
 const char* diskKeys[]={"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms"};
 const char* ramKeys[]={"ram_load_pct","ram_available_gib","ram_total_gib","ram_commit_total_gib","ram_commit_limit_gib","ram_commit_pct","ram_page_reads_per_sec"};
 // Default all-enabled schema contains the new values; explicit off remains
 // different from a selected counter that is unavailable on this OS.
 for(auto key:diskKeys){assert(second.values.contains(key)&&!isDisabled(second,key)&&isDisabled(allOff,key)&&isDisabled(fpsOnly,key));}
 for(auto key:ramKeys){assert(second.values.contains(key)&&!isDisabled(second,key)&&isDisabled(allOff,key)&&isDisabled(fpsOnly,key));}
 clearCalls();c.start(MetricDisk);assert(c.metricMask()==MetricDisk&&!tickCb&&!eventCb&&calls.cpuStart==0&&calls.cpuCores==0&&calls.videoInfo==0&&calls.graphics==0&&calls.streamOut==0&&calls.audio==0);
 assert(c.metadata().contains("disk_method")&&!c.metadata().contains("ram_method"));
 clearCalls();auto diskOnly=c.collect(1000);
 assert(calls.videoInfo==0&&calls.streamOut==0&&calls.audio==0&&calls.graphics==0&&cpuQueries==beforeCpu);
 for(auto key:diskKeys){assert(diskOnly.values.contains(key)&&!isDisabled(diskOnly,key));
#ifndef _WIN32
  assert(diskOnly.values.value(key).isNull()&&diskOnly.unavailable.contains(key));
#endif
 }
 for(auto key:ramKeys)assert(isDisabled(diskOnly,key));
 assert(isDisabled(diskOnly,"obs_cpu_pct")&&isDisabled(diskOnly,"gpu_3d_pct")&&isDisabled(diskOnly,"fps"));c.stop();
 clearCalls();c.start(MetricRam);assert(c.metricMask()==MetricRam&&!tickCb&&!eventCb&&calls.cpuStart==0&&calls.cpuCores==0&&calls.videoInfo==0&&calls.graphics==0&&calls.streamOut==0&&calls.audio==0);
 assert(c.metadata().contains("ram_method")&&!c.metadata().contains("disk_method"));
 clearCalls();auto ramOnly=c.collect(1000);
 assert(calls.videoInfo==0&&calls.streamOut==0&&calls.audio==0&&calls.graphics==0&&cpuQueries==beforeCpu);
 for(auto key:ramKeys){assert(ramOnly.values.contains(key)&&!isDisabled(ramOnly,key));
#ifndef _WIN32
  assert(ramOnly.values.value(key).isNull()&&ramOnly.unavailable.contains(key));
#endif
 }
 for(auto key:diskKeys)assert(isDisabled(ramOnly,key));
 assert(isDisabled(ramOnly,"obs_cpu_pct")&&isDisabled(ramOnly,"gpu_3d_pct")&&isDisabled(ramOnly,"fps"));c.stop();
 clearCalls();c.start(MetricDisk|MetricRam);assert(!tickCb&&!eventCb&&calls.cpuStart==0&&calls.videoInfo==0&&calls.streamOut==0&&calls.graphics==0&&calls.audio==0);
 clearCalls();auto diskRam=c.collect(1000);
 for(auto key:diskKeys)assert(!isDisabled(diskRam,key));for(auto key:ramKeys)assert(!isDisabled(diskRam,key));
 assert(isDisabled(diskRam,"fps")&&isDisabled(diskRam,"obs_cpu_pct")&&calls.videoInfo==0&&calls.streamOut==0&&calls.audio==0&&cpuQueries==beforeCpu);c.stop();
 // Independent microphone lifecycle tests using only the mocked API.
 globalA=true;globalB=false;registerA=true;registerB=true;micA.removed=false;micB.removed=false;
 clearCalls();c.start(MetricAudio);
 assert(fakeMeter&&fakeMeter->source==&micA&&calls.micEnum==0); // unique global takes precedence
 fakeNs+=1000000000;fakeMicPeak(-0.1f);auto hot=c.collect(1000);
 assert(read(hot,"mic_clip_active")==1.&&read(hot,"mic_clip_events")==1.&&read(hot,"mic_last_clip_ms")>=999.);
 fakeNs+=1000000000;fakeMicPeak(0.0f);auto still=c.collect(2000);assert(read(still,"mic_clip_events")==1.);
 fakeNs+=4000000000ULL;fakeMicPeak(-8.f);auto cleared=c.collect(6000);assert(read(cleared,"mic_clip_active")==0.&&read(cleared,"mic_clip_events")==1.);
 globalB=true;auto ambiguous=c.collect(7000);assert(!fakeMeter&&missing(ambiguous,"mic_peak_dbfs"));
 assert(ambiguous.unavailable.value("mic_peak_dbfs").toString().contains(QString::fromUtf8("несколько")));
 const auto choices=doctor::detail::micSourceChoices();assert(choices.size()==2); // no desktop input
 c.stop();c.start(MetricAudio,QStringLiteral("mic-b"));assert(fakeMeter&&fakeMeter->source==&micB);
 fakeMicPeak(-11.f);assert(read(c.collect(1000),"mic_peak_dbfs")==-11.);
 micB.removed=true;auto removed=c.collect(2000);assert(!fakeMeter&&missing(removed,"mic_peak_dbfs"));c.stop();
 micB.removed=false;globalA=globalB=false;registerA=true;registerB=false;
 c.start(MetricAudio);assert(fakeMeter&&fakeMeter->source==&micA); // unique registered input fallback
 registerB=true;assert(missing(c.collect(1000),"mic_peak_dbfs")&&!fakeMeter);c.stop();
 c.start(MetricAudio,QStringLiteral("desktop"));assert(!fakeMeter&&missing(c.collect(1000),"mic_peak_dbfs"));c.stop();
 assert(micA.refs==0&&micB.refs==0&&desktop.refs==0&&meterCreated==meterDestroyed&&meterAttached==meterDetached&&callbackAdded==callbackRemoved);
 assert(!tickCb&&!eventCb&&registrations==removals&&weakCreated==weakReleased);
 std::cout<<"PASS actual Collector with mocked public OBS API: start/stop lifecycle, FPS cadence and low-sample N/A, counters, hardware encoder gate, stream/record bitrate separation, reconnect/reset, optional output N/A, real mic API lifecycle (mocked), no obsolete audio-buffer query, no polling stopped. V1.2 mask acquisition calls all-off/eight individual/combined selections verified; disabled schema explicit; disk/RAM conversion bounds and units verified. No real OBS/Windows PDH.\n";
}

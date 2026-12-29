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
#include "system.h"
#include "alerts.h"
QStringList ids=QString("state time rate stats fps network render encoder mic game cpu system gpu encode vram ram rec duration size free remaining clock file error summary alerts").split(' ');
constexpr int privateStart=21;
bool enabled(J j,int i,bool dock){
 return (dock||i<privateStart)&&j.value(ids[i]).toBool(i<5||(dock&&(i<16||i==21||i>=23)));
}
QString duration(qint64 s){
 return QString("%1:%2:%3").arg(s/3600,2,10,QChar('0')).arg(s/60%60,2,10,QChar('0')).arg(s%60,2,10,QChar('0'));
}
QString num(double n,QString unit="",int digits=1){return n<0||!std::isfinite(n)?na():QString::number(n,'f',digits)+unit;}
struct Cell{
 QString text,previous;double value=-1,max=100,right=-1;int severity=0;
 QList<double> history;
 void set(QString t,double v=-1,double top=100,int warn=0){
  previous=text;text=t;value=v;max=top;severity=warn;history.append(v);
  if(history.size()>300)history.removeFirst();
 }
};
struct Metrics {
 Cell cells[26];Meter audio[2];SystemStats sys;
 os_cpu_usage_info_t *cpu=suiteCpuStart();
 ~Metrics(){if(cpu)suiteCpuStop(cpu);}
 bool live=false,record=false,paused=false;
 QElapsedTimer timer;
 qint64 last=0,start=0,elapsed=0,recTime=0;
 uint64_t bytes=0;
 double low=-1,high=-1,sum=0;
 int samples=0,drops=-1;
 QString begin,end,summary,scene,path;
 void clear(){for(auto&c:cells)c.history.clear();}
 void poll(bool track){
  if(!timer.isValid())timer.start();
  auto now=timer.elapsed(),dt=now-last;last=now;
  auto s=obs_frontend_get_current_scene();scene=s?obs_source_get_name(s):"";obs_source_release(s);
  auto o=obs_frontend_get_streaming_output(),r=(track||(enabled(cfg,22,true)&&!cfg["privacy"].toBool(true)))?obs_frontend_get_recording_output():nullptr;
  bool on=obs_frontend_streaming_active(),rec=obs_frontend_recording_active();
  bool reconnect=o&&obs_output_reconnecting(o);
  QString err=o?obs_output_get_last_error(o):nullptr,re=r?obs_output_get_last_error(r):nullptr;
  QString stamp=QTime::currentTime().toString(cfg["ampm"].toBool()?"hh:mm:ss AP":"HH:mm:ss");
  auto b=o?obs_output_get_total_bytes(o):0;
  if(on&&!live){start=now;begin=stamp;end.clear();samples=0;sum=0;low=high=-1;drops=-1;clear();}
  if(live&&!on){
   end=stamp;summary=duration(elapsed)+" · "+num(samples?sum/samples:-1," kb/s")+" · "+cells[5].text;
   if(track&& !path.isEmpty())summary+=" · "+cells[18].text;
  }
  if(on)elapsed=(now-start)/1000;
  double rate=on&&live&&o&&dt>0&&b>=bytes&&!reconnect?(b-bytes)*8./dt:-1;
  bytes=b;live=on;
  if(rate>=0){sum+=rate;samples++;low=low<0?rate:std::min(low,rate);high=std::max(high,rate);}
  int target=0;
  if(auto e=o?obs_output_get_video_encoder(o):nullptr){
   auto d=obs_encoder_get_settings(e);target=int(obs_data_get_int(d,"bitrate"));obs_data_release(d);
  }
  QString state=reconnect?"RECONNECTING":on?"LIVE":err.isEmpty()?"OFFLINE":"ERROR";
  bool bad=reconnect||state=="ERROR";
  cells[0].set(state,-1,1,bad?2:0);alert("Connection",bad);
  cells[1].set(begin.isEmpty()?na():duration(elapsed));
  int floor=cfg["floor"].toInt(3000);
  int severity=rate>=0&&rate<floor?(rate<floor*.7?2:1):0;
  cells[2].set(num(rate,"",0)+" / "+num(target>0?target:-1," kb/s",0),rate,std::max({1.,high,double(target)}),severity);
  alert("Low bitrate",severity);
  cells[3].set(num(low,"",0)+" · "+num(samples?sum/samples:-1,"",0)+" · "+num(high,"",0));
  auto fps=suiteFps();cells[4].set(num(fps),fps,std::max(60.,fps));
  auto frames=[&](int i,int64_t n,int64_t all){
   double pct=n>=0&&all>0?100.*n/all:-1;
   cells[i].set((n>=0?QString::number(n):na())+"   "+num(pct,"%",2),pct,std::max(1.,pct),pct>=cfg["loss"].toDouble(1)?2:0);
  };
  int n=o&&on?obs_output_get_frames_dropped(o):-1;
  alert("Network drops",drops>=0&&n-drops>=cfg["jump"].toInt(5));drops=n;
  frames(5,n,on&&o?obs_output_get_total_frames(o):0); alert("Network %",cells[5].severity);
  frames(6,obs_get_lagged_frames(),obs_get_total_frames());
  alert("Render %",cells[6].severity);auto v=obs_get_video();
  frames(7,v?int64_t(video_output_get_skipped_frames(v)):-1,v?video_output_get_total_frames(v):0);
  alert("Encoder %",cells[7].severity);for(int i=0;i<2;i++){
   double a=-1,z=-1;bool clip=false;
   auto t=audio[i].read(cfg[i?"desktop":"microphone"].toString(),a,z,clip);
   cells[i+8].set(t,a,60,clip?2:0);cells[i+8].right=z;alert(i?"Desktop CLIP":"Mic CLIP",clip);
  }
  double loads[]={cpu?suiteCpuQuery(cpu):-1,-1,-1,-1},mem=-1;
  sys.poll(loads[1],loads[2],loads[3],mem);
  for(int i=0;i<4;i++){
   double x=loads[i],limit=cfg["load"].toDouble(90);
   cells[10+i].set(num(x,"%"),x,100,x>=limit?2:x>=limit*.85?1:0);
   alert(ids[10+i]+" high",x>=limit);
  }
  cells[14].set(num(mem," MiB"),mem,std::max(mem,1024.));
  double ram=os_get_proc_resident_size()/1048576.;
  cells[15].set(num(ram>0?ram:-1," MiB"),ram,std::max(1024.,ram));
  if(rec&&!record)recTime=0;
  if(rec&&record&&!paused)recTime+=std::max<qint64>(0,dt);
  paused=rec&&obs_frontend_recording_paused();record=rec;
  cells[16].set(paused?"PAUSE":rec?"REC":"STOP");
  cells[17].set(rec?duration(recTime/1000):duration(0));
  // OBS 33 updates lastRecordingPath when creating a local recording filename,
  // including split recording. A remote FFmpeg URL is not a local file.
  const bool showPrivatePath=enabled(cfg,22,true)&&!cfg["privacy"].toBool(true);
  QString currentLocalFile;
  if((track||showPrivatePath)&&rec&&r){
   auto settings=obs_output_get_settings(r);
   QString target=QString::fromUtf8(obs_data_get_string(settings,"path"));
   if(target.isEmpty())target=QString::fromUtf8(obs_data_get_string(settings,"url"));
   obs_data_release(settings);
   if(!target.isEmpty()&&QFileInfo(target).isAbsolute()&&!target.contains("://")){
    char* last=obs_frontend_get_last_recording();
    QString candidate=QString::fromUtf8(last);bfree(last);
    // For split recordings, use latest path only in the same output directory.
    QFileInfo t(target),c(candidate);
    currentLocalFile=!candidate.isEmpty()&&c.isAbsolute()&&c.absolutePath()==t.absolutePath()?candidate:target;
   }
  }
  path=currentLocalFile;
  if(!rec&&showPrivatePath){
   char* last=obs_frontend_get_last_recording();path=QString::fromUtf8(last);bfree(last);
  }
  QFileInfo fi(currentLocalFile);
  qint64 size=!currentLocalFile.isEmpty()&&fi.isFile()?fi.size():-1;
  double space=-1;
  if(track){
   QString directory;
   if(!currentLocalFile.isEmpty())directory=fi.absolutePath();
   else if(!rec){
    char *configured=obs_frontend_get_current_record_output_path();directory=QString::fromUtf8(configured);bfree(configured);
   }
   if(!directory.isEmpty()&&!directory.contains("://")&&QFileInfo(directory).isDir()){
    QStorageInfo disk(directory);if(disk.isValid()&&disk.isReady())space=disk.bytesAvailable()/1073741824.;
   }
  }
  // The scene-safe File cell contains basename and size, NEVER an absolute path.
  // Do not display a stale filename while stopped.
  QString fileLabel=na();
  if(rec&&!currentLocalFile.isEmpty()){
   fileLabel=fi.fileName();
   if(size>=0)fileLabel+=" · "+num(size/1048576.," MiB");
  }
  cells[18].set(fileLabel);
  bool scarce=space>=0&&space<cfg["disk"].toInt(10);
  cells[19].set(num(space," GiB"),space,100,scarce?2:0);
  cells[20].set(rec&&size>0&&recTime>0&&space>=0?duration(space*1073741824.*recTime/1000/size):na());
  alert("Disk",rec&&scarce);alert("REC error",!re.isEmpty());
  cells[21].set(begin.isEmpty()?na():begin+" – "+end);
  cells[22].set(path.isEmpty()?na():path);
  cells[23].set(err.isEmpty()&&re.isEmpty()?na():err+" "+re);
  cells[24].set(summary.isEmpty()?na():summary);
  cells[25].set(active.isEmpty()?"OK":active.values().join(", "),-1,1,active.isEmpty()?0:2);
  obs_output_release(o);obs_output_release(r);
 }
};
Metrics *dataHud;





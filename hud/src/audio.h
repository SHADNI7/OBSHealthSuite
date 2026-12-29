struct Meter {
 obs_volmeter_t *meter=obs_volmeter_create(OBS_FADER_LOG);
 obs_weak_source_t *weak=nullptr;
 QMutex mutex;
 float left=-INFINITY,right=-INFINITY,rms=-INFINITY,held=-INFINITY;
 int hold=0;
 bool fresh=false;
 // Audio thread only aggregates samples. No Qt widgets or source lookups here.
 static void tick(void*p,const float*m,const float*v,const float*){
  auto &a=*static_cast<Meter*>(p);
  QMutexLocker lock(&a.mutex);
  a.left=std::max(a.left,v[0]); a.right=std::max(a.right,v[1]);
  a.rms=m[0]; a.fresh=true;
 }
 Meter(){obs_volmeter_add_callback(meter,tick,this);}
 ~Meter(){obs_volmeter_remove_callback(meter,tick,this);obs_volmeter_destroy(meter);obs_weak_source_release(weak);}
 QString read(QString id,double& level,double& second,bool& clip){
  auto s=id.isEmpty()?nullptr:obs_get_source_by_name(id.toUtf8());
  if((weak&&!s)||(s&&(!weak||!obs_weak_source_references_source(weak,s)))){
   obs_volmeter_detach_source(meter);obs_weak_source_release(weak);weak=nullptr;
   {QMutexLocker lock(&mutex);fresh=false;left=right=held=-INFINITY;}
   if(s&&obs_volmeter_attach_source(meter,s))weak=obs_source_get_weak_source(s);
  }
  bool mute=s&&obs_source_muted(s);
  obs_source_release(s);
  if(!weak)return id.isEmpty()?L("Не выбран","Unassigned"):L("Не найден","Missing");
  int channels=obs_volmeter_get_nr_channels(meter);
  QMutexLocker lock(&mutex);
  float peak=channels>1?std::max(left,right):left;
  if(peak>=held||--hold<=0){held=peak;hold=3;}
  auto db=[](float x){return std::isfinite(x)?QString::number(x,'f',1):QString("−∞");};
  QString out=na();
  if(fresh&&!mute){
   level=std::max(0.,60.+left);second=channels>1?std::max(0.,60.+right):-1;
   clip=peak>=0;
   out=(clip?"CLIP ":"")+db(held)+" dBFS   RMS L "+db(rms);
  }
  fresh=false;left=right=-INFINITY;
  return mute?"🔇 MUTE":out;
 }
};

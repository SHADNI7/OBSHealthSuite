#pragma once
#include "model.h"
#include <QtCore/QMap>
namespace doctor {
// Local presentation-only attention. No additional OBS polling, notifications,
// public overlays, output changes or auto-fixes. Evaluate the latest actual
// sample on the chosen cadence. Persisting a threshold does not alter capture.
class AttentionEngine {
 AttentionState state_;
 QMap<QString,qint64> lastAlert_;
 qint64 lastEval_=-1;
 int lastInterval_=0,lastFps_=0,lastCooldown_=0;double lastDrop_=0.;
 bool configured_=false;
 public:
 void clear(){state_={};lastAlert_.clear();lastEval_=-1;configured_=false;}
 AttentionState state()const{return state_;}
 AttentionState evaluate(const Sample &sample,const Settings &raw,quint32 measuredMask){
  const auto settings=normalize(raw);if(!settings.attentionEnabled){clear();return state_;}
  const auto at=sample.elapsedMs;if(at<0){clear();return state_;}
  const bool changed=!configured_||lastInterval_!=settings.attentionIntervalSeconds||lastFps_!=settings.attentionFpsPercent||lastDrop_!=settings.attentionDropPct||lastCooldown_!=settings.attentionCooldownSeconds;
  if(changed||lastEval_>=0&&at<lastEval_){clear();configured_=true;lastInterval_=settings.attentionIntervalSeconds;lastFps_=settings.attentionFpsPercent;lastDrop_=settings.attentionDropPct;lastCooldown_=settings.attentionCooldownSeconds;}
  const qint64 cadence=qint64(settings.attentionIntervalSeconds)*1000;
  if(lastEval_>=0&&at-lastEval_<cadence)return state_;
  if(lastEval_>=0&&at-lastEval_>std::max<qint64>(5000,cadence*3))state_={};
  lastEval_=at;QStringList keys,announced;const auto previous=state_.keys;
  auto add=[&](const QString &key,const QString &label){keys<<key;const auto prev=lastAlert_.value(key,-1);if(!previous.contains(key)&&(prev<0||at-prev>=qint64(settings.attentionCooldownSeconds)*1000)){lastAlert_[key]=at;announced<<label;}};
  if(metricEnabled(measuredMask,MetricFps)){
   const auto fps=metric(sample,"fps"),frame=metric(sample,"target_frame_ms");
   if(fps&&frame&&*fps>0.&&*frame>0.&&std::isfinite(1000. / *frame)&&*fps<(1000. / *frame)*(double(settings.attentionFpsPercent)/100.))
    add("fps",QString::fromUtf8("FPS ниже выбранного порога"));
  }
  if(metricEnabled(measuredMask,MetricDrops)){
   const std::pair<const char*,const char*> stages[]={{"render_lag_pct","Пропуски рендера"},{"encode_lag_pct","Пропуски кодирования"},{"network_drop_pct","Потери сети"}};
   for(const auto &[key,label]:stages)if(auto v=metric(sample,key);v&&*v>=settings.attentionDropPct&&*v<=100.)add(QString::fromLatin1(key),QString::fromUtf8(label));
  }
  QString message;
  if(!announced.isEmpty())message=announced.join(QStringLiteral(" · "));
  else if(keys==previous)message=state_.message; // unchanged indication, not repeated notification
  state_={keys,message,at};return state_;
 }
};
}

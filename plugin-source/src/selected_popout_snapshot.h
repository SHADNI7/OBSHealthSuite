#pragma once
#include "model.h"
#include "expanded_metric_keys.h"

namespace doctor::ui_detail {
struct SelectedPopoutSnapshot {
 quint64 mask=0;
 QVector<int> order;
 bool empty()const noexcept{return order.isEmpty();}
 // A selected snapshot is immutable data; the caller copies these fields
 // into its independent popout selection only when the explicit action runs.
 QStringList keys()const{
  QStringList result;result.reserve(order.size());
  for(const int n:order)if(n>=0&&n<int(favoriteSpecs.size()))result.append(QString::fromLatin1(favoriteSpecs[size_t(n)].key));
  return result;
 }
};
inline SelectedPopoutSnapshot selectedPopoutSnapshot(const Settings &settings,quint32 visibleMask,const QString &bitratePrimary){
 SelectedPopoutSnapshot result;visibleMask&=MetricAll;
 auto append=[&](int n){
  if(n<0||n>=int(favoriteSpecs.size()))return;
  const auto bit=favoriteBit(size_t(n));
  if((result.mask&bit)||!(visibleMask&favoriteSpecs[size_t(n)].group))return;
  result.mask|=bit;result.order.append(n);
 };
 if(settings.compact){
  for(const int n:orderedSelectedIndices(settings.compactMetrics&FavoriteAll,settings.compactOrder))append(n);
 }else{
  for(const int group:orderedSelectedGroups(visibleMask,settings.expandedOrder)){
   const auto key=expandedMetricKeys(group,bitratePrimary).primary;
   // The supplied bitrate key is the real main-card choice (stream or
   // recording). Match by exact stable key *and* acquisition group: no
   // substitute, secondary metric, N/A/value filtering, or extra collection.
   for(int n=0;n<int(favoriteSpecs.size());++n){
    const auto &spec=favoriteSpecs[size_t(n)];
    if(spec.group==(quint32(1)<<group)&&key==QLatin1String(spec.key)){append(n);break;}
   }
  }
 }
 return result;
}
}

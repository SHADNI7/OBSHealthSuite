#pragma once
#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonValue>
#include <QtCore/QMap>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtCore/QElapsedTimer>
#include <cmath>
#include <limits>
#include <algorithm>
#include <optional>
#include <array>

namespace doctor {
inline constexpr const char *pluginVersion="1.4.8";
inline constexpr int schemaVersion=1;
inline constexpr int rawLimit=10800; // formal: max 3h at 1 Hz; summaries retain the whole run.
inline constexpr int formalSampleIntervalMs=1000,liveSampleIntervalMs=1000,historyWindowMs=120000,liveRawLimit=180; // time-bounded, hard safety cap
inline constexpr qint64 liveFindingWindowMs=25000;
inline constexpr quint32 MetricFps=1u<<0,MetricBitrate=1u<<1,MetricDrops=1u<<2,MetricCpu=1u<<3,MetricGpu=1u<<4,MetricAudio=1u<<5,MetricDisk=1u<<6,MetricRam=1u<<7,MetricSystemNetwork=1u<<8,MetricAll=0x1ffu;
inline bool metricEnabled(quint32 mask,quint32 bit){return (mask&bit)!=0;}
inline int selectedMetricCount(quint32 mask){int count=0;for(quint32 bit=1;bit<=MetricSystemNetwork;bit<<=1)if(metricEnabled(mask,bit))++count;return count;}
inline QString disabledMetricReason(){return QString::fromUtf8("Показатель отключён в настройках.");}
// Stable favorite bits, independent from acquisition groups. Append only.
struct FavoriteSpec {const char *key,*name;quint32 group;};
inline constexpr std::array<FavoriteSpec,40> favoriteSpecs={{
 {"fps","FPS OBS",MetricFps},{"frame_ms_avg","Кадр, среднее",MetricFps},{"fps_1low","FPS 1% low",MetricFps},
 {"bitrate_kbps","Битрейт эфира",MetricBitrate},{"record_bitrate_kbps","Битрейт записи",MetricBitrate},{"congestion_pct","Перегрузка сети",MetricBitrate},
 {"render_lag_pct","Пропуски рендера",MetricDrops},{"encode_lag_pct","Пропуски кодирования",MetricDrops},{"network_drop_pct","Потери сети",MetricDrops},
 {"obs_cpu_pct","ЦП OBS",MetricCpu},{"system_cpu_pct","ЦП",MetricCpu},{"gpu_3d_pct","ГП 3D OBS",MetricGpu},{"gpu_encode_pct","ГП кодирование",MetricGpu},
 {"mic_peak_dbfs","Пик микрофона",MetricAudio},{"mic_clip_events","Перегрузы микрофона",MetricAudio},
 {"disk_active_pct","Диск: загрузка",MetricDisk},{"disk_read_mbps","Диск: чтение",MetricDisk},{"disk_write_mbps","Диск: запись",MetricDisk},
 {"disk_queue_depth","Диск: очередь",MetricDisk},{"disk_latency_ms","Диск: задержка",MetricDisk},
 {"ram_load_pct","ОЗУ: занято",MetricRam},{"ram_available_gib","ОЗУ: доступно",MetricRam},{"ram_commit_pct","Память: доля лимита",MetricRam},
 {"system_gpu_pct","ГП",MetricGpu},
 {"fps_01low","FPS 0,1% low",MetricFps},{"system_net_down_mbps","Сеть: приём",MetricSystemNetwork},{"system_net_up_mbps","Сеть: отправка",MetricSystemNetwork},
 {"mic_clip_active","Перегруз микрофона",MetricAudio},
 {"render_frames_observed","Рендер: всего за сеанс",MetricDrops},{"render_frames_passed","Рендер: прошло за сеанс",MetricDrops},{"render_frames_missed","Рендер: пропущено за сеанс",MetricDrops},{"render_lag_observed_pct","Рендер: % пропусков за сеанс",MetricDrops},
 {"encode_frames_observed","Кодирование: всего за сеанс",MetricDrops},{"encode_frames_passed","Кодирование: прошло за сеанс",MetricDrops},{"encode_frames_skipped","Кодирование: пропущено за сеанс",MetricDrops},{"encode_lag_observed_pct","Кодирование: % пропусков за сеанс",MetricDrops},
 {"network_frames_observed","Сеть: всего за сеанс",MetricDrops},{"network_frames_passed","Сеть: прошло за сеанс",MetricDrops},{"network_frames_dropped","Сеть: потеряно за сеанс",MetricDrops},{"network_drop_observed_pct","Сеть: % потерь за сеанс",MetricDrops}
}};
inline constexpr quint64 FavoriteAll=(quint64(1)<<favoriteSpecs.size())-1;
inline constexpr std::array<size_t,9> CompactBaseIndices={0,3,6,10,23,13,15,20,25};
inline constexpr quint64 CompactDefault=(quint64(1)<<0)|(quint64(1)<<3)|(quint64(1)<<6)|(quint64(1)<<10)|(quint64(1)<<23)|(quint64(1)<<13)|(quint64(1)<<15)|(quint64(1)<<20)|(quint64(1)<<25);
inline constexpr quint64 FavoriteDefault=(quint64(1)<<0)|(quint64(1)<<10)|(quint64(1)<<23)|(quint64(1)<<15)|(quint64(1)<<20);
inline constexpr quint64 OverviewDefault=FavoriteDefault;
inline constexpr quint64 favoriteBit(size_t index){return quint64(1)<<index;}
// Ordering is independent of visibility/acquisition. Stable spec indices
// are retained even when unchecked; future appended indices are added safely.
inline QVector<int> defaultMetricOrder(bool grouped=false){
 QVector<int> result;result.reserve(int(favoriteSpecs.size()));
 if(grouped){for(quint32 bit=1;bit<=MetricSystemNetwork;bit<<=1)for(int n=0;n<int(favoriteSpecs.size());++n)if(favoriteSpecs[size_t(n)].group==bit)result.append(n);}
 else for(int n=0;n<int(favoriteSpecs.size());++n)result.append(n);
 return result;
}
inline QVector<int> defaultDisplayOrder(){return defaultMetricOrder(true);}
inline QVector<int> defaultFavoritesOrder(){return defaultMetricOrder(false);}
inline QVector<int> normalizeMetricOrder(const QVector<int> &order,bool grouped=false){
 QVector<int> result;result.reserve(int(favoriteSpecs.size()));quint64 seen=0;
 auto append=[&](int n){if(n<0||n>=int(favoriteSpecs.size()))return;const auto bit=favoriteBit(size_t(n));if(seen&bit)return;seen|=bit;result.append(n);};
 for(int n:order){append(n);if(seen==FavoriteAll)break;}
 for(int n:defaultMetricOrder(grouped))append(n);
 return result;
}
inline QVector<int> orderedSelectedIndices(quint64 mask,const QVector<int> &order){
 QVector<int> result;for(int n:normalizeMetricOrder(order))if(mask&favoriteBit(size_t(n)))result.append(n);return result;
}
inline QJsonArray metricOrderJson(const QVector<int> &order){
 QJsonArray a;for(int n:order)a.append(n);return a;
}
inline QVector<int> metricOrderFromJson(QJsonValue v,bool grouped=false){
 if(v.isString()){
  const auto str=v.toString();if(str.size()>4096)return defaultMetricOrder(grouped);
  auto doc=QJsonDocument::fromJson(str.toUtf8());v=doc.isArray()?QJsonValue(doc.array()):QJsonValue();
 }
 QVector<int> order;
 if(v.isArray()){
  const auto a=v.toArray();const auto limit=std::min<qsizetype>(a.size(),qsizetype(favoriteSpecs.size()*4));
  for(qsizetype i=0;i<limit;++i){auto item=a.at(i);if(!item.isDouble())continue;const double n=item.toDouble(-1);if(std::isfinite(n)&&n>=0&&n<double(favoriteSpecs.size())&&std::floor(n)==n)order.append(int(n));}
 }
 return normalizeMetricOrder(order,grouped);
}
// Expanded mode orders groups, not individual metrics. Stable indices match
// the acquisition bits, independent from the three individual display orders.
inline constexpr int MetricGroupCount=9;
inline QVector<int> defaultGroupOrder(){
 QVector<int> result;result.reserve(MetricGroupCount);
 for(int n=0;n<MetricGroupCount;++n)result.append(n);
 return result;
}
inline QVector<int> normalizeGroupOrder(const QVector<int> &order){
 QVector<int> result;result.reserve(MetricGroupCount);quint32 seen=0;
 auto append=[&](int n){if(n<0||n>=MetricGroupCount)return;const quint32 bit=1u<<n;if(seen&bit)return;seen|=bit;result.append(n);};
 for(int n:order){append(n);if(seen==MetricAll)break;}
 for(int n=0;n<MetricGroupCount;++n)append(n);
 return result;
}
inline QVector<int> orderedSelectedGroups(quint32 acquisitionMask,const QVector<int> &order){
 QVector<int> result;for(int n:normalizeGroupOrder(order))if(acquisitionMask&(1u<<n))result.append(n);return result;
}
inline QVector<int> groupOrderFromJson(QJsonValue v){
 if(v.isString()){
  const auto str=v.toString();if(str.size()>4096)return defaultGroupOrder();
  auto doc=QJsonDocument::fromJson(str.toUtf8());v=doc.isArray()?QJsonValue(doc.array()):QJsonValue();
 }
 QVector<int> order;
 if(v.isArray()){
  const auto a=v.toArray();const auto limit=std::min<qsizetype>(a.size(),MetricGroupCount*4);
  for(qsizetype i=0;i<limit;++i){auto item=a.at(i);if(!item.isDouble())continue;const double n=item.toDouble(-1);if(std::isfinite(n)&&n>=0&&n<MetricGroupCount&&std::floor(n)==n)order.append(int(n));}
 }
 return normalizeGroupOrder(order);
}
struct Settings {
 int minutes=10; // 0 = manual stop
 QString mode="obs"; // observational only
 bool compact=true;
 bool live=false; // persistent preference; Session stores actual run mode.
 QString theme="cyan",fontFamily="";
 int fontPointSize=10;
 quint32 enabledMetrics=MetricAll;
 bool controlsCollapsed=false; // presentation only, expanded for older profiles
 quint64 compactMetrics=CompactDefault; // independent graph selection
 quint64 favoriteMetrics=FavoriteDefault; // independent display selection
 quint64 overviewMetrics=OverviewDefault;
 bool overviewCollapsed=false;
 bool overviewEnabled=false; // top overview is opt-in; its order/mask/collapse remain independent
 bool attentionEnabled=true;
 int attentionFpsPercent=90,attentionCooldownSeconds=15,attentionIntervalSeconds=2;
 double attentionDropPct=1.;
 bool comparisonEnabled=false,incidentEnabled=false,alwaysOnTop=false;
 bool popoutAlwaysOnTop=false;int popoutX=100000,popoutY=100000,popoutW=360,popoutH=300;int popoutDensity=1; // 0 smaller, 1 standard, 2 larger
 quint64 popoutMetrics=OverviewDefault;QVector<int> popoutOrder=defaultDisplayOrder(); // independent graph set; migrate prior overview selection
 quint32 expandedDetailPins=0;std::array<QRect,MetricGroupCount> expandedDetailGeometry{}; // local per-group presentation only; never auto-open windows
 bool advancedDiskEnabled=false,advancedCpuFrequencyEnabled=false,advancedVramEnabled=false; // explicit local opt-in
 QString micSourceUuid; // Local profile only; empty = automatic selection.
 QVector<int> overviewOrder=defaultDisplayOrder(),compactOrder=defaultDisplayOrder(),favoriteOrder=defaultFavoritesOrder();
 QVector<int> expandedOrder=defaultGroupOrder();
};
inline quint32 advancedMask(const Settings &s){return (s.advancedDiskEnabled?1u:0u)|(s.advancedCpuFrequencyEnabled?2u:0u)|(s.advancedVramEnabled?4u:0u);}
inline bool hasAcquisition(const Settings &s){return s.enabledMetrics!=0||advancedMask(s)!=0;}
// A caller with access to the actual desktop font database supplies the
// installed family list. Keep the model QtCore-only and never invent a font.
inline QString resolveFontFamilyPreference(const QString &requested,const QStringList &installedFamilies){
 const QString family=requested.trimmed();
 if(family.isEmpty()||family.size()>128||std::any_of(family.cbegin(),family.cend(),[](QChar c){return !c.isPrint();}))return {};
 for(const auto &installed:installedFamilies)if(installed==family)return installed;
 for(const auto &installed:installedFamilies)if(installed.compare(family,Qt::CaseInsensitive)==0)return installed;
 return {}; // system default, not stale unavailable family
}
inline Settings normalize(Settings s){
 if(s.minutes!=0&&s.minutes!=5&&s.minutes!=10&&s.minutes!=15&&s.minutes!=30)s.minutes=10;
 if(s.mode!="obs"&&s.mode!="record"&&s.mode!="stream"&&s.mode!="stress")s.mode="obs";
 if(s.theme!="cyan"&&s.theme!="graphite"&&s.theme!="light"&&s.theme!="blue"&&s.theme!="amber"&&s.theme!="violet"&&s.theme!="emerald"&&s.theme!="festive"&&s.theme!="obsidian"&&s.theme!="arctic")s.theme="cyan";
 s.fontPointSize=std::clamp(s.fontPointSize,10,20);
 s.attentionFpsPercent=std::clamp(s.attentionFpsPercent,50,100);s.attentionCooldownSeconds=std::clamp(s.attentionCooldownSeconds,5,120);
 if(s.attentionIntervalSeconds!=1&&s.attentionIntervalSeconds!=2&&s.attentionIntervalSeconds!=5&&s.attentionIntervalSeconds!=10)s.attentionIntervalSeconds=2;
 s.attentionDropPct=std::isfinite(s.attentionDropPct)?std::clamp(s.attentionDropPct,.1,25.):1.;
 if(s.popoutX<=-100000||s.popoutX>=100000||s.popoutY<=-100000||s.popoutY>=100000)s.popoutX=s.popoutY=100000;
 s.popoutW=std::clamp(s.popoutW,240,1600);s.popoutH=std::clamp(s.popoutH,180,1200);if(s.popoutDensity<0||s.popoutDensity>2)s.popoutDensity=1;
 s.expandedDetailPins&=MetricAll;for(auto &g:s.expandedDetailGeometry){if(!g.isValid()||g.x()<=-100000||g.x()>=100000||g.y()<=-100000||g.y()>=100000)g=QRect();else g.setSize(QSize(std::clamp(g.width(),240,1800),std::clamp(g.height(),180,1400)));}
 s.enabledMetrics&=MetricAll;
 s.favoriteMetrics&=FavoriteAll;s.compactMetrics&=FavoriteAll;s.overviewMetrics&=FavoriteAll;s.popoutMetrics&=FavoriteAll;s.popoutOrder=normalizeMetricOrder(s.popoutOrder,true);
 s.overviewOrder=normalizeMetricOrder(s.overviewOrder,true);s.compactOrder=normalizeMetricOrder(s.compactOrder,true);s.favoriteOrder=normalizeMetricOrder(s.favoriteOrder);s.expandedOrder=normalizeGroupOrder(s.expandedOrder);
 s.micSourceUuid=s.micSourceUuid.trimmed();
 if(s.micSourceUuid.size()>128||std::any_of(s.micSourceUuid.cbegin(),s.micSourceUuid.cend(),[](QChar c){return !c.isPrint();}))s.micSourceUuid.clear();
 s.fontFamily=s.fontFamily.trimmed();
 if(s.fontFamily.size()>128||std::any_of(s.fontFamily.cbegin(),s.fontFamily.cend(),[](QChar c){return !c.isPrint();}))s.fontFamily.clear();
 return s;
}
inline QString modeLabel(const QString &mode){
 if(mode=="record")return QString::fromUtf8("Запись");
 if(mode=="stream")return QString::fromUtf8("Трансляция");
 if(mode=="stress")return QString::fromUtf8("Стресс-тест (наблюдение)");
 return QString::fromUtf8("Только OBS");
}
inline QJsonArray expandedDetailGeometryJson(const Settings &s){QJsonArray a;for(const auto &g:s.expandedDetailGeometry){if(g.isValid())a.append(QJsonArray{g.x(),g.y(),g.width(),g.height()});else a.append(QJsonValue(QJsonValue::Null));}return a;}
inline std::array<QRect,MetricGroupCount> expandedDetailGeometryFromJson(QJsonValue v){std::array<QRect,MetricGroupCount> out{};if(v.isString())v=QJsonDocument::fromJson(v.toString().toUtf8()).array();if(!v.isArray())return out;const auto a=v.toArray();for(int i=0;i<MetricGroupCount&&i<a.size();++i){const auto r=a.at(i).toArray();if(r.size()!=4)continue;bool ok=true;std::array<int,4> n{};for(int j=0;j<4;++j){const auto x=r.at(j).toDouble(std::numeric_limits<double>::quiet_NaN());if(!std::isfinite(x)||std::floor(x)!=x||x<-100000||x>100000){ok=false;break;}n[j]=int(x);}if(ok&&n[2]>=180&&n[2]<=1800&&n[3]>=160&&n[3]<=1400)out[i]=QRect(n[0],n[1],n[2],n[3]);}return out;}
inline Settings settingsFromJson(const QJsonObject &o){
 Settings s;
 s.minutes=o.value("minutes").toInt(s.minutes);s.mode=o.value("mode").toString(s.mode);
 s.compact=o.value("compact").toBool(s.compact);s.live=o.value("live").toBool(s.live);
 s.theme=o.value("theme").toString(s.theme);s.fontFamily=o.value("fontFamily").toString(s.fontFamily);
 s.fontPointSize=o.value("fontPointSize").toInt(s.fontPointSize);
 s.controlsCollapsed=o.value("controlsCollapsed").toBool(false);
 s.attentionEnabled=o.value("attentionEnabled").toBool(s.attentionEnabled);s.attentionFpsPercent=o.value("attentionFpsPercent").toInt(s.attentionFpsPercent);s.attentionDropPct=o.value("attentionDropPct").toDouble(s.attentionDropPct);s.attentionCooldownSeconds=o.value("attentionCooldownSeconds").toInt(s.attentionCooldownSeconds);s.attentionIntervalSeconds=o.value("attentionIntervalSeconds").toInt(s.attentionIntervalSeconds);
 s.comparisonEnabled=o.value("comparisonEnabled").toBool(false);s.incidentEnabled=o.value("incidentEnabled").toBool(false);s.alwaysOnTop=o.value("alwaysOnTop").toBool(false);s.popoutAlwaysOnTop=o.value("popoutAlwaysOnTop").toBool(false);s.popoutX=o.value("popoutX").toInt(s.popoutX);s.popoutY=o.value("popoutY").toInt(s.popoutY);s.popoutW=o.value("popoutW").toInt(s.popoutW);s.popoutH=o.value("popoutH").toInt(s.popoutH);s.popoutDensity=o.value("popoutDensity").toInt(1);s.advancedDiskEnabled=o.value("advancedDiskEnabled").toBool(false);s.advancedCpuFrequencyEnabled=o.value("advancedCpuFrequencyEnabled").toBool(false);s.advancedVramEnabled=o.value("advancedVramEnabled").toBool(false);
 const int detailPins=o.value("expandedDetailPins").toInt(0);s.expandedDetailPins=detailPins>=0&&detailPins<=int(MetricAll)?quint32(detailPins):0u;s.expandedDetailGeometry=expandedDetailGeometryFromJson(o.value("expandedDetailGeometry"));
s.micSourceUuid=o.value("micSourceUuid").toString();
 s.overviewOrder=metricOrderFromJson(o.value("overviewOrder"),true);s.compactOrder=metricOrderFromJson(o.value("compactOrder"),true);s.favoriteOrder=metricOrderFromJson(o.value("favoriteOrder"));s.expandedOrder=groupOrderFromJson(o.value("expandedOrder"));
 const double favorite=o.value("favoriteMetrics").toDouble(-1);
 if(favorite>=0&&favorite<=double(FavoriteAll)&&std::floor(favorite)==favorite)s.favoriteMetrics=quint64(favorite);
 const double overview=o.value("overviewMetrics").toDouble(-1);
 if(overview>=0&&overview<=double(FavoriteAll)&&std::floor(overview)==overview)s.overviewMetrics=quint64(overview);
 s.overviewCollapsed=o.value("overviewCollapsed").toBool(false);s.overviewEnabled=o.value("overviewEnabled").toBool(false);
 const double popout=o.value("popoutMetrics").toDouble(-1);s.popoutMetrics=popout>=0&&popout<=double(FavoriteAll)&&std::floor(popout)==popout?quint64(popout):s.overviewMetrics;s.popoutOrder=o.contains("popoutOrder")?metricOrderFromJson(o.value("popoutOrder"),true):s.overviewOrder;
 const double compact=o.value("compactMetrics").toDouble(-1);
 if(compact>=0&&compact<=double(FavoriteAll)&&std::floor(compact)==compact)s.compactMetrics=quint64(compact);
 const auto maskValue=o.value("enabledMetrics");
 const int mask=maskValue.toInt(-1),version=o.value("metricMaskVersion").toInt(1);
 if(version==1){
  // V1.1.3 persisted six bits. Preserve each prior choice; the new groups
  // default enabled unless the user deliberately disabled every group.
  s.enabledMetrics=mask>=0&&mask<=63?(mask==0?0u:quint32(mask)|MetricDisk|MetricRam|MetricSystemNetwork):MetricAll;
 }else if(version==2){s.enabledMetrics=mask>=0&&mask<=255?(mask==0?0u:quint32(mask)|MetricSystemNetwork):MetricAll;}
 else if(version==3){s.enabledMetrics=mask>=0&&mask<=int(MetricAll)?quint32(mask):MetricAll;}
 else s.enabledMetrics=MetricAll;
 return normalize(s);
}
inline Settings resetAppearance(Settings s){
 // Presentation reset must never change the selected test/mode/live preference.
 s.compact=true;s.controlsCollapsed=false;s.overviewCollapsed=false;s.theme="cyan";s.fontFamily.clear();s.fontPointSize=10;
 return normalize(s);
}
inline QJsonObject settingsJson(const Settings &s){return {{"minutes",s.minutes},{"mode",s.mode},{"compact",s.compact},{"live",s.live},
 {"attentionEnabled",s.attentionEnabled},{"attentionFpsPercent",s.attentionFpsPercent},{"attentionDropPct",s.attentionDropPct},{"attentionCooldownSeconds",s.attentionCooldownSeconds},{"attentionIntervalSeconds",s.attentionIntervalSeconds},{"comparisonEnabled",s.comparisonEnabled},{"incidentEnabled",s.incidentEnabled},{"alwaysOnTop",s.alwaysOnTop},{"popoutAlwaysOnTop",s.popoutAlwaysOnTop},{"popoutX",s.popoutX},{"popoutY",s.popoutY},{"popoutW",s.popoutW},{"popoutH",s.popoutH},{"popoutDensity",s.popoutDensity},{"popoutMetrics",double(s.popoutMetrics)},{"popoutOrder",metricOrderJson(s.popoutOrder)},{"expandedDetailPins",int(s.expandedDetailPins)},{"expandedDetailGeometry",expandedDetailGeometryJson(s)},{"advancedDiskEnabled",s.advancedDiskEnabled},{"advancedCpuFrequencyEnabled",s.advancedCpuFrequencyEnabled},{"advancedVramEnabled",s.advancedVramEnabled},{"theme",s.theme},{"fontFamily",s.fontFamily},{"fontPointSize",s.fontPointSize},{"controlsCollapsed",s.controlsCollapsed},{"favoriteMetrics",double(s.favoriteMetrics)},{"overviewMetrics",double(s.overviewMetrics)},{"overviewCollapsed",s.overviewCollapsed},{"overviewEnabled",s.overviewEnabled},{"compactMetrics",double(s.compactMetrics)},{"overviewOrder",metricOrderJson(s.overviewOrder)},{"compactOrder",metricOrderJson(s.compactOrder)},{"favoriteOrder",metricOrderJson(s.favoriteOrder)},{"expandedOrder",metricOrderJson(s.expandedOrder)},{"enabledMetrics",int(s.enabledMetrics)},{"metricMaskVersion",3},{"sample_interval_ms",s.live?liveSampleIntervalMs:formalSampleIntervalMs}};}
struct Sample {
 qint64 elapsedMs=0; 
 QJsonObject values; // number or null. No synthetic default zero.
 QJsonObject unavailable; // reason by key
 QStringList events; // observed events, not causal claims
};
struct AttentionState {QStringList keys;QString message;qint64 elapsedMs=-1;};
enum class Severity{Info=0,Warning=1,Critical=2};
inline QString severityName(Severity s){
 switch(s){case Severity::Critical:return "CRITICAL";case Severity::Warning:return "WARNING";default:return "INFO";}
}
struct Finding {
 QString id,category,observed,cause,check,action,risk;
 Severity severity=Severity::Info;
 int count=0;
 qint64 lastSeenMs=0; // latest observation in this session; not wall-clock time.
};
inline std::optional<double> metric(const Sample &sample,const QString &key){
 auto v=sample.values.value(key);
 if(!v.isDouble()||!std::isfinite(v.toDouble()))return std::nullopt;
 return v.toDouble();
}
// Each observed key has a user-visible acquisition group. Hardware sensor
// fields are shared by CPU/GPU (available if either selected).
// Advanced provider options are independent of aggregate acquisition groups.
// Recognize only the fixed numeric-index keys, never arbitrary source names.
inline quint32 advancedMetricCategory(const QString &key){
 if(key=="cpu_current_mhz")return 2u;
 auto indexKey=[&](QStringView prefix,QStringView suffix){
  const QStringView k(key);if(!k.startsWith(prefix)||!k.endsWith(suffix)||k.size()<=prefix.size()+suffix.size())return false;
  const auto index=k.mid(prefix.size(),k.size()-prefix.size()-suffix.size());if(index.size()>3)return false;
  for(QChar c:index)if(c<'0'||c>'9')return false;return true;
 };
 if(indexKey(u"disk_",u"_read_mbps")||indexKey(u"disk_",u"_write_mbps"))return 1u;
 if(indexKey(u"gpu_",u"_vram_used_gib")||indexKey(u"gpu_",u"_vram_capacity_gib")||indexKey(u"gpu_",u"_vram_pct"))return 4u;
 return 0;
}
inline quint32 metricCategory(const QString &key){
 if(advancedMetricCategory(key))return 0;
 if(key=="fps"||key=="fps_1low"||key=="fps_01low"||key=="frame_ms_avg"||key=="frame_ms_max"||key=="target_frame_ms"||key=="render_frame_ms_avg"||key=="display_frame_ms")return MetricFps;
 if(key=="bitrate_kbps"||key=="record_bitrate_kbps"||key=="target_kbps"||key=="congestion_pct"||key=="reconnecting")return MetricBitrate;
 if(key.startsWith("render_")||key.startsWith("encode_")||key.startsWith("network_"))return MetricDrops;
 if(key=="obs_cpu_pct"||key=="system_cpu_pct")return MetricCpu;
 if(key.startsWith("gpu_")||key=="system_gpu_pct")return MetricGpu;
 if(key.startsWith("audio_")||key.startsWith("mic_"))return MetricAudio;
 if(key=="temperature_c"||key=="throttling")return MetricCpu|MetricGpu;
 if(key.startsWith("disk_"))return MetricDisk;
 if(key.startsWith("ram_"))return MetricRam;
 if(key=="system_net_down_mbps"||key=="system_net_up_mbps")return MetricSystemNetwork;
 return 0;
}
inline Sample filterDisabledMetrics(const Sample &sample,quint32 mask){
 if(mask==MetricAll)return sample;
 Sample filtered=sample;
 for(auto i=sample.values.constBegin();i!=sample.values.constEnd();++i){
  auto group=metricCategory(i.key());if(group&&!metricEnabled(mask,group)){
   filtered.values[i.key()]=QJsonValue::Null;filtered.unavailable[i.key()]=disabledMetricReason();
  }
 }
 if(!mask)filtered.events.clear();
 return filtered;
}
inline int measuredMetricCount(const Sample &s,quint32 mask,const QString &mode){
 auto any=[&](std::initializer_list<const char*> keys){for(auto *key:keys)if(metric(s,QString::fromLatin1(key)))return true;return false;};
 int n=0;
 if(metricEnabled(mask,MetricFps)&&any({"fps","frame_ms_avg"}))++n;
 if(metricEnabled(mask,MetricBitrate)&&(mode=="record"?any({"record_bitrate_kbps"}):mode=="stream"?any({"bitrate_kbps"}):any({"bitrate_kbps","record_bitrate_kbps"})))++n;
 if(metricEnabled(mask,MetricDrops)&&any({"render_lag_pct","encode_lag_pct","network_drop_pct"}))++n;
 if(metricEnabled(mask,MetricCpu)&&any({"obs_cpu_pct","system_cpu_pct"}))++n;
 if(metricEnabled(mask,MetricGpu)&&any({"gpu_3d_pct","gpu_encode_pct","system_gpu_pct"}))++n;
 if(metricEnabled(mask,MetricAudio)&&any({"mic_peak_dbfs","mic_clip_active","mic_clip_events"}))++n;
 if(metricEnabled(mask,MetricDisk)&&any({"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms"}))++n;
 if(metricEnabled(mask,MetricRam)&&any({"ram_load_pct","ram_available_gib","ram_commit_pct"}))++n;
 if(metricEnabled(mask,MetricSystemNetwork)&&any({"system_net_down_mbps","system_net_up_mbps"}))++n;
 return n;
}
inline bool sampleUsable(const Sample &s,quint32 mask,const QString &mode){
 if(!mask)return false;
 // Retain original coverage rule for all-enabled profiles. For selected
 // subsets, assess only the observed selected groups. In output-specific
 // modes require the chosen output when its bitrate is selected.
 if(mask==MetricAll){
  const bool core=metric(s,"fps").has_value()&&(metric(s,"frame_ms_avg").has_value()||metric(s,"render_lag_pct").has_value()||metric(s,"obs_cpu_pct").has_value());
  const bool output=mode=="stream"?metric(s,"bitrate_kbps").has_value():mode=="record"?metric(s,"record_bitrate_kbps").has_value():true;
  return core&&output;
 }
 if(metricEnabled(mask,MetricBitrate)&&mode=="stream"&&!metric(s,"bitrate_kbps"))return false;
 if(metricEnabled(mask,MetricBitrate)&&mode=="record"&&!metric(s,"record_bitrate_kbps"))return false;
 return measuredMetricCount(s,mask,mode)>0;
}
// Collector/JSON values preserve binary GiB; human-facing display uses
// decimal GB, so the unit label is never changed without conversion.
inline bool memoryGiBKey(const QString &key){return key=="ram_available_gib"||key=="ram_total_gib"||key=="ram_commit_total_gib"||key=="ram_commit_limit_gib";}
inline double giBToGB(double v){return v*1.073741824;}
inline double humanMetricValue(const QString &key,double v){return memoryGiBKey(key)?giBToGB(v):v;}
inline QString fmt(double value,int decimals=1){return QString::number(value,'f',decimals);}
inline QJsonObject sampleJson(const Sample &s){
 QJsonArray events;for(const auto &event:s.events)events.append(event);
 return {{"elapsed_ms",double(s.elapsedMs)},{"values",s.values},{"unavailable",s.unavailable},{"events",events}};
}
inline QJsonObject findingJson(const Finding &f){
 return {{"id",f.id},{"severity",severityName(f.severity)},{"category",f.category},
         {"observed",f.observed},{"likely_cause",f.cause},{"check",f.check},
         {"recommendation",f.action},{"risk",f.risk},{"occurrences",f.count},{"last_seen_elapsed_ms",double(f.lastSeenMs)}};
}
// Online summary statistics do not grow with duration. Missing values are never
// converted to zero. Counter delta sums preserve correct session totals.
struct RunningStats{
 quint64 count=0,missing=0;
 double min=0,max=0,mean=0,sum=0;
 void add(std::optional<double> value){
  if(!value||!std::isfinite(*value)){++missing;return;}
  double v=*value;if(!count){min=max=v;}else{min=std::min(min,v);max=std::max(max,v);}
  ++count;mean+=(v-mean)/double(count);sum+=v;
 }
 QJsonObject json()const{
  auto n=[&](double v){return count&&std::isfinite(v)?QJsonValue(v):QJsonValue(QJsonValue::Null);};
  return {{"valid_count",double(count)},{"missing_count",double(missing)},{"min",n(min)},{"avg",n(mean)},{"max",n(max)},{"sum",n(sum)}};
 }
};
class Session {
 struct LossPair {
  // JSON numeric values exactly represent integers through 2^53-1. Never
  // saturate, wrap or invent a cumulative count at the representation limit.
  static constexpr quint64 limit=9007199254740991ULL;
  quint64 total=0,lost=0,observed=0,intervals=0,observedIntervals=0;
  bool observedOverflow=false,pairedOverflow=false;
  struct Current{bool all=false,pair=false;};
  static std::optional<quint64> count(std::optional<double> v){
   if(!v||!std::isfinite(*v)||*v<0.||*v>double(limit)||std::floor(*v)!=*v)return std::nullopt;
   return quint64(*v);
  }
  Current add(const Sample &s,const char *allKey,const char *badKey){
   const auto a=metric(s,allKey),b=metric(s,badKey);const auto all=count(a),bad=count(b);
   // A bad numerator that is present but invalid (including > denominator)
   // makes this pair inconsistent. If the numerator is absent, count the
   // independently known total only (e.g. unsupported stream loss counter).
   if(!all||(b&&(!bad||*bad>*all)))return {};
   Current current;
   if(!observedOverflow&&*all<=limit-observed){observed+=*all;++observedIntervals;current.all=true;}
   else observedOverflow=true;
   if(bad){
    if(!pairedOverflow&&*all<=limit-total&&*bad<=limit-lost){total+=*all;lost+=*bad;++intervals;current.pair=true;}
    else pairedOverflow=true;
   }
   return current;
  }
 };
 std::array<LossPair,3> paired{};
 // Input counters are the collector's actual interval deltas. A missing or
 // reset interval contributes nothing and shows n/d for the *current* sample;
 // totals resume on the next validated interval. All stages stay independent.
 void enrichFrameObservation(Sample &s){
  if(!metricEnabled(settings.enabledMetrics,MetricDrops))return;
  struct FrameKeys{const char *all,*bad,*observed,*passed,*lost,*pct;};
  static constexpr FrameKeys keys[]={
   {"render_total_delta","render_lag_delta","render_frames_observed","render_frames_passed","render_frames_missed","render_lag_observed_pct"},
   {"encode_total_delta","encode_lag_delta","encode_frames_observed","encode_frames_passed","encode_frames_skipped","encode_lag_observed_pct"},
   {"network_total_delta","network_drop_delta","network_frames_observed","network_frames_passed","network_frames_dropped","network_drop_observed_pct"}};
  auto put=[&](const char *key,double v){s.values[key]=v;s.unavailable.remove(key);};
  auto unavailable=[&](const char *key,const QString &why){s.values[key]=QJsonValue::Null;s.unavailable[key]=why;};
  for(size_t n=0;n<paired.size();++n){
   auto &p=paired[n];const auto &k=keys[n];const auto current=p.add(s,k.all,k.bad);
   const auto general=QString::fromUtf8("Нет согласованной пары счётчиков за текущий интервал; сумма сеанса не изменена.");
   auto reason=[&](const char *field){const auto r=s.unavailable.value(field).toString();return r.isEmpty()?general:r;};
   const auto overflow=QString::fromUtf8("Достигнут предел точного представления счётчика; показатель недоступен до нового наблюдения.");
   if(current.all)put(k.observed,double(p.observed));else unavailable(k.observed,p.observedOverflow?overflow:reason(k.all));
   if(current.pair){
    put(k.passed,double(p.total-p.lost));put(k.lost,double(p.lost));
    if(p.total)put(k.pct,100.*double(p.lost)/double(p.total));
    else unavailable(k.pct,QString::fromUtf8("Нет подтверждённых кадров для вычисления процента."));
   }else{
    const auto why=p.pairedOverflow?overflow:(!current.all?reason(k.all):reason(k.bad));
    unavailable(k.passed,why);unavailable(k.lost,why);unavailable(k.pct,why);
   }
  }
 }
 QVector<Sample> ring;
 int head=0;
 QMap<QString,RunningStats> stats;
 public:
 Settings settings;
 bool liveMonitoring=false;
 QDateTime startedUtc,endedUtc;
 QJsonObject metadata;
 QString stopReason;
 quint64 totalSamples=0;
 qint64 elapsedMs=0;
 QVector<Sample> recent; // bounded UI history only
 QMap<QString,QString> lastUnavailable;
 int rawSampleLimit()const{return liveMonitoring?liveRawLimit:rawLimit;}
 void begin(Settings s,QJsonObject meta,bool live=false){
  *this=Session{};settings=normalize(s);liveMonitoring=live;settings.live=live;
  if(liveMonitoring){settings.minutes=0;settings.mode="obs";}
  metadata=std::move(meta);startedUtc=QDateTime::currentDateTimeUtc();
  ring.reserve(rawSampleLimit());recent.reserve(liveRawLimit);
 }
 void append(Sample s){
  elapsedMs=s.elapsedMs;++totalSamples;
  // Account for missing keys introduced or absent in a new observation.
  for(auto it=stats.begin();it!=stats.end();++it)if(!s.values.contains(it.key()))it.value().add(std::nullopt);
  for(auto it=s.values.constBegin();it!=s.values.constEnd();++it){
   if(!stats.contains(it.key())){
    // Metric names come from a fixed collector schema; this limit prevents a
    // future dynamic source from growing lifetime maps indefinitely.
    if(liveMonitoring&&stats.size()>=256)continue;
    RunningStats fresh;fresh.missing=totalSamples-1;stats.insert(it.key(),fresh);
   }
   stats[it.key()].add(metric(s,it.key()));
  }
  // Cumulative counters are appended only after running-stat aggregation;
  // summing their repeated snapshots would inflate totals in reports.
  enrichFrameObservation(s);
  for(auto it=s.unavailable.constBegin();it!=s.unavailable.constEnd();++it){
   if(!liveMonitoring||lastUnavailable.contains(it.key())||lastUnavailable.size()<256)lastUnavailable[it.key()]=it.value().toString();
  }
  const int limit=rawSampleLimit();
  if(liveMonitoring){
   if(!ring.isEmpty()&&s.elapsedMs<ring.last().elapsedMs)ring.clear();
   while(!ring.isEmpty()&&(s.elapsedMs-ring.first().elapsedMs>=historyWindowMs||ring.size()>=liveRawLimit))ring.removeFirst();
   ring.append(s);head=0;
  }else if(ring.size()<limit)ring.append(s);else{ring[head]=s;head=(head+1)%limit;}
  if(!recent.isEmpty()&&s.elapsedMs<recent.last().elapsedMs)recent.clear();
  while(!recent.isEmpty()&&(s.elapsedMs-recent.first().elapsedMs>=historyWindowMs||recent.size()>=liveRawLimit))recent.removeFirst();
  recent.append(s);
 }
 void finish(QString reason,qint64 elapsed){endedUtc=QDateTime::currentDateTimeUtc();stopReason=std::move(reason);elapsedMs=elapsed;
  if(liveMonitoring){while(!ring.isEmpty()&&elapsed-ring.first().elapsedMs>=historyWindowMs)ring.removeFirst();head=0;}
  while(!recent.isEmpty()&&elapsed-recent.first().elapsedMs>=historyWindowMs)recent.removeFirst();
 }
 quint64 omitted()const{return totalSamples-quint64(ring.size());}
 QJsonArray rawJson()const{
  QJsonArray data;for(int n=0;n<ring.size();++n)data.append(sampleJson(ring[(head+n)%ring.size()]));
  return data;
 }
 // Percentages require paired valid numerator and denominator from the
 // same observations, not two independent sums with different coverage.
 QJsonObject pairedLossTotals()const{
  QJsonObject out;const char *base[]={"render","encode","network"};
  for(size_t n=0;n<paired.size();++n){
   const auto &p=paired[n];QString k=QString::fromLatin1(base[n]);
   auto finite=[&](quint64 v){return p.intervals&&!p.pairedOverflow?QJsonValue(double(v)):QJsonValue(QJsonValue::Null);};
   out[k+"_paired_total"]=finite(p.total);out[k+"_paired_lost"]=finite(p.lost);out[k+"_paired_passed"]=finite(p.total-p.lost);
   out[k+"_observed_total"]=p.observedIntervals&&!p.observedOverflow?QJsonValue(double(p.observed)):QJsonValue(QJsonValue::Null);
   out[k+"_observed_intervals"]=double(p.observedIntervals);
   out[k+"_paired_intervals"]=double(p.intervals);
   out[k+"_loss_pct"]=p.intervals&&!p.pairedOverflow&&p.total?QJsonValue(100.*double(p.lost)/double(p.total)):QJsonValue(QJsonValue::Null);
  }
  return out;
 }
 QJsonObject summary()const{
  QJsonObject out;for(auto it=stats.constBegin();it!=stats.constEnd();++it)out[it.key()]=it.value().json();
  return out;
 }
};
}






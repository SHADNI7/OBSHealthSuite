#pragma once
#include "model.h"
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QLockFile>
#include <QtCore/QSaveFile>
#include <QtCore/QSet>

namespace doctor {
// Comparison data is intentionally independent of Session's bounded raw tail.
// No metadata, source names, credentials, profile names or arbitrary keys are
// persisted. Only fixed numeric metrics, a hashed scope ID and timestamps.
namespace comparison_detail {
inline constexpr quint64 limit=9007199254740991ULL;
inline constexpr int buckets=256, maxEntries=32, maxFileBytes=256*1024;
struct Spec {const char *key,*label,*unit;quint32 group;double ceiling;bool logScale;};
inline constexpr std::array<Spec,14> specs={{
 {"fps","FPS OBS","FPS",MetricFps,10000.,true},
 {"frame_ms_avg","Средний интервал видеотика","мс",MetricFps,100000.,true},
 {"fps_1low","1% Low (оконный)","FPS",MetricFps,10000.,true},
 {"fps_01low","0,1% Low (оконный)","FPS",MetricFps,10000.,true},
 {"bitrate_kbps","Битрейт эфира","кбит/с",MetricBitrate,100000000.,true},
 {"record_bitrate_kbps","Битрейт записи","кбит/с",MetricBitrate,100000000.,true},
 {"congestion_pct","Перегрузка сети","%",MetricBitrate,100.,false},
 {"obs_cpu_pct","ЦП OBS","%",MetricCpu,100.,false},
 {"system_cpu_pct","ЦП системы","%",MetricCpu,100.,false},
 {"gpu_3d_pct","ГП 3D OBS","%",MetricGpu,100.,false},
 {"gpu_encode_pct","ГП кодирование","%",MetricGpu,100.,false},
 {"system_gpu_pct","ГП системы","%",MetricGpu,100.,false},
 {"disk_active_pct","Диск","%",MetricDisk,100.,false},
 {"ram_load_pct","ОЗУ","%",MetricRam,100.,false}
}};
inline constexpr const char *lossNames[]={"render","encode","network"};
inline constexpr const char *lossLabels[]={"Пропуски рендера","Пропуски кодирования","Потери сети"};
inline constexpr const char *allKeys[]={"render_total_delta","encode_total_delta","network_total_delta"};
inline constexpr const char *lostKeys[]={"render_lag_delta","encode_lag_delta","network_drop_delta"};
inline QString text(const char *s){return QString::fromUtf8(s);}
inline bool validMode(const QString &v){return v=="obs"||v=="record"||v=="stream"||v=="stress";}
inline bool validScope(const QString &v){return v=="observation"||v=="observation-partial"||v=="stream-active"||v=="stream-partial";}
inline bool validHash(const QString &v){
 if(v.size()!=64)return false;
 return std::all_of(v.cbegin(),v.cend(),[](QChar c){return (c>=QLatin1Char('0')&&c<=QLatin1Char('9'))||(c>=QLatin1Char('a')&&c<=QLatin1Char('f'));});
}
inline std::optional<quint64> asCount(QJsonValue v){
 if(!v.isDouble())return std::nullopt;
 const auto n=v.toDouble();if(!std::isfinite(n)||n<0||n>double(limit)||std::floor(n)!=n)return std::nullopt;
 return quint64(n);
}
inline QJsonValue number(std::optional<double> v){return v&&std::isfinite(*v)?QJsonValue(*v):QJsonValue(QJsonValue::Null);}
inline std::optional<double> numeric(QJsonValue v){
 if(!v.isDouble()||!std::isfinite(v.toDouble()))return std::nullopt;
 return v.toDouble();
}
struct Distribution {
 quint64 count=0;double mean=0.,min=0.,max=0.;
 std::array<quint64,buckets> histogram{};
 void add(double v,const Spec &s){
  if(count==limit)return;
  if(!count){min=max=v;}else{min=std::min(min,v);max=std::max(max,v);}
  ++count;mean+=(v-mean)/double(count);
  const auto fraction=s.logScale?std::log1p(v)/std::log1p(s.ceiling):v/s.ceiling;
  int i=std::clamp(int(fraction*buckets),0,buckets-1);++histogram[size_t(i)];
 }
 // Deterministic bounded histogram, no raw sample tail/reservoir bias.
 // Estimate a bucket midpoint; constant input remains exact.
 std::optional<double> p95(const Spec &s)const{
  if(count<20)return std::nullopt;if(min==max)return min;
  quint64 rank=quint64(std::ceil(double(count)*.95));quint64 total=0;
  for(int i=0;i<buckets;++i){total+=histogram[size_t(i)];if(total>=rank){
   const auto f=(i+.5)/buckets;
   const auto v=s.logScale?std::expm1(f*std::log1p(s.ceiling)):s.ceiling*f;
   return std::clamp(v,min,max);
  }}
  return max;
 }
 QJsonObject json(const Spec &s,quint64 observations)const{
  const auto n=[&](double v){return count?QJsonValue(v):QJsonValue(QJsonValue::Null);};
  return {{"valid",double(count)},{"missing",double(observations-count)},{"avg",n(mean)},{"p95",number(p95(s))},{"max",n(max)}};
 }
};
struct PairedLoss {
 quint64 total=0,lost=0,intervals=0;bool overflow=false;
 void add(const Sample &sample,const char *a,const char *b){
  if(overflow)return;
  auto x=asCount(sample.values.value(a)),y=asCount(sample.values.value(b));
  if(!x||!y||*y>*x)return;
  if(*x>limit-total||*y>limit-lost||intervals==limit){overflow=true;return;}
  total+=*x;lost+=*y;++intervals;
 }
 QJsonObject json(quint64 observations)const{
  if(overflow||!intervals)return {{"total",QJsonValue::Null},{"lost",QJsonValue::Null},{"valid",0.},{"missing",double(observations)},{"pct",QJsonValue::Null}};
  return {{"total",double(total)},{"lost",double(lost)},{"valid",double(intervals)},{"missing",double(observations-intervals)},
   {"pct",total?QJsonValue(100.*double(lost)/double(total)):QJsonValue(QJsonValue::Null)}};
 }
};
inline QJsonObject context(const QJsonObject &s){
 return {{"scope",s.value("scope")},{"mode",s.value("mode")},{"live",s.value("live")},{"mask",s.value("mask")},{"advanced_mask",s.value("advanced_mask")},{"interval_ms",s.value("interval_ms")}};
}
inline bool validContext(const QJsonObject &s){
 const auto mask=asCount(s.value("mask")),interval=asCount(s.value("interval_ms")),advanced=asCount(s.value("advanced_mask"));
 return validScope(s.value("scope").toString())&&validMode(s.value("mode").toString())&&s.value("live").isBool()
  &&mask&&*mask<=MetricAll&&advanced&&*advanced<=7&&interval&&*interval>=100&&*interval<=60000;
}
inline bool validRange(QJsonValue v,double top){auto x=numeric(v);return x&&*x>=0.&&*x<=top;}
inline bool validDate(const QJsonObject &o){const auto s=o.value("started_utc").toString();return s.size()<=40&&QDateTime::fromString(s,Qt::ISODateWithMs).isValid();}
inline bool validSummary(const QJsonObject &s,bool requireCompleted){
 if(s.value("schema").toInt(-1)!=1||!validContext(s)||!validDate(s)||!s.value("completed").isBool()
    ||(requireCompleted&&!s.value("completed").toBool()))return false;
 const auto count=asCount(s.value("observations")),dur=asCount(s.value("duration_ms"));
 if(!count||!dur)return false;
 if(requireCompleted&&(!*count||!*dur))return false;
 if(!s.value("metrics").isObject()||!s.value("loss").isObject())return false;
 const auto metrics=s.value("metrics").toObject(),loss=s.value("loss").toObject();
 const auto mask=quint32(s.value("mask").toInt());
 if(metrics.size()!=int(specs.size())||loss.size()!=3)return false;
 for(const auto &spec:specs){
  const auto m=metrics.value(QLatin1String(spec.key));if(!m.isObject())return false;
  const auto v=m.toObject();const auto n=asCount(v.value("valid")),missing=asCount(v.value("missing"));
  if(!n||!missing||*n>*count||*missing!=*count-*n)return false;
  if(*n&&!metricEnabled(mask,spec.group))return false;
  for(auto key:{"avg","max"}){
   if(*n?!validRange(v.value(key),spec.ceiling):!v.value(key).isNull())return false;
  }
  if(*n>=20?!validRange(v.value("p95"),spec.ceiling):!v.value("p95").isNull())return false;
  if(*n&&v.value("avg").toDouble()>v.value("max").toDouble()+1e-8)return false;
  if(*n>=20&&v.value("p95").toDouble()>v.value("max").toDouble()+1e-8)return false;
 }
 for(auto name:lossNames){
  auto l=loss.value(QLatin1String(name));if(!l.isObject())return false;
  auto v=l.toObject();auto valid=asCount(v.value("valid")),missing=asCount(v.value("missing"));
  if(!valid||!missing||*valid>*count||*missing!=*count-*valid)return false;
  if(*valid){
   if(!metricEnabled(mask,MetricDrops))return false;
   auto total=asCount(v.value("total")),bad=asCount(v.value("lost"));
   if(!total||!bad||*bad>*total)return false;
   if(*total){
    auto pct=numeric(v.value("pct"));if(!pct||std::abs(*pct-100.*double(*bad)/double(*total))>1e-8)return false;
   }else if(!v.value("pct").isNull())return false;
  }else if(!v.value("total").isNull()||!v.value("lost").isNull()||!v.value("pct").isNull())return false;
 }
 return true;
}
inline QJsonObject sanitize(const QJsonObject &s){
 // Write only known fields even if a future caller adds raw or metadata.
 auto out=context(s);for(const char *key:{"schema","started_utc","completed","duration_ms","observations"})out[key]=s.value(key);
 QJsonObject metrics,loss;
 for(const auto &spec:specs){auto src=s.value("metrics").toObject().value(spec.key).toObject();QJsonObject dst;for(auto k:{"valid","missing","avg","p95","max"})dst[k]=src.value(k);metrics[spec.key]=dst;}
 for(auto kind:lossNames){auto src=s.value("loss").toObject().value(kind).toObject();QJsonObject dst;for(auto k:{"total","lost","valid","missing","pct"})dst[k]=src.value(k);loss[kind]=dst;}
 out["metrics"]=metrics;out["loss"]=loss;return out;
}
inline bool hasMeasurements(const QJsonObject &summary){
 for(auto v:summary.value("metrics").toObject())if(v.toObject().value("valid").toDouble()>0.)return true;
 for(auto v:summary.value("loss").toObject())if(v.toObject().value("pct").isDouble())return true;
 return false;
}
inline QString fail(QString *err,const char *s){const auto e=text(s);if(err)*err=e;return e;}
} // namespace comparison_detail

class ComparisonAccumulator {
 Settings settings_;
 QString scope_;
 int interval_=formalSampleIntervalMs;
 QDateTime start_;
 qint64 lastElapsed_=-1;
 quint64 observations_=0;
 std::array<comparison_detail::Distribution,comparison_detail::specs.size()> data_{};
 std::array<comparison_detail::PairedLoss,3> loss_{};
 bool configured_=false;
public:
 void reset(const Settings &settings,const QString &scope,int intervalMs,QDateTime startUtc){
  *this=ComparisonAccumulator{};settings_=normalize(settings);scope_=scope;interval_=intervalMs;start_=startUtc.toUTC();
  configured_=comparison_detail::validScope(scope_)&&start_.isValid()&&interval_>=100&&interval_<=60000;
 }
 void observe(const Sample &s){
  // A repeated/backward elapsed timestamp is not a new complete interval.
  if(!configured_||s.elapsedMs<0||s.elapsedMs<=lastElapsed_||observations_==comparison_detail::limit)return;
  lastElapsed_=s.elapsedMs;++observations_;
  for(size_t i=0;i<data_.size();++i){
   const auto &spec=comparison_detail::specs[i];if(!metricEnabled(settings_.enabledMetrics,spec.group))continue;
   auto x=metric(s,QString::fromLatin1(spec.key));if(x&&*x>=0&&*x<=spec.ceiling)data_[i].add(*x,spec);
  }
  if(metricEnabled(settings_.enabledMetrics,MetricDrops))
   for(size_t i=0;i<loss_.size();++i)loss_[i].add(s,comparison_detail::allKeys[i],comparison_detail::lostKeys[i]);
 }
 QJsonObject snapshot(qint64 durationMs,bool completed)const{
  if(!configured_||durationMs<0||quint64(durationMs)>comparison_detail::limit)return {};
  QJsonObject metrics,loss;
  for(size_t i=0;i<data_.size();++i)metrics[comparison_detail::specs[i].key]=data_[i].json(comparison_detail::specs[i],observations_);
  for(size_t i=0;i<loss_.size();++i)loss[comparison_detail::lossNames[i]]=loss_[i].json(observations_);
  return {{"schema",1},{"scope",scope_},{"mode",settings_.mode},{"live",settings_.live},{"mask",int(settings_.enabledMetrics)},{"advanced_mask",int(advancedMask(settings_))},
   {"interval_ms",interval_},{"started_utc",start_.toString(Qt::ISODateWithMs)},{"duration_ms",double(durationMs)},
   {"observations",double(observations_)},{"completed",completed},{"metrics",metrics},{"loss",loss}};
 }
};
inline QString comparisonProfileHash(QString stableId){
 if(stableId.trimmed().isEmpty()||stableId.size()>4096)return {};
 return QString::fromLatin1(QCryptographicHash::hash(stableId.toUtf8(),QCryptographicHash::Sha256).toHex());
}

class ComparisonStore {
 QString path_;QJsonArray entries_;
 static bool read(const QString &path,QJsonArray &out,QString *error){
  using namespace comparison_detail;
  out={};if(path.isEmpty()){fail(error,"Путь истории недоступен.");return false;}
  QFile f(path);if(!f.exists())return true;
  if(!f.open(QIODevice::ReadOnly)||f.size()>maxFileBytes){fail(error,"Не удалось открыть историю или превышен лимит.");return false;}
  const auto bytes=f.read(maxFileBytes+1);if(bytes.size()>maxFileBytes){fail(error,"Слишком большой файл истории.");return false;}
  QJsonParseError parse;const auto d=QJsonDocument::fromJson(bytes,&parse);
  if(parse.error!=QJsonParseError::NoError||!d.isObject()||d.object().value("version").toInt()!=1||!d.object().value("entries").isArray()){fail(error,"Файл истории повреждён; данные не изменены.");return false;}
  const auto a=d.object().value("entries").toArray();if(a.size()>maxEntries){fail(error,"История превышает предел записей.");return false;}
  for(auto e:a){
   auto row=e.toObject();const auto profile=row.value("profile").toString();const auto summary=row.value("summary").toObject();
   if(!e.isObject()||!validHash(profile)||!validSummary(summary,true)||!hasMeasurements(summary)){fail(error,"Неверная запись истории; данные не изменены.");return false;}
   out.append(QJsonObject{{"profile",profile},{"summary",sanitize(summary)}});
  }
  return true;
 }
 bool change(const QString &profile,const QJsonObject *next,QString *error){
  using namespace comparison_detail;
  if(error)error->clear();
  if(!validHash(profile)||path_.isEmpty()){fail(error,"Профиль или путь истории недоступен.");return false;}
  if(next&&(!validSummary(*next,true)||!hasMeasurements(*next))){fail(error,"Нет завершённого наблюдения с измеренными данными.");return false;}
  if(!QDir().mkpath(QFileInfo(path_).absolutePath())){fail(error,"Не удалось создать каталог истории.");return false;}
  QLockFile lock(path_+".lock");lock.setStaleLockTime(30000);
  if(!lock.tryLock(0)){fail(error,"История сейчас используется; попробуйте позже.");return false;}
  QJsonArray existing;if(!read(path_,existing,error))return false;
  QJsonArray updated;
  for(auto e:existing){
   auto row=e.toObject();
   bool matching=row.value("profile").toString()==profile;
   if(matching&&next){
    const auto prior=row.value("summary").toObject();
    matching=context(prior)==context(*next);
    if(matching){
     const auto oldStart=QDateTime::fromString(prior.value("started_utc").toString(),Qt::ISODateWithMs);
     const auto newStart=QDateTime::fromString(next->value("started_utc").toString(),Qt::ISODateWithMs);
     if(newStart<oldStart){fail(error,"Более старое наблюдение не заменяет новое.");return false;}
     if(newStart==oldStart&&sanitize(*next)!=prior){fail(error,"Наблюдение с этой датой уже сохранено.");return false;}
    }
   }
   if(!matching)updated.append(row);
  }
  if(next){
   updated.append(QJsonObject{{"profile",profile},{"summary",sanitize(*next)}});
   while(updated.size()>maxEntries)updated.removeFirst();
  }
  const auto bytes=QJsonDocument(QJsonObject{{"version",1},{"entries",updated}}).toJson(QJsonDocument::Compact);
  if(bytes.size()>maxFileBytes){fail(error,"Превышен лимит истории.");return false;}
  QSaveFile f(path_);f.setDirectWriteFallback(false);
  if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit()){
   fail(error,"Не удалось безопасно сохранить историю.");return false;
  }
  entries_=std::move(updated);return true;
 }
public:
 explicit ComparisonStore(QString filePath):path_(std::move(filePath)){}
 bool load(QString *error=nullptr){
  if(error)error->clear();
  QJsonArray next;if(!read(path_,next,error)){entries_={};return false;}
  entries_=std::move(next);return true;
 }
 QJsonObject previous(const QString &profileHash,const QJsonObject &current)const{
  using namespace comparison_detail;
  if(!validHash(profileHash)||!validContext(current))return {};
  for(qsizetype i=entries_.size();i-->0;){
   const auto row=entries_.at(i).toObject(),s=row.value("summary").toObject();
   if(row.value("profile").toString()==profileHash&&context(s)==context(current))return s;
  }
  return {};
 }
 bool save(const QString &profileHash,const QJsonObject &completed,QString *error=nullptr){return change(profileHash,&completed,error);}
 bool clearProfile(const QString &profileHash,QString *error=nullptr){return change(profileHash,nullptr,error);}
};
inline QString compareSummaries(const QJsonObject &current,const QJsonObject &previous){
 using namespace comparison_detail;
 if(!validSummary(current,false)||!hasMeasurements(current))return text("Недостаточно данных текущего наблюдения.");
 if(previous.isEmpty())return text("Нет предыдущего сопоставимого завершённого наблюдения.");
 if(!validSummary(previous,true)||context(current)!=context(previous))return text("Сравнение недоступно: различаются режим, область, набор метрик или интервал наблюдения.");
 if(current.value("started_utc")==previous.value("started_utc"))return text("Предыдущее и текущее наблюдение совпадают.");
 auto count=[](const QJsonObject &s){return qint64(s.value("observations").toDouble());};
 auto num=[](QJsonValue v,int decimals=2){auto n=numeric(v);return n?QString::number(*n,'f',decimals):text("н/д");};
 auto duration=[&](const QJsonObject &s){return QString::number(s.value("duration_ms").toDouble()/1000.,'f',1)+text(" с");};
 auto delta=[&](QJsonValue cur,QJsonValue prev,int decimals){auto a=numeric(cur),b=numeric(prev);if(!a||!b)return text("н/д");double d=*a-*b;return (d>0.?QStringLiteral("+"):QString{})+QString::number(d,'f',decimals);};
 QStringList lines;
 lines<<text("Предыдущее → текущее (")+ (current.value("completed").toBool()?text("завершено"):text("идёт сбор"))+QStringLiteral(")");
 lines<<QStringLiteral("%1 → %2").arg(QDateTime::fromString(previous.value("started_utc").toString(),Qt::ISODateWithMs).toLocalTime().toString("dd.MM.yyyy hh:mm:ss"),QDateTime::fromString(current.value("started_utc").toString(),Qt::ISODateWithMs).toLocalTime().toString("dd.MM.yyyy hh:mm:ss"));
 const auto scope=current.value("scope").toString();
 if(scope=="observation-partial")lines<<text("Частичные наблюдения: сбор начат после включения сравнения, не весь тест/мониторинг.");
 else if(scope=="stream-partial")lines<<text("Частичные эфиры: сбор начат после старта трансляции, не весь эфир.");
 else if(scope=="stream-active")lines<<text("Область: активная трансляция.");
 else lines<<text("Область: выбранное наблюдение Stability Doctor.");
 lines<<text("Длительность: ")+duration(previous)+QStringLiteral(" → ")+duration(current);
 lines<<text("Выборок: ")+QString::number(count(previous))+QStringLiteral(" → ")+QString::number(count(current));
 if(count(current)<10||count(previous)<10)lines<<text("Мало выборок: различия предварительные.");
 const auto oldLoss=previous.value("loss").toObject(),newLoss=current.value("loss").toObject();
 for(size_t i=0;i<3;++i){
  auto a=oldLoss.value(lossNames[i]).toObject(),b=newLoss.value(lossNames[i]).toObject();
  if(!metricEnabled(quint32(current.value("mask").toInt()),MetricDrops))continue;
  if(!a.value("pct").isDouble()&&!b.value("pct").isDouble())continue;
  auto frames=[&](QJsonObject o){return QStringLiteral("%1/%2").arg(num(o.value("lost"),0),num(o.value("total"),0));};
  lines<<text(lossLabels[i])+QStringLiteral(": %1% (%2) → %3% (%4); Δ %5 ").arg(num(a.value("pct")),frames(a),num(b.value("pct")),frames(b),delta(b.value("pct"),a.value("pct"),2))+text("п.п.");
  lines<<text("  Валидных интервалов: ")+num(a.value("valid"),0)+QStringLiteral("/")+QString::number(count(previous))+QStringLiteral(" → ")+num(b.value("valid"),0)+QStringLiteral("/")+QString::number(count(current));
 }
 const auto old=previous.value("metrics").toObject(),now=current.value("metrics").toObject();
 for(const auto &spec:specs){
  auto a=old.value(spec.key).toObject(),b=now.value(spec.key).toObject();
  if(!metricEnabled(quint32(current.value("mask").toInt()),spec.group))continue;
  if(!a.value("avg").isDouble()&&!b.value("avg").isDouble())continue;
  lines<<text(spec.label)+text(": среднее ")+num(a.value("avg"),1)+QStringLiteral(" → ")+num(b.value("avg"),1)+QStringLiteral(" ")+text(spec.unit)+QStringLiteral("; Δ ")+delta(b.value("avg"),a.value("avg"),1);
  lines<<QStringLiteral("  p95≈ %1 → %2; ").arg(num(a.value("p95"),1),num(b.value("p95"),1))+text("валидно ")+num(a.value("valid"),0)+QStringLiteral("/")+QString::number(count(previous))+QStringLiteral(" → ")+num(b.value("valid"),0)+QStringLiteral("/")+QString::number(count(current));
 }
 lines<<text("p95≈ — оценка 95-го процентиля по фиксированной гистограмме (от 20 валидных выборок); Low — оконные показатели, не процентиль всего эфира. Проценты потерь рассчитаны только по согласованным парам счётчиков.");
 lines<<text("Различия отражают наблюдения, а не доказанные причины. Учитывайте разную длительность, покрытие и условия эфира.");
 return lines.join(QLatin1Char('\n'));
}
} // namespace doctor

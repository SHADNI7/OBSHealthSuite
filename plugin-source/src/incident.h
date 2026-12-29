#pragma once
#include "model.h"
#include <QtCore/QStringView>
#include <array>
#include <optional>
#include <limits>

namespace doctor {
// Values from official libobs obs-defs.h; adapter should static_assert equality.
inline constexpr int IncidentSuccess=0,IncidentBadPath=-1,IncidentConnectFailed=-2,
 IncidentInvalidStream=-3,IncidentError=-4,IncidentDisconnected=-5,IncidentUnsupported=-6,
 IncidentNoSpace=-7,IncidentEncodeError=-8,IncidentHdrDisabled=-9;
inline constexpr qint64 incidentWindowMs=300000, incidentCooldownMs=30000, incidentGapMs=2500;
inline constexpr int incidentSampleLimit=320;
enum class IncidentErrorHint{Unknown,Authentication,Dns,Network,Encoder,Disk};
// Never retain, return or display the service's free-form last error. It may
// include the stream key, credentials, local paths or server addresses.
inline IncidentErrorHint classifyIncidentError(QStringView raw){
 const auto s=raw.left(2048).toString().toLower();
 if(s.contains("authentication failed")||s.contains("unauthorized")||s.contains("invalid stream key")||s.contains("access denied"))return IncidentErrorHint::Authentication;
 if(s.contains("could not resolve")||s.contains("name resolution")||s.contains("dns lookup"))return IncidentErrorHint::Dns;
 if(s.contains("connection timed out")||s.contains("connection refused")||s.contains("connection reset")||s.contains("network is unreachable")||s.contains("broken pipe"))return IncidentErrorHint::Network;
 if(s.contains("encoder failed")||s.contains("encoding error")||s.contains("failed to encode"))return IncidentErrorHint::Encoder;
 if(s.contains("no space left")||s.contains("disk full"))return IncidentErrorHint::Disk;
 return IncidentErrorHint::Unknown;
}
struct IncidentMetric {const char *key,*name,*unit;};
inline constexpr std::array<IncidentMetric,13> incidentMetrics={{
 {"fps","FPS OBS","кадр/с"},{"frame_ms_avg","Время кадра","мс"},
 {"bitrate_kbps","Битрейт эфира","кбит/с"},{"render_lag_pct","Пропуски рендера","%"},
 {"encode_lag_pct","Пропуски кодирования","%"},{"network_drop_pct","Потери сети","%"},
 {"congestion_pct","Перегрузка сети","%"},{"obs_cpu_pct","ЦП OBS","%"},{"system_cpu_pct","ЦП","%"},
 {"system_gpu_pct","ГП","%"},{"gpu_3d_pct","ГП 3D OBS","%"},{"system_net_up_mbps","Сеть: отправка","Мбит/с"},
 {"system_net_down_mbps","Сеть: приём","Мбит/с"}
}};
struct IncidentSnapshot {
 QString title,reason,cause,actions;
 QDateTime utc;
 qint64 elapsedMs=0;
 QVector<Sample> samples;
 int code=IncidentSuccess;
 bool reconnect=false;
};
inline QString incidentHintText(IncidentErrorHint hint){
 switch(hint){
 case IncidentErrorHint::Authentication:return QString::fromUtf8("Текст ошибки OBS содержит признак отказа в авторизации. Проверьте авторизацию сервиса и ключ трансляции в настройках OBS.");
 case IncidentErrorHint::Dns:return QString::fromUtf8("Текст ошибки OBS содержит признак сбоя разрешения имени. Проверьте DNS и доступность сервиса.");
 case IncidentErrorHint::Network:return QString::fromUtf8("Текст ошибки OBS содержит признак ошибки сетевого подключения. Проверьте соединение и доступность сервиса.");
 case IncidentErrorHint::Encoder:return QString::fromUtf8("Текст ошибки OBS содержит признак ошибки кодировщика. Проверьте настройки кодирования и журнал OBS.");
 case IncidentErrorHint::Disk:return QString::fromUtf8("Текст ошибки OBS содержит признак нехватки места. Проверьте свободное место.");
 default:return {};
 }
}
inline IncidentSnapshot describeIncident(int code,bool reconnect,IncidentErrorHint hint=IncidentErrorHint::Unknown){
 IncidentSnapshot s;s.code=code;s.reconnect=reconnect;
 s.title=QString::fromUtf8(reconnect?"Переподключение трансляции":"Сбой трансляции");
 if(reconnect){s.reason=QString::fromUtf8("OBS сообщил о начале переподключения.");s.cause=QString::fromUtf8("Первопричина пока не подтверждена; это не обязательно окончание эфира.");s.actions=QString::fromUtf8("Проверьте битрейт, потери сети и доступность сервиса. OBS может восстановить эфир самостоятельно.");return s;}
 switch(code){
 case IncidentBadPath:s.reason=QString::fromUtf8("OBS: недопустимый путь.");s.actions=QString::fromUtf8("Проверьте настройки выхода в OBS.");break;
 case IncidentConnectFailed:s.reason=QString::fromUtf8("OBS не смог подключиться к серверу.");s.actions=QString::fromUtf8("Проверьте интернет, доступность платформы и настройки сервера.");break;
 case IncidentInvalidStream:s.reason=QString::fromUtf8("OBS: недопустимый путь трансляции.");s.actions=QString::fromUtf8("Проверьте сервис, URL и ключ трансляции в настройках OBS.");break;
 case IncidentDisconnected:s.reason=QString::fromUtf8("OBS сообщил о неожиданном отключении.");s.actions=QString::fromUtf8("Проверьте потери сети, битрейт, соединение и состояние сервиса. При перегрузке сети можно уменьшить битрейт.");break;
 case IncidentUnsupported:s.reason=QString::fromUtf8("OBS: выход не поддерживает настройки, формат или кодек.");s.actions=QString::fromUtf8("Проверьте поддерживаемые кодеки и параметры выхода.");break;
 case IncidentNoSpace:s.reason=QString::fromUtf8("OBS сообщил о нехватке места на диске.");s.actions=QString::fromUtf8("Проверьте свободное место на диске, в том числе для параллельной записи.");break;
 case IncidentEncodeError:s.reason=QString::fromUtf8("OBS сообщил об ошибке кодировщика.");s.actions=QString::fromUtf8("Проверьте загрузку ГП/ЦП, пропуски кодирования, драйвер и настройки кодировщика.");break;
 case IncidentHdrDisabled:s.reason=QString::fromUtf8("OBS сообщил, что HDR отключён.");s.actions=QString::fromUtf8("Проверьте совместимость HDR и параметры видео.");break;
 default:s.reason=QString::fromUtf8("OBS остановил выход с ошибкой. Точная причина неизвестна.");s.actions=QString::fromUtf8("Проверьте журнал OBS и сопоставьте время сбоя с графиками ниже.");break;
 }
 s.cause=QString::fromUtf8("Первопричина не подтверждена. Графики показывают измерения перед событием, а не доказательство причины.");
 const auto safeHint=incidentHintText(hint);if(!safeHint.isEmpty())s.cause+=QString::fromUtf8(" ")+safeHint;
 return s;
}
// Caller serializes on GUI thread. elapsedMs uses one monotonic clock per
// observer lifetime; QDateTime is captured at signal receipt, not notification.
class IncidentTracker {
 bool enabled_=false,active_=false,reconnecting_=false,stopping_=false;
 qint64 lastNotification_=-1,lastEvent_=-1;
 QVector<Sample> samples_;
 void prune(qint64 now){while(!samples_.isEmpty()&&now-samples_.first().elapsedMs>incidentWindowMs)samples_.removeFirst();}
 bool validEvent(qint64 now){if(!enabled_||now<0||now<lastEvent_)return false;lastEvent_=now;prune(now);return true;}
 std::optional<IncidentSnapshot> freeze(int code,bool reconnect,qint64 now,QDateTime utc,IncidentErrorHint hint){
  if(reconnect&&lastNotification_>=0&&now-lastNotification_<incidentCooldownMs)return {};
  lastNotification_=now;auto s=describeIncident(code,reconnect,hint);s.utc=utc.toUTC();s.elapsedMs=now;
  for(const auto &sample:samples_)if(sample.elapsedMs<=now&&now-sample.elapsedMs<=incidentWindowMs)s.samples.append(sample);
  return s;
 }
public:
 bool enabled() const noexcept{return enabled_;}
 void reset(){active_=reconnecting_=stopping_=false;lastNotification_=lastEvent_=-1;samples_.clear();}
 void setEnabled(bool value){if(value==enabled_)return;reset();enabled_=value;if(value)samples_.reserve(incidentSampleLimit);}
 void observe(const Sample &sample){
  if(!enabled_||sample.elapsedMs<0)return;
  // Late samples must not rewrite the frozen timeline or reorder the ring.
  if(!samples_.isEmpty()&&sample.elapsedMs<=samples_.last().elapsedMs)return;
  prune(sample.elapsedMs);
  while(samples_.size()>=incidentSampleLimit)samples_.removeFirst();
  Sample safe;safe.elapsedMs=sample.elapsedMs;
  // Copy only allowlisted finite metrics. No free-form events/unavailable
  // strings or unrelated keys, which could contain private data in the future.
  for(const auto &m:incidentMetrics){const auto v=metric(sample,QString::fromLatin1(m.key));safe.values[m.key]=v&&*v>=0?QJsonValue(*v):QJsonValue(QJsonValue::Null);}
  samples_.append(std::move(safe));
 }
 void started(qint64 elapsedMs){if(!validEvent(elapsedMs))return;active_=true;reconnecting_=stopping_=false;lastNotification_=-1;}
 void stopping(qint64 elapsedMs){if(!validEvent(elapsedMs))return;stopping_=true;}
 std::optional<IncidentSnapshot> reconnect(qint64 elapsedMs,QDateTime utc){
  if(!validEvent(elapsedMs)||!active_||reconnecting_||stopping_)return {};
  reconnecting_=true;return freeze(IncidentDisconnected,true,elapsedMs,utc,IncidentErrorHint::Unknown);
 }
 void recovered(qint64 elapsedMs){if(!validEvent(elapsedMs)||!active_)return;reconnecting_=false;stopping_=false;}
 std::optional<IncidentSnapshot> stopped(int code,qint64 elapsedMs,QDateTime utc,IncidentErrorHint hint=IncidentErrorHint::Unknown){
  if(!validEvent(elapsedMs))return {};
  const bool wasActive=active_;active_=reconnecting_=stopping_=false;
  // Confirmed nonzero stop code overrides ambiguous frontend STOPPING.
  // Ignore normal success and startup failures (stream never became active).
  if(!wasActive||code==IncidentSuccess)return {};
  return freeze(code,false,elapsedMs,utc,hint);
 }
};
}

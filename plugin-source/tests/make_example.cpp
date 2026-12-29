#include "model.h"
#include "rules.h"
#include "report.h"
#include <QCoreApplication>
#include <QDir>
using namespace doctor;
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 if(argc<2)return 1;
 Session s;s.begin({5,"stream"},{{"obs_version","33.0.3"},{"os","Windows — DEMO"},{"scene",QString::fromUtf8("Пример сцены")},{"configured_fps",60.},{"synthetic",true}});
 s.startedUtc=QDateTime::fromString("2026-01-01T12:00:00Z",Qt::ISODate);
 Session live;live.begin({5,"stream"},s.metadata,true);live.startedUtc=s.startedUtc;
 RuleEngine e, liveRules;
 for(int n=1;n<=12;++n){
  Sample row;row.elapsedMs=n*1000;
  row.values={{"fps",n>=8?48.:60.},{"frame_ms_avg",n>=8?22.:16.7},{"frame_ms_max",n>=8?85.:20.},{"fps_1low",n>=3?QJsonValue(52.):QJsonValue(QJsonValue::Null)},
   {"render_total_delta",60.},{"render_lag_delta",n>=8?2.:0.},{"render_lag_pct",n>=8?3.33:0.},
   {"encode_total_delta",60.},{"encode_lag_delta",0.},{"encode_lag_pct",0.},
   {"network_total_delta",60.},{"network_drop_delta",n>=8?1.:0.},{"network_drop_pct",n>=8?1.67:0.},
   {"bitrate_kbps",n>=8?3900.:6050.},{"target_kbps",6000.},{"obs_cpu_pct",n>=8?24.:18.},{"system_cpu_pct",n>=8?88.:61.},
   {"gpu_3d_pct",n>=8?96.:68.},{"disk_active_pct",n>=8?96.:24.},{"disk_read_mbps",42.},{"disk_write_mbps",n>=8?120.:25.},{"disk_queue_depth",n>=8?6.:.2},{"disk_latency_ms",n>=8?55.:3.},{"ram_load_pct",n>=8?94.:62.},{"ram_available_gib",n>=8?1.3:12.},{"ram_total_gib",32.},{"ram_commit_pct",n>=8?95.:62.},{"ram_commit_total_gib",n>=8?45.6:29.76},{"ram_commit_limit_gib",48.},{"ram_page_reads_per_sec",n>=8?150.:1.},{"audio_sample_rate_hz",48000.},{"audio_buffer_ms",QJsonValue::Null},{"temperature_c",QJsonValue::Null}};
  row.unavailable={{"audio_buffer_ms",QString::fromUtf8("Текущая заполненность буфера недоступна.")},{"temperature_c",QString::fromUtf8("Нет надёжного датчика.")}};
  if(n==8)row.events<<QString::fromUtf8("Демонстрационное событие — изменение нагрузки (не реальные данные OBS).");
  s.append(row);e.evaluate(row,s.metadata);live.append(row);liveRules.evaluate(row,live.metadata);
 }
 s.finish(QString::fromUtf8("Синтетический пример, не диагностика пользователя"),12000);
 s.endedUtc=QDateTime::fromString("2026-01-01T12:00:12Z",Qt::ISODate);
 for(auto ext:{QStringLiteral("json"),QStringLiteral("html"),QStringLiteral("txt")}){
  QString err;if(!saveReport(QDir(QString::fromLocal8Bit(argv[1])).filePath("example-report."+ext),ext,s,e.findings(),err))return 2;
  if(!saveReport(QDir(QString::fromLocal8Bit(argv[1])).filePath("example-live-report."+ext),ext,live,liveRules.liveFindings(live.elapsedMs),err))return 3;
 }
 return 0;
}

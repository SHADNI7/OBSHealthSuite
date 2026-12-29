#include "model.h"
#include "rules.h"
#include "report.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <iostream>
using namespace doctor;
#define CHECK(expr) do{if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<": " #expr <<"\n";return 1;}}while(0)
static bool has(const QVector<Finding>& list,QString id,Severity severity){
 for(const auto &f:list)if(f.id==id&&f.severity==severity)return true;return false;
}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 CHECK(normalize({-3,"unsafe"}).minutes==10&&normalize({0,"stress"}).mode=="stress");
 RuleEngine rules;Sample missing;missing.elapsedMs=1000;
 missing.values={{"fps",QJsonValue::Null},{"network_drop_pct",QJsonValue::Null},{"temperature_c",QJsonValue::Null},{"audio_buffer_ms",QJsonValue::Null}};
 missing.unavailable={{"fps","not available"},{"temperature_c","no sensor"}};
 rules.evaluate(missing,{});CHECK(rules.findings().isEmpty());
 Session session;session.begin({5,"stream"},{{"obs_version","33.0.3"},{"scene","<test scene>"}});
 session.append(missing);CHECK(rating(session,rules.findings()).contains(QString::fromUtf8("Недостаточно")));
 Sample actual;actual.elapsedMs=2000;
 actual.values={{"fps",52.},{"frame_ms_max",120.},{"fps_1low",35.},{"render_total_delta",100.},{"render_lag_delta",4.},{"render_lag_pct",4.},
   {"encode_total_delta",100.},{"encode_lag_delta",2.},{"encode_lag_pct",2.},{"network_total_delta",100.},{"network_drop_delta",5.},{"network_drop_pct",5.},
   {"bitrate_kbps",2000.},{"target_kbps",6000.},{"congestion_pct",85.},{"reconnecting",1.},{"obs_cpu_pct",90.},{"system_cpu_pct",98.},
   {"gpu_3d_pct",98.},{"gpu_encode_pct",96.},{"audio_sample_rate_hz",44100.},{"mic_peak_dbfs",-.05},{"mic_clip_active",1.},{"mic_clip_events",1.}};
 actual.events<<"<script>alert(1)</script>";
 for(int i=0;i<3;i++){actual.elapsedMs=2000+i*1000;rules.evaluate(actual,{{"configured_fps",60.}});session.append(actual);}
 auto f=rules.findings();
 CHECK(has(f,"render_lag",Severity::Critical)&&has(f,"encode_lag",Severity::Warning)&&has(f,"network_drops",Severity::Critical));
 CHECK(has(f,"bitrate_low",Severity::Critical)&&has(f,"congestion",Severity::Critical)&&has(f,"reconnect",Severity::Critical));
 CHECK(has(f,"system_cpu_high",Severity::Critical)&&has(f,"obs_cpu_high",Severity::Warning)&&has(f,"mic_clip",Severity::Warning));
 CHECK(!has(f,"audio_rate",Severity::Info)&&!has(f,"audio_drop",Severity::Warning)&&!has(f,"temperature",Severity::Critical));
 for(const auto &item:f)if(item.id=="mic_clip")CHECK(item.count==1);
 for(auto x:f)CHECK(!x.observed.isEmpty()&&!x.cause.isEmpty()&&!x.check.isEmpty()&&!x.action.isEmpty()&&!x.risk.isEmpty()&&x.count>0);
 rules.evaluate(missing,{});CHECK(rules.active().isEmpty());CHECK(!rules.findings().isEmpty());
 session.finish("manual",4000);
 auto report=reportJson(session,f);
 CHECK(report["schema_version"].toInt()==1&&report["raw_samples"].toArray().size()==4);
 CHECK(report["summary"].toObject()["fps"].toObject()["valid_count"].toInt()==3);
 CHECK(report["summary"].toObject()["fps"].toObject()["missing_count"].toInt()==1);
 CHECK(report["summary"].toObject()["temperature_c"].toObject()["avg"].isNull());
 CHECK(report["session_totals"].toObject()["render_loss_pct"].toDouble()==4.);
 CHECK(report["session_totals"].toObject()["mic_clip_events"].toDouble()==1.);
 CHECK(!report["summary"].toObject().contains("audio_buffer_ms")&&!report["summary"].toObject().contains("audio_sample_rate_hz"));
 CHECK(!report["raw_samples"].toArray().last().toObject()["values"].toObject().contains("audio_sample_rate_hz"));
 CHECK(report["session_totals"].toObject()["network_loss_pct"].toDouble()==5.);
 auto html=reportHtml(report);CHECK(!html.contains("<script>")&&html.contains("&lt;script&gt;")&&html.contains("&lt;test scene&gt;"));
 QTemporaryDir tmp;CHECK(tmp.isValid());
 for(QString ext:{"json","html","txt"}){
  QString err,path=tmp.filePath("report."+ext);
  CHECK(saveReport(path,ext,session,f,err));
  QFile file(path);CHECK(file.open(QIODevice::ReadOnly)&&file.size()>100);
  if(ext=="json"){auto doc=QJsonDocument::fromJson(file.readAll());CHECK(doc.isObject()&&doc.object()["schema_version"].toInt()==1);}
 }
 QString err;CHECK(!saveReport(tmp.filePath("unsupported"),"binary",session,f,err));
 // A long manual observation remains bounded while aggregate count is complete.
 Session longTest;longTest.begin({0,"obs"},{});
 Sample value;value.values={{"fps",60.}};
 for(int n=0;n<rawLimit+7;++n){value.elapsedMs=qint64(n)*1000;longTest.append(value);}
 CHECK(longTest.recent.size()==120&&longTest.omitted()==7&&longTest.totalSamples==quint64(rawLimit+7));
 CHECK(longTest.rawJson().size()==rawLimit&&longTest.rawJson().first().toObject()["elapsed_ms"].toDouble()==7000);
 CHECK(longTest.summary()["fps"].toObject()["valid_count"].toInt()==rawLimit+7);
 std::cout<<"PASS doctor core: thresholds, consecutive bitrate evidence, severity, missing data, no stale active alert, session totals, escaped reports, local export, bounded 10800 samples & 120 UI history\n";
 return 0;
}

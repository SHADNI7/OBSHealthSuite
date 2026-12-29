#include "model.h"
#include "rules.h"
#include "report.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <iostream>
using namespace doctor;
#define CHECK(expr) do{if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<": " #expr << "\n";return 1;}}while(0)
static std::optional<Finding> find(const QVector<Finding>& values,const QString &id){
 for(auto f:values)if(f.id==id)return f;return std::nullopt;
}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 // Same parser as readProfile: old V1.0 JSON lacks all V1.1 preferences.
 auto old=settingsFromJson({{"minutes",15},{"mode","record"}});
 CHECK(old.minutes==15&&old.mode=="record"&&old.compact&&!old.live&&old.theme=="cyan"&&old.fontFamily.isEmpty()&&old.fontPointSize==10);
 auto defaults=settingsFromJson({});CHECK(defaults.minutes==10&&defaults.mode=="obs"&&defaults.compact&&!defaults.live);
 Settings pref;pref.minutes=30;pref.mode="stream";pref.compact=false;pref.live=true;pref.theme="violet";pref.fontFamily="Segoe UI";pref.fontPointSize=16;
 auto round=settingsFromJson(settingsJson(pref));
 CHECK(round.minutes==30&&round.mode=="stream"&&!round.compact&&round.live&&round.theme=="violet"&&round.fontFamily=="Segoe UI"&&round.fontPointSize==16);
 for(QString theme:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"}){auto q=pref;q.theme=theme;CHECK(normalize(q).theme==theme&&settingsFromJson(settingsJson(q)).theme==theme);}
 auto malformed=settingsFromJson({{"mode","unknown"},{"minutes",-1},{"compact","bad"},{"live",1},{"theme","bad"},{"fontFamily","A\nB"},{"fontPointSize","bad"}});
 CHECK(malformed.mode=="obs"&&malformed.minutes==10&&malformed.compact&&!malformed.live&&malformed.theme=="cyan"&&malformed.fontFamily.isEmpty()&&malformed.fontPointSize==10);
 auto q=pref;q.fontFamily=QString(129,'x');q.fontPointSize=100;CHECK(normalize(q).fontFamily.isEmpty()&&normalize(q).fontPointSize==20);q.fontPointSize=0;CHECK(normalize(q).fontPointSize==10);
 auto reset=resetAppearance(pref);CHECK(reset.compact&&reset.theme=="cyan"&&reset.fontFamily.isEmpty()&&reset.fontPointSize==10&&reset.minutes==30&&reset.mode=="stream"&&reset.live);
 pref.micSourceUuid="local-private-mic-uuid";CHECK(!settingsJson(pref).contains("micSourceUuid"));
 CHECK(settingsFromJson({{"micSourceUuid","local-private-mic-uuid"}}).micSourceUuid==pref.micSourceUuid);
 CHECK(settingsFromJson({{"micSourceUuid",QString(129,'x')}}).micSourceUuid.isEmpty());
 Session live;live.begin(pref,{{"scene","<test scene>"}},true);
 CHECK(live.liveMonitoring&&live.rawSampleLimit()==liveRawLimit&&live.settings.live&&live.settings.minutes==0&&live.settings.mode=="obs"&&live.settings.theme=="violet");
 Sample sample;sample.values={{"fps",60.},{"frame_ms_avg",16.7},{"render_total_delta",100.},{"render_lag_delta",4.}};
 for(int n=0;n<500;n++){sample.elapsedMs=qint64(n)*liveSampleIntervalMs;live.append(sample);}
 CHECK(live.totalSamples==500&&live.recent.size()==120&&live.rawJson().size()==120&&live.omitted()==380);
 CHECK(live.rawJson().first().toObject()["elapsed_ms"].toDouble()==380000.);
 CHECK(live.summary()["fps"].toObject()["valid_count"].toInt()==500);
 auto report=reportJson(live,{});CHECK(!QJsonDocument(report).toJson().contains("local-private-mic-uuid"));
 CHECK(report["coverage"].toObject()["total_groups"].toInt()==9&&report["methods"].toObject().contains("system_network_scope")&&report["session_type"].toString()=="live_monitoring"&&report["live_monitoring"].toBool()&&report["session_status"].toString()=="active");
 CHECK(report["raw_sample_limit"].toInt()==180&&report["raw_window_ms"].toInt()==120000&&report["raw_samples_scope"].toString()=="rolling_last_120_seconds"&&report["summary_scope"].toString()=="since_live_activation"&&report["findings_scope"].toString()=="recent_25_seconds");
 CHECK(report["settings"].toObject()["mode"].toString()=="obs"&&report["settings"].toObject()["minutes"].toInt()==0&&report["settings"].toObject()["live"].toBool()&&report["settings"].toObject()["sample_interval_ms"].toInt()==1000);
 CHECK(report["summary"].toObject()["fps"].toObject()["valid_count"].toInt()==500&&report["session_totals"].toObject()["render_loss_pct"].toDouble()==4.);
 CHECK(reportText(report).contains(QString::fromUtf8("МОНИТОРИНГ В РЕАЛЬНОМ ВРЕМЕНИ"))&&reportHtml(report).contains("&lt;test scene&gt;"));
 live.finish("off",499*liveSampleIntervalMs);CHECK(reportJson(live,{})["session_status"].toString()=="finished");
 // Formal mode retains prior 3h raw cap/summary and actual preference duration.
 Session formal;formal.begin(pref,{},false);
 CHECK(!formal.liveMonitoring&&formal.rawSampleLimit()==10800&&!formal.settings.live&&formal.settings.mode=="stream"&&formal.settings.minutes==30);
 for(int n=0;n<rawLimit+2;n++){sample.elapsedMs=qint64(n)*1000;formal.append(sample);}
 auto fr=reportJson(formal,{});
 CHECK(fr["session_type"].toString()=="formal_test"&&fr["raw_sample_limit"].toInt()==10800&&fr["raw_window_ms"].isNull()&&fr["settings"].toObject()["sample_interval_ms"].toInt()==1000&&fr["summary_scope"].toString()=="entire_formal_test");
 CHECK(fr["raw_samples"].toArray().size()==10800&&formal.omitted()==2&&formal.summary()["fps"].toObject()["valid_count"].toInt()==10802);
 CHECK(reportText(fr).contains(QString::fromUtf8("ТЕСТОВЫЙ ОТЧЁТ")));
 // Gaps and very fast samples still obey the actual 120s horizon and hard bound.
 Session jitter;jitter.begin(pref,{},true);
 for(int n=0;n<250;++n){sample.elapsedMs=qint64(n)*300;jitter.append(sample);}
 CHECK(jitter.recent.size()==180&&jitter.rawJson().size()==180&&jitter.omitted()==70);
 sample.elapsedMs=250000;jitter.append(sample);
 CHECK(jitter.recent.size()==1&&jitter.rawJson().size()==1&&jitter.omitted()==250);
 jitter.finish("late stop",400000);
 CHECK(jitter.recent.isEmpty()&&jitter.rawJson().isEmpty()&&jitter.omitted()==251);
 CHECK(jitter.summary()["fps"].toObject()["valid_count"].toInt()==251);
 // At 700ms sustained evidence requires four observations, not three.
 RuleEngine cadence;Sample slow;slow.values={{"bitrate_kbps",2000.},{"target_kbps",6000.},{"disk_active_pct",99.},{"disk_queue_depth",8.},{"disk_latency_ms",80.},{"disk_write_mbps",50.},{"ram_load_pct",99.},{"ram_available_gib",.5},{"ram_total_gib",32.}};
 for(int n=0;n<3;++n){slow.elapsedMs=700*(n+1);cadence.evaluate(slow,{});CHECK(!find(cadence.active(),"bitrate_low"));}
 slow.elapsedMs=2800;cadence.evaluate(slow,{});CHECK(find(cadence.active(),"bitrate_low"));
 slow.elapsedMs=8000;cadence.evaluate(slow,{});CHECK(!find(cadence.active(),"bitrate_low"));
 slow.values["bitrate_kbps"]=QJsonValue::Null;slow.elapsedMs=8700;cadence.evaluate(slow,{});CHECK(!find(cadence.active(),"bitrate_low"));
 cadence.clear();slow.values={{"target_kbps",6000.}};
 for(int n=0;n<10;++n){slow.elapsedMs=700*n;slow.values["bitrate_kbps"]=n%2?1000.:6000.;cadence.evaluate(slow,{});CHECK(!find(cadence.active(),"bitrate_variation"));}
 slow.elapsedMs=7000;slow.values["bitrate_kbps"]=6000.;cadence.evaluate(slow,{});CHECK(find(cadence.active(),"bitrate_variation"));
 cadence.clear();slow.values={{"system_gpu_pct",99.}};cadence.evaluate(slow,{},MetricGpu);CHECK(find(cadence.active(),"system_gpu_high"));
 cadence.evaluate(slow,{},MetricCpu);CHECK(!find(cadence.active(),"system_gpu_high"));
 // Independent valid totals must not dilute loss ratios when one counter is N/A.
 Session mixed;mixed.begin(pref,{},true);
 Sample paired;paired.elapsedMs=1000;paired.values={{"network_total_delta",100.},{"network_drop_delta",4.}};mixed.append(paired);
 paired.elapsedMs=2000;paired.values={{"network_total_delta",1000.},{"network_drop_delta",QJsonValue::Null}};mixed.append(paired);
 auto loss=reportJson(mixed,{})["session_totals"].toObject();
 CHECK(loss["network_total"].toDouble()==1100.&&loss["network_loss_pct"].toDouble()==4.&&loss["network_paired_total"].toDouble()==100.);
 // Latest severity for live/current; historical peak still retained for tests.
 RuleEngine engine;Sample evidence;evidence.elapsedMs=1000;evidence.values={{"render_total_delta",100.},{"render_lag_pct",5.}};
 engine.evaluate(evidence,{});CHECK(find(engine.active(),"render_lag")->severity==Severity::Critical);
 evidence.elapsedMs=2000;evidence.values["render_lag_pct"]=2.;
 engine.evaluate(evidence,{});auto active=find(engine.active(),"render_lag"),historical=find(engine.findings(),"render_lag");
 CHECK(active&&active->severity==Severity::Warning&&historical&&historical->severity==Severity::Critical&&historical->count==2);
 auto recent=find(engine.liveFindings(2000),"render_lag");CHECK(recent&&recent->severity==Severity::Warning&&recent->count==2&&recent->lastSeenMs==2000);
 evidence.elapsedMs=26000;evidence.values["render_lag_pct"]=0.;engine.evaluate(evidence,{});CHECK(engine.active().isEmpty());
 recent=find(engine.liveFindings(27000),"render_lag");CHECK(recent&&recent->count==1&&recent->severity==Severity::Warning);
 CHECK(engine.liveFindings(27001).isEmpty()&&!engine.findings().isEmpty());
 // A live report defensively excludes expired findings even if accidentally
 // supplied all-test history; valid live caller passes liveFindings().
 Session expire;expire.begin(pref,{},true);Sample end;end.elapsedMs=27001;expire.append(end);
 CHECK(reportJson(expire,engine.findings())["findings"].toArray().isEmpty());
 engine.clear();CHECK(engine.active().isEmpty()&&engine.liveFindings(0).isEmpty()&&engine.findings().isEmpty());
 evidence.values["render_lag_pct"]=2.;
 for(int n=0;n<100;n++){evidence.elapsedMs=qint64(n)*1000;engine.evaluate(evidence,{});}
 recent=find(engine.liveFindings(99000),"render_lag");CHECK(recent&&recent->count==26&&find(engine.findings(),"render_lag")->count==100);
 // Dynamic event IDs and per-observation advice bounded.
 engine.clear();for(int n=0;n<200;++n){Sample e;e.elapsedMs=qint64(n)*1000;e.events<<QString("Event %1").arg(n);engine.evaluate(e,{});}
 CHECK(engine.findings().size()<=65&&engine.liveFindings(199000).size()<=65);
 Sample spam;spam.elapsedMs=200000;for(int n=0;n<500;++n)spam.events<<QString("Other %1").arg(n);engine.evaluate(spam,{});
 CHECK(engine.active().size()<=32&&engine.findings().size()<=65&&engine.liveFindings(226000).isEmpty());
 // Three report formats are local and clearly distinguish monitoring from test.
 QTemporaryDir tmp;CHECK(tmp.isValid());
 for(QString ext:{"json","txt","html"}){
  QString error,path=tmp.filePath("live."+ext);
  CHECK(saveReport(path,ext,live,{},error));QFile f(path);CHECK(f.open(QIODevice::ReadOnly));
  auto bytes=f.readAll();CHECK(!bytes.isEmpty());
  if(ext=="json"){auto o=QJsonDocument::fromJson(bytes).object();CHECK(o["session_type"].toString()=="live_monitoring"&&o["summary_scope"].toString()=="since_live_activation");}
  else CHECK(QString::fromUtf8(bytes).contains(QString::fromUtf8("МОНИТОРИНГ В РЕАЛЬНОМ ВРЕМЕНИ")));
 }
 std::cout<<"PASS V1.1 old profile defaults, appearance roundtrip and reset-only presentation, live 1000ms/120second raw horizon (180 cap)/lifetime aggregate, formal raw10800, actual live obs/0 scope, paired loss ratio, recent severity/expiry/counts, bounded events and JSON/TXT/HTML distinction.\n";
 return 0;
}

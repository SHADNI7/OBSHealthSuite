#include "model.h"
#include "rules.h"
#include "report.h"
#include <QCoreApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static bool has(const QVector<Finding>& list,const QString&id){for(const auto &f:list)if(f.id==id)return true;return false;}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 RuleEngine e;Sample busy;busy.values={{"disk_active_pct",96.},{"disk_latency_ms",55.},{"disk_read_mbps",60.},{"disk_write_mbps",30.},{"disk_queue_depth",4.},{"ram_load_pct",94.},{"ram_available_gib",1.3},{"ram_total_gib",32.},{"ram_commit_pct",96.},{"ram_page_reads_per_sec",150.}};
 const quint32 selected=MetricDisk|MetricRam;
 busy.elapsedMs=1000;e.evaluate(busy,{},selected);CHECK(e.findings().isEmpty());
 busy.elapsedMs=2000;e.evaluate(busy,{},selected);CHECK(e.findings().isEmpty());
 busy.elapsedMs=3000;e.evaluate(busy,{},selected);CHECK(has(e.active(),"disk_busy")&&has(e.active(),"disk_latency")&&has(e.active(),"ram_pressure")&&has(e.active(),"ram_commit_pressure"));
 // Toggle selection on a new scope: stale evidence/rules are cleared.
 busy.elapsedMs=4000;e.evaluate(busy,{},MetricDisk);CHECK(e.findings().isEmpty());
 busy.elapsedMs=5000;e.evaluate(busy,{},MetricDisk);
 busy.elapsedMs=6000;e.evaluate(busy,{},MetricDisk);CHECK(has(e.active(),"disk_busy")&&!has(e.active(),"ram_pressure"));
 // Missing value breaks consecutive evidence, even if a gap was short.
 e.clear();busy.elapsedMs=1000;e.evaluate(busy,{},selected);busy.elapsedMs=2000;e.evaluate(busy,{},selected);
 Sample missing;missing.elapsedMs=3000;missing.values={{"disk_active_pct",QJsonValue::Null},{"ram_load_pct",QJsonValue::Null}};e.evaluate(missing,{},selected);CHECK(e.findings().isEmpty());
 busy.elapsedMs=4000;e.evaluate(busy,{},selected);busy.elapsedMs=5000;e.evaluate(busy,{},selected);CHECK(e.findings().isEmpty());
 busy.elapsedMs=12000;e.evaluate(busy,{},selected);CHECK(e.findings().isEmpty()); // discontinuity resets
 // High latency without measured I/O is not enough.
 Sample idleLatency;idleLatency.values={{"disk_latency_ms",100.},{"disk_read_mbps",0.},{"disk_write_mbps",0.}};
 for(int i=1;i<=5;++i){idleLatency.elapsedMs=i*1000;e.evaluate(idleLatency,{},MetricDisk);}
 CHECK(!has(e.findings(),"disk_latency"));
 // Missing free RAM alone cannot prove physical pressure; commit distinct.
 e.clear();Sample ramOnly;ramOnly.values={{"ram_load_pct",98.},{"ram_commit_pct",95.}};
 for(int i=1;i<=3;++i){ramOnly.elapsedMs=i*1000;e.evaluate(ramOnly,{},MetricRam);}
 CHECK(!has(e.findings(),"ram_pressure")&&has(e.findings(),"ram_commit_pressure"));
 // Selected-only report coverage and additive keys.
 Settings s;s.enabledMetrics=selected;Session session;session.begin(s,{},false);
 for(int i=1;i<=12;++i){busy.elapsedMs=i*1000;session.append(busy);}
 auto report=reportJson(session,{});auto cov=report["coverage"].toObject();
 CHECK(cov["selected_groups"]==2&&cov["total_groups"]==9&&cov["latest_measured_groups"]==2);
 CHECK(report["methods"].toObject().contains("disk_scope")&&report["methods"].toObject().contains("ram_scope"));
 CHECK(report["summary"].toObject().contains("ram_load_pct"));
 CHECK(std::abs(giBToGB(32.0)-34.359738368)<1e-9);
 CHECK(std::abs(humanMetricValue("ram_available_gib",1.3)-1.3958643712)<1e-9);
 CHECK(humanMetricValue("ram_load_pct",94.)==94.);
 CHECK(report["summary"].toObject()["ram_total_gib"].toObject()["avg"].toDouble()==32.);
 CHECK(report["raw_samples"].toArray().first().toObject()["values"].toObject()["ram_total_gib"].toDouble()==32.);
 const QString humanReport=reportText(report);
 CHECK(humanReport.contains(QString::fromUtf8("Всего RAM, ГБ: 34.3597384")));
 CHECK(humanReport.contains(QString::fromUtf8("поля *_gib сохраняют двоичные GiB")));

 auto filtered=filterDisabledMetrics(busy,MetricAudio);CHECK(!metric(filtered,"disk_active_pct")&&!metric(filtered,"ram_load_pct"));
 std::cout<<"PASS Disk/RAM sustained 3 samples, missing/gap reset, disabled rule suppression, latency only with I/O, commit vs physical RAM, nine-group report coverage, decimal GB display and raw GiB preservation\n";
}

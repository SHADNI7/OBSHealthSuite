#include "comparison.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QTemporaryDir>
#include <QtCore/QFile>
#include <iostream>
using namespace doctor;
static int fails=0;
static void check(bool ok,const char *label){if(!ok){++fails;std::cerr<<"FAIL "<<label<<"\n";}}
static QDateTime start(int offset=0){return QDateTime::fromString("2026-01-02T03:04:05.000Z",Qt::ISODateWithMs).addSecs(offset);}
static QJsonObject make(Settings st={},QString scope="stream-active",int interval=1000,int offset=0){
 ComparisonAccumulator a;a.reset(st,scope,interval,start(offset));
 Sample first;first.elapsedMs=1000;first.values={{"fps",60.},{"render_total_delta",60.},{"render_lag_delta",0.},{"system_cpu_pct",30.},{"bitrate_kbps",6000.}};
 a.observe(first);
 Sample second;second.elapsedMs=2000;second.values={{"fps",30.},{"render_total_delta",40.},{"render_lag_delta",4.},{"system_cpu_pct",70.},{"bitrate_kbps",4000.}};
 a.observe(second);
 Sample unmatched;unmatched.elapsedMs=3000;unmatched.values={{"render_total_delta",900.},{"fps",QJsonValue::Null},{"network_total_delta",20.},{"network_drop_delta",21.}};
 a.observe(unmatched);a.observe(unmatched); // duplicate timestamp
 return a.snapshot(3000,true);
}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 Settings st;st.mode="stream";st.live=true;auto s=make(st);
 check(s.value("observations").toInt()==3,"duplicate timestamp not counted");
 auto fps=s.value("metrics").toObject().value("fps").toObject();
 check(fps.value("valid").toInt()==2&&fps.value("missing").toInt()==1,"missing versus zero");
 check(std::abs(fps.value("avg").toDouble()-45.)<1e-8,"mean");
 check(fps.value("p95").isNull(),"insufficient samples for p95");
 auto render=s.value("loss").toObject().value("render").toObject();
 check(render.value("total").toDouble()==100.&&render.value("lost").toDouble()==4.&&render.value("pct").toDouble()==4.,"paired ratio not average or unmatched sum");
 check(render.value("valid").toInt()==2&&render.value("missing").toInt()==1,"paired coverage");
 check(s.value("loss").toObject().value("network").toObject().value("pct").isNull(),"invalid numerator unavailable");
 auto current=make(st,"stream-active",1000,60);
 check(compareSummaries(current,s).contains("4.00% (4/100)")&&compareSummaries(current,s).contains("p95"),"human comparison ratio and estimate");
 check(compareSummaries(make(st,"stream-partial",1000,60),s).contains("недоступно"),"scope mismatch");
 check(compareSummaries(make(st,"observation-partial",1000,60),make(st,"observation-partial")).contains("Частичные наблюдения"),"partial observation label");
 check(compareSummaries(make(st,"stream-partial",1000,60),make(st,"stream-partial")).contains("Частичные эфиры"),"partial stream label");
 check(compareSummaries(make(st,"observation-partial",1000,60),make(st,"observation")).contains("недоступно"),"partial/full mismatch");
 check(compareSummaries(make(st,"stream-active",2000,60),s).contains("недоступно"),"interval mismatch");
 Settings other=st;other.mode="record";
 check(compareSummaries(make(other,"stream-active",1000,60),s).contains("недоступно"),"mode mismatch");
 other=st;other.live=false;
 check(compareSummaries(make(other,"stream-active",1000,60),s).contains("недоступно"),"live mismatch");
 other=st;other.enabledMetrics=MetricFps;
 check(compareSummaries(make(other,"stream-active",1000,60),s).contains("недоступно"),"metric mask mismatch");
 check(make(other).value("loss").toObject().value("render").toObject().value("pct").isNull(),"disabled drops ignored");
 check(compareSummaries(s,s).contains("совпадают"),"self comparison refused");
 check(compareSummaries({},s).contains("Недостаточно"),"empty data");
 check(compareSummaries(current,{}).contains("Нет предыдущего"),"missing prior");
 {
  ComparisonAccumulator a;a.reset(st,"observation",1000,start());
  for(int n=0;n<100000;n++){Sample t;t.elapsedMs=n*1000LL;t.values={{"fps",double(n%100)},{"system_cpu_pct",0.}};a.observe(t);}
  auto snap=a.snapshot(100000000,true);
  check(snap.value("observations").toDouble()==100000.,"large long-running observation");
  auto dist=snap.value("metrics").toObject().value("fps").toObject();check(dist.value("p95").toDouble()>=90.&&dist.value("p95").toDouble()<=99.,"bounded estimated long-session percentile");
  check(QJsonDocument(snap).toJson(QJsonDocument::Compact).size()<5000,"bounded output size");
  auto cpu=snap.value("metrics").toObject().value("system_cpu_pct").toObject();
  check(cpu.value("avg").isDouble()&&cpu.value("avg").toDouble()==0.&&cpu.value("p95").toDouble()==0.,"measured zero preserved");
  check(snap.value("metrics").toObject().value("system_gpu_pct").toObject().value("avg").isNull(),"unavailable is null");
 }
 QTemporaryDir tmp;check(tmp.isValid(),"temporary dir");
 const auto path=tmp.filePath("local/history.json");
 ComparisonStore store(path);QString err;
 check(store.load(&err),"initial missing file");
 const auto p1=comparisonProfileHash("Private Profile One"),p2=comparisonProfileHash("Profile Two");
 check(p1.size()==64&&p1!=p2&&comparisonProfileHash("").isEmpty(),"profile hashing/empty");
 auto hostile=s;hostile["metadata"]=QJsonObject{{"secret","very-private-stream-key"}};hostile["url"]="https://example.invalid/secret";auto badMetrics=hostile.value("metrics").toObject();auto f=badMetrics.value("fps").toObject();f["path"]="C:/Example/TestFolder";badMetrics["fps"]=f;hostile["metrics"]=badMetrics;
 check(store.save(p1,hostile,&err),"save first completed");
 check(store.save(p2,s,&err),"save independent profile");
 check(store.previous(p1,current).value("observations").toInt()==3,"select compatible baseline");
 check(store.previous(p1,make(st,"stream-partial",1000,60)).isEmpty(),"no cross-scope baseline");
 check(store.previous("",current).isEmpty(),"no anonymous baseline");
 auto active=current;active["completed"]=false;
 check(!store.save(p1,active,&err),"reject active");
 ComparisonAccumulator empty;empty.reset(st,"stream-active",1000,start());check(!store.save(p1,empty.snapshot(0,true),&err),"reject no samples");
 check(!store.save("",s,&err),"reject empty profile");
 QFile file(path);check(file.open(QIODevice::ReadOnly),"read persisted");auto raw=file.readAll();file.close();
 check(!raw.contains("Private Profile One")&&!raw.contains("very-private-stream-key")&&!raw.contains("example.invalid")&&!raw.contains("C:/Example/TestFolder"),"no private metadata or profile names persisted");
 ComparisonStore reload(path);check(reload.load(&err),"reload");
 check(reload.previous(p1,current)==store.previous(p1,current),"round trip");
 check(reload.clearProfile(p1,&err)&&reload.previous(p1,current).isEmpty()&&!reload.previous(p2,current).isEmpty(),"clear only current profile");
 check(reload.save(p2,current,&err),"replace previous compatible context");
 check(reload.previous(p2,current).value("started_utc")==current.value("started_utc"),"latest same context");
 check(!reload.save(p2,s,&err),"out-of-order older observation cannot replace latest");
 for(int n=0;n<80;++n)check(reload.save(comparisonProfileHash(QString::number(n)),s,&err),"bounded entry write");
 check(reload.previous(p2,current).isEmpty(),"oldest evicted");
 check(file.open(QIODevice::ReadOnly),"bounded persisted file");auto parsed=QJsonDocument::fromJson(file.readAll());file.close();
 check(parsed.object().value("entries").toArray().size()==comparison_detail::maxEntries,"bounded 32 entries");
 check(file.open(QIODevice::WriteOnly|QIODevice::Truncate),"inject malformed");
 file.write("{bad json");file.close();
 check(!reload.load(&err)&&!err.isEmpty(),"malformed read fails honestly");
 check(!reload.save(p2,s,&err),"malformed file not overwritten");
 check(file.open(QIODevice::ReadOnly)&&file.readAll()=="{bad json","original malformed unchanged");file.close();
 std::cout<<"comparison "<<(fails?"FAILED":"PASS")<<" (bounded distribution, paired ratio, scope, profile isolation, atomic persistence)\n";
 return fails?1:0;
}

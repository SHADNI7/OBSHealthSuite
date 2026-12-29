#include "popout_monitor.h"
#include <QApplication>
#include <QScrollBar>
#include <QDialogButtonBox>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(int n=12){while(n--)QApplication::processEvents();}
static int idx(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return int(n);return -1;}
static quint64 maskFor(const QVector<int> &ids){quint64 mask=0;for(int n:ids)if(n>=0)mask|=favoriteBit(size_t(n));return mask;}
struct Dims{int h=0,header=0,ratio=0,plot=0,w=0,cols=0;};
static Dims dims(QWidget &window,bool po){Dims d;QSet<int> lefts;for(auto *c:window.findChildren<QFrame*>(po?"doctorPopoutCard":"doctorMetric"))if(c->isVisible()){
 const auto *mc=po?nullptr:dynamic_cast<ui_detail::MetricCard*>(c);auto *h=po?c->findChild<QWidget*>("doctorPopoutHeader"):mc?mc->compactDragHandle():nullptr;auto *r=po?c->findChild<QWidget*>("doctorPopoutRatioSlot"):c->findChild<QLabel*>("metricFrameRatio");if(!po&&(!r||!r->isVisible()))r=c->findChild<QWidget*>("doctorCompactRatioSpacer");auto *g=c->findChild<QWidget*>("doctorSparkGraph");if(!h||!g)return {};
 const int rh=r&&r->isVisible()?r->height():0;
 if(d.h==0){d.h=c->height();d.header=h->height();d.ratio=rh;d.plot=g->height();d.w=c->width();}
 else if(d.h!=c->height()||d.header!=h->height()||d.ratio!=rh||d.plot!=g->height())return {};
 lefts.insert(c->mapTo(&window,QPoint()).x());
 }d.cols=lefts.size();return d;}
static void coherentRatios(Sample &x){const char *passed[]={"render_frames_passed","encode_frames_passed","network_frames_passed"},*lost[]={"render_frames_missed","encode_frames_skipped","network_frames_dropped"},*pct[]={"render_lag_observed_pct","encode_lag_observed_pct","network_drop_observed_pct"};for(int n=0;n<3;++n){x.values.remove(pct[n]);const auto a=doctor::metric(x,passed[n]),b=doctor::metric(x,lost[n]);if(a&&b&&*a+*b>0.)x.values[pct[n]]=100.*(*b)/(*a+*b);}}
static Sample sample(int n){Sample x;x.elapsedMs=qint64(n+1)*1000;x.values={{"bitrate_kbps",6240.},{"record_bitrate_kbps",8030.},{"render_lag_pct",0.},{"encode_lag_pct",.02},{"network_drop_pct",.12},{"render_lag_observed_pct",.03},{"encode_lag_observed_pct",.06},{"network_drop_observed_pct",.01},{"system_net_down_mbps",52.3},{"fps",59.9},{"system_cpu_pct",34.2},{"system_gpu_pct",59.3},{"mic_peak_dbfs",-6.4},{"render_frames_passed",12000.},{"render_frames_missed",0.},{"encode_frames_passed",11997.},{"encode_frames_skipped",3.},{"network_frames_passed",11985.},{"network_frames_dropped",15.}};coherentRatios(x);return x;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.setAttribute(Qt::WA_DontShowOnScreen,true);dock.resize(564,1002);dock.show();PopoutMonitor pop;pop.setAttribute(Qt::WA_DontShowOnScreen,true);settle();
 QVector<int> chosen={idx("bitrate_kbps"),idx("record_bitrate_kbps"),idx("render_lag_pct"),idx("encode_lag_pct"),idx("network_drop_pct"),idx("render_lag_observed_pct"),idx("encode_lag_observed_pct"),idx("network_drop_observed_pct"),idx("system_net_down_mbps"),idx("fps"),idx("system_cpu_pct"),idx("system_gpu_pct"),idx("mic_peak_dbfs")};for(int n:chosen)CHECK(n>=0);
 Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;s.fontPointSize=13;s.compactMetrics=maskFor(chosen);s.compactOrder=chosen;s.popoutMetrics=s.compactMetrics;s.popoutOrder=chosen;s.popoutW=360;s.popoutH=720;
 s=normalize(s);dock.setSettings(s);pop.setSettings(s);dock.setMeasuredMetrics(MetricAll);dock.setLiveMonitoring(true);pop.openMonitor();settle();
 QVector<Sample> samples;for(int n=0;n<120;++n){auto x=sample(n);x.values["bitrate_kbps"]=6200.+80*std::sin(n*.12);x.values["fps"]=59.9+std::sin(n*.16);x.values["system_net_down_mbps"]=52.3+7*std::sin(n*.18);samples<<x;}dock.updateView(samples,{},120000,0);pop.updateSamples(samples,MetricAll,true);settle();
 const auto out=qEnvironmentVariable("DOCTOR_DENSITY_SCREENSHOTS");const auto prefix=qEnvironmentVariable("DOCTOR_DENSITY_PREFIX","After");
 for(int pt:{10,13,16,20}){s.fontPointSize=pt;dock.setSettings(s);pop.setSettings(s);dock.resize(564,1002);pop.resize(360,720);settle();const auto m=dims(dock,false),p=dims(pop,true);CHECK(m.h&&p.h);
 std::cout<<"DPR "<<dock.devicePixelRatioF()<<" font "<<pt<<" main "<<m.w<<"x"<<m.h<<" logical ("<<qRound(m.h*dock.devicePixelRatioF())<<" physical) header/ratio/plot "<<m.header<<"/"<<m.ratio<<"/"<<m.plot<<" columns "<<m.cols<<"; pop "<<p.w<<"x"<<p.h<<" ("<<qRound(p.h*pop.devicePixelRatioF())<<" physical) header/ratio/plot "<<p.header<<"/"<<p.ratio<<"/"<<p.plot<<" columns "<<p.cols<<"\n";
 if(pt==13){
#ifdef Q_OS_WIN
 // Same coherent fixture on native 125%: baseline 169/109, revised 121/95 logical.
 // Qt native font extents are larger than the cloud Linux extents. Keep strict
 // native measured density + 1 rounding px, not a Linux-specific font bound.
 CHECK(m.cols==2&&p.cols==1&&m.h>=88&&m.h<=122&&p.h>=80&&p.h<=96&&m.plot>=28&&m.plot<=30&&p.plot>=32&&p.plot<=34);
#else
 CHECK(m.cols==2&&p.cols==1&&m.h>=88&&m.h<=112&&p.h>=80&&p.h<=92&&m.plot>=28&&m.plot<=30&&p.plot>=32&&p.plot<=34);
#endif
}if(pt==13&&!out.isEmpty()){auto *sc=dock.findChild<QScrollArea*>("doctorMainScroll");sc->verticalScrollBar()->setValue(0);auto *pc=pop.findChild<QScrollArea*>("doctorPopoutScroll");pc->verticalScrollBar()->setValue(0);settle();CHECK(dock.grab().save(out+"/"+prefix+"_705x1253_main.png")&&pop.grab().save(out+"/"+prefix+"_450_popout.png"));}
 }
 // A migrated profile defaults to medium; invalid input is rejected.
 CHECK(settingsFromJson({}).popoutDensity==1&&settingsFromJson({{"popoutDensity",-1}}).popoutDensity==1&&settingsFromJson({{"popoutDensity",9}}).popoutDensity==1);
 s.fontPointSize=13;s.popoutDensity=1;dock.setSettings(s);pop.setSettings(s);dock.resize(564,1002);pop.resize(360,720);settle();const auto stableMain=dims(dock,false),medium=dims(pop,true);CHECK(stableMain.h&&medium.h);if(!out.isEmpty())CHECK(pop.grab().save(out+"/Popout_standard.png"));
 int saved=0,selections=0;Settings persisted=s;pop.onDensityChanged=[&](int n){++saved;persisted.popoutDensity=n;};pop.onSelectionChanged=[&](quint64,const QVector<int>&){++selections;};
 auto choose=[&](int density,bool accept,bool screenshot=false){QTimer::singleShot(0,&pop,[&,density,accept,screenshot]{auto *dialog=pop.findChild<QDialog*>("doctorPopoutSelection");if(!dialog)return;auto *combo=dialog->findChild<QComboBox*>("doctorPopoutDensity");if(!combo){dialog->reject();return;}combo->setCurrentIndex(combo->findData(density));if(screenshot&&!out.isEmpty())dialog->grab().save(out+"/Density_preferences.png");if(accept)dialog->accept();else dialog->reject();});pop.findChild<QPushButton*>("doctorPopoutChoose")->click();settle();};
 choose(0,false);CHECK(saved==0&&selections==0&&dims(pop,true).h==medium.h);
 choose(0,true,true);const auto small=dims(pop,true);CHECK(saved==1&&persisted.popoutDensity==0&&selections==0&&small.h<=medium.h-12&&small.plot>=18&&small.plot<medium.plot&&dims(dock,false).h==stableMain.h);
 if(!out.isEmpty())CHECK(pop.grab().save(out+"/Popout_small.png"));choose(2,true);const auto large=dims(pop,true);CHECK(saved==2&&persisted.popoutDensity==2&&selections==0&&large.h>=medium.h+14&&large.plot>=46&&large.plot>medium.plot&&dims(dock,false).h==stableMain.h);
 if(!out.isEmpty())CHECK(pop.grab().save(out+"/Popout_large.png"));std::cout<<"Preset card heights: small "<<small.h<<", standard "<<medium.h<<", large "<<large.h<<" logical px; graph "<<small.plot<<"/"<<medium.plot<<"/"<<large.plot<<"\n";
 // Actual close/reopen and independent fresh instance from serialized prefs.
 pop.close();settle();pop.openMonitor();settle();CHECK(dims(pop,true).h==large.h);
 auto reloaded=settingsFromJson(settingsJson(persisted));CHECK(reloaded.popoutDensity==2&&reloaded.popoutMetrics==s.popoutMetrics&&reloaded.popoutOrder==s.popoutOrder&&resetAppearance(reloaded).popoutDensity==2);
 PopoutMonitor reopened;reopened.setAttribute(Qt::WA_DontShowOnScreen,true);reopened.setSettings(reloaded);reopened.updateSamples(samples,MetricAll,true);reopened.openMonitor();reopened.resize(360,720);settle();const auto restart=dims(reopened,true);CHECK(restart.h&&std::abs(restart.h-large.h)<=2&&restart.plot==large.plot&&restart.ratio==large.ratio);reopened.close();settle();
 choose(1,true);CHECK(saved==3&&selections==0&&persisted.popoutDensity==1&&dims(pop,true).h==medium.h);
 int stability=0;for(int preset:{0,1,2}){choose(preset,true);const auto baseline=dims(pop,true);CHECK(baseline.h&&baseline.cols==1);
  for(int n=0;n<120;++n){Sample x=sample(n);x.elapsedMs=samples.last().elapsedMs+1000;x.values["fps"]=n%2?59.9:100.1;x.values["bitrate_kbps"]=n%2?999.:12001.;x.values["network_frames_dropped"]=n%13;if(n%17==0)x.values.remove("network_frames_passed");if(n%31==0)x.values.remove("system_net_down_mbps");coherentRatios(x);samples<<x;while(samples.size()>120)samples.removeFirst();dock.updateView(samples,{},x.elapsedMs,0);pop.updateSamples(samples,MetricAll,true);settle(5);const auto now=dims(pop,true);CHECK(now.h==baseline.h&&now.plot==baseline.plot&&now.ratio==baseline.ratio&&now.header==baseline.header&&dims(dock,false).h==stableMain.h);++stability;}
 }CHECK(stability==360&&selections==0);
 std::cout<<"PASS exact density at user viewport, medium/migration, three actual preset choices, Cancel, save, reopen, JSON restart, independence from main/selection, "<<stability<<" live updates, DPR "<<dock.devicePixelRatioF()<<"\n";

}

#include "popout_monitor.h"
#include <QApplication>
#include <QMouseEvent>
#include <QScrollBar>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(int n=8){while(n--)QApplication::processEvents();}
static int indexOf(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return int(n);return -1;}
static quint64 maskFor(const QVector<int> &ids){quint64 mask=0;for(int n:ids)if(n>=0)mask|=favoriteBit(size_t(n));return mask;}
static QVector<int> popoutOrder(PopoutMonitor &monitor){QVector<int> result;auto *body=monitor.findChild<QWidget*>("doctorPopoutBody");if(!body)return result;auto *grid=body->layout()->itemAt(0)->layout();if(!grid)return result;for(int i=0;i<grid->count();++i)if(auto *w=grid->itemAt(i)->widget();w&&w->objectName()=="doctorPopoutCard")result<<w->property("metricIndex").toInt();return result;}
static int individualWindows(){int n=0;for(auto *w:QApplication::topLevelWidgets())if(w->property("doctorGroupIndex").isValid()&&w->isWindow()&&w->isVisible())++n;return n;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,900);dock.show();PopoutMonitor monitor;settle();
 const int fps=indexOf("fps"),cpu=indexOf("system_cpu_pct"),gpu=indexOf("system_gpu_pct"),mic=indexOf("mic_peak_dbfs"),down=indexOf("system_net_down_mbps"),bitrate=indexOf("bitrate_kbps"),record=indexOf("record_bitrate_kbps"),drops=indexOf("render_lag_pct");CHECK(fps>=0&&cpu>=0&&gpu>=0&&mic>=0&&down>=0&&bitrate>=0&&record>=0&&drops>=0);
 Settings mainSettings;mainSettings.compact=true;mainSettings.controlsCollapsed=true;mainSettings.overviewEnabled=false;
 const QVector<int> picked{down,cpu,bitrate,mic,fps,gpu};mainSettings.compactMetrics=maskFor(picked);mainSettings.compactOrder=picked;mainSettings.enabledMetrics=MetricAll&~MetricGpu;mainSettings.popoutMetrics=favoriteBit(size_t(drops));mainSettings.popoutOrder={drops};mainSettings.overviewMetrics=favoriteBit(size_t(gpu));mainSettings.popoutW=620;mainSettings.popoutH=580;mainSettings.popoutAlwaysOnTop=true;
 mainSettings=normalize(mainSettings);dock.setSettings(mainSettings);monitor.setSettings(mainSettings);settle();
 auto *button=dock.findChild<QPushButton*>("doctorPopoutSelected");CHECK(button&&button->isVisible()&&button->isEnabled()&&!monitor.isVisible());
 int opened=0,mainWrites=0,selectionChanges=0;
 quint64 selectedMask=0;QVector<int> selectedOrder;Settings popoutPrefs=mainSettings;QVector<Sample> samples;bool active=true;quint32 measured=mainSettings.enabledMetrics;
 dock.onSettingsChanged=[&](Settings){++mainWrites;};
 dock.onOpenSelectedPopout=[&](quint64 mask,const QVector<int>&order){++opened;selectedMask=mask;selectedOrder=order;popoutPrefs.popoutMetrics=mask;popoutPrefs.popoutOrder=order;monitor.setSettings(popoutPrefs);monitor.updateSamples(samples,measured,active);monitor.openMonitor();};
 monitor.onSelectionChanged=[&](quint64 mask,const QVector<int>&order){++selectionChanges;popoutPrefs.popoutMetrics=mask;popoutPrefs.popoutOrder=order;};
 const QVector<int> expectedCompact{down,cpu,bitrate,mic,fps};const auto expectedMask=maskFor(expectedCompact);
 dock.setMeasuredMetrics(measured);dock.setLiveMonitoring(true);
 for(int n=0;n<120;++n){Sample x;x.elapsedMs=(n+1)*1000;x.values={{"fps",59.+std::sin(n*.11)},{"system_cpu_pct",34.+7.*std::sin(n*.12)},{"bitrate_kbps",6000.+90*std::cos(n*.19)},{"mic_peak_dbfs",-6.5+.4*std::sin(n*.16)},{"system_net_down_mbps",52.+8*std::sin(n*.14)},{"system_gpu_pct",59.}};samples<<x;}
 dock.updateView(samples,{},samples.last().elapsedMs,0);settle();
 button->click();settle();CHECK(opened==1&&selectedMask==expectedMask&&orderedSelectedIndices(selectedMask,selectedOrder)==expectedCompact&&popoutOrder(monitor)==expectedCompact);
 CHECK(monitor.isVisible()&&monitor.isWindow()&&monitor.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&individualWindows()==0&&mainWrites==0&&selectionChanges==0);
 for(auto *g:monitor.findChildren<QWidget*>("doctorSparkGraph")){auto *graph=dynamic_cast<ui_detail::SparkGraph*>(g);CHECK(graph&&graph->count()==120&&graph->hasValidData());}
 const auto out=qEnvironmentVariable("DOCTOR_SELECTED_POPOUT_SCREENSHOTS");if(!out.isEmpty()){CHECK(monitor.grab().save(out+"/Selected_graph_group.png"));auto *s=dock.findChild<QScrollArea*>("doctorMainScroll");s->verticalScrollBar()->setValue(0);settle();CHECK(dock.grab().save(out+"/Selected_graph_button.png"));}
 // Repeated clicks reuse the one existing window, no extra detail windows.
 const auto geometry=monitor.geometry();button->click();settle();CHECK(opened==2&&monitor.geometry()==geometry&&individualWindows()==0);
 // Fixed row dimensions through repeated real snapshot changes, including
 // digits, N/A, and mic alerts. No value or row may acquire extra height.
 monitor.resize(300,620);settle();QHash<int,int> heights;
 for(int tick=0;tick<330;++tick){Sample x=samples.last();x.elapsedMs+=1000;x.values["fps"]=tick%2?59.9:100.1;x.values["system_cpu_pct"]=tick%2?9.99:100.;x.values["bitrate_kbps"]=tick%2?999.:10001.;x.values["system_net_down_mbps"]=tick%2?9.99:100.01;x.values["mic_peak_dbfs"]=tick%11<4?-.1:-6.3;x.values["mic_clip_active"]=tick%11<4?1.:0.;if(tick%19==7)x.values.remove("system_net_down_mbps");samples<<x;while(samples.size()>120)samples.removeFirst();dock.updateView(samples,{},x.elapsedMs,0);monitor.updateSamples(samples,measured,true);settle(4);
  for(auto *c:monitor.findChildren<QFrame*>("doctorPopoutCard")){const int idx=c->property("metricIndex").toInt();CHECK(c->height()<190);if(heights.contains(idx))CHECK(heights.value(idx)==c->height());else heights[idx]=c->height();auto *v=c->findChild<QLabel*>("doctorPopoutValue");CHECK(v);QString shown=v->text();shown.replace(QChar::fromLatin1('\n'),QChar::fromLatin1(' '));CHECK(shown==ui_detail::number(&x,QString::fromLatin1(favoriteSpecs[size_t(idx)].key)));}
 }CHECK(popoutOrder(monitor)==expectedCompact&&heights.size()==expectedCompact.size());
 // Independent explicit popout selection must not mutate compact/overview
 // selection; callback only fires again on new explicit main button click.
 popoutPrefs.popoutMetrics=maskFor({fps,drops});popoutPrefs.popoutOrder={drops,fps};monitor.setSettings(popoutPrefs);settle();CHECK(popoutOrder(monitor)==QVector<int>({drops,fps}));CHECK(opened==2&&mainWrites==0);button->click();settle();CHECK(opened==3&&popoutOrder(monitor)==expectedCompact&&selectedMask==expectedMask);
 // Switch expanded selection during live observation; visible measured groups
 // prevail, not the disabled next-session settings. Recording fallback follows
 // actual expanded bitrate graph when no streaming bitrate is available.
 mainSettings.compact=false;mainSettings.expandedOrder={3,1,0,2,4,5,6,7,8};mainSettings.enabledMetrics=MetricFps;dock.setSettings(mainSettings);measured=MetricCpu|MetricBitrate|MetricFps|MetricDrops;dock.setMeasuredMetrics(measured);
 auto last=samples.last();last.elapsedMs+=1000;last.values.remove("bitrate_kbps");last.values["record_bitrate_kbps"]=8111.;last.values["render_lag_pct"]=.12;samples<<last;dock.updateView(samples,{},last.elapsedMs,0);settle();
 const QVector<int> expectedExpanded{cpu,record,fps,drops};button->click();settle();CHECK(opened==4&&selectedMask==maskFor(expectedExpanded)&&popoutOrder(monitor)==expectedExpanded&&individualWindows()==0);
 const auto recordCards=monitor.findChildren<QLabel*>("doctorPopoutValue");bool correctRecord=false;for(auto *v:recordCards)if(v->property("metricKey").toString()=="record_bitrate_kbps"){QString shown=v->text();shown.replace(QChar::fromLatin1('\n'),QChar::fromLatin1(' '));correctRecord=shown==ui_detail::number(&last,"record_bitrate_kbps");}CHECK(correctRecord);
 dock.setMeasuredMetrics(0);settle();CHECK(!button->isEnabled());button->click();CHECK(opened==4&&monitor.isVisible());
 dock.setLiveMonitoring(false);mainSettings.compact=true;mainSettings.compactMetrics=0;mainSettings.enabledMetrics=MetricAll;dock.setSettings(mainSettings);settle();CHECK(!button->isEnabled());button->click();CHECK(opened==4);
 monitor.close();settle();CHECK(!monitor.isVisible()&&individualWindows()==0);
 std::cout<<"PASS real one-click selected PopoutMonitor: five mixed compact graphs in exact order, acquisition mask, 330 fixed-height updates with missing/mic, independent selection/topmost, single reusable window, expanded measured group order + actual recording fallback, empty selection disabled, no individual windows.\n";
}

#include "ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static QVector<Sample> samples(int count,quint32 mask=MetricAll){
 QVector<Sample> result;for(int n=0;n<count;++n){Sample s;s.elapsedMs=n*1000;s.values={{"fps",60.},{"frame_ms_avg",16.7},{"bitrate_kbps",6000.},{"render_lag_pct",.1},{"obs_cpu_pct",4.},{"gpu_3d_pct",25.},{"audio_sample_rate_hz",48000.},{"audio_buffer_ms",10.},{"mic_peak_dbfs",-12.4},{"mic_clip_events",0.},{"mic_clip_active",0.},{"disk_active_pct",23.},{"disk_read_mbps",42.5},{"disk_write_mbps",5.2},{"disk_queue_depth",.8},{"disk_latency_ms",2.4},{"ram_load_pct",64.},{"ram_available_gib",11.4},{"ram_total_gib",32.},{"ram_commit_pct",60.},{"ram_page_reads_per_sec",2.},{"system_net_down_mbps",72.8},{"system_net_up_mbps",12.4},{"fps_01low",42.5}};result<<filterDisabledMetrics(s,mask);}return result;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();QApplication::processEvents();
 auto *toggle=dock.findChild<QToolButton*>("doctorMetricOptions");auto *start=dock.findChild<QPushButton*>("doctorStart");auto *live=dock.findChild<QCheckBox*>("doctorLive");auto *reset=dock.findChild<QPushButton*>("doctorMetricDefaults");auto *save=dock.findChild<QPushButton*>("doctorMetricSave");auto *appearanceDefault=dock.findChild<QPushButton*>("doctorDefaults");auto *expanded=dock.findChild<QPushButton*>("doctorExpanded");auto *compact=dock.findChild<QPushButton*>("doctorCompact");auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");auto *empty=dock.findChild<QLabel*>("doctorMetricEmpty");
 CHECK(toggle&&start&&live&&reset&&save&&appearanceDefault&&expanded&&compact&&grid&&empty);
 const char *names[]={"doctorMetricFps","doctorMetricBitrate","doctorMetricDrops","doctorMetricCpu","doctorMetricGpu","doctorMetricAudio","doctorMetricDisk","doctorMetricRam","doctorMetricSystemNetwork"};std::array<QCheckBox*,9> checks{};std::array<ui_detail::MetricCard*,9> cards{};std::array<ui_detail::SparkGraph*,9> graphs{};
 size_t index=0;for(auto *w:dock.findChildren<QWidget*>())if(auto *c=dynamic_cast<ui_detail::MetricCard*>(w)){CHECK(index<9);cards[index]=c;for(auto *child:c->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(child))graphs[index]=g;++index;}CHECK(index==9);
 for(size_t n=0;n<9;++n){checks[n]=dock.findChild<QCheckBox*>(names[n]);CHECK(checks[n]&&checks[n]->isChecked()&&graphs[n]);}
 CHECK(grid->count()==9);toggle->click();CHECK(checks[0]->isVisible());Settings got;int changes=0,saves=0,starts=0;dock.onSettingsChanged=[&](Settings s){got=s;++changes;};dock.onSaveSettings=[&]{++saves;};dock.onStart=[&](Settings){++starts;};
 dock.updateView(samples(12),{},12000,10);for(auto *g:graphs)CHECK(g->count()==12);
 checks[0]->click();CHECK(got.enabledMetrics==(MetricAll&~MetricFps)&&changes==1&&grid->count()==8&&!cards[0]->isVisible());
 dock.updateView(samples(25),{},25000,10);CHECK(graphs[0]->count()==12&&graphs[1]->count()==25);
 CHECK(cards[6]->findChild<QLabel*>("metricTitle")->text()==QString::fromUtf8("Диск: загрузка"));
 CHECK(cards[7]->findChild<QLabel*>("metricTitle")->text()==QString::fromUtf8("ОЗУ: занято"));
 CHECK(cards[6]->findChild<QLabel*>("metricValue")->text().contains("23.0")&&cards[7]->findChild<QLabel*>("metricValue")->text().contains("64.0"));
 checks[6]->click();CHECK(!(got.enabledMetrics&MetricDisk)&&!cards[6]->isVisible()&&cards[7]->isVisible());
 dock.updateView(samples(29),{},29000,10);CHECK(graphs[6]->count()==25&&graphs[7]->count()==29);
 checks[7]->click();CHECK(!(got.enabledMetrics&MetricRam)&&!cards[7]->isVisible());
 dock.updateView(samples(31),{},31000,10);CHECK(graphs[6]->count()==25&&graphs[7]->count()==29);
 checks[6]->click();checks[7]->click();CHECK((got.enabledMetrics&(MetricDisk|MetricRam))==(MetricDisk|MetricRam));
 checks[8]->click();CHECK(!(got.enabledMetrics&MetricSystemNetwork)&&!cards[8]->isVisible());
 const int networkPoints=graphs[8]->count();dock.updateView(samples(33),{},33000,10);CHECK(graphs[8]->count()==networkPoints);
 checks[8]->click();CHECK((got.enabledMetrics&MetricSystemNetwork)&&cards[8]->isVisible());
 dock.updateView(samples(25),{},25000,10);CHECK(graphs[6]->count()==25&&graphs[7]->count()==25);
 expanded->click();CHECK(!cards[0]->isVisible()&&grid->count()==8);
 CHECK(cards[6]->findChild<QLabel*>("metricSecondary")->text().contains(QString::fromUtf8("МБ/с")));
 CHECK(cards[7]->findChild<QLabel*>("metricSecondary")->text().contains(QString::fromUtf8("12.24 ГБ")));
 CHECK(cards[8]->findChild<QLabel*>("metricValue")->text().contains(QString::fromUtf8("Мбит/с")));
 CHECK(cards[8]->findChild<QLabel*>("metricSecondary")->text().contains(QString::fromUtf8("Мбит/с")));
 Sample units;units.values={{"ram_available_gib",1.},{"ram_total_gib",32.},{"ram_commit_total_gib",17.5},{"ram_commit_limit_gib",40.},{"ram_load_pct",64.},{"disk_read_mbps",42.5}};
 CHECK(ui_detail::number(&units,"ram_available_gib")==QString::fromUtf8("1.07 ГБ"));
 CHECK(ui_detail::number(&units,"ram_total_gib")==QString::fromUtf8("34.36 ГБ"));
 CHECK(ui_detail::number(&units,"ram_commit_total_gib")==QString::fromUtf8("18.79 ГБ"));
 CHECK(ui_detail::number(&units,"ram_commit_limit_gib")==QString::fromUtf8("42.95 ГБ"));
 CHECK(ui_detail::number(&units,"ram_load_pct")==QString::fromUtf8("64.0 %"));
 CHECK(ui_detail::number(&units,"disk_read_mbps")==QString::fromUtf8("42.50 МБ/с"));
 CHECK(units.values.value("ram_total_gib").toDouble()==32.);
 compact->click();CHECK(!cards[0]->isVisible()&&grid->count()==8);
 appearanceDefault->click();CHECK(got.enabledMetrics==(MetricAll&~MetricFps));
 for(size_t i=1;i<9;++i)checks[i]->click();
 CHECK(got.enabledMetrics==0&&grid->count()==0&&empty->isVisible()&&!start->isEnabled()&&!live->isEnabled());
 start->click();CHECK(starts==0);save->click();CHECK(saves==1);
 reset->click();CHECK(got.enabledMetrics==MetricAll&&grid->count()==9&&start->isEnabled()&&live->isEnabled()&&!empty->isVisible());
 // Single CPU group. Confirm active control lock and frozen measured mask.
 for(size_t i=0;i<9;++i){if(i!=3)checks[i]->click();}CHECK(got.enabledMetrics==MetricCpu&&grid->count()==1&&cards[3]->isVisible());
 dock.setMeasuredMetrics(MetricCpu);dock.setRunning(true);
 for(auto *c:checks){CHECK(!c->isEnabled());}CHECK(!reset->isEnabled());
 dock.updateView(samples(15,MetricCpu),{},15000,10);
 CHECK(graphs[3]->count()==15&&graphs[0]->count()==25);
 auto *coverage=dock.findChild<QLabel*>("doctorMuted");Q_UNUSED(coverage);bool measured=false;for(auto *label:dock.findChildren<QLabel*>())if(label->text().contains(QString::fromUtf8("измерено групп: 1 / 1")))measured=true;CHECK(measured);
 dock.setRunning(false);for(auto *c:checks)CHECK(c->isEnabled());
 // Live locks choices but permits turning off the active live preference.
 auto s=got;s.live=true;dock.setSettings(s);dock.setMeasuredMetrics(MetricCpu);dock.setLiveMonitoring(true);
 CHECK(live->isEnabled()&&!checks[3]->isEnabled()&&grid->count()==1);
 dock.setLiveMonitoring(false);CHECK(checks[3]->isEnabled());
 checks[3]->click();CHECK(empty->isVisible()&&!start->isEnabled());dock.updateView({}, {},0,10);
 auto *overall=dock.findChild<QLabel*>("overallTitle");CHECK(overall&&overall->text()==QString::fromUtf8("Показатели отключены"));
 reset->click();CHECK(grid->count()==9);
 s=got;s.fontPointSize=20;s.compact=true;s.live=false;dock.setSettings(s);dock.resize(260,620);QApplication::processEvents();
 auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(scroll->widget()->width()<=scroll->viewport()->width()+2);
 if(argc>1){s.fontPointSize=10;dock.setSettings(s);dock.resize(420,1220);QApplication::processEvents();dock.grab().save(QString::fromLocal8Bit(argv[1])+"/Doctor_V113_Metric_Selector.png");}
 std::cout<<"PASS disk/RAM values, units and independent no-refresh, nine metric checkboxes, callbacks and persistence save, appearance reset preserves mask, disabled graph not refreshed, both modes, reflow single/all-off, Start/live guard, active formal/live locked, subset coverage, reset all, 20pt 260px fit\n";
}

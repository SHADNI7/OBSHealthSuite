#include "ui.h"
#include <QApplication>
#include <QScrollBar>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<10;++i)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication a(argc,argv);DoctorDock dock;dock.resize(280,860);dock.show();settle();
 CHECK(settingsFromJson({}).overviewMetrics==OverviewDefault&&!settingsFromJson({}).overviewCollapsed&&!settingsFromJson({}).overviewEnabled);
 CHECK(ui_detail::metricName(QStringLiteral("obs_cpu_pct"))==QString::fromUtf8("ЦП OBS"));
 CHECK(ui_detail::metricName(QStringLiteral("system_cpu_pct"))==QString::fromUtf8("ЦП системы"));
 CHECK(ui_detail::metricName(QStringLiteral("system_gpu_pct")).contains(QString::fromUtf8("ГП системы")));
 bool cpuSpec=false,gpuSpec=false;for(const auto &spec:favoriteSpecs){if(QLatin1String(spec.key)=="obs_cpu_pct")cpuSpec=QString::fromUtf8(spec.name)==QString::fromUtf8("ЦП OBS");if(QLatin1String(spec.key)=="system_gpu_pct")gpuSpec=QString::fromUtf8(spec.name)==QString::fromUtf8("ГП");}CHECK(cpuSpec&&gpuSpec);
 CHECK(metricCategory(QStringLiteral("obs_cpu_pct"))==MetricCpu&&metricCategory(QStringLiteral("system_gpu_pct"))==MetricGpu);
 Settings s;s.overviewEnabled=true;s.controlsCollapsed=true;s.overviewMetrics=OverviewDefault;s.overviewCollapsed=false;
 CHECK(settingsFromJson(settingsJson(s)).overviewMetrics==s.overviewMetrics);
 auto *overview=dock.findChild<QScrollArea*>("doctorOverviewScroll"),*main=dock.findChild<QScrollArea*>("doctorMainScroll");auto *toggle=dock.findChild<QToolButton*>("doctorOverviewToggle"),*select=dock.findChild<QToolButton*>("doctorOverviewSelect");
 CHECK(overview&&main&&toggle&&select);
 QVector<Sample> samples;for(int n=0;n<12;++n){Sample q;q.elapsedMs=n*1000;q.values={{"fps",60.},{"system_cpu_pct",34.2},{"system_gpu_pct",59.3},{"disk_active_pct",18.1},{"ram_load_pct",63.5},{"system_net_down_mbps",72.8},{"system_net_up_mbps",12.4},{"fps_01low",42.5}};samples<<q;}
 auto tile=[&](const char *key){for(auto *b:dock.findChildren<QPushButton*>("overviewTile"))if(b->property("metricKey").toString()==QString::fromLatin1(key))return b;return (QPushButton*)nullptr;};
 for(auto theme:{"cyan","light"}){
  s.theme=theme;dock.setSettings(s);dock.updateView(samples,{},11000,10);settle();
  CHECK(overview->isVisible()&&!overview->verticalScrollBar()->isVisible());
  const auto im=overview->viewport()->grab().toImage();const auto cardBg=QColor(ui_detail::themeColors(theme).card);
  const auto dpr=im.devicePixelRatio();const auto samplePixel=[&](QPoint pos){return im.pixelColor(qFloor((pos.x()+.5)*dpr),qFloor((pos.y()+.5)*dpr));};
  CHECK(samplePixel(QPoint(overview->viewport()->width()-4,overview->viewport()->height()-4))==cardBg);
  int shown=0;for(auto *b:dock.findChildren<QPushButton*>("overviewTile"))if(b->isVisible()){++shown;CHECK(overview->viewport()->rect().contains(QRect(b->mapTo(overview->viewport(),QPoint(0,0)),b->size())));}
  CHECK(shown==5&&tile("system_cpu_pct")->text().contains("34.2")&&tile("system_gpu_pct")->text().contains("59.3"));
  CHECK(tile("system_cpu_pct")->text().startsWith(QString::fromUtf8("ЦП\n"))&&tile("system_gpu_pct")->text().startsWith(QString::fromUtf8("ГП\n")));
  int changes=0,starts=0;Settings got;dock.onSettingsChanged=[&](Settings v){++changes;got=v;};dock.onStart=[&](Settings){++starts;};
  dock.setRunning(true);select->click();settle();auto *picker=dock.findChild<QWidget*>("doctorOverviewOrderPicker");auto *list=picker?picker->findChild<QListWidget*>("metricOrderList"):nullptr;CHECK(list&&list->isVisible());auto item=[&](int n){for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toInt()==n)return list->item(i);return static_cast<QListWidgetItem*>(nullptr);};auto *check=item(15);CHECK(check&&check->checkState()==Qt::Checked);
  check->setCheckState(Qt::Unchecked);settle();CHECK(changes==1&&!(got.overviewMetrics&favoriteBit(15))&&got.enabledMetrics==MetricAll&&!tile("disk_active_pct")->isVisible()&&starts==0);
  auto *networkCheck=item(25);CHECK(networkCheck);networkCheck->setCheckState(Qt::Checked);settle();CHECK(changes==2&&(got.overviewMetrics&favoriteBit(25))&&tile("system_net_down_mbps")->isVisible()&&tile("system_net_down_mbps")->text().contains(QString::fromUtf8("Мбит/с"))&&starts==0);
  select->click();toggle->click();settle();CHECK(!overview->isVisible()&&got.overviewCollapsed);
  const auto old=tile("system_cpu_pct")->text();samples.last().values["system_cpu_pct"]=44.8;dock.updateView(samples,{},12000,10);settle();CHECK(tile("system_cpu_pct")->text()==old);
  toggle->click();settle();CHECK(overview->isVisible()&&tile("system_cpu_pct")->text().contains("44.8"));
  main->verticalScrollBar()->setValue(main->verticalScrollBar()->maximum());settle();CHECK(overview->isVisible()&&tile("system_cpu_pct")->isVisible());
  tile("ram_load_pct")->click();settle();CHECK(dock.findChild<QPushButton*>("doctorCompact")->isChecked()); // jump to already-selected compact RAM chart
  CHECK(starts==0);dock.setRunning(false);samples.last().values["system_cpu_pct"]=34.2;
 }
 std::cout<<"PASS pinned 5 values without scroll at 280px, actual system CPU/GPU, independent active selection, collapse no repaint, jump detail, main scroll unaffected, dark/light\n";
}

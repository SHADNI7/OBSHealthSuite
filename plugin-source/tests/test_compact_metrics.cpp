#include "ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<8;++i)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(280,900);dock.show();settle();
 CHECK(settingsFromJson({}).compactMetrics==CompactDefault);
 Settings selected;selected.compactMetrics=favoriteBit(1)|favoriteBit(7)|favoriteBit(16)|favoriteBit(21);
 CHECK(settingsFromJson(settingsJson(selected)).compactMetrics==selected.compactMetrics);
 CHECK(resetAppearance(selected).compactMetrics==selected.compactMetrics);
 QVector<Sample> samples;for(int n=0;n<12;++n){Sample s;s.elapsedMs=n*1000;for(size_t i=0;i<favoriteSpecs.size();++i)s.values[QString::fromLatin1(favoriteSpecs[i].key)]=double(i*10+n);samples<<s;}
 auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");auto *toggle=dock.findChild<QToolButton*>("doctorCompactOptions");CHECK(grid&&toggle&&grid->count()==9);
 for(const auto theme:{"cyan","light"}){
  selected.theme=theme;selected.enabledMetrics=MetricAll;dock.setSettings(selected);dock.updateView(samples,{},11000,10);settle();CHECK(grid->count()==4);
  for(int i=0;i<grid->count();++i){
   auto *card=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(i)->widget());CHECK(card&&card->isVisible()&&card->isCompact()&&card->graphCount()==12);
   const auto key=card->property("doctorMetricKey").toString();CHECK(!key.isEmpty()&&card->findChild<QLabel*>("metricValue")->text()==ui_detail::number(&samples.last(),key));
   for(auto *label:card->findChildren<QLabel*>("metricDescription"))CHECK(!label->isVisible());
   CHECK(!card->findChild<QLabel*>("metricHint")->isVisible());
  }
  selected.enabledMetrics=MetricAll&~MetricDisk;dock.setSettings(selected);settle();CHECK(grid->count()==3);
  selected.enabledMetrics=MetricAll;dock.setSettings(selected);dock.setRunning(true);dock.updateView(samples,{},11000,10);settle();
  Settings got;int calls=0;dock.onSettingsChanged=[&](Settings s){got=s;++calls;};
  toggle->setChecked(true);settle();auto *picker=dock.findChild<QWidget*>("doctorCompactOrderPicker");auto *list=picker?picker->findChild<QListWidget*>("metricOrderList"):nullptr;CHECK(list&&list->isEnabled());QListWidgetItem *chk=nullptr;for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toInt()==1)chk=list->item(i);CHECK(chk&&chk->checkState()==Qt::Checked);
  chk->setCheckState(Qt::Unchecked);settle();CHECK(calls==1&&got.enabledMetrics==MetricAll&&!(got.compactMetrics&favoriteBit(1))&&grid->count()==3);
  auto *down=picker->findChild<QPushButton*>("metricOrderDown");CHECK(down);int pos7=-1,pos16=-1;for(int i=0;i<list->count();++i){int metric=list->item(i)->data(Qt::UserRole).toInt();if(metric==7)pos7=i;if(metric==16)pos16=i;}CHECK(pos16>pos7&&pos7>=0);list->setCurrentRow(pos7);for(int i=pos7;i<pos16;++i)down->click();settle();CHECK(grid->count()==3&&grid->itemAt(0)->widget()->property("doctorMetricKey").toString()==QString::fromLatin1(favoriteSpecs[16].key)&&got.enabledMetrics==MetricAll);CHECK(grid->itemAt(0)->widget()->findChild<QLabel*>("metricValue")->text()==ui_detail::number(&samples.last(),QString::fromLatin1(favoriteSpecs[16].key)));
  dock.setRunning(false);selected.compact=false;dock.setSettings(selected);settle();CHECK(grid->count()==9);for(int i=0;i<grid->count();++i)CHECK(!dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(i)->widget())->isCompact());
  selected.compact=true;
  selected.compactMetrics=favoriteBit(23);selected.enabledMetrics=MetricGpu;dock.setSettings(selected);dock.setLiveMonitoring(true);
  QVector<Sample> live;for(int n=0;n<200;++n){Sample q;q.elapsedMs=n*1000;q.values={{"system_gpu_pct",double(n%100)}};live<<q;}
  dock.updateView(live,{},live.last().elapsedMs,0);settle();CHECK(grid->count()==1);
  auto *gpu=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(0)->widget());CHECK(gpu&&gpu->graphCount()==120&&gpu->findChild<QLabel*>("metricValue")->text()==ui_detail::number(&live.last(),"system_gpu_pct"));
  dock.setLiveMonitoring(false);dock.updateView({}, {},0,10);
  selected.compactMetrics=favoriteBit(1)|favoriteBit(7)|favoriteBit(16)|favoriteBit(21);selected.enabledMetrics=MetricAll;
 }
 std::cout<<"PASS individual compact graph keys, exact latest per metric, 12-point series, four selected and disabled group hidden, display selection during active test independent, expanded nine groups preserved, dark/light\n";
}

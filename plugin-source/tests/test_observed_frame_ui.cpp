#include "ui.h"
#include <QtWidgets/QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<12;++i)QApplication::processEvents();}
static quint64 bit(const char *key){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==key)return favoriteBit(n);return 0;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(400,1100);
 const std::array<const char*,12> keys={"render_frames_observed","render_frames_passed","render_frames_missed","render_lag_observed_pct","encode_frames_observed","encode_frames_passed","encode_frames_skipped","encode_lag_observed_pct","network_frames_observed","network_frames_passed","network_frames_dropped","network_drop_observed_pct"};
 const std::array<double,12> values={300.,297.,3.,1.,290.,288.,2.,.689655,285.,281.,4.,1.40351};
 quint64 select=0;Sample first;first.elapsedMs=1000;
 for(size_t n=0;n<keys.size();++n){const QString key=QLatin1String(keys[n]);const auto b=bit(keys[n]);CHECK(b&&!(OverviewDefault&b)&&!(CompactDefault&b)&&!(FavoriteDefault&b));select|=b;CHECK(metricCategory(key)==MetricDrops);const auto *spec=ui_detail::spec(key);CHECK(spec);const bool percent=n%4==3;CHECK(spec->decimals==(percent?2:0));CHECK(QString::fromUtf8(spec->unit)==(percent?QStringLiteral("%"):QString{}));CHECK(!ui_detail::shortObservedFrameName(key).isEmpty());first.values[key]=values[n];}
 CHECK(favoriteSpecs.size()==40);
 CHECK(ui_detail::number(&first,"render_frames_passed")=="297"&&ui_detail::number(&first,"render_lag_observed_pct")=="1.00 %");
 CHECK(ui_detail::number(&first,"encode_lag_observed_pct")=="0.69 %"&&ui_detail::number(&first,"network_drop_observed_pct")=="1.40 %");
 CHECK(ui_detail::fullMetric(&first,"render_frames_observed").contains(QString::fromUtf8("валидным интервалам")));
 // The official total is available even when an output has no dropped
 // counter: show total, never fabricate zero loss or successful frames.
 Sample last=first;last.elapsedMs=2000;last.values["network_frames_observed"]=570.;for(auto key:{"network_frames_passed","network_frames_dropped","network_drop_observed_pct"}){last.values.remove(key);last.unavailable[key]="Not supported";}
 CHECK(ui_detail::number(&last,"network_frames_observed")=="570"&&ui_detail::number(&last,"network_frames_dropped")==QString::fromUtf8("н/д"));
 CHECK(ui_detail::fullMetric(&last,"network_frames_dropped").contains(QString::fromUtf8("API не предоставляет")));
 Settings s;s.overviewEnabled=true;s.controlsCollapsed=true;s.enabledMetrics=MetricDrops;s.compact=true;s.compactMetrics=select;s.overviewMetrics=select;s.fontPointSize=13;
 dock.setSettings(s);dock.show();dock.updateView({first,last},{},2000,10);settle();
 auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");CHECK(grid&&grid->count()==12);
 for(size_t n=0;n<keys.size();++n){const auto key=QLatin1String(keys[n]);QWidget *card=nullptr;for(int p=0;p<grid->count();++p)if(grid->itemAt(p)->widget()->property("doctorMetricKey").toString()==key)card=grid->itemAt(p)->widget();CHECK(card);auto *title=card->findChild<QLabel*>("metricTitle");auto *value=card->findChild<QLabel*>("metricValue");CHECK(title&&value);CHECK(title->text()==ui_detail::shortObservedFrameName(key));CHECK(value->text()==ui_detail::number(&last,key));CHECK(value->toolTip().contains(QString::fromUtf8("наблюдения")));}
 // Traverse all overview pages; every new metric has exactly one tile and
 // values follow the same honest availability and formatting as main cards.
 auto *pager=dock.findChild<QToolButton*>("doctorOverviewPager");CHECK(pager);QSet<QString> seen;
 for(int page=0;page<=12&&seen.size()<12;++page){for(auto *tile:dock.findChildren<QPushButton*>("overviewTile"))if(tile->isVisible()){const auto key=tile->property("metricKey").toString();CHECK(!seen.contains(key));CHECK(tile->text().endsWith(ui_detail::number(&last,key)));CHECK(tile->toolTip().contains(QString::fromUtf8("наблюдения")));seen.insert(key);}if(seen.size()<12){CHECK(pager->isVisible());pager->click();settle();}}
 CHECK(seen.size()==12);
 auto *all=dock.findChild<QToolButton*>("doctorAllMetrics");CHECK(all);all->click();settle();
 int titles=0;for(auto *label:dock.findChildren<QLabel*>("detailTitle"))for(const auto key:keys)if(label->text()==ui_detail::metricName(QLatin1String(key)))++titles;CHECK(titles==12);
 // Compact graphics remain opted in rather than appearing in the defaults.
 const auto reset=settingsFromJson({});CHECK((reset.overviewMetrics&select)==0&&(reset.compactMetrics&select)==0&&(reset.favoriteMetrics&select)==0);
 std::cout<<"PASS 12 cumulative frame metrics in native compact/overview/all-values UI; counts 0 decimals, rates 2 decimals %, explicit valid-observation tooltip, missing network loss not zero, defaults unchanged, no OBS.\n";
}

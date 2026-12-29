#include "ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<12;++n)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();settle();Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;
 const auto one=[](){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)=="render_lag_pct")return favoriteBit(n);return quint64(0);}();CHECK(one);
 QVector<Sample> samples;for(int n=0;n<12;++n){Sample x;x.elapsedMs=n*1000;for(auto spec:favoriteSpecs)x.values[QString::fromLatin1(spec.key)]=42.+n*.1;x.values["render_lag_pct"]=n*.1;x.values["fps"]=60.-n*.2;x.values["bitrate_kbps"]=6120.+n*31.;x.values["system_cpu_pct"]=34.;samples<<x;}
 const auto out=qEnvironmentVariable("DOCTOR_CONTROL_BOUNDS_SCREENSHOTS");int checks=0;
 for(int w:{300,730})for(int pt:{10,20})for(auto count:{one,CompactDefault}){
  s.fontPointSize=pt;s.compactMetrics=count;dock.setSettings(s);QHash<QString,int> natural;
  for(int h:{620,900,1300}){dock.resize(w,h);dock.updateView(samples,{},11000,10);settle();int n=0;
   for(auto *card:dock.findChildren<QFrame*>("doctorMetric"))if(card->isVisible()){
    ++n;auto *m=dynamic_cast<ui_detail::MetricCard*>(card);CHECK(m&&m->isCompact());const auto key=card->property("doctorMetricKey").toString();auto *title=card->findChild<QLabel*>("metricTitle"),*value=card->findChild<QLabel*>("metricValue");auto *g=card->findChild<QWidget*>("doctorSparkGraph");CHECK(title&&value&&g);const QFontMetricsF gm(g->font());const int expectedPlot=std::max(28,qCeil(std::max(gm.height(),gm.boundingRect(QString::fromUtf8("Нет данных")).height()))+8);CHECK(g->height()==expectedPlot&&g->minimumHeight()==expectedPlot&&g->maximumHeight()==expectedPlot);
    QRect tr(title->mapTo(card,QPoint()),title->size()),vr(value->mapTo(card,QPoint()),value->size()),gr(g->mapTo(card,QPoint()),g->size());
    const auto *header=dynamic_cast<ui_detail::MetricCard*>(card)->compactDragHandle();const QRect hr(header->mapTo(card,QPoint()),header->size());CHECK(hr.contains(tr)&&hr.contains(vr));int lastBottom=hr.bottom();auto *ratio=card->findChild<QLabel*>("metricFrameRatio");auto *spacer=card->findChild<QWidget*>("doctorCompactRatioSpacer");QWidget *slot=ratio&&ratio->isVisible()?static_cast<QWidget*>(ratio):spacer&&spacer->isVisible()?spacer:nullptr;if(slot){const QRect rr(slot->mapTo(card,QPoint()),slot->size());CHECK(card->rect().contains(rr)&&rr.top()-lastBottom<=12&&rr.top()>lastBottom);lastBottom=rr.bottom();}if(gr.top()-lastBottom>12||card->height()-gr.bottom()>12){std::cerr<<w<<" "<<h<<" "<<pt<<" "<<key.toStdString()<<" card="<<card->height()<<" graph "<<gr.top()<<".."<<gr.bottom()<<" header "<<std::max(tr.bottom(),vr.bottom())<<"\n";return 2;}
    if(natural.contains(key))CHECK(std::abs(natural.value(key)-card->height())<=6);else natural.insert(key,card->height());++checks;
   }CHECK(n>0);
   if(!out.isEmpty()&&count==one&&w==300&&pt==10&&h==900)CHECK(dock.grab().save(out+"/Compact_single_natural_height.png"));
  }
 }
 std::cout<<"PASS "<<checks<<" natural compact card geometries; height independent of 620/900/1300 viewport, single/all, 300/730 widths, 10/20pt, plot constant per font and compact gaps\n";
}

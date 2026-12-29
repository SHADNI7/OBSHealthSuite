#include "popout_monitor.h"
#include <QApplication>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace doctor;
static void settle(){for(int n=0;n<10;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);QCoreApplication::processEvents();}}
int main(int argc,char** argv){
 QApplication app(argc,argv);PopoutMonitor m;m.setAttribute(Qt::WA_DontShowOnScreen,true);
 Settings s;s.popoutMetrics=FavoriteAll;s.popoutW=240;s.popoutH=500;s.theme="graphite";
 Sample sample;sample.elapsedMs=1000;for(size_t n=0;n<favoriteSpecs.size();++n)sample.values[favoriteSpecs[n].key]=9007199254740991.;
 int cases=0;
 for(int density:{0,1,2})for(int pt:{10,13,20})for(int w:{240,320,660}){
  s.popoutDensity=density;s.fontPointSize=pt;s.popoutW=w;m.setSettings(s);m.openMonitor();m.resize(w,500);m.updateSamples({sample},MetricAll,true);settle();
  for(const char* obj:{"doctorPopoutName","doctorPopoutValue"})for(auto* label:m.findChildren<QLabel*>(obj)){
   if(label->isHidden())continue;CHECK(label->width()>0&&label->height()+1>=label->heightForWidth(label->width()));CHECK(label->geometry().right()<label->parentWidget()->width());
  }
  m.updateSamples({},MetricAll,false);settle();
  for(auto *widget:m.findChildren<QWidget*>("doctorSparkGraph")){auto *g=dynamic_cast<ui_detail::SparkGraph*>(widget);CHECK(g);
   const auto fit=g->emptyLabelLayout();CHECK(g->height()>=18);CHECK(!fit.text.isEmpty()&&fit.safeRect.contains(fit.inkRect));
  }
  ++cases;
 }
 m.close();std::cout<<"PASS "<<cases<<" popout preset/font/width cases, label geometry and empty graph ink fit\n";
}
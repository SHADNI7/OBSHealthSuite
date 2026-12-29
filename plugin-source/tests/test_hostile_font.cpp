#include "ui.h"
#include <QApplication>
#include <QFontInfo>
#include <iostream>
#include <cassert>
using namespace doctor;
static void settle(){for(int i=0;i<10;++i)QApplication::processEvents();}
int main(int argc,char**argv){
 QApplication app(argc,argv);
 const auto installed=QFontDatabase::families();
 QString hostFamily,first,second;
 auto resol=[&](QString candidate){return QFontInfo(ui_detail::resolvedDoctorFont(candidate,10)).family();};
 for(auto family:installed){if(family.contains("DejaVu Sans Mono"))hostFamily=family;else if(family=="DejaVu Serif")first=family;else if(family=="DejaVu Sans")second=family;}
 if(first.isEmpty()||second.isEmpty()||hostFamily.isEmpty()){
  QStringList unique;
  for(auto family:installed){auto f=resol(family);if(!unique.contains(f))unique<<f;if(unique.size()==3)break;}
  if(unique.size()<3){std::cout<<"SKIP fewer than 3 effective installed families\n";return 0;}
  first=unique[0];second=unique[1];hostFamily=unique[2];
 }
 const QString hostile=QStringLiteral("QWidget,QLabel,QPushButton,QToolButton,QComboBox,QSpinBox,QListWidget,QAbstractItemView { font-family:\"")+hostFamily+QStringLiteral("\";font-size:30pt;} QLabel#metricTitle,QLabel#metricValue,QPushButton#overviewTile{font-family:\"")+hostFamily+QStringLiteral("\";font-size:29pt;}");
 app.setStyleSheet(hostile);
 QWidget parent;parent.setStyleSheet(hostile);parent.resize(760,950);
 auto *layout=new QVBoxLayout(&parent);DoctorDock dock;layout->addWidget(&dock);
 QLabel unrelated("Unrelated",&parent);layout->addWidget(&unrelated);parent.show();
 Settings s;s.overviewEnabled=true;s.controlsCollapsed=true;s.fontPointSize=13;s.compact=true;
 QVector<Sample> values;Sample q;q.elapsedMs=1000;q.values={{"fps",60.},{"system_cpu_pct",36.},{"system_gpu_pct",59.3},{"ram_load_pct",63.5},{"disk_active_pct",18.1}};values<<q;
 auto check=[&](QWidget*w,const QString&family,int points){
  assert(w);w->ensurePolished();QFontInfo info(w->font());
  if(info.family()!=family||std::abs(info.pointSizeF()-points)>.6){std::cerr<<"FAIL "<<w->objectName().toStdString()<<" family="<<info.family().toStdString()<<" expected="<<family.toStdString()<<" pt="<<info.pointSizeF()<<" expected "<<points<<"\n";return false;}return true;
 };
 for(auto family:{first,second})for(bool compact:{true,false}){
  s.fontFamily=family;s.compact=compact;s.fontPointSize=compact?13:17;dock.setSettings(s);dock.updateView(values,{},1000,10);settle();
  const auto effective=resol(family);const int pt=s.fontPointSize;
  assert(check(dock.findChild<QComboBox*>("doctorFontFamily"),effective,pt));
  assert(check(dock.findChild<QPushButton*>("doctorStart"),effective,pt));
  for(auto *tile:dock.findChildren<QPushButton*>("overviewTile"))if(tile->isVisible())assert(check(tile,effective,pt));
  int cards=0;for(auto *card:dock.findChildren<QFrame*>("doctorMetric"))if(card->isVisible()){
   ++cards;
   assert(check(card->findChild<QLabel*>("metricTitle"),effective,compact?pt:pt+3));
   assert(check(card->findChild<QLabel*>("metricValue"),effective,pt+(compact?4:7)));
   for(auto *w:card->findChildren<QWidget*>())if(dynamic_cast<ui_detail::SparkGraph*>(w))assert(check(w,effective,pt));
  }
  assert(cards>0);
  assert(QFontInfo(unrelated.font()).family()==resol(hostFamily)&&app.styleSheet()==hostile&&parent.styleSheet()==hostile);
 }
 int changed=0;Settings got;
 dock.onSettingsChanged=[&](Settings v){changed++;got=v;};
 auto *combo=dock.findChild<QComboBox*>("doctorFontFamily");assert(combo);
 const int index=combo->findData(first);assert(index>=0);combo->setCurrentIndex(index);settle();
 assert(changed==1&&got.fontFamily==first&&check(combo,resol(first),s.fontPointSize));
 s.fontFamily="Unavailable Doctor Font 123456";dock.setSettings(s);settle();
 assert(combo->currentData().toString().isEmpty()&&check(combo,resol(""),s.fontPointSize));
 std::cout<<"PASS hostile host/application family+size override, two actual resolved families/sizes, overview, controls, compact and expanded title/value, graph font, live combo signal, missing family fallback; unrelated host unchanged. No OBS.\n";
}

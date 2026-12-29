#include "popout_monitor.h"
#include <QtWidgets/QApplication>
#include <QtCore/QEventLoop>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace doctor;
static void settle(){for(int n=0;n<6;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);QCoreApplication::processEvents();}}
int main(int argc,char **argv){
 QApplication app(argc,argv);Sample v;v.elapsedMs=5000;for(size_t n=0;n<favoriteSpecs.size();++n)v.values[favoriteSpecs[n].key]=9007199254740991.;v.values["mic_clip_active"]=1.;
 PopoutMonitor m;Settings s;s.popoutMetrics=FavoriteAll;s.popoutW=240;s.popoutH=300;int cases=0;
 for(QString theme:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"})for(int pt:{10,15,20})for(int w:{240,280,420}){
  s.theme=theme;s.fontPointSize=pt;s.popoutW=w;m.setSettings(s);m.openMonitor();m.resize(w,300);m.updateSamples({v},MetricAll,true);settle();
  for(const char *obj:{"doctorPopoutName","doctorPopoutValue"})for(auto *label:m.findChildren<QLabel*>(obj)){
   if(label->isHidden())continue;const auto expected=label->heightForWidth(label->width());if(label->height()+1<expected)std::cerr<<"Clipped "<<obj<<" "<<label->text().toStdString()<<" "<<w<<" "<<pt<<" width="<<label->width()<<" height="<<label->height()<<" expected="<<expected<<"\n";CHECK(label->width()>0&&label->height()+1>=expected);CHECK(label->geometry().right()<label->parentWidget()->width());
  }CHECK(!m.grab().isNull());++cases;
 }
 m.resize(240,360);settle();if(argc>1)m.grab().save(QString::fromLocal8Bit(argv[1]));m.close();
 IncidentSnapshot snap=describeIncident(IncidentDisconnected,false);snap.utc=QDateTime::currentDateTimeUtc();snap.elapsedMs=300000;
 for(int i=0;i<11;++i){Sample x;x.elapsedMs=i*1000+289000;for(const auto &metric:incidentMetrics)x.values[metric.key]=i==6?QJsonValue(QJsonValue::Null):QJsonValue(i%2?1e200:1.);snap.samples.append(x);}
 IncidentGraph g(snap);g.show();int axisCases=0;for(int pt:{10,15,20})for(int w:{220,240,280,420,620}){QFont f=g.font();f.setPointSize(pt);g.setFont(f);g.resize(w,250);for(int i=0;i<int(incidentMetrics.size());++i){g.setMetric(i);settle();const auto a=g.axisLayout();CHECK(a.plot.width()>=20&&a.plot.height()>=25);CHECK(a.title.bottom()<a.plot.top());for(const auto &l:a.y){CHECK(QRectF(g.rect()).contains(l.rect));CHECK(QFontMetrics(a.font).horizontalAdvance(l.text)+1<=l.rect.width());}for(int j=0;j<a.x.size();++j){CHECK(QRectF(g.rect()).contains(a.x[j].rect));CHECK(QFontMetrics(a.font).horizontalAdvance(a.x[j].text)<=a.x[j].rect.width());for(int k=j+1;k<a.x.size();++k)CHECK(!a.x[j].rect.intersects(a.x[k].rect));}CHECK(!g.grab().isNull());++axisCases;}}
 g.resize(240,260);g.setMetric(10);settle();if(argc>2)g.grab().save(QString::fromLocal8Bit(argv[2]));g.close();
 auto *dialog=showIncidentDialog(nullptr,snap);QFont f=dialog->font();f.setPointSize(20);dialog->setFont(f);dialog->resize(320,480);settle();auto *summary=dialog->findChild<QLabel*>("incidentSummary");auto *combo=dialog->findChild<QComboBox*>("incidentMetric");CHECK(summary&&combo&&combo->toolTip()==combo->currentText());CHECK(summary->toolTip()==summary->text());CHECK(summary->height()+1>=summary->heightForWidth(summary->width()));dialog->close();
 std::cout<<"PASS popout "<<cases<<" theme/font/widths, incident "<<axisCases<<" metric/font/width axis layouts, exact long summary and tooltip\n";
}

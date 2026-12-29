// Offscreen Qt renderer fixture. Deliberately does not initialize libobs or
// execute the supplied plug-in; mirrors only the narrow metric value interface.
#include <QApplication>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QColor>
#include <QElapsedTimer>
#include <QCryptographicHash>
#include <QSet>
#include <QJsonArray>
#include <QJsonObject>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QPolygonF>
#include <QPen>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
#include <stdexcept>
using J=QJsonObject;
bool ru=true;
QString L(const char*r,const char*e){return QString::fromUtf8(ru?r:e);}
QString na(){return L("н/д","N/A");}
QStringList ids=QString("state time rate stats fps network render encoder mic game cpu system gpu encode vram ram rec duration size free remaining clock file error summary alerts").split(' ');
constexpr int privateStart=21;
bool enabled(J j,int i,bool dock){return (dock||i<privateStart)&&j.value(ids[i]).toBool(i<5||(dock&&(i<16||i==21||i>=23)));}
QString num(double n,QString unit="",int digits=1){return n<0||!std::isfinite(n)?na():QString::number(n,'f',digits)+unit;}
struct Cell{
 QString text,previous;double value=-1,max=100,right=-1;int severity=0;
 QList<double> history;
 void set(QString t,double v=-1,double top=100,int warn=0){
  previous=text;text=t;value=v;max=top;severity=warn;history.append(v);
  if(history.size()>300)history.removeFirst();
 }
};
struct Metrics{Cell cells[26];bool live=false,record=false;QString scene="Scene A";};
Metrics *dataHud=nullptr;
#include "animation.h"
namespace modern {
#include "render.h"
}

namespace reference {
#include "render_v2_reference.h"
}
namespace v21 {
#include "render_v21_reference.h"
}

int main(int argc,char **argv){
 QApplication app(argc,argv);Metrics m;dataHud=&m;
 for(auto &c:m.cells){for(int n=0;n<65;++n)c.set("TEST",50+23*std::sin(n*.31));c.previous=c.text;}
 for(int t=0;t<20;++t)for(int mode=0;mode<5;++mode)for(bool plain:{false,true})for(int active:{0,4}){
  J j{{"theme",t},{"layout",mode},{"quality",t%5},{"plain",plain},{"mic",true},{"game",true},{"activeAnimation",active}};
  auto old=v21::draw(j,false,1.,.5),same=modern::draw(j,false,1.,.5);
  if(old!=same){std::cerr<<"Mismatch theme="<<t<<" layout="<<mode<<" plain="<<plain<<" active="<<active<<"\n";return 1;}
 }
 // Compact-row patch must preserve both explicit and absent legacy settings.
 for(int t=0;t<20;++t)for(bool plain:{false,true})for(int height:{0,22,36,48,96}){
  J j{{"theme",t},{"layout",5},{"quality",t%5},{"plain",plain},{"mic",true},{"game",true},{"separateCards",true},{"stripGraphs",true}};
  if(height)j["stripHeight"]=height;
  auto old=v21::draw(j,false,1.,.5),same=modern::draw(j,false,1.,.5);
  if(old!=same){std::cerr<<"Legacy row mismatch theme="<<t<<" height="<<height<<"\n";return 1;}
 }
 std::cout<<"PASS 400 pixel-identical non-row V2.1 renders (20 themes × 5 layouts × plain/normal × active on/off), 200 exact legacy row comparisons (20 × 2 × 5 heights)\n";
}

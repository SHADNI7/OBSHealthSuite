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
#include "render.h"
#define CHECK(expr) do{if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<": " #expr << "\n";return 1;}}while(0)
J blank(){J j;for(auto id:ids)j[id]=false;return j;}
QByteArray digest(const QImage &img){return QCryptographicHash::hash(QByteArray(reinterpret_cast<const char *>(img.constBits()),img.sizeInBytes()),QCryptographicHash::Sha256);}
double alphaSum(const QImage &img){
 double sum=0.;
 for(int y=0;y<img.height();++y){auto bytes=img.constScanLine(y);for(int x=0;x<img.width();++x)sum+=bytes[4*x+3];}
 return sum;
}
void bench(QString name,J j,int count){
 QElapsedTimer wall;std::vector<double> timings;timings.reserve(count);
 for(int n=0;n<10;++n)draw(j,false,1.,.5);
 double sum=0;for(int n=0;n<count;++n){wall.start();auto img=draw(j,false,1.,(n%20)/20.);const auto ms=wall.nsecsElapsed()/1e6;if(img.isNull())throw std::runtime_error("null frame");timings.push_back(ms);sum+=ms;}
 std::sort(timings.begin(),timings.end());
 std::cout<<name.toStdString()<<": "<<count<<" synthetic frames, wall mean "<<sum/count<<" ms, p95 "<<timings[std::min(count-1,int(count*.95))]<<" ms; not OBS process CPU\n";
}
int main(int argc,char **argv){
 QApplication app(argc,argv);Metrics m;dataHud=&m;
 for(auto &c:m.cells){for(int n=0;n<65;++n)c.set("TEST",50+23*std::sin(n*.31));c.previous=c.text;}
 for(int i=16;i<=20;++i){m.cells[i].text=i==16?"STOP":QString::fromUtf8("—");m.cells[i].previous=m.cells[i].text;m.cells[i].value=-1;}
 J strip{{"layout",5},{"stats",false},{"valueSize",17},{"labelSize",11}};
 auto baseline=draw(strip,false,1.,1.);
 CHECK(!baseline.isNull()&&baseline.height()==48&&baseline.width()<=588);
 J legacyStrip=strip;legacyStrip["separateCards"]=true;CHECK(draw(legacyStrip,false,1.,1.).size()==QSize(588,36));
 std::cout<<"Default row "<<baseline.width()<<"x"<<baseline.height()<<"; legacy row 588x36\n";
 for(int mode=0;mode<5;++mode){
  J compact{{"layout",mode}},old=compact;old["separateCards"]=true;
  auto modern=draw(compact,false,1.,1.),legacy=draw(old,false,1.,1.);
  CHECK(!modern.isNull()&&!legacy.isNull());
  CHECK(1LL*modern.width()*modern.height()<1LL*legacy.width()*legacy.height());
  std::cout<<"Layout "<<mode<<" compact "<<modern.width()<<"x"<<modern.height()<<"; old "<<legacy.width()<<"x"<<legacy.height()<<"\n";
  for(auto key:{"gap","margin","width","leading"}){
   auto adjusted=compact;adjusted[key]=key==QString("width")?300:24;
   // Single-column short rows still honor gap vertically, width and margins.
   CHECK(draw(adjusted,false,1.,1.).size()!=modern.size());
  }
 }
 for(int mode=0;mode<6;++mode){
  J one=blank();one["layout"]=mode;one["rate"]=true;
  auto baseOne=draw(one,false,1.,1.);
  CHECK(!baseOne.isNull()&&baseOne.width()>0&&baseOne.height()>0);
  one["activeAnimation"]=1;
  for(double dpi:{.5,1.,3.}){
   auto without=one;without["activeAnimation"]=0;
   auto a=draw(one,false,dpi,1.),b=draw(without,false,dpi,1.);
   CHECK(a.width()==b.width()&&a.height()>=b.height()+8);
  }
  one["reduce"]=true;CHECK(draw(one,false,1.,1.).size()==baseOne.size());
 }
 for(auto key:{"gap","margin","width","leading","stripGap","stripPad","stripHeight","density"}){
  auto j=strip;j[key]=key==QString("width")?300:key==QString("density")?130:key==QString("stripHeight")?52:24;
  CHECK(draw(j,false,1.,1.).size()!=baseline.size());
 }
 for(int mode=0;mode<6;++mode){
  for(int i=16;i<=20;++i){
   J j=blank();j["layout"]=mode;j["hideRec"]=true;j[ids[i]]=true;
   CHECK(hudWidgetVisible(j,i,false));CHECK(!draw(j,false,1.,1.).isNull());
   for(int k=16;k<=20;++k)CHECK(hudWidgetVisible(j,k,false)==(k==i));
   j["hideRecGroup"]=true;CHECK(draw(j,false,1.,1.).isNull());
   m.record=true;CHECK(!draw(j,false,1.,1.).isNull());m.record=false;
   j["hideRecGroup"]=false;j[ids[i]]=false;CHECK(draw(j,false,1.,1.).isNull());
  }
 }
 for(int i=21;i<26;++i){J j=blank();j[ids[i]]=true;j["privacy"]=false;CHECK(draw(j,false,1.,1.).isNull());}
 J air=strip;air["auto"]=true;CHECK(!hudWantsVisible(air,false));CHECK(draw(air,false,1.,.5).isNull());CHECK(!draw(air,false,1.,.5,true).isNull());
 air["auto"]=false;air["hudVisible"]=false;CHECK(!hudWantsVisible(air,false));CHECK(!draw(air,false,1.,.5,true).isNull());air["hudVisible"]=true;air["scenes"]="Different scene";CHECK(!hudWantsVisible(air,false));CHECK(draw(air,false,1.,.5).isNull());
 J graph=blank();graph["rate"]=true;graph["layout"]=1;
 for(int mode=0;mode<4;++mode){
  graph["graphAnimation"]=mode;
  auto a=draw(graph,false,1.,.15),b=draw(graph,false,1.,.75);
  CHECK(!a.isNull()&&!b.isNull());
  CHECK((a==b)==(mode==0));
  graph["eco"]=true;CHECK(draw(graph,false,1.,.15)==draw(graph,false,1.,.75));graph["eco"]=false;
 }
 graph["layout"]=5;graph["stripGraphs"]=true;
 for(int mode=0;mode<4;++mode){graph["graphAnimation"]=mode;CHECK((draw(graph,false,1.,.1)==draw(graph,false,1.,.75))==(mode==0));}
 QSet<QByteArray> visibilityHashes;
 for(int mode=0;mode<8;++mode){
  CHECK(composeVisibility(baseline,mode,0.,1).isNull());
  CHECK(composeVisibility(baseline,mode,1.,1)==baseline);
  auto mid=composeVisibility(baseline,mode,.5,1);CHECK(!mid.isNull());visibilityHashes.insert(digest(mid));
  if(mode>0){auto low=composeVisibility(baseline,mode,.2,1),high=composeVisibility(baseline,mode,.8,1);
   CHECK(low.size()==baseline.size()&&high.size()==baseline.size());CHECK(alphaSum(low)<alphaSum(high));}
 }
 CHECK(visibilityHashes.size()==8);
 QSet<QByteArray> cardHashes,rowHashes;
 CHECK(themes.size()==20);
 for(int t=0;t<20;++t){
  J card{{"theme",t},{"layout",1},{"quality",2}};J row=strip;row["theme"]=t;row["quality"]=2;
  cardHashes.insert(digest(draw(card,false,1.,.5)));rowHashes.insert(digest(draw(row,false,1.,.5)));
 }
 CHECK(cardHashes.size()==20&&rowHashes.size()==20);
 // Custom palette remains authoritative for all added designs.
 for(int t=15;t<20;++t){
  J j{{"theme",t},{"layout",5},{"bg","#551122"},{"accent","#123456"},{"edge","#4A9367"},{"ink","#FEDCBA"}};
  auto custom=draw(j,false,1.,.5);CHECK(!custom.isNull());j.remove("bg");j.remove("accent");j.remove("edge");j.remove("ink");
  CHECK(custom!=draw(j,false,1.,.5));
 }
 QSet<QByteArray> activeHashes;
 J overlay{{"theme",15},{"activeAnimation",0}};
 CHECK(!hudActiveOverlayNeeded(overlay));CHECK(drawActiveOverlay(overlay,600,6,.3).isNull());
 for(int mode=1;mode<=4;++mode){
  overlay["activeAnimation"]=mode;CHECK(hudActiveOverlayNeeded(overlay));
  auto a=drawActiveOverlay(overlay,600,6,.1),b=drawActiveOverlay(overlay,600,6,.65),c=drawActiveOverlay(overlay,600,6,0.),d=drawActiveOverlay(overlay,600,6,1.);
  CHECK(a.size()==QSize(512,6)&&b.size()==QSize(512,6)&&a!=b&&alphaSum(a)>0.);
  CHECK(c==d);activeHashes.insert(digest(a));
  CHECK(drawActiveOverlay(overlay,1,1,.5).size()==QSize(1,1));
  CHECK(drawActiveOverlay(overlay,600,100,.5).size()==QSize(512,8));
  auto strong=drawActiveOverlay(overlay,600,8,.35);CHECK(strong.size()==QSize(512,8)&&alphaSum(strong)>0.);
  if(mode==1||mode==4)CHECK(alphaSum(strong)>255.*strong.width()*strong.height()*.28);
  overlay["reduce"]=true;CHECK(drawActiveOverlay(overlay,600,6,.5).isNull());overlay["reduce"]=false;
  overlay["eco"]=true;CHECK(drawActiveOverlay(overlay,600,6,.5).isNull());overlay["eco"]=false;
 }
 CHECK(activeHashes.size()==4);
 for(int t=0;t<20;++t)for(int mode=0;mode<6;++mode){
  J j{{"theme",t},{"layout",mode},{"quality",t%5}};
  auto img=draw(j,false,1.,.5);CHECK(!img.isNull());CHECK(img.width()<=4096&&img.height()<=4096);
 }
 // Test the exact four source values in the user's screenshot. The helper
 // inspected here is the same one used by the actual draw() path.
 m.cells[0].text="LIVE";m.cells[0].value=-1;m.cells[1].text="00:42:18";m.cells[1].value=-1;
 m.cells[2].text="6145 / 6500 kb/s";m.cells[2].value=6145;m.cells[4].text="60.0";m.cells[4].value=60.;
 for(int narrow=0;narrow<2;++narrow)for(int mini=0;mini<2;++mini)for(int extreme=0;extreme<2;++extreme){
  J j=blank();j["layout"]=5;for(int i:{0,1,2,4})j[ids[i]]=true;
  if(narrow){j["width"]=150;j["density"]=60;j["stripHeight"]=22;j["stripGap"]=4;j["stripPad"]=4;}
  if(mini)j["stripGraphs"]=true;
  if(extreme){j["labelSize"]=72;j["valueSize"]=72;}
  const int height=val(j,"stripHeight",48,22,96);
  const int graphReserve=mini?qBound(5,height/4,13):0;
  auto valueFont=typeface(j,0,true),labelFont=typeface(j,1,true);
  int sum=2*val(j,"stripPad",12,4,60)+3*val(j,"stripGap",18,4,50);
  int minFont=100;
  for(int i:{0,1,2,4}){
   auto fit=compactRowField(j,i,m.cells[i],valueFont,labelFont,height,graphReserve,compactRowLegacyWidth(i),true);
   if(!compactRowTextFits(fit))std::cerr<<"FIT FAIL "<<fit.labelText.toStdString()<<" | "<<fit.valueText.toStdString()<<" width="<<fit.width<<" label="<<fit.labelRect.width()<<" value="<<fit.valueRect.width()<<" fonts "<<fit.labelFont.pixelSize()<<","<<fit.valueFont.pixelSize()<<" heights "<<QFontMetrics(fit.labelFont).height()<<","<<QFontMetrics(fit.valueFont).height()<<" available "<<fit.valueRect.height()<<"\n";
   CHECK(compactRowTextFits(fit));CHECK(fit.valueRect.y()>0&&fit.valueRect.bottom()<height);
   CHECK(fit.valueFont.pixelSize()>=9&&fit.labelFont.pixelSize()>=9);
   if(!fit.labelText.isEmpty())CHECK(fit.labelRect.right()<fit.valueRect.left());
   minFont=std::min(minFont,fit.valueFont.pixelSize());sum+=fit.width;
   std::cout<<"  "<<fit.labelText.toStdString()<<" "<<fit.valueText.toStdString()<<" field="<<fit.width<<" font="<<fit.valueFont.pixelSize()<<"/"<<fit.labelFont.pixelSize()<<" textH="<<fit.valueRect.height()<<"\n";
  }
  auto row=draw(j,false,1.,1.);
  CHECK(row.width()==sum&&row.height()==height);
  if(!extreme)CHECK(row.width()<=588+20);
  std::cout<<"FIT exact four narrow="<<narrow<<" graph="<<mini<<" largeFont="<<extreme<<" -> "<<row.width()<<"x"<<row.height()<<", min font "<<minFont<<" px\n";
  auto active=j;active["activeAnimation"]=1;auto withActive=draw(active,false,1.,1.);
  CHECK(withActive.width()==row.width()&&withActive.height()>=row.height()+8);
 }
 J explicit36=strip;explicit36["stripHeight"]=36;CHECK(draw(explicit36,false,1.,1.).height()==36);
 J high=blank();for(int i=0;i<21;++i)high[ids[i]]=true;
 high["layout"]=5;high["density"]=160;high["width"]=480;high["leading"]=48;high["stripHeight"]=96;high["quality"]=4;high["stripGraphs"]=true;
 auto extreme=draw(high,false,10000.,.6);CHECK(!extreme.isNull()&&extreme.width()<=4096&&extreme.height()<=4096&&1LL*extreme.width()*extreme.height()<=8100000);
 std::cout<<"PASS actual Qt offscreen renders: 120 themes/layout combinations, 20 distinct theme hashes per card/row, 8 visibility hashes, 4 distinct active overlays, 30 independent recording toggles, widget privacy, visibility, all 4 graph modes in row+cards, bounds, 8 geometry controls\n";
 graph=strip;graph["stripGraphs"]=true;graph["graphAnimation"]=1;
 bench("Single-row graph",graph,120);
 graph["layout"]=2;bench("Card grid graph",graph,120);
 QElapsedTimer activeClock;activeClock.start();int activeFrames=1000;
 for(int n=0;n<activeFrames;++n){overlay["activeAnimation"]=n%4+1;CHECK(!drawActiveOverlay(overlay,600,6,(n%100)/100.).isNull());}
 std::cout<<"Small active overlay: "<<activeFrames<<" synthetic frames, wall mean "<<activeClock.nsecsElapsed()/1e6/activeFrames<<" ms; not OBS process CPU\n";
}

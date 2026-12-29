#include "ui.h"
#include <QApplication>
#include <QScrollBar>
#include <QStyleOptionButton>
#include <QImage>
#include <QSet>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<10;++n)QApplication::processEvents();}
static quint64 bit(const QString &key){for(size_t n=0;n<favoriteSpecs.size();++n)if(key==QLatin1String(favoriteSpecs[n].key))return favoriteBit(n);return 0;}
static int count(quint64 mask){int n=0;for(size_t i=0;i<favoriteSpecs.size();++i)if(mask&favoriteBit(i))++n;return n;}
static QColor sample(const QImage &im,QPoint point){
 const auto dpr=im.devicePixelRatio();const QPoint p(qFloor((point.x()+.5)*dpr),qFloor((point.y()+.5)*dpr));
 return im.rect().contains(p)?im.pixelColor(p):QColor{};
}
static bool near(QColor a,QColor b,int tolerance=8){
 return a.isValid()&&b.isValid()&&std::abs(a.red()-b.red())<=tolerance&&std::abs(a.green()-b.green())<=tolerance&&std::abs(a.blue()-b.blue())<=tolerance;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(280,980);dock.show();settle();
 auto *view=dock.findChild<QScrollArea*>("doctorOverviewScroll");
 auto *main=dock.findChild<QScrollArea*>("doctorMainScroll");
 auto *pager=dock.findChild<QToolButton*>("doctorOverviewPager");
 CHECK(view&&main&&pager);
 Sample sampleData;sampleData.elapsedMs=1000;
 for(size_t n=0;n<favoriteSpecs.size();++n){const auto key=QString::fromLatin1(favoriteSpecs[n].key);sampleData.values[key]=key.contains("bitrate")?6200.:key.contains("fps")?60.:key.contains("ram_available")?11.4:42.5;}
 sampleData.values["ram_load_pct"]=63.5;sampleData.values["system_cpu_pct"]=34.2;sampleData.values["system_gpu_pct"]=59.3;sampleData.values["disk_active_pct"]=18.1;
 dock.updateView({sampleData},{},1000,10);settle();
 const quint64 masks[]={bit("ram_load_pct"),OverviewDefault,OverviewDefault|bit("fps_01low")|bit("system_net_down_mbps")|bit("system_net_up_mbps"),FavoriteAll};
 int cases=0,pages=0,tiles=0,corners=0;
 for(const auto *theme:{"cyan","light"})for(int width:{260,280,300})for(int height:{500,620,980})for(int pt:{10,13,14,20})for(auto mask:masks){
  Settings s;s.overviewEnabled=true;s.controlsCollapsed=true;s.theme=theme;s.fontPointSize=pt;s.overviewMetrics=mask;s.overviewCollapsed=false;
  dock.setSettings(s);dock.resize(width,height);settle();
  const auto wanted=count(mask);
  if(dock.width()!=width||dock.height()!=height){std::cerr<<"unexpected dock geometry "<<dock.width()<<"x"<<dock.height()<<" requested "<<width<<"x"<<height<<" font "<<pt<<"\n";return 2;}
  CHECK(view->isVisible());
  if(main->viewport()->height()<=150){std::cerr<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt selected="<<wanted<<" main viewport "<<main->viewport()->height()<<" overview viewport "<<view->viewport()->height()<<" pager "<<pager->isVisible()<<"\n";return 3;}
  const QColor backdrop(ui_detail::themeColors(theme).card);
  quint64 collected=0;QSet<quint64> visited;
  bool first=true;
  for(size_t iteration=0;iteration<=favoriteSpecs.size();++iteration){
   const auto image=view->viewport()->grab().toImage();const auto fullImage=dock.grab().toImage();quint64 displayed=0;int shown=0;int bottom=-1;
   const QRect viewportInDock(view->viewport()->mapTo(&dock,QPoint(0,0)),view->viewport()->size());
   const QRect pagerInDock(pager->mapTo(&dock,QPoint(0,0)),pager->size());
   if(pager->isVisible()&&viewportInDock.intersects(pagerInDock)){std::cerr<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt viewport y="<<viewportInDock.top()<<".."<<viewportInDock.bottom()<<" overlaps pager y="<<pagerInDock.top()<<".."<<pagerInDock.bottom()<<"\n";return 9;}
   for(QWidget *ancestor=view;ancestor&&ancestor!=&dock;ancestor=ancestor->parentWidget()){
    const QRect a(ancestor->mapTo(&dock,QPoint(0,0)),ancestor->size());
    if(!a.contains(viewportInDock)){std::cerr<<"overview viewport outside ancestor "<<ancestor->objectName().toStdString()<<" rect "<<a.x()<<","<<a.y()<<" "<<a.width()<<"x"<<a.height()<<" vs viewport "<<viewportInDock.x()<<","<<viewportInDock.y()<<" "<<viewportInDock.width()<<"x"<<viewportInDock.height()<<"\n";return 10;}
   }
   for(auto *tile:dock.findChildren<QPushButton*>("overviewTile"))if(tile->isVisible()){
    ++shown;++tiles;
    const auto key=tile->property("metricKey").toString();const auto kbit=bit(key);CHECK(kbit&&(mask&kbit)&&!(displayed&kbit));displayed|=kbit;
    const QRect r(tile->mapTo(view->viewport(),QPoint(0,0)),tile->size());
    if(!view->viewport()->rect().contains(r)){
     std::cerr<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt selected="<<wanted<<" tile "<<key.toStdString()<<" rect "<<r.x()<<","<<r.y()<<" "<<r.width()<<"x"<<r.height()<<" viewport "<<view->viewport()->width()<<"x"<<view->viewport()->height()<<"\n";return 4;
    }
    if(std::abs(tile->font().pointSizeF()-pt)>.25){std::cerr<<theme<<" "<<width<<"x"<<height<<" requested "<<pt<<"pt tile "<<key.toStdString()<<" actual "<<tile->font().pointSizeF()<<"pt\n";return 8;}
    CHECK(tile->height()+1>=tile->sizeHint().height());bottom=std::max(bottom,r.bottom());
    QStyleOptionButton option;option.initFrom(tile);option.text=tile->text();
    const auto textRect=tile->style()->subElementRect(QStyle::SE_PushButtonContents,&option,tile);
    const auto lines=tile->text().split('\n');CHECK(lines.size()==2);
    const auto fm=tile->fontMetrics();
    if(textRect.height()+2<fm.height()*2-fm.leading()||fm.horizontalAdvance(lines[0])>textRect.width()+2||fm.horizontalAdvance(lines[1])>textRect.width()+2){
     std::cerr<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt tile "<<key.toStdString()<<" textRect "<<textRect.width()<<"x"<<textRect.height()<<" fontH "<<fm.height()<<" advances "<<fm.horizontalAdvance(lines[0])<<"/"<<fm.horizontalAdvance(lines[1])<<" lines "<<lines.join("|").toStdString()<<"\n";return 5;
    }
    // Rounded bottom corners must be present in the real viewport raster,
    // not cut off by a partially visible final row. Check outermost corner
    // pixels against the theme card backdrop (DPR aware).
    for(auto p:{r.bottomLeft(),r.bottomRight()}){
     if(!near(sample(image,p),backdrop)||!near(sample(fullImage,view->viewport()->mapTo(&dock,p)),backdrop)){std::cerr<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt bottom corner "<<key.toStdString()<<" got "<<sample(image,p).name().toStdString()<<" full "<<sample(fullImage,view->viewport()->mapTo(&dock,p)).name().toStdString()<<" expected "<<backdrop.name().toStdString()<<"\n";return 6;}++corners;
    }
   }
   CHECK(shown>0&&displayed!=0&&bottom<view->viewport()->height());
   CHECK(!view->verticalScrollBar()->isVisible()&&view->verticalScrollBar()->maximum()==0);
   if(first&&mask==OverviewDefault&&height>=620&&pt<=14){if(shown!=5||pager->isVisible()){std::cerr<<"default five did not fit "<<theme<<" "<<width<<"x"<<height<<" "<<pt<<"pt: "<<shown<<"\n";return 7;}}
   first=false;
   if(visited.contains(displayed)){CHECK(collected==mask);break;}
   CHECK((collected&displayed)==0);visited.insert(displayed);collected|=displayed;++pages;
   if(collected==mask){if(visited.size()==1)CHECK(!pager->isVisible());else CHECK(pager->isVisible());break;}
   CHECK(pager->isVisible()&&pager->isEnabled());pager->click();settle();
  }
  CHECK(collected==mask);++cases;
  const QString out=qEnvironmentVariable("DOCTOR_OVERVIEW_SCREENSHOTS");
  if(!out.isEmpty()&&QString(theme)=="cyan"&&width==280&&height==620&&mask==OverviewDefault&&(pt==13||pt==20)){CHECK(dock.grab().save(out+QString("/Overview_%1pt_280x620.png").arg(pt)));}
 }
 std::cout<<"PASS "<<cases<<" overview layout cases; "<<pages<<" whole-row pages, "<<tiles<<" visible complete tiles, "<<corners<<" rounded bottom corner pixels; widths260/280/300, heights500/620/980, fonts10/13/14/20, one/five/eight/all selected, cyan/light; complete page union, main viewport >150\n";
}

#include "ui.h"
#include <QApplication>
#include <QPixmap>
#include <iostream>
using namespace doctor;
static void settle(){for(int n=0;n<12;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);QApplication::processEvents();}}
static bool pixel(const QImage &im, QPoint p, QColor expected,const char *label){
 p=QPoint(qFloor((p.x()+.5)*im.devicePixelRatio()),qFloor((p.y()+.5)*im.devicePixelRatio()));
 if(!im.rect().contains(p)){std::cerr<<"out of bounds "<<label<<"\n";return false;}
 QColor actual=im.pixelColor(p);if(actual.rgba()==expected.rgba())return true;
 std::cerr<<label<<" ("<<p.x()<<","<<p.y()<<") got "<<actual.name(QColor::HexArgb).toStdString()<<" expected "<<expected.name(QColor::HexArgb).toStdString()<<"\n";return false;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);
 // Intentionally start with bright host palette to reproduce the white fallback.
 QWidget parent;QPalette host=parent.palette();host.setColor(QPalette::Window,Qt::white);host.setColor(QPalette::Base,Qt::white);parent.setPalette(host);parent.setAutoFillBackground(true);
 DoctorDock dock(&parent);parent.resize(760,1600);dock.resize(730,1570);dock.move(10,10);parent.show();dock.show();
 auto *metric=dock.findChild<QWidget*>("doctorMetricHost");auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");
 auto *body=scroll->widget();auto *viewport=scroll->viewport();
 QVector<ui_detail::MetricCard*> cards;for(auto *w:metric->findChildren<QWidget*>())if(auto *c=dynamic_cast<ui_detail::MetricCard*>(w))cards<<c;
 if(cards.size()!=9)return 1;
 int checked=0;
 for(const auto *name:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"})for(bool compact:{true,false})for(int width:{280,730}){
  Settings s;s.theme=name;s.compact=compact;dock.setSettings(s);dock.resize(width,1570);settle();
  scroll->ensureWidgetVisible(metric,0,0);settle();
  QColor bg(ui_detail::themeColors(name).bg),cardBg(ui_detail::themeColors(name).card);
  auto hostImage=metric->grab().toImage();auto dockImage=dock.grab().toImage();auto bodyImage=body->grab().toImage();auto scrollImage=viewport->grab().toImage();
  if(!pixel(dockImage,{0,0},bg,"root margin")||!pixel(dockImage,{dock.width()-1,dock.height()-1},bg,"root bottom margin")||
     !pixel(bodyImage,{body->width()-1,body->height()-1},bg,"body margin")||
     !pixel(scrollImage,{viewport->width()-1,viewport->height()-1},bg,"viewport margin"))return 2;
  for(auto *c:cards){
   QPoint origin=c->mapTo(metric,QPoint(0,0));QRect area(origin,c->size());
   for(QPoint p:{area.topLeft(),area.topRight(),area.bottomLeft(),area.bottomRight()}){
    if(!pixel(hostImage,p,bg,"rounded corner in crop")||!pixel(bodyImage,metric->mapTo(body,p),bg,"rounded corner in body"))return 3;
    QPoint dp=metric->mapTo(&dock,p);if(viewport->rect().contains(metric->mapTo(viewport,p))&&!pixel(dockImage,dp,bg,"rounded corner in full dock"))return 4;
    ++checked;
   }
   for(auto *w:c->findChildren<QWidget*>())if(auto *graph=dynamic_cast<ui_detail::SparkGraph*>(w)){
    QPoint pos=graph->mapTo(metric,QPoint(0,0));if(!pixel(hostImage,pos,cardBg,"graph corner"))return 5;
   }
   // 6px grid gutter: sample mid-gap when there is a card below/right.
   for(auto *other:cards)if(other!=c){
    QRect next(other->mapTo(metric,QPoint(0,0)),other->size());
    if(next.top()>area.bottom()&&next.top()-area.bottom()<=8&&next.left()==area.left()){
     QPoint pos(area.center().x(),(area.bottom()+next.top())/2);if(!pixel(hostImage,pos,bg,"vertical card gutter"))return 6;++checked;
    }
    if(next.left()>area.right()&&next.left()-area.right()<=8&&next.top()==area.top()){
     QPoint pos((area.right()+next.left())/2,area.center().y());if(!pixel(hostImage,pos,bg,"horizontal card gutter"))return 7;++checked;
    }
   }
  }
  if(parent.palette().color(QPalette::Window)!=QColor(Qt::white))return 8;
  std::cout<<name<<" "<<(compact?"compact":"expanded")<<" "<<width<<" host "<<hostImage.width()<<"x"<<hostImage.height()<<" PASS\n";
  if(argc>1&&width==730&&compact)hostImage.save(QString::fromLocal8Bit(argv[1])+"/"+name+".png");
 }
 std::cout<<"PASS "<<checked<<" rounded corner/gutter checks, real full dock and cropped metric host, ten palettes both modes both widths; host palette unchanged\n";
}

#include "ui.h"
#include <QApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <iostream>
#include <cassert>
using namespace doctor;
static void settle(){for(int i=0;i<12;++i)QApplication::processEvents();}
int main(int argc,char**argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(650,950);
 Settings s;s.compact=false;s.controlsCollapsed=true;s.expandedOrder=defaultGroupOrder();dock.setSettings(s);dock.show();
 Sample v;v.elapsedMs=1000;v.values={{"fps",60.},{"bitrate_kbps",6000.},{"system_cpu_pct",34.2}};dock.updateView({v},{},1000,10);settle();
 auto card=[&](int n)->QWidget*{for(auto *w:dock.findChildren<QFrame*>("doctorMetric"))if(w->property("doctorGroupIndex").isValid()&&w->property("doctorGroupIndex").toInt()==n)return w;return nullptr;};
 auto* a=card(0);auto*b=card(1);assert(a&&b&&a->isVisible()&&b->isVisible());
 auto *handleA=a->findChild<QWidget*>("doctorCardDragHeader"),*handleB=b->findChild<QWidget*>("doctorCardDragHeader");assert(handleA&&handleB&&handleA->focusPolicy()==Qt::StrongFocus&&!a->findChild<QPushButton*>("doctorCardDragHandle"));auto *titleB=b->findChild<QLabel*>("metricTitle"),*valueB=b->findChild<QLabel*>("metricValue");assert(titleB&&valueB&&titleB->cursor().shape()==Qt::OpenHandCursor&&valueB->cursor().shape()==Qt::OpenHandCursor);
 auto *details=a->findChild<QToolButton*>("metricMore");assert(details&&details->isVisible());details->click();settle();assert(details->isChecked());
 auto graphOf=[](QWidget *card)->ui_detail::SparkGraph*{for(auto *w:card->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(w))return g;return nullptr;};
 auto *graph=graphOf(a);assert(graph);
 const auto oldTitle=a->findChild<QLabel*>("metricTitle")->text();const auto oldValue=a->findChild<QLabel*>("metricValue")->text();
 int changes=0,starts=0;Settings got;
 dock.onSettingsChanged=[&](Settings x){got=x;++changes;};dock.onStart=[&](Settings){++starts;};
 dock.setRunning(true);settle();
 auto mouse=[&](QWidget*w,QEvent::Type type,QPoint p,Qt::MouseButton trigger,Qt::MouseButtons buttons){
  QMouseEvent e(type,QPointF(w->mapFromGlobal(p)),QPointF(p),trigger,buttons,Qt::NoModifier);QApplication::sendEvent(w,&e);
 };
 auto drag=[&](QWidget*w,QPoint dest){const auto orig=w->mapToGlobal(w->rect().center());mouse(w,QEvent::MouseButtonPress,orig,Qt::LeftButton,Qt::LeftButton);mouse(w,QEvent::MouseMove,dest,Qt::NoButton,Qt::LeftButton);settle();assert(dock.findChild<QLabel*>("doctorCompactDragGhost")->isVisible());mouse(w,QEvent::MouseButtonRelease,dest,Qt::LeftButton,Qt::NoButton);settle();};
 drag(titleB,handleA->mapToGlobal(handleA->rect().center()));assert(changes==1&&got.expandedOrder[0]==1&&got.expandedOrder[1]==0&&starts==0);
 assert(card(0)==a&&details->isChecked()&&a->findChild<QLabel*>("metricTitle")->text()==oldTitle&&a->findChild<QLabel*>("metricValue")->text()==oldValue);
 assert(graphOf(a)==graph);
 drag(valueB,handleA->mapToGlobal(handleA->rect().center()));assert(changes==2&&got.expandedOrder[0]==0&&got.expandedOrder[1]==1);
 QKeyEvent key(QEvent::KeyPress,Qt::Key_Down,Qt::AltModifier);QApplication::sendEvent(handleA,&key);settle();assert(changes==3&&got.expandedOrder[0]==1&&got.expandedOrder[1]==0&&starts==0);
 assert(details->isChecked());
 dock.setRunning(false);dock.resize(300,850);settle();assert(card(0)==a&&details->isChecked());
 const auto prior=got.expandedOrder;got.enabledMetrics &= ~MetricBitrate;dock.setSettings(got);settle();assert(card(1)->isHidden());
 got.enabledMetrics|=MetricBitrate;dock.setSettings(got);settle();assert(card(1)==b&&b->isVisible()&&got.expandedOrder==prior&&graphOf(a)==graph);
 std::cout<<"PASS actual expanded cards bidirectional title/value drag without arrow grip, ghost feedback, keyboard order, one settings callback per move, live state/values and Details preserved, responsive reflow keeps card objects. No OBS.\n";
}

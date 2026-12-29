#include "favorites_ui.h"
#include <QApplication>
#include <QScrollBar>
#include <QMouseEvent>
#include <QEventLoop>
#include <QTimer>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<8;++n)QApplication::processEvents();}
static QWidget *row(FavoritesDock &dock,const char *key){
 for(auto *w:dock.findChildren<QWidget*>("favoritesRow"))if(w->property("metricKey").toString()==QLatin1String(key))return w;
 return nullptr;
}
static QLabel *value(FavoritesDock &dock,const char *key){auto *r=row(dock,key);return r?r->findChild<QLabel*>("favoriteValue"):nullptr;}
static int shown(FavoritesDock &dock){int n=0;for(auto *w:dock.findChildren<QWidget*>("favoritesRow"))if(w->isVisible())++n;return n;}
int main(int argc,char **argv){
 QApplication app(argc,argv);const auto hostPalette=app.palette();const auto hostStyle=app.styleSheet();
 FavoritesDock dock;dock.resize(260,240);
 Sample s;s.elapsedMs=1000;s.values={{"fps",60.},{"obs_cpu_pct",4.2},{"system_cpu_pct",20.0},{"system_gpu_pct",35.0},{"disk_active_pct",18.1},{"ram_load_pct",64.},{"ram_available_gib",11.4}};
 s.unavailable["mic_peak_dbfs"]="Not supported";
 auto *select=dock.findChild<QToolButton*>("favoritesSelect");auto *defaults=dock.findChild<QPushButton*>("favoritesDefaults");auto *scroll=dock.findChild<QScrollArea*>();
 CHECK(select&&defaults&&scroll);
 int updates=0;quint64 changed=0;QVector<int> changedOrder;dock.onSettingsChanged=[&](quint64 mask,const QVector<int>&order){++updates;changed=mask;changedOrder=order;};
 dock.updateSample(&s,MetricAll);CHECK(dock.visibleUpdateCount()==0);
 dock.show();settle();CHECK(shown(dock)==5&&dock.visibleUpdateCount()>=1&&value(dock,"fps")->text()=="60.0");
 CHECK(value(dock,"system_cpu_pct")->text()=="20.0 %"&&value(dock,"system_gpu_pct")->text()=="35.0 %");
 CHECK(dock.width()==260&&!scroll->verticalScrollBar()->isVisible());
 std::cout<<"Default 5 rows actual "<<dock.width()<<"x"<<dock.height()<<" viewport "<<scroll->viewport()->width()<<"x"<<scroll->viewport()->height()<<" no scrollbar\n";
 dock.hide();settle();const auto counter=dock.visibleUpdateCount();s.values["fps"]=58.5;dock.updateSample(&s,MetricAll);s.values["fps"]=0.;CHECK(dock.visibleUpdateCount()==counter&&value(dock,"fps")->text()=="60.0");dock.show();settle();CHECK(value(dock,"fps")->text()=="58.5");
 dock.updateSample(&s,MetricCpu);CHECK(value(dock,"fps")->text()==QString::fromUtf8("н/д")&&value(dock,"fps")->toolTip().contains(QString::fromUtf8("отключён")));
 dock.updateSample(nullptr,MetricAll);CHECK(value(dock,"system_cpu_pct")->text()==QString::fromUtf8("н/д"));
 auto *list=dock.findChild<QListWidget*>("metricOrderList");CHECK(list&&list->count()==int(favoriteSpecs.size()));
 auto item=[&](int index){for(int n=0;n<list->count();++n)if(list->item(n)->data(Qt::UserRole).toInt()==index)return list->item(n);return (QListWidgetItem*)nullptr;};
 auto *ramCheck=item(21),*fpsCheck=item(0),*audioCheck=item(13);CHECK(ramCheck&&fpsCheck&&audioCheck&&fpsCheck->checkState()==Qt::Checked&&ramCheck->checkState()==Qt::Unchecked);
 select->click();settle();CHECK(list->isVisible());ramCheck->setCheckState(Qt::Checked);CHECK(updates==1&&(changed&favoriteBit(21))&&shown(dock)==6);
 fpsCheck->setCheckState(Qt::Unchecked);CHECK(updates==2&&!(changed&favoriteBit(0))&&shown(dock)==5);
 audioCheck->setCheckState(Qt::Checked);CHECK(updates==3&&shown(dock)==6);
 dock.updateSample(&s,MetricAll);CHECK(value(dock,"ram_available_gib")->text()==QString::fromUtf8("12.24 ГБ"));
 CHECK(value(dock,"mic_peak_dbfs")->text()==QString::fromUtf8("н/д")&&value(dock,"mic_peak_dbfs")->toolTip().contains(QString::fromUtf8("API не предоставляет")));
 defaults->click();CHECK(updates==4&&changed==FavoriteDefault&&shown(dock)==5);
 select->click();settle();
 Settings set;set.favoriteMetrics=0;dock.setSettings(set);settle();CHECK(shown(dock)==0&&dock.findChild<QLabel*>("favoritesEmpty")->isVisible()&&updates==4);
 set.favoriteMetrics=FavoriteAll;dock.setSettings(set);settle();CHECK(shown(dock)==int(favoriteSpecs.size())&&scroll->verticalScrollBar()->isVisible());
 set.favoriteMetrics=FavoriteDefault;set.fontPointSize=20;set.theme="light";dock.setSettings(set);dock.resize(260,380);settle();dock.updateSample(&s,MetricAll);settle();
 CHECK(shown(dock)==5&&scroll->widget()->width()<=scroll->viewport()->width()+2);
 for(auto *r:dock.findChildren<QWidget*>("favoritesRow"))if(r->isVisible())for(auto *l:r->findChildren<QLabel*>())if(l->isVisible()){
  CHECK(r->rect().contains(QRect(l->mapTo(r,QPoint(0,0)),l->size())));
 }
 CHECK(app.palette()==hostPalette&&app.styleSheet()==hostStyle&&updates==4);
 set.fontPointSize=10;set.theme="cyan";dock.setSettings(set);dock.resize(260,240);s.values["fps"]=60.;dock.updateSample(&s,MetricAll);settle();CHECK(!scroll->verticalScrollBar()->isVisible());
 auto *rows=dock.findChild<QWidget*>("favoritesRows");CHECK(rows&&rows->layout()->count()==5);
 auto keyAt=[&](int n){return rows->layout()->itemAt(n)->widget()->property("metricKey").toString();};
 const auto first=keyAt(0),last=keyAt(4);const auto original=defaultMetricOrder();
 auto mouse=[&](QWidget *w,QEvent::Type type,QPoint global,Qt::MouseButton button,Qt::MouseButtons buttons){
  QMouseEvent e(type,QPointF(w->mapFromGlobal(global)),QPointF(global),button,buttons,Qt::NoModifier);QApplication::sendEvent(w,&e);
 };
 auto drag=[&](int from,int to){
  auto *src=rows->layout()->itemAt(from)->widget();auto *dst=rows->layout()->itemAt(to)->widget();auto *handle=src->findChild<QLabel*>("favoriteGrip");
  QPoint start=handle->mapToGlobal(handle->rect().center()),end=dst->mapToGlobal(dst->rect().center());
  mouse(handle,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);
  mouse(handle,QEvent::MouseMove,end,Qt::NoButton,Qt::LeftButton);
  mouse(handle,QEvent::MouseButtonRelease,end,Qt::LeftButton,Qt::NoButton);settle();
 };
 auto *handle=rows->layout()->itemAt(0)->widget()->findChild<QLabel*>("favoriteGrip");CHECK(handle);
 const QPoint click=handle->mapToGlobal(handle->rect().center());mouse(handle,QEvent::MouseButtonPress,click,Qt::LeftButton,Qt::LeftButton);mouse(handle,QEvent::MouseButtonRelease,click,Qt::LeftButton,Qt::NoButton);CHECK(updates==4&&keyAt(0)==first);
 drag(0,4);CHECK(updates==5&&changed==FavoriteDefault&&keyAt(4)==first&&keyAt(3)==last);
 for(int n=0;n<original.size();++n)if(!(FavoriteDefault&favoriteBit(size_t(original[n]))))CHECK(changedOrder[n]==original[n]);
 drag(4,0);CHECK(updates==6&&changedOrder==original&&keyAt(0)==first&&keyAt(4)==last);
 // A canceled drag (mouse leaves viewport) must not reorder.
 handle=rows->layout()->itemAt(0)->widget()->findChild<QLabel*>("favoriteGrip");const auto start=handle->mapToGlobal(handle->rect().center());const auto outside=dock.mapToGlobal(QPoint(-100,-100));
 mouse(handle,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);mouse(handle,QEvent::MouseMove,outside,Qt::NoButton,Qt::LeftButton);mouse(handle,QEvent::MouseButtonRelease,outside,Qt::LeftButton,Qt::NoButton);CHECK(updates==6&&keyAt(0)==first);
 const QString screenshots=qEnvironmentVariable("DOCTOR_FAVORITES_SCREENSHOTS");if(!screenshots.isEmpty())CHECK(dock.grab().save(screenshots+"/Doctor_V125_Favorites.png"));
 // With more rows than fit, holding the pointer near the viewport edge
 // scrolls while dragging; release commits exactly one reorder.
 set.favoriteMetrics=FavoriteAll;set.favoriteOrder=defaultMetricOrder();dock.setSettings(set);settle();
 scroll->verticalScrollBar()->setValue(0);settle();CHECK(scroll->verticalScrollBar()->maximum()>0);
 handle=rows->layout()->itemAt(0)->widget()->findChild<QLabel*>("favoriteGrip");const auto edgeStart=handle->mapToGlobal(handle->rect().center());const auto edge=scroll->viewport()->mapToGlobal(QPoint(scroll->viewport()->width()/2,scroll->viewport()->height()-5));
 mouse(handle,QEvent::MouseButtonPress,edgeStart,Qt::LeftButton,Qt::LeftButton);mouse(handle,QEvent::MouseMove,edge,Qt::NoButton,Qt::LeftButton);
 QEventLoop wait;QTimer::singleShot(220,&wait,&QEventLoop::quit);wait.exec();CHECK(scroll->verticalScrollBar()->value()>0&&updates==6);
 mouse(handle,QEvent::MouseButtonRelease,edge,Qt::LeftButton,Qt::NoButton);settle();CHECK(updates==7&&changed==FavoriteAll&&changedOrder!=defaultMetricOrder());
 std::cout<<"PASS direct mouse row drag both directions, no click/cancel callback, unchecked order preserved; 40 metric choices (legacy standalone fixture only; not registered), default five without scrollbar, independently selected display not acquisition, actual values/GB/reasons, hidden latest sample copy/unchanged refresh count, reset defaults, all-off/all-on, narrow 20pt light theme and host unchanged\n";
}

#include "popout_monitor.h"
#include <QtWidgets/QApplication>
#include <QtCore/QEventLoop>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
using namespace doctor;
int main(int argc,char **argv){
 QApplication app(argc,argv); QWidget obsMain;obsMain.setAttribute(Qt::WA_DontShowOnScreen,true);const auto original=obsMain.windowFlags();PopoutMonitor m(&obsMain);m.setAttribute(Qt::WA_DontShowOnScreen,true);int writes=0;bool pin=false;QRect saved;
 m.onPreferencesChanged=[&](bool p,QRect g){++writes;pin=p;saved=g;};
 Settings s;s.overviewMetrics=favoriteBit(13);s.popoutMetrics=favoriteBit(0)|favoriteBit(10)|favoriteBit(23)|favoriteBit(20);s.popoutOrder={23,10,0,20};s.popoutX=99999;s.popoutY=-99999;s.popoutW=800;s.popoutH=600;s.theme="light";
 m.setSettings(s);CHECK(!m.isVisible()&&writes==0);Sample sample;sample.elapsedMs=1000;sample.values={{"fps",59.94},{"system_cpu_pct",31.},{"system_gpu_pct",42.},{"ram_load_pct",63.}};m.updateSamples({sample},MetricAll,true);CHECK(m.visibleRefreshCount()==0);
 m.openMonitor();app.processEvents();CHECK(m.isVisible()&&m.isWindow()&&m.testAttribute(Qt::WA_ShowWithoutActivating)&&writes==0);CHECK(QGuiApplication::primaryScreen()->availableGeometry().intersects(m.geometry()));
 auto cards=m.findChildren<QFrame*>("doctorPopoutCard");CHECK(cards.size()==4);auto *layout=cards.first()->parentWidget()->layout()->itemAt(0)->layout();CHECK(layout->itemAt(0)->widget()->property("metricIndex").toInt()==23&&layout->itemAt(1)->widget()->property("metricIndex").toInt()==10&&layout->itemAt(2)->widget()->property("metricIndex").toInt()==0);
 // Independent presentation and top-level behavior, including parent hide.
 obsMain.show();app.processEvents();obsMain.hide();app.processEvents();CHECK(m.isVisible()&&m.parentWidget()==nullptr);
 auto settle=[&]{for(int n=0;n<6;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);app.processEvents();}};
 m.resize(320,400);settle();CHECK(cards[0]->x()==cards[1]->x()&&cards[1]->y()>cards[0]->y());
 m.resize(660,320);settle();CHECK(cards[0]->x()<cards[1]->x()&&cards[0]->y()==cards[1]->y());CHECK(cards[2]->y()>cards[0]->y());
 for(auto *c:cards)CHECK(c->height()<120);
 QVector<Sample> history;for(int n=0;n<120;++n){auto x=sample;x.elapsedMs=n*1000;x.values["fps"]=58.+std::sin(n*.24)*1.5;x.values["system_cpu_pct"]=28.+10*std::cos(n*.22);x.values["system_gpu_pct"]=51.+9*std::sin(n*.16);x.values["ram_load_pct"]=61.+n*.03;history.append(x);}m.updateSamples(history,MetricAll,true);settle();
 if(argc>1)CHECK(m.grab().save(QString::fromLocal8Bit(argv[1])));
 m.updateSamples({sample},MetricAll,true);
 auto get=[&](const QString &key)->QLabel*{for(auto *l:m.findChildren<QLabel*>("doctorPopoutValue"))if(l->property("metricKey").toString()==key)return l;return nullptr;};
 CHECK(get("fps")&&get("fps")->text()==ui_detail::number(&sample,"fps"));CHECK(get("system_gpu_pct")->text()==ui_detail::number(&sample,"system_gpu_pct"));m.updateSamples({sample},MetricCpu,true);CHECK(get("fps")->text()==QString::fromUtf8("н/д")&&get("system_gpu_pct")->text()==QString::fromUtf8("н/д")&&get("system_cpu_pct")->text()==ui_detail::number(&sample,"system_cpu_pct"));
 auto *toggle=m.findChild<QCheckBox*>("doctorPopoutPin");CHECK(toggle);toggle->setChecked(true);app.processEvents();CHECK(m.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&pin&&writes==1&&m.isVisible()&&obsMain.windowFlags()==original);
 toggle->setChecked(false);app.processEvents();CHECK(!m.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&!pin&&writes==2&&m.isVisible());
 auto target=m.geometry().adjusted(0,0,-20,-20);m.setGeometry(target);QEventLoop loop;QTimer::singleShot(650,&loop,&QEventLoop::quit);loop.exec();CHECK(writes==3&&saved.size()==m.geometry().size());
 m.close();app.processEvents();CHECK(!m.isVisible());auto count=m.visibleRefreshCount();sample.values["fps"]=48.;m.updateSamples({sample},MetricAll,false);CHECK(m.visibleRefreshCount()==count);m.openMonitor();app.processEvents();CHECK(m.isVisible()&&m.visibleRefreshCount()>count&&get("fps")->text()==ui_detail::number(&sample,"fps"));CHECK(m.findChild<QLabel*>("doctorPopoutStatus")->text().contains(QString::fromUtf8("остановлено")));
 // Virtual multi-monitor placement must accept negative X and spanning rects.
 const QVector<QRect> screens{QRect(-1920,0,1920,1080),QRect(0,0,1920,1080)};
 const QRect left(-1600,120,500,300),spanning(-200,100,650,300);
 CHECK(PopoutMonitor::clampedGeometry(left,screens,screens[1])==left);
 CHECK(PopoutMonitor::clampedGeometry(spanning,screens,screens[1])==spanning);
 CHECK(screens[1].intersects(PopoutMonitor::clampedGeometry(QRect(8000,8000,500,300),screens,screens[1])));
 // Explicit selection dialog, independent overview; checkbox and order callback.
 int changes=0;quint64 changedMask=0;QVector<int> changedOrder;
 m.onSelectionChanged=[&](quint64 mask,const QVector<int>&order){++changes;changedMask=mask;changedOrder=order;};
 QTimer::singleShot(0,&m,[&]{auto *d=m.findChild<QDialog*>("doctorPopoutSelection");if(!d)return;auto *list=d->findChild<QListWidget*>("metricOrderList");if(!list)return;for(int i=0;i<list->count();++i)if(list->item(i)->data(Qt::UserRole).toInt()==13){list->item(i)->setCheckState(Qt::Checked);list->setCurrentRow(i);break;}d->findChild<QPushButton*>("metricOrderUp")->click();d->accept();});
 m.findChild<QPushButton*>("doctorPopoutChoose")->click();settle();CHECK(changes==1&&(changedMask&favoriteBit(13))&&changedOrder.size()==favoriteSpecs.size());CHECK(m.findChildren<QFrame*>("doctorPopoutCard").size()==5);
 s.popoutMetrics=changedMask;s.popoutOrder=changedOrder;s.overviewMetrics=0;s.overviewOrder={1};m.setSettings(s);settle();CHECK(m.findChildren<QFrame*>("doctorPopoutCard").size()==5&&changes==1);
 s.popoutX=m.x();s.popoutY=m.y();s.popoutW=m.width();s.popoutH=m.height();s.fontPointSize=20;s.theme="violet";m.setSettings(s);app.processEvents();CHECK(!m.grab().isNull());const auto displays=QGuiApplication::screens();if(displays.size()>1){const auto previous=m.geometry();auto *other=displays[1];const auto area=other->availableGeometry();if(area.width()>=240&&area.height()>=180){const auto pinned=m.windowFlags().testFlag(Qt::WindowStaysOnTopHint);m.setGeometry(QRect(area.topLeft()+QPoint(20,20),QSize(std::min(400,area.width()-40),std::min(280,area.height()-40))));settle();CHECK(m.isVisible()&&area.intersects(m.geometry())&&m.windowFlags().testFlag(Qt::WindowStaysOnTopHint)==pinned);m.setGeometry(previous);settle();std::cout<<"Actual secondary-screen move of test window PASS\n";}}else std::cout<<"Only one screen exposed to native fixture; virtual multi-monitor geometry tested\n";m.close();
 CHECK(obsMain.windowFlags()==original);std::cout<<"Popout monitor: independent topmost, clamped geometry, debounce, shared ordered samples, mask, hidden refresh gating, close/reopen PASS\n";
}


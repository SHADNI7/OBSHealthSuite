#include "../../hud/src/plugin.cpp"
OBS_DECLARE_MODULE()
#include "ui.h"
#include <QMainWindow>
#include <QDockWidget>
#include <QTabBar>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QDebug>
static void settle(){for(int i=0;i<15;++i){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);QApplication::processEvents();}}
static QDockWidget* dock(QMainWindow& main,const QString& name,QWidget* content){auto* d=new QDockWidget(name,&main);d->setObjectName(name);d->setWidget(content);main.addDockWidget(Qt::LeftDockWidgetArea,d);return d;}
static QWidget* peer(){auto* w=new QWidget;w->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);auto* l=new QVBoxLayout(w);l->addWidget(new QLabel("Peer panel"));l->addStretch();return w;}
static bool sendDrag(QMainWindow &main,QPoint p,int dy){
 // MainWindow's actual dock splitter resides between the tab stack and Scenes.
 auto *target=main.childAt(p);if(!target)target=&main;
 auto local=target->mapFrom(&main,p);auto global=main.mapToGlobal(p);
 QMouseEvent press(QEvent::MouseButtonPress,local,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(target,&press);settle();
 for(int i=1;i<=8;++i){QPoint dest=p+QPoint(0,dy*i/8);QMouseEvent move(QEvent::MouseMove,target->mapFrom(&main,dest),main.mapToGlobal(dest),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(target,&move);settle();}
 QPoint dest=p+QPoint(0,dy);QMouseEvent release(QEvent::MouseButtonRelease,target->mapFrom(&main,dest),main.mapToGlobal(dest),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(target,&release);settle();return true;
}
int main(int argc,char**argv){QApplication app(argc,argv);qInstallMessageHandler([](QtMsgType,const QMessageLogContext&,const QString& msg){fprintf(stdout,"%s\n",msg.toUtf8().constData());fflush(stdout);});ru=true;Metrics m;dataHud=&m;QTemporaryDir dir;if(!dir.isValid())return 2;
 QMainWindow main;main.setAttribute(Qt::WA_DontShowOnScreen,true);main.setDockNestingEnabled(true);main.setCentralWidget(new QWidget);main.resize(1250,900);
 auto* h=buildHudDock(dir.filePath("hud-state.json"));auto* d=new doctor::DoctorDock;doctor::Settings settings;d->setSettings(settings);
 for(auto* w:{h,static_cast<QWidget*>(d)})qInfo()<<w->objectName()<<"min"<<w->minimumSize()<<"max"<<w->maximumSize()<<"minHint"<<w->minimumSizeHint()<<"policy"<<w->sizePolicy();
 auto* dh=dock(main,"Stream Health HUD",h);auto* ds=dock(main,"Scenes",peer());main.splitDockWidget(dh,ds,Qt::Vertical);auto* doctorHost=new health_suite::DockScrollHost(d,"doctorDockScrollHost");auto* dd=dock(main,"OBS Stability Doctor",doctorHost);auto* p1=dock(main,"ClipDock",peer());auto* p2=dock(main,"StreamTimerHUD",peer());main.tabifyDockWidget(dh,dd);main.tabifyDockWidget(dh,p1);main.tabifyDockWidget(dh,p2);main.show();settle();main.resizeDocks({dh},{420},Qt::Horizontal);main.resizeDocks({dh,ds},{600,280},Qt::Vertical);settle();
 const auto out=qEnvironmentVariable("DOCK_RESIZE_SHOTS");
 for(auto *tab:{dh,dd,p1,p2}){
  tab->raise();settle();main.resizeDocks({dh,ds},{600,280},Qt::Vertical);settle();qInfo()<<"tab"<<tab->objectName()<<"rect"<<tab->geometry()<<"scenes"<<ds->geometry()<<"minHint"<<tab->minimumSizeHint()<<"max"<<tab->maximumSize()<<"Doctor"<<d->minimumSizeHint();
  int before=ds->y(),x=tab->geometry().center().x(),y=ds->y()-2;QPoint sep(x,y);qInfo()<<"separator"<<sep<<"target"<<main.childAt(sep);
  sendDrag(main,sep,175-before);int down=ds->y();qInfo()<<"drag up"<<before<<"->"<<down;
  if(down>210||down>=before-60){qInfo()<<"BLOCKED UP";return 3;}
  sendDrag(main,QPoint(x,ds->y()-2),330);int up=ds->y();qInfo()<<"drag down"<<down<<"->"<<up;if(up<=down+260){qInfo()<<"BLOCKED DOWN";return 4;}
  if(tab==dd&&doctorHost->verticalScrollBar()->maximum()>0){qInfo()<<"Unexpected outer scroll at tall height"<<doctorHost->verticalScrollBar()->maximum()<<"viewport"<<doctorHost->viewport()->size()<<"content"<<d->size();return 11;}
  if(!out.isEmpty())main.grab().save(out+QString("/tall_%1.png").arg(tab->objectName().replace(' ','_')));
  sendDrag(main,QPoint(x,ds->y()-2),175-up);settle();
  if(ds->y()>210)return 6;
  if(tab==dh||tab==dd){
   auto* sc=tab==dh?static_cast<QScrollArea*>(h):static_cast<QScrollArea*>(doctorHost);
   if(sc->verticalScrollBar()->maximum()<=0)return 7;
   auto* first=tab==dh?h->findChild<QToolButton*>("hudControlsToggle"):d->findChild<QWidget*>("doctorTitle");
   auto* last=tab==dh?h->findChild<QWidget*>("hudEventLog"):nullptr;
   if(tab==dd)for(auto* label:d->findChildren<QLabel*>())if(label->text()=="by SHADNI"){last=label;break;}
   if(!first||!last)return 8;
   sc->ensureWidgetVisible(first,0,0);settle();QRect firstRect(first->mapTo(sc->viewport(),QPoint()),first->size());if(!firstRect.intersects(sc->viewport()->rect()))return 9;
   if(!out.isEmpty())main.grab().save(out+QString("/short_top_%1.png").arg(tab->objectName().replace(' ','_')));
   sc->ensureWidgetVisible(last,0,0);settle();QRect lastRect(last->mapTo(sc->viewport(),QPoint()),last->size());if(!lastRect.intersects(sc->viewport()->rect()))return 10;
   if(!out.isEmpty())main.grab().save(out+QString("/short_bottom_%1.png").arg(tab->objectName().replace(' ','_')));
   qInfo()<<"PASS small dock access top and bottom"<<tab->objectName()<<"viewport"<<sc->viewport()->size()<<"range"<<sc->verticalScrollBar()->maximum();
  }
 }
 main.resizeDocks({dh,ds},{130,760},Qt::Vertical);settle();qInfo()<<"small top scene.y"<<ds->y()<<"doctor minimum hint"<<d->minimumSizeHint()<<"HUD minimum hint"<<h->minimumSizeHint();
 main.resize(1000,700);settle();qInfo()<<"resized"<<main.size()<<dh->geometry()<<dd->geometry()<<ds->geometry();qInfo()<<"PASS active drag both directions across four tab peers";dataHud=nullptr;return 0;
}
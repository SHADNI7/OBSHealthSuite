#include "dock_layout.h"
#include <QApplication>
#include <QTemporaryDir>
#include <QLabel>
#include <QTabBar>
#include <QDebug>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
struct Window:QMainWindow {
 QDockWidget *main=nullptr,*fav=nullptr,*other=nullptr;
 QDockWidget *make(const char *id){auto *d=new QDockWidget(id,this);d->setObjectName(id);d->setWidget(new QLabel(id));addDockWidget(Qt::RightDockWidgetArea,d);return d;}
 Window(){resize(760,560);setCentralWidget(new QLabel("central"));other=make("unrelated");main=make("obsStabilityDoctor");fav=make("obs-stability-doctor-favorites");}
 void obsDefaults(){for(auto *d:{main,fav}){d->hide();d->setFloating(true);}}
};
static void events(){for(int i=0;i<5;++i)QApplication::processEvents();}
static QJsonObject read(const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(f.readAll()).object().value("docks").toObject();}
int main(int argc,char **argv){
 QApplication app(argc,argv);QTemporaryDir tmp;const auto path=tmp.filePath("dock-layout.json");CHECK(tmp.isValid());
 QByteArray savedNative;
 {
  Window w;w.show();events();w.addDockWidget(Qt::LeftDockWidgetArea,w.main);w.tabifyDockWidget(w.other,w.fav);w.other->raise();events();
  DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,w.saveState());events();
  CHECK(w.dockWidgetArea(w.main)==Qt::LeftDockWidgetArea);CHECK(w.tabifiedDockWidgets(w.other).contains(w.fav));
  // Inactive tab remains explicitly shown; do not infer isHidden from visibilityChanged.
  tr.stop();auto values=read(path);CHECK(values.value(w.fav->objectName()).toObject().value("visible").toBool());
  w.fav->setFloating(true);w.fav->setGeometry(90,100,300,220);w.fav->show();events();
  savedNative=w.saveState();tr.start(&w,w.main,w.fav,path,savedNative);events();w.main->hide();events();tr.stop();
  values=read(path);CHECK(!values.value(w.main->objectName()).toObject().value("visible").toBool());CHECK(values.value(w.fav->objectName()).toObject().value("floating").toBool());
 }
 {
  Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(savedNative));events();
  const auto nativeGeometry=w.fav->geometry();const auto nativeArea=w.dockWidgetArea(w.main);const auto nativeOther=w.other->geometry();const auto nativeVisible=!w.main->isHidden();
  DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,savedNative);events();CHECK(w.fav->geometry()==nativeGeometry);CHECK(w.dockWidgetArea(w.main)==nativeArea);CHECK((!w.main->isHidden())==nativeVisible);CHECK(w.other->geometry()==nativeOther);tr.stop();
  // Save explicit hidden main and a valid floating favorites geometry for missing native case.
  w.main->hide();w.fav->setFloating(true);w.fav->setGeometry(100,110,310,230);w.fav->show();events();tr.start(&w,w.main,w.fav,path,w.saveState());events();tr.stop();
 }
 {
  Window w;w.obsDefaults();w.show();events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,QByteArray{});events();CHECK(w.main->isHidden());CHECK(!w.main->isFloating());CHECK(w.dockWidgetArea(w.main)==Qt::LeftDockWidgetArea);CHECK(w.fav->isFloating());CHECK(!w.fav->isHidden());CHECK(w.fav->geometry()==QRect(100,110,310,230));tr.stop();
 }
 {
  // Legacy/native state contains unrelated only. Fallback may apply own docks only.
  QMainWindow old;auto *other=new QDockWidget("unrelated",&old);other->setObjectName("unrelated");old.addDockWidget(Qt::RightDockWidgetArea,other);const auto missing=old.saveState();
  Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(missing));events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,missing);events();CHECK(w.fav->isFloating());CHECK(!w.fav->isHidden());CHECK(w.dockWidgetArea(w.other)==Qt::RightDockWidgetArea);tr.stop();
 }
 {
  Window w;w.show();events();w.fav->setFloating(true);w.fav->setGeometry(20000,20000,310,230);w.fav->show();events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,w.saveState());events();CHECK(QGuiApplication::primaryScreen()->availableGeometry().intersects(w.fav->geometry()));tr.stop();
 }
 {
  // Native Qt loses floating maximized flag; matching digest restores the
  // explicit maximized state and normal geometry, changed state does not.
  QByteArray maxNative;
  {Window w;w.show();events();w.fav->setFloating(true);w.fav->setGeometry(100,110,310,230);w.fav->showMaximized();events();CHECK(w.fav->isMaximized());maxNative=w.saveState();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,maxNative);events();tr.stop(maxNative);CHECK(read(path).value(w.fav->objectName()).toObject().value("maximized").toBool());}
  {Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(maxNative));events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,maxNative);events();CHECK(w.fav->isMaximized());CHECK(w.fav->normalGeometry()==QRect(100,110,310,230));tr.stop();}
  {Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(maxNative));events();w.fav->setGeometry(130,140,320,240);events();const auto changed=w.saveState();CHECK(changed!=maxNative);DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,changed);events();CHECK(!w.fav->isMaximized());CHECK(w.fav->geometry()==QRect(130,140,320,240));tr.stop();}
 }
 {
  // Simulate the observed Windows restart flaw: native state is valid and
  // matches the backup, but an explicitly hidden right dock starts floating.
  QByteArray hiddenNative,unopenedNative;
  {Window w;w.show();events();w.fav->hide();events();hiddenNative=w.saveState();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,hiddenNative);tr.stop(hiddenNative);const auto saved=read(path).value(w.fav->objectName()).toObject();CHECK(!saved.value("visible").toBool()&&!saved.value("floating").toBool()&&saved.value("area").toInt()==Qt::RightDockWidgetArea);}
  {Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(hiddenNative));w.fav->setFloating(true);w.fav->hide();events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,hiddenNative);events();CHECK(w.fav->isHidden()&&w.fav->isFloating());unopenedNative=w.saveState();tr.stop(unopenedNative);const auto saved=read(path).value(w.fav->objectName()).toObject();CHECK(!saved.value("visible").toBool()&&!saved.value("floating").toBool()&&saved.value("area").toInt()==Qt::RightDockWidgetArea);}
  {Window w;w.obsDefaults();w.show();events();CHECK(w.restoreState(unopenedNative));events();CHECK(w.fav->isFloating()&&w.fav->isHidden());DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,unopenedNative);events();CHECK(w.fav->isHidden());{QSignalBlocker blocked(w.fav);w.fav->show();}events();CHECK(!w.fav->isFloating()&&!w.fav->isHidden());CHECK(w.dockWidgetArea(w.fav)==Qt::RightDockWidgetArea);CHECK(w.dockWidgetArea(w.other)==Qt::RightDockWidgetArea);w.fav->setFloating(true);events();CHECK(w.fav->isFloating());tr.stop();}
 }
 {
  // Invalid fallback file does not corrupt native state or show hidden default docks.
  QFile f(path);CHECK(f.open(QIODevice::WriteOnly|QIODevice::Truncate));f.write("not JSON");f.close();Window w;w.obsDefaults();w.show();events();DockLayoutTracker tr;tr.start(&w,w.main,w.fav,path,{});events();CHECK(w.main->isHidden()&&w.fav->isHidden());tr.stop();
 }
 std::cout<<"PASS own two-dock state, inactive tabs, native precedence and unrelated preservation, explicit hidden, missing native fallback, inaccessible screen geometry, maximized digest repair, hidden first-show repair across unopened restart, invalid JSON\n";
}

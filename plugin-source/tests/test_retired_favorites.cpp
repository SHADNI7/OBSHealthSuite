#include "dock_layout.h"
#include <QApplication>
#include <QTemporaryDir>
#include <QDockWidget>
#include <QJsonDocument>
#include <QFile>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static QJsonObject read(QString path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(f.readAll()).object();}
static bool write(QString path,QJsonObject obj){QFile f(path);return f.open(QIODevice::WriteOnly)&&f.write(QJsonDocument(obj).toJson())>0;}
int main(int argc,char **argv){QApplication a(argc,argv);QTemporaryDir temp;CHECK(temp.isValid());auto path=temp.filePath("dock-layout.json");
 QMainWindow previous;QDockWidget oldMain("Main",&previous),oldFavorite("Retired",&previous),oldOther("Stock",&previous);oldMain.setObjectName("obsStabilityDoctor");oldFavorite.setObjectName("obs-stability-doctor-favorites");oldOther.setObjectName("stockDock");previous.addDockWidget(Qt::LeftDockWidgetArea,&oldMain);previous.addDockWidget(Qt::RightDockWidgetArea,&oldFavorite);previous.addDockWidget(Qt::BottomDockWidgetArea,&oldOther);auto native=previous.saveState();
 const QJsonObject mainSaved{{"visible",true},{"floating",false},{"area",int(Qt::LeftDockWidgetArea)}};const QJsonObject favSaved{{"visible",true},{"floating",true},{"area",int(Qt::RightDockWidgetArea)}};
 QJsonObject old{{"schema","1"},{"docks",QJsonObject{{"obsStabilityDoctor",mainSaved},{"obs-stability-doctor-favorites",favSaved}}},{"native_stamp",QString::fromLatin1(QCryptographicHash::hash(native,QCryptographicHash::Sha256).toHex())},{"extra","preserve"}};CHECK(write(path,old));
 QMainWindow now;QDockWidget main("Main",&now),other("Stock",&now);main.setObjectName("obsStabilityDoctor");other.setObjectName("stockDock");now.addDockWidget(Qt::RightDockWidgetArea,&main);now.addDockWidget(Qt::TopDockWidgetArea,&other);CHECK(now.restoreState(native));
 auto beforeMain=now.dockWidgetArea(&main),beforeOther=now.dockWidgetArea(&other);DockLayoutTracker tracker;tracker.start(&now,&main,nullptr,path,native);
 const auto saved=read(path);CHECK(saved["docks"].toObject()["obsStabilityDoctor"].toObject()==mainSaved);CHECK(!saved["docks"].toObject().contains("obs-stability-doctor-favorites"));CHECK(saved["extra"]==old["extra"]&&saved["native_stamp"]==old["native_stamp"]);CHECK(now.dockWidgetArea(&main)==beforeMain&&now.dockWidgetArea(&other)==beforeOther);CHECK(!now.findChild<QDockWidget*>("obs-stability-doctor-favorites"));tracker.stop();
 std::cout<<"PASS retired Favorites record removed from module-owned backup without creating retired dock or modifying main/stock positions/native stamp\n";}

#include "floating_pin.h"
#include "model.h"
#include <QApplication>
#include <QMainWindow>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<8;i++)QApplication::processEvents();}
int main(int argc,char **argv){QApplication a(argc,argv);QMainWindow main;main.resize(800,600);QDockWidget dock("Doctor",&main),other("Other",&main);dock.setObjectName("obsStabilityDoctor");other.setObjectName("stock");main.addDockWidget(Qt::LeftDockWidgetArea,&dock);main.addDockWidget(Qt::RightDockWidgetArea,&other);main.show();settle();auto parentFlags=main.windowFlags(),otherFlags=other.windowFlags();FloatingPin pin;bool available=true;pin.onAvailability=[&](bool v){available=v;};pin.attach(&dock);CHECK(!available&&!dock.isFloating());pin.setPreference(true);CHECK(main.windowFlags()==parentFlags&&other.windowFlags()==otherFlags&&!dock.isFloating());
 dock.setFloating(true);dock.setGeometry(120,150,360,400);dock.show();settle();CHECK(available&&dock.isFloating()&&dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&dock.isVisible());auto geometry=dock.geometry();pin.setPreference(false);settle();CHECK(dock.isFloating()&&dock.geometry()==geometry&&!dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint)&&dock.isVisible());
 dock.hide();settle();pin.setPreference(true);settle();CHECK(dock.isHidden()&&dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint));dock.show();settle();CHECK(dock.isVisible());dock.setFloating(false);settle();CHECK(!available&&!dock.isFloating()&&main.windowFlags()==parentFlags&&other.windowFlags()==otherFlags);dock.setFloating(true);dock.show();settle();CHECK(available&&dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint));
 dock.setWindowState(Qt::WindowMinimized);settle();CHECK(dock.isMinimized());pin.setPreference(false);settle();CHECK(dock.isMinimized()&&dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint));dock.setWindowState(Qt::WindowNoState);dock.show();settle();CHECK(!dock.isMinimized()&&!dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint));pin.setPreference(true);settle();CHECK(main.windowFlags()==parentFlags&&other.windowFlags()==otherFlags);
 Settings s;s.alwaysOnTop=true;CHECK(settingsFromJson(settingsJson(s)).alwaysOnTop&&!settingsFromJson({}).alwaysOnTop);pin.detach();
 std::cout<<"PASS own floating dock pin/unpin, geometry, hidden/minimized, dock/refloat, persisted default and unchanged host/other flags\n";
}

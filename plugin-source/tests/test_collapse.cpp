#include "ui.h"
#include <QApplication>
#include <QJsonObject>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<8;++i)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);
 CHECK(!settingsFromJson(QJsonObject{}).controlsCollapsed);
 Settings saved;saved.controlsCollapsed=true;saved.live=true;saved.minutes=15;
 CHECK(settingsFromJson(settingsJson(saved)).controlsCollapsed);
 CHECK(!resetAppearance(saved).controlsCollapsed&&resetAppearance(saved).live&&resetAppearance(saved).minutes==15);
 DoctorDock dock;dock.resize(730,1080);dock.show();settle();
 auto *toggle=dock.findChild<QToolButton*>("doctorControlsToggle");
 auto *summary=dock.findChild<QLabel*>("doctorControlsSummary");
 auto *duration=dock.findChild<QComboBox*>("doctorDuration");
 auto *start=dock.findChild<QPushButton*>("doctorStart"),*stop=dock.findChild<QPushButton*>("doctorStop");
 auto *overall=dock.findChild<QLabel*>("overallTitle");CHECK(toggle&&summary&&duration&&start&&stop&&overall);
 auto *frame=toggle->parentWidget();CHECK(frame&&toggle->isChecked()&&duration->isVisible()&&overall->isVisible()&&!summary->isVisible());
 int changes=0,starts=0,stops=0,resets=0,exports=0;Settings last;
 dock.onSettingsChanged=[&](Settings s){++changes;last=s;};dock.onStart=[&](Settings){++starts;};dock.onStop=[&]{++stops;};dock.onReset=[&]{++resets;};dock.onExport=[&]{++exports;};
 for(auto theme:{"cyan","light"}){
  Settings s;s.theme=theme;s.minutes=15;dock.setSettings(s);settle();
  int expanded=frame->height();int before=changes;
  toggle->click();settle();CHECK(changes==before+1&&last.controlsCollapsed&&!toggle->isChecked()&&!duration->isVisible()&&!overall->isVisible()&&summary->isVisible()&&frame->height()+70<expanded);
  CHECK(summary->text().contains(QString::fromUtf8("Ожидание")));
  toggle->click();settle();CHECK(changes==before+2&&!last.controlsCollapsed&&duration->isVisible()&&overall->isVisible()&&!summary->isVisible()&&duration->currentData()==15);
  dock.setRunning(true);settle();
  QVector<Sample> samples;for(int n=0;n<12;++n){Sample x;x.elapsedMs=n*1000;x.values={{"fps",60.}};samples<<x;}
  dock.updateView(samples,{},11000,15);toggle->click();settle();
  CHECK(summary->isVisible()&&summary->text().contains(QString::fromUtf8("Замер"))&&summary->text().contains("00:00:11")&&stop->isEnabled()&&!start->isEnabled());
  dock.updateView(samples,{},17000,15);settle();CHECK(summary->text().contains("00:00:17"));
  toggle->click();settle();CHECK(stop->isVisible()&&stop->isEnabled()&&!duration->isEnabled());
  dock.setRunning(false);dock.setLiveMonitoring(true);toggle->click();settle();
  CHECK(summary->text().contains(QString::fromUtf8("Мониторинг"))&&summary->isVisible()&&!duration->isVisible());
  toggle->click();settle();CHECK(duration->isVisible()&&!duration->isEnabled());
  dock.setLiveMonitoring(false);dock.updateView({}, {},0,15);
  Settings restored;restored.theme=theme;restored.controlsCollapsed=true;before=changes;dock.setSettings(restored);settle();
  CHECK(changes==before&&!toggle->isChecked()&&summary->isVisible()&&!duration->isVisible());
  dock.setSettings(resetAppearance(restored));settle();CHECK(toggle->isChecked()&&duration->isVisible());
 }
 CHECK(starts==0&&stops==0&&resets==0&&exports==0);
 std::cout<<"PASS collapsed test controls reduce height, preserve sample progression, live/formal state, controls and saved preference; default expanded, appearance reset, no observation callbacks, dark/light\n";
}

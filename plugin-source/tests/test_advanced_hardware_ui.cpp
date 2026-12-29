#include "ui.h"
#include <QtWidgets/QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<12;++i)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(400,930);Settings s;s.controlsCollapsed=true;s.compact=false;s.enabledMetrics=0;dock.setSettings(s);dock.show();settle();
 auto *start=dock.findChild<QPushButton*>("doctorStart");auto *live=dock.findChild<QCheckBox*>("doctorLive");auto *toggle=dock.findChild<QToolButton*>("doctorAdvancedHardware");auto *host=dock.findChild<QWidget*>("doctorAdvancedHardwareHost");
 CHECK(start&&toggle&&host&&!start->isEnabled()&&!toggle->isVisible()&&!host->isVisible());
 auto *disks=dock.findChild<QCheckBox*>("doctorAdvancedDisk"),*cpu=dock.findChild<QCheckBox*>("doctorAdvancedCpuFrequency"),*vram=dock.findChild<QCheckBox*>("doctorAdvancedVram");CHECK(disks&&cpu&&vram&&!disks->isChecked()&&!cpu->isChecked()&&!vram->isChecked());
 int changes=0,starts=0;Settings got,started;dock.onSettingsChanged=[&](Settings v){++changes;got=v;};dock.onStart=[&](Settings v){++starts;started=v;};
 dock.findChild<QToolButton*>("doctorMetricOptions")->click();settle();disks->setChecked(true);settle();CHECK(changes==1&&got.advancedDiskEnabled&&!got.advancedCpuFrequencyEnabled&&!got.advancedVramEnabled&&got.enabledMetrics==0&&start->isEnabled());if(live)CHECK(live->isEnabled());
 auto *overall=dock.findChild<QLabel*>("overallTitle");CHECK(overall&&overall->text().contains(QString::fromUtf8("Дополнительные датчики")));
 start->click();CHECK(starts==1&&started.enabledMetrics==0&&started.advancedDiskEnabled);cpu->setChecked(true);vram->setChecked(true);CHECK(changes==3&&got.advancedDiskEnabled&&got.advancedCpuFrequencyEnabled&&got.advancedVramEnabled);
 auto round=settingsFromJson(settingsJson(got));CHECK(round.enabledMetrics==0&&round.advancedDiskEnabled&&round.advancedCpuFrequencyEnabled&&round.advancedVramEnabled&&hasAcquisition(round));
 dock.setRunning(true);settle();CHECK(!disks->isEnabled()&&!cpu->isEnabled()&&!vram->isEnabled());
 Sample x;x.elapsedMs=1000;x.values={{"disk_0_read_mbps",12.34},{"disk_0_write_mbps",0.},{"disk_2_read_mbps",5.67},{"disk_2_write_mbps",QJsonValue::Null},{"cpu_current_mhz",3699.},{"gpu_0_vram_used_gib",4.},{"gpu_0_vram_capacity_gib",8.},{"gpu_0_vram_pct",50.},{"gpu_1_vram_used_gib",QJsonValue::Null},{"gpu_1_vram_capacity_gib",12.},{"gpu_1_vram_pct",QJsonValue::Null}};
 x.unavailable["disk_2_write_mbps"]="Not supported";x.unavailable["gpu_1_vram_used_gib"]="Not supported";x.unavailable["gpu_1_vram_pct"]="Not supported";
 dock.updateView({x},{},1000,10);settle();CHECK(toggle->isVisible()&&!host->isVisible());toggle->click();settle();CHECK(host->isVisible());
 auto *d=dock.findChild<QLabel*>("doctorAdvancedValue0"),*c=dock.findChild<QLabel*>("doctorAdvancedValue1"),*v=dock.findChild<QLabel*>("doctorAdvancedValue2");CHECK(d&&c&&v&&d->isVisible()&&c->isVisible()&&v->isVisible());
 CHECK(d->text().contains(QString::fromUtf8("Диск 0"))&&d->text().contains(QString::fromUtf8("Диск 2"))&&d->text().contains(QString::fromUtf8("12.34 МБ/с"))&&d->text().contains(QString::fromUtf8("0.00 МБ/с"))&&d->text().contains(QString::fromUtf8("н/д — API не предоставляет")));
 CHECK(c->text()==QString::fromUtf8("3699 МГц"));CHECK(v->text().contains(QString::fromUtf8("ГП 0"))&&v->text().contains(QString::fromUtf8("4.29 ГБ"))&&v->text().contains(QString::fromUtf8("8.59 ГБ"))&&v->text().contains(QString::fromUtf8("50.0 %"))&&v->text().contains(QString::fromUtf8("ГП 1"))&&v->text().contains(QString::fromUtf8("н/д — API не предоставляет")));
 auto *main=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(main);main->ensureWidgetVisible(host,0,0);settle();const auto out=qEnvironmentVariable("DOCTOR_ADVANCED_UI_SCREENSHOTS");if(!out.isEmpty())CHECK(dock.grab().save(out+"/UI-advanced-hardware.png"));
 // The latest sample changes the rows in place and never uses an old value.
 auto y=x;y.elapsedMs=2000;y.values["cpu_current_mhz"]=QJsonValue::Null;y.unavailable["cpu_current_mhz"]="Not supported";y.values["disk_0_read_mbps"]=99.12;dock.updateView({x,y},{},2000,10);settle();CHECK(dock.findChild<QLabel*>("doctorAdvancedValue0")==d&&d->text().contains("99.12")&&!d->text().contains("12.34")&&c->text().contains(QString::fromUtf8("н/д"))&&!c->text().contains("3699"));
 // Compact doesn't display these advanced rows; switching back preserves
 // opened state and fresh data. Stopping unlocks the three provider choices.
 dock.findChild<QPushButton*>("doctorCompact")->click();settle();CHECK(!toggle->isVisible()&&!host->isVisible());dock.findChild<QPushButton*>("doctorExpanded")->click();settle();CHECK(toggle->isVisible()&&host->isVisible());
 dock.setRunning(false);settle();CHECK(disks->isEnabled()&&cpu->isEnabled()&&vram->isEnabled());disks->setChecked(false);settle();CHECK(!d->isVisible()&&c->isVisible()&&v->isVisible());cpu->setChecked(false);vram->setChecked(false);settle();CHECK(!toggle->isVisible()&&!host->isVisible()&&!start->isEnabled());
 // High-font, narrow configuration still wraps and remains within viewport.
 auto narrow=got;narrow.fontPointSize=20;narrow.advancedVramEnabled=true;dock.setSettings(narrow);dock.resize(260,620);settle();CHECK(main->widget()->width()<=main->viewport()->width()+1&&start->isEnabled());
 std::cout<<"PASS actual Qt advanced hardware opt-in/readouts: independent advanced-only Start, locked active choices, per-disk MB/s zero vs n/d, CPU CurrentMhz, dedicated VRAM actual GB conversion/percentage, stable latest rows, extended-only visibility, independent disable, narrow high-font. No OBS.\n";
}

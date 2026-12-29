#include "ui.h"
#include <QtWidgets/QApplication>
#include <QtCore/QCoreApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<12;++i)QApplication::processEvents();}
static void pointer(QWidget &w,QEvent::Type type,QPointF local,Qt::MouseButton trigger=Qt::NoButton){QMouseEvent e(type,local,QPointF(w.mapToGlobal(local.toPoint())),trigger,trigger==Qt::LeftButton?Qt::LeftButton:Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(&w,&e);}
static void key(QWidget &w,Qt::Key k){QKeyEvent e(QEvent::KeyPress,k,Qt::NoModifier);QApplication::sendEvent(&w,&e);}
static quint64 bit(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return favoriteBit(n);return 0;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(400,930);
 Settings s;s.overviewEnabled=true;s.controlsCollapsed=true;s.compact=true;s.overviewMetrics=OverviewDefault|bit("render_lag_pct")|bit("encode_lag_pct")|bit("network_drop_pct");s.compactMetrics=CompactDefault|bit("encode_lag_pct")|bit("network_drop_pct");dock.setSettings(s);dock.show();dock.setRunning(true);
 auto make=[](qint64 ms,double fps,double cpu,double gpu,double bitrate,double drops){Sample q;q.elapsedMs=ms;q.values={{"fps",fps},{"system_cpu_pct",cpu},{"system_gpu_pct",gpu},{"bitrate_kbps",bitrate},{"disk_active_pct",14.2},{"disk_latency_ms",2.5},{"render_lag_pct",drops},{"encode_lag_pct",.2},{"network_drop_pct",.1}};return q;};
 auto a=make(1000,60.,20.,30.,6000.,.1),b=make(1700,42.,31.,45.,4321.,2.5),c=make(5000,58.,50.,60.,5500.,.2);b.values.remove("system_gpu_pct");b.unavailable["system_gpu_pct"]="Not supported";
 Finding matching;matching.id="matching";matching.severity=Severity::Warning;matching.lastSeenMs=1700;matching.category="GPU";matching.cause=QString::fromUtf8("Совпавшая по времени гипотеза");Finding stale=matching;stale.id="stale";stale.lastSeenMs=5000;stale.cause=QString::fromUtf8("Другой момент времени");
 dock.updateView({a,b,c},{matching,stale},5000,10);settle();
 auto graph=[&](const char *k){for(auto *w:dock.findChildren<QWidget*>("doctorSparkGraph"))if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(w);g&&g->metricKey()==QLatin1String(k)&&g->isVisible())return g;return static_cast<ui_detail::SparkGraph*>(nullptr);};
 auto tile=[&](const char *k){for(auto *w:dock.findChildren<QPushButton*>("overviewTile"))if(w->property("metricKey").toString()==QLatin1String(k))return w;return static_cast<QPushButton*>(nullptr);};
 auto *fps=graph("fps"),*cpu=graph("system_cpu_pct"),*render=graph("render_lag_pct");CHECK(fps&&cpu&&render&&fps->count()==3);
 auto *ins=dock.findChild<QLabel*>("doctorInspectorText");auto *banner=dock.findChild<QLabel*>("doctorAttentionBanner");CHECK(ins&&banner&&!ins->isVisible()&&!banner->isVisible());
 const qreal px=3.+(fps->width()-6.)*(700./4000.);CHECK(fps->nearestSampleAt(px)==1700); // irregular real timestamps, not equal slots
 pointer(*fps,QEvent::MouseMove,QPointF(px,fps->height()/2.));CHECK(fps->inspectionTime()==1700&&cpu->inspectionTime()==1700&&render->inspectionTime()==1700&&!ins->isVisible());
 QEvent leave(QEvent::Leave);QApplication::sendEvent(fps,&leave);CHECK(!fps->inspectionTime()&&!cpu->inspectionTime());
 pointer(*fps,QEvent::MouseButtonPress,QPointF(px,fps->height()/2.),Qt::LeftButton);settle();CHECK(ins->isVisible()&&fps->inspectionTime()==1700&&cpu->inspectionTime()==1700);
 const auto text=ins->text();CHECK(text.contains("00:00:01.700")&&text.contains("42.0")&&text.contains("31.0")&&text.contains(QString::fromUtf8("ГП: н/д"))&&text.contains("4321")&&text.contains("2.50")&&text.contains(QString::fromUtf8("Совпавшая по времени гипотеза"))&&!text.contains(QString::fromUtf8("Другой момент времени")));
 pointer(*cpu,QEvent::MouseMove,QPointF(cpu->width()-3,cpu->height()/2.));CHECK(cpu->inspectionTime()==1700); // hover doesn't overwrite a locked sample
 const QString out=qEnvironmentVariable("DOCTOR_INSPECTOR_SCREENSHOTS");if(!out.isEmpty())CHECK(dock.grab().save(out+"/UI-graph-inspector.png"));
 key(*fps,Qt::Key_Right);settle();CHECK(fps->inspectionTime()==5000&&cpu->inspectionTime()==5000&&ins->text().contains("00:00:05.000")&&ins->text().contains(QString::fromUtf8("Другой момент времени")));
 key(*fps,Qt::Key_Escape);settle();CHECK(!ins->isVisible()&&!fps->inspectionTime()&&!cpu->inspectionTime()&&fps->count()==3);
 // Re-lock an old point, then let the same running graph age it out.
 pointer(*fps,QEvent::MouseButtonPress,QPointF(px,fps->height()/2.),Qt::LeftButton);settle();CHECK(fps->inspectionTime()==1700);auto d=make(130000,57.,42.,31.,5900.,.1);dock.updateView({a,b,c,d},{matching},130000,10);settle();CHECK(!fps->inspectionTime()&&ins->isVisible()&&ins->text().contains(QString::fromUtf8("вышла из окна"))&&!ins->text().contains("4321"));dock.findChild<QPushButton*>("doctorInspectorClose")->click();settle();
 // Actual in-dock warning highlight only affected graphs/tiles, no alert popup.
 dock.setAttention({QStringList{"fps","render_lag_pct"},QString::fromUtf8("Тестовый сигнал"),130000});settle();CHECK(banner->isVisible()&&banner->text().contains(QString::fromUtf8("Тестовый сигнал")));
 CHECK(tile("fps")->property("attentionAlert").toBool()&&tile("render_lag_pct")->property("attentionAlert").toBool()&&!tile("system_cpu_pct")->property("attentionAlert").toBool()&&!tile("encode_lag_pct")->property("attentionAlert").toBool());
 CHECK(fps->property("attentionAlert").toBool()&&render->property("attentionAlert").toBool()&&!cpu->property("attentionAlert").toBool());
 if(!out.isEmpty())CHECK(dock.grab().save(out+"/UI-attention-highlight.png"));
 dock.setAttention({});settle();CHECK(!banner->isVisible()&&!tile("fps")->property("attentionAlert").toBool()&&!render->property("attentionAlert").toBool());
 // Settings are editable during live/formal observation and persist exactly.
 int settingsChanges=0;Settings got;dock.onSettingsChanged=[&](Settings v){++settingsChanges;got=v;};
 dock.findChild<QToolButton*>("doctorMetricOptions")->click();dock.findChild<QToolButton*>("doctorAttentionOptions")->click();settle();
 auto *enable=dock.findChild<QCheckBox*>("doctorAttentionEnabled");auto *fpsThreshold=dock.findChild<QSpinBox*>("doctorAttentionFpsPercent");auto *drop=dock.findChild<QDoubleSpinBox*>("doctorAttentionDropPct");auto *pause=dock.findChild<QSpinBox*>("doctorAttentionCooldown");auto *cadence=dock.findChild<QComboBox*>("doctorAttentionInterval");CHECK(enable&&enable->isEnabled()&&fpsThreshold&&fpsThreshold->isEnabled()&&drop&&drop->isEnabled()&&pause&&cadence);
 fpsThreshold->setValue(85);drop->setValue(2.5);pause->setValue(30);cadence->setCurrentIndex(cadence->findData(5));settle();CHECK(settingsChanges==4&&got.attentionFpsPercent==85&&got.attentionDropPct==2.5&&got.attentionCooldownSeconds==30&&got.attentionIntervalSeconds==5);
 const auto round=settingsFromJson(settingsJson(got));CHECK(round.attentionFpsPercent==85&&round.attentionDropPct==2.5&&round.attentionCooldownSeconds==30&&round.attentionIntervalSeconds==5);
 dock.setAttention({QStringList{"fps"},"test",130000});enable->setChecked(false);settle();CHECK(!got.attentionEnabled&&!banner->isVisible()&&!fps->property("attentionAlert").toBool()&&settingsChanges==5);
 dock.setAttention({QStringList{"fps"},"ignored",130000});CHECK(!banner->isVisible());enable->setChecked(true);settle();
 // Comparison opt-in and clear local callback are independent of sampling.
 auto *comparison=dock.findChild<QCheckBox*>("doctorComparisonEnabled");auto *comparisonText=dock.findChild<QLabel*>("doctorComparisonText");CHECK(comparison&&comparisonText&&!comparisonText->isVisible());comparison->setChecked(true);dock.setComparison(QString::fromUtf8("Предыдущий 60 FPS · текущий 57 FPS"));settle();CHECK(comparisonText->isVisible()&&comparisonText->text().contains("57 FPS"));int clears=0;dock.onClearComparison=[&]{++clears;dock.setComparison({});};dock.findChild<QPushButton*>("doctorClearComparison")->click();CHECK(clears==1&&comparisonText->text().contains(QString::fromUtf8("пока нет")));
 // Even a manually provided snapshot cannot show a popup unless explicitly enabled.
 auto snapshot=describeIncident(IncidentDisconnected,false);snapshot.utc=QDateTime::currentDateTimeUtc();snapshot.elapsedMs=5000;snapshot.samples={a,b,c};dock.showIncident(snapshot);CHECK(!dock.findChild<QDialog*>("streamIncidentDialog"));
 auto *incident=dock.findChild<QCheckBox*>("doctorIncidentEnabled");CHECK(incident&&!incident->isChecked());incident->setChecked(true);dock.showIncident(snapshot);settle();auto *dialog=dock.findChild<QDialog*>("streamIncidentDialog");CHECK(dialog&&dialog->isVisible()&&!dialog->isModal());dialog->close();QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);settle();CHECK(!dock.findChild<QDialog*>("streamIncidentDialog"));auto *latest=dock.findChild<QPushButton*>("doctorOpenLastIncident");CHECK(latest&&latest->isEnabled());latest->click();settle();CHECK(dock.findChild<QDialog*>("streamIncidentDialog"));incident->setChecked(false);QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);settle();CHECK(!latest->isEnabled()&&!dock.findChild<QDialog*>("streamIncidentDialog"));
 // Pin is dock-local presentation only; saved preference stays checked when
 // docked, disabled clicks don't mutate settings, floating clicks persist.
 auto *pin=dock.findChild<QToolButton*>("doctorAlwaysOnTop");CHECK(pin&&!pin->isEnabled()&&!pin->isChecked());dock.setFloatingPinAvailable(true);CHECK(pin->isEnabled());const int pinChanges=settingsChanges;pin->click();settle();CHECK(pin->isChecked()&&got.alwaysOnTop&&settingsChanges==pinChanges+1&&settingsFromJson(settingsJson(got)).alwaysOnTop);dock.setFloatingPinAvailable(false);CHECK(!pin->isEnabled()&&pin->isChecked());pin->click();CHECK(settingsChanges==pinChanges+1);dock.setFloatingPinAvailable(true);pin->click();CHECK(pin->isEnabled()&&!pin->isChecked()&&!got.alwaysOnTop&&settingsChanges==pinChanges+2);
 int popouts=0;dock.onOpenPopout=[&]{++popouts;};dock.setFloatingPinAvailable(false);auto *popout=dock.findChild<QPushButton*>("doctorOpenPopout");CHECK(popout&&popout->isEnabled()&&!pin->isEnabled());popout->click();CHECK(popouts==1&&!got.alwaysOnTop);
 // Narrow high-font settings remain inside the scrollable Dock and controls
 // stay editable; alert preferences never restart or stop the sampler.
 auto narrow=got;narrow.fontPointSize=20;dock.setSettings(narrow);dock.resize(260,620);settle();auto *main=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(main&&main->widget()->width()<=main->viewport()->width()+1);CHECK(enable->isEnabled()&&drop->isEnabled());
 dock.setRunning(false);dock.setAttention({QStringList{"fps"},"no active sample",130000});CHECK(!banner->isVisible());
 std::cout<<"PASS actual Qt irregular timestamp crosshair + same-sample inspector, hover/locked sync/Escape/expiry, timestamp-matched hypothesis and unavailable values; selective warning highlights, active settings persistence, compare opt-in/clear, incident nonmodal opt-in/reopen/disable, floating-only pin preference, independent popout callback, narrow high-font. No OBS.\n";
}

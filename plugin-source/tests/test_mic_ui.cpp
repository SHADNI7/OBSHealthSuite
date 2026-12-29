#include "favorites_ui.h"
#include <QApplication>
#include <QHash>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<10;++n)QApplication::processEvents();}
static quint64 bit(const char *key){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==QLatin1String(key))return favoriteBit(n);return 0;}
static double lum(QColor c){const auto f=[](double s){return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};return .2126*f(c.redF())+.7152*f(c.greenF())+.0722*f(c.blueF());}
static double contrast(QColor a,QColor b){double x=lum(a),y=lum(b);if(x<y)std::swap(x,y);return (x+.05)/(y+.05);}
static bool redInk(QWidget *w,QColor red,QColor fallback,const char *id){
 const auto im=w->grab().toImage();QHash<QRgb,int> frequencies;int colored=0;
 const int inset=4;
 for(int y=inset;y<im.height()-inset;++y)for(int x=inset;x<im.width()-inset;++x){const QColor c=im.pixelColor(x,y);
  if(c.alpha()<32){++frequencies[fallback.rgba()];continue;}
  ++frequencies[c.rgba()];if(c.alpha()>180&&std::abs(c.red()-red.red())+std::abs(c.green()-red.green())+std::abs(c.blue()-red.blue())<24)++colored;
 }
 int max=0;QColor bg;for(auto i=frequencies.cbegin();i!=frequencies.cend();++i)if(i.value()>max){max=i.value();bg=QColor::fromRgba(i.key());}
 if(colored>=5&&contrast(red,bg)>=4.5)return true;
 std::cerr<<id<<" red pixels "<<colored<<" foreground "<<red.name().toStdString()<<" backdrop "<<bg.name().toStdString()<<" contrast "<<contrast(red,bg)<<"\n";return false;
}
static ui_detail::MetricCard *card(QGridLayout *grid,const char *key){for(int n=0;n<grid->count();++n){auto *c=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(n)->widget());if(c&&c->property("doctorMetricKey").toString()==QLatin1String(key))return c;}return nullptr;}
static QPushButton *tile(DoctorDock &dock,const char *key){for(auto *w:dock.findChildren<QPushButton*>("overviewTile"))if(w->property("metricKey").toString()==QLatin1String(key))return w;return nullptr;}
static QLabel *favorite(FavoritesDock &dock,const char *key){for(auto *r:dock.findChildren<QWidget*>("favoritesRow"))if(r->property("metricKey").toString()==QLatin1String(key))return r->findChild<QLabel*>("favoriteValue");return nullptr;}
static Sample sample(qint64 ms,double peak,double total,double active){
 Sample s;s.elapsedMs=ms;s.values={{"mic_peak_dbfs",peak},{"mic_clip_events",total},{"mic_clip_active",active},{"mic_last_clip_ms",1500.}};return s;
}
int main(int argc,char **argv){
 QApplication a(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();settle();
 auto *picker=dock.findChild<QComboBox*>("doctorMicSource");auto *refresh=dock.findChild<QPushButton*>("doctorMicRefresh");auto *options=dock.findChild<QToolButton*>("doctorMetricOptions");auto *warn=dock.findChild<QLabel*>("doctorMicWarning");auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");CHECK(picker&&refresh&&options&&warn&&grid);
 const auto micMask=bit("mic_peak_dbfs")|bit("mic_clip_events")|bit("mic_clip_active");CHECK(micMask&&favoriteSpecs.size()==40);
 int enumerations=0,changes=0;Settings got;
 dock.onMicSources=[&]{++enumerations;return QVector<QPair<QString,QString>>{{"mic-a",QString::fromUtf8("Микрофон A")},{"mic-b",QString::fromUtf8("Микрофон B")},{"mic-a","Duplicate"},{"","Empty"}};};
 dock.onSettingsChanged=[&](Settings s){got=s;++changes;};
 options->click();settle();CHECK(picker->isVisible()&&picker->isEnabled()&&refresh->isEnabled()&&enumerations==1&&picker->count()==3&&picker->currentData()==QString{});
 picker->setCurrentIndex(picker->findData("mic-b"));CHECK(changes==1&&got.micSourceUuid=="mic-b");
 refresh->click();CHECK(enumerations==2&&changes==1&&picker->currentData()=="mic-b");
 Settings s=got;s.overviewEnabled=true;s.controlsCollapsed=true;s.compactMetrics=micMask;s.overviewMetrics=micMask;s.favoriteMetrics=micMask;dock.setSettings(s);settle();CHECK(picker->currentData()=="mic-b"&&changes==1);
 dock.setRunning(true);CHECK(!picker->isEnabled()&&!refresh->isEnabled());refresh->click();CHECK(enumerations==2);
 dock.setRunning(false);CHECK(picker->isEnabled()&&refresh->isEnabled());
 dock.setLiveMonitoring(true);CHECK(!picker->isEnabled()&&!refresh->isEnabled());refresh->click();CHECK(enumerations==2);dock.setLiveMonitoring(false);CHECK(picker->isEnabled()&&refresh->isEnabled());
 s.enabledMetrics=MetricAll&~MetricAudio;dock.setSettings(s);CHECK(!picker->isEnabled()&&!refresh->isEnabled());refresh->click();CHECK(enumerations==2);
 s.enabledMetrics=MetricAll;dock.setSettings(s);CHECK(picker->isEnabled());options->click();settle(); // close selector
 FavoritesDock favorites;favorites.resize(260,240);favorites.show();
 for(const char *theme:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"}){
  s.theme=theme;s.compact=true;s.live=false;dock.setSettings(s);favorites.setSettings(s);settle();
  dock.setRunning(true);
  Sample n;n.elapsedMs=1000;n.values={{"mic_peak_dbfs",QJsonValue(QJsonValue::Null)},{"mic_clip_active",QJsonValue(QJsonValue::Null)},{"mic_clip_events",QJsonValue(QJsonValue::Null)}};n.unavailable["mic_peak_dbfs"]="No mic source";
  dock.updateView({n},{},1000,10);favorites.updateSample(&n,MetricAll);settle();
  auto *peak=card(grid,"mic_peak_dbfs"),*active=card(grid,"mic_clip_active"),*events=card(grid,"mic_clip_events");CHECK(peak&&active&&events);
  auto *peakValue=peak->findChild<QLabel*>("metricValue");auto *alert=peak->findChild<QLabel*>("metricMicAlert");auto *activeValue=active->findChild<QLabel*>("metricValue");
  auto *fpeak=favorite(favorites,"mic_peak_dbfs");auto *ov=tile(dock,"mic_peak_dbfs");CHECK(peakValue&&alert&&activeValue&&fpeak&&ov);
  CHECK(!warn->isVisible()&&!alert->isVisible()&&!peak->property("micAlert").toBool()&&!ov->property("micAlert").toBool()&&fpeak->property("availability").toString()!="overload");
  CHECK(peakValue->text()==QString::fromUtf8("н/д"));
  Sample clip=sample(1500,-.1,1.,1.);
  dock.updateView({n,clip},{},1500,10);favorites.updateSample(&clip,MetricAll);settle();
  const auto palette=ui_detail::themeColors(theme);const QColor red(palette.critical),cardBg(palette.card),stopBg(palette.stopBg),buttonBg(palette.button);
  CHECK(warn->isVisible()&&alert->isVisible()&&peak->property("micAlert").toBool()&&active->property("micAlert").toBool()&&ov->property("micAlert").toBool());
  CHECK(peakValue->text()==ui_detail::number(&clip,"mic_peak_dbfs")&&activeValue->text()==QString::fromUtf8("ПЕРЕГРУЗ")&&ov->text().contains(QString::fromUtf8("ПЕРЕГРУЗ")));
  CHECK(fpeak->property("availability").toString()=="overload"&&fpeak->text()==ui_detail::number(&clip,"mic_peak_dbfs"));
  CHECK(redInk(peakValue,red,cardBg,"peak value")&&redInk(alert,red,stopBg,"card warning")&&redInk(warn,red,stopBg,"pinned warning")&&redInk(ov,red,buttonBg,"overview overload")&&redInk(fpeak,red,cardBg,"favorite overload"));
  // Backend-supplied active flag holds despite a later safe instantaneous peak.
  Sample held=sample(3000,-18.,1.,1.);dock.updateView({clip,held},{},3000,10);favorites.updateSample(&held,MetricAll);settle();
  CHECK(warn->isVisible()&&peak->property("micAlert").toBool()&&peakValue->text()==QString::fromUtf8("-18.0 dBFS")&&fpeak->property("availability").toString()=="overload");
  Sample clear=sample(6000,-18.,1.,0.);dock.updateView({held,clear},{},6000,10);favorites.updateSample(&clear,MetricAll);settle();
  CHECK(!warn->isVisible()&&!alert->isVisible()&&!peak->property("micAlert").toBool()&&!ov->property("micAlert").toBool()&&activeValue->text()==QString::fromUtf8("Норма")&&fpeak->property("availability").toString()!="overload");
  // A stale event counter or unavailable active flag cannot create red.
  n.elapsedMs=7000;n.values["mic_clip_events"]=1.;dock.updateView({clear,n},{},7000,10);favorites.updateSample(&n,MetricAll);settle();CHECK(!warn->isVisible()&&!peak->property("micAlert").toBool()&&fpeak->property("availability").toString()!="overload");
  dock.updateView({clip},{},1500,10);settle();dock.setRunning(false);settle();CHECK(!warn->isVisible()&&!peak->property("micAlert").toBool()&&activeValue->text()==QString::fromUtf8("Остановлено"));
  favorites.updateSample(&clip,MetricAll&~MetricAudio);settle();CHECK(fpeak->property("availability").toString()=="unavailable"&&fpeak->text()==QString::fromUtf8("н/д"));
  // Expanded mic card retains full peak, cumulative event count, latch and last clip.
  s.compact=false;dock.setSettings(s);dock.setRunning(true);dock.updateView({clip},{},1500,10);settle();
  ui_detail::MetricCard *mic=nullptr;for(int i=0;i<grid->count();++i){auto *c=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(i)->widget());if(c&&c->findChild<QLabel*>("metricTitle")->text()==QString::fromUtf8("Микрофон: перегруз"))mic=c;}
  CHECK(mic&&mic->property("micAlert").toBool());bool count=false,clock=false,latch=false;for(auto *l:mic->findChildren<QLabel*>("metricSecondary"))if(l->isVisible()){count|=l->text().contains(": 1");clock|=l->text().contains("00:00:01");latch|=l->text().contains(QString::fromUtf8("ПЕРЕГРУЗ"));}CHECK(count&&clock&&latch);
  const QString path=qEnvironmentVariable("DOCTOR_MIC_SCREENSHOTS");if(!path.isEmpty()&&QString(theme)=="cyan")CHECK(mic->grab().save(path+"/Doctor_V135_Mic_Overload.png"));
  dock.setRunning(false);settle();s.compact=true;
  dock.setSettings(s);dock.setLiveMonitoring(true);dock.updateView({clip},{},1500,0);settle();CHECK(warn->isVisible());
  dock.setLiveMonitoring(false);settle();CHECK(!warn->isVisible());
 }
 std::cout<<"PASS auto/explicit UUID mic picker, dedupe, idle/active/disabled gate, ten actual theme red peak/warning/favorite contrast, latch flag holds with safe instantaneous peak, no null/stale false red, stop clears alert, expanded cumulative count/time, favorites gate\n";
}

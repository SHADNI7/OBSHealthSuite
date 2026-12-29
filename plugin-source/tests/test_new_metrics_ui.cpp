#include "favorites_ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<8;++n)QApplication::processEvents();}
static quint64 bit(const char *key){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==QLatin1String(key))return favoriteBit(n);return 0;}
static ui_detail::MetricCard *card(QGridLayout *grid,const char *key){for(int n=0;n<grid->count();++n){auto *c=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(n)->widget());if(c&&c->property("doctorMetricKey").toString()==QLatin1String(key))return c;}return nullptr;}
static QLabel *value(ui_detail::MetricCard *c){return c?c->findChild<QLabel*>("metricValue"):nullptr;}
static ui_detail::SparkGraph *graph(ui_detail::MetricCard *c){if(c)for(auto *w:c->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(w))return g;return nullptr;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();settle();
 auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");CHECK(grid&&grid->count()==9);
 const auto lowBit=bit("fps_01low"),downBit=bit("system_net_down_mbps"),upBit=bit("system_net_up_mbps");
 CHECK(lowBit&&downBit&&upBit&&favoriteSpecs.size()==40&&(CompactDefault&downBit));
 Settings s;s.compactMetrics=lowBit|downBit|upBit;s.overviewMetrics=s.compactMetrics;s.favoriteMetrics=s.compactMetrics;
 dock.setSettings(s);settle();CHECK(grid->count()==3);
 Sample a;a.elapsedMs=1000;a.values={{"fps",60.},{"frame_ms_avg",16.7},{"frame_ms_max",22.4},{"fps_1low",53.2},{"fps_01low",QJsonValue(QJsonValue::Null)},{"system_net_down_mbps",64.},{"system_net_up_mbps",16.}};a.unavailable["fps_01low"]="Need at least 1000 valid OBS video tick intervals";
 dock.updateView({a},{},1000,10);settle();
 auto *low=card(grid,"fps_01low"),*down=card(grid,"system_net_down_mbps"),*up=card(grid,"system_net_up_mbps");CHECK(low&&down&&up&&graph(low)&&graph(down)&&graph(up));
 CHECK(value(low)->text()==QString::fromUtf8("н/д")&&!graph(low)->hasValidData()&&value(low)->toolTip().contains("1000"));
 CHECK(value(down)->text()==QString::fromUtf8("64.00 Мбит/с")&&value(up)->text()==QString::fromUtf8("16.00 Мбит/с"));
 CHECK(value(down)->toolTip().contains(QString::fromUtf8("8.00 МБ/с"))&&value(up)->toolTip().contains(QString::fromUtf8("2.00 МБ/с")));
 CHECK(value(down)->toolTip().contains(QString::fromUtf8("локальный трафик"))&&value(down)->toolTip().contains(QString::fromUtf8("не тест скорости интернета")));
 Sample b=a;b.elapsedMs=2000;b.values["fps_01low"]=42.5;b.unavailable.remove("fps_01low");b.values["system_net_down_mbps"]=72.8;b.values["system_net_up_mbps"]=12.4;
 dock.updateView({a,b},{},2000,10);settle();CHECK(value(low)->text()=="42.5"&&graph(low)->hasValidData()&&graph(low)->count()==2);
 CHECK(value(low)->toolTip().contains("1000")&&value(low)->toolTip().contains(QString::fromUtf8("не FPS игры")));
 CHECK(value(down)->text()==QString::fromUtf8("72.80 Мбит/с")&&value(up)->text()==QString::fromUtf8("12.40 Мбит/с"));
 s.enabledMetrics=MetricAll&~MetricSystemNetwork;dock.setSettings(s);settle();CHECK(grid->count()==1&&!down->isVisible()&&!up->isVisible()&&low->isVisible());
 const auto downCount=graph(down)->count(),upCount=graph(up)->count();dock.updateView({a,b,b},{},3000,10);settle();CHECK(graph(down)->count()==downCount&&graph(up)->count()==upCount);
 s.enabledMetrics=MetricAll;s.compact=false;dock.setSettings(s);dock.updateView({a,b},{},2000,10);settle();CHECK(grid->count()==9);
 ui_detail::MetricCard *network=nullptr,*fps=nullptr;
 for(int n=0;n<grid->count();++n){auto *c=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(n)->widget());auto *title=c->findChild<QLabel*>("metricTitle");if(title->text()==QString::fromUtf8("Сеть ПК · приём"))network=c;else if(title->text()==QString::fromUtf8("FPS / кадр"))fps=c;}
 CHECK(network&&fps&&value(network)->text()==QString::fromUtf8("72.80 Мбит/с"));
 bool upload=false,lowRow=false;for(auto *l:network->findChildren<QLabel*>("metricSecondary"))if(l->isVisible()&&l->text().contains(QString::fromUtf8("Отправка: 12.40 Мбит/с")))upload=true;
 for(auto *l:fps->findChildren<QLabel*>("metricSecondary"))if(l->isVisible()&&l->text().contains(QString::fromUtf8("0,1% Low OBS: 42.5")))lowRow=true;
 CHECK(upload&&lowRow);
 auto *more=network->findChild<QToolButton*>("metricMore");CHECK(more);more->click();settle();auto *scope=network->findChild<QLabel*>("metricDescription");CHECK(scope&&scope->isVisible()&&scope->text().contains(QString::fromUtf8("не является тестом скорости"))&&scope->text().contains(QString::fromUtf8("локальный трафик")));
 auto *fpsMore=fps->findChild<QToolButton*>("metricMore");fpsMore->click();settle();CHECK(fps->findChild<QLabel*>("metricDescription")->text().contains("1000"));
 const QString out=qEnvironmentVariable("DOCTOR_NEW_METRIC_SCREENSHOTS");if(!out.isEmpty()){CHECK(network->grab().save(out+"/Doctor_V133_Network.png"));CHECK(fps->grab().save(out+"/Doctor_V133_Observed_Low.png"));}
 FavoritesDock favorites;favorites.resize(260,240);favorites.setSettings(s);favorites.show();favorites.updateSample(&b,MetricAll);settle();
 int found=0;for(auto *r:favorites.findChildren<QWidget*>("favoritesRow"))if(r->isVisible()){const auto k=r->property("metricKey").toString();if(k=="fps_01low"||k=="system_net_down_mbps"||k=="system_net_up_mbps"){CHECK(r->findChild<QLabel*>("favoriteValue")->text()==ui_detail::number(&b,k));++found;}}CHECK(found==3);
 favorites.updateSample(&b,MetricFps);settle();for(auto *r:favorites.findChildren<QWidget*>("favoritesRow"))if(r->isVisible()&&r->property("metricKey").toString().startsWith("system_net_"))CHECK(r->findChild<QLabel*>("favoriteValue")->text()==QString::fromUtf8("н/д"));
 std::cout<<"PASS 9 default/group cards; 0.1% Low OBS actual n/d before sufficient data and exact 42.5 plotted value with 1000 interval scope; network down/up exact Mbps and conversion, never speedtest; independent physical group gate/no graph refresh, expanded all secondary values, favorites gate\n";
}

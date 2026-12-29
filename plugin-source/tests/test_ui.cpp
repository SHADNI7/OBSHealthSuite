#include "ui.h"
#include <QApplication>
#include <QTemporaryDir>
#include <QPixmap>
#include <QPointer>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static QVector<Sample> fixture(bool output=true,int count=150){
 QVector<Sample> samples;
 for(int i=0;i<count;++i){
  Sample s;s.elapsedMs=qint64(i)*1000;s.values={{"fps",59.7+.3*std::sin(i*.18)},{"frame_ms_avg",16.7+.3*std::cos(i*.22)},{"frame_ms_max",19.8},{"render_lag_pct",.20+.13*std::sin(i*.1)},{"encode_lag_pct",.12},{"network_drop_pct",.31},{"obs_cpu_pct",4.1+std::sin(i*.14)},{"system_cpu_pct",21.2},{"gpu_3d_pct",36.1+5.*std::cos(i*.11)},{"gpu_encode_pct",18.1},{"audio_sample_rate_hz",48000},{"audio_buffer_ms",QJsonValue(QJsonValue::Null)},{"audio_dropped",QJsonValue(QJsonValue::Null)},{"audio_sync_ms",QJsonValue(QJsonValue::Null)},{"temperature_c",QJsonValue(QJsonValue::Null)}};
  if(output){s.values["bitrate_kbps"]=6220.+200.*std::sin(i*.19);s.values["target_kbps"]=6500;s.values["congestion_pct"]=1.2;s.values["reconnecting"]=0;}
  else{s.values["bitrate_kbps"]=QJsonValue(QJsonValue::Null);s.unavailable["bitrate_kbps"]="No active streaming output";}
  s.values["fps_01low"]=42.5;s.values["system_net_down_mbps"]=72.8;s.values["system_net_up_mbps"]=12.4;s.values["disk_active_pct"]=18.+5.*std::sin(i*.1);s.values["disk_read_mbps"]=42.5;s.values["disk_write_mbps"]=8.2;s.values["disk_queue_depth"]=.8;s.values["disk_latency_ms"]=2.4;s.values["ram_load_pct"]=64.3;s.values["ram_available_gib"]=11.4;s.values["ram_total_gib"]=32.;s.values["ram_commit_pct"]=60.1;s.values["ram_page_reads_per_sec"]=1.2;
  s.values["mic_peak_dbfs"]=QJsonValue(QJsonValue::Null);s.values["mic_clip_events"]=QJsonValue(QJsonValue::Null);s.values["mic_clip_active"]=QJsonValue(QJsonValue::Null);
  s.unavailable["mic_peak_dbfs"]=QString::fromUtf8("Микрофон недоступен для текущего наблюдения");
  s.unavailable["audio_dropped"]=QString::fromUtf8("Нет публичного счётчика потерь аудио");
  s.unavailable["audio_sync_ms"]=QString::fromUtf8("Смещение губ и звука требует отдельного измерения");
  s.unavailable["temperature_c"]=QString::fromUtf8("Датчик температуры недоступен");
  if(i==count-3)s.events<<QString::fromUtf8("Наблюдалась потеря кадров сети");
  samples<<s;
 }
 return samples;
}
static bool visibleText(const QWidget *w,const QString &needle){
 for(auto *l:w->findChildren<QLabel*>())if(l->isVisible()&&l->text().contains(needle))return true;
 return false;
}
static QVector<ui_detail::SparkGraph*> graphs(QWidget *w){
 QVector<ui_detail::SparkGraph*> out;for(auto *child:w->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(child))out<<g;return out;
}
static QVector<ui_detail::MetricCard*> metricCards(QWidget *w){
 QVector<ui_detail::MetricCard*> out;for(auto *child:w->findChildren<QWidget*>())if(auto *c=dynamic_cast<ui_detail::MetricCard*>(child))out<<c;return out;
}
static bool visibleObject(const QWidget *w,const char *name){
 for(auto *child:w->findChildren<QWidget*>(name)){if(child->isVisible())return true;}
 return false;
}
static int gridColumns(QWidget *w){
 auto *grid=w->findChild<QGridLayout*>("doctorMetricGrid");if(!grid)return 0;int maxCol=0;
 for(int n=0;n<grid->count();++n){int row,col,rs,cs;grid->getItemPosition(n,&row,&col,&rs,&cs);maxCol=std::max(maxCol,col+cs);}
 return maxCol;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);
 auto *start=dock.findChild<QPushButton*>("doctorStart"),*stop=dock.findChild<QPushButton*>("doctorStop"),*reset=dock.findChild<QPushButton*>("doctorReset"),*ex=dock.findChild<QPushButton*>("doctorExport");
 auto *duration=dock.findChild<QComboBox*>("doctorDuration"),*mode=dock.findChild<QComboBox*>("doctorMode");
 auto *live=dock.findChild<QCheckBox*>("doctorLive");auto *compact=dock.findChild<QPushButton*>("doctorCompact"),*expanded=dock.findChild<QPushButton*>("doctorExpanded");
 CHECK(start&&stop&&reset&&ex&&duration&&mode&&live&&compact&&expanded);CHECK(duration->count()==5&&mode->count()==4);
 CHECK(compact->isChecked()&&!expanded->isChecked()&&!live->isChecked());
 CHECK(start->isEnabled()&&!stop->isEnabled()&&!reset->isEnabled()&&!ex->isEnabled());
 int starts=0,stops=0,resets=0,exports=0,changes=0;Settings got;
 dock.onStart=[&](Settings s){++starts;got=s;};dock.onStop=[&]{++stops;};dock.onReset=[&]{++resets;};dock.onExport=[&]{++exports;};dock.onSettingsChanged=[&](Settings s){++changes;got=s;};
 {Settings initial;initial.overviewEnabled=true;initial.minutes=10;initial.mode="stream";dock.setSettings(initial);}CHECK(changes==0);CHECK(duration->currentData()==10&&mode->currentData()=="stream");
 duration->setCurrentIndex(duration->findData(15));CHECK(changes==1);
 start->click();CHECK(starts==1&&got.minutes==15&&got.mode=="stream");
 dock.setRunning(true);CHECK(!start->isEnabled()&&stop->isEnabled()&&!duration->isEnabled()&&!mode->isEnabled()&&!reset->isEnabled()&&!live->isEnabled());CHECK(compact->isEnabled()&&expanded->isEnabled());stop->click();CHECK(stops==1);
 QVector<Finding> f;
 f.append({"network","Сеть","Зафиксированы потери кадров сети.","Неустойчивое соединение или перегрузка канала.","Сравнить с битрейтом и состоянием сети.","Проверить загрузку канала и кабель.","Изменения выполнять вне эфира.",Severity::Warning,3});
 f.append({"audio","Микрофон","Показатель микрофона недоступен.","Источник не выбран или недоступен.","Проверить источник микрофона.","Проверить микрофон вручную.","Не считать отсутствие данных нормой.",Severity::Info,1});
 auto samples=fixture();dock.updateView(samples,f,149000,15);
 CHECK(graphs(&dock).size()==9);for(auto *g:graphs(&dock))CHECK(g->count()==0); // hidden, no graph refresh
 dock.show();QApplication::processEvents();for(auto *g:graphs(&dock))CHECK(g->count()==120);
 CHECK(visibleText(&dock,"Есть предупреждения"));CHECK(!visibleText(&dock,"Микрофон недоступен"));CHECK(visibleText(&dock,"by SHADNI"));
 const auto originalGraphs=graphs(&dock);const auto originalCards=metricCards(&dock);CHECK(originalCards.size()==9);
 for(auto *card:originalCards)CHECK(card->isCompact());
 CHECK(!visibleObject(&dock,"metricSecondary")&&!visibleObject(&dock,"metricDescription"));
 bool reasonTooltip=false;for(auto *v:dock.findChildren<QLabel*>("metricValue"))if(v->toolTip().contains("Микрофон недоступен"))reasonTooltip=true;CHECK(reasonTooltip);
 const int compactHint=originalCards[0]->minimumSizeHint().height();const int c0=changes;
 expanded->click();QApplication::processEvents();CHECK(changes==c0+1&&!got.compact&&!got.live&&got.mode=="stream"&&got.minutes==15);
 CHECK(visibleText(&dock,"Микрофон недоступен")&&!visibleObject(&dock,"metricDescription")&&visibleObject(&dock,"metricSecondary"));
 for(auto *card:originalCards)CHECK(!card->isCompact());
 CHECK(originalCards[0]->minimumSizeHint().height()>compactHint);CHECK(graphs(&dock)==originalGraphs);for(auto *g:originalGraphs)CHECK(g->count()==120);
 compact->click();QApplication::processEvents();CHECK(got.compact&&!visibleObject(&dock,"metricDescription"));
 CHECK(graphs(&dock)==originalGraphs);for(auto *g:originalGraphs)CHECK(g->count()==120);
 dock.resize(450,900);QApplication::processEvents();CHECK(gridColumns(&dock)==2);
 expanded->click();QApplication::processEvents();CHECK(gridColumns(&dock)==1);
 dock.resize(325,760);QApplication::processEvents();CHECK(dock.width()<=350&&gridColumns(&dock)==1);
 compact->click();QApplication::processEvents();CHECK(gridColumns(&dock)==1);
 dock.resize(280,760);QApplication::processEvents();CHECK(dock.width()<=290&&gridColumns(&dock)==1);
 auto narrowCards=metricCards(&dock);CHECK(narrowCards.size()==9);int horizontal=0;
 for(auto *card:narrowCards){if(card->isHorizontalCompact())++horizontal;}
 CHECK(horizontal>0);std::cout<<"280px first before settle "<<narrowCards[0]->height()<<" width "<<narrowCards[0]->width()<<" graph "<<narrowCards[0]->graph()->height()<<" horizontal "<<narrowCards[0]->isHorizontalCompact()<<"\n";for(int n=0;n<12;++n)QApplication::processEvents();std::cout<<"280px first after settle "<<narrowCards[0]->height()<<" width "<<narrowCards[0]->width()<<" graph "<<narrowCards[0]->graph()->height()<<" title "<<narrowCards[0]->findChild<QLabel*>("metricTitle")->height()<<" value "<<narrowCards[0]->findChild<QLabel*>("metricValue")->height()<<" horizontal "<<narrowCards[0]->isHorizontalCompact()<<"\n";const auto intrinsic=narrowCards[0]->compactIntrinsicHeights();auto *ratio0=narrowCards[0]->findChild<QLabel*>("metricFrameRatio");auto *spacer0=narrowCards[0]->findChild<QWidget*>("doctorCompactRatioSpacer");const int slot0=ratio0&&ratio0->isVisible()?ratio0->height()+1:spacer0&&spacer0->isVisible()?spacer0->height()+1:0;CHECK(intrinsic.header+intrinsic.plot+9<=72&&narrowCards[0]->graph()->minimumHeight()==narrowCards[0]->graph()->compactIntrinsicPlotHeight()&&narrowCards[0]->graph()->maximumHeight()==narrowCards[0]->graph()->minimumHeight()&&narrowCards[0]->height()==narrowCards[0]->compactDragHandle()->height()+narrowCards[0]->graph()->height()+9+slot0);for(auto *c:narrowCards)CHECK(c->height()==narrowCards[0]->height());
 std::cout<<"Compact 280px: actual dock "<<dock.width()<<"px, card "<<narrowCards[0]->width()<<"x"<<narrowCards[0]->height()<<", horizontal "<<horizontal<<"/9\n";
 dock.resize(260,620);QApplication::processEvents();CHECK(dock.width()<=270&&gridColumns(&dock)==1);
 std::cout<<"Narrow actual height "<<dock.height()<<" viewport "<<dock.findChild<QScrollArea*>("doctorMainScroll")->viewport()->height()<<"\n";CHECK(dock.findChild<QScrollArea*>("doctorMainScroll")->viewport()->height()>150);CHECK(dock.findChild<QScrollArea*>("doctorMainScroll")->widget()->width()<=dock.findChild<QScrollArea*>("doctorMainScroll")->viewport()->width()+2);
 for(auto *g:graphs(&dock))if(!g->hasValidData()){auto empty=g->emptyLabelLayout();CHECK(empty.text==QString::fromUtf8("Нет данных")&&empty.safeRect.contains(empty.inkRect));}
 expanded->click();QApplication::processEvents();for(auto *g:graphs(&dock))if(!g->hasValidData()){auto empty=g->emptyLabelLayout();CHECK(empty.text==QString::fromUtf8("Нет данных")&&empty.safeRect.contains(empty.inkRect));}
 compact->click();QApplication::processEvents();
 dock.resize(730,1080);expanded->click();QApplication::processEvents();CHECK(gridColumns(&dock)==2);
 dock.setRunning(false);CHECK(start->isEnabled()&&!stop->isEnabled()&&reset->isEnabled()&&ex->isEnabled());reset->click();ex->click();CHECK(resets==1&&exports==1);
 auto *all=dock.findChild<QToolButton*>("doctorAllMetrics");CHECK(all);all->click();QApplication::processEvents();CHECK(!visibleText(&dock,"Датчик температуры недоступен")&&visibleText(&dock,"Микрофон недоступен"));all->click();
 auto *toggle=dock.findChild<QToolButton*>("findingToggle");CHECK(toggle);toggle->click();QApplication::processEvents();CHECK(visibleText(&dock,"Вероятная причина"));CHECK(visibleText(&dock,"Как проверить"));CHECK(visibleText(&dock,"Рекомендуемое действие"));CHECK(visibleText(&dock,"Риск / ограничения"));
 // Sustained warning changes only live values. Widget identities and opened
 // details must survive, even when analysis returns a different input order.
 QPointer<QToolButton> openedToggle(toggle);CHECK(openedToggle&&openedToggle->isChecked());
 auto *observed=dock.findChild<QLabel*>("findingObserved");CHECK(observed);QPointer<QLabel> originalObserved(observed);
 auto changed=f;changed[0].count=17;changed[0].observed=QString::fromUtf8("Продолжаются потери кадров сети");
 std::swap(changed[0],changed[1]);
 dock.updateView(samples,changed,150000,15);QApplication::processEvents();
 CHECK(openedToggle&&openedToggle->isChecked()&&originalObserved);
 CHECK(visibleText(&dock,"Продолжаются потери кадров сети"));CHECK(visibleText(&dock,"Срабатываний: 17"));
 CHECK(dock.findChild<QToolButton*>("findingToggle")==openedToggle.data()&&dock.findChild<QLabel*>("findingObserved")==originalObserved.data());
 dock.hide();dock.updateView(fixture(false,12),{},12000,15);for(auto *g:graphs(&dock))CHECK(g->count()==120);
 dock.show();QApplication::processEvents();for(auto *g:graphs(&dock))CHECK(g->count()==12);
 CHECK(visibleText(&dock,"Недостаточно данных"));CHECK(visibleText(&dock,"нет активной трансляции"));
 {Settings manual;manual.overviewEnabled=true;manual.minutes=0;manual.mode="obs";dock.setSettings(manual);}dock.setRunning(true);dock.updateView(fixture(false,20),{},20000,0);
 CHECK(visibleText(&dock,"Нет обнаруженных проблем"));CHECK(visibleText(&dock,"вручную"));
 dock.updateView({}, {}, 0,0);CHECK(visibleText(&dock,"Недостаточно данных"));CHECK(!ex->isEnabled());
 // Live preference changes do not activate the sampler; the Controller
 // explicitly reports the actual active state. Presentation remains independent.
 dock.setRunning(false);Settings pref;pref.overviewEnabled=true;pref.minutes=10;pref.mode="stream";pref.compact=true;pref.live=false;dock.setSettings(pref);
 CHECK(live->isEnabled()&&!live->isChecked()&&compact->isChecked());
 const int c1=changes;live->click();CHECK(changes==c1+1&&got.live&&got.compact&&got.mode=="stream");
 CHECK(duration->isEnabled()&&mode->isEnabled()); // preference alone = pending Controller decision
 dock.setLiveMonitoring(true);dock.updateView(fixture(false,20),f,20000,0);
 CHECK(visibleText(&dock,"Мониторинг · последние 120 с")&&visibleText(&dock,"Сигналы за последние 25 с"));
 CHECK(start->isEnabled()&&!stop->isEnabled()&&!duration->isEnabled()&&!mode->isEnabled()&&live->isEnabled()&&reset->isEnabled()&&ex->isEnabled());
 const auto liveGraphs=graphs(&dock);for(auto *g:liveGraphs)CHECK(g->count()==20);
 expanded->click();QApplication::processEvents();CHECK(got.live&&!got.compact&&got.mode=="stream");
 CHECK(graphs(&dock)==liveGraphs);for(auto *g:liveGraphs)CHECK(g->count()==20);
 // Appearance controls stay independent of the live sampler. All ten scoped
 // palettes, installed fonts, point sizes and defaults are exercised.
 auto *appearance=dock.findChild<QToolButton*>("doctorAppearance");
 auto *theme=dock.findChild<QComboBox*>("doctorTheme"),*family=dock.findChild<QComboBox*>("doctorFontFamily");
 auto *size=dock.findChild<QSpinBox*>("doctorFontSize");auto *save=dock.findChild<QPushButton*>("doctorSave"),*defaults=dock.findChild<QPushButton*>("doctorDefaults");
 CHECK(appearance&&theme&&family&&size&&save&&defaults&&theme->count()==10&&family->count()>=1&&size->minimum()==10&&size->maximum()==20);
 const QStringList expectedThemes={"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"};for(int n=0;n<expectedThemes.size();++n)CHECK(theme->itemData(n).toString()==expectedThemes[n]);CHECK(theme->itemText(6)==QString::fromUtf8("Изумруд")&&theme->itemText(7)==QString::fromUtf8("Новогодняя"));
 CHECK(family->itemData(0).toString().isEmpty());
 const bool exposesFonts=!QFontDatabase::families().isEmpty();
 if(exposesFonts)CHECK(family->count()>1);
 else std::cout<<"CAPABILITY: platform exposes no installed font families; system fallback tested, family selection skipped only. "<<"platform="<<QApplication::platformName().toStdString()<<"\n";
 appearance->click();QApplication::processEvents();
 QSet<QString> styles;
 for(int n=0;n<theme->count();++n){theme->setCurrentIndex(n);QApplication::processEvents();styles.insert(dock.styleSheet());CHECK(got.live&&got.mode=="stream"&&!got.compact);}
 CHECK(styles.size()==10);theme->setCurrentIndex(theme->findData("light"));
 if(exposesFonts)family->setCurrentIndex(1);
 size->setValue(20);QApplication::processEvents();CHECK(got.fontPointSize==20&&(exposesFonts?!got.fontFamily.isEmpty():got.fontFamily.isEmpty()));
 CHECK(dock.font().pointSize()==20);if(exposesFonts)CHECK(dock.font().family()==family->currentData().toString());
 dock.resize(325,760);QApplication::processEvents();if(dock.width()>350)std::cerr<<"narrow 20pt actual width "<<dock.width()<<"\n";
 CHECK(dock.width()<=350&&gridColumns(&dock)==1);
 for(auto *g:graphs(&dock))if(!g->hasValidData()){auto empty=g->emptyLabelLayout();CHECK(empty.text==QString::fromUtf8("Нет данных")&&empty.safeRect.contains(empty.inkRect));}
 compact->click();QApplication::processEvents();dock.resize(260,620);QApplication::processEvents();
 CHECK(dock.width()<=270&&gridColumns(&dock)==1);
 auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(scroll&&scroll->viewport()->height()>150);
 auto *pinned=dock.findChild<QFrame*>("doctorOverview");auto *pinnedScroll=dock.findChild<QScrollArea*>("doctorOverviewScroll");CHECK(pinned&&pinnedScroll&&pinned->height()<=pinnedScroll->height()+90&&pinned->height()<200);
 CHECK(scroll->widget()->width()<=scroll->viewport()->width()+2);
 for(auto *card:metricCards(&dock)){
  auto *title=card->findChild<QLabel*>("metricTitle"),*value=card->findChild<QLabel*>("metricValue");CHECK(title&&value);
  if(card->isHorizontalCompact()){
   CHECK(title->fontMetrics().horizontalAdvance(title->text())<=title->width()+2);
   CHECK(value->fontMetrics().horizontalAdvance(value->text())<=value->width()+2);
  }else{
   CHECK(title->fontMetrics().boundingRect(QRect(0,0,title->width(),1000),Qt::TextWordWrap,title->text()).height()<=title->height()+2);
   CHECK(value->fontMetrics().boundingRect(QRect(0,0,value->width(),1000),Qt::TextWordWrap,value->text()).height()<=value->height()+2);
  }
 }
 for(auto *g:graphs(&dock))if(!g->hasValidData()){auto empty=g->emptyLabelLayout();CHECK(empty.text==QString::fromUtf8("Нет данных")&&empty.safeRect.contains(empty.inkRect));}
 std::cout<<"Compact 20pt / 260px: actual dock "<<dock.width()<<"px, graph viewport "<<scroll->viewport()->height()<<"px; stacked readable headers, empty ink safely centered\n";
 int writes=0;dock.onSaveSettings=[&]{++writes;};save->click();CHECK(writes==1);
 const int beforeDefault=changes;defaults->click();QApplication::processEvents();
 CHECK(changes==beforeDefault+1&&got.live&&got.mode=="stream"&&got.minutes==10&&got.compact&&got.theme=="cyan"&&got.fontFamily.isEmpty()&&got.fontPointSize==10);
 CHECK(visibleText(&dock,"Мониторинг · последние 120 с")&&dock.font().pointSize()==10&&graphs(&dock)==liveGraphs);
 for(auto *g:liveGraphs)CHECK(g->count()==20);
 appearance->click();dock.resize(730,1080);QApplication::processEvents();
 live->click();CHECK(!got.live);CHECK(!duration->isEnabled()); // controller has not stopped actual sampler yet
 dock.setLiveMonitoring(false);QApplication::processEvents();
 CHECK(visibleText(&dock,"Мониторинг завершён")&&visibleText(&dock,"Мониторинг OBS")&&visibleText(&dock,"Сигналы за последние 25 с"));
 CHECK(duration->isEnabled()&&mode->isEnabled()&&ex->isEnabled()&&reset->isEnabled());
 pref.mode="record";pref.live=false;pref.compact=false;dock.setSettings(pref);
 CHECK(visibleText(&dock,"Мониторинг OBS")); // final report is still live OBS, not relabelled record
 dock.setRunning(true);dock.updateView(fixture(false,12),{},12000,10);
 CHECK(visibleText(&dock,"Запись")&&!visibleText(&dock,"Мониторинг завершён")&&!live->isEnabled());
 dock.setRunning(false);
 // Screenshot is a deterministic demo, never a claim about a real OBS run.
 dock.setRunning(false);Settings demo;demo.overviewEnabled=true;demo.minutes=10;demo.mode="stream";demo.compact=true;dock.setSettings(demo);dock.setRunning(true);dock.updateView(samples,f,149000,10);
 dock.setStatus(QString::fromUtf8("Демонстрационные данные · не измерения OBS"));
 dock.resize(730,1250);QApplication::processEvents();
 if(argc>1){
  const QString path=QString::fromLocal8Bit(argv[1]);CHECK(dock.grab().save(path+"/Doctor_V11_Compact.png"));
  expanded->click();QApplication::processEvents();CHECK(dock.grab().save(path+"/Doctor_V11_Expanded.png"));
  dock.setRunning(false);demo.compact=true;demo.live=true;dock.setSettings(demo);dock.setLiveMonitoring(true);dock.updateView(samples,f,149000,0);
  dock.setStatus(QString::fromUtf8("Демонстрационные данные · не измерения OBS"));   auto settleShot=[&]{for(int n=0;n<16;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);QApplication::processEvents();}};
   settleShot();CHECK(dock.grab().save(path+"/Doctor_V11_Live.png"));
   dock.setLiveMonitoring(false);dock.setRunning(false);demo.live=false;demo.controlsCollapsed=true;demo.overviewEnabled=false;dock.setSettings(demo);dock.updateView(samples,f,149000,10);
   dock.setStatus(QString::fromUtf8("Демонстрационные данные · не измерения OBS"));settleShot();
   auto* sc=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(sc);
   auto snap=[&](QWidget* target,const QString& name){if(!target)return false;sc->ensureWidgetVisible(target,0,8);settleShot();return dock.grab().save(path+"/"+name+".png");};
   auto* appearance=dock.findChild<QToolButton*>("doctorAppearance");CHECK(appearance);appearance->setChecked(true);settleShot();
   auto* theme=dock.findChild<QComboBox*>("doctorTheme");CHECK(theme);
   for(auto key:{"cyan","obsidian","arctic"}){theme->setCurrentIndex(theme->findData(QString::fromLatin1(key)));settleShot();CHECK(snap(theme,QString("Doctor_theme_%1").arg(key)));}
   theme->setCurrentIndex(theme->findData(QStringLiteral("cyan")));appearance->setChecked(false);settleShot();
   auto* metrics=dock.findChild<QToolButton*>("doctorMetricOptions");CHECK(metrics);metrics->setChecked(true);settleShot();
   CHECK(snap(dock.findChild<QCheckBox*>("doctorMetricFps"),"Doctor_monitoring_settings"));
   auto* attention=dock.findChild<QToolButton*>("doctorAttentionOptions");CHECK(attention);attention->setChecked(true);settleShot();CHECK(snap(dock.findChild<QCheckBox*>("doctorAttentionEnabled"),"Doctor_warning_settings"));
   CHECK(snap(dock.findChild<QCheckBox*>("doctorIncidentEnabled"),"Doctor_comparison_incident_settings"));
   metrics->setChecked(false);settleShot();
   auto* picker=dock.findChild<QToolButton*>("doctorCompactOptions");CHECK(picker);picker->setChecked(true);settleShot();
   CHECK(snap(dock.findChild<QWidget*>("doctorCompactOrderPicker"),"Doctor_graph_selection"));picker->setChecked(false);settleShot();
   CHECK(snap(dock.findChild<QWidget*>("doctorFindingHost"),"Doctor_findings"));
 }
 std::cout<<"PASS actual Qt Dock controls/callbacks, hidden 120-point limit, insufficient active output, unavailable reason, expandable findings, stable finding widget identity on live count/observed changes, compact/expanded active toggle, narrow responsive cards, independent live preference/active state/finished report, eight scoped themes/font size/family and presentation-only defaults/save, manual mode, reset/export, RU labels\n";
}

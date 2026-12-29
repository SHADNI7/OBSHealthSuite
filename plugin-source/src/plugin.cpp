#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/config-file.h>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QMutex>
#include <QtCore/QMetaObject>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <thread>
#include <atomic>
#include <exception>
#include "model.h"
#include "observation.h"
#include "rules.h"
#include "report.h"
#include "settings.h"
#include "metrics.h"
#include "ui.h"
#include "overlay.h"
#include "dock_layout.h"
#include "attention.h"
#include "comparison.h"
#include "incident.h"
#include "stream_incident_observer.h"
#include "floating_pin.h"
#include "popout_monitor.h"
#include <util/bmem.h>

#include "telemetry.h"
#include "dock_scroll_host.h"



namespace doctor {
class Controller;
static Controller *controller=nullptr;
static QMutex hotkeyMutex;
static QObject *hotkeyContext=nullptr;
class Controller : public QObject {
 QPointer<DoctorDock> panel;
 QPointer<health_suite::DockScrollHost> dockHost;
 bool dockAdded=false, stopping=false, exiting=false;
 DockLayoutTracker layoutTracker;
 FloatingPin floatingPin;
 std::unique_ptr<PopoutMonitor> popout;
 ObservationState observation;
 Settings settings;
 Collector collector;
 RuleEngine engine;
 AttentionEngine attention;
 IncidentTracker incidents;
 StreamIncidentObserver incidentObserver;
 ComparisonAccumulator comparison,streamComparison;
 std::unique_ptr<ComparisonStore> comparisonStore;
 QString comparisonProfile,comparisonLast,streamComparisonLast;
 QJsonObject comparisonPrevious,streamComparisonPrevious;
 bool comparisonActive=false,streamComparisonActive=false;
 qint64 comparisonStartMs=0,streamComparisonStartMs=0,lastComparisonDisplay=-1;
 Session session;
 QElapsedTimer clock;
 QTimer timer;
 Hotkeys keys{OBS_INVALID_HOTKEY_ID,OBS_INVALID_HOTKEY_ID,OBS_INVALID_HOTKEY_ID};
 std::thread exportWorker;
 std::atomic<bool> exportDone{true};
 bool capturedActiveContext=false;
 static constexpr const char *dockId="obsStabilityDoctor";


 void preservePopoutPreferences(Settings &s)const{
  s.popoutAlwaysOnTop=settings.popoutAlwaysOnTop;s.popoutX=settings.popoutX;s.popoutY=settings.popoutY;s.popoutW=settings.popoutW;s.popoutH=settings.popoutH;s.popoutDensity=settings.popoutDensity;s.popoutMetrics=settings.popoutMetrics;s.popoutOrder=settings.popoutOrder;
 }
 void updatePopout(){if(popout)popout->updateSamples(session.recent,observation.active()?session.settings.enabledMetrics:settings.enabledMetrics,observation.active());}
 void openPopout(){
  if(exiting)return;if(!popout){popout=std::make_unique<PopoutMonitor>();popout->onPreferencesChanged=[this](bool pinned,QRect geometry){
   settings.popoutAlwaysOnTop=pinned;if(geometry.isValid()){settings.popoutX=geometry.x();settings.popoutY=geometry.y();settings.popoutW=geometry.width();settings.popoutH=geometry.height();}settings=normalize(settings);persist();
  };popout->onSelectionChanged=[this](quint64 mask,const QVector<int>&order){settings.popoutMetrics=mask;settings.popoutOrder=order;settings=normalize(settings);persist();};popout->onDensityChanged=[this](int density){settings.popoutDensity=density;settings=normalize(settings);persist();};}
  popout->setSettings(settings);updatePopout();popout->openMonitor();
 }
 void clearAttention(){attention.clear();if(panel)panel->setAttention({});}
 void loadComparisonProfile(){
  comparisonActive=streamComparisonActive=false;comparisonLast.clear();streamComparisonLast.clear();comparisonPrevious={};streamComparisonPrevious={};lastComparisonDisplay=-1;
  char *profile=obs_frontend_get_current_profile_path();comparisonProfile=comparisonProfileHash(profile?QString::fromUtf8(profile):QString{});if(profile)bfree(profile);
  char *raw=obs_module_config_path("comparison-history.json");const QString path=raw?QString::fromUtf8(raw):QString{};if(raw)bfree(raw);
  comparisonStore.reset();if(!path.isEmpty()&&!comparisonProfile.isEmpty()){
   auto store=std::make_unique<ComparisonStore>(path);QString error;if(store->load(&error))comparisonStore=std::move(store);
   else comparisonLast=error;
  }
  if(panel)panel->setComparison(settings.comparisonEnabled?(comparisonLast.isEmpty()?QString::fromUtf8("Запустите наблюдение для сравнения завершённых сеансов этого профиля."):comparisonLast):QString{});
 }
 int comparisonInterval()const{return observation.live()?liveSampleIntervalMs:formalSampleIntervalMs;}
 void startStreamComparison(bool full){
  if(!settings.comparisonEnabled||!observation.active()||streamComparisonActive||!comparisonStore)return;
  auto scope=session.settings;scope.mode="stream";
  streamComparisonStartMs=clock.isValid()?clock.elapsed():0;
  streamComparison.reset(scope,full?QStringLiteral("stream-active"):QStringLiteral("stream-partial"),comparisonInterval(),QDateTime::currentDateTimeUtc());
  streamComparisonPrevious=comparisonStore->previous(comparisonProfile,streamComparison.snapshot(0,false));streamComparisonActive=true;streamComparisonLast.clear();lastComparisonDisplay=-1;
 }
 void beginComparisons(bool partial=false){
  comparisonActive=streamComparisonActive=false;comparisonLast.clear();streamComparisonLast.clear();comparisonPrevious={};streamComparisonPrevious={};lastComparisonDisplay=-1;
  if(!settings.comparisonEnabled||!comparisonStore)return;
  comparisonStartMs=partial&&clock.isValid()?clock.elapsed():0;
  comparison.reset(session.settings,partial?QStringLiteral("observation-partial"):QStringLiteral("observation"),comparisonInterval(),partial?QDateTime::currentDateTimeUtc():session.startedUtc);
  comparisonPrevious=comparisonStore->previous(comparisonProfile,comparison.snapshot(0,false));comparisonActive=true;
  if(obs_frontend_streaming_active())startStreamComparison(false);
 }
 void updateComparisonDisplay(qint64 elapsed,bool force=false){
  if(!panel)return;if(!settings.comparisonEnabled){panel->setComparison({});return;}
  if(!force&&lastComparisonDisplay>=0&&elapsed-lastComparisonDisplay<5000)return;
  lastComparisonDisplay=elapsed;QStringList sections;
  if(comparisonActive)sections<<QString::fromUtf8("Наблюдение:\n")+compareSummaries(comparison.snapshot(std::max<qint64>(0,elapsed-comparisonStartMs),false),comparisonPrevious);
  else if(!comparisonLast.isEmpty())sections<<QString::fromUtf8("Наблюдение:\n")+comparisonLast;
  if(streamComparisonActive)sections<<QString::fromUtf8("Трансляция (отдельный измеренный интервал):\n")+compareSummaries(streamComparison.snapshot(std::max<qint64>(0,elapsed-streamComparisonStartMs),false),streamComparisonPrevious);
  else if(!streamComparisonLast.isEmpty())sections<<QString::fromUtf8("Трансляция:\n")+streamComparisonLast;
  panel->setComparison(sections.isEmpty()?QString::fromUtf8("Нет текущего наблюдения. История сохраняется только с вашего разрешения."):sections.join(QStringLiteral("\n\n")));
 }
 void finishStreamComparison(qint64 elapsed){
  if(!streamComparisonActive)return;
  const auto completed=streamComparison.snapshot(std::max<qint64>(0,elapsed-streamComparisonStartMs),true);streamComparisonActive=false;
  streamComparisonLast=compareSummaries(completed,streamComparisonPrevious);
  if(settings.comparisonEnabled&&comparisonStore&&completed.value("observations").toDouble()>0.){
   QString error;if(!comparisonStore->save(comparisonProfile,completed,&error)&&!error.isEmpty())streamComparisonLast+=QStringLiteral("\n")+error;
  }
  updateComparisonDisplay(elapsed,true);
 }
 void finishObservationComparison(qint64 elapsed){
  // Ending observation does not mean OBS ended its stream. Never save a
  // still-running stream as a completed stream window.
  streamComparisonActive=false;
  if(comparisonActive){
   const auto completed=comparison.snapshot(std::max<qint64>(0,elapsed-comparisonStartMs),true);comparisonActive=false;
   comparisonLast=compareSummaries(completed,comparisonPrevious);
   if(settings.comparisonEnabled&&comparisonStore&&completed.value("observations").toDouble()>0.){
    QString error;if(!comparisonStore->save(comparisonProfile,completed,&error)&&!error.isEmpty())comparisonLast+=QStringLiteral("\n")+error;
   }
  }
  updateComparisonDisplay(elapsed,true);
 }
 void clearComparisonHistory(){
  if(!comparisonStore||comparisonProfile.isEmpty())return;QString error;
  if(comparisonStore->clearProfile(comparisonProfile,&error)){
   comparisonPrevious={};streamComparisonPrevious={};comparisonLast.clear();streamComparisonLast.clear();
  }else comparisonLast=error;
  updateComparisonDisplay(clock.isValid()?clock.elapsed():0,true);
 }
 void showIncident(const std::optional<IncidentSnapshot> &snapshot){if(snapshot&&panel&&settings.incidentEnabled&&!exiting)panel->showIncident(*snapshot);}
 void attachIncidentOutput(){if(settings.incidentEnabled&&!exiting)incidentObserver.attach(obs_frontend_get_streaming_output());}
 void syncIncidentSetting(bool startExisting=true){
  incidents.setEnabled(settings.incidentEnabled);
  if(!settings.incidentEnabled){incidentObserver.detach();return;}
  attachIncidentOutput();if(startExisting&&obs_frontend_streaming_active())incidents.started(incidentObserver.elapsed());
 }
 void syncFeatureSettings(const Settings &previous){
  if(!settings.attentionEnabled)clearAttention();
  if(previous.alwaysOnTop!=settings.alwaysOnTop)floatingPin.setPreference(settings.alwaysOnTop);
  if(popout)popout->setSettings(settings);
  if(previous.incidentEnabled!=settings.incidentEnabled)syncIncidentSetting();
  if(previous.comparisonEnabled!=settings.comparisonEnabled){
   if(!settings.comparisonEnabled){comparisonActive=streamComparisonActive=false;comparisonLast.clear();streamComparisonLast.clear();comparisonPrevious={};streamComparisonPrevious={};if(panel)panel->setComparison({});}
   else if(observation.active()&&!comparisonActive)beginComparisons(true);
   updateComparisonDisplay(clock.isValid()?clock.elapsed():0,true);
  }
 }
 QVector<Finding> currentFindings()const{
  return session.liveMonitoring?engine.liveFindings(session.elapsedMs):engine.findings();
 }
 void ui(bool force=false){
  if(panel&&(force||panel->isVisible()||panel->hasVisibleDetailWindows()))panel->updateView(session.recent,currentFindings(),session.elapsedMs,session.settings.minutes);
  updatePopout();
 }
 void status(const QString &text){if(panel)panel->setStatus(text);}
 bool persist(){const bool ok=writeProfile(settings,keys);if(!ok)blog(LOG_DEBUG,"[Stability Doctor] profile preferences not saved (profile may be unavailable)");return ok;}
 void applyAppearance(const Settings &proposed){
  settings.compact=proposed.compact;settings.controlsCollapsed=proposed.controlsCollapsed;settings.compactMetrics=proposed.compactMetrics;settings.compactOrder=proposed.compactOrder;settings.expandedOrder=proposed.expandedOrder;settings.overviewMetrics=proposed.overviewMetrics;settings.overviewOrder=proposed.overviewOrder;settings.overviewCollapsed=proposed.overviewCollapsed;settings.overviewEnabled=proposed.overviewEnabled;settings.theme=proposed.theme;settings.expandedDetailPins=proposed.expandedDetailPins;settings.expandedDetailGeometry=proposed.expandedDetailGeometry;
  settings.fontFamily=proposed.fontFamily;settings.fontPointSize=proposed.fontPointSize;
  settings.attentionEnabled=proposed.attentionEnabled;settings.attentionFpsPercent=proposed.attentionFpsPercent;settings.attentionDropPct=proposed.attentionDropPct;settings.attentionCooldownSeconds=proposed.attentionCooldownSeconds;settings.attentionIntervalSeconds=proposed.attentionIntervalSeconds;settings.comparisonEnabled=proposed.comparisonEnabled;settings.incidentEnabled=proposed.incidentEnabled;settings.alwaysOnTop=proposed.alwaysOnTop;
 }
 bool confirmReplace(const QString &title){
  return !session.totalSamples||QMessageBox::question(panel,title,
   QString::fromUtf8("Новый режим очистит предыдущие измерения в памяти. Если нужен старый отчёт, сначала экспортируйте его. Продолжить?"),
   QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
 }
 // Start and stop use exactly one collector and timer. Live acquisition is
 // independent of Dock visibility; only rendering depends on visibility.
 bool beginObservation(ObservationKind kind){
  if(stopping||!panel)return false;
  if(!hasAcquisition(settings)){status(QString::fromUtf8("Выберите хотя бы один показатель мониторинга."));return false;}
  if(!observation.begin(kind))return false;
  engine.clear();clearAttention();session=Session{};overlay::clear();capturedActiveContext=false;
  try{
   collector.start(settings.enabledMetrics,settings.micSourceUuid,settings.advancedDiskEnabled,settings.advancedCpuFrequencyEnabled,settings.advancedVramEnabled);session.begin(settings,collector.metadata(),observation.live());
   panel->setMeasuredMetrics(session.settings.enabledMetrics);
   clock.start();beginComparisons();panel->setRunning(observation.formal());panel->setLiveMonitoring(observation.live());ui(true);updateComparisonDisplay(0,true);
   timer.setInterval(observation.live()?liveSampleIntervalMs:formalSampleIntervalMs);timer.start();
   blog(LOG_INFO,"[Stability Doctor] observation started; live=%d",observation.live()?1:0);
   return true;
  }catch(const std::exception &e){
   collector.stop();observation.end();timer.stop();panel->setRunning(false);panel->setLiveMonitoring(false);
   
   status(QString::fromUtf8("Не удалось запустить наблюдение: ")+QString::fromUtf8(e.what()));
   blog(LOG_WARNING,"[Stability Doctor] failed to start observation");
   return false;
  }
 }
 void changeSettings(Settings proposed){
  const auto previous=settings;preservePopoutPreferences(proposed);
  proposed=ui_detail::resolveAppearanceSettings(normalize(proposed));
  if(observation.formal()){
   // Presentation remains configurable even during formal measurements.
   applyAppearance(proposed);syncFeatureSettings(previous);persist();return;
  }
  if(observation.live()){proposed.enabledMetrics=settings.enabledMetrics;proposed.advancedDiskEnabled=settings.advancedDiskEnabled;proposed.advancedCpuFrequencyEnabled=settings.advancedCpuFrequencyEnabled;proposed.advancedVramEnabled=settings.advancedVramEnabled;} // immutable observation coverage
  if(proposed.live&&!hasAcquisition(proposed)){proposed.live=false;if(panel)panel->setSettings(proposed);}
  if(proposed.live&&!observation.live()){
   if(!confirmReplace(QString::fromUtf8("Включить мониторинг?"))){
    applyAppearance(proposed);syncFeatureSettings(previous);if(panel)panel->setSettings(settings);persist();return;
   }
   settings=proposed;persist();
   if(beginObservation(ObservationKind::Live))status(QString::fromUtf8("Мониторинг включён · советы обновляются примерно каждую секунду."));
   else{settings.live=false;persist();if(panel)panel->setSettings(settings);}
  }else if(!proposed.live&&observation.live()){
   settings=proposed;stop(QString::fromUtf8("Мониторинг выключен"));persist();
  }else{settings=proposed;persist();}
  syncFeatureSettings(previous);
 }
 public:
 Controller(){
  timer.setInterval(formalSampleIntervalMs);timer.setTimerType(Qt::CoarseTimer);
  QObject::connect(&timer,&QTimer::timeout,this,[this]{tick();});
  incidentObserver.onStopped=[this](int code,IncidentErrorHint hint,qint64 elapsed,QDateTime utc){showIncident(incidents.stopped(code,elapsed,utc,hint));incidentObserver.detach();};
  incidentObserver.onReconnect=[this](qint64 elapsed,QDateTime utc){showIncident(incidents.reconnect(elapsed,utc));};
  incidentObserver.onRecovered=[this](qint64 elapsed){incidents.recovered(elapsed);};
  floatingPin.onAvailability=[this](bool available){if(panel)panel->setFloatingPinAvailable(available);};
 }
 bool init(){
  panel=new DoctorDock;
  dockHost=new health_suite::DockScrollHost(panel,"doctorDockScrollHost");
  dockAdded=obs_frontend_add_dock_by_id(dockId,"OBS Stability Doctor",dockHost);
  if(!dockAdded){delete dockHost;dockHost=nullptr;panel=nullptr;return false;}
  panel->onStart=[this](Settings s){start(s);};
  panel->onStop=[this]{stop(QString::fromUtf8("Остановлено пользователем"));};
  panel->onReset=[this]{reset();};
  panel->onExport=[this]{exportReport();};
  panel->onSettingsChanged=[this](Settings s){changeSettings(s);};
  panel->onClearComparison=[this]{clearComparisonHistory();};
  panel->onOpenPopout=[this]{openPopout();};
  panel->onOpenSelectedPopout=[this](quint64 mask,const QVector<int>&order){if(exiting||!(mask&FavoriteAll))return;settings.popoutMetrics=mask&FavoriteAll;settings.popoutOrder=order;settings=normalize(settings);persist();openPopout();};
  panel->onMicSources=[](){return detail::micSourceChoices();};
  panel->onSaveSettings=[this]{
   if(!panel)return;
   if(persist())QMessageBox::information(panel,QString::fromUtf8("Сохранение настроек"),QString::fromUtf8("Настройки панели сохранены в текущем профиле."));
   else QMessageBox::warning(panel,QString::fromUtf8("Сохранение настроек"),QString::fromUtf8("Не удалось сохранить настройки профиля."));
  };
  return true;
 }
 static QByteArray nativeDockState(){
  if(auto *cfg=obs_frontend_get_user_config())if(const char *state=config_get_string(cfg,"BasicWindow","DockState"))return QByteArray::fromBase64(QByteArray(state));
  return {};
 }
 void restoreDockLayout(){
  if(exiting||!panel)return;
  auto *main=qobject_cast<QMainWindow*>(static_cast<QWidget*>(obs_frontend_get_main_window()));
  if(!main)return;
  auto *mainDock=main->findChild<QDockWidget*>(QString::fromLatin1(dockId));
  const QByteArray nativeState=nativeDockState();
  char *raw=obs_module_config_path("dock-layout.json");
  const QString path=raw?QString::fromUtf8(raw):QString{};if(raw)bfree(raw);
  if(mainDock){if(!path.isEmpty())layoutTracker.start(main,mainDock,nullptr,path,nativeState);floatingPin.setPreference(settings.alwaysOnTop);floatingPin.attach(mainDock);}
 }
 void onFinishedLoading(){load();QTimer::singleShot(0,this,[this]{restoreDockLayout();});}
 void installHotkeys();
 void load(bool ready=true){
  if(observation.active())stop(QString::fromUtf8("Смена профиля OBS"));
  if(panel)panel->closeDetailWindows();settings=ui_detail::resolveAppearanceSettings(readProfile(keys));if(panel)panel->setSettings(settings);if(popout){popout->hide();popout->setSettings(settings);}floatingPin.setPreference(settings.alwaysOnTop);clearAttention();loadComparisonProfile();if(ready)syncIncidentSetting();
  // Only an explicitly saved opt-in for this profile can start automatically.
  // Formal tests never auto-start.
  if(settings.live&&ready){
   if(beginObservation(ObservationKind::Live))status(QString::fromUtf8("Мониторинг включён для этого профиля · 1 с."));
   else {settings.live=false;persist();if(panel)panel->setSettings(settings);}
   return;
  }
  if(settings.live&&!ready){status(QString::fromUtf8("Мониторинг включён в профиле; ожидание готовности OBS."));return;}
  if(!session.startedUtc.isValid())status(QString::fromUtf8("Готов к наблюдению. OBS и Windows не меняются."));
  else status(QString::fromUtf8("Профиль обновлён; предыдущий отчёт доступен до сброса."));
  ui(true);
 }
 void start(Settings s){
  if(observation.formal()||stopping||!panel)return;
  preservePopoutPreferences(s);s=ui_detail::resolveAppearanceSettings(normalize(s));
  if(!hasAcquisition(s)){status(QString::fromUtf8("Выберите хотя бы один показатель мониторинга."));return;}
  if(!confirmReplace(QString::fromUtf8("Начать новый тест?")))return;
  if(observation.live())stop(QString::fromUtf8("Переход к формальному тесту"));
  // Formal test explicitly turns off the live preference. No silent sampling
  // resumes when the test ends; user may enable monitoring again.
  s.live=false;settings=s;persist();panel->setSettings(settings);
  if(!beginObservation(ObservationKind::Formal))return;
  if(s.mode=="stream"&&!obs_frontend_streaming_active())
   status(QString::fromUtf8("Трансляция не запущена. Тест наблюдает OBS; запустите поток вручную при необходимости."));
  else if(s.mode=="record"&&!obs_frontend_recording_active())
   status(QString::fromUtf8("Запись не запущена. Тест наблюдает OBS; запустите запись вручную при необходимости."));
  else if(s.mode=="stress")
   status(QString::fromUtf8("Стресс-тест: наблюдение обычной работы. Откройте игру/нагрузку вручную; искусственная нагрузка не запускается."));
  else status(QString::fromUtf8("Сбор первой выборки…"));
 }
 void tick(){
  if(!observation.active())return;
  // One acquisition slot: ~1000 ms in live and formal modes.
  const auto elapsed=clock.elapsed();
  try{
   auto sample=collector.collect(elapsed);sample.elapsedMs=elapsed;
   if(!capturedActiveContext&&metricEnabled(settings.enabledMetrics,MetricBitrate|MetricDrops)&&(obs_frontend_streaming_active()||obs_frontend_recording_active())){
    session.metadata["first_active_output_context"]=collector.metadata();capturedActiveContext=true;
   }
   sample=filterDisabledMetrics(sample,session.settings.enabledMetrics);
   session.append(sample);engine.evaluate(sample,session.metadata,session.settings.enabledMetrics);
   if(panel)panel->setAttention(attention.evaluate(sample,settings,session.settings.enabledMetrics));
   if(settings.incidentEnabled){auto context=sample;context.elapsedMs=incidentObserver.elapsed();incidents.observe(context);}
   if(settings.comparisonEnabled){if(comparisonActive)comparison.observe(sample);if(streamComparisonActive)streamComparison.observe(sample);updateComparisonDisplay(elapsed);}
   overlay::update(engine.active());
   
   ui();
   if(panel&&panel->isVisible()){
    if(observation.live())status(QString::fromUtf8("Мониторинг • ")+rating(session,currentFindings()));
    else if(metricEnabled(settings.enabledMetrics,MetricBitrate|MetricDrops)&&settings.mode=="stream"&&!obs_frontend_streaming_active())status(QString::fromUtf8("Тест идёт; трансляция не активна, сетевые метрики н/д."));
    else if(metricEnabled(settings.enabledMetrics,MetricBitrate|MetricDrops)&&settings.mode=="record"&&!obs_frontend_recording_active())status(QString::fromUtf8("Тест идёт; запись не активна."));
    else status(QString::fromUtf8("Наблюдение • ")+rating(session,currentFindings()));
   }
   if(observation.formal()&&settings.minutes>0&&elapsed>=qint64(settings.minutes)*60000)stop(QString::fromUtf8("Заданная длительность истекла"));
  }catch(const std::exception &e){
   blog(LOG_WARNING,"[Stability Doctor] observation failed");
   if(observation.live()){settings.live=false;persist();if(panel)panel->setSettings(settings);}
   stop(QString::fromUtf8("Ошибка измерений: ")+QString::fromUtf8(e.what()));
  }
 }
 void stop(const QString &reason){
  if(!observation.active()||stopping)return;stopping=true;timer.stop();
  const bool wasLive=observation.live();
  collector.stop();observation.end();session.finish(reason,clock.isValid()?clock.elapsed():session.elapsedMs);finishObservationComparison(session.elapsedMs);clearAttention();
  overlay::clear();
  if(panel){panel->setRunning(false);panel->setLiveMonitoring(false);ui(true);}
  
  status((wasLive?QString::fromUtf8("Мониторинг завершён • "):QString::fromUtf8("Тест завершён • "))+rating(session,currentFindings()));
  blog(LOG_INFO,"[Stability Doctor] observation stopped; samples=%llu",static_cast<unsigned long long>(session.totalSamples));
  stopping=false;
 }
 void stopFromHotkey(){
  if(observation.live()){settings.live=false;persist();if(panel)panel->setSettings(settings);}
  stop(QString::fromUtf8("Остановлено горячей клавишей"));
 }
 void reset(){
  if(!panel)return;
  if((observation.active()||session.totalSamples)&&QMessageBox::question(panel,QString::fromUtf8("Сброс измерений"),
     QString::fromUtf8("Очистить только текущий отчёт Stability Doctor в памяти? Сцены, файлы и настройки OBS не меняются."),
     QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  const bool restartLive=observation.live();
  if(observation.active())stop(QString::fromUtf8("Сброс измерений"));
  session=Session{};engine.clear();clearAttention();overlay::clear();panel->setRunning(false);panel->setLiveMonitoring(false);ui(true);
  if(restartLive){
   if(beginObservation(ObservationKind::Live))status(QString::fromUtf8("История очищена; мониторинг продолжается."));
   else {settings.live=false;persist();panel->setSettings(settings);}
  }else status(QString::fromUtf8("Измерения очищены. Готов к тесту."));
 }
 void exportReport(){
  if(!panel)return;
  if(!session.startedUtc.isValid()){QMessageBox::information(panel,QString::fromUtf8("Экспорт"),QString::fromUtf8("Сначала включите мониторинг или запустите тест; отчёта пока нет."));return;}
  if(exportWorker.joinable()){
   if(!exportDone.load(std::memory_order_acquire)){QMessageBox::information(panel,QString::fromUtf8("Экспорт"),QString::fromUtf8("Предыдущий экспорт ещё выполняется."));return;}
   exportWorker.join();
  }
  QFileDialog dlg(panel,QString::fromUtf8("Сохранить локальный диагностический отчёт"),QDir::homePath());
  dlg.setAcceptMode(QFileDialog::AcceptSave);
  dlg.setNameFilters({QString::fromUtf8("JSON отчёт (*.json)"),QString::fromUtf8("HTML отчёт (*.html)"),QString::fromUtf8("Текст отчёта (*.txt)")});
  dlg.selectFile("OBS-Stability-Doctor-"+session.startedUtc.toLocalTime().toString("yyyyMMdd-HHmmss")+".json");
  if(dlg.exec()!=QDialog::Accepted||dlg.selectedFiles().isEmpty())return;
  QString path=dlg.selectedFiles().first(),format=QFileInfo(path).suffix().toLower();
  if(format!="json"&&format!="html"&&format!="txt"){
   const auto filter=dlg.selectedNameFilter();format=filter.contains("*.html")?"html":filter.contains("*.txt")?"txt":"json";
   path+="."+format;
   if(QFileInfo::exists(path)&&QMessageBox::question(panel,"OBS Stability Doctor",QString::fromUtf8("Файл уже существует. Заменить?")+QStringLiteral("\n")+path,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  }
  // Snapshot once by implicit sharing. All JSON/HTML/TXT generation and disk
  // write happen outside the GUI/render hot paths. Join at unload so plugin
  // code cannot be unloaded while the worker is still running.
  Session snap=session;
  if(observation.active())snap.stopReason=observation.live()?QString::fromUtf8("Частичный отчёт — мониторинг продолжается"):QString::fromUtf8("Частичный отчёт — тест продолжается");
  const auto findings=currentFindings();
  exportDone.store(false,std::memory_order_release);
  status(QString::fromUtf8("Экспорт отчёта…"));
  try{
   exportWorker=std::thread([this,path,format,snap=std::move(snap),findings]{
    QString error;bool ok=false;
    try{ok=saveReport(path,format,snap,findings,error);}catch(const std::exception &e){error=QString::fromUtf8(e.what());}
    QMetaObject::invokeMethod(this,[this,ok,error,path]{
     if(!panel)return;
     status(ok?QString::fromUtf8("Отчёт сохранён локально."):QString::fromUtf8("Экспорт не выполнен."));
     if(ok)blog(LOG_INFO,"[Stability Doctor] local report exported");
     else QMessageBox::warning(panel,QString::fromUtf8("Экспорт"),error);
     if(ok)QMessageBox::information(panel,QString::fromUtf8("Отчёт сохранён"),path);
    },Qt::QueuedConnection);
    exportDone.store(true,std::memory_order_release);
   });
  }catch(...){exportDone.store(true);status(QString::fromUtf8("Не удалось создать поток экспорта."));}
 }
 void onStreamingStarting(){attachIncidentOutput();}
 void onStreamingStarted(){attachIncidentOutput();if(settings.incidentEnabled)incidents.started(incidentObserver.elapsed());startStreamComparison(true);}
 void onStreamingStopping(){if(settings.incidentEnabled)incidents.stopping(incidentObserver.elapsed());}
 void onStreamingStopped(){if(clock.isValid())finishStreamComparison(clock.elapsed());}
 void onProfileChanging(){incidentObserver.detach();incidents.reset();if(observation.active())stop(QString::fromUtf8("Смена профиля OBS"));persist();}
 void onExit(){exiting=true;floatingPin.detach();incidentObserver.detach();incidents.reset();layoutTracker.stop(nativeDockState());if(observation.active())stop(QString::fromUtf8("Завершение OBS"));persist();overlay::clear();}
 void startFromHotkey(){start(settings);}
 void shutdown(){
  exiting=true;layoutTracker.stop();
  if(observation.active())stop(QString::fromUtf8("Модуль выгружен"));
  timer.stop();if(popout){popout->onPreferencesChanged={};popout->onSelectionChanged={};popout->onDensityChanged={};popout.reset();}if(panel)panel->closeDetailWindows();floatingPin.detach();incidentObserver.detach();incidents.reset();collector.stop();
  for(auto id:keys)if(id!=OBS_INVALID_HOTKEY_ID)obs_hotkey_unregister(id);
  keys.fill(OBS_INVALID_HOTKEY_ID);
  {QMutexLocker lock(&hotkeyMutex);delete hotkeyContext;hotkeyContext=nullptr;}
  if(exportWorker.joinable())exportWorker.join();
  overlay::clear();
  // Native OBS dock destruction also destroys its child widget. QPointer
  // clears automatically; only dispose a surviving child if needed.
  if(dockAdded){obs_frontend_remove_dock(dockId);dockAdded=false;}
  if(dockHost){delete dockHost;dockHost=nullptr;} panel=nullptr;
 }
};
static void hotkey(void *data,obs_hotkey_id,obs_hotkey_t*,bool pressed){
 if(!pressed)return;
 auto action=static_cast<int>(reinterpret_cast<intptr_t>(data));
 QMutexLocker lock(&hotkeyMutex);
 if(!hotkeyContext)return;
 QMetaObject::invokeMethod(hotkeyContext,[action]{
  if(!controller)return;
  if(action==1)controller->startFromHotkey();
  else if(action==2)controller->stopFromHotkey();
  else if(action==3)controller->exportReport();
 },Qt::QueuedConnection);
}
void Controller::installHotkeys(){
 {QMutexLocker lock(&hotkeyMutex);hotkeyContext=new QObject;}
 const char *names[]={"stability-doctor.start","stability-doctor.stop","stability-doctor.export"};
 const char *labels[]={"Stability Doctor: Запустить тест","Stability Doctor: Остановить наблюдение","Stability Doctor: Экспортировать отчёт"};
 for(int i=0;i<3;i++)keys[i]=obs_hotkey_register_frontend(names[i],labels[i],hotkey,reinterpret_cast<void*>(intptr_t(i+1)));
}
static void frontendEvent(enum obs_frontend_event event,void*){
 if(!controller)return;
 switch(event){
 case OBS_FRONTEND_EVENT_FINISHED_LOADING:controller->onFinishedLoading();break;
 case OBS_FRONTEND_EVENT_PROFILE_CHANGED:controller->load();break;
 case OBS_FRONTEND_EVENT_PROFILE_CHANGING:controller->onProfileChanging();break;
 case OBS_FRONTEND_EVENT_STREAMING_STARTING:controller->onStreamingStarting();break;
 case OBS_FRONTEND_EVENT_STREAMING_STARTED:controller->onStreamingStarted();break;
 case OBS_FRONTEND_EVENT_STREAMING_STOPPING:controller->onStreamingStopping();break;
 case OBS_FRONTEND_EVENT_STREAMING_STOPPED:controller->onStreamingStopped();break;
 case OBS_FRONTEND_EVENT_EXIT:controller->onExit();break;
 default:break;
 }
}
}
bool healthDoctorInit(){
 using namespace doctor;
 controller=new Controller;
 if(!controller->init()){delete controller;controller=nullptr;blog(LOG_WARNING,"[Stability Doctor] could not register dock");return false;}
 controller->installHotkeys();
 // Source registration is deferred until both docks have been created.
 // Frontend events are dispatched once by the suite module.
 controller->load(false);
 blog(LOG_INFO,"[Stability Doctor] loaded, idle; read-only diagnostic");
 return true;
}
void healthDoctorShutdown(){
 using namespace doctor;
 // The suite module owns the frontend event callback.
 if(controller){controller->shutdown();delete controller;controller=nullptr;}
}


void healthDoctorRegisterSources(){doctor::overlay::registerSource();}
void healthDoctorEvent(obs_frontend_event event){doctor::frontendEvent(event,nullptr);}

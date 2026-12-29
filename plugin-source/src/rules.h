#pragma once
#include "model.h"
#include <deque>
#include <QtCore/QSet>
namespace doctor {
// Evidence only. A finding records an observed metric and a possible cause,
// never an automatically proven cause. No settings or OS action is performed.
class RuleEngine {
 QMap<QString,Finding> seen;
 QVector<Finding> now;
 struct Recent {Finding latest;std::deque<qint64> times;};
 QMap<QString,Recent> recent;
 int eventKeys=0;
 bool micWasActive=false;
 std::optional<double> micLastEvents;
 qint64 lastElapsed=-1;
 quint32 ruleMask=MetricAll;
 // Require sustained evidence rather than a single transient disk/RAM spike.
 struct Sustained{
  int n=0;qint64 first=-1,last=-1;
  bool update(bool condition,qint64 elapsed){
   if(!condition||elapsed<0){*this={};return false;}
   if(last<0||elapsed<=last||elapsed-last>3000){n=1;first=elapsed;}
   else if(n<std::numeric_limits<int>::max())++n;
   last=elapsed;return n>=3&&last-first>=2000;
  }
 };
 Sustained diskBusy,diskSlow,ramPhysical,ramCommit,lowBitrate;
 QVector<std::pair<qint64,double>> bitrateWindow;
 static constexpr int maxEventKeys=64,maxRecentTimes=64,maxEventsPerSample=32;
 static int increment(int n){return n<std::numeric_limits<int>::max()?n+1:n;}
 static bool recentAt(qint64 when,qint64 elapsed){return when>=0&&elapsed>=when&&elapsed-when<=liveFindingWindowMs;}
 void prune(qint64 elapsed){
  for(auto it=recent.begin();it!=recent.end();){
   while(!it->times.empty()&&!recentAt(it->times.front(),elapsed))it->times.pop_front();
   if(it->times.empty()||!recentAt(it->latest.lastSeenMs,elapsed))it=recent.erase(it);else ++it;
  }
 }
 void record(Finding f,qint64 elapsed){
  // The formal report keeps the historical peak severity and count, while
  // active/recent live findings always use the latest observed severity.
  f.lastSeenMs=elapsed;
  auto it=seen.find(f.id);Finding historical=f;
  if(it==seen.end()){historical.count=1;seen.insert(f.id,historical);}
  else{historical.count=increment(it->count);historical.severity=std::max(f.severity,it->severity);seen[f.id]=historical;}
  auto &r=recent[f.id];
  if(r.times.empty()||r.times.back()!=elapsed)r.times.push_back(elapsed);
  if(r.times.size()>size_t(maxRecentTimes))r.times.pop_front();
  f.count=int(r.times.size());r.latest=f;
  now.append(f);
 }
 static double targetFps(const QJsonObject &meta){
  for(const char*k:{"target_fps","configured_fps","video_fps","base_fps","fps"}){
   auto v=meta.value(k);if(v.isDouble()&&v.toDouble()>0)return v.toDouble();
  }
  return 0.;
 }
 static bool above(const Sample &s,const char *k,double limit){auto v=metric(s,k);return v&&*v>limit;}
 public:
 void clear(){seen.clear();now.clear();recent.clear();eventKeys=0;micWasActive=false;micLastEvents.reset();lowBitrate={};lastElapsed=-1;ruleMask=MetricAll;diskBusy={};diskSlow={};ramPhysical={};ramCommit={};bitrateWindow.clear();}
 QVector<Finding> active()const{return now;} // current sample only
 QVector<Finding> liveFindings(qint64 elapsedMs)const{
  QVector<Finding> result;result.reserve(recent.size());
  for(auto it=recent.constBegin();it!=recent.constEnd();++it){
   if(!recentAt(it->latest.lastSeenMs,elapsedMs))continue;
   Finding f=it->latest;int count=0;
   for(auto t:it->times)if(recentAt(t,elapsedMs))++count;
   if(count){f.count=count;result.append(f);}
  }
  std::sort(result.begin(),result.end(),[](const Finding &a,const Finding &b){
   if(a.severity!=b.severity)return a.severity>b.severity;
   if(a.lastSeenMs!=b.lastSeenMs)return a.lastSeenMs>b.lastSeenMs;
   return a.id<b.id;
  });
  return result;
 }
 QVector<Finding> findings()const{
  QVector<Finding> list;list.reserve(seen.size());for(auto it=seen.constBegin();it!=seen.constEnd();++it)list.append(it.value());
  std::sort(list.begin(),list.end(),[](const Finding &a,const Finding &b){if(a.severity!=b.severity)return a.severity>b.severity;if(a.count!=b.count)return a.count>b.count;return a.id<b.id;});
  return list;
 }
 void evaluate(const Sample &original,const QJsonObject &metadata,quint32 enabled=MetricAll){
  enabled&=MetricAll;
  if(enabled!=ruleMask){clear();ruleMask=enabled;}
  now.clear();if(!enabled)return;
  // Collector already skips disabled acquisition. Apply a defensive mask
  // before evidence rules so stale/injected values cannot create advisories.
  const Sample filtered=enabled==MetricAll?Sample{}:filterDisabledMetrics(original,enabled);
  const Sample &s=enabled==MetricAll?original:filtered;
  if(lastElapsed>=0&&s.elapsedMs<lastElapsed){recent.clear();lowBitrate={};diskBusy={};diskSlow={};ramPhysical={};ramCommit={};bitrateWindow.clear();}
  if(lastElapsed>=0&&(s.elapsedMs<=lastElapsed||s.elapsedMs-lastElapsed>3000)){lowBitrate={};bitrateWindow.clear();}
  lastElapsed=s.elapsedMs;prune(s.elapsedMs);
  auto put=[&](QString id,Severity severity,QString category,QString observed,QString cause,QString check,QString action,QString risk){
   Finding f;f.id=id;f.severity=severity;f.category=category;f.observed=observed;f.cause=cause;f.check=check;f.action=action;f.risk=risk;record(std::move(f),s.elapsedMs);
  };
  auto lag=[&](const char*ratio,const char*den)->std::optional<double>{
   auto r=metric(s,ratio),d=metric(s,den);
   if(!r||(d&&*d<10.))return std::nullopt;
   return r;
  };
  if(auto x=lag("render_lag_pct","render_total_delta");x&&*x>1.){
   put("render_lag",*x>3.?Severity::Critical:Severity::Warning,"OBS / рендер",
    "Пропуски рендера: "+fmt(*x,2)+"% за интервал.",
    "ГП/ЦП не успевает обработать кадр, возможны тяжёлые источники или фильтры. Причина не измерена напрямую.",
    "Сравните загрузку ГП/ЦП, время кадра и статистику OBS на одной сцене. Проверьте браузерные источники, захват игры/экрана, фильтры, оверлеи и FPS.",
    "В тестовой копии сцены временно отключайте по одному тяжёлому источнику. Попробуйте ограничить FPS игры, затем сравнить; при необходимости снизить базовое/выходное разрешение или FPS OBS.",
    "Снижение FPS/разрешения влияет на качество. Отключение источника может убрать контент. Не менять рабочую сцену во время эфира.");
  }
  if(auto x=lag("encode_lag_pct","encode_total_delta");x&&*x>1.){
   put("encode_lag",*x>3.?Severity::Critical:Severity::Warning,"OBS / кодирование",
    "Пропуски кодирования: "+fmt(*x,2)+"% за интервал.",
    "Кодировщик не успевает; возможна перегрузка x264 ЦП или аппаратного энкодера NVENC/AMF/QSV.",
    "Сверьте выбранный encoder, пресет и статистику ГП Video Encode/ЦП. Проверьте разрешение, FPS, целевой bitrate и интервал ключевых кадров.",
    "Проведите запись/тестовый прогон с менее тяжёлым пресетом или подходящим аппаратным encoder. Keyframe interval выбирайте по требованиям платформы (часто 2 с, не универсально). Снижайте разрешение/FPS только если подтверждено кодирование.",
    "Смена кодировщика/параметров может требовать остановки записи или потока, повлиять на качество/совместимость.");
  }
  if(auto x=lag("network_drop_pct","network_total_delta");x&&*x>1.){
   put("network_drops",*x>3.?Severity::Critical:Severity::Warning,"Сеть",
    "Потерянные кадры выходного потока: "+fmt(*x,2)+"% за интервал.",
    "Поток не успевает отправлять данные; возможны недостаточный upload, Wi-Fi, VPN, перегрузка маршрута/ingest. Это не измерение IP-пакетов.",
    "Сравните битрейт, congestion и переподключения. Измерьте устойчивый upload отдельно от эфира. Проверьте другой ingest и кабель Ethernet вместо Wi-Fi.",
    "Снизьте целевой bitrate до стабильно доступного upload, прекратите конкурирующие отправки или проверьте другой ingest в тестовом сеансе. Сравните без VPN только если это разрешено политикой сети.",
    "Изменение bitrate снижает качество; смена ingest/VPN может прервать связь или изменить приватность. Не менять маршрут во время эфира.");
  }
  const auto b=metric(s,"bitrate_kbps"),t=metric(s,"target_kbps");
  if(b&&t&&*t>100&&*b>=0){
   const bool sustained=lowBitrate.update(*b<.8 * *t,s.elapsedMs);
   // Timestamp-based evidence keeps the same duration at 700 ms and 1 s.
   // Preserve the formal 8–10 observations over ~7–9 seconds nominally.
   while(!bitrateWindow.isEmpty()&&s.elapsedMs-bitrateWindow.first().first>=10000)bitrateWindow.removeFirst();
   if(bitrateWindow.size()>=16)bitrateWindow.removeFirst();
   bitrateWindow.append({s.elapsedMs,*b});
   if(sustained){
    put("bitrate_low",*b<.5 * *t?Severity::Critical:Severity::Warning,"Сеть / битрейт",
      "Факт "+fmt(*b,0)+" кбит/с, цель "+fmt(*t,0)+" кбит/с; ниже 80% в "+QString::number(lowBitrate.n)+" последовательных интервалах (не менее 2 секунд).",
      "Возможны congestion, динамический bitrate или переменный режим качества; при VBR отклонение от цели может быть штатным.",
      "Проверьте режим управления bitrate, network drops, congestion, upload и ingest. Убедитесь, что измеряется именно активная трансляция.",
      "При подтверждённых сетевых потерях протестируйте устойчивый меньший bitrate и Ethernet. Не менять encoder/битрейт на основании одного графика.",
      "Меньший bitrate ухудшает детализацию; тест скорости может загрузить сеть, проводите вне эфира.");
   }
   if(bitrateWindow.size()>=8&&s.elapsedMs-bitrateWindow.first().first>=7000){
    double avg=0;for(const auto &v:bitrateWindow)avg+=v.second;avg/=bitrateWindow.size();
    double ss=0;for(const auto &v:bitrateWindow)ss+=(v.second-avg)*(v.second-avg);
    const double cv=avg>1.?std::sqrt(ss/bitrateWindow.size())/avg:0.;
    if(cv>.2)put("bitrate_variation",Severity::Warning,"Сеть / битрейт",
     "Колебания фактического bitrate в окне 7–10 секунд: "+fmt(cv*100.,1)+"% (коэффициент вариации).",
     "Нестабильная отправка или нормальная динамическая регулировка/VBR в зависимости от контента.",
     "Сопоставьте режим bitrate, congestion, reconnect, dropped frames; проверьте, повторяется ли на той же сцене.",
     "Сравните одинаковый тест с устойчивым соединением и допустимым CBR/настройками сервиса; менять только одну переменную.",
     "CBR/bitrate меняет качество, размер потока и совместимость; не менять автоматически.");
   }
  }else{lowBitrate={};bitrateWindow.clear();}
  if(auto x=metric(s,"congestion_pct");x&&*x>30.)
   put("congestion",*x>80.?Severity::Critical:Severity::Warning,"Сеть","Congestion выходного потока: "+fmt(*x)+"%.",
       "OBS сообщает о заторе при отправке данных, но это не измерение задержки до сервера.",
       "Проверьте network drops, текущий bitrate, upload, состояние роутера и VPN.",
       "Во внеэфирном тесте попробуйте Ethernet, другой ingest или ниже bitrate, сравните статистику.",
       "Смена ingest/роутера может оборвать поток; тестировать вне эфира.");
  if(above(s,"reconnecting",.5))
   put("reconnect",Severity::Critical,"Сеть","OBS сообщает о переподключении активного потока.",
       "Соединение с сервисом прервано; возможна локальная сеть, маршрут или ingest.",
       "Проверьте журнал OBS, сервис, роутер и upload; исключите сбой провайдера.",
       "После безопасной остановки выполните короткий тест на другом ingest/кабеле.",
       "Любое переподключение влияет на зрителей; не запускать повторный поток автоматически.");
  const double fps=targetFps(metadata),expectedMs=fps>0.?1000./fps:0.;
  if(auto x=metric(s,"frame_ms_max");x&&*x>(expectedMs>0.?std::max(40.,2.5*expectedMs):50.)){
   put("frame_spike",*x>150.?Severity::Critical:Severity::Warning,"OBS / Windows",
    "Максимальный наблюдённый интервал видеотика: "+fmt(*x,2)+" мс"+(expectedMs>0.?"; ожидаемый интервал "+fmt(expectedMs,2)+" мс.":"."),
    "Паузы в видеоконвейере. Возможны ГП/ЦП, захват, browser source, оверлей, фоновые приложения. Не доказательство причины или времени ГП.",
    "Сопоставьте с ГП/ЦП, render/skipped frames и сменой сцен. Сравните один тест без необязательного Game Bar/DVR, сторонних оверлеев, лишних браузеров и с актуальным драйвером.",
    "Менять по одному фактору. Game Mode и HAGS сравнивайте только по измерению (HAGS может требовать перезагрузки). Не отключайте защиты Windows ради общей производительности.",
    "Отключение оверлея может лишить функций; HAGS/драйвер меняет совместимость, требует перезапуска. Не отключать VBS/Core Isolation/Memory Integrity или антивирус без оценки безопасности.");
  }
  if(auto lo=metric(s,"fps_1low");lo&&fps>0&&*lo<.80*fps)
   put("fps_low",Severity::Warning,"OBS / кадры","Наблюдаемый 1% Low видеотиков: "+fmt(*lo)+" FPS при заданных "+fmt(fps)+" FPS.",
       "Хвост длинных кадров; это каденция OBS, не измерение FPS игры или кодировщика.",
       "Сопоставьте время кадра, потери рендера и загрузку; смотрите несколько одинаковых прогонов.",
       "Снизьте частоту кадров или тяжесть источников в тестовой копии, проверьте плавность.",
       "Изменение FPS может ухудшить плавность видео; тестировать отдельно.");
  if(auto x=metric(s,"obs_cpu_pct");x&&*x>85.)
   put("obs_cpu_high",*x>95.?Severity::Critical:Severity::Warning,"OBS / ЦП","ЦП процесса OBS: "+fmt(*x)+"%.",
       "Процесс OBS сильно занят, возможно software encoder, фильтры, браузеры или сложный композитинг.",
       "Сравните x264 и доступный аппаратный encoder, время кадра и ЦП в диспетчере задач.",
       "По одному уменьшайте сложность тестовой сцены, попробуйте менее тяжёлый пресет/аппаратный encoder.",
       "Смена encoder влияет на качество и требует остановки outputs; не менять автоматически.");
  if(auto x=metric(s,"system_cpu_pct");x&&*x>85.)
   put("system_cpu_high",*x>95.?Severity::Critical:Severity::Warning,"Windows / ЦП","Системный ЦП: "+fmt(*x)+"%.",
       "Система загружена; нет доказательства, что именно OBS или конкретное приложение вызвало нагрузку.",
       "Проверьте диспетчер задач, фоновые обновления, браузер, игру и план питания. Сопоставьте с ЦП OBS.",
       "Закройте только ненужные доверенные приложения после сохранения работы; сравните план питания на подключённой сети. Антивирус оставить включённым; проверку расписания сканирования делать через его штатные средства.",
       "Закрытие приложений может потерять данные, активный план увеличивает расход энергии/нагрев. Не отключать защиту, VBS/Memory Integrity и не создавать широкие исключения.");
  if(auto x=metric(s,"system_gpu_pct");x&&*x>95.)
   put("system_gpu_high",Severity::Warning,"Windows / ГП","Измеренная системная загрузка ГП: "+fmt(*x)+"%.",
       "Высокая системная загрузка может отражать игры, другие приложения или OBS; сама по себе не доказывает перегрузку OBS.",
       "Сравните с ГП 3D OBS, render lag и кодированием; проверьте доступные показания ГП диспетчера задач.",
       "Если подтверждены пропуски рендера, отдельно сравните ограничение FPS игры или настройки графики.",
       "Снижение графики/FPS влияет на визуальный опыт; не менять автоматически.");
  if(auto x=metric(s,"gpu_3d_pct");x&&*x>95.)
   put("gpu_high",Severity::Critical,"Железо / ГП","Измеренный 3D ГП счётчик OBS: "+fmt(*x)+"%.",
       "ГП engine близок к насыщению, возможна конкуренция игры и OBS; не обязательно весь ГП использован на столько.",
       "Сравните ГП 3D/Video Encode, render lag; проверьте лимит FPS игры, масштаб рендера и источник захвата.",
       "Ограничьте FPS игры немного ниже предела ГП или уменьшите настройки графики/OBS в отдельном тесте. Проверьте официальный драйвер и охлаждение.",
       "Снижение графики/FPS влияет на игровой и визуальный опыт; обновление драйвера может требовать перезапуска и отката.");
  if(auto x=metric(s,"gpu_encode_pct");x&&*x>95.)
   put("gpu_encode_high",Severity::Warning,"OBS / ГП encoder","Измеренный ГП Video Encode счётчик OBS: "+fmt(*x)+"%.",
       "Аппаратный кодировщик может быть перегружен, особенно при одновременных записи/потоке.",
       "Проверьте encoding lag, режимы записи/потока, пресет и число активных encoder sessions.",
       "В отдельном тесте уменьшите нагрузку на encoder, сравните более лёгкий пресет или один output.",
       "Остановка записи/потока и снижение качества имеют последствия; не менять автоматически.");
  // The backend owns the actual cumulative event count. A latched red
  // signal remains active for the user without recording it once per tick.
  const bool micActive=above(s,"mic_clip_active",.5);
  const auto micEvents=metric(s,"mic_clip_events");
  if(micActive){
   if(!micWasActive||(micEvents&&(!micLastEvents||*micEvents>*micLastEvents))){
    QString observed=QString::fromUtf8("Входной пик микрофона достиг −0,1 dBFS или выше (близко к цифровому максимуму).");
    if(micEvents)observed+=QString::fromUtf8(" Событий за наблюдение: ")+fmt(*micEvents,0)+".";
    put("mic_clip",Severity::Warning,"Микрофон",observed,
        "Сигнал близок к цифровому пределу измеренного тракта. Аналоговый клиппинг или искажения на записи этим не доказаны.",
        "Проверьте выбранный источник микрофона, уровень в микшере и короткую контрольную запись.",
        "Уменьшите усиление микрофона вручную, увеличьте расстояние или проверьте настройки фильтров. Сравните тихую и громкую речь.",
        "Понижение усиления может сделать речь слишком тихой. Проверяйте отдельно; настройки не меняются автоматически.");
   }else if(seen.contains("mic_clip")){
    auto f=seen.value("mic_clip");f.lastSeenMs=s.elapsedMs;now.append(f);
   }
  }
  micWasActive=micActive;
  if(micEvents)micLastEvents=micEvents;
  if(above(s,"throttling",.5))
   put("throttling",Severity::Critical,"Железо / охлаждение","Надёжный датчик сообщает о троттлинге.",
       "Ограничение частоты по температуре или мощности, конкретный лимит надо проверить.",
       "Сопоставьте температуру, частоты и лимиты мощности по официальным показаниям.",
       "Уменьшите нагрузку в отдельном тесте и проверьте охлаждение/питание.",
       "Не обходите лимиты защиты оборудования; аппаратные изменения выполняйте осторожно.");
  // System-wide I/O: aggregate _Total cannot attribute load to a particular
  // physical drive, process, recording destination or game. Thresholds are
  // screening heuristics, not hardware-specific limits.
  const auto diskActive=metric(s,"disk_active_pct"),diskLatency=metric(s,"disk_latency_ms"),diskQueue=metric(s,"disk_queue_depth");
  const auto diskRead=metric(s,"disk_read_mbps"),diskWrite=metric(s,"disk_write_mbps");
  const bool busy=diskActive&&*diskActive>=90.;
  if(diskBusy.update(busy,s.elapsedMs)){
   QString evidence=QString::fromUtf8("PDH PhysicalDisk _Total: активность ")+fmt(*diskActive)+QString::fromUtf8("% в течение нескольких выборок.");
   if(diskQueue)evidence+=QString::fromUtf8(" Текущая очередь: ")+fmt(*diskQueue)+".";
   if(diskRead&&diskWrite)evidence+=QString::fromUtf8(" Чтение / запись: ")+fmt(*diskRead)+"/"+fmt(*diskWrite)+QString::fromUtf8(" МБ/с.");
   put("disk_busy",Severity::Warning,"ПК / диски",evidence,
       "Высокая системная активность дисков может совпадать с записью OBS, загрузками, игрой или другими задачами; конкретный диск и процесс не определены.",
       "В Диспетчере задач или Мониторе ресурсов проверьте конкретный диск, задержку, свободное место и фоновые операции. Сопоставьте время с фризами OBS.",
       "Проверьте тестовую запись в отдельной копии на другом подходящем диске, завершите ненужные загрузки вручную и сравните. Проверьте здоровье накопителя штатной утилитой производителя.",
       "Не отключайте антивирус, файл подкачки или защиту записи. Перенос записи меняет путь и доступное место; сначала проверьте место и тестовый результат.");
  }
  const bool nonzeroIo=(diskRead&&*diskRead>0.)||(diskWrite&&*diskWrite>0.);
  if(diskSlow.update(diskLatency&&*diskLatency>=40.&&nonzeroIo,s.elapsedMs))
   put("disk_latency",Severity::Warning,"ПК / диски",
       "Средняя задержка операций PhysicalDisk _Total: "+fmt(*diskLatency)+QString::fromUtf8(" мс при измеренном I/O в нескольких выборках."),
       "Возможна конкуренция за накопитель или медленная обработка I/O. 40 мс — ориентир скрининга, не универсальная граница для всех накопителей.",
       "Сопоставьте задержку конкретного диска с активностью, чтением/записью и временем фризов. Проверьте диск назначения записи отдельно.",
       "Сравните запись с меньшей фоновой нагрузкой или на подходящем другом накопителе. При повторении задержек проверьте состояние накопителя.",
       "Не меняйте драйверы и параметры кэширования во время эфира; диагностика не устанавливает неисправность накопителя.");
  const auto ram=metric(s,"ram_load_pct"),freeRam=metric(s,"ram_available_gib"),commit=metric(s,"ram_commit_pct"),pageReads=metric(s,"ram_page_reads_per_sec");
  if(ramPhysical.update(ram&&*ram>=90.&&freeRam&&*freeRam<=2.,s.elapsedMs)){
   QString evidence=QString::fromUtf8("Физическая RAM системы: ")+fmt(*ram)+QString::fromUtf8("%, доступно ")+fmt(giBToGB(*freeRam),2)+QString::fromUtf8(" ГБ несколько выборок подряд.");
   if(pageReads)evidence+=QString::fromUtf8(" Page Reads/sec: ")+fmt(*pageReads)+QString::fromUtf8(" (дисковые запросы чтения для hard faults, не только pagefile).");
   put("ram_pressure",Severity::Warning,"ПК / память",evidence,
       "Мало доступной физической памяти; Windows может чаще обращаться к диску. Это системная оценка, а не измерение потребления или FPS игры.",
       "Проверьте память и commit в Диспетчере задач, а hard faults — в Мониторе ресурсов; сопоставьте их с моментом фриза.",
       "Закройте вручную только ненужные известные приложения, уменьшите одновременно открытые тяжёлые задачи и сравните новый замер. При постоянном давлении оцените достаточность RAM.",
       "Не завершайте системные/неизвестные процессы и не отключайте файл подкачки; это может вызвать сбои.");
  }
  if(ramCommit.update(commit&&*commit>=90.,s.elapsedMs))
   put("ram_commit_pressure",Severity::Warning,"ПК / память",
       "Системный CommitTotal / CommitLimit: "+fmt(*commit)+QString::fromUtf8("% несколько выборок подряд (не процент физической RAM)."),
       "Система близка к лимиту выделенной виртуальной памяти; возможны неудачные выделения и нестабильность при дополнительной нагрузке.",
       "В Диспетчере задач проверьте выделенную память, доступный диск и настройки системного файла подкачки; отдельно оцените физическую RAM.",
       "Снизьте ненужную нагрузку, сравните тест и оставьте управление файлом подкачки Windows. При постоянном давлении разберитесь с потреблением памяти.",
       "Не отключайте и не уменьшайте файл подкачки ради FPS; это может уменьшить commit limit и привести к сбоям.");
  // Event text can vary; bound user-visible IDs and per-observation work.
  // Normal fixed collector events retain the same formal findings and IDs.
  QSet<QString> sampleEventIds;int handled=0;
  for(const auto &raw:s.events){
   if(raw.isEmpty())continue;
   if(handled>=maxEventsPerSample)break;
   QString event=raw.left(512),id="event_"+QString::number(qHash(event));
   if(!seen.contains(id)){
    if(eventKeys>=maxEventKeys)id="event_other";else ++eventKeys;
   }
   if(sampleEventIds.contains(id))continue;
   sampleEventIds.insert(id);++handled;
   put(id,Severity::Info,"Событие",event,
       "Совпадение по времени не устанавливает причину лагов.",
       "Сравните таймкод события со скачками FPS, ЦП, frame time и потерями.",
       "Повторите одинаковый тест изменив только один наблюдаемый фактор.",
       "Не прекращайте работу неизвестных процессов и не меняйте системные параметры автоматически.");
  }
 }
};
}

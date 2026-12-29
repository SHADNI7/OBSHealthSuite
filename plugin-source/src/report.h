#pragma once
#include "model.h"
#include <QtCore/QSaveFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTextStream>
namespace doctor {
inline QString rating(const Session &session,const QVector<Finding>& findings){
 if(!session.settings.enabledMetrics)return advancedMask(session.settings)?QString::fromUtf8("Расширенные метрики · оценка стабильности недоступна"):QString::fromUtf8("Показатели отключены");
 // Match the native dock's coverage rule. A short/inactive-output interval
 // is not proof of stability; measured warnings are still disclosed.
 bool critical=false,warning=false;
 for(const auto &f:findings){critical|=f.severity==Severity::Critical;warning|=f.severity==Severity::Warning;}
 int count=0;qint64 first=-1,last=-1;bool current=false;
 for(int n=0;n<session.recent.size();++n){
  const auto &s=session.recent[n];
  const bool usable=sampleUsable(s,session.settings.enabledMetrics,session.settings.mode);
  if(n==session.recent.size()-1)current=usable;
  if(usable){if(first<0)first=s.elapsedMs;last=s.elapsedMs;++count;}
 }
 if(!current||count<10||last-first<9000){
  if(critical)return QString::fromUtf8("Недостаточно данных; выявлен критический сигнал");
  if(warning)return QString::fromUtf8("Недостаточно данных; есть предупреждения");
  return QString::fromUtf8("Недостаточно данных");
 }
 if(critical)return QString::fromUtf8("Критично");
 if(warning)return QString::fromUtf8("Есть риск");
 return QString::fromUtf8("Стабильно по измеренным метрикам");
}
inline QJsonObject totals(const QJsonObject &stats){
 QJsonObject out;
 auto sum=[&](QString k)->QJsonValue{
  auto item=stats.value(k).toObject();return item.value("valid_count").toDouble()>0?item.value("sum"):QJsonValue(QJsonValue::Null);
 };
 for(auto pair:{std::pair<const char*,const char*>{"render_total_delta","render_lag_delta"},{"encode_total_delta","encode_lag_delta"},{"network_total_delta","network_drop_delta"}}){
  auto all=sum(pair.first),lost=sum(pair.second);
  QString base=QString::fromLatin1(pair.first).section('_',0,0);
  out[base+"_total"]=all;out[base+"_lost"]=lost;
  out[base+"_loss_pct"]=all.isDouble()&&lost.isDouble()&&all.toDouble()>0?QJsonValue(100.*lost.toDouble()/all.toDouble()):QJsonValue(QJsonValue::Null);
 }
 return out;
}
inline bool retiredAudioMetric(const QString &key){return key=="audio_sample_rate_hz"||key=="audio_max_buffer_ms"||key=="audio_fixed_buffering"||key=="audio_buffer_ms"||key=="audio_dropped"||key=="audio_sync_ms";}
inline QJsonObject reportJson(const Session &s,const QVector<Finding> &findings){
 QVector<Finding> scoped;
 for(const auto &item:findings){
  if(!s.liveMonitoring||(s.elapsedMs>=item.lastSeenMs&&s.elapsedMs-item.lastSeenMs<=liveFindingWindowMs))scoped.append(item);
 }
 QJsonArray f;for(const auto &item:scoped)f.append(findingJson(item));
 QJsonObject unavailable;for(auto it=s.lastUnavailable.constBegin();it!=s.lastUnavailable.constEnd();++it)if(!retiredAudioMetric(it.key()))unavailable[it.key()]=it.value();
 QJsonObject methods{
  {"sampling",s.liveMonitoring?"One GUI-thread observation nominally every 1000 ms; actual intervals may vary, see elapsed_ms and sample_interval_ms.":"One GUI-thread observation nominally every 1000 ms; actual intervals may vary, see elapsed_ms and sample_interval_ms."},
  {"frame_intervals","OBS tick callback cadence, not game FPS/GPU encode duration."},
  {"fps_low","Only available from actual bounded frame samples with sufficient sample count; rolling-window summaries, not global session percentiles."},
  {"missing","null = unavailable, not zero; reason is linked by metric key."},
  {"disk_scope","Windows PhysicalDisk(_Total) aggregated; active = 100 - % Idle Time within valid range, throughput decimal MB/s, current queue requests, Avg. Disk sec/Transfer converted to ms. Not a specific OBS/game drive."},
  {"ram_scope","Windows physical RAM system-wide, available/total GiB in raw JSON; human-readable RAM capacities converted to decimal GB; commit = CommitTotal/CommitLimit; page reads/sec are disk read operations to resolve hard page faults, not direct per-process faults."},
  {"mic_scope","Maximum digital input sample peak across channels during the collection interval; near-full-scale runs at or above -0.1 dBFS. The active flag is latched for 4 seconds. No proof of analogue distortion. mic_clip_events is the cumulative session count, not the sum of samples."},
  {"system_network_scope","Observed receive/transmit throughput in decimal Mbit/s: one confirmed physical default-route interface, otherwise aggregate active physical Ethernet/Wi-Fi interfaces. Includes LAN and VPN traffic on the underlying physical link; no logical virtual/VPN interfaces counted, not ISP capacity, speedtest or OBS bitrate."},
  {"percent","Loss percent uses paired numerator and denominator from the same valid intervals. Raw per-interval percent summaries are not weighted."},
  {"summary",s.liveMonitoring?"Aggregate metrics and counters since live monitoring activation; not limited to rolling raw samples.":"Aggregate metrics and counters since formal test start."},
  {"findings",s.liveMonitoring?"Latest observed findings within the past 25 seconds; occurrences within that window. Not historical peak severity.":"Historical findings since the formal test started; peak severity retained."}
 };
 auto summary=s.summary();
 for(const auto &key:summary.keys())if(retiredAudioMetric(key))summary.remove(key);
 auto lossTotals=totals(summary);const auto matched=s.pairedLossTotals();
 for(auto it=matched.constBegin();it!=matched.constEnd();++it)lossTotals[it.key()]=it.value();
 // Export cumulative clip count as max, not the sum of its repeated samples.
 const auto clip=summary.value("mic_clip_events").toObject();
 if(clip.value("valid_count").toDouble()>0){lossTotals["mic_clip_events"]=clip.value("max");auto counter=clip;counter["sum"]=QJsonValue::Null;summary["mic_clip_events"]=counter;}
 QJsonArray raw;
 for(auto item:s.rawJson()){
  auto row=item.toObject(),values=row.value("values").toObject(),reasons=row.value("unavailable").toObject();
  for(const auto &key:values.keys())if(retiredAudioMetric(key))values.remove(key);
  for(const auto &key:reasons.keys())if(retiredAudioMetric(key))reasons.remove(key);
  row["values"]=values;row["unavailable"]=reasons;raw.append(row);
 }
 return {{"schema_version",schemaVersion},{"plugin","OBS Stability Doctor"},{"plugin_version",pluginVersion},
         {"session_type",s.liveMonitoring?"live_monitoring":"formal_test"},{"live_monitoring",s.liveMonitoring},
         {"session_status",s.endedUtc.isValid()?"finished":"active"},
         {"coverage",QJsonObject{{"selected_groups",selectedMetricCount(s.settings.enabledMetrics)},{"total_groups",selectedMetricCount(MetricAll)},{"latest_measured_groups",s.recent.isEmpty()?0:measuredMetricCount(s.recent.last(),s.settings.enabledMetrics,s.settings.mode)},{"selection_fixed_for_observation",true}}},
         {"summary_scope",s.liveMonitoring?"since_live_activation":"entire_formal_test"},
         {"raw_samples_scope",s.liveMonitoring?"rolling_last_120_seconds":"bounded_formal_test_tail"},
         {"findings_scope",s.liveMonitoring?"recent_25_seconds":"entire_formal_test"},
         {"started_utc",s.startedUtc.toString(Qt::ISODateWithMs)},{"ended_utc",s.endedUtc.isValid()?QJsonValue(s.endedUtc.toString(Qt::ISODateWithMs)):QJsonValue(QJsonValue::Null)},
         {"duration_ms",double(s.elapsedMs)},{"stop_reason",s.stopReason},{"settings",settingsJson(s.settings)},
         {"metadata",s.metadata},{"rating",rating(s,scoped)},{"methods",methods},
         {"summary",summary},{"session_totals",lossTotals},{"findings",f},
         {"raw_samples",raw},{"raw_sample_limit",s.rawSampleLimit()},{"raw_window_ms",s.liveMonitoring?QJsonValue(double(historyWindowMs)):QJsonValue(QJsonValue::Null)},{"total_observations",double(s.totalSamples)},
         {"omitted_oldest_raw_samples",double(s.omitted())},{"last_unavailable_reasons",unavailable},
         {"risk_notice",QString::fromUtf8("Диагностика только наблюдает. Причины вероятны, не доказаны. Не изменяйте рабочий эфир или защиту Windows автоматически. Сравнивайте один фактор за раз.")}};
}
inline QString displayValue(const QJsonValue &v){
 if(v.isUndefined()||v.isNull())return QString::fromUtf8("н/д");
 if(v.isDouble())return QString::number(v.toDouble(),'g',9);
 if(v.isBool())return v.toBool()?QString::fromUtf8("Да"):QString::fromUtf8("Нет");
 if(v.isString())return v.toString();
 if(v.isObject())return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
 return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
}
inline QString metricLabel(const QString &key){
 static const QMap<QString,QString> labels{
  {"fps","FPS OBS"},{"frame_ms_avg","Средний интервал видеотика, мс"},{"frame_ms_max","Макс. интервал видеотика, мс"},
  {"fps_1low","1% Low видеотиков, FPS (окно)"},{"fps_01low","0.1% Low видеотиков, FPS (окно)"},{"system_net_down_mbps","Сеть системы: приём, Мбит/с"},{"system_net_up_mbps","Сеть системы: отправка, Мбит/с"},
  {"render_lag_pct","Render lag, %"},{"encode_lag_pct","Encoding lag, %"},{"network_drop_pct","Network dropped frames, %"},
  {"bitrate_kbps","Факт битрейта трансляции, кбит/с"},{"target_kbps","Целевой битрейт, кбит/с"},{"record_bitrate_kbps","Битрейт записи, кбит/с"},
  {"congestion_pct","Congestion, %"},{"reconnecting","Переподключение"},{"obs_cpu_pct","ЦП OBS, %"},{"system_cpu_pct","ЦП системы, %"},
  {"gpu_3d_pct","ГП 3D OBS, %"},{"system_gpu_pct","ГП системы, %"},{"gpu_encode_pct","ГП Encode OBS, %"},{"mic_peak_dbfs","Пик микрофона, dBFS"},{"mic_clip_active","Активный сигнал перегруза"},{"mic_clip_events","Перегрузы микрофона, накоплено"},{"mic_last_clip_ms","Последний перегруз, мс"},
  {"throttling","Троттлинг"},
  {"disk_active_pct","Диски _Total, активность %"},{"disk_read_mbps","Чтение дисков, МБ/с"},{"disk_write_mbps","Запись дисков, МБ/с"},{"disk_queue_depth","Текущая очередь дисков, запросы"},{"disk_latency_ms","Средняя задержка I/O, мс"},
  {"ram_load_pct","Физическая RAM системы, %"},{"ram_available_gib","Доступная RAM, ГБ"},{"ram_total_gib","Всего RAM, ГБ"},{"ram_commit_total_gib","Выделено commit, ГБ"},{"ram_commit_limit_gib","Лимит commit, ГБ"},{"ram_commit_pct","CommitTotal/CommitLimit, %"},{"ram_page_reads_per_sec","Page Reads/sec, запросов/с"},
  {"network_total_delta","Кадры сети за интервал"},{"network_drop_delta","Потери сети за интервал"},{"render_total_delta","Кадры рендера за интервал"},{"render_lag_delta","Пропуски рендера за интервал"},{"encode_total_delta","Кадры кодирования за интервал"},{"encode_lag_delta","Пропуски кодирования за интервал"}};
 return labels.value(key,key);
}
inline QString displayMetricValue(const QString &key,const QJsonValue &v){
 if(v.isDouble()&&memoryGiBKey(key))return displayValue(QJsonValue(humanMetricValue(key,v.toDouble())));
 return displayValue(v);
}
inline QString reportText(const QJsonObject &obj){
 QString out;QTextStream t(&out);
 const bool live=obj.value("live_monitoring").toBool();
 t<<"OBS Stability Doctor • by SHADNI\n"<<(live?QString::fromUtf8("МОНИТОРИНГ В РЕАЛЬНОМ ВРЕМЕНИ: "):QString::fromUtf8("ТЕСТОВЫЙ ОТЧЁТ: "))<<displayValue(obj["rating"])<<"\n";
 if(live)t<<QString::fromUtf8("Сводка и счетчики — с момента включения мониторинга; сырые наблюдения — за последние 120 секунд (до 180); рекомендации — последние 25 секунд. Мониторинг не запускает формальный тест.\n");
 t<<QString::fromUtf8("Номинальный интервал выборки, мс: ")<<displayValue(obj["settings"].toObject()["sample_interval_ms"])<<"\n";
 t<<displayValue(obj["started_utc"])<<" — "<<displayValue(obj["ended_utc"])<<"\n";
 t<<QString::fromUtf8("Длительность, мс: ")<<displayValue(obj["duration_ms"])<<"\n";
 t<<QString::fromUtf8("Наблюдений: ")<<displayValue(obj["total_observations"])<<"; "<<QString::fromUtf8("пропущено старых сырых: ")<<displayValue(obj["omitted_oldest_raw_samples"])<<"; "<<QString::fromUtf8("лимит сырых: ")<<displayValue(obj["raw_sample_limit"])<<"\n\n";
 auto map=[&](QString heading,const QJsonObject &o){t<<heading<<"\n";for(auto it=o.constBegin();it!=o.constEnd();++it)t<<it.key()<<": "<<displayValue(it.value())<<"\n";t<<"\n";};
 map(QString::fromUtf8("Среда"),obj["metadata"].toObject());map(QString::fromUtf8("Параметры"),obj["settings"].toObject());map(QString::fromUtf8("Покрытие выбранных групп"),obj["coverage"].toObject());
 t<<(live?QString::fromUtf8("Сводка с включения мониторинга (min / avg / max; валидно / н/д)\n"):QString::fromUtf8("Сводка метрик теста (min / avg / max; валидно / н/д)\n"));
 t<<QString::fromUtf8("Объёмы памяти здесь показаны в десятичных ГБ; в сыром JSON поля *_gib сохраняют двоичные GiB. Сеть системы показывает текущий приём и отправку в Мбит/с, а не скорость тарифа или битрейт OBS.\n");
 auto stats=obj["summary"].toObject();
 for(auto it=stats.constBegin();it!=stats.constEnd();++it){if(it.key()=="temperature_c")continue;auto row=it.value().toObject();t<<metricLabel(it.key())<<": "<<displayMetricValue(it.key(),row["min"])<<" / "<<displayMetricValue(it.key(),row["avg"])<<" / "<<displayMetricValue(it.key(),row["max"])<<" ; "<<displayValue(row["valid_count"])<<" / "<<displayValue(row["missing_count"])<<"\n";}
 t<<QString::fromUtf8("Кадры за сеанс: сумма наблюдаемых интервалов, без пропущенных при сбросе/отключении выборок. Всего (observed_total) включает известный общий счётчик; прошло/потеряно и процент используют только согласованные пары total/lost.\n");
 t<<"\n";map(live?QString::fromUtf8("Счетчики с включения мониторинга"):QString::fromUtf8("Итоговые счетчики теста"),obj["session_totals"].toObject());
 t<<(live?QString::fromUtf8("Текущие и недавние рекомендации (25 секунд)\n"):QString::fromUtf8("Найденные проблемы и действия\n"));
 for(auto item:obj["findings"].toArray()){
  auto f=item.toObject();t<<"["<<displayValue(f["severity"])<<"] "<<displayValue(f["category"])<<" ×"<<displayValue(f["occurrences"])<<"\n";
  t<<QString::fromUtf8("Что видно: ")<<displayValue(f["observed"])<<"\n"<<QString::fromUtf8("Возможная причина: ")<<displayValue(f["likely_cause"])<<"\n"<<QString::fromUtf8("Что проверить: ")<<displayValue(f["check"])<<"\n"<<QString::fromUtf8("Рекомендация: ")<<displayValue(f["recommendation"])<<"\n"<<QString::fromUtf8("Риск: ")<<displayValue(f["risk"])<<"\n";
  if(live)t<<QString::fromUtf8("Последнее наблюдение, мс с включения: ")<<displayValue(f["last_seen_elapsed_ms"])<<"\n";
  t<<"\n";
 }
 map(QString::fromUtf8("Недоступные метрики (последняя причина)"),obj["last_unavailable_reasons"].toObject());
 t<<displayValue(obj["risk_notice"])<<"\n\n"<<(live?QString::fromUtf8("Сырые наблюдения за последние 120 секунд, не более 180 (JSON):\n"):QString::fromUtf8("Сырые данные теста (по интервалам, JSON):\n"));
 for(auto v:obj["raw_samples"].toArray())t<<QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact))<<"\n";
 return out;
}
inline QString htmlEsc(const QString &s){return s.toHtmlEscaped();}
inline QString reportHtml(const QJsonObject &obj){
 // No script, external fonts, remote links, or embedded executable content.
 QString out="<!doctype html><html lang=\"ru\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>OBS Stability Doctor</title><style>body{background:#101820;color:#dce8f1;font:15px system-ui;margin:32px;max-width:1000px}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#182630;padding:22px;border-radius:12px;line-height:1.55}h1{color:#69ddc9}small{color:#98aabd}</style></head><body><h1>OBS Stability Doctor</h1><p>"+htmlEsc(displayValue(obj["rating"]))+"</p><pre>"+htmlEsc(reportText(obj))+"</pre><small>by SHADNI • local report</small></body></html>";
 return out;
}
inline bool saveReport(const QString &path,const QString &format,const Session &s,const QVector<Finding>& findings,QString &error){
 if(path.isEmpty()){error=QString::fromUtf8("Не выбран файл");return false;}
 const auto doc=reportJson(s,findings);
 QByteArray bytes;if(format=="json")bytes=QJsonDocument(doc).toJson(QJsonDocument::Indented);
 else if(format=="html")bytes=reportHtml(doc).toUtf8();
 else if(format=="txt")bytes=reportText(doc).toUtf8();
 else{error=QString::fromUtf8("Неизвестный формат экспорта");return false;}
 QSaveFile f(path);
 if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit()){error=f.errorString();return false;}
 error.clear();return true;
}
}

#pragma once
#include "model.h"
#include "font_helpers.h"
#include "overview_drag.h"
#include "card_drag.h"
#include "graph_curve.h"
#include "order_picker.h"
#include "incident_ui.h"
#include "expanded_card_window.h"
#include "expanded_metric_keys.h"
#include "selected_popout_snapshot.h"
#include "frame_ratio.h"
#include <memory>
#include <QtCore/QSet>
#include <QtCore/QHash>
#include <QtCore/QSignalBlocker>
#include <QtCore/QTimer>
#include <QtCore/QRegularExpression>
#include <QtGui/QColor>
#include <QtGui/QFontDatabase>
#include <QtGui/QFont>
#include <QtGui/QFontMetricsF>
#include <QtCore/QEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPaintEvent>
#include <QtGui/QResizeEvent>
#include <QtGui/QShowEvent>
#include <QtWidgets/QWidget>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QStyleOptionComboBox>
#include <QtWidgets/QStyleOptionButton>
#include <QtWidgets/QStyleOptionSpinBox>
#include <QtWidgets/QListView>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QToolTip>
#include <QtCore/QPointer>
#include <limits>
#include <QtWidgets/QApplication>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QSizePolicy>
#include <functional>
#include <array>
#include <cmath>

namespace doctor {
namespace ui_detail {
inline QString tr(const char *text){return QString::fromUtf8(text);}
inline QLabel *label(const QString &text={},bool wrap=false,QWidget *parent=nullptr){
 auto *l=new QLabel(text,parent);l->setTextFormat(Qt::PlainText);l->setWordWrap(wrap);
 l->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);if(wrap)l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);return l;
}
inline QString clockText(qint64 ms){
 const auto sec=std::max<qint64>(0,ms)/1000;
 return QString("%1:%2:%3").arg(sec/3600,2,10,QChar('0')).arg((sec/60)%60,2,10,QChar('0')).arg(sec%60,2,10,QChar('0'));
}
struct MetricSpec {const char *key,*name,*unit;int decimals;};
inline constexpr MetricSpec specs[]={
 {"fps","FPS OBS","",1},{"frame_ms_avg","Среднее время кадра","мс",2},{"frame_ms_max","Макс. время кадра","мс",2},
 {"fps_1low","FPS 1% low","",1},{"fps_01low","FPS 0,1% Low OBS","",1},{"display_frame_ms","Интервал кадров","мс",2},
 {"render_frame_ms_avg","Время рендера OBS","мс",2},{"render_total_delta","Кадры рендера / интервал","",0},{"render_lag_delta","Пропуски рендера / интервал","",0},{"render_lag_pct","Пропуски рендера","%",2},
 {"encode_total_delta","Кадры кодирования / интервал","",0},{"encode_lag_delta","Пропуски кодирования / интервал","",0},{"encode_lag_pct","Пропуски кодирования","%",2},
 {"network_total_delta","Кадры потока / интервал","",0},{"network_drop_delta","Потери сети / интервал","",0},{"network_drop_pct","Потери сети","%",2},{"system_net_down_mbps","Сетевые интерфейсы ПК: приём","Мбит/с",2},{"system_net_up_mbps","Сетевые интерфейсы ПК: отдача","Мбит/с",2},
 {"bitrate_kbps","Битрейт трансляции","кбит/с",0},{"target_kbps","Целевой битрейт","кбит/с",0},{"record_bitrate_kbps","Битрейт записи","кбит/с",0},
 {"congestion_pct","Перегрузка сети","%",1},{"reconnecting","Переподключение","",0},
 {"obs_cpu_pct","ЦП OBS","%",1},{"system_cpu_pct","ЦП системы","%",1},{"gpu_3d_pct","ГП 3D OBS","%",1},{"gpu_encode_pct","ГП Video Encode","%",1},{"system_gpu_pct","ГП системы (самый загруженный движок)","%",1},
 {"mic_peak_dbfs","Пик микрофона","dBFS",1},{"mic_clip_events","Перегрузы микрофона","",0},{"mic_clip_active","Сигнал перегруза","",0},{"mic_last_clip_ms","Последний перегруз","",0},
 {"disk_active_pct","Диск: активное время системы","%",1},{"disk_read_mbps","Диск: чтение","МБ/с",2},{"disk_write_mbps","Диск: запись","МБ/с",2},{"disk_queue_depth","Диск: средняя очередь","",2},{"disk_latency_ms","Диск: средняя задержка","мс",2},
 {"ram_load_pct","ОЗУ системы: занято","%",1},{"ram_available_gib","ОЗУ: доступно","ГБ",2},{"ram_total_gib","ОЗУ: всего","ГБ",2},{"ram_commit_total_gib","Зафиксированная память","ГБ",2},{"ram_commit_limit_gib","Лимит зафиксированной памяти","ГБ",2},{"ram_commit_pct","Зафиксированная память: доля лимита","%",1},{"ram_page_reads_per_sec","Чтения страниц памяти","/с",1},
 {"throttling","Ограничение частоты","",0},{"sample_interval_ms","Интервал выборки","мс",0},
 {"render_frames_observed","Рендер: всего кадров за наблюдение","",0},{"render_frames_passed","Рендер: прошло кадров за наблюдение","",0},{"render_frames_missed","Рендер: пропущено кадров за наблюдение","",0},{"render_lag_observed_pct","Рендер: пропуски за наблюдение","%",2},
 {"encode_frames_observed","Кодирование: всего кадров за наблюдение","",0},{"encode_frames_passed","Кодирование: прошло кадров за наблюдение","",0},{"encode_frames_skipped","Кодирование: пропущено кадров за наблюдение","",0},{"encode_lag_observed_pct","Кодирование: пропуски за наблюдение","%",2},
 {"network_frames_observed","Сеть: всего кадров за наблюдение","",0},{"network_frames_passed","Сеть: прошло кадров за наблюдение","",0},{"network_frames_dropped","Сеть: потеряно кадров за наблюдение","",0},{"network_drop_observed_pct","Сеть: потери за наблюдение","%",2}};
inline QString shortObservedFrameName(const QString &key){
 if(key=="render_frames_observed")return tr("Рендер: всего");
 if(key=="render_frames_passed")return tr("Рендер: прошло");
 if(key=="render_frames_missed")return tr("Рендер: пропущено");
 if(key=="render_lag_observed_pct")return tr("Рендер: % за сеанс");
 if(key=="encode_frames_observed")return tr("Кодер: всего");
 if(key=="encode_frames_passed")return tr("Кодер: прошло");
 if(key=="encode_frames_skipped")return tr("Кодер: пропущено");
 if(key=="encode_lag_observed_pct")return tr("Кодер: % за сеанс");
 if(key=="network_frames_observed")return tr("Сеть: всего");
 if(key=="network_frames_passed")return tr("Сеть: прошло");
 if(key=="network_frames_dropped")return tr("Сеть: потеряно");
 if(key=="network_drop_observed_pct")return tr("Сеть: % за сеанс");
 return {};
}
inline const MetricSpec *spec(const QString &key){
 for(const auto &s:specs){if(key==QLatin1String(s.key))return &s;}
 return nullptr;
}
inline QString metricName(const QString &key){auto *s=spec(key);return s?tr(s->name):key;}
inline QString missing(const Sample *sample,const QString &key){
 if(!sample)return tr("ещё нет выборок");
 const auto reason=sample->unavailable.value(key).toString().trimmed();
 if(reason.isEmpty())return tr("показатель недоступен");
 // Known generic sampler messages get a Russian explanation; unknown reasons
 // are preserved verbatim so missing data is never explained by guesswork.
 if(reason=="No active streaming output"||reason=="Streaming is not active")return tr("нет активной трансляции");
 if(reason=="No active recording output"||reason=="Recording is not active")return tr("нет активной записи");
 if(reason=="No active output")return tr("нет активного выхода");
 if(reason=="Insufficient samples"||reason=="Insufficient history")return tr("недостаточно выборок");
 if(reason=="Not supported")return tr("API не предоставляет показатель");
 return reason;
}
inline QString number(const Sample *sample,const QString &key){
 if(!sample)return tr("н/д");
 auto value=doctor::metric(*sample,key);if(!value)return tr("н/д");
 if(key=="reconnecting"||key=="throttling")return *value==0.?tr("нет"):tr("да");
 if(key=="mic_clip_active")return *value>=.5?tr("ПЕРЕГРУЗ"):tr("Норма");
 if(key=="mic_last_clip_ms")return clockText(qint64(*value));
 // Raw metrics and exported machine-readable keys remain GiB. Only
 // human-visible memory values use decimal gigabytes (10^9 bytes).
 const double shown=humanMetricValue(key,*value);
 if(!std::isfinite(shown))return tr("н/д");
 const auto *s=spec(key);return fmt(shown,s?s->decimals:1)+(s&&*s->unit?QStringLiteral(" ")+tr(s->unit):QString{});
}
// Compact cards reserve geometry from the *metric schema*, never a sample or
// a widget's existing min/max size. The full raw value remains in its tooltip.
inline QString compactValuePrototype(const QString &key){
 const auto *sp=spec(key);const QString unit=sp?tr(sp->unit):QString{};
 if(key=="mic_clip_active")return tr("Остановлено");
 if(key=="mic_last_clip_ms")return QStringLiteral("999:59:59");
 if(key=="reconnecting"||key=="throttling")return tr("нет");
 QString n;
 if(unit=="%")n=sp->decimals==2?QStringLiteral("100.00"):QStringLiteral("100.0");
 else if(unit=="dBFS")n=QStringLiteral("-160.0");
 else if(unit==tr("кбит/с"))n=QStringLiteral("9999999");
 else if(key.contains("frames_"))n=QStringLiteral("9999999999999999");
 else if(key.startsWith("fps"))n=QStringLiteral("999.9");
 else if(unit.isEmpty()&&sp&&sp->decimals==0)n=QStringLiteral("99999999");
 else n=sp&&sp->decimals==2?QStringLiteral("99999.99"):QStringLiteral("99999.9");
 return n+(unit.isEmpty()?QString{}:QStringLiteral(" ")+unit);
}
struct CompactTextFit{bool horizontal=false;int titleWidth=0,valueWidth=0,titleHeight=0,valueHeight=0,headerHeight=0;QString display;};
inline int compactTextWidth(const QFont &font,const QString &text){
 const QFontMetricsF fm(font);const auto ink=fm.boundingRect(text);return qCeil(std::max(fm.horizontalAdvance(text),ink.right())+std::max<qreal>(0.,-ink.left()))+10;
}
inline int compactIntrinsicHeight(const QFont &font,const QString &text,int width){
 // Deliberately independent of QLabel::heightForWidth: that API is clamped
 // by its previously assigned minimum height and caused +1 px per refresh.
 const QFontMetrics fm(font);return std::max(fm.height(),fm.boundingRect(QRect(0,0,std::max(1,width-8),10000),Qt::TextWordWrap|Qt::TextWrapAnywhere,text).height())+1;
}
inline CompactTextFit compactTextFit(const QFont &titleFont,const QFont &valueFont,const QString &title,const QString &key,const QString &raw,int room,int spacing=5){
 CompactTextFit f;room=std::max(1,room);const auto *sp=spec(key);const QString unit=sp?tr(sp->unit):QString{};const QString suffix=unit.isEmpty()?QString{}:QStringLiteral(" ")+unit;
 const auto prototype=compactValuePrototype(key);f.titleWidth=compactTextWidth(titleFont,title);f.valueWidth=std::max(compactTextWidth(valueFont,prototype),compactTextWidth(valueFont,tr("н/д")));
 // No content-dependent switching: a larger number, missing sample or
 // alert cannot alter the chosen orientation or number of reserved rows.
 f.horizontal=f.titleWidth+f.valueWidth+spacing+5<=room;
 f.titleHeight=f.horizontal?QFontMetrics(titleFont).height()+1:compactIntrinsicHeight(titleFont,title,room);
 const bool reserveUnitRow=!f.horizontal&&!unit.isEmpty()&&f.valueWidth>room;
 const int lineHeight=QFontMetrics(valueFont).height()+1;
 f.valueHeight=reserveUnitRow?2*lineHeight:lineHeight;
 if(f.horizontal)f.valueHeight=QFontMetrics(valueFont).height()+1;
 const int maxWidth=f.horizontal?f.valueWidth:room;
 const bool hasUnit=!suffix.isEmpty()&&raw.endsWith(suffix);QString numeric=hasUnit?raw.left(raw.size()-suffix.size()):raw;
 auto formatted=[&](const QString &n){return n+(hasUnit?(reserveUnitRow?QStringLiteral("\n")+unit:suffix):QString{});};
 auto fits=[&](const QString &n){const auto display=formatted(n);for(const auto &line:display.split(QChar('\n')))if(compactTextWidth(valueFont,line)>maxWidth)return false;return true;};
 if(!fits(numeric)){
  bool ok=false;const double d=numeric.toDouble(&ok);
  if(ok&&std::isfinite(d)){for(int precision=7;precision>=2;--precision){const auto candidate=QString::number(d,'g',precision);if(fits(candidate)){numeric=candidate;break;}}}
  if(!fits(numeric)){
   const int remaining=std::max(1,maxWidth-10-((hasUnit&&!reserveUnitRow)?QFontMetrics(valueFont).horizontalAdvance(suffix):0));
   numeric=QFontMetrics(valueFont).elidedText(numeric,Qt::ElideRight,remaining);
  }
 }
 f.display=formatted(numeric);f.headerHeight=f.horizontal?std::max(f.titleHeight,f.valueHeight):f.titleHeight+f.valueHeight+1;
 return f;
}
struct FrameRatioFit {QString text;int height=0;};
// Geometry uses a fixed representative schema, never data, so rate rows do
// not change height during monitoring. Full exact integers stay in tooltip.
inline FrameRatioFit frameRatioFit(const QFont& font,const FrameRatio& x,int room,const QLocale& locale=frameRatioRu()){
 FrameRatioFit f;if(x.stage==FrameRatioStage::None)return f;room=std::max(1,room-4);const QFontMetrics fm(font);
 QString prefix=frameRatioPrefix(x,locale);const auto unit=frameRatioEnglish(locale)?QStringLiteral(" frames"):QString::fromUtf8(" кадров");
 const auto shortUnit=frameRatioEnglish(locale)?QStringLiteral(" fr."):QString::fromUtf8(" кадр.");
 const auto prototype=prefix+QStringLiteral(" ")+frameRatioNumber(999,locale)+QStringLiteral(" / ")+frameRatioNumber(9999999,locale)+unit;
 const bool two=fm.horizontalAdvance(prototype)+4>room;
 f.height=(two?2:1)*(fm.lineSpacing()+3)+2;
 QString value=frameRatioValueText(x,locale);int available=two?room:std::max(1,room-fm.horizontalAdvance(prefix+QStringLiteral(" ")));
 auto fits=[&](const QString& v){return std::max(fm.horizontalAdvance(v),fm.boundingRect(v).right()+1)+2<=available;};
 if(x.available()&&!fits(value)){
  const auto pair=frameRatioNumber(*x.lost,locale)+QStringLiteral(" / ")+frameRatioNumber(x.total(),locale);
  // Preserve exact grouped integers first. Use a short unit or omit the
  // redundant unit only if the full line cannot fit. Never round ordinary
  // counts merely because a verbose caption is on the same line.
  if(!two&&x.key=="bitrate_kbps"){prefix=frameRatioEnglish(locale)?QStringLiteral("Session:"):QString::fromUtf8("За сеанс:");available=std::max(1,room-fm.horizontalAdvance(prefix+QStringLiteral(" ")));}
  if(fits(pair+unit))value=pair+unit;
  else if(fits(pair+shortUnit))value=pair+shortUnit;
  else if(fits(pair))value=pair;
  else{
   const auto abbreviated=[&](int digits){return QString::fromUtf8("≈ ")+locale.toString(double(*x.lost),'g',digits)+QStringLiteral(" / ")+locale.toString(double(x.total()),'g',digits)+unit;};
   for(int n=6;n>=2;--n){const auto candidate=abbreviated(n);if(fits(candidate)){value=candidate;break;}}
   if(!fits(value)){value=QString::fromUtf8("≈ ")+locale.toString(double(*x.lost),'g',2)+QStringLiteral(" / ")+locale.toString(double(x.total()),'g',2);if(!fits(value))value=fm.elidedText(value,Qt::ElideRight,std::max(1,available-3));}
  }
 }
 const QString fitPrefix=two?fm.elidedText(prefix,Qt::ElideRight,std::max(1,room-3)):prefix;
 f.text=fitPrefix+(two?QStringLiteral("\n"):QStringLiteral(" "))+value;return f;
}
// Compact ratio geometry is based on a typical grouped session count, not
// a pathological safe-integer maximum or the current sample. Keep the exact
// pair first; shorten context/unit only as needed. The tooltip always carries
// the full stage, session scope, exact counts and successful frames.
inline FrameRatioFit compactFrameRatioFit(const QFont& font,const FrameRatio& x,int room,const QLocale& locale=frameRatioRu()){
 FrameRatioFit f;if(x.stage==FrameRatioStage::None)return f;room=std::max(1,room-4);const QFontMetrics fm(font);
 const bool en=frameRatioEnglish(locale);const auto fullPrefix=frameRatioPrefix(x,locale),shortPrefix=en?QStringLiteral("Session:"):tr("Сеанс:");
 const auto unit=en?QStringLiteral(" frames"):tr(" кадров"),shortUnit=en?QStringLiteral(" fr."):tr(" кадр.");
 const auto sample=frameRatioNumber(999,locale)+QStringLiteral(" / ")+frameRatioNumber(999999,locale);
 auto fits=[&](const QString& v){return std::max(fm.horizontalAdvance(v),fm.boundingRect(v).right()+1)+2<=room;};
 const bool two=!fits(shortPrefix+QStringLiteral(" ")+sample);f.height=(two?2:1)*(fm.lineSpacing()+1)+2;
 auto choose=[&](const QStringList& variants){for(const auto &candidate:variants)if(fits(candidate))return candidate;return QString{};};
 const QString missing=x.available()?QString{}:(en?QStringLiteral("N/A"):tr("н/д"));
 QString pair=x.available()?frameRatioNumber(*x.lost,locale)+QStringLiteral(" / ")+frameRatioNumber(x.total(),locale):missing;
 if(!two){
  f.text=choose(x.available()?QStringList{fullPrefix+QStringLiteral(" ")+pair+unit,shortPrefix+QStringLiteral(" ")+pair+unit,shortPrefix+QStringLiteral(" ")+pair+shortUnit,shortPrefix+QStringLiteral(" ")+pair,pair+unit,pair+shortUnit,pair}:QStringList{fullPrefix+QStringLiteral(" ")+pair,shortPrefix+QStringLiteral(" ")+pair,pair});
 }else{
  const auto prefix=choose({fullPrefix,shortPrefix});const QString first=prefix.isEmpty()?fm.elidedText(shortPrefix,Qt::ElideRight,std::max(1,room-2)):prefix;
  QString v=choose(x.available()?QStringList{pair+unit,pair+shortUnit,pair}:QStringList{pair});
  if(!v.isEmpty())f.text=first+QStringLiteral("\n")+v;
 }
 if(f.text.isEmpty()&&x.available()){
  for(int n=6;n>=2&&f.text.isEmpty();--n){const auto abbreviated=QString::fromUtf8("≈ ")+locale.toString(double(*x.lost),'g',n)+QStringLiteral(" / ")+locale.toString(double(x.total()),'g',n);
   if(two){const auto v=choose({abbreviated+unit,abbreviated+shortUnit,abbreviated});if(!v.isEmpty())f.text=fm.elidedText(shortPrefix,Qt::ElideRight,std::max(1,room-2))+QStringLiteral("\n")+v;}
   else f.text=choose({shortPrefix+QStringLiteral(" ")+abbreviated+shortUnit,shortPrefix+QStringLiteral(" ")+abbreviated,abbreviated+shortUnit,abbreviated});
  }
 }
 if(f.text.isEmpty()){
  const auto fallback=x.available()?QString::fromUtf8("≈ ")+locale.toString(double(*x.lost),'g',2)+QStringLiteral(" / ")+locale.toString(double(x.total()),'g',2):missing;
  f.text=(two?fm.elidedText(shortPrefix,Qt::ElideRight,std::max(1,room-2))+QStringLiteral("\n"):QString{})+fm.elidedText(fallback,Qt::ElideRight,std::max(1,room-2));
 }
 return f;
}
inline QString fullMetric(const Sample *sample,const QString &key){
 const auto n=number(sample,key);
 const auto value=sample?doctor::metric(*sample,key):std::optional<double>{};
 QString result=value?n:n+QStringLiteral(" — ")+missing(sample,key);
 if(key=="system_net_down_mbps"||key=="system_net_up_mbps"){
  if(value)result+=QStringLiteral(" ≈ ")+fmt(*value/8.,2)+tr(" МБ/с");
  result+=tr(" · текущий трафик физического интерфейса маршрута по умолчанию, либо сумма активных физических интерфейсов ПК (включает локальный трафик и VPN на физическом канале), не тест скорости интернета.");
 }
 if(!shortObservedFrameName(key).isEmpty()){
  result+=tr(" · накоплено за текущий сеанс наблюдения по валидным интервалам OBS; не с момента запуска OBS. При недоступном счётчике текущего интервала — н/д, а не 0.");
  if(key=="network_frames_observed")result+=tr(" Общее число может быть доступно даже без счётчика потерь сети.");
 }
 if(key=="fps_01low")result+=tr(" · по интервалам видеотиков OBS, минимум 1000 валидных интервалов; не FPS игры.");
 if(key.startsWith("mic_"))result+=tr(" · цифровой входной пик источника OBS; порог ≥−0,1 dBFS, красный сигнал 4 с. Не доказывает аналоговый перегруз до OBS. События — накопленный счётчик замера.");
 return result;
}
inline QString severityText(Severity severity){
 switch(severity){case Severity::Critical:return tr("КРИТИЧНО");case Severity::Warning:return tr("ПРЕДУПРЕЖДЕНИЕ");default:return tr("СВЕДЕНИЕ");}
}
inline QColor severityColor(Severity severity){
 switch(severity){case Severity::Critical:return QColor("#FF93A4");case Severity::Warning:return QColor("#FFD087");default:return QColor("#A6C8EE");}
}
struct ThemeColors{
 const char *bg,*card,*stroke,*ink,*muted,*title,*accent,*accentInk,*button,*hover,*disabled,*disabledInk,*selected,*grid,*warning,*critical,*info,*stopBg,*stopInk,*stopStroke;
 std::array<const char*,9> metric;
};
inline ThemeColors themeColors(const QString &name){
 if(name=="graphite")return {"#181A1D","#25282D","#454A50","#E7EBEF","#D1D8E0","#F6F7F9","#C8D6DF","#20252A","#33383F","#414852","#292D32","#A1ADB8","#39444B","#3D444B","#FFD18B","#FF98A7","#A9C8E8","#53313C","#FFD5DE","#A8677A",{"#BEE1D7","#9ACFE7","#FFD18B","#B9CEF0","#D5BAEA","#B5D9A5","#E9ADA0","#BCD9F7","#A5D7E9"}};
 if(name=="light")return {"#F1F4F7","#FFFFFF","#BAC8D1","#20303D","#3D515F","#172A36","#08675D","#FFFFFF","#E2EBEF","#CCDDE4","#E5EAED","#536775","#CCE9E3","#D7E1E7","#936017","#B02A47","#284F81","#F7DFE3","#A72A45","#D58C9A",{"#08675D","#096388","#825013","#284F81","#65428B","#32673D","#913849","#365C91","#075985"}};
 if(name=="blue")return {"#0C1830","#142A49","#345682","#DDEBFF","#C4D8EC","#F0F6FF","#78B7FF","#0D233E","#24446C","#315789","#1B304C","#A6BBD2","#214E83","#2E4C73","#F6C985","#FF96AD","#AAD2FF","#55334C","#FFD7E1","#AA647D",{"#7CB9FF","#72D4F5","#F6C985","#93C5FA","#C2A8FF","#7CDEC5","#FFB3A1","#C7D9F9","#8FE4EF"}};
 if(name=="amber")return {"#1D180F","#2E2619","#5A4830","#F3E9D8","#E3D0B3","#FFF1D8","#F2BA65","#30220B","#493920","#5B492D","#322A20","#B9A88A","#594321","#493C2A","#FFD88C","#FF9C90","#D6C4A0","#5C3428","#FFD2C4","#AC7260",{"#F6C879","#E6A878","#FFE0A0","#B8CFE2","#D1B7E2","#A9D49E","#F7AD99","#B2E0E2","#E6D0A8"}};
 if(name=="violet")return {"#191226","#2B203D","#594476","#F0E7FF","#DDCCF0","#F9F1FF","#CEA3FF","#25183A","#403254","#514067","#30273D","#B9A8CD","#543D73","#473759","#FFD28B","#FF9DB9","#BFAEFF","#5B304C","#FFD7E9","#A66A96",{"#D6B0FF","#A6D4FF","#FFD28B","#B6B9FF","#E0A9ED","#A7E0C1","#F8B2A7","#BEDDF1","#94E1E3"}};
 if(name=="emerald")return {"#10231D","#19332B","#365D4F","#F4F3E9","#D1E4D6","#FFFDF0","#79E5A7","#0D2A1D","#29483B","#365C4B","#233B31","#A8C6B3","#305A43","#365246","#FFD38E","#FF9AA4","#B6D7EF","#552B37","#FFDBE0","#AB6574",{"#79E5A7","#8ED7EE","#FFD38E","#A6C3FF","#DCC0FA","#B9E39B","#FFB9A1","#B1D7DA","#A7E4D0"}};
 if(name=="festive")return {"#0B211A","#163329","#5A6750","#FFF1D6","#E1D8BF","#FFF8E8","#FFD68C","#39260E","#344A3D","#405A47","#223B2F","#A9C0AE","#613345","#405447","#FFD38E","#FF9DB1","#BBDCF1","#512833","#FFDCE4","#A36C78",{"#FFD68C","#A6DDE8","#FFE0A6","#B6CBFF","#E7BDEA","#BFE7A9","#FFA6B0","#D2E8DA","#A9E3C9"}};
 if(name=="obsidian")return {"#190F13","#291C22","#62414B","#F5E9EC","#D8C0C6","#FFF3F5","#FFADAD","#301317","#3D292F","#53343E","#33242A","#B8A0A8","#613B47","#4A3039","#FFD395","#FF9DAB","#A6D4E7","#532A33","#FFE0E4","#AD6877",{"#FFADAD","#9AD9E9","#FFD395","#B8C6FF","#D6B8EC","#B5D9A5","#F4AFA0","#DCC5CF","#A7DBD0"}};
 if(name=="arctic")return {"#E9F3F8","#F9FCFF","#96B8CC","#132E40","#3C5667","#102E44","#125777","#FFFFFF","#DDEAF2","#C9DEE9","#E1E9EF","#536777","#BFDCEB","#C3D7E4","#805000","#9F2044","#22567A","#F5DCE6","#8F2141","#C7869C",{"#125777","#146A73","#84520C","#315B91","#684987","#326841","#902E43","#3F548C","#0F6667"}};
 return {"#0D1723","#152536","#2B4355","#DDEBF4","#C9D9E5","#F1F8FB","#65E2C8","#09262A","#203548","#294457","#192837","#A4B8C6","#245647","#243C4E","#FFD087","#FF93A4","#A6C8EE","#55303C","#FFD2D9","#A45F75",{"#65E2C8","#70CFF4","#FFD087","#83B9F5","#C4A5F7","#A3E5A7","#FFAB99","#9EDCEB","#8DDFCF"}};
}
inline QColor themeSeverity(const ThemeColors &p,Severity s){
 return QColor(s==Severity::Critical?p.critical:s==Severity::Warning?p.warning:p.info);
}

// OBS can supply application-wide dark styles while Doctor uses Light.
// Top-level popup containers and their item views need a fully resolved local
// palette, not merely an inherited Window brush from their dock parent.
inline QPalette controlPalette(QPalette p,const ThemeColors &c,bool popup=false){
 for(auto g:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}){
  const QColor ink(g==QPalette::Disabled?c.disabledInk:c.ink);
  p.setColor(g,QPalette::Window,QColor(c.bg));p.setColor(g,QPalette::Base,QColor(popup?c.card:c.button));
  p.setColor(g,QPalette::AlternateBase,QColor(c.card));p.setColor(g,QPalette::Button,QColor(g==QPalette::Disabled?c.disabled:c.button));
  for(auto role:{QPalette::Text,QPalette::WindowText,QPalette::ButtonText,QPalette::PlaceholderText})p.setColor(g,role,ink);
  p.setColor(g,QPalette::Highlight,QColor(c.selected));p.setColor(g,QPalette::HighlightedText,QColor(c.ink));
  p.setColor(g,QPalette::ToolTipBase,QColor(c.card));p.setColor(g,QPalette::ToolTipText,QColor(c.ink));
 }
 return p;
}
// Measure actual themed text including bearings, padding and a focus-border guard.
inline int controlInkWidth(const QFont &font,const QString &text,bool bold=false){
 QFont f=font;if(bold)f.setBold(true);QFontMetricsF fm(f);const QRectF ink=fm.boundingRect(text);
 return qCeil(std::max(fm.horizontalAdvance(text),ink.right())-std::min<qreal>(0.,ink.left()));
}
inline int pushWidth(QPushButton *b,const QString &text){
 b->ensurePolished();QStyleOptionButton opt;opt.initFrom(b);opt.text=text;
 const int ink=controlInkWidth(b->font(),text,true);
 return std::max(ink+22,b->style()->sizeFromContents(QStyle::CT_PushButton,&opt,QSize(ink,b->fontMetrics().height()),b).width()+4);
}
inline int comboWidth(QComboBox *b){
 b->ensurePolished();int ink=0;for(int n=0;n<b->count();++n)ink=std::max(ink,controlInkWidth(b->font(),b->itemText(n)));
 // Styled combo reserves 25px right for the arrow, 8px left, plus focus border.
 return ink+60;
}
class WrapSectionButton final:public QToolButton{
 public:
 explicit WrapSectionButton(QWidget *parent=nullptr):QToolButton(parent){}
 int textRoom(int total)const{return std::max(1,total-34);}
 bool hasHeightForWidth()const override{return true;}
 int heightForWidth(int w)const override{
  const auto fm=fontMetrics();const int h=fm.boundingRect(QRect(0,0,textRoom(w),10000),Qt::TextWordWrap,text()).height();
  return std::max(QToolButton::sizeHint().height(),h+12);
 }
 protected:
 void paintEvent(QPaintEvent *event)override{
  if(controlInkWidth(font(),text())<=textRoom(width())){QToolButton::paintEvent(event);return;}
  QStyleOptionToolButton opt;initStyleOption(&opt);opt.text.clear();opt.arrowType=Qt::NoArrow;opt.features &= ~QStyleOptionToolButton::Arrow;opt.icon=QIcon();
  QPainter p(this);style()->drawComplexControl(QStyle::CC_ToolButton,&opt,&p,this);
  p.setRenderHint(QPainter::Antialiasing,true);p.setFont(font());
  const QColor ink=palette().color(isEnabled()?QPalette::Active:QPalette::Disabled,QPalette::ButtonText);
  p.setPen(QPen(ink,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));const QPointF c(13.,height()/2.);QPainterPath a;
  if(arrowType()==Qt::DownArrow){a.moveTo(c+QPointF(-3,-2));a.lineTo(c+QPointF(0,2));a.lineTo(c+QPointF(3,-2));}else{a.moveTo(c+QPointF(-2,-3));a.lineTo(c+QPointF(2,0));a.lineTo(c+QPointF(-2,3));}p.drawPath(a);
  p.setPen(ink);p.drawText(rect().adjusted(24,5,-10,-5),Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWordWrap,text());
 }
};
class ThemeCombo final:public QComboBox {
 QColor arrowInk_{"#DDEBF4"},arrowDisabled_{"#A4B8C6"};
 public:
 explicit ThemeCombo(QWidget *p=nullptr):QComboBox(p){}
 void setTheme(const ThemeColors &c,const QFont &f){
  arrowInk_=QColor(c.ink);arrowDisabled_=QColor(c.disabledInk);
  setPalette(controlPalette(palette(),c));setFont(f);
  // Local selectors outrank host/application popup rules even when the popup
  // is a separate Qt window. Explicit item colors cover normal and selected.
  auto *v=view();const auto vp=controlPalette(v->palette(),c,true);
  v->setPalette(vp);v->viewport()->setPalette(vp);v->setFont(f);v->viewport()->setFont(f);
  v->setStyleSheet(QStringLiteral("QWidget,QAbstractItemView,QListView{")+doctorFontCss(f)+QStringLiteral("}")+QString::fromLatin1(
   "QAbstractItemView,QListView{background:%1;color:%2;border:1px solid %3;selection-background-color:%4;selection-color:%2;outline:0;}"
   "QAbstractItemView::item,QListView::item{background:%1;color:%2;padding:3px 4px;}"
   "QAbstractItemView::item:hover,QListView::item:hover{background:%5;color:%2;}"
   "QAbstractItemView::item:selected,QListView::item:selected,QAbstractItemView::item:selected:hover,QListView::item:selected:hover{background:%4;color:%2;}"
   "QAbstractItemView::item:disabled,QListView::item:disabled{background:%6;color:%7;}"
   "QScrollBar:vertical{background:%1;width:10px;}QScrollBar::handle:vertical{background:%3;min-height:20px;}"
   "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}"
   ).arg(c.card,c.ink,c.stroke,c.selected,c.hover,c.disabled,c.disabledInk));
  v->viewport()->setAutoFillBackground(true);
  setStyleSheet(QStringLiteral("QComboBox{")+doctorFontCss(f)+QStringLiteral("}")+QString::fromLatin1(
   "QComboBox{background:%1;color:%2;border:1px solid %3;border-radius:5px;padding:5px 25px 5px 8px;}"
   "QComboBox:hover{background:%4;color:%2;}QComboBox:focus{border:2px solid %5;}"
   "QComboBox:disabled{background:%6;color:%7;border-color:%3;}"
   "QComboBox::drop-down{border:none;subcontrol-origin:padding;subcontrol-position:top right;width:22px;}"
   "QComboBox::down-arrow{image:none;width:0;height:0;}"
   ).arg(c.button,c.ink,c.stroke,c.hover,c.accent,c.disabled,c.disabledInk));
  update();
 }
 protected:
 void paintEvent(QPaintEvent *e)override{
  QComboBox::paintEvent(e);
  QStyleOptionComboBox opt;initStyleOption(&opt);
  const QRect r=style()->subControlRect(QStyle::CC_ComboBox,&opt,QStyle::SC_ComboBoxArrow,this);
  if(r.isEmpty())return;
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing,true);
  QPen pen(isEnabled()?arrowInk_:arrowDisabled_,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);p.setBrush(Qt::NoBrush);
  const QPointF m=r.center();QPainterPath path;path.moveTo(m+QPointF(-4,-2));path.lineTo(m+QPointF(0,2));path.lineTo(m+QPointF(4,-2));p.drawPath(path);
 }
 public:
 void showPopup()override{
  // QComboBox creates this private popup window lazily. Set the palette on
  // the actual container too, but never on any unrelated top-level window.
  auto *v=view();if(auto *popup=v->window();popup&&popup!=window()&&popup->windowType()==Qt::Popup)popup->setPalette(v->palette());
  QComboBox::showPopup();
 }
};

class ThemeSpin final:public QSpinBox {
 QColor ink_{"#DDEBF4"},disabled_{"#A4B8C6"};
 public:
 explicit ThemeSpin(QWidget *p=nullptr):QSpinBox(p){}
 void setTheme(const ThemeColors &c,const QFont &f){
  setFont(f);
  ink_=QColor(c.ink);disabled_=QColor(c.disabledInk);setPalette(controlPalette(palette(),c));
  setStyleSheet(QStringLiteral("QSpinBox,QLineEdit{")+doctorFontCss(f)+QStringLiteral("}")+QString::fromLatin1(
   "QSpinBox{background:%1;color:%2;border:1px solid %3;border-radius:5px;padding:5px 25px 5px 8px;}"
   "QSpinBox:focus,QDoubleSpinBox:focus{border:2px solid %4;}QSpinBox:disabled{background:%5;color:%6;}"
   "QSpinBox::up-button,QSpinBox::down-button{border:none;subcontrol-origin:padding;width:22px;}"
   "QSpinBox::up-button{subcontrol-position:top right;}QSpinBox::down-button{subcontrol-position:bottom right;}"
   "QSpinBox::up-arrow,QSpinBox::down-arrow{image:none;width:0;height:0;}"
   ).arg(c.button,c.ink,c.stroke,c.accent,c.disabled,c.disabledInk));
  update();
 }
 protected:
 void paintEvent(QPaintEvent *e)override{
  QSpinBox::paintEvent(e);QStyleOptionSpinBox opt;initStyleOption(&opt);
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing,true);
  for(bool up:{true,false}){
   const auto r=style()->subControlRect(QStyle::CC_SpinBox,&opt,up?QStyle::SC_SpinBoxUp:QStyle::SC_SpinBoxDown,this);if(r.isEmpty())continue;
   const bool active=isEnabled()&&(up?value()<maximum():value()>minimum());
   p.setPen(QPen(active?ink_:disabled_,1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
   const QPointF m=r.center();QPainterPath path;const qreal dy=up?2.:-2.;
   path.moveTo(m+QPointF(-3,dy));path.lineTo(m+QPointF(0,-dy));path.lineTo(m+QPointF(3,dy));p.drawPath(path);
  }
 }
};

// Text and color both indicate severity/availability; color is never the
// sole signal. Missing points split a path rather than silently becoming zero.
// Cohort geometry is measured independently of the widgets' fixed bounds.
// A selected set reserves the largest intrinsic header/ratio/plot, not the
// previous actual height, so resizing or live data cannot compound padding.
struct CompactCohortHeights {int header=0,ratio=0,plot=0;bool operator==(const CompactCohortHeights&)const=default;void include(const CompactCohortHeights& v){header=std::max(header,v.header);ratio=std::max(ratio,v.ratio);plot=std::max(plot,v.plot);}};
class SparkGraph final:public QWidget {
 struct Point {qint64 ms;double value;bool valid;};
 QVector<Point> points_;
 QColor color_,grid_{"#243C4E"},muted_{"#93AABD"};
 QString key_;bool compact_=true,hasData_=false;int cohortPlotHeight_=0,compactPlotBase_=28;
 std::optional<qint64> inspectMs_;bool inspectLocked_=false;
 QRectF plotRect()const{return QRectF(rect()).adjusted(3,3,-3,-3);}
 double fraction(int i)const{
  const double duration=points_.isEmpty()?0.:double(points_.last().ms)-double(points_.first().ms);
  return duration>0.?qBound(0.,(double(points_[i].ms)-double(points_.first().ms))/duration,1.):(points_.size()>1?double(i)/(points_.size()-1):.5);
 }
 int nearestTime(qint64 ms)const{
  int result=-1;long double best=std::numeric_limits<long double>::max();for(int i=0;i<points_.size();++i){const auto d=std::abs(static_cast<long double>(points_[i].ms)-static_cast<long double>(ms));if(d<best){best=d;result=i;}}return result;
 }
 int nearestX(qreal x)const{
  if(points_.isEmpty()||plotRect().width()<=0)return -1;
  const auto r=plotRect();const double t=qBound(0.,double((x-r.left())/r.width()),1.);int result=0;double best=2.;
  for(int i=0;i<points_.size();++i){const double d=std::abs(fraction(i)-t);if(d<best){best=d;result=i;}}return result;
 }
 void paintInspection(QPainter &p,const QRectF &r,double divisor=1.,double lo=0.,double span=0.,bool hasValid=false){
  if(!inspectMs_)return;
  const int index=nearestTime(*inspectMs_);if(index<0||points_[index].ms!=*inspectMs_)return;
  const auto &point=points_[index];const double x=r.left()+fraction(index)*r.width();
  p.save();p.setClipRect(r.adjusted(-1,-1,1,1));QColor accent=color_;if(!accent.isValid())accent=palette().color(QPalette::Highlight);
  p.setPen(QPen(accent,1.3,inspectLocked_?Qt::SolidLine:Qt::DashLine));p.drawLine(QPointF(x,r.top()),QPointF(x,r.bottom()));
  if(hasValid&&point.valid){const double ty=span>1e-12?qBound(0.,(point.value/divisor-lo)/span,1.):.5;const QPointF pos(x,r.bottom()-2.-ty*(r.height()-4.));p.setPen(QPen(accent,1.5));p.setBrush(palette().color(QPalette::Window));p.drawEllipse(pos,3.,3.);}p.restore();
 }
 void adjustHeight(){
  if(compact_){const int h=std::max(compactIntrinsicPlotHeight(),cohortPlotHeight_);if(minimumHeight()!=h||maximumHeight()!=h)setFixedHeight(h);return;}
  int low=36,high=42;
  if(!hasData_){const QFontMetricsF fm(font());const int labelHeight=qCeil(std::max(fm.height(),fm.boundingRect(tr("Нет данных")).height()))+8;low=std::max(low,labelHeight);high=std::max(high,low);}
  if(minimumHeight()!=low)setMinimumHeight(low);
  if(maximumHeight()!=high)setMaximumHeight(high);
 }
 public:
 std::function<void(SparkGraph*,qint64,QPoint,bool)> onInspect;
 std::function<void(SparkGraph*)> onInspectorLeave,onInspectorClear;
 explicit SparkGraph(QColor color,QWidget *parent=nullptr):QWidget(parent),color_(color){
  setMouseTracking(true);setFocusPolicy(Qt::StrongFocus);setCursor(Qt::CrossCursor);
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);adjustHeight();
  setObjectName("doctorSparkGraph");setToolTip(tr("Последние 120 секунд (до 180 выборок). Сглаживание только визуальное; значения и время — реальные выборки. Наведите на точку, кликните для фиксации, Esc — снять фиксацию."));
 }
 int compactIntrinsicPlotHeight()const{const QFontMetricsF fm(font());return std::max(compactPlotBase_,qCeil(std::max(fm.height(),fm.boundingRect(tr("Нет данных")).height()))+8);}
 void setCompactPlotBase(int height){height=std::clamp(height,18,52);if(compactPlotBase_==height)return;compactPlotBase_=height;if(compact_)adjustHeight();}
 int compactPlotBase()const{return compactPlotBase_;}
 void setCompactCohortPlotHeight(int height){height=std::max(0,height);if(cohortPlotHeight_==height)return;cohortPlotHeight_=height;if(compact_)adjustHeight();}
 void setCompact(bool compact){compact_=compact;if(!compact_)cohortPlotHeight_=0;adjustHeight();}
 bool hasValidData()const{return hasData_;}
 struct EmptyLabelLayout{QString text;QFont font;QRectF safeRect,inkRect;QPointF baseline;};
 EmptyLabelLayout emptyLabelLayout()const{
  EmptyLabelLayout result;result.text=tr("Нет данных");result.font=font();result.safeRect=QRectF(rect()).adjusted(5,4,-5,-4);
  if(result.safeRect.width()<=0.||result.safeRect.height()<=0.){result.text.clear();return result;}
  auto fits=[&](){const QFontMetricsF fm(result.font);const auto ink=fm.boundingRect(result.text);return ink.width()<=result.safeRect.width()&&ink.height()<=result.safeRect.height()&&fm.horizontalAdvance(result.text)<=result.safeRect.width();};
  if(!fits())result.text=tr("н/д");
  const auto currentPt=result.font.pointSizeF()>0.?result.font.pointSizeF():10.;
  for(double pt=currentPt;!fits()&&pt>9.;){pt-=.5;result.font.setPointSizeF(pt);}
  if(!fits()){result.text.clear();return result;}
  const QFontMetricsF fm(result.font);const auto glyph=fm.boundingRect(result.text);
  result.baseline=result.safeRect.center()-glyph.center();result.inkRect=glyph.translated(result.baseline);
  return result;
 }
 void setPaletteColors(QColor line,QColor grid,QColor muted){color_=line;grid_=grid;muted_=muted;if(isVisible())update();}
 void setSeries(const QVector<Sample> &samples,const QString &key){
  key_=key;setAccessibleName(tr("График: ")+metricName(key));
  points_.clear();int start=std::max(0,int(samples.size())-liveRawLimit);while(start<int(samples.size())&&samples.last().elapsedMs-samples[start].elapsedMs>=historyWindowMs)++start;points_.reserve(int(samples.size())-start);
  bool has=false;for(int i=start;i<samples.size();++i){const auto &s=samples[i];auto v=doctor::metric(s,key);points_.append({s.elapsedMs,v.value_or(0.),v.has_value()});has|=v.has_value();}
  if(has!=hasData_){hasData_=has;adjustHeight();}
  // QWidget does not paint when its parent Dock is hidden. DoctorDock also
  // avoids updating graph contents until it becomes visible.
  update();
 }
 struct VisualTrace{QPainterPath path;QVector<QPointF> isolated;QPointF latest;bool hasLatest=false;double divisor=1.,lo=0.,span=0.;};
 VisualTrace visualTrace()const{
  VisualTrace result;const auto r=plotRect();if(r.width()<4||r.height()<4)return result;
  int valid=0;double lo=0.,hi=0.;for(const auto &pt:points_)if(pt.valid){if(!valid)lo=hi=pt.value;else{lo=std::min(lo,pt.value);hi=std::max(hi,pt.value);}++valid;}if(!valid)return result;
  result.divisor=std::max({1.,std::abs(lo),std::abs(hi)});lo/=result.divisor;hi/=result.divisor;result.lo=lo;result.span=hi-lo;
  QVector<QPointF> run;run.reserve(points_.size());qint64 previous=0;
  const auto flush=[&]{if(run.size()==1)result.isolated.append(run.first());else if(run.size()>1)result.path.addPath(smoothGraphPath(run));run.clear();};
  for(int i=0;i<points_.size();++i){const auto &pt=points_[i];if(!pt.valid){flush();continue;}const double tx=fraction(i);const double ty=result.span>1e-12?qBound(0.,(pt.value/result.divisor-lo)/result.span,1.):.5;const QPointF pos(r.left()+tx*r.width(),r.bottom()-2.-ty*(r.height()-4.));
   if(!run.isEmpty()&&(pt.ms<=previous||static_cast<long double>(pt.ms)-static_cast<long double>(previous)>3500.L||pos.x()<=run.last().x()))flush();run.append(pos);previous=pt.ms;result.latest=pos;result.hasLatest=true;
  }flush();return result;
 }
 int count()const{return points_.size();}
 QString metricKey()const{return key_;}
 std::optional<qint64> nearestSampleAt(qreal x)const{const int i=nearestX(x);return i<0?std::nullopt:std::optional<qint64>(points_[i].ms);}
 std::optional<qint64> inspectionTime()const{return inspectMs_;}
 void setInspection(std::optional<qint64> ms,bool locked){if(inspectMs_==ms&&inspectLocked_==locked)return;inspectMs_=ms;inspectLocked_=locked;update();}
 protected:
 void mouseMoveEvent(QMouseEvent *e)override{const int i=nearestX(e->position().x());if(i>=0&&onInspect)onInspect(this,points_[i].ms,e->globalPosition().toPoint(),false);e->accept();}
 void mousePressEvent(QMouseEvent *e)override{if(e->button()==Qt::LeftButton){setFocus(Qt::MouseFocusReason);const int i=nearestX(e->position().x());if(i>=0&&onInspect)onInspect(this,points_[i].ms,e->globalPosition().toPoint(),true);e->accept();return;}QWidget::mousePressEvent(e);}
 void leaveEvent(QEvent *e)override{if(onInspectorLeave)onInspectorLeave(this);QWidget::leaveEvent(e);}
 void keyPressEvent(QKeyEvent *e)override{if(e->key()==Qt::Key_Escape){if(onInspectorClear)onInspectorClear(this);e->accept();return;}if(inspectMs_&&(e->key()==Qt::Key_Left||e->key()==Qt::Key_Right)){int i=nearestTime(*inspectMs_);if(i>=0){i=std::clamp(i+(e->key()==Qt::Key_Left?-1:1),0,int(points_.size())-1);if(onInspect)onInspect(this,points_[i].ms,mapToGlobal(rect().center()),true);}e->accept();return;}QWidget::keyPressEvent(e);}

 void changeEvent(QEvent *event)override{QWidget::changeEvent(event);if(event->type()==QEvent::FontChange)adjustHeight();}
 void paintEvent(QPaintEvent *)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing,true);
  const QRectF r=plotRect();
  if(r.width()<4||r.height()<4)return;
  const auto trace=visualTrace();
  if(!trace.hasLatest){
   // No baseline or grid behind the empty caption. Empty values remain
   // unavailable; smoothing is visual only, never a measured value.
   const auto empty=emptyLabelLayout();if(!empty.text.isEmpty()){p.setFont(empty.font);p.setPen(muted_);p.setClipRect(empty.safeRect);p.drawText(empty.baseline,empty.text);}paintInspection(p,r);return;
  }
  p.setPen(QPen(grid_,1));p.drawLine(r.bottomLeft(),r.bottomRight());p.drawLine(QPointF(r.left(),r.center().y()),QPointF(r.right(),r.center().y()));
  p.setClipRect(r.adjusted(-1,-1,1,1));p.setPen(QPen(color_,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawPath(trace.path);
  p.setPen(Qt::NoPen);p.setBrush(color_);for(const auto &pos:trace.isolated)p.drawEllipse(pos,1.8,1.8);p.drawEllipse(trace.latest,2.4,2.4);
  paintInspection(p,r,trace.divisor,trace.lo,trace.span,true);
 }
};
class MetricCard final:public QFrame {
 QLabel *title_,*value_,*reason_,*graphTitle_,*description_,*micAlertLabel_=nullptr,*frameRatioLabel_=nullptr;
 FrameRatio frameRatioData_;QWidget *frameRatioSpacer_=nullptr;CompactCohortHeights intrinsicCompact_,cohortCompact_;
 QToolButton *more_=nullptr,*detach_=nullptr;std::function<void()> onDetach_;
 QWidget *secondaryHost_;QVBoxLayout *secondaryLayout_;std::array<QLabel*,6> secondaryRows_{};int secondaryCount_=0;
 SparkGraph *graph_;QVBoxLayout *layout_;
 CardDragHandle *compactHeader_,*expandedHeader_;QBoxLayout *headerLayout_;QHBoxLayout *expandedHeaderLayout_;
 bool compactDragSource_=false,compactDragTarget_=false;QColor compactDragColor_;
 bool horizontal_=false;
 QString titleText_,descriptionText_,rawValueText_,rawValueUnit_,compactMetricKey_;
 QColor color_,criticalColor_{"#FF93A4"},attentionColor_{"#FFD087"},graphGrid_{"#243C4E"},graphMuted_{"#93AABD"};int basePt_=10;bool micAlert_=false,attentionCard_=false,attentionGraph_=false;QFont doctorFont_=QApplication::font();
 bool compact_=false,valid_=false;
 struct FitState{int width=-1,height=0,margin=0,indent=0;QMargins contents;QFont font;QString text,style;};
 QHash<QLabel*,FitState> expandedFit_;
 bool fitQueued_=false,fitting_=false;
 void queueExpandedFit(){
  if(compact_||fitQueued_)return;
  fitQueued_=true;QTimer::singleShot(0,this,[this]{fitQueued_=false;fitExpandedLabels();});
 }
 void valueStyle(){value_->setStyleSheet(doctorFontFamilyCss(doctorFont_)+QString("color:%1;font-size:%2pt;font-weight:700;").arg((micAlert_?criticalColor_:attentionGraph_?attentionColor_:color_).name()).arg(basePt_+(compact_?4:7)));}
 void detailStyle(){
  const auto detail=doctorFontFamilyCss(doctorFont_)+(compact_?QString{}:QString("font-size:%1pt;").arg(basePt_+2));
  title_->setStyleSheet(doctorFontFamilyCss(doctorFont_)+(compact_?QString{}:QString("font-size:%1pt;font-weight:600;").arg(basePt_+3)));
  for(auto *l:{reason_,graphTitle_,description_})if(l->styleSheet()!=detail)l->setStyleSheet(detail);
  if(frameRatioLabel_){const auto style=doctorFontFamilyCss(doctorFont_)+QString("font-size:%1pt;").arg(std::max(9,basePt_-1));if(frameRatioLabel_->styleSheet()!=style)frameRatioLabel_->setStyleSheet(style);}
  for(auto *l:secondaryRows_)if(l->styleSheet()!=detail)l->setStyleSheet(detail);
 }
 void syncDetails(){
  reason_->setVisible(!compact_&&!valid_);secondaryHost_->setVisible(!compact_&&secondaryCount_>0);
  for(int n=0;n<int(secondaryRows_.size());++n)secondaryRows_[n]->setVisible(!compact_&&n<secondaryCount_);
  // The graph already has its metric name/history in its tooltip and
  // accessible name. Long explanations remain available on demand.
  graphTitle_->hide();more_->setVisible(!compact_&&!descriptionText_.isEmpty());
  description_->setVisible(!compact_&&more_->isChecked());if(frameRatioLabel_)frameRatioLabel_->setVisible(frameRatioData_.stage!=FrameRatioStage::None);if(detach_)detach_->setVisible(!compact_&&bool(onDetach_));
 }
 void fitExpandedLabels(){
  if(compact_||fitting_)return;
  fitting_=true;
  const auto margins=layout_->contentsMargins();
  const int room=std::max(1,contentsRect().width()-margins.left()-margins.right());
  bool changed=false;
  auto fit=[&](QLabel *l){
   if(l->isHidden())return;
   // QLabel's true wrap uses its own style-aware contents rectangle,
   // margins, indent and document metrics. Measuring only a broad
   // QFontMetrics rectangle can miss whole text lines at narrower widths.
   const int available=std::max(1,std::min(room,l->width()));
   const auto state=expandedFit_.value(l);
   const bool same=state.width==available&&state.font==l->font()&&state.text==l->text()&&
     state.margin==l->margin()&&state.indent==l->indent()&&state.contents==l->contentsMargins()&&state.style==l->styleSheet();
   int needed=state.height;
   if(!same){
    // Reset stale fixed bounds before calling the real QLabel HFW. This
    // happens only when width/font/text/style changes, not every sample.
    l->setMinimumHeight(0);l->setMaximumHeight(QWIDGETSIZE_MAX);
    const int hfw=l->heightForWidth(available);
    const int extra=std::max(0,l->width()-l->contentsRect().width())+2*l->margin()+std::max(0,l->indent());
    const auto fm=l->fontMetrics();
    const int measured=fm.boundingRect(QRect(0,0,std::max(1,available-extra),100000),Qt::TextWordWrap,l->text()).height();
    needed=std::max({hfw,measured,fm.height()})+(l==description_?4:2);
    expandedFit_.insert(l,FitState{available,needed,l->margin(),l->indent(),l->contentsMargins(),l->font(),l->text(),l->styleSheet()});
   }
   if(l==description_){
    // Long descriptions keep a measured floor, never a hard ceiling.
    if(l->minimumHeight()!=needed||l->maximumHeight()!=QWIDGETSIZE_MAX){l->setMinimumHeight(needed);l->setMaximumHeight(QWIDGETSIZE_MAX);changed=true;}
   }else if(l->minimumHeight()!=needed||l->maximumHeight()!=needed){l->setFixedHeight(needed);changed=true;}
  };
  for(auto *l:{title_,value_,reason_,graphTitle_,description_})fit(l);
  if(frameRatioLabel_&&!frameRatioLabel_->isHidden()){const auto f=frameRatioFit(frameRatioLabel_->font(),frameRatioData_,room);if(frameRatioLabel_->text()!=f.text)frameRatioLabel_->setText(f.text);if(frameRatioLabel_->minimumHeight()!=f.height||frameRatioLabel_->maximumHeight()!=f.height){frameRatioLabel_->setFixedHeight(f.height);changed=true;}}
  int secondaryHeight=0,rows=0;
  for(auto *l:secondaryRows_)if(!l->isHidden()){fit(l);secondaryHeight+=l->minimumHeight();++rows;}
  if(rows>0)secondaryHeight+=(rows-1)*secondaryLayout_->spacing();
  if(secondaryHost_->minimumHeight()!=secondaryHeight||secondaryHost_->maximumHeight()!=secondaryHeight){secondaryHost_->setFixedHeight(secondaryHeight);changed=true;}
  fitting_=false;
  if(changed){secondaryLayout_->invalidate();layout_->invalidate();updateGeometry();}
 }
 static QString shortMetricName(const QString &key){
  if(key=="system_net_up_mbps")return tr("Отправка");
  if(key=="fps_01low")return tr("0,1% Low OBS");
  if(key=="fps_1low")return tr("1% Low OBS");
  if(key=="disk_read_mbps")return tr("Чтение");
  if(key=="disk_write_mbps")return tr("Запись");
  if(key=="disk_queue_depth")return tr("Очередь");
  if(key=="disk_latency_ms")return tr("Задержка");
  if(key=="ram_available_gib")return tr("Доступно");
  if(key=="ram_total_gib")return tr("Всего");
  if(key=="ram_commit_total_gib")return tr("Выделено");
  if(key=="ram_commit_limit_gib")return tr("Лимит");
  if(key=="ram_commit_pct")return tr("Доля лимита");
  if(key=="ram_page_reads_per_sec")return tr("Чтения страниц");
  return metricName(key);
 }
 void applyCompactCohortHeights(){
  if(!compact_)return;
  CompactCohortHeights h=intrinsicCompact_;h.include(cohortCompact_);
  if(compactHeader_->minimumHeight()!=h.header||compactHeader_->maximumHeight()!=h.header)compactHeader_->setFixedHeight(h.header);
  headerLayout_->setAlignment(Qt::AlignTop);
  const bool hasRatio=frameRatioData_.stage!=FrameRatioStage::None;
  if(frameRatioLabel_->isHidden()==hasRatio)frameRatioLabel_->setVisible(hasRatio);
  if(hasRatio){if(frameRatioLabel_->minimumHeight()!=h.ratio||frameRatioLabel_->maximumHeight()!=h.ratio)frameRatioLabel_->setFixedHeight(h.ratio);}
  if(frameRatioSpacer_){const bool spacer=!hasRatio&&h.ratio>0;if(frameRatioSpacer_->isHidden()==spacer)frameRatioSpacer_->setVisible(spacer);if(spacer&&(frameRatioSpacer_->minimumHeight()!=h.ratio||frameRatioSpacer_->maximumHeight()!=h.ratio))frameRatioSpacer_->setFixedHeight(h.ratio);}
  graph_->setCompactCohortPlotHeight(h.plot);
  const auto margins=layout_->contentsMargins();const int height=h.header+h.plot+layout_->spacing()+margins.top()+margins.bottom()+4+(h.ratio>0?h.ratio+layout_->spacing():0);
  if(minimumHeight()!=height||maximumHeight()!=height)setFixedHeight(height);
 }
 void fitCompactHeader(){
  if(!compact_)return;
  const auto margins=layout_->contentsMargins(),hm=headerLayout_->contentsMargins();
  // Allow the thickest alert border always. Width and font/schema are the
  // only height inputs: the current text cannot change card geometry.
  const int room=std::max(1,width()-4-margins.left()-margins.right()-hm.left()-hm.right()-2);
  const auto f=compactTextFit(title_->font(),value_->font(),title_->text(),compactMetricKey_,rawValueText_,room);
  if(value_->text()!=f.display)value_->setText(f.display);
  const bool horizontal=f.horizontal;
  if(horizontal!=horizontal_){horizontal_=horizontal;headerLayout_->setDirection(horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom);headerLayout_->setSpacing(horizontal?5:1);}
  value_->setAlignment((horizontal?Qt::AlignRight:Qt::AlignLeft)|Qt::AlignVCenter);
  for(auto *l:{title_,value_}){if(l->wordWrap()==horizontal)l->setWordWrap(!horizontal);if(l->contentsMargins()!=QMargins(3,0,5,0))l->setContentsMargins(3,0,5,0);l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);}
  if(title_->minimumHeight()!=f.titleHeight||title_->maximumHeight()!=f.titleHeight)title_->setFixedHeight(f.titleHeight);
  if(value_->minimumHeight()!=f.valueHeight||value_->maximumHeight()!=f.valueHeight)value_->setFixedHeight(f.valueHeight);
  headerLayout_->setStretch(0,horizontal?f.titleWidth:0);headerLayout_->setStretch(1,horizontal?f.valueWidth:0);
  int ratioHeight=0;if(frameRatioLabel_&&frameRatioData_.stage!=FrameRatioStage::None){const auto fit=compactFrameRatioFit(frameRatioLabel_->font(),frameRatioData_,std::max(1,width()-4-margins.left()-margins.right()));if(frameRatioLabel_->text()!=fit.text)frameRatioLabel_->setText(fit.text);ratioHeight=fit.height;}
  const CompactCohortHeights measured{f.headerHeight,ratioHeight,graph_->compactIntrinsicPlotHeight()};const bool changed=!(measured==intrinsicCompact_);intrinsicCompact_=measured;applyCompactCohortHeights();if(changed&&onCompactIntrinsicChanged)onCompactIntrinsicChanged();
  if(micAlertLabel_&&micAlertLabel_->parentWidget()==title_){micAlertLabel_->setGeometry(title_->rect());micAlertLabel_->raise();}
 }

 protected:
 void paintEvent(QPaintEvent *event)override{QFrame::paintEvent(event);if(!compactDragSource_&&!compactDragTarget_)return;QPainter p(this);p.setRenderHint(QPainter::Antialiasing,true);p.setPen(QPen(compactDragColor_.isValid()?compactDragColor_:color_,2.,compactDragTarget_?Qt::SolidLine:Qt::DashLine,Qt::RoundCap));p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(rect()).adjusted(2.5,2.5,-2.5,-2.5),5,5);}
 bool eventFilter(QObject *watched,QEvent *event)override{
  if(compact_&&watched==title_&&event->type()==QEvent::Resize&&micAlertLabel_->parentWidget()==title_){micAlertLabel_->setGeometry(title_->rect());micAlertLabel_->raise();}
  if(watched==title_||watched==value_){
   if(event->type()==QEvent::MouseButtonPress||event->type()==QEvent::MouseMove||event->type()==QEvent::MouseButtonRelease){auto *header=compact_?compactHeader_:expandedHeader_;if(header&&header->forwardPointer(static_cast<QMouseEvent*>(event)))return true;}
  }
  if(!compact_){
   if(event->type()==QEvent::Resize){auto *resize=static_cast<QResizeEvent*>(event);if(resize->oldSize().width()!=resize->size().width())queueExpandedFit();}
   else if(event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange){expandedFit_.clear();queueExpandedFit();}
  }
  return QFrame::eventFilter(watched,event);
 }
 bool compactFitQueued_=false; void resizeEvent(QResizeEvent *event)override{QFrame::resizeEvent(event);if(compact_){if(!compactFitQueued_&&event->oldSize().width()!=event->size().width()){compactFitQueued_=true;QTimer::singleShot(0,this,[this]{compactFitQueued_=false;fitCompactHeader();});}}else{fitExpandedLabels();queueExpandedFit();}}

 public:
 MetricCard(QString title,QColor color,QString description,QWidget *parent=nullptr):QFrame(parent),titleText_(std::move(title)),descriptionText_(std::move(description)),color_(color){
  setObjectName("doctorMetric");setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
  layout_=new QVBoxLayout(this);layout_->setAlignment(Qt::AlignTop);layout_->setContentsMargins(8,6,8,6);layout_->setSpacing(2);
  compactHeader_=new CardDragHandle(this);compactHeader_->setObjectName("doctorCompactDragHeader");headerLayout_=new QBoxLayout(QBoxLayout::TopToBottom,compactHeader_);headerLayout_->setContentsMargins(0,0,4,0);headerLayout_->setSpacing(1);compactHeader_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);layout_->addWidget(compactHeader_);compactHeader_->hide();
  expandedHeader_=new CardDragHandle(this);expandedHeaderLayout_=new QHBoxLayout(expandedHeader_);expandedHeaderLayout_->setContentsMargins(0,0,0,0);expandedHeaderLayout_->setSpacing(4);layout_->addWidget(expandedHeader_);
  const auto dragTip=tr("Перетащите карточку за название, значение или свободное место заголовка. Alt + стрелки вверх / вниз — изменить порядок.");
  compactHeader_->setToolTip(dragTip);expandedHeader_->setToolTip(dragTip);compactHeader_->setAccessibleName(tr("Переместить график: ")+titleText_);expandedHeader_->setAccessibleName(tr("Переместить карточку: ")+titleText_);for(auto *h:{compactHeader_,expandedHeader_})h->setAccessibleDescription(dragTip);
  title_=label(titleText_,true);title_->setObjectName("metricTitle");title_->setToolTip(descriptionText_+QStringLiteral("\n")+dragTip);expandedHeaderLayout_->addWidget(title_,1);
  value_=label(tr("н/д"),true);rawValueText_=value_->text();value_->setObjectName("metricValue");value_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);layout_->addWidget(value_);compactHeader_->registerSurfaces(title_,value_);expandedHeader_->registerSurfaces(title_,value_);
  micAlertLabel_=label(tr("ПЕРЕГРУЗ МИКРОФОНА"),true);micAlertLabel_->setObjectName("metricMicAlert");micAlertLabel_->setAlignment(Qt::AlignCenter);micAlertLabel_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);layout_->addWidget(micAlertLabel_);micAlertLabel_->hide();
  reason_=label(tr("Ещё нет выборок"),true);reason_->setObjectName("metricReason");layout_->addWidget(reason_);
  secondaryHost_=new QWidget;secondaryLayout_=new QVBoxLayout(secondaryHost_);secondaryLayout_->setContentsMargins(0,0,0,0);secondaryLayout_->setSpacing(2);secondaryLayout_->setAlignment(Qt::AlignTop);
  for(auto *&row:secondaryRows_){row=label({},true);row->setObjectName("metricSecondary");secondaryLayout_->addWidget(row);}
  layout_->addWidget(secondaryHost_);
  graphTitle_=label(tr("История · 120 секунд"),true);graphTitle_->setObjectName("metricHint");layout_->addWidget(graphTitle_);
  frameRatioLabel_=label({},false);frameRatioLabel_->setObjectName("metricFrameRatio");frameRatioLabel_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);frameRatioLabel_->setContentsMargins(2,0,2,0);layout_->addWidget(frameRatioLabel_);frameRatioLabel_->hide();frameRatioSpacer_=new QWidget(this);frameRatioSpacer_->setObjectName("doctorCompactRatioSpacer");frameRatioSpacer_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);frameRatioSpacer_->hide();layout_->addWidget(frameRatioSpacer_);
  graph_=new SparkGraph(color,this);layout_->addWidget(graph_);
  more_=new QToolButton;more_->setObjectName("metricMore");more_->setText(tr("Подробнее"));more_->setAccessibleName(tr("Подробнее: ")+titleText_);
  more_->setToolTip(descriptionText_);more_->setCheckable(true);more_->setArrowType(Qt::RightArrow);more_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  more_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);layout_->addWidget(more_);
  detach_=new QToolButton;detach_->setObjectName("doctorDetachMetric");detach_->setText(tr("Вынести"));detach_->setAccessibleName(tr("Вынести отдельную карточку: ")+titleText_);detach_->setToolTip(tr("Открыть эту подробную карточку в отдельном окне. Измерения общие, отдельный сбор не запускается."));detach_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);layout_->addWidget(detach_);connect(detach_,&QToolButton::clicked,this,[this]{if(onDetach_)onDetach_();});detach_->hide();
  description_=label(descriptionText_,true);description_->setObjectName("metricDescription");description_->setToolTip(descriptionText_);layout_->addWidget(description_);
  connect(more_,&QToolButton::toggled,this,[this](bool opened){
   more_->setArrowType(opened?Qt::DownArrow:Qt::RightArrow);
   more_->setText(opened?tr("Свернуть"):tr("Подробнее"));
   syncDetails();fitExpandedLabels();layout_->invalidate();updateGeometry();queueExpandedFit();
  });
  for(auto *l:{title_,value_,reason_,graphTitle_,description_})l->installEventFilter(this);
  for(auto *l:secondaryRows_)l->installEventFilter(this);
  setCompact(true);
 }
 std::function<void()> onCompactIntrinsicChanged;
 CompactCohortHeights compactIntrinsicHeights()const{return intrinsicCompact_;}
 void setCompactCohortHeights(const CompactCohortHeights &h){if(!compact_)return;if(!(cohortCompact_==h)){cohortCompact_=h;applyCompactCohortHeights();}}
 void setCompactMetricKey(const QString &key){if(compactMetricKey_!=key){compactMetricKey_=key;frameRatioData_=frameRatio(nullptr,key);frameRatioLabel_->setProperty("metricKey",key);frameRatioLabel_->setToolTip(frameRatioTooltip(frameRatioData_));syncDetails();fitCompactHeader();}}
 void setMetricTitle(const QString &title){const auto shown=title.isEmpty()?titleText_:title;compactHeader_->setAccessibleName(tr("Переместить график: ")+shown);expandedHeader_->setAccessibleName(tr("Переместить карточку: ")+shown);if(title_->text()!=shown){title_->setText(shown);fitCompactHeader();queueExpandedFit();}}
 void setCompact(bool compact){
  if(compact_==compact)return;
  compactHeader_->cancelDrag();expandedHeader_->cancelDrag();compact_=compact;expandedFit_.clear();setMinimumHeight(0);setMaximumHeight(QWIDGETSIZE_MAX);if(!compact){cohortCompact_={};frameRatioSpacer_->hide();}
  setSizePolicy(QSizePolicy::Expanding,compact?QSizePolicy::Preferred:QSizePolicy::Maximum);
  // Remove both old bounds and horizontal/vertical layout cache constraints before
  // measuring the newly active font and content. Expanded labels must never
  // stretch compact headers after repeated mode/font switches.
  for(auto *l:{title_,value_}){l->setMinimumWidth(0);l->setMaximumWidth(QWIDGETSIZE_MAX);l->setWordWrap(true);l->setContentsMargins(0,0,0,0);}
  for(auto *l:{title_,value_,reason_,graphTitle_,description_}){l->setMinimumHeight(0);l->setMaximumHeight(QWIDGETSIZE_MAX);l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);}
  for(auto *l:secondaryRows_){l->setMinimumHeight(0);l->setMaximumHeight(QWIDGETSIZE_MAX);l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);}
  for(auto *w:{static_cast<QWidget*>(compactHeader_),secondaryHost_}){w->setMinimumHeight(0);w->setMaximumHeight(QWIDGETSIZE_MAX);w->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);}
  compactHeader_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
  if(compact){
   layout_->removeWidget(micAlertLabel_);micAlertLabel_->setParent(title_);micAlertLabel_->setText(tr("ПЕРЕГРУЗ"));micAlertLabel_->setStyleSheet(QStringLiteral("padding:0px 2px;"));micAlertLabel_->setAttribute(Qt::WA_TransparentForMouseEvents,true);micAlertLabel_->setVisible(micAlert_);
   title_->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);value_->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
   expandedHeaderLayout_->removeWidget(title_);layout_->removeWidget(value_);
   headerLayout_->addWidget(title_);headerLayout_->addWidget(value_);
   expandedHeader_->hide();compactHeader_->show();title_->show();value_->show();
  }else{
   micAlertLabel_->setParent(this);micAlertLabel_->setText(tr("ПЕРЕГРУЗ МИКРОФОНА"));micAlertLabel_->setStyleSheet({});micAlertLabel_->setAttribute(Qt::WA_TransparentForMouseEvents,false);layout_->insertWidget(3,micAlertLabel_);micAlertLabel_->setVisible(micAlert_);
   if(value_->text()!=rawValueText_)value_->setText(rawValueText_);headerLayout_->removeWidget(title_);headerLayout_->removeWidget(value_);
   expandedHeaderLayout_->insertWidget(0,title_,1);layout_->insertWidget(2,value_);compactHeader_->hide();expandedHeader_->show();
   title_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
   title_->setMinimumHeight(0);value_->setMinimumHeight(0);
   for(auto *l:{title_,value_,reason_,graphTitle_,description_})l->setAlignment(Qt::AlignLeft|Qt::AlignTop);
   for(auto *l:secondaryRows_)l->setAlignment(Qt::AlignLeft|Qt::AlignTop);
   description_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Maximum);
   horizontal_=false;headerLayout_->setDirection(QBoxLayout::TopToBottom);title_->show();value_->show();
  }
  layout_->setContentsMargins(compact?6:8,compact?2:7,compact?6:8,compact?2:7);layout_->setSpacing(compact?1:4);
  valueStyle();detailStyle();graph_->setCompact(compact);syncDetails();fitCompactHeader();fitExpandedLabels();
  headerLayout_->invalidate();secondaryLayout_->invalidate();layout_->invalidate();updateGeometry();queueExpandedFit();
 }
 void setDoctorFont(const QFont &f){
  doctorFont_=f;setFont(f);graph_->setFont(f);expandedFit_.clear();
  valueStyle();detailStyle();fitCompactHeader();fitExpandedLabels();queueExpandedFit();
 }
 void setAppearance(QColor color,QColor grid,QColor muted,int basePt,QColor critical=QColor("#FF93A4")){
  color_=color;criticalColor_=critical;graphGrid_=grid;graphMuted_=muted;basePt_=basePt;valueStyle();detailStyle();graph_->setPaletteColors(micAlert_?criticalColor_:attentionGraph_?attentionColor_:color_,grid,muted);fitCompactHeader();fitExpandedLabels();
 }
 void setMicAlert(bool alert){
  if(alert==micAlert_)return;
  micAlert_=alert;setProperty("micAlert",alert);style()->unpolish(this);style()->polish(this);
  micAlertLabel_->setVisible(alert);valueStyle();graph_->setPaletteColors(alert?criticalColor_:attentionGraph_?attentionColor_:color_,graphGrid_,graphMuted_);
  layout_->invalidate();updateGeometry();
 }
 void setAttentionVisual(bool card,bool graph,QColor warning){
  const bool changed=attentionCard_!=card,visual=attentionGraph_!=graph||attentionColor_!=warning;
  attentionCard_=card;attentionGraph_=graph;attentionColor_=warning;
  if(changed){setProperty("attentionAlert",card);style()->unpolish(this);style()->polish(this);update();}
  if(visual){valueStyle();graph_->setPaletteColors(micAlert_?criticalColor_:attentionGraph_?attentionColor_:color_,graphGrid_,graphMuted_);graph_->setProperty("attentionAlert",graph);}
 }
 void setCompactDragFeedback(bool source,bool target,QColor color){if(compactDragSource_==source&&compactDragTarget_==target&&compactDragColor_==color)return;compactDragSource_=source;compactDragTarget_=target;compactDragColor_=color;setProperty("compactDragSource",source);setProperty("compactDragTarget",target);setProperty("cardDragSource",source);setProperty("cardDragTarget",target);update();}
 void setDetachAction(std::function<void()> action){onDetach_=std::move(action);syncDetails();layout_->invalidate();updateGeometry();}
 QString expandedTitle()const{return titleText_;}
 MetricCard *newExpandedView()const{auto *view=new MetricCard(titleText_,color_,descriptionText_);view->setCompact(false);return view;}
 CardDragHandle *compactDragHandle()const{return compactHeader_;}
 CardDragHandle *dragHandle()const{return expandedHeader_;}
 SparkGraph *graph()const{return graph_;}
 bool isCompact()const{return compact_;}
 bool isHorizontalCompact()const{return compact_&&horizontal_;}
 void refresh(const QVector<Sample> &samples,const QString &primary,const QStringList &extra,bool micMonitoring=true){
  const Sample *last=samples.isEmpty()?nullptr:&samples.last();
  if(compactMetricKey_!=primary)compactMetricKey_=primary;frameRatioData_=frameRatio(last,primary);if(frameRatioLabel_->property("metricKey").toString()!=primary)frameRatioLabel_->setProperty("metricKey",primary);const auto ratioTip=frameRatioTooltip(frameRatioData_);if(frameRatioLabel_->toolTip()!=ratioTip)frameRatioLabel_->setToolTip(ratioTip);
  const bool mic=primary.startsWith("mic_");const bool alert=mic&&micMonitoring&&last&&doctor::metric(*last,"mic_clip_active").value_or(0.)>=.5;
  setMicAlert(alert);
  rawValueText_=mic&&primary=="mic_clip_active"&&!micMonitoring&&last?tr("Остановлено"):number(last,primary);rawValueUnit_.clear();if(const auto *metricSpec=spec(primary);metricSpec&&*metricSpec->unit){const auto unit=tr(metricSpec->unit);if(rawValueText_.endsWith(QStringLiteral(" ")+unit))rawValueUnit_=unit;}if(!compact_&&value_->text()!=rawValueText_)value_->setText(rawValueText_);value_->setToolTip(metricName(primary)+QStringLiteral("\n")+fullMetric(last,primary)+QStringLiteral("\n")+tr("Перетащите за значение или название для изменения порядка."));
  valid_=last&&doctor::metric(*last,primary).has_value();
  reason_->setText(valid_?QString{}:missing(last,primary));reason_->setToolTip(reason_->text());
  secondaryCount_=std::min(int(extra.size()),int(secondaryRows_.size()));
  for(int n=0;n<secondaryCount_;++n){
   const auto &key=extra[n];auto *row=secondaryRows_[n];
   auto value=shortMetricName(key)+QStringLiteral(": ")+(key=="mic_clip_active"&&!micMonitoring&&last?tr("Остановлено"):number(last,key));
   auto tip=metricName(key)+QStringLiteral(": ")+fullMetric(last,key);const auto pair=frameRatio(last,key);if(pair.stage!=FrameRatioStage::None){value+=QStringLiteral(" · ")+frameRatioText(pair);tip+=QStringLiteral("\n")+frameRatioTooltip(pair);}
   if(row->text()!=value)row->setText(value);
   if(row->toolTip()!=tip)row->setToolTip(tip);
  }
  graphTitle_->setText(tr("График: ")+metricName(primary));graph_->setSeries(samples,primary);
  graph_->setToolTip(metricName(primary)+QStringLiteral("\n")+tr("Последние 120 секунд (до 180 выборок). Наведите на выборку, кликните для фиксации, Esc — снять фиксацию. Пропуски не являются нулём. Сглаживание визуальное; измерения не интерполируются."));
  syncDetails();fitCompactHeader();fitExpandedLabels();
 }
 int graphCount()const{return graph_->count();}
};
} // namespace ui_detail

class DoctorDock final:public QWidget {
 using S=Settings;
 Settings settings_;
 ui_detail::ThemeColors palette_=ui_detail::themeColors("cyan");
 QString appliedTheme_,appliedFont_;int appliedSize_=0;QFont resolvedFont_;
 bool stackedSelectors_=false,stackedView_=false,controlsLaidOut_=false,controlsInScroll_=false; int buttonLayoutMode_=-1;
 QString measuredMode_="obs";
 bool running_=false,liveMonitoring_=false,liveFinished_=false,dirty_=true;
 qint64 elapsedMs_=0;int minutes_=10;
 QVector<Sample> samples_;QVector<Finding> findings_;
 QFrame *inspectorFrame_=nullptr;QLabel *inspectorText_=nullptr;std::optional<qint64> inspectorMs_;QString inspectorKey_;bool inspectorLocked_=false;QPointer<ui_detail::SparkGraph> inspectorSource_;int inspectorScroll_=0;
 int totalFindings_=0,critical_=0,warning_=0;
 QSet<QString> expanded_;
 QString findingsFingerprint_;
 struct FindingLabels{QLabel *observed=nullptr,*count=nullptr,*badge=nullptr;};
 QVector<FindingLabels> findingLabels_;
 QLabel *omittedFindings_=nullptr;
 QComboBox *duration_,*mode_,*theme_,*fontFamily_,*micPicker_=nullptr;
 QPushButton *micRefresh_=nullptr;QLabel *micWarning_=nullptr;
 QSpinBox *fontSize_;
 QCheckBox *live_; QLabel *liveLabel_=nullptr;
 QCheckBox *attentionEnabled_=nullptr,*comparisonEnabled_=nullptr,*incidentEnabled_=nullptr;
 QCheckBox *advancedDisk_=nullptr,*advancedCpuFrequency_=nullptr,*advancedVram_=nullptr;
 QToolButton *advancedToggle_=nullptr;QWidget *advancedHost_=nullptr;std::array<QWidget*,3> advancedSections_{};std::array<QLabel*,3> advancedValues_{};
 QSpinBox *attentionFps_=nullptr,*attentionCooldown_=nullptr;QDoubleSpinBox *attentionDrop_=nullptr;QComboBox *attentionInterval_=nullptr;
 QLabel *attentionBanner_=nullptr,*comparisonText_=nullptr;QFrame *comparisonFrame_=nullptr;QString comparisonSummary_;AttentionState attention_;
 QPushButton *incidentOpen_=nullptr;QPointer<QDialog> incidentDialog_;std::optional<IncidentSnapshot> latestIncident_;
 std::array<QCheckBox*,9> metricChecks_{};
 quint32 measuredMask_=MetricAll,laidOutMask_=~quint32(0);bool measuredExplicit_=false;
 QToolButton *metricToggle_=nullptr;
 QPushButton *metricSave_=nullptr,*metricDefaults_=nullptr;
 QWidget *metricOptions_=nullptr;
 QLabel *metricEmpty_=nullptr,*metricNote_=nullptr;
 QPushButton *start_,*stop_,*reset_,*export_,*compactButton_,*expandedButton_,*saveAppearance_,*defaultAppearance_;
 QLabel *durationLabel_,*modeLabel_;
 QLabel *runState_,*clock_,*status_,*overall_,*coverage_,*findingTitle_,*findingSummary_,*eventSummary_,*footer_;
 QProgressBar *progress_;
 QScrollArea *scroll_=nullptr;
 QWidget *body_,*metricHost_,*findingHost_,*allHost_;
 QFrame *controls_=nullptr,*overallFrame_=nullptr,*overviewFrame_=nullptr;
 QToolButton *overviewToggle_=nullptr,*overviewSelect_=nullptr,*overviewPager_=nullptr;QScrollArea *overviewScroll_=nullptr;QWidget *overviewGridHost_=nullptr,*overviewOptions_=nullptr;QGridLayout *overviewGrid_=nullptr; QLabel *overviewEmpty_=nullptr,*headerSubtitle_=nullptr;
 std::array<ui_detail::OverviewDragTile*,favoriteSpecs.size()> overviewButtons_{};QLabel *overviewDragGhost_=nullptr;int overviewDragFrom_=-1,overviewDropTarget_=-1;OrderPicker *overviewPicker_=nullptr;quint64 overviewLaidOut_=~quint64(0);QVector<int> overviewOrderLaidOut_;int overviewCols_=0,overviewPage_=0,overviewShownPage_=-1,overviewRowsPerPage_=0,overviewPageCount_=1;bool overviewRefreshQueued_=false;QWidget *controlsBody_=nullptr;QToolButton *controlsToggle_=nullptr;QLabel *controlsSummary_=nullptr;QVBoxLayout *mainLayout_=nullptr,*bodyLayout_=nullptr;
 QGridLayout *metricGrid_=nullptr,*selectorGrid_=nullptr,*buttonGrid_=nullptr,*viewGrid_=nullptr;
 QVBoxLayout *findingLayout_,*allLayout_;
 QToolButton *allToggle_,*appearanceToggle_,*pinButton_=nullptr;QCheckBox *showOverview_=nullptr;bool floatingPinAvailable_=false;
 QWidget *appearanceHost_;
 std::array<ui_detail::MetricCard*,9> cards_{};
 using DetailWindow=ui_detail::ExpandedCardWindow<ui_detail::MetricCard>;std::array<std::unique_ptr<DetailWindow>,9> detailWindows_{};
 std::array<ui_detail::MetricCard*,favoriteSpecs.size()> individual_{};
 OrderPicker *compactPicker_=nullptr;
 QVector<int> laidOutCompactOrder_,laidOutExpandedOrder_;
 QTimer cardDragScroll_;QPoint cardDragPoint_;int compactDragFrom_=-1,compactDropTarget_=-1,expandedDragFrom_=-1,expandedDropTarget_=-1;QLabel *compactDragGhost_=nullptr;
 QWidget *compactOptions_=nullptr;QToolButton *compactOptionsToggle_=nullptr;
 quint64 laidOutCompactMetrics_=~quint64(0);
 QVector<QLabel*> allValues_;
 int columns_=0;bool laidOutCompact_=false;
 static constexpr std::array<quint32,9> metricBits_={MetricFps,MetricBitrate,MetricDrops,MetricCpu,MetricGpu,MetricAudio,MetricDisk,MetricRam,MetricSystemNetwork};
 quint32 visibleMask()const{return (running_||liveMonitoring_)?measuredMask_:settings_.enabledMetrics;}
 static QString t(const char *x){return ui_detail::tr(x);}
 static QLabel *text(const QString &x={},bool wrap=false,QWidget *p=nullptr){return ui_detail::label(x,wrap,p);}
 Settings readSettings()const{
  Settings s=settings_;s.minutes=duration_->currentData().toInt();s.mode=mode_->currentData().toString();
  s.compact=compactButton_->isChecked();s.controlsCollapsed=!controlsToggle_->isChecked();s.live=live_->isChecked();s.micSourceUuid=micPicker_?micPicker_->currentData().toString():s.micSourceUuid;s.theme=theme_->currentData().toString();s.fontFamily=fontFamily_->currentData().toString();s.fontPointSize=fontSize_->value();s.compactMetrics=compactPicker_->selectionMask();s.compactOrder=compactPicker_->selectionOrder();s.attentionEnabled=attentionEnabled_->isChecked();s.attentionFpsPercent=attentionFps_->value();s.attentionDropPct=attentionDrop_->value();s.attentionCooldownSeconds=attentionCooldown_->value();s.attentionIntervalSeconds=attentionInterval_->currentData().toInt();s.comparisonEnabled=comparisonEnabled_->isChecked();s.incidentEnabled=incidentEnabled_->isChecked();s.alwaysOnTop=pinButton_->isChecked();s.overviewEnabled=showOverview_->isChecked();s.advancedDiskEnabled=advancedDisk_->isChecked();s.advancedCpuFrequencyEnabled=advancedCpuFrequency_->isChecked();s.advancedVramEnabled=advancedVram_->isChecked();s.enabledMetrics=0;for(size_t i=0;i<metricChecks_.size();++i)if(metricChecks_[i]->isChecked())s.enabledMetrics|=metricBits_[i];return normalize(s);
 }
 void applyPresentation(){
  const Settings desired=ui_detail::resolveAppearanceSettings(settings_);
  if(appliedTheme_==desired.theme&&appliedFont_==desired.fontFamily&&appliedSize_==desired.fontPointSize)return;
  const bool recolor=appliedTheme_!=desired.theme;
  appliedTheme_=desired.theme;appliedFont_=desired.fontFamily;appliedSize_=desired.fontPointSize;
  palette_=ui_detail::themeColors(desired.theme);
  for(auto *picker:{compactPicker_,overviewPicker_})if(picker)picker->setColors(QColor(palette_.card),QColor(palette_.ink),QColor(palette_.selected),QColor(palette_.stroke),QColor(palette_.accent));
  const QFont font=ui_detail::resolvedDoctorFont(desired.fontFamily,desired.fontPointSize);resolvedFont_=font;setFont(font);
  fontFamily_->setToolTip(t("Выберите установленное семейство. Фактический шрифт: ")+QFontInfo(font).family()+t(". Если семейство недоступно, используется системный шрифт."));
  for(auto *picker:{compactPicker_,overviewPicker_})if(picker)picker->setPickerFont(font);
  QString css=QString::fromUtf8(R"css(
 QWidget{ @doctorFont@ }
 QWidget#doctorRoot{background:@bg@;color:@ink@;font-size:@base@pt;}
 QWidget#doctorBody,QWidget#doctorViewport,QWidget#doctorMetricHost,QWidget#doctorFindingHost{background:@bg@;}
 QScrollArea#doctorOverviewScroll,QWidget#doctorOverviewViewport,QWidget#doctorOverviewGrid{background:@card@;border:none;}
 QLabel{color:@ink@;background:transparent;}
 QLabel#doctorTitle{font-size:@titleSize@pt;font-weight:700;color:@title@;}
 QLabel#doctorControlsSummary{color:@ink@;font-size:@base@pt;}
 QLabel#doctorSubtitle,QLabel#doctorMuted{color:@muted@;font-size:@small@pt;}
 QLabel#metricFrameRatio{color:@muted@;background:transparent;}
 QLabel#metricHint,QLabel#metricDescription{color:@muted@;font-size:@base@pt;}
 QLabel#runState{font-size:@small@pt;font-weight:700;}
 QLabel#doctorClock{font-size:@sectionSize@pt;font-weight:700;color:@title@;}
 QLabel#overallTitle,QLabel#sectionTitle{color:@title@;font-size:@sectionSize@pt;font-weight:700;}
 QLabel#metricTitle{color:@ink@;font-size:@base@pt;font-weight:600;}
 QLabel#metricReason{color:@warning@;font-size:@small@pt;}
 QLabel#metricSecondary,QLabel#findingObserved,QLabel#detailText{color:@ink@;font-size:@base@pt;}
 QLabel#findingTitle{color:@title@;font-weight:700;font-size:@base@pt;}
 QLabel#findingSeverity,QLabel#detailTitle{font-weight:700;font-size:@small@pt;}
 QFrame#doctorControls,QFrame#doctorOverall,QFrame#doctorOverview,QFrame#doctorMetric,QFrame#findingCard,QFrame#doctorEvents{background:@card@;border:1px solid @stroke@;border-radius:8px;}
 QPushButton,QComboBox,QToolButton,QSpinBox,QDoubleSpinBox{
 background:@button@;color:@ink@;border:1px solid @stroke@;border-radius:5px;padding:5px 8px;
 }
 QPushButton:hover,QToolButton:hover,QComboBox:hover{background:@hover@;}
 QPushButton#doctorStart,QPushButton#doctorStop,QPushButton#doctorReset,QPushButton#doctorExport,QPushButton#doctorCompact,QPushButton#doctorExpanded{padding:5px 4px;}
 QToolButton#doctorOverviewToggle,QToolButton#doctorOverviewSelect,QToolButton#doctorOverviewPager{padding:1px 4px;font-size:@overviewControlSize@pt;}
 QPushButton#overviewTile{padding:3px 4px;font-weight:600;font-size:@base@pt;}
 QPushButton#overviewTile[attentionAlert="true"]{color:@warning@;border:1px solid @warning@;}
 QFrame#doctorMetric[attentionAlert="true"]{border:1px solid @warning@;}
 QLabel#doctorAttentionBanner{color:@warning@;font-weight:700;background:@card@;border:1px solid @warning@;border-radius:5px;padding:4px;}
 QPushButton#overviewTile[micAlert="true"]{color:@critical@;border:2px solid @critical@;font-weight:700;}
 QFrame#doctorMetric[micAlert="true"]{border:1px solid @critical@;}
 QLabel#metricMicAlert,QLabel#doctorMicWarning{color:@critical@;font-weight:700;background:@stopBg@;border:1px solid @critical@;border-radius:4px;padding:3px 4px;}
 QPushButton:focus,QToolButton:focus,QComboBox:focus,QSpinBox:focus{border:2px solid @accent@;}
 QPushButton:disabled,QToolButton:disabled,QComboBox:disabled,QSpinBox:disabled,QDoubleSpinBox:disabled,QCheckBox:disabled{background:@disabled@;color:@disabledInk@;border-color:@stroke@;}
 QPushButton#doctorCompact:checked,QPushButton#doctorExpanded:checked{background:@selected@;color:@ink@;border-color:@accent@;font-weight:700;}
 QToolButton#doctorAlwaysOnTop:checked:enabled{background:@selected@;border-color:@accent@;font-weight:700;}
 QPushButton#doctorStart:enabled{background:@accent@;color:@accentInk@;border-color:@accent@;font-weight:700;}
 QPushButton#doctorStop:enabled{background:@stopBg@;color:@stopInk@;border-color:@stopStroke@;font-weight:700;}
 QCheckBox{color:@ink@;background:transparent;}
 QCheckBox::indicator{width:15px;height:15px;border:1px solid @stroke@;border-radius:3px;background:@button@;}
 QCheckBox::indicator:checked{background:@accent@;border-color:@accent@;}
 QCheckBox::indicator:disabled{background:@disabled@;border-color:@stroke@;}
 QListWidget#metricOrderList,QComboBox QAbstractItemView{background:@card@;color:@ink@;selection-background-color:@selected@;selection-color:@ink@;border:1px solid @stroke@;}
 QProgressBar{background:@grid@;border:none;border-radius:3px;min-height:6px;max-height:6px;}
 QProgressBar::chunk{background:@accent@;border-radius:3px;}
 QScrollArea{background:@bg@;border:none;}
 QScrollBar:vertical{background:@bg@;width:8px;margin:0;}
 QScrollBar::handle:vertical{background:@stroke@;border-radius:4px;min-height:24px;}
 QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
 )css");
  const auto replace=[&](const char *key,const char *value){css.replace(QStringLiteral("@")+QLatin1String(key)+QStringLiteral("@"),QLatin1String(value));};
  replace("bg",palette_.bg);replace("card",palette_.card);replace("stroke",palette_.stroke);replace("ink",palette_.ink);replace("muted",palette_.muted);replace("title",palette_.title);
  replace("accent",palette_.accent);replace("accentInk",palette_.accentInk);replace("button",palette_.button);replace("hover",palette_.hover);replace("disabled",palette_.disabled);replace("disabledInk",palette_.disabledInk);replace("selected",palette_.selected);replace("grid",palette_.grid);
  replace("warning",palette_.warning);replace("critical",palette_.critical);replace("stopBg",palette_.stopBg);replace("stopInk",palette_.stopInk);replace("stopStroke",palette_.stopStroke);
  css.replace("@doctorFont@",ui_detail::doctorFontCss(font));
  css.replace("@overviewControlSize@",QString::number(std::max(9,appliedSize_-3)));css.replace("@base@",QString::number(appliedSize_));css.replace("@small@",QString::number(std::max(9,appliedSize_-1)));css.replace("@sectionSize@",QString::number(appliedSize_+1));css.replace("@titleSize@",QString::number(appliedSize_+4));
  // Paint every exposed Doctor-owned surface, including when a subtree is
  // grabbed independently for screenshots. Qt's native fallback otherwise
  // supplies the host application's light Window brush in rounded corners
  // and across layout gaps. This palette is local to the Dock only.
  QPalette surfacePalette=ui_detail::controlPalette(palette(),palette_);
  surfacePalette.setColor(QPalette::Window,QColor(palette_.bg));
  surfacePalette.setColor(QPalette::Base,QColor(palette_.bg));
  surfacePalette.setColor(QPalette::WindowText,QColor(palette_.ink));
  setPalette(surfacePalette);
  setStyleSheet(css);for(size_t n=0;n<detailWindows_.size();++n)if(detailWindows_[n])styleDetailWindow(n);
  auto overviewPalette=ui_detail::controlPalette(palette(),palette_);
  overviewPalette.setColor(QPalette::Window,QColor(palette_.card));overviewPalette.setColor(QPalette::Base,QColor(palette_.card));
  for(auto *surface:{static_cast<QWidget*>(overviewScroll_),overviewScroll_->viewport(),overviewGridHost_}){surface->setPalette(overviewPalette);surface->setAttribute(Qt::WA_StyledBackground,true);surface->setAutoFillBackground(true);}
  for(auto *combo:{duration_,mode_,theme_,fontFamily_,micPicker_,attentionInterval_})static_cast<ui_detail::ThemeCombo*>(combo)->setTheme(palette_,font);
  // Direct widget palettes keep native text/icons and disabled states in sync.
  for(auto *button:findChildren<QAbstractButton*>())button->setPalette(ui_detail::controlPalette(button->palette(),palette_));
  for(auto *tile:overviewButtons_)if(tile)tile->setFeedbackColor(QColor(palette_.accent));
  static_cast<ui_detail::ThemeSpin*>(fontSize_)->setTheme(palette_,font);
  for(auto *spin:{attentionFps_,attentionCooldown_})static_cast<ui_detail::ThemeSpin*>(spin)->setTheme(palette_,font);
  attentionDrop_->setPalette(ui_detail::controlPalette(attentionDrop_->palette(),palette_));attentionDrop_->setFont(font);
  for(auto *surface:{static_cast<QWidget*>(this),scroll_->viewport(),body_,metricHost_,findingHost_}){
   surface->setAttribute(Qt::WA_StyledBackground,true);
   surface->setAutoFillBackground(true);
  }
  for(int n=0;n<int(cards_.size());++n)if(cards_[n]){cards_[n]->setDoctorFont(font);cards_[n]->setAppearance(QColor(palette_.metric[n]),QColor(palette_.grid),QColor(palette_.muted),appliedSize_,QColor(palette_.critical));}
  for(size_t n=0;n<individual_.size();++n)if(individual_[n]&&std::find(CompactBaseIndices.begin(),CompactBaseIndices.end(),n)==CompactBaseIndices.end()){
   const auto group=std::find(metricBits_.begin(),metricBits_.end(),favoriteSpecs[n].group)-metricBits_.begin();
   individual_[n]->setDoctorFont(font);individual_[n]->setAppearance(QColor(palette_.metric[group]),QColor(palette_.grid),QColor(palette_.muted),appliedSize_,QColor(palette_.critical));
  }
  if(recolor)findingsFingerprint_.clear(); // one-time update, never per sample
  controlsLaidOut_=false;reflow();
  updateControls();if(isVisible()){updateOverall();updateAttentionVisuals();if(recolor)refreshFindings();}
 }
 void applyCardMode(bool compact){
  setMinimumWidth(260);
  for(auto *c:cards_)if(c)c->setCompact(compact);
  for(size_t i=0;i<cards_.size();++i)if(cards_[i]){const auto n=CompactBaseIndices[i];cards_[i]->setMetricTitle(compact?t(favoriteSpecs[n].name):QString{});}
  reflow();
 }
 void controlChanged(){
  if(running_||liveMonitoring_)return;
  settings_=readSettings();
  if(samples_.isEmpty()&&!liveFinished_){measuredMode_=settings_.mode;minutes_=settings_.minutes;dirty_=true;if(isVisible())applySnapshot();}
  if(onSettingsChanged)onSettingsChanged(settings_);
 }
 void preferenceChanged(bool presentation){
  settings_=readSettings();
  if(presentation){applyCardMode(settings_.compact);applyPresentation();updateAdvancedUi();dirty_=true;if(isVisible())applySnapshot();}
  // Compact remains selectable during a formal or live session. The live
  // checkbox is independent and disabled only during a formal test.
  if(onSettingsChanged)onSettingsChanged(settings_);
 }
 void metricSelectionChanged(){
  if(running_||liveMonitoring_)return;
  settings_=readSettings();reflow();dirty_=true;updateControls();
  if(isVisible())applySnapshot();
  if(onSettingsChanged)onSettingsChanged(settings_);
 }
 void updateCollapsedSummary(){
  if(!controlsSummary_||!settings_.controlsCollapsed)return;
  const auto status=running_?t("Замер"):liveMonitoring_?t("Мониторинг"):liveFinished_?t("Мониторинг завершён"):elapsedMs_>0?t("Замер завершён"):t("Ожидание");
  QString line=status;
  if(running_||liveMonitoring_||elapsedMs_>0)line+=QStringLiteral(" · ")+ui_detail::clockText(elapsedMs_);
  if(overall_)line+=QStringLiteral(" · ")+overall_->text();
  if(controlsSummary_->text()!=line)controlsSummary_->setText(line);
  controlsSummary_->setToolTip(line);
 }
 void setControlsCollapsed(bool collapsed){
  settings_.controlsCollapsed=collapsed;
  {QSignalBlocker guard(controlsToggle_);controlsToggle_->setChecked(!collapsed);}
  controlsToggle_->setArrowType(collapsed?Qt::RightArrow:Qt::DownArrow);
  controlsBody_->setVisible(!collapsed);overallFrame_->setVisible(!collapsed);
  controlsSummary_->setVisible(collapsed);updateCollapsedSummary();
  reflow();
 }
 QString overviewName(size_t index)const{
  const auto key=QString::fromLatin1(favoriteSpecs[index].key);
  const auto observed=ui_detail::shortObservedFrameName(key);if(!observed.isEmpty())return observed;
  if(key=="system_cpu_pct")return t("ЦП");
  if(key=="system_gpu_pct")return t("ГП");
  if(key=="disk_active_pct")return t("Диск");
  if(key=="ram_load_pct")return t("ОЗУ");
  if(key=="render_lag_pct")return t("Рендер: пропуски");
  if(key=="encode_lag_pct")return t("Кодирование");
  if(key=="network_drop_pct")return t("Потери сети");
  if(key=="system_net_down_mbps")return t("Сеть ↓");
  if(key=="system_net_up_mbps")return t("Сеть ↑");
  if(key=="fps_01low")return t("0,1% Low OBS");
  return t(favoriteSpecs[index].name);
 }
 void jumpOverview(size_t index){
  if(!settings_.overviewEnabled)return;
  if(!(visibleMask()&favoriteSpecs[index].group)){
   metricToggle_->setChecked(true);scroll_->ensureWidgetVisible(metricOptions_,0,8);return;
  }
  QWidget *target=nullptr;
  if(settings_.compact&&(settings_.compactMetrics&favoriteBit(index)))target=individual_[index];
  if(!target||target->isHidden()){
   if(settings_.compact)expandedButton_->click();
   const auto group=std::find(metricBits_.begin(),metricBits_.end(),favoriteSpecs[index].group)-metricBits_.begin();
   if(group>=0&&size_t(group)<cards_.size())target=cards_[size_t(group)];
  }
  if(target)scroll_->ensureWidgetVisible(target,0,8);
 }
 int overviewTargetAt(const QPoint &global)const{
  if(!settings_.overviewEnabled||settings_.overviewCollapsed||!overviewScroll_||!overviewGrid_)return -1;
  const auto *vp=overviewScroll_->viewport();const QPoint p=vp->mapFromGlobal(global);
  if(!vp->rect().contains(p))return -1;
  // Prefer an actual card, otherwise accept the tiny gap between cards.
  // Distant blank cells or space beyond the overview never commit a move.
  int best=-1,dist=std::numeric_limits<int>::max(),centerDist=dist;
  const int margin=std::max(3,overviewGrid_->spacing()+2);
  for(size_t n=0;n<overviewButtons_.size();++n){
   const auto *b=overviewButtons_[n];if(!b||!b->isVisible())continue;
   const QRect r(b->mapTo(vp,QPoint()),b->size());
   if(!r.intersects(vp->rect()))continue;
   if(r.contains(p))return int(n);
   if(!r.adjusted(-margin,-margin,margin,margin).contains(p))continue;
   const int dx=std::max({r.left()-p.x(),p.x()-r.right(),0}),dy=std::max({r.top()-p.y(),p.y()-r.bottom(),0});
   const int d=dx*dx+dy*dy,c=(r.center()-p).manhattanLength();
   if(d<dist||(d==dist&&c<centerDist)){best=int(n);dist=d;centerDist=c;}
  }
  return best;
 }
 void markOverviewDrag(int target){
  if(overviewDropTarget_==target)return;
  if(overviewDropTarget_>=0){auto *b=overviewButtons_[size_t(overviewDropTarget_)];b->setDragFeedback(overviewDropTarget_==overviewDragFrom_,false);}
  overviewDropTarget_=target;
  if(target>=0)overviewButtons_[size_t(target)]->setDragFeedback(target==overviewDragFrom_,target!=overviewDragFrom_);
 }
 void clearOverviewDrag(){
  if(overviewDropTarget_>=0)overviewButtons_[size_t(overviewDropTarget_)]->setDragFeedback(false,false);
  if(overviewDragFrom_>=0)overviewButtons_[size_t(overviewDragFrom_)]->setDragFeedback(false,false);
  overviewDropTarget_=overviewDragFrom_=-1;
  if(overviewDragGhost_)overviewDragGhost_->hide();
 }
 void previewOverviewDrag(size_t from,const QPoint &global){
  if(!settings_.overviewEnabled||settings_.overviewCollapsed||!overviewDragGhost_||!overviewButtons_[from]->isVisible()){clearOverviewDrag();return;}
  if(overviewDragFrom_!=int(from)){
   clearOverviewDrag();overviewDragFrom_=int(from);auto *tile=overviewButtons_[from];
   // A reduced, semi-transparent image of the tile follows the pointer;
   // it is not in the layout and cannot steal pointer events.
   const QPixmap src=tile->grab();const QSize logical=tile->size()*0.72;
   QPixmap preview(logical);preview.fill(Qt::transparent);
   {QPainter p(&preview);p.setOpacity(.80);p.setRenderHint(QPainter::SmoothPixmapTransform,true);p.drawPixmap(preview.rect(),src);}
   overviewDragGhost_->setPixmap(preview);overviewDragGhost_->setFixedSize(logical);
   tile->setDragFeedback(true,false);
  }
  const int target=overviewTargetAt(global);markOverviewDrag(target==int(from)?-1:target);
  const QPoint p=overviewGridHost_->mapFromGlobal(global);
  if(overviewGridHost_->rect().contains(p)){
   const QSize size=overviewDragGhost_->size();
   const int maxX=std::max(0,overviewGridHost_->width()-size.width()),maxY=std::max(0,overviewGridHost_->height()-size.height());
   overviewDragGhost_->move(std::clamp(p.x()+9,0,maxX),std::clamp(p.y()+9,0,maxY));overviewDragGhost_->show();overviewDragGhost_->raise();
  }else overviewDragGhost_->hide();
 }
 bool moveOverview(size_t from,int target,bool followKeyboard=false){
  if(!settings_.overviewEnabled||settings_.overviewCollapsed||target<0||target==int(from))return false;
  auto full=normalizeMetricOrder(settings_.overviewOrder,true);
  auto selected=orderedSelectedIndices(settings_.overviewMetrics,full);
  const auto fromPos=selected.indexOf(int(from)),targetPos=selected.indexOf(target);
  if(fromPos<0||targetPos<0)return false;
  selected.move(fromPos,targetPos);
  qsizetype i=0;
  for(auto &n:full)if(settings_.overviewMetrics&favoriteBit(size_t(n)))n=selected[i++];
  settings_.overviewOrder=full;
  if(followKeyboard)overviewPage_=int(targetPos)/std::max(1,overviewRowsPerPage_*overviewCols_);
  syncOverview();
  if(overviewButtons_[from]->isVisible())overviewButtons_[from]->setFocus(followKeyboard?Qt::TabFocusReason:Qt::MouseFocusReason);
  if(onSettingsChanged)onSettingsChanged(settings_);
  return true;
 }
 void dropOverview(size_t from,const QPoint &global){
  const int target=overviewTargetAt(global);clearOverviewDrag();moveOverview(from,target);
 }
 void keyboardOverview(size_t from,Qt::Key key){
  if(!settings_.overviewEnabled||settings_.overviewCollapsed)return;
  const auto selected=orderedSelectedIndices(settings_.overviewMetrics,settings_.overviewOrder);
  const int at=int(selected.indexOf(int(from)));if(at<0)return;
  const int step=key==Qt::Key_Left?-1:key==Qt::Key_Right?1:key==Qt::Key_Up?-std::max(1,overviewCols_):std::max(1,overviewCols_);
  const int target=at+step;if(target>=0&&target<selected.size())moveOverview(from,selected[target],true);
 }
 void layoutOverview(){
  if(!overviewGrid_||!overviewScroll_||!overviewPager_)return;
  const bool tight=width()<340&&settings_.fontPointSize>=17;
  if(headerSubtitle_)headerSubtitle_->setVisible(!tight);
  if(!settings_.overviewEnabled){
   if(overviewDragFrom_>=0)overviewButtons_[size_t(overviewDragFrom_)]->cancelDrag();clearOverviewDrag();
   if(overviewOptions_)overviewOptions_->hide();overviewFrame_->hide();return;
  }
  if(overviewFrame_->isHidden())overviewFrame_->show();
  const bool show=!settings_.overviewCollapsed;
  const int cols=std::clamp((width()-24)/std::max(106,settings_.fontPointSize*8),1,4);
  QVector<QPushButton*> selected;
  const auto order=orderedSelectedIndices(settings_.overviewMetrics,settings_.overviewOrder);
  for(auto n:order)selected.append(overviewButtons_[size_t(n)]);
  // Use the actual styled QPushButton metrics, not an estimated row height.
  // All tiles have exactly two elided lines, measured using their effective
  // font and the platform's button sizeFromContents (+2px rounding guard).
  int rowHeight=34;
  for(auto *b:selected){
   b->ensurePolished();QStyleOptionButton opt;opt.initFrom(b);opt.text=b->text();
   const int twoLines=2*b->fontMetrics().lineSpacing();
   const int styled=b->style()->sizeFromContents(QStyle::CT_PushButton,&opt,QSize(1,twoLines),b).height();
   rowHeight=std::max({rowHeight,styled+2,b->sizeHint().height()+2,twoLines+8});
  }
  if(selected.isEmpty())rowHeight=std::max(rowHeight,overviewEmpty_->sizeHint().height()+2);
  const int gap=overviewGrid_->spacing();
  const int rows=std::max(1,(int(selected.size())+cols-1)/cols);
  // Whole-row pagination is preferable to a partially cut card. With room
  // at normal font sizes show all five defaults; short/high-font docks keep
  // the primary graph area usable and reveal the rest by one clear page
  // control, never a fractional bottom row or an invisible scrollbar.
  const int budget=std::max(48,height()<700?height()*(tight?16:height()<560?23:33)/100:(tight?height()*24/100:height()*42/100));
  const int fullHeight=rows*rowHeight+(rows-1)*gap;
  overviewPager_->ensurePolished();
  const int pagerHeight=std::max(overviewPager_->sizeHint().height(),overviewPager_->minimumSizeHint().height());
  int pageRows=rows;
  // Reserve additional space for native theme frame/layout rounding and
  // the primary pane when the page control is required. Unpaginated default
  // rows retain the same budget: no needless page for the usual five.
  constexpr int pagedLayoutReserve=16;
  if(fullHeight>budget)pageRows=std::clamp((budget-pagerHeight-pagedLayoutReserve+gap)/(rowHeight+gap),1,rows);
  const int pages=std::max(1,(rows+pageRows-1)/pageRows);
  if(cols!=overviewCols_||overviewLaidOut_!=settings_.overviewMetrics||pageRows!=overviewRowsPerPage_)overviewPage_=0;
  overviewPage_=std::clamp(overviewPage_,0,pages-1);overviewPageCount_=pages;
  if(cols!=overviewCols_||overviewLaidOut_!=settings_.overviewMetrics||overviewOrderLaidOut_!=order||pageRows!=overviewRowsPerPage_||overviewShownPage_!=overviewPage_){
   overviewCols_=cols;overviewLaidOut_=settings_.overviewMetrics;overviewOrderLaidOut_=order;overviewRowsPerPage_=pageRows;overviewShownPage_=overviewPage_;
   if(overviewDragFrom_>=0)overviewButtons_[size_t(overviewDragFrom_)]->cancelDrag();clearOverviewDrag();
   for(auto *b:overviewButtons_){overviewGrid_->removeWidget(b);b->hide();}
   for(int c=0;c<4;++c)overviewGrid_->setColumnStretch(c,c<cols?1:0);
   overviewGrid_->removeWidget(overviewEmpty_);overviewEmpty_->setVisible(selected.isEmpty());
   if(selected.isEmpty())overviewGrid_->addWidget(overviewEmpty_,0,0,1,cols);
   else{
    const int first=overviewPage_*pageRows*cols,last=std::min(int(selected.size()),first+pageRows*cols);
    for(int n=first;n<last;++n){auto *b=selected[n];const int pos=n-first;b->show();overviewGrid_->addWidget(b,pos/cols,pos%cols);}
   }
  }
  for(auto *b:selected)if(b->minimumHeight()!=rowHeight||b->maximumHeight()!=rowHeight)b->setFixedHeight(rowHeight);
  const int visibleTiles=selected.isEmpty()?1:std::max(1,std::min(int(selected.size())-overviewPage_*pageRows*cols,pageRows*cols));
  const int shownRows=(visibleTiles+cols-1)/cols;
  const auto gm=overviewGrid_->contentsMargins();
  const int contentHeight=shownRows*rowHeight+(shownRows-1)*gap+gm.top()+gm.bottom();
  overviewGridHost_->setFixedHeight(contentHeight);
  const auto sm=overviewScroll_->contentsMargins();
  const int scrollHeight=contentHeight+sm.top()+sm.bottom()+2*overviewScroll_->frameWidth();
  overviewScroll_->setFixedHeight(scrollHeight);
  overviewScroll_->verticalScrollBar()->setValue(0);
  if(!show&&overviewDragFrom_>=0){overviewButtons_[size_t(overviewDragFrom_)]->cancelDrag();clearOverviewDrag();}
  overviewScroll_->setVisible(show);
  const bool pagerVisible=show&&pages>1;
  overviewPager_->setVisible(pagerVisible);
  overviewPager_->setText(QStringLiteral("%1 / %2 · ").arg(overviewPage_+1).arg(pages)+t("Далее ›"));
  const int actualPagerHeight=std::max(overviewPager_->sizeHint().height(),overviewPager_->minimumSizeHint().height());
  overviewPager_->setFixedHeight(actualPagerHeight);
  overviewPager_->setToolTip(t("Следующая страница целых рядов обзора. После последней страницы — первая."));
  const auto margins=overviewFrame_->layout()->contentsMargins();
  const int headerHeight=std::max({overviewToggle_->sizeHint().height(),overviewToggle_->minimumSizeHint().height(),overviewSelect_->sizeHint().height(),overviewSelect_->minimumSizeHint().height()});
  overviewToggle_->setFixedHeight(headerHeight);overviewSelect_->setFixedHeight(headerHeight);
  const int spacing=overviewFrame_->layout()->spacing();
  const int calculated=margins.top()+margins.bottom()+2+headerHeight+(show?spacing+scrollHeight:0)+(pagerVisible?spacing+actualPagerHeight:0);
  overviewFrame_->layout()->invalidate();
  const int frameHeight=std::max(calculated,overviewFrame_->layout()->totalMinimumSize().height());
  if(overviewFrame_->minimumHeight()!=frameHeight||overviewFrame_->maximumHeight()!=frameHeight)overviewFrame_->setFixedHeight(frameHeight);
  if(show&&isVisible()){updateOverview();queueOverviewRefresh();}
 }
 void queueOverviewRefresh(){
  if(overviewRefreshQueued_||!settings_.overviewEnabled||settings_.overviewCollapsed)return;
  overviewRefreshQueued_=true;QTimer::singleShot(0,this,[this]{overviewRefreshQueued_=false;if(isVisible()&&settings_.overviewEnabled&&!settings_.overviewCollapsed)updateOverview();});
 }
 void updateOverview(){
  if(!overviewScroll_||!settings_.overviewEnabled||settings_.overviewCollapsed||!isVisible())return;
  const Sample *last=samples_.isEmpty()?nullptr:&samples_.last();
  for(size_t n=0;n<favoriteSpecs.size();++n){
   auto *b=overviewButtons_[n];if(b->isHidden())continue;
   const QString key=QString::fromLatin1(favoriteSpecs[n].key);
   const bool disabled=!(visibleMask()&favoriteSpecs[n].group);
   const QString value=disabled?t("н/д"):ui_detail::number(last,key);
   const bool micAlert=key.startsWith("mic_")&&!disabled&&(running_||liveMonitoring_)&&last&&doctor::metric(*last,"mic_clip_active").value_or(0.)>=.5;
   if(b->property("micAlert").toBool()!=micAlert){b->setProperty("micAlert",micAlert);b->style()->unpolish(b);b->style()->polish(b);b->update();}
   const auto name=micAlert?t("ПЕРЕГРУЗ"):overviewName(n);
   const auto fm=b->fontMetrics();QStyleOptionButton opt;opt.initFrom(b);opt.text=b->text();
   const QRect content=b->style()->subElementRect(QStyle::SE_PushButtonContents,&opt,b);
   const int room=std::max(1,content.width()-2);
   const QString display=fm.elidedText(name,Qt::ElideRight,room)+QStringLiteral("\n")+fm.elidedText(value,Qt::ElideRight,room);
   if(b->text()!=display)b->setText(display);
   const QString tooltip=t(favoriteSpecs[n].name)+QStringLiteral(": ")+(disabled?t("Группа сбора отключена."):ui_detail::fullMetric(last,key))+QStringLiteral("\n")+t("Нажмите для перехода к подробностям. Перетащите плитку на другую для изменения порядка. Alt + стрелки — перемещение с клавиатуры.");
   if(b->toolTip()!=tooltip)b->setToolTip(tooltip);
   b->setAccessibleName(t(favoriteSpecs[n].name)+QStringLiteral(": ")+value);
  }
 }
 void syncOverview(){
  {QSignalBlocker b(overviewToggle_);overviewToggle_->setChecked(!settings_.overviewCollapsed);}
  if(showOverview_){QSignalBlocker block(showOverview_);showOverview_->setChecked(settings_.overviewEnabled);}
  overviewToggle_->setArrowType(settings_.overviewCollapsed?Qt::RightArrow:Qt::DownArrow);
  overviewPicker_->setSelection(settings_.overviewMetrics,settings_.overviewOrder);
  layoutOverview();
 }
 void syncMicPicker(){
  if(!micPicker_)return;
  QSignalBlocker block(micPicker_);const auto uuid=settings_.micSourceUuid;
  int index=micPicker_->findData(uuid);
  if(index<0){micPicker_->addItem(t("Сохранённый источник (обновите список)"),uuid);index=micPicker_->count()-1;}
  micPicker_->setCurrentIndex(index);
 }
 void refreshMicChoices(){
  if(!micPicker_||running_||liveMonitoring_||!(settings_.enabledMetrics&MetricAudio))return;
  QSignalBlocker block(micPicker_);micPicker_->clear();micPicker_->addItem(t("Авто (один микрофон)"),QString{});
  if(onMicSources)for(const auto &pair:onMicSources())if(!pair.first.isEmpty()&&micPicker_->findData(pair.first)<0)micPicker_->addItem(pair.second,pair.first);
  syncMicPicker();
 }
 void updateControls(){
  const bool active=running_||liveMonitoring_;
  const bool any=hasAcquisition(settings_);
  start_->setEnabled(!running_&&any);stop_->setEnabled(running_);
  duration_->setEnabled(!running_&&!liveMonitoring_);mode_->setEnabled(!running_&&!liveMonitoring_);
  live_->setEnabled(!running_&&(any||liveMonitoring_||live_->isChecked()));
  const auto locked=t("Остановите наблюдение, чтобы изменить набор и начать с чистых счётчиков.");
  const auto unlocked=t("Выберите группы показателей для следующего наблюдения. Предыдущий отчёт не изменяется.");
  for(auto *check:metricChecks_){check->setEnabled(!active);check->setToolTip(active?locked:unlocked);}
  for(auto *check:{advancedDisk_,advancedCpuFrequency_,advancedVram_}){check->setEnabled(!active);check->setToolTip(active?t("Остановите наблюдение, чтобы изменить сбор дополнительных датчиков."):t("Независимый датчик для следующего наблюдения. Не требуется включать основную группу."));}
  metricDefaults_->setEnabled(!active);
  if(micPicker_)micPicker_->setEnabled(!active&&(settings_.enabledMetrics&MetricAudio));
  if(micRefresh_)micRefresh_->setEnabled(!active&&(settings_.enabledMetrics&MetricAudio));
  if(metricNote_->text()!=(active?locked:unlocked))metricNote_->setText(active?locked:unlocked);
  metricDefaults_->setToolTip(active?locked:t("Включить все девять групп для следующего наблюдения."));
  metricToggle_->setToolTip(active?locked:unlocked);
  compactButton_->setEnabled(true);expandedButton_->setEnabled(true);
  compactPicker_->setToolTip(t("Выбор и порядок графиков не меняют сбор. Графики отключённых групп скрыты."));
  reset_->setEnabled(!running_&&(!samples_.isEmpty()||elapsedMs_>0||totalFindings_>0));
  export_->setEnabled(!samples_.isEmpty());
  start_->setToolTip(!any?t("Выберите хотя бы одну группу или дополнительный датчик."):liveMonitoring_?t("Начать формальный замер. Текущий мониторинг будет завершён после подтверждения."):t("Начать пассивный сбор показателей. Запись и эфир запускаются отдельно, если нужны."));
  reset_->setToolTip(liveMonitoring_?t("Очистить текущую историю мониторинга, не выключая мониторинг."):t("Сбросить текущий отчёт измерения; доступно после остановки."));
  const auto status=running_?t("● ИДЁТ ЗАМЕР"):liveMonitoring_?t("● МОНИТОРИНГ"):liveFinished_?t("○ МОНИТОРИНГ ЗАВЕРШЁН"):t("○ НАБЛЮДЕНИЕ");
  if(runState_->text()!=status)runState_->setText(status);
  const auto statusStyle=QString("color:%1;").arg((running_||liveMonitoring_)?QLatin1String(palette_.accent):QLatin1String(palette_.muted));
  if(runState_->styleSheet()!=statusStyle)runState_->setStyleSheet(statusStyle);
  updateCollapsedSummary();
 }
 void stopCardDragScroll(){cardDragScroll_.stop();}
 int expandedTargetAt(QPoint global)const{
  if(settings_.compact||!scroll_)return -1;const auto *vp=scroll_->viewport();const QPoint p=vp->mapFromGlobal(global);if(!vp->rect().contains(p))return -1;
  int best=-1,dist=std::numeric_limits<int>::max(),centerDist=dist;const int margin=metricGrid_?std::max(3,metricGrid_->spacing()+2):6;
  for(size_t n=0;n<cards_.size();++n){auto *card=cards_[n];if(!card||!card->isVisible())continue;const QRect r(card->mapTo(vp,QPoint()),card->size());if(!r.intersects(vp->rect()))continue;if(r.contains(p))return int(n);if(!r.adjusted(-margin,-margin,margin,margin).contains(p))continue;const int dx=std::max({r.left()-p.x(),p.x()-r.right(),0}),dy=std::max({r.top()-p.y(),p.y()-r.bottom(),0});const int d=dx*dx+dy*dy,c=(r.center()-p).manhattanLength();if(d<dist||(d==dist&&c<centerDist)){best=int(n);dist=d;centerDist=c;}}
  return best;
 }
 void markExpandedDragTarget(int target){if(target==expandedDropTarget_)return;const QColor accent(palette_.accent);if(expandedDropTarget_>=0)cards_[size_t(expandedDropTarget_)]->setCompactDragFeedback(expandedDropTarget_==expandedDragFrom_,false,accent);expandedDropTarget_=target;if(target>=0)cards_[size_t(target)]->setCompactDragFeedback(target==expandedDragFrom_,target!=expandedDragFrom_,accent);}
 void clearExpandedDrag(){const QColor accent(palette_.accent);if(expandedDropTarget_>=0)cards_[size_t(expandedDropTarget_)]->setCompactDragFeedback(false,false,accent);if(expandedDragFrom_>=0)cards_[size_t(expandedDragFrom_)]->setCompactDragFeedback(false,false,accent);expandedDragFrom_=expandedDropTarget_=-1;if(compactDragGhost_)compactDragGhost_->hide();stopCardDragScroll();}
 void updateExpandedDragPreview(QPoint global){if(expandedDragFrom_<0||!compactDragGhost_||!scroll_)return;const int target=expandedTargetAt(global);markExpandedDragTarget(target==expandedDragFrom_?-1:target);const auto *vp=scroll_->viewport();const auto p=vp->mapFromGlobal(global);if(!vp->rect().contains(p)){compactDragGhost_->hide();return;}const auto size=compactDragGhost_->size();compactDragGhost_->move(std::clamp(p.x()+10,0,std::max(0,vp->width()-size.width())),std::clamp(p.y()+10,0,std::max(0,vp->height()-size.height())));compactDragGhost_->show();compactDragGhost_->raise();}
 void previewExpandedDrag(size_t from,const QPoint &global){
  if(settings_.compact||!cards_[from]->isVisible()||!compactDragGhost_)return;
  if(expandedDragFrom_!=int(from)){clearExpandedDrag();expandedDragFrom_=int(from);auto *card=cards_[from];const auto src=card->grab();const QSize logical=(card->size()*.72).scaled(QSize(std::max(1,scroll_->viewport()->width()*3/4),std::max(1,scroll_->viewport()->height()/2)),Qt::KeepAspectRatio);QPixmap pm(logical);pm.fill(Qt::transparent);{QPainter painter(&pm);painter.setOpacity(.80);painter.setRenderHint(QPainter::SmoothPixmapTransform);painter.drawPixmap(pm.rect(),src);}compactDragGhost_->setPixmap(pm);compactDragGhost_->setFixedSize(logical);card->setCompactDragFeedback(true,false,QColor(palette_.accent));}
  cardDragPoint_=global;updateExpandedDragPreview(global);if(!cardDragScroll_.isActive())cardDragScroll_.start(40);
 }
 void cardDragScrollStep(){
  if(!scroll_||!isVisible()||(settings_.compact?compactDragFrom_<0:expandedDragFrom_<0)){if(settings_.compact)clearCompactDrag();else clearExpandedDrag();return;}
  auto *vp=scroll_->viewport();const auto p=vp->mapFromGlobal(cardDragPoint_);
  if(p.x()<0||p.x()>=vp->width())return;
  const int margin=std::min(44,std::max(16,vp->height()/5));
  auto *bar=scroll_->verticalScrollBar();
  if(p.y()<margin)bar->setValue(bar->value()-std::clamp(margin-p.y(),8,32));
  else if(p.y()>vp->height()-margin)bar->setValue(bar->value()+std::clamp(p.y()-(vp->height()-margin),8,32));
  if(settings_.compact&&compactDragFrom_>=0)updateCompactDragPreview(cardDragPoint_);else if(!settings_.compact&&expandedDragFrom_>=0)updateExpandedDragPreview(cardDragPoint_);
 }
 void moveExpandedGroup(int from,int target,bool keyboard=false){
  if(settings_.compact||from==target||from<0||target<0||from>=int(cards_.size())||target>=int(cards_.size()))return;
  auto full=normalizeGroupOrder(settings_.expandedOrder);
  const auto mask=visibleMask();
  auto selected=orderedSelectedGroups(mask,full);
  const auto old=selected.indexOf(from),dest=selected.indexOf(target);
  if(old<0||dest<0)return;
  selected.move(old,dest);qsizetype i=0;
  for(auto &n:full)if(mask&metricBits_[size_t(n)])n=selected[i++];
  settings_.expandedOrder=full;
  const int previousScroll=scroll_->verticalScrollBar()->value();
  reflow();
  if(cards_[size_t(from)]->isVisible()){
   auto *handle=cards_[size_t(from)]->dragHandle();handle->setFocus(Qt::OtherFocusReason);
   scroll_->verticalScrollBar()->setValue(previousScroll);
   scroll_->ensureWidgetVisible(handle,0,8);
   // Hiding/readding the focused card may make QScrollArea advance focus
   // before its new layout settles. Restore the moved grip, not a random
   // lower card; pointer and keyboard reorders both remain usable.
   QTimer::singleShot(0,this,[this,handle,keyboard,previousScroll]{
    if(settings_.compact||!handle->isVisible())return;
    if(!keyboard)scroll_->verticalScrollBar()->setValue(previousScroll);
    scroll_->ensureWidgetVisible(handle,0,8);
   });
  }
  if(onSettingsChanged)onSettingsChanged(settings_);
 }
 void dropExpandedGroup(int from,const QPoint &global){const int target=expandedTargetAt(global);clearExpandedDrag();moveExpandedGroup(from,target);}
 void keyboardExpandedGroup(int from,int delta){
  if(settings_.compact)return;
  auto selected=orderedSelectedGroups(visibleMask(),settings_.expandedOrder);
  const auto pos=selected.indexOf(from);
  if(pos>=0&&pos+delta>=0&&pos+delta<selected.size())moveExpandedGroup(from,selected[pos+delta],true);
 }
 quint64 visibleCompactOrderMask()const{quint64 mask=0;for(size_t n=0;n<favoriteSpecs.size();++n)if((settings_.compactMetrics&favoriteBit(n))&&(visibleMask()&favoriteSpecs[n].group))mask|=favoriteBit(n);return mask;}
 int compactTargetAt(QPoint global)const{
  if(!settings_.compact||!scroll_)return -1;const auto *vp=scroll_->viewport();const QPoint p=vp->mapFromGlobal(global);if(!vp->rect().contains(p))return -1;
  int best=-1,dist=std::numeric_limits<int>::max(),centerDist=dist;const int margin=metricGrid_?std::max(3,metricGrid_->spacing()+2):6;
  for(size_t n=0;n<individual_.size();++n){auto *card=individual_[n];if(!card||!card->isVisible())continue;const QRect r(card->mapTo(vp,QPoint()),card->size());if(!r.intersects(vp->rect()))continue;if(r.contains(p))return int(n);if(!r.adjusted(-margin,-margin,margin,margin).contains(p))continue;const int dx=std::max({r.left()-p.x(),p.x()-r.right(),0}),dy=std::max({r.top()-p.y(),p.y()-r.bottom(),0});const int d=dx*dx+dy*dy,c=(r.center()-p).manhattanLength();if(d<dist||(d==dist&&c<centerDist)){best=int(n);dist=d;centerDist=c;}}
  return best;
 }
 void markCompactDragTarget(int target){
  if(target==compactDropTarget_)return;const QColor accent(palette_.accent);
  if(compactDropTarget_>=0&&individual_[size_t(compactDropTarget_)])individual_[size_t(compactDropTarget_)]->setCompactDragFeedback(compactDropTarget_==compactDragFrom_,false,accent);
  compactDropTarget_=target;if(target>=0&&individual_[size_t(target)])individual_[size_t(target)]->setCompactDragFeedback(target==compactDragFrom_,target!=compactDragFrom_,accent);
 }
 void clearCompactDrag(){
  const QColor accent(palette_.accent);if(compactDropTarget_>=0&&individual_[size_t(compactDropTarget_)])individual_[size_t(compactDropTarget_)]->setCompactDragFeedback(false,false,accent);if(compactDragFrom_>=0&&individual_[size_t(compactDragFrom_)])individual_[size_t(compactDragFrom_)]->setCompactDragFeedback(false,false,accent);compactDragFrom_=compactDropTarget_=-1;if(compactDragGhost_)compactDragGhost_->hide();stopCardDragScroll();
 }
 void updateCompactDragPreview(const QPoint &global){
  if(compactDragFrom_<0||!compactDragGhost_||!scroll_)return;const int target=compactTargetAt(global);markCompactDragTarget(target==compactDragFrom_?-1:target);const auto *vp=scroll_->viewport();const QPoint p=vp->mapFromGlobal(global);if(!vp->rect().contains(p)){compactDragGhost_->hide();return;}const auto size=compactDragGhost_->size();compactDragGhost_->move(std::clamp(p.x()+10,0,std::max(0,vp->width()-size.width())),std::clamp(p.y()+10,0,std::max(0,vp->height()-size.height())));compactDragGhost_->show();compactDragGhost_->raise();
 }
 void previewCompactDrag(size_t from,const QPoint &global){
  if(!settings_.compact||!individual_[from]||!individual_[from]->isVisible()||!compactDragGhost_)return;
  if(compactDragFrom_!=int(from)){clearCompactDrag();compactDragFrom_=int(from);auto *card=individual_[from];const auto src=card->grab();const QSize logical=card->size()*0.72;QPixmap pm(logical);pm.fill(Qt::transparent);{QPainter painter(&pm);painter.setOpacity(.80);painter.setRenderHint(QPainter::SmoothPixmapTransform);painter.drawPixmap(pm.rect(),src);}compactDragGhost_->setPixmap(pm);compactDragGhost_->setFixedSize(logical);card->setCompactDragFeedback(true,false,QColor(palette_.accent));}
  cardDragPoint_=global;updateCompactDragPreview(global);if(!cardDragScroll_.isActive())cardDragScroll_.start(40);
 }
 void moveCompactGraph(int from,int target,bool keyboard=false){
  if(!settings_.compact||from<0||target<0||from==target||from>=int(individual_.size())||target>=int(individual_.size()))return;
  const auto mask=visibleCompactOrderMask();auto full=normalizeMetricOrder(settings_.compactOrder,true);auto visible=orderedSelectedIndices(mask,full);const auto old=visible.indexOf(from),dest=visible.indexOf(target);if(old<0||dest<0)return;visible.move(old,dest);qsizetype i=0;for(auto &slot:full)if(mask&favoriteBit(size_t(slot)))slot=visible[i++];settings_.compactOrder=full;compactPicker_->setSelection(settings_.compactMetrics,settings_.compactOrder);
  const int previousScroll=scroll_->verticalScrollBar()->value();reflow();
  if(individual_[size_t(from)]&&individual_[size_t(from)]->isVisible()){auto *handle=individual_[size_t(from)]->compactDragHandle();handle->setFocus(keyboard?Qt::TabFocusReason:Qt::OtherFocusReason);if(!keyboard)scroll_->verticalScrollBar()->setValue(previousScroll);scroll_->ensureWidgetVisible(handle,0,8);QTimer::singleShot(0,this,[this,handle,keyboard,previousScroll]{if(!settings_.compact||!handle->isVisible())return;if(!keyboard)scroll_->verticalScrollBar()->setValue(previousScroll);scroll_->ensureWidgetVisible(handle,0,8);});}
  if(onSettingsChanged)onSettingsChanged(settings_);
 }
 void dropCompactGraph(size_t from,QPoint global){const int target=compactTargetAt(global);clearCompactDrag();moveCompactGraph(int(from),target);}
 void keyboardCompactGraph(size_t from,int delta){if(!settings_.compact)return;const auto visible=orderedSelectedIndices(visibleCompactOrderMask(),settings_.compactOrder);const auto pos=visible.indexOf(int(from));if(pos>=0&&pos+delta>=0&&pos+delta<visible.size())moveCompactGraph(int(from),visible[pos+delta],true);}
 bool compactCohortQueued_=false;
 void alignCompactCohort(){
  if(!settings_.compact)return;const auto mask=visibleCompactOrderMask();ui_detail::CompactCohortHeights common;QVector<ui_detail::MetricCard*> visible;
  for(int n:orderedSelectedIndices(mask,settings_.compactOrder)){auto *card=individual_[size_t(n)];if(card&&!card->isHidden()&&card->isCompact()){common.include(card->compactIntrinsicHeights());visible.append(card);}}
  for(auto *card:visible)card->setCompactCohortHeights(common);
 }
 void queueCompactCohort(){if(compactCohortQueued_)return;compactCohortQueued_=true;QTimer::singleShot(0,this,[this]{compactCohortQueued_=false;alignCompactCohort();});}
 void wireCompactDrag(ui_detail::MetricCard *card,size_t n){card->onCompactIntrinsicChanged=[this]{queueCompactCohort();};auto *handle=card->compactDragHandle();handle->onDragMove=[this,n](QPoint p){previewCompactDrag(n,p);};handle->onDropped=[this,n](QPoint p){dropCompactGraph(n,p);};handle->onCancelled=[this]{clearCompactDrag();};handle->onKeyboardMove=[this,n](int dir){keyboardCompactGraph(n,dir);};}
 void reflow(){
  // Move the existing cards; never recreate them on resizing.
  if(!scroll_||!metricGrid_||!cards_[0])return;queueCompactCohort();
    // If the host's previous minimum layout prevented the requested short
  // resize, the actual viewport is a more reliable pressure indicator.
  // Hysteresis prevents moving controls back simply because scrolling has
  // freed space; normal tall docks still keep the pinned controls.
  if(mainLayout_)mainLayout_->activate();
  const bool shortViewport=!settings_.controlsCollapsed&&this->width()<340&&
      ((!controlsInScroll_&&scroll_->viewport()->height()<180)||
       (controlsInScroll_&&this->height()<800));
  const bool scrollControls=shortViewport||(settings_.fontPointSize>=17&&this->width()<440)||
    (settings_.fontPointSize>=14&&this->height()<700&&this->width()<340)||
    (this->height()<560&&this->width()<340)||
    (!settings_.controlsCollapsed&&this->height()<680&&this->width()<340);
  if(controls_&&mainLayout_&&bodyLayout_&&scrollControls!=controlsInScroll_){
   controlsInScroll_=scrollControls;
   if(scrollControls){mainLayout_->removeWidget(controls_);bodyLayout_->insertWidget(0,controls_);}
   else{bodyLayout_->removeWidget(controls_);mainLayout_->insertWidget(3,controls_);}
   controls_->show();
  }
  layoutOverview();
  const int width=scroll_->viewport()->width();
  // Estimate usable widths from the root, never the previous (possibly stale)
  // child geometry. Allow the vertical scrollbar and focus-border rounding.
  const int rootRoom=std::max(1,this->width()-mainLayout_->contentsMargins().left()-mainLayout_->contentsMargins().right());
  const int scrollRoom=std::max(1,rootRoom-14);
  const int controlRoom=std::max(1,(controlsInScroll_?scrollRoom:rootRoom)-22);
  const int viewRoom=std::max(1,scrollRoom-2);
  auto toolText=[&](QToolButton *w,const char *full,const char *shortName,int room){
   if(!w)return;const auto whole=t(full);const auto shortText=t(shortName);
   const QString shown=ui_detail::controlInkWidth(w->font(),whole,true)+42<=room?whole:shortText;
   if(w->accessibleName().isEmpty())w->setAccessibleName(whole);
   if(w->text()!=shown)w->setText(shown);
  };
  toolText(controlsToggle_,"Управление тестом","Управление",controlRoom);
  toolText(metricToggle_,"Показатели мониторинга","Показатели",viewRoom);
  toolText(advancedToggle_,"Расширенные датчики","Датчики",viewRoom);
  toolText(allToggle_,"Все показатели и причины н/д","Все данные",viewRoom);
  toolText(findChild<QToolButton*>("doctorAttentionOptions"),"Локальные предупреждения","Сигналы",std::max(1,viewRoom-20));
  // Checkbox caption is intentionally shorter only when the complete phrase
  // would otherwise break at "времени". Accessible name/tooltip remain full.
  if(liveLabel_){const auto full=t("Мониторинг в реальном времени");const auto brief=t("Онлайн-мониторинг");const int room=controlRoom-27;
   const QString shown=ui_detail::controlInkWidth(liveLabel_->font(),full)+4<=room?full:ui_detail::controlInkWidth(liveLabel_->font(),brief)+4<=room?brief:t("Мониторинг");
   if(liveLabel_->text()!=shown)liveLabel_->setText(shown);
  }
  auto shortPush=[&](QPushButton *w,const char *full,const char *brief,const char *tiny,int room){
   if(!w)return;const auto whole=t(full),shortName=t(brief),tinyName=t(tiny);
   if(w->accessibleName().isEmpty())w->setAccessibleName(whole);
   if(w->toolTip().isEmpty())w->setToolTip(whole);
   const QString shown=ui_detail::pushWidth(w,whole)<=room?whole:ui_detail::pushWidth(w,shortName)<=room?shortName:tinyName;
   if(w->text()!=shown)w->setText(shown);
  };
  const int settingsRoom=std::max(1,viewRoom-22);
  // Long theme captions have a recognizable short form only in narrow
  // fields. Preserve their original names in popup tooltips and stable IDs.
  const std::array<std::pair<const char*,const char*>,10> themeNames={{{"Тёмная бирюза","Бирюза"},{"Графит","Графит"},{"Светлая","Светлая"},{"Синяя","Синяя"},{"Янтарная","Янтарь"},{"Фиолетовая","Фиолет"},{"Изумруд","Изумруд"},{"Новогодняя","Праздник"},{"Обсидиан","Обсидиан"},{"Арктика","Арктика"}}};
  for(int n=0;n<theme_->count()&&n<int(themeNames.size());++n){
   const auto full=t(themeNames[size_t(n)].first),brief=t(themeNames[size_t(n)].second);
   const QString shown=ui_detail::controlInkWidth(theme_->font(),full)+58<=settingsRoom?full:brief;
   if(theme_->itemData(n,Qt::ToolTipRole).toString()!=full)theme_->setItemData(n,full,Qt::ToolTipRole);
   if(theme_->itemText(n)!=shown)theme_->setItemText(n,shown);
  }
  shortPush(incidentOpen_,"Последний разбор","Разбор сбоя","Разбор",settingsRoom);
  shortPush(defaultAppearance_,"По умолчанию","Сброс вида","Сброс",settingsRoom);
  shortPush(findChild<QPushButton*>("doctorPopoutSelected"),"Вынести выбранные","Вынести графики","Вынести",viewRoom);
  shortPush(findChild<QPushButton*>("doctorOpenPopout"),"Выносное окно","Выносное окно","Окно",settingsRoom);
  shortPush(findChild<QPushButton*>("doctorOverviewDefaults"),"Стандартный обзор","Сброс обзора","Сброс",settingsRoom);
  shortPush(micRefresh_,"Обновить список микрофонов","Обновить микрофоны","Обновить",settingsRoom);
  shortPush(findChild<QPushButton*>("doctorCompactMetricsDefaults"),"Стандартные графики","Сброс графиков","Сбросить",settingsRoom);
  const int want=width>=(settings_.compact?360+std::max(0,settings_.fontPointSize-10)*24:540)?2:1;
  if(selectorGrid_&&buttonGrid_&&viewGrid_){
   const int durationNeed=std::max(ui_detail::comboWidth(duration_),ui_detail::controlInkWidth(durationLabel_->font(),durationLabel_->text())+4);
   const int modeNeed=std::max(ui_detail::comboWidth(mode_),ui_detail::controlInkWidth(modeLabel_->font(),t("Режим"))+4);
   const bool selectorsStack=durationNeed+modeNeed+selectorGrid_->horizontalSpacing()>controlRoom;
   const int aNeed=ui_detail::pushWidth(start_,start_->text()),bNeed=ui_detail::pushWidth(stop_,stop_->text()),cNeed=ui_detail::pushWidth(reset_,reset_->text()),dNeed=ui_detail::pushWidth(export_,export_->text());
   const int gap=buttonGrid_->horizontalSpacing();int leftNeed=std::max(aNeed,cNeed),rightNeed=std::max(bNeed,dNeed);
   int buttonMode=0; // 0=both paired, 1=first paired, 2=last paired, 3=full rows.
   if(leftNeed+rightNeed+gap>controlRoom){
    if(aNeed+bNeed+gap<=controlRoom){buttonMode=1;leftNeed=aNeed;rightNeed=bNeed;}
    else if(cNeed+dNeed+gap<=controlRoom){buttonMode=2;leftNeed=cNeed;rightNeed=dNeed;}
    else buttonMode=3;
   }
   const int compactNeed=ui_detail::pushWidth(compactButton_,compactButton_->text()),expandedNeed=ui_detail::pushWidth(expandedButton_,expandedButton_->text());
   const bool viewStack=compactNeed+expandedNeed+viewGrid_->horizontalSpacing()>viewRoom;
   const bool first=!controlsLaidOut_;controlsLaidOut_=true;
   const auto caption=selectorsStack||ui_detail::controlInkWidth(modeLabel_->font(),t("Режим наблюдения"))+4<=modeNeed?t("Режим наблюдения"):t("Режим");
   modeLabel_->setAccessibleName(t("Режим наблюдения"));modeLabel_->setToolTip(t("Режим наблюдения"));
   if(modeLabel_->text()!=caption)modeLabel_->setText(caption);
   if(first||selectorsStack!=stackedSelectors_){
    stackedSelectors_=selectorsStack;
    for(auto *w:{static_cast<QWidget*>(durationLabel_),static_cast<QWidget*>(modeLabel_),static_cast<QWidget*>(duration_),static_cast<QWidget*>(mode_)})selectorGrid_->removeWidget(w);
    if(selectorsStack){selectorGrid_->addWidget(durationLabel_,0,0);selectorGrid_->addWidget(duration_,1,0);selectorGrid_->addWidget(modeLabel_,2,0);selectorGrid_->addWidget(mode_,3,0);}
    else{selectorGrid_->addWidget(durationLabel_,0,0);selectorGrid_->addWidget(modeLabel_,0,1);selectorGrid_->addWidget(duration_,1,0);selectorGrid_->addWidget(mode_,1,1);}
   }
   selectorGrid_->setColumnStretch(0,selectorsStack?1:durationNeed);selectorGrid_->setColumnStretch(1,selectorsStack?0:modeNeed);
   if(first||buttonMode!=buttonLayoutMode_){
    buttonLayoutMode_=buttonMode;for(auto *w:{start_,stop_,reset_,export_})buttonGrid_->removeWidget(w);
    int row=0;
    if(buttonMode==0||buttonMode==1){buttonGrid_->addWidget(start_,row,0);buttonGrid_->addWidget(stop_,row++,1);}
    else{buttonGrid_->addWidget(start_,row++,0,1,2);buttonGrid_->addWidget(stop_,row++,0,1,2);}
    if(buttonMode==0||buttonMode==2){buttonGrid_->addWidget(reset_,row,0);buttonGrid_->addWidget(export_,row,1);}
    else{buttonGrid_->addWidget(reset_,row++,0,1,2);buttonGrid_->addWidget(export_,row,0,1,2);}
   }
   buttonGrid_->setColumnStretch(0,buttonMode==3?1:leftNeed);buttonGrid_->setColumnStretch(1,buttonMode==3?0:rightNeed);
   if(first||viewStack!=stackedView_){
    stackedView_=viewStack;viewGrid_->removeWidget(compactButton_);viewGrid_->removeWidget(expandedButton_);
    viewGrid_->addWidget(compactButton_,0,0);viewGrid_->addWidget(expandedButton_,viewStack?1:0,viewStack?0:1);
   }
   viewGrid_->setColumnStretch(0,viewStack?1:compactNeed);viewGrid_->setColumnStretch(1,viewStack?0:expandedNeed);
  }
  if(!findingLabels_.isEmpty())refreshFindingValues();
  const auto mask=visibleMask();
  if(auto *button=findChild<QPushButton*>("doctorPopoutSelected"))button->setEnabled(ui_detail::selectedPopoutSnapshot(settings_,mask,bitKey()).mask!=0);
  int count=0;if(settings_.compact){for(size_t n=0;n<favoriteSpecs.size();++n)if((settings_.compactMetrics&favoriteBit(n))&&(mask&favoriteSpecs[n].group))++count;}
  else count=std::count_if(metricBits_.begin(),metricBits_.end(),[mask](quint32 bit){return (mask&bit)!=0;});
  const int gridCols=std::min(want,std::max(1,count));
  // Only expanded cards have a width cap. QVBoxLayout centers a child
  // with a constrained maximum; the inner grid retains its normal 6px gap.
  const int hostMax=settings_.compact?QWIDGETSIZE_MAX:gridCols*290+(gridCols-1)*metricGrid_->spacing();
  if(metricHost_->maximumWidth()!=hostMax)metricHost_->setMaximumWidth(hostMax);
  if(gridCols==columns_&&mask==laidOutMask_&&laidOutCompact_==settings_.compact&&laidOutCompactMetrics_==settings_.compactMetrics&&laidOutCompactOrder_==settings_.compactOrder&&laidOutExpandedOrder_==settings_.expandedOrder)return;
  columns_=gridCols;laidOutMask_=mask;laidOutCompact_=settings_.compact;laidOutCompactMetrics_=settings_.compactMetrics;laidOutCompactOrder_=settings_.compactOrder;laidOutExpandedOrder_=settings_.expandedOrder;clearCompactDrag();clearExpandedDrag();stopCardDragScroll();
  for(auto *c:individual_)if(c){metricGrid_->removeWidget(c);c->hide();}
  for(auto *c:cards_)metricGrid_->removeWidget(c);
  metricGrid_->setColumnStretch(0,1);metricGrid_->setColumnStretch(1,gridCols==2?1:0);
  int pos=0;
  if(settings_.compact){
   for(int n:orderedSelectedIndices(settings_.compactMetrics,settings_.compactOrder)){
    if(!(settings_.compactMetrics&favoriteBit(n))||!(mask&favoriteSpecs[n].group))continue;
    auto *&card=individual_[n];if(!card){
     const auto group=std::find(metricBits_.begin(),metricBits_.end(),favoriteSpecs[n].group)-metricBits_.begin();
     card=new ui_detail::MetricCard(t(favoriteSpecs[n].name),QColor(palette_.metric[group]),t("Отдельный график выбранного показателя; до 120 секунд истории."),metricHost_);wireInspector(card);wireCompactDrag(card,size_t(n));
     card->setDoctorFont(resolvedFont_);card->setAppearance(QColor(palette_.metric[group]),QColor(palette_.grid),QColor(palette_.muted),std::max(10,appliedSize_),QColor(palette_.critical));
    }
    card->setCompactMetricKey(QString::fromLatin1(favoriteSpecs[n].key));card->setCompact(true);const auto shortName=ui_detail::shortObservedFrameName(QString::fromLatin1(favoriteSpecs[n].key));card->setMetricTitle(shortName.isEmpty()?t(favoriteSpecs[n].name):shortName);card->setProperty("doctorMetricKey",QString::fromLatin1(favoriteSpecs[n].key));
    card->show();metricGrid_->addWidget(card,pos/gridCols,pos%gridCols,Qt::AlignTop);++pos;
   }
  }else{
   for(size_t i=0;i<cards_.size();++i){
    cards_[i]->setCompact(false);cards_[i]->setMetricTitle({});cards_[i]->setVisible((mask&metricBits_[i])!=0);
   }
   for(int i:orderedSelectedGroups(mask,settings_.expandedOrder)){
    metricGrid_->addWidget(cards_[size_t(i)],pos/gridCols,pos%gridCols,Qt::AlignTop);++pos;
   }
  }
  metricHost_->setVisible(pos!=0);metricEmpty_->setVisible(pos==0);
  metricEmpty_->setText(mask==0?(advancedEnabled()?t("Основные графики отключены. Дополнительные датчики отображаются в расширенном режиме."):t("Показатели выключены. Выберите группу или дополнительный датчик в настройках мониторинга.")):t("Нет выбранных графиков из активных групп. Откройте настройки компактного вида."));
  if(compactOptionsToggle_)compactOptionsToggle_->setVisible(settings_.compact);
  if(compactOptions_)compactOptions_->setVisible(settings_.compact&&compactOptionsToggle_->isChecked());
 }
 QString bitKey()const{
  if(measuredMode_=="record")return QStringLiteral("record_bitrate_kbps");
  // Live observes OBS, so show the actual record output if no streaming
  // output is present, without changing the saved formal-test mode.
  if((liveMonitoring_||liveFinished_)&&!samples_.isEmpty()&&!doctor::metric(samples_.last(),"bitrate_kbps")&&doctor::metric(samples_.last(),"record_bitrate_kbps"))return QStringLiteral("record_bitrate_kbps");
  return QStringLiteral("bitrate_kbps");
 }
 bool sufficient(int &valid)const{
  valid=0;if(samples_.isEmpty())return false;
  qint64 first=-1,last=-1;bool current=false;
  for(int n=0;n<samples_.size();++n){
   const auto &s=samples_[n];
   // Require real FPS plus an independent render or ЦП measure. Output
   // modes also require their actual active output measurement.
   const bool usable=sampleUsable(s,measuredMask_,measuredMode_);if(n==samples_.size()-1)current=usable;
   if(!usable)continue;
   if(first<0)first=s.elapsedMs;
   last=s.elapsedMs;++valid;
  }
  return current&&valid>=10&&last-first>=9000;
 }
 void setOverallColor(const char *color){const auto style=QString("color:%1;").arg(QLatin1String(color));if(overall_->styleSheet()!=style)overall_->setStyleSheet(style);}
 void updateOverall(){
  int valid=0;const bool ok=sufficient(valid);
  QString suffix=t("Доступных выборок: ")+QString::number(valid)+QStringLiteral(" / ")+QString::number(samples_.size());
  const QString mode=(liveMonitoring_||liveFinished_)?t("Мониторинг OBS"):modeLabel(measuredMode_);
  if(visibleMask()==0){
   if(advancedEnabled()){overall_->setText(t("Дополнительные датчики"));setOverallColor(palette_.accent);coverage_->setText(t("Основные диагностические группы отключены. Выбранные дополнительные датчики доступны в расширенном режиме. Общая оценка стабильности недоступна.")+QStringLiteral(" · ")+t("Выборок: ")+QString::number(samples_.size()));coverage_->setToolTip(coverage_->text());updateCollapsedSummary();return;}
   overall_->setText(t("Показатели отключены"));setOverallColor(palette_.warning);coverage_->setText(samples_.isEmpty()?t("Выберите хотя бы одну группу для нового наблюдения."):t("Новый набор пуст. Предыдущий отчёт сохранён; его можно экспортировать."));coverage_->setToolTip(coverage_->text());updateCollapsedSummary();return;
  }
  if(!ok){
   overall_->setText(t("Недостаточно данных"));setOverallColor(critical_?palette_.critical:palette_.warning);
   if(metricEnabled(measuredMask_,MetricBitrate)&&(measuredMode_=="record"||measuredMode_=="stream"))suffix+=t(" · нужен активный выход в выбранном режиме");
   suffix+=t(" · минимум 10 пригодных выборок за ≥9 с.");
   if(critical_||warning_)suffix+=t(" · уже обнаружено сигналов: критичных ")+QString::number(critical_)+t(", предупреждений ")+QString::number(warning_)+QStringLiteral(".");
  }else if(critical_){overall_->setText(t("Обнаружены критические сигналы"));setOverallColor(palette_.critical);}
  else if(warning_){overall_->setText(t("Есть предупреждения"));setOverallColor(palette_.warning);}
  else {overall_->setText(t("Нет обнаруженных проблем"));setOverallColor(palette_.accent);}
  if(ok)suffix+=t(" · только доступные показатели; это не гарантия стабильности.");
  const auto sessionMask=samples_.isEmpty()&&!running_&&!liveMonitoring_?settings_.enabledMetrics:measuredMask_;
  const int measured=samples_.isEmpty()?0:measuredMetricCount(samples_.last(),sessionMask,measuredMode_);
  suffix+=t(" · измерено групп: ")+QString::number(measured)+QStringLiteral(" / ")+QString::number(selectedMetricCount(sessionMask));
  if(!samples_.isEmpty()&&!running_&&!liveMonitoring_&&settings_.enabledMetrics!=measuredMask_)suffix+=t(" · предыдущий отчёт; новый набор применяется при старте.");
  coverage_->setText(mode+QStringLiteral(" · ")+suffix);coverage_->setToolTip(coverage_->text());updateCollapsedSummary();
 }
 bool advancedEnabled()const{return settings_.advancedDiskEnabled||settings_.advancedCpuFrequencyEnabled||settings_.advancedVramEnabled;}
 static QVector<int> advancedIndices(const Sample *sample,const QRegularExpression &pattern){
  QVector<int> result;if(!sample)return result;QSet<int> seen;
  auto scan=[&](const QJsonObject &obj){for(auto it=obj.constBegin();it!=obj.constEnd();++it){const auto m=pattern.match(it.key());if(!m.hasMatch())continue;bool ok=false;const int n=m.captured(1).toInt(&ok);if(ok&&n>=0&&n<256)seen.insert(n);}};
  scan(sample->values);scan(sample->unavailable);for(int n:seen)result.append(n);std::sort(result.begin(),result.end());if(result.size()>32)result.resize(32);return result;
 }
 QString advancedValue(const Sample *sample,const QString &key,const QString &unit,int digits,bool gib=false)const{
  const auto raw=sample?doctor::metric(*sample,key):std::optional<double>{};
  if(raw&&*raw>=0.&&(!key.endsWith("_pct")||*raw<=100.)){
   const auto shown=gib?giBToGB(*raw):*raw;if(std::isfinite(shown))return fmt(shown,digits)+QStringLiteral(" ")+unit;
  }
  return t("н/д — ")+ui_detail::missing(sample,key);
 }
 QString missingProvider(const Sample *sample,std::initializer_list<const char*> keys)const{
  if(!sample)return t("н/д — ещё нет выборок");
  for(const char *key:keys){const auto reason=sample->unavailable.value(QLatin1String(key)).toString().trimmed();if(!reason.isEmpty())return t("н/д — ")+ui_detail::missing(sample,QLatin1String(key));}
  return t("н/д — нет данных этого датчика в текущей выборке. Возможна неподдерживаемая система или датчик не собирался в этом сеансе.");
 }
 void updateAdvancedUi(){
  if(!advancedHost_||!advancedToggle_)return;
  const bool any=advancedEnabled(),available=any&&!settings_.compact;
  advancedToggle_->setVisible(available);advancedToggle_->setArrowType(advancedToggle_->isChecked()?Qt::DownArrow:Qt::RightArrow);advancedHost_->setVisible(available&&advancedToggle_->isChecked());
  if(metricEmpty_&&visibleMask()==0)metricEmpty_->setText(any?t("Основные графики отключены. Дополнительные датчики отображаются в расширенном режиме."):t("Показатели выключены. Выберите группу или дополнительный датчик в настройках мониторинга."));
  if(!available||!advancedToggle_->isChecked()||!isVisible())return;
  const Sample *last=samples_.isEmpty()?nullptr:&samples_.last();
  const std::array<bool,3> enabled={settings_.advancedDiskEnabled,settings_.advancedCpuFrequencyEnabled,settings_.advancedVramEnabled};
  for(size_t n=0;n<enabled.size();++n)advancedSections_[n]->setVisible(enabled[n]);
  const auto put=[&](size_t n,const QString &text){if(advancedValues_[n]->text()!=text){advancedValues_[n]->setText(text);advancedValues_[n]->setToolTip(text);}};
  if(enabled[0]){
   static const QRegularExpression pattern(QStringLiteral("^disk_(\\d+)_(?:read|write)_mbps$"));const auto indices=advancedIndices(last,pattern);QStringList rows;
   for(int n:indices){const auto base=QStringLiteral("disk_%1_").arg(n);rows<<t("Диск ")+QString::number(n)+QStringLiteral("\n")+t("Чтение: ")+advancedValue(last,base+"read_mbps",t("МБ/с"),2)+QStringLiteral(" · ")+t("Запись: ")+advancedValue(last,base+"write_mbps",t("МБ/с"),2);}
   put(0,rows.isEmpty()?missingProvider(last,{"advanced_disk","disk_individual","disk_individual_mbps"}):rows.join(QStringLiteral("\n\n")));
  }
  if(enabled[1])put(1,advancedValue(last,QStringLiteral("cpu_current_mhz"),t("МГц"),0));
  if(enabled[2]){
   static const QRegularExpression pattern(QStringLiteral("^gpu_(\\d+)_vram_(?:used_gib|capacity_gib|pct)$"));const auto indices=advancedIndices(last,pattern);QStringList rows;
   for(int n:indices){const auto base=QStringLiteral("gpu_%1_vram_").arg(n);rows<<t("ГП ")+QString::number(n)+QStringLiteral("\n")+t("Использовано: ")+advancedValue(last,base+"used_gib",t("ГБ"),2,true)+QStringLiteral("\n")+t("Ёмкость: ")+advancedValue(last,base+"capacity_gib",t("ГБ"),2,true)+QStringLiteral(" · ")+t("Занято: ")+advancedValue(last,base+"pct",t("%"),1);}
   put(2,rows.isEmpty()?missingProvider(last,{"advanced_vram","gpu_vram","vram"}):rows.join(QStringLiteral("\n\n")));
  }
 }
 void advancedPreferenceChanged(){if(running_||liveMonitoring_)return;settings_=readSettings();updateAdvancedUi();updateControls();if(isVisible())updateOverall();if(onSettingsChanged)onSettingsChanged(settings_);}
 void updateAllValues(){
  if(!allToggle_->isChecked()||!allHost_->isVisible())return;
  const Sample *last=samples_.isEmpty()?nullptr:&samples_.last();int i=0;
  for(const auto &s:ui_detail::specs){auto *v=allValues_.at(i++);const auto group=metricCategory(QLatin1String(s.key));const auto value=last&&group&&!metricEnabled(measuredMask_,group)?t("н/д — ")+disabledMetricReason():ui_detail::fullMetric(last,QLatin1String(s.key));v->setText(value);v->setToolTip(value);}
 }
 void clearFindings(){
  findingLabels_.clear();omittedFindings_=nullptr;
  while(auto *i=findingLayout_->takeAt(0)){if(auto *w=i->widget())delete w;delete i;}
 }
 void refreshFindingValues(){
  // Observed text/count are live values, not card structure. Reusing these
  // labels avoids reconstructing the Dock and resetting expanded details
  // once per second during a sustained warning.
  const int count=std::min(int(findings_.size()),int(findingLabels_.size()));
  for(int n=0;n<count;++n){
   const auto &f=findings_[n];const auto &widgets=findingLabels_[n];
   const auto occurrences=t("Срабатываний: ")+QString::number(std::max(0,f.count));
   if(widgets.observed&&widgets.observed->text()!=f.observed)widgets.observed->setText(f.observed);
   if(widgets.count&&widgets.count->text()!=occurrences)widgets.count->setText(occurrences);
   if(widgets.badge){
    const auto full=ui_detail::severityText(f.severity);
    auto display=full;
    if(widgets.badge->fontMetrics().horizontalAdvance(full)>std::max(50,(width()-50)/2)){
     display=f.severity==Severity::Critical?t("КРИТ."):f.severity==Severity::Warning?t("ПРЕДУПР."):t("ИНФО");
    }
    if(widgets.badge->text()!=display)widgets.badge->setText(display);
    widgets.badge->setAccessibleName(full);widgets.badge->setToolTip(full);
   }
  }
  if(omittedFindings_)omittedFindings_->setVisible(totalFindings_>findings_.size());
 }
 void refreshFindings(){
  const auto heading=(liveMonitoring_||liveFinished_)?t("Сигналы за последние 25 с"):t("Диагностика");
  if(findingTitle_->text()!=heading)findingTitle_->setText(heading);
  findingTitle_->setToolTip((liveMonitoring_||liveFinished_)?t("Свежие сигналы мониторинга за последние 25 секунд. Более старые сигналы исчезают."):t("Диагностика за текущий формальный замер."));
  const auto summary=t("Критичных: ")+QString::number(critical_)+t("   Предупреждений: ")+QString::number(warning_)+t("   Всего: ")+QString::number(totalFindings_);
  if(findingSummary_->text()!=summary)findingSummary_->setText(summary);
  QJsonArray rows;for(const auto &f:findings_)
   rows.append(QJsonObject{{"id",f.id},{"severity",severityName(f.severity)},{"category",f.category},
    {"cause",f.cause},{"check",f.check},{"action",f.action},{"risk",f.risk}});
  const auto fingerprint=QString::fromUtf8(QJsonDocument(rows).toJson(QJsonDocument::Compact));
  if(fingerprint==findingsFingerprint_){refreshFindingValues();return;}
  findingsFingerprint_=fingerprint;
  clearFindings();
  if(findings_.isEmpty()){
   auto *empty=text(t("Пока нет обнаруженных сигналов. Дождитесь достаточного объёма данных."),true);
   empty->setObjectName("doctorMuted");findingLayout_->addWidget(empty);return;
  }
  for(const auto &f:findings_){
   const auto color=ui_detail::themeSeverity(palette_,f.severity);
   auto *card=new QFrame;card->setObjectName("findingCard");card->setStyleSheet(QString("QFrame#findingCard{border-left:3px solid %1;}").arg(color.name()));
   auto *l=new QVBoxLayout(card);l->setContentsMargins(11,9,10,9);l->setSpacing(5);
   auto *top=new QHBoxLayout;
   auto *badge=text(ui_detail::severityText(f.severity),true);badge->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);badge->setObjectName("findingSeverity");badge->setStyleSheet(QString("color:%1;").arg(color.name()));top->addWidget(badge,1);
   auto *count=text(t("Срабатываний: ")+QString::number(std::max(0,f.count)),true);count->setAlignment(Qt::AlignRight|Qt::AlignVCenter);count->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);count->setObjectName("doctorMuted");top->addWidget(count,1);l->addLayout(top);
   auto *category=text(f.category.isEmpty()?t("Наблюдение"):f.category,true);category->setObjectName("findingTitle");l->addWidget(category);
   auto *observed=text(f.observed,true);observed->setObjectName("findingObserved");l->addWidget(observed);
   findingLabels_.append(FindingLabels{observed,count,badge});
   auto *details=new QWidget;auto *dl=new QVBoxLayout(details);dl->setContentsMargins(0,4,0,0);dl->setSpacing(7);
   auto append=[&](const QString &name,const QString &value){auto *h=text(name);h->setObjectName("detailTitle");dl->addWidget(h);auto *v=text(value.isEmpty()?t("Нет дополнительных данных"):value,true);v->setObjectName("detailText");dl->addWidget(v);};
   append(t("Вероятная причина"),f.cause);append(t("Как проверить"),f.check);append(t("Рекомендуемое действие"),f.action);append(t("Риск / ограничения"),f.risk);
   auto *toggle=new QToolButton;toggle->setText(t("Подробнее"));toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);toggle->setCheckable(true);toggle->setObjectName("findingToggle");
   const QString id=f.id.isEmpty()?f.category+QStringLiteral("|")+f.cause+QStringLiteral("|")+f.check+QStringLiteral("|")+f.action:f.id;const bool opened=expanded_.contains(id);
   toggle->setChecked(opened);toggle->setArrowType(opened?Qt::DownArrow:Qt::RightArrow);details->setVisible(opened);
   toggle->setToolTip(t("Показать вероятную причину, проверку, действие и ограничения."));
   connect(toggle,&QToolButton::toggled,this,[this,toggle,details,id](bool visible){details->setVisible(visible);toggle->setArrowType(visible?Qt::DownArrow:Qt::RightArrow);if(visible)expanded_.insert(id);else expanded_.remove(id);});
   l->addWidget(toggle);l->addWidget(details);findingLayout_->addWidget(card);
  }
  omittedFindings_=text(t("Остальные сигналы доступны в полном отчёте."),true);findingLayout_->addWidget(omittedFindings_);
  refreshFindingValues();
 }
 bool attentionMatches(const QString &key)const{
  if(!settings_.attentionEnabled)return false;if(attention_.keys.contains(key))return true;
  if(attention_.keys.contains(QStringLiteral("render_lag_pct"))&&(key=="render_lag_delta"||key=="render_frames_missed"||key=="render_lag_observed_pct"))return true;
  if(attention_.keys.contains(QStringLiteral("encode_lag_pct"))&&(key=="encode_lag_delta"||key=="encode_frames_skipped"||key=="encode_lag_observed_pct"))return true;
  if(attention_.keys.contains(QStringLiteral("network_drop_pct"))&&(key=="network_drop_delta"||key=="network_frames_dropped"||key=="network_drop_observed_pct"))return true;
  return false;
 }
 void updateAttentionVisuals(){
  if(!attentionBanner_)return;const bool active=(running_||liveMonitoring_)&&settings_.attentionEnabled&&!attention_.keys.isEmpty();
  if(settings_.overviewEnabled)for(size_t n=0;n<overviewButtons_.size();++n){auto *tile=overviewButtons_[n];const bool alert=active&&attentionMatches(QString::fromLatin1(favoriteSpecs[n].key));if(tile->property("attentionAlert").toBool()!=alert){tile->setProperty("attentionAlert",alert);tile->style()->unpolish(tile);tile->style()->polish(tile);tile->update();}}
  const QColor warning(palette_.warning);QSet<ui_detail::MetricCard*> seen;
  for(auto *card:individual_)if(card&&!seen.contains(card)){seen.insert(card);const bool graph=active&&attentionMatches(card->graph()->metricKey());const bool expandedDrops=active&&!settings_.compact&&card==cards_[2]&&(attention_.keys.contains(QStringLiteral("render_lag_pct"))||attention_.keys.contains(QStringLiteral("encode_lag_pct"))||attention_.keys.contains(QStringLiteral("network_drop_pct")));card->setAttentionVisual(graph||expandedDrops,graph,warning);}
  QString message=attention_.message;if(active&&message.isEmpty()){QStringList labels;for(const auto &key:attention_.keys)labels<<ui_detail::metricName(key);message=labels.join(QStringLiteral(" · "));}
  if(active){message=t("Внимание: ")+message;if(attentionBanner_->text()!=message)attentionBanner_->setText(message);attentionBanner_->setToolTip(t("Текущая индикация по заданным порогам. Частота оценки и пауза уведомлений настраиваются отдельно; сбор не меняется."));}
  attentionBanner_->setVisible(active);
 }
 void updateComparisonUi(){if(!comparisonFrame_)return;comparisonFrame_->setVisible(settings_.comparisonEnabled);if(settings_.comparisonEnabled){const auto text=comparisonSummary_.isEmpty()?t("Предыдущего завершённого сопоставимого сеанса пока нет."):comparisonSummary_;if(comparisonText_->text()!=text)comparisonText_->setText(text);}}
 void syncPinControl(){
  if(!pinButton_)return;QSignalBlocker block(pinButton_);pinButton_->setChecked(settings_.alwaysOnTop);pinButton_->setEnabled(floatingPinAvailable_);
  pinButton_->setText(settings_.alwaysOnTop?t("✓ Поверх окон"):t("Поверх окон"));
  pinButton_->setToolTip(floatingPinAvailable_?t("Оставить откреплённую панель Doctor поверх остальных окон. Остальные окна OBS не изменяются."):t("Доступно для откреплённой панели. Выбранное состояние сохраняется, пока панель закреплена в OBS."));
 }
 void updateIncidentPreference(){
  if(!settings_.incidentEnabled){latestIncident_.reset();if(incidentDialog_)incidentDialog_->close();incidentDialog_.clear();}
  if(incidentOpen_)incidentOpen_->setEnabled(settings_.incidentEnabled&&latestIncident_.has_value());
 }
 void attentionPreferenceChanged(){settings_=readSettings();if(!settings_.attentionEnabled)attention_={};updateAttentionVisuals();updateComparisonUi();updateIncidentPreference();if(onSettingsChanged)onSettingsChanged(settings_);}
 const Sample *inspectorSample(qint64 ms)const{for(const auto &sample:samples_)if(sample.elapsedMs==ms)return &sample;return nullptr;}
 QString inspectorSummary(const Sample &sample,const QString &key,bool full)const{
  const auto time=ui_detail::clockText(sample.elapsedMs)+QStringLiteral(".%1").arg(sample.elapsedMs%1000,3,10,QChar('0'));
  const auto n=[&](const char *k){return ui_detail::number(&sample,QLatin1String(k));};
  QString text=t("Время сеанса: ")+time+QStringLiteral("\n")+ui_detail::metricName(key)+QStringLiteral(": ")+ui_detail::fullMetric(&sample,key)+QStringLiteral("\n");
  text+=t("FPS OBS: ")+n("fps")+t(" · ЦП: ")+n("system_cpu_pct")+t(" · ГП: ")+n("system_gpu_pct")+QStringLiteral("\n");
  text+=t("Битрейт эфира: ")+n("bitrate_kbps")+t(" · записи: ")+n("record_bitrate_kbps")+QStringLiteral("\n");
  text+=t("Диск: ")+n("disk_active_pct")+t(" · задержка: ")+n("disk_latency_ms")+QStringLiteral("\n");
  text+=t("Пропуски: рендер ")+n("render_lag_pct")+t(" · кодер ")+n("encode_lag_pct")+t(" · сеть ")+n("network_drop_pct")+QStringLiteral("\n");
  const Finding *related=nullptr;for(const auto &f:findings_)if(f.lastSeenMs==sample.elapsedMs&&!f.cause.isEmpty()){related=&f;break;}
  if(related){auto cause=related->cause;if(!full&&cause.size()>160)cause=cause.left(157)+QStringLiteral("…");text+=t("Гипотеза (не доказательство): ")+cause;}
  else text+=t("Гипотеза: для этой выборки нет совпавшего по времени сигнала.");
  return text;
 }
 void syncInspection(){
  for(auto *card:individual_)if(card)card->graph()->setInspection(inspectorMs_,inspectorLocked_);
 }
 void clearInspection(bool restore=false){
  const bool had=inspectorMs_.has_value()||inspectorLocked_;inspectorMs_.reset();inspectorLocked_=false;inspectorKey_.clear();inspectorSource_.clear();if(had)QToolTip::hideText();
  if(inspectorFrame_)inspectorFrame_->hide();syncInspection();
  if(restore&&scroll_)scroll_->verticalScrollBar()->setValue(inspectorScroll_);
 }
 void refreshInspection(){
  if(!inspectorMs_)return;
  if(!inspectorSample(*inspectorMs_)){
   const bool wasLocked=inspectorLocked_;clearInspection();
   if(wasLocked&&inspectorFrame_){inspectorText_->setText(t("Выборка вышла из окна последних 120 секунд. Выберите другую точку графика."));inspectorFrame_->show();}
   return;
  }
  syncInspection();
 }
 void inspectGraph(ui_detail::SparkGraph *graph,qint64 ms,QPoint global,bool lock){
  if(inspectorLocked_&&!lock)return;const auto *sample=inspectorSample(ms);if(!sample)return;
  const auto key=graph->metricKey();if(!lock&&inspectorMs_==ms&&inspectorSource_==graph)return;
  if(lock&&!inspectorLocked_)inspectorScroll_=scroll_->verticalScrollBar()->value();
  inspectorMs_=ms;inspectorKey_=key;inspectorLocked_=lock;inspectorSource_=graph;syncInspection();
  if(lock){QToolTip::hideText();inspectorText_->setText(inspectorSummary(*sample,key,true));inspectorFrame_->show();scroll_->ensureWidgetVisible(inspectorFrame_,0,8);}
  else{auto escaped=inspectorSummary(*sample,key,false).toHtmlEscaped().replace(QStringLiteral("\n"),QStringLiteral("<br>"));QToolTip::showText(global+QPoint(10,12),QStringLiteral("<qt>")+escaped+QStringLiteral("</qt>"),graph,graph->rect(),3500);}
 }
 void wireInspector(ui_detail::MetricCard *card){
  auto *graph=card->graph();graph->onInspect=[this](ui_detail::SparkGraph *g,qint64 ms,QPoint p,bool lock){inspectGraph(g,ms,p,lock);};
  graph->onInspectorLeave=[this](ui_detail::SparkGraph *g){if(!inspectorLocked_&&inspectorSource_==g)clearInspection();};graph->onInspectorClear=[this](ui_detail::SparkGraph*){clearInspection(inspectorLocked_);};
 }
  void styleDetailWindow(size_t group){if(group>=detailWindows_.size()||!detailWindows_[group])return;auto *win=detailWindows_[group].get();auto *card=win->card();if(!card)return;win->setFont(resolvedFont_);auto pal=ui_detail::controlPalette(win->palette(),palette_);pal.setColor(QPalette::Window,QColor(palette_.bg));pal.setColor(QPalette::Base,QColor(palette_.card));pal.setColor(QPalette::WindowText,QColor(palette_.ink));win->setPalette(pal);win->setAutoFillBackground(true);win->setStyleSheet(styleSheet()+QStringLiteral("QWidget#doctorExpandedCardWindow,QScrollArea#doctorExpandedCardScroll{background:%1;border:0;}").arg(QString::fromLatin1(palette_.bg)));card->setDoctorFont(resolvedFont_);card->setAppearance(QColor(palette_.metric[group]),QColor(palette_.grid),QColor(palette_.muted),std::max(10,appliedSize_),QColor(palette_.critical));}
 void refreshExpandedMetric(ui_detail::MetricCard *card,size_t group,const QVector<Sample>& data){if(!card||group>=metricBits_.size())return;const auto keys=ui_detail::expandedMetricKeys(int(group),bitKey());card->refresh(data,keys.primary,keys.extra,running_||liveMonitoring_);}
 void refreshDetailWindow(size_t group){if(group>=detailWindows_.size()||!detailWindows_[group]||!detailWindows_[group]->isVisible())return;auto *card=detailWindows_[group]->card();const QVector<Sample> none;const bool enabled=(visibleMask()&metricBits_[group])!=0;refreshExpandedMetric(card,group,enabled?samples_:none);const bool active=enabled&&(running_||liveMonitoring_)&&settings_.attentionEnabled&&!attention_.keys.isEmpty();const bool graph=active&&attentionMatches(card->graph()->metricKey());const bool drops=active&&group==2&&(attention_.keys.contains(QStringLiteral("render_lag_pct"))||attention_.keys.contains(QStringLiteral("encode_lag_pct"))||attention_.keys.contains(QStringLiteral("network_drop_pct")));card->setAttentionVisual(graph||drops,graph,QColor(palette_.warning));}
 void refreshDetailWindows(){for(size_t n=0;n<detailWindows_.size();++n)refreshDetailWindow(n);}
 void syncDetailPreferences(){for(size_t n=0;n<detailWindows_.size();++n)if(detailWindows_[n]){auto *w=detailWindows_[n].get();w->setPinned((settings_.expandedDetailPins&(1u<<n))!=0);styleDetailWindow(n);}}
 void openDetailWindow(size_t group){if(group>=cards_.size()||!cards_[group])return;if(!detailWindows_[group]){auto *card=cards_[group]->newExpandedView();auto locked=std::make_shared<bool>(false);auto *g=card->graph();g->onInspect=[this,locked](ui_detail::SparkGraph *graph,qint64 ms,QPoint point,bool lock){if(*locked&&!lock)return;*locked=lock;graph->setInspection(ms,lock);for(const auto &sample:samples_)if(sample.elapsedMs==ms){QToolTip::showText(point,ui_detail::clockText(ms)+QStringLiteral("\n")+ui_detail::fullMetric(&sample,graph->metricKey()),graph);break;}};g->onInspectorLeave=[locked](ui_detail::SparkGraph *graph){if(!*locked){graph->setInspection({},false);QToolTip::hideText();}};g->onInspectorClear=[locked](ui_detail::SparkGraph *graph){*locked=false;graph->setInspection({},false);QToolTip::hideText();};auto w=std::make_unique<DetailWindow>(cards_[group]->expandedTitle(),card,(settings_.expandedDetailPins&(1u<<group))!=0);w->setProperty("doctorGroupIndex",int(group));card->setProperty("doctorGroupIndex",int(group));if(settings_.expandedDetailGeometry[group].isValid())w->restoreGeometryRect(settings_.expandedDetailGeometry[group]);w->onPinChanged=[this,group](bool pin){if(pin)settings_.expandedDetailPins|=(1u<<group);else settings_.expandedDetailPins&=~(1u<<group);settings_=normalize(settings_);if(onSettingsChanged)onSettingsChanged(settings_);};w->onGeometryChanged=[this,group](QRect geometry){if(!geometry.isValid())return;settings_.expandedDetailGeometry[group]=geometry;settings_=normalize(settings_);if(onSettingsChanged)onSettingsChanged(settings_);};detailWindows_[group]=std::move(w);styleDetailWindow(group);}
  // Fill the view before the first paint. Only a user action opens a window.
  const QVector<Sample> none;refreshExpandedMetric(detailWindows_[group]->card(),group,(visibleMask()&metricBits_[group])?samples_:none);detailWindows_[group]->openCard();refreshDetailWindow(group);
 }
 void applySnapshot(){
  if(!isVisible())return;
  dirty_=false;
  if(liveMonitoring_)clock_->setText(t("Мониторинг · последние 120 с"));
  else if(liveFinished_)clock_->setText(t("Мониторинг завершён · ")+ui_detail::clockText(elapsedMs_));
  else clock_->setText(ui_detail::clockText(elapsedMs_)+(minutes_>0?QStringLiteral(" / ")+ui_detail::clockText(qint64(minutes_)*60000):t(" / вручную")));
  progress_->setVisible(minutes_>0&&!liveMonitoring_&&!liveFinished_);
  const double fraction=minutes_>0&&!liveMonitoring_&&!liveFinished_?qBound(0.,double(elapsedMs_)/(double(minutes_)*60000.),1.):0.;
  progress_->setValue(qRound(1000.*fraction));
  updateOverall();updateOverview();
  const auto mask=visibleMask();const Sample *latest=samples_.isEmpty()?nullptr:&samples_.last();
  const bool micActive=(running_||liveMonitoring_)&&(mask&MetricAudio)&&latest&&doctor::metric(*latest,"mic_clip_active").value_or(0.)>=.5;
  if(micWarning_){if(micActive){const auto count=doctor::metric(*latest,"mic_clip_events");const auto message=t("ПЕРЕГРУЗ МИКРОФОНА")+(count?QStringLiteral(" · ")+QString::number(qint64(*count)):QString{});if(micWarning_->text()!=message)micWarning_->setText(message);}micWarning_->setVisible(micActive);}
  if(settings_.compact){
   for(size_t n=0;n<favoriteSpecs.size();++n)if(individual_[n]&&(settings_.compactMetrics&favoriteBit(n))&&(mask&favoriteSpecs[n].group))
    individual_[n]->refresh(samples_,QString::fromLatin1(favoriteSpecs[n].key),{},running_||liveMonitoring_);
  }else{
  for(size_t n=0;n<cards_.size();++n)if(mask&metricBits_[n])refreshExpandedMetric(cards_[n],n,samples_);
  }
  refreshInspection();updateAttentionVisuals();updateComparisonUi();updateAdvancedUi();updateAllValues();refreshFindings();updateControls();
  QStringList events;for(int n=int(samples_.size())-1;n>=0&&events.size()<4;--n){
   for(const auto &event:samples_[n].events){events.prepend(ui_detail::clockText(samples_[n].elapsedMs)+QStringLiteral("  ")+event);if(events.size()>=4)break;}
  }
  eventSummary_->setText(events.isEmpty()?t("Новых наблюдаемых событий нет."):events.join(QStringLiteral("\n")));
 }
 protected:
 bool eventFilter(QObject *watched,QEvent *event)override{
  if(watched&&watched->objectName()==QLatin1String("overviewTile")&&(event->type()==QEvent::Resize||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange))queueOverviewRefresh();
  return QWidget::eventFilter(watched,event);
 }
 void showEvent(QShowEvent *e)override{QWidget::showEvent(e);reflow();if(dirty_)applySnapshot();}
 void resizeEvent(QResizeEvent *e)override{QWidget::resizeEvent(e);reflow();}
 public:
 std::function<void(Settings)> onStart,onSettingsChanged;
 bool hasVisibleDetailWindows()const{for(const auto &w:detailWindows_)if(w&&w->isVisible())return true;return false;}
 void closeDetailWindows(){for(auto &w:detailWindows_)if(w){w->onPinChanged={};w->onGeometryChanged={};w->hide();w.reset();}}
 std::function<QVector<QPair<QString,QString>>()> onMicSources;
 std::function<void()> onStop,onReset,onExport,onSaveSettings,onClearComparison,onOpenPopout;
 std::function<void(quint64,const QVector<int>&)> onOpenSelectedPopout;
 void setFloatingPinAvailable(bool floating){floatingPinAvailable_=floating;syncPinControl();}
 void setAttention(const AttentionState &state){attention_=state;if(!settings_.attentionEnabled)attention_={};if(isVisible())updateAttentionVisuals();else dirty_=true;refreshDetailWindows();}
 void setComparison(QString summary){comparisonSummary_=std::move(summary);if(isVisible())updateComparisonUi();else dirty_=true;}
 void showIncident(const IncidentSnapshot &snapshot){
  if(!settings_.incidentEnabled)return;latestIncident_=snapshot;if(incidentOpen_)incidentOpen_->setEnabled(true);
  if(incidentDialog_)incidentDialog_->close();incidentDialog_=showIncidentDialog(this,snapshot);
  if(incidentDialog_){auto pal=ui_detail::controlPalette(incidentDialog_->palette(),palette_);pal.setColor(QPalette::Window,QColor(palette_.bg));pal.setColor(QPalette::Base,QColor(palette_.card));pal.setColor(QPalette::WindowText,QColor(palette_.ink));incidentDialog_->setPalette(pal);incidentDialog_->setFont(resolvedFont_);}
 }
 explicit DoctorDock(QWidget *parent=nullptr):QWidget(parent){
  setObjectName("doctorRoot");setMinimumWidth(260);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);

  auto *main=new QVBoxLayout(this);mainLayout_=main;main->setContentsMargins(10,9,10,7);main->setSpacing(8);
  auto *header=new QHBoxLayout;auto *head=new QVBoxLayout;head->setSpacing(1);
  auto *title=text(t("OBS Stability Doctor"),true);title->setObjectName("doctorTitle");head->addWidget(title);
  auto *subtitle=text(t("Пассивная диагностика OBS"),true);headerSubtitle_=subtitle;subtitle->setObjectName("doctorSubtitle");head->addWidget(subtitle);header->addLayout(head,1);
  runState_=text(t("○ НАБЛЮДЕНИЕ"),true);runState_->setMaximumWidth(142);runState_->setObjectName("runState");header->addWidget(runState_,0,Qt::AlignTop);main->addLayout(header);
  overviewFrame_=new QFrame;overviewFrame_->setObjectName("doctorOverview");overviewFrame_->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);auto *ov=new QVBoxLayout(overviewFrame_);ov->setContentsMargins(5,4,5,4);ov->setSpacing(3);
  auto *ovHeader=new QHBoxLayout;ovHeader->setSpacing(3);
  overviewToggle_=new QToolButton;overviewToggle_->setObjectName("doctorOverviewToggle");overviewToggle_->setText(t("Краткий обзор"));overviewToggle_->setCheckable(true);overviewToggle_->setChecked(true);overviewToggle_->setArrowType(Qt::DownArrow);overviewToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);overviewToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);ovHeader->addWidget(overviewToggle_,1);
  overviewSelect_=new QToolButton;overviewSelect_->setObjectName("doctorOverviewSelect");overviewSelect_->setText(t("Выбор"));overviewSelect_->setToolTip(t("Выбрать показатели краткого обзора. Это только отображение, не сбор."));ovHeader->addWidget(overviewSelect_);ov->addLayout(ovHeader);
  overviewScroll_=new QScrollArea;overviewScroll_->setObjectName("doctorOverviewScroll");overviewScroll_->viewport()->setObjectName("doctorOverviewViewport");overviewScroll_->setWidgetResizable(true);overviewScroll_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);overviewScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);overviewScroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);overviewScroll_->setFrameShape(QFrame::NoFrame);overviewGridHost_=new QWidget;overviewGridHost_->setObjectName("doctorOverviewGrid");overviewGrid_=new QGridLayout(overviewGridHost_);overviewGrid_->setContentsMargins(0,0,0,0);overviewGrid_->setSpacing(3);overviewGrid_->setAlignment(Qt::AlignTop);
  for(size_t n=0;n<overviewButtons_.size();++n){auto *b=new ui_detail::OverviewDragTile(t(favoriteSpecs[n].name)+QStringLiteral("\nн/д"),overviewGridHost_);b->onDragMove=[this,n](QPoint p){previewOverviewDrag(n,p);};b->onDropped=[this,n](QPoint p){dropOverview(n,p);};b->onCancelled=[this]{clearOverviewDrag();};b->onKeyboardMove=[this,n](Qt::Key key){keyboardOverview(n,key);};b->setAccessibleDescription(t("Нажмите для подробностей. Перетащите на другую плитку для изменения порядка или нажмите Alt + стрелки. Порядок также доступен через Выбор."));overviewButtons_[n]=b;b->setObjectName("overviewTile");b->installEventFilter(this);b->setProperty("metricKey",QString::fromLatin1(favoriteSpecs[n].key));b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);b->hide();connect(b,&QPushButton::clicked,this,[this,n]{jumpOverview(n);});}
  overviewDragGhost_=new QLabel(overviewGridHost_);overviewDragGhost_->setObjectName("doctorOverviewDragGhost");overviewDragGhost_->setAttribute(Qt::WA_TransparentForMouseEvents,true);overviewDragGhost_->setFocusPolicy(Qt::NoFocus);overviewDragGhost_->hide();
  overviewEmpty_=text(t("Нет выбранных показателей."),true);overviewGrid_->addWidget(overviewEmpty_,0,0);overviewScroll_->setWidget(overviewGridHost_);ov->addWidget(overviewScroll_);
  overviewPager_=new QToolButton;overviewPager_->setObjectName("doctorOverviewPager");overviewPager_->setText(t("Далее ›"));overviewPager_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);overviewPager_->hide();ov->addWidget(overviewPager_);
  connect(overviewPager_,&QToolButton::clicked,this,[this]{overviewPage_=(overviewPage_+1)%std::max(1,overviewPageCount_);layoutOverview();});
  main->addWidget(overviewFrame_);overviewFrame_->hide();
  micWarning_=text(t("ПЕРЕГРУЗ МИКРОФОНА"),true);micWarning_->setObjectName("doctorMicWarning");micWarning_->setAlignment(Qt::AlignCenter);micWarning_->setToolTip(t("Цифровой входной пик ≥−0,1 dBFS. Уменьшите усиление микрофона; аналоговый перегруз до OBS не определяется."));main->addWidget(micWarning_);micWarning_->hide();
  auto *controls=new QFrame;controls_=controls;controls->setObjectName("doctorControls");
  auto *outer=new QVBoxLayout(controls);outer->setContentsMargins(9,7,9,7);outer->setSpacing(5);
  controlsToggle_=new QToolButton;controlsToggle_->setObjectName("doctorControlsToggle");controlsToggle_->setText(t("Управление тестом"));controlsToggle_->setAccessibleName(t("Управление тестом"));controlsToggle_->setCheckable(true);controlsToggle_->setChecked(true);controlsToggle_->setArrowType(Qt::DownArrow);controlsToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);controlsToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  controlsToggle_->setToolTip(t("Свернуть или развернуть управление и общую оценку. Замер и мониторинг продолжаются, горячие клавиши работают."));outer->addWidget(controlsToggle_);
  controlsSummary_=text(t("Ожидание · Недостаточно данных"),true);controlsSummary_->setObjectName("doctorControlsSummary");outer->addWidget(controlsSummary_);controlsSummary_->hide();
  controlsBody_=new QWidget;auto *cl=new QVBoxLayout(controlsBody_);cl->setContentsMargins(0,0,0,0);cl->setSpacing(6);outer->addWidget(controlsBody_);
  auto *selectors=new QGridLayout;selectorGrid_=selectors;selectors->setHorizontalSpacing(7);selectors->setVerticalSpacing(3);
  durationLabel_=text(t("Длительность"),true);modeLabel_=text(t("Режим наблюдения"),true);selectors->addWidget(durationLabel_,0,0);selectors->addWidget(modeLabel_,0,1);
  duration_=new ui_detail::ThemeCombo;duration_->setObjectName("doctorDuration");duration_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);duration_->setMinimumContentsLength(4);duration_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  duration_->addItem(t("Вручную"),0);for(int m:{5,10,15,30})duration_->addItem(QString::number(m)+t(" мин"),m);
  duration_->setToolTip(t("Вручную — до нажатия «Стоп». Выбранный срок останавливает только измерение, не запись и не трансляцию."));
  mode_=new ui_detail::ThemeCombo;mode_->setObjectName("doctorMode");mode_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);mode_->setMinimumContentsLength(4);mode_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  for(auto p:{std::pair<const char*,const char*>("obs","Только OBS"),{"record","Запись"},{"stream","Трансляция"},{"stress","Стресс-тест"}})mode_->addItem(t(p.second),QLatin1String(p.first));
  mode_->setToolTip(t("Выберите режим, который наблюдаете. Doctor не запускает запись, эфир или искусственную нагрузку."));
  selectors->addWidget(duration_,1,0);selectors->addWidget(mode_,1,1);selectors->setColumnStretch(0,1);selectors->setColumnStretch(1,1);cl->addLayout(selectors);
  live_=new QCheckBox;live_->setObjectName("doctorLive");live_->setAccessibleName(t("Мониторинг в реальном времени"));
  live_->setToolTip(t("Пассивно наблюдать за OBS постоянно; отображается история последних 120 секунд. Это не запускает запись или эфир."));
  auto *liveRow=new QHBoxLayout;liveRow->setSpacing(5);liveRow->addWidget(live_);liveLabel_=text(t("Мониторинг в реальном времени"),true);liveLabel_->setObjectName("doctorLiveCaption");liveLabel_->setAccessibleName(t("Мониторинг в реальном времени"));liveLabel_->setToolTip(live_->toolTip());liveLabel_->setBuddy(live_);liveRow->addWidget(liveLabel_,1);cl->addLayout(liveRow);
  auto *buttons=new QGridLayout;buttonGrid_=buttons;buttons->setSpacing(6);
  start_=new QPushButton(t("Старт замера"));start_->setObjectName("doctorStart");start_->setToolTip(t("Начать пассивный сбор показателей. Запись и эфир запускаются отдельно, если нужны."));
  stop_=new QPushButton(t("Стоп"));stop_->setObjectName("doctorStop");stop_->setToolTip(t("Остановить сбор показателей, не останавливая OBS, запись или эфир."));
  reset_=new QPushButton(t("Сброс"));reset_->setObjectName("doctorReset");reset_->setToolTip(t("Сбросить текущий отчёт измерения; доступно после остановки."));
  export_=new QPushButton(t("Экспорт отчёта"));export_->setObjectName("doctorExport");export_->setToolTip(t("Сохранить отчёт с доступными показателями, по вашему выбору файла."));
  for(auto *button:{start_,stop_,reset_,export_})button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
  buttons->addWidget(start_,0,0);buttons->addWidget(stop_,0,1);buttons->addWidget(reset_,1,0);buttons->addWidget(export_,1,1);buttons->setColumnStretch(0,1);buttons->setColumnStretch(1,1);cl->addLayout(buttons);
  clock_=text(QStringLiteral("00:00:00 / 00:10:00"),true);clock_->setObjectName("doctorClock");cl->addWidget(clock_);
  progress_=new QProgressBar;progress_->setRange(0,1000);progress_->setTextVisible(false);progress_->setValue(0);cl->addWidget(progress_);
  status_=text(t("Ожидание запуска"),true);status_->setObjectName("doctorMuted");cl->addWidget(status_);
  auto *note=text(t("Не запускает эфир, запись или стресс-нагрузку автоматически."),true);note->setObjectName("doctorMuted");cl->addWidget(note);main->addWidget(controls);
  scroll_=new QScrollArea;scroll_->setObjectName("doctorMainScroll");scroll_->viewport()->setObjectName("doctorViewport");compactDragGhost_=new QLabel(scroll_->viewport());compactDragGhost_->setObjectName("doctorCompactDragGhost");compactDragGhost_->setAttribute(Qt::WA_TransparentForMouseEvents,true);compactDragGhost_->setFocusPolicy(Qt::NoFocus);compactDragGhost_->hide();scroll_->setWidgetResizable(true);scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);scroll_->setFrameShape(QFrame::NoFrame);body_=new QWidget;body_->setObjectName("doctorBody");body_->setMinimumWidth(0);
  auto *bodyLayout=new QVBoxLayout(body_);bodyLayout_=bodyLayout;bodyLayout->setContentsMargins(0,0,2,2);bodyLayout->setSpacing(9);
  overviewOptions_=new QFrame;overviewOptions_->setObjectName("doctorControls");auto *oo=new QVBoxLayout(overviewOptions_);oo->setContentsMargins(8,7,8,7);oo->setSpacing(3);oo->addWidget(text(t("Показатели краткого обзора"),true));
  overviewPicker_=new OrderPicker;overviewPicker_->setObjectName("doctorOverviewOrderPicker");oo->addWidget(overviewPicker_);overviewPicker_->onChanged=[this](quint64 mask,const QVector<int>&order){settings_.overviewMetrics=mask;settings_.overviewOrder=order;layoutOverview();if(onSettingsChanged)onSettingsChanged(settings_);};
  auto *overviewDefaults=new QPushButton(t("Стандартный обзор"));overviewDefaults->setObjectName("doctorOverviewDefaults");overviewDefaults->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);oo->addWidget(overviewDefaults);connect(overviewDefaults,&QPushButton::clicked,this,[this]{settings_.overviewMetrics=OverviewDefault;settings_.overviewOrder=defaultMetricOrder(true);syncOverview();if(onSettingsChanged)onSettingsChanged(settings_);});
  auto *overviewDone=new QPushButton(t("Готово"));oo->addWidget(overviewDone);connect(overviewDone,&QPushButton::clicked,this,[this]{overviewOptions_->hide();});
  bodyLayout->addWidget(overviewOptions_);overviewOptions_->hide();
  connect(overviewSelect_,&QToolButton::clicked,this,[this]{if(!settings_.overviewEnabled)return;overviewOptions_->setVisible(overviewOptions_->isHidden());if(overviewOptions_->isVisible())scroll_->ensureWidgetVisible(overviewOptions_,0,0);});
  connect(overviewToggle_,&QToolButton::toggled,this,[this](bool show){if(!settings_.overviewEnabled)return;settings_.overviewCollapsed=!show;syncOverview();if(onSettingsChanged)onSettingsChanged(settings_);});
  auto *state=new QFrame;overallFrame_=state;state->setObjectName("doctorOverall");state->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);auto *sl=new QVBoxLayout(state);sl->setContentsMargins(11,9,11,9);sl->setSpacing(3);
  auto *st=text(t("ОБЩАЯ ОЦЕНКА"),true);st->setObjectName("doctorMuted");sl->addWidget(st);
  overall_=text(t("Недостаточно данных"),true);overall_->setObjectName("overallTitle");sl->addWidget(overall_);
  coverage_=text(t("Начните замер. Отсутствующие показания не считаются нулём."),true);coverage_->setObjectName("doctorMuted");sl->addWidget(coverage_);bodyLayout->addWidget(state);
  auto *liveHeader=text(t("Текущие показатели"),true);liveHeader->setObjectName("sectionTitle");bodyLayout->addWidget(liveHeader);
  auto *viewButtons=new QGridLayout;viewGrid_=viewButtons;viewButtons->setSpacing(4);
  compactButton_=new QPushButton(t("Компактный"));compactButton_->setObjectName("doctorCompact");compactButton_->setCheckable(true);compactButton_->setToolTip(t("Только название, текущее значение и короткий график. Причины н/д доступны в подсказке и разделе всех показателей."));
  expandedButton_=new QPushButton(t("Расширенный"));expandedButton_->setObjectName("doctorExpanded");expandedButton_->setCheckable(true);expandedButton_->setToolTip(t("Дополнительные показатели, причины отсутствия данных и пояснения."));
  auto *viewGroup=new QButtonGroup(this);viewGroup->setExclusive(true);viewGroup->addButton(compactButton_);viewGroup->addButton(expandedButton_);compactButton_->setChecked(true);
  compactButton_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);expandedButton_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);viewButtons->addWidget(compactButton_,0,0);viewButtons->addWidget(expandedButton_,0,1);viewButtons->setColumnStretch(0,1);viewButtons->setColumnStretch(1,1);bodyLayout->addLayout(viewButtons);
  auto *selectedPopout=new QPushButton(t("Вынести выбранные"));selectedPopout->setObjectName("doctorPopoutSelected");selectedPopout->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);selectedPopout->setAccessibleName(t("Вынести выбранные"));selectedPopout->setToolTip(t("Открыть одним окном все выбранные видимые графики в текущем порядке. Графики используют общий сбор данных; набор можно настроить отдельно в выносном окне."));bodyLayout->addWidget(selectedPopout);connect(selectedPopout,&QPushButton::clicked,this,[this]{const auto selected=ui_detail::selectedPopoutSnapshot(settings_,visibleMask(),bitKey());if(selected.mask&&onOpenSelectedPopout)onOpenSelectedPopout(selected.mask,selected.order);});
  appearanceToggle_=new QToolButton;appearanceToggle_->setObjectName("doctorAppearance");appearanceToggle_->setText(t("Оформление"));appearanceToggle_->setCheckable(true);appearanceToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);appearanceToggle_->setArrowType(Qt::RightArrow);
  appearanceToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);appearanceToggle_->setToolTip(t("Тема и шрифт этой панели. Настройки применяются сразу и не меняют измерение."));bodyLayout->addWidget(appearanceToggle_);
  appearanceHost_=new QFrame;appearanceHost_->setObjectName("doctorControls");auto *ap=new QVBoxLayout(appearanceHost_);ap->setContentsMargins(8,7,8,7);ap->setSpacing(4);
  ap->addWidget(text(t("Цветовая тема"),true));theme_=new ui_detail::ThemeCombo;theme_->setObjectName("doctorTheme");
  for(auto p:{std::pair<const char*,const char*>("cyan","Тёмная бирюза"),{"graphite","Графит"},{"light","Светлая"},{"blue","Синяя"},{"amber","Янтарная"},{"violet","Фиолетовая"},{"emerald","Изумруд"},{"festive","Новогодняя"},{"obsidian","Обсидиан"},{"arctic","Арктика"}})theme_->addItem(t(p.second),QLatin1String(p.first));
  theme_->setToolTip(t("Десять цветовых тем панели Doctor. Остальной интерфейс OBS не изменяется."));ap->addWidget(theme_);
  ap->addWidget(text(t("Шрифт"),true));fontFamily_=new ui_detail::ThemeCombo;fontFamily_->setObjectName("doctorFontFamily");fontFamily_->setEditable(false);fontFamily_->addItem(t("Системный шрифт"),QString{});
  auto families=QFontDatabase::families();families.sort(Qt::CaseInsensitive);families.removeDuplicates();for(const auto &family:families)fontFamily_->addItem(family,family);
  fontFamily_->setToolTip(t("Выберите установленное семейство шрифтов; если оно недоступно, используется системный шрифт."));ap->addWidget(fontFamily_);
  for(auto *combo:{theme_,fontFamily_}){combo->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);combo->setMinimumContentsLength(8);combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);}
  ap->addWidget(text(t("Размер шрифта, pt"),true));fontSize_=new ui_detail::ThemeSpin;fontSize_->setObjectName("doctorFontSize");fontSize_->setRange(10,20);fontSize_->setSuffix(t(" pt"));fontSize_->setToolTip(t("Размер от 10 до 20 пунктов. Сетка карточек адаптируется к размеру."));
  ap->addWidget(fontSize_);
  showOverview_=new QCheckBox;showOverview_->setObjectName("doctorShowOverview");showOverview_->setAccessibleName(t("Показать краткий обзор"));showOverview_->setToolTip(t("Показать верхнюю панель с плитками. Порядок, выбор и свёрнутость обзора сохраняются отдельно."));auto *overviewRow=new QHBoxLayout;overviewRow->setSpacing(5);overviewRow->addWidget(showOverview_,0,Qt::AlignTop);auto *overviewLabel=text(t("Показать краткий обзор"),true);overviewLabel->setBuddy(showOverview_);overviewRow->addWidget(overviewLabel,1);ap->addLayout(overviewRow);
  connect(showOverview_,&QCheckBox::toggled,this,[this](bool enabled){settings_.overviewEnabled=enabled;syncOverview();updateAttentionVisuals();if(onSettingsChanged)onSettingsChanged(settings_);});
  pinButton_=new QToolButton;pinButton_->setObjectName("doctorAlwaysOnTop");pinButton_->setAccessibleName(t("Поверх окон"));pinButton_->setCheckable(true);pinButton_->setToolButtonStyle(Qt::ToolButtonTextOnly);pinButton_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);ap->addWidget(pinButton_);syncPinControl();
  connect(pinButton_,&QToolButton::toggled,this,[this](bool){settings_=readSettings();syncPinControl();if(onSettingsChanged)onSettingsChanged(settings_);});
  auto *popout=new QPushButton(t("Выносное окно"));popout->setObjectName("doctorOpenPopout");popout->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);popout->setToolTip(t("Открыть отдельное компактное окно мониторинга с собственным закреплением поверх окон. Основная панель не изменяется."));ap->addWidget(popout);connect(popout,&QPushButton::clicked,this,[this]{if(onOpenPopout)onOpenPopout();});
  saveAppearance_=new QPushButton(t("Сохранить"));saveAppearance_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);saveAppearance_->setObjectName("doctorSave");saveAppearance_->setToolTip(t("Настройки применяются сразу и автоматически сохраняются; эта кнопка явно записывает текущие настройки."));
  defaultAppearance_=new QPushButton(t("По умолчанию"));defaultAppearance_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);defaultAppearance_->setObjectName("doctorDefaults");defaultAppearance_->setToolTip(t("Сбросить только тему, шрифт, размер, компактность и свёрнутость управления; режим, длительность и мониторинг не изменяются."));
  ap->addWidget(saveAppearance_);ap->addWidget(defaultAppearance_);bodyLayout->addWidget(appearanceHost_);appearanceHost_->hide();
  connect(appearanceToggle_,&QToolButton::toggled,this,[this](bool shown){appearanceHost_->setVisible(shown);appearanceToggle_->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);});
  metricToggle_=new QToolButton;metricToggle_->setObjectName("doctorMetricOptions");metricToggle_->setText(t("Показатели мониторинга"));metricToggle_->setAccessibleName(t("Показатели мониторинга"));metricToggle_->setCheckable(true);metricToggle_->setArrowType(Qt::RightArrow);metricToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);metricToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);bodyLayout->addWidget(metricToggle_);
  metricOptions_=new QFrame;metricOptions_->setObjectName("doctorControls");auto *ml=new QVBoxLayout(metricOptions_);ml->setContentsMargins(8,7,8,7);ml->setSpacing(4);
  metricNote_=text(t("Выберите группы показателей для следующего наблюдения. Предыдущий отчёт не изменяется."),true);metricNote_->setObjectName("doctorMuted");ml->addWidget(metricNote_);
  constexpr const char *metricNames[]={"FPS / кадр","Битрейт","Пропуски кадров","ЦП","ГП","Микрофон: перегруз","Диск системы","ОЗУ системы","Сеть системы"};
  constexpr const char *metricIds[]={"doctorMetricFps","doctorMetricBitrate","doctorMetricDrops","doctorMetricCpu","doctorMetricGpu","doctorMetricAudio","doctorMetricDisk","doctorMetricRam","doctorMetricSystemNetwork"};
  for(size_t n=0;n<metricChecks_.size();++n){
   auto *check=new QCheckBox;metricChecks_[n]=check;check->setObjectName(metricIds[n]);check->setAccessibleName(t(metricNames[n]));check->setChecked(true);
   auto *row=new QHBoxLayout;row->setSpacing(5);row->addWidget(check);auto *caption=text(t(metricNames[n]),true);caption->setBuddy(check);row->addWidget(caption,1);ml->addLayout(row);
   connect(check,&QCheckBox::toggled,this,[this](bool){metricSelectionChanged();});
  }
  auto *advancedTitle=text(t("Дополнительные датчики"),true);advancedTitle->setObjectName("detailTitle");ml->addWidget(advancedTitle);
  auto addAdvancedCheck=[&](QCheckBox *&check,const char *id,const char *caption){check=new QCheckBox;check->setObjectName(id);check->setAccessibleName(t(caption));auto *row=new QHBoxLayout;row->setSpacing(5);row->addWidget(check,0,Qt::AlignTop);auto *l=text(t(caption),true);l->setBuddy(check);row->addWidget(l,1);ml->addLayout(row);connect(check,&QCheckBox::toggled,this,[this](bool){advancedPreferenceChanged();});};
  addAdvancedCheck(advancedDisk_,"doctorAdvancedDisk","Скорость чтения и записи каждого диска");addAdvancedCheck(advancedCpuFrequency_,"doctorAdvancedCpuFrequency","Текущая частота процессора");addAdvancedCheck(advancedVram_,"doctorAdvancedVram","Выделенная видеопамять каждого ГП");
  auto *advNote=text(t("Независимые необязательные датчики, по умолчанию выключены. Не требуют основной группы. Результаты — в расширенном режиме. Для изменения сбора остановите наблюдение."),true);advNote->setObjectName("doctorMuted");ml->addWidget(advNote);
  auto *micTitle=text(t("Источник микрофона"),true);ml->addWidget(micTitle);
  micPicker_=new ui_detail::ThemeCombo;micPicker_->setObjectName("doctorMicSource");micPicker_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);micPicker_->setMinimumContentsLength(8);micPicker_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);micPicker_->addItem(t("Авто (один микрофон)"),QString{});
  micPicker_->setToolTip(t("Авто выбирает единственный подтверждённый микрофон. При нескольких выберите источник вручную до начала наблюдения. Микрофон не записывается."));ml->addWidget(micPicker_);
  micRefresh_=new QPushButton(t("Обновить список микрофонов"));micRefresh_->setObjectName("doctorMicRefresh");micRefresh_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);ml->addWidget(micRefresh_);
  connect(micRefresh_,&QPushButton::clicked,this,[this]{refreshMicChoices();});
  connect(micPicker_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){if(running_||liveMonitoring_)return;settings_=readSettings();if(onSettingsChanged)onSettingsChanged(settings_);});
  auto *attentionToggle=new QToolButton;attentionToggle->setObjectName("doctorAttentionOptions");attentionToggle->setText(t("Локальные предупреждения"));attentionToggle->setCheckable(true);attentionToggle->setArrowType(Qt::RightArrow);attentionToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);attentionToggle->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);ml->addWidget(attentionToggle);
  auto *attentionHost=new QWidget;auto *at=new QVBoxLayout(attentionHost);at->setContentsMargins(0,3,0,3);at->setSpacing(4);
  auto addSettingCheck=[&](QCheckBox *&check,const char *id,const char *caption){check=new QCheckBox;check->setObjectName(id);check->setAccessibleName(t(caption));auto *row=new QHBoxLayout;row->setSpacing(5);row->addWidget(check,0,Qt::AlignTop);auto *l=text(t(caption),true);l->setBuddy(check);row->addWidget(l,1);at->addLayout(row);};
  addSettingCheck(attentionEnabled_,"doctorAttentionEnabled","Подсвечивать проблемы в панели");
  at->addWidget(text(t("FPS: ниже % от целевого FPS OBS"),true));attentionFps_=new ui_detail::ThemeSpin;attentionFps_->setObjectName("doctorAttentionFpsPercent");attentionFps_->setRange(50,100);attentionFps_->setSuffix(t(" %"));at->addWidget(attentionFps_);
  at->addWidget(text(t("Пропуски: от % за интервал"),true));attentionDrop_=new QDoubleSpinBox;attentionDrop_->setObjectName("doctorAttentionDropPct");attentionDrop_->setRange(.1,25.);attentionDrop_->setDecimals(1);attentionDrop_->setSingleStep(.1);attentionDrop_->setSuffix(t(" %"));at->addWidget(attentionDrop_);
  at->addWidget(text(t("Пауза повторного предупреждения"),true));attentionCooldown_=new ui_detail::ThemeSpin;attentionCooldown_->setObjectName("doctorAttentionCooldown");attentionCooldown_->setRange(5,120);attentionCooldown_->setSuffix(t(" с"));at->addWidget(attentionCooldown_);
  at->addWidget(text(t("Проверять текущие показания каждые"),true));attentionInterval_=new ui_detail::ThemeCombo;attentionInterval_->setObjectName("doctorAttentionInterval");for(int sec:{1,2,5,10})attentionInterval_->addItem(QString::number(sec)+t(" с"),sec);attentionInterval_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);at->addWidget(attentionInterval_);
  at->addWidget(text(t("Индикация только в этой панели OBS. Настройки работают и во время замера; не меняют частоту сбора и не выводятся в эфир."),true));
  addSettingCheck(comparisonEnabled_,"doctorComparisonEnabled","Сравнивать локальные сеансы");at->addWidget(text(t("По желанию хранить итог предыдущего завершённого сеанса для сравнения."),true));
  addSettingCheck(incidentEnabled_,"doctorIncidentEnabled","Разбирать прерывания эфира");at->addWidget(text(t("По желанию показывать локальное окно при аномальном обрыве, не при штатной остановке эфира."),true));
  incidentOpen_=new QPushButton(t("Последний разбор"));incidentOpen_->setObjectName("doctorOpenLastIncident");incidentOpen_->setToolTip(t("Последний сохранённый в памяти аномальный сбой; ничего не запускает и не изменяет эфир."));incidentOpen_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);incidentOpen_->setEnabled(false);at->addWidget(incidentOpen_);connect(incidentOpen_,&QPushButton::clicked,this,[this]{if(latestIncident_)showIncident(*latestIncident_);});
  ml->addWidget(attentionHost);attentionHost->hide();connect(attentionToggle,&QToolButton::toggled,this,[attentionToggle,attentionHost](bool shown){attentionHost->setVisible(shown);attentionToggle->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);});
  for(auto *check:{attentionEnabled_,comparisonEnabled_,incidentEnabled_})connect(check,&QCheckBox::toggled,this,[this](bool){attentionPreferenceChanged();});
  for(auto *spin:{attentionFps_,attentionCooldown_})connect(spin,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){attentionPreferenceChanged();});
  connect(attentionDrop_,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this](double){attentionPreferenceChanged();});connect(attentionInterval_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){attentionPreferenceChanged();});
  metricSave_=new QPushButton(t("Сохранить"));metricSave_->setObjectName("doctorMetricSave");metricSave_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);metricSave_->setToolTip(t("Сохранить текущий набор показателей."));ml->addWidget(metricSave_);
  metricDefaults_=new QPushButton(t("Включить все"));metricDefaults_->setObjectName("doctorMetricDefaults");metricDefaults_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);ml->addWidget(metricDefaults_);
  bodyLayout->addWidget(metricOptions_);metricOptions_->hide();
  connect(metricToggle_,&QToolButton::toggled,this,[this](bool shown){metricOptions_->setVisible(shown);metricToggle_->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);if(shown)refreshMicChoices();});
  connect(metricSave_,&QPushButton::clicked,this,[this]{if(onSaveSettings)onSaveSettings();});
  connect(metricDefaults_,&QPushButton::clicked,this,[this]{if(running_||liveMonitoring_)return;auto next=readSettings();next.enabledMetrics=MetricAll;setSettings(next);if(onSettingsChanged)onSettingsChanged(settings_);});
  compactOptionsToggle_=new ui_detail::WrapSectionButton;compactOptionsToggle_->setObjectName("doctorCompactOptions");compactOptionsToggle_->setAccessibleName(t("Графики компактного режима"));compactOptionsToggle_->setToolTip(t("Графики компактного режима: выбор и порядок показателей"));compactOptionsToggle_->setText(t("Компактный режим"));compactOptionsToggle_->setCheckable(true);compactOptionsToggle_->setArrowType(Qt::RightArrow);compactOptionsToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);compactOptionsToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);bodyLayout->addWidget(compactOptionsToggle_);
  compactOptions_=new QFrame;compactOptions_->setObjectName("doctorControls");auto *co=new QVBoxLayout(compactOptions_);co->setContentsMargins(8,7,8,7);co->setSpacing(3);
  auto *hint=text(t("Выберите отдельные графики. Перетаскивайте карточки за название или значение; Alt + стрелки вверх / вниз — порядок. Это не изменяет сбор данных."),true);hint->setObjectName("doctorMuted");co->addWidget(hint);
  compactPicker_=new OrderPicker;compactPicker_->setObjectName("doctorCompactOrderPicker");co->addWidget(compactPicker_);compactPicker_->onChanged=[this](quint64 mask,const QVector<int>&order){settings_.compactMetrics=mask;settings_.compactOrder=order;reflow();dirty_=true;if(isVisible())applySnapshot();if(onSettingsChanged)onSettingsChanged(settings_);};
  auto *compactReset=new QPushButton(t("Стандартные графики"));compactReset->setObjectName("doctorCompactMetricsDefaults");compactReset->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);co->addWidget(compactReset);
  connect(compactReset,&QPushButton::clicked,this,[this]{auto next=readSettings();next.compactMetrics=CompactDefault;next.compactOrder=defaultMetricOrder(true);setSettings(next);if(onSettingsChanged)onSettingsChanged(settings_);});
  bodyLayout->addWidget(compactOptions_);compactOptions_->hide();
  connect(compactOptionsToggle_,&QToolButton::toggled,this,[this](bool shown){compactOptions_->setVisible(shown&&settings_.compact);compactOptionsToggle_->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);});
  metricEmpty_=text(t("Показатели выключены. Выберите хотя бы одну группу в настройках мониторинга."),true);metricEmpty_->setObjectName("doctorMetricEmpty");bodyLayout->addWidget(metricEmpty_);metricEmpty_->hide();
  metricHost_=new QWidget;metricHost_->setObjectName("doctorMetricHost");metricGrid_=new QGridLayout(metricHost_);metricGrid_->setObjectName("doctorMetricGrid");metricGrid_->setContentsMargins(0,0,0,0);metricGrid_->setSpacing(6);metricGrid_->setAlignment(Qt::AlignTop);
  const std::array<QString,9> titles={t("FPS / кадр"),t("Битрейт"),t("Пропуски кадров"),t("ЦП"),t("ГП"),t("Микрофон: перегруз"),t("Диск системы"),t("ОЗУ системы"),t("Сеть ПК · приём")};
  const std::array<QString,9> descriptions={
   t("Темп кадров OBS и время обработки кадра; это не FPS игры. 0,1% Low оценивается по наиболее длинным интервалам видеотиков OBS, минимум 1000 валидных интервалов."),
   t("Фактические данные активного выхода OBS; целевой битрейт не всегда совпадает с текущим."),
   t("Рендер, кодирование и сеть считаются отдельно. История показывает текущие пропуски рендера. Накопленные кадры и проценты за наблюдение доступны в разделе «Все показатели» и выборочно в кратком обзоре и компактных графиках."),
   t("ЦП системы — загрузка компьютера в целом. ЦП OBS — отдельная загрузка процесса OBS."),
   t("ГП системы — наиболее загруженный движок любого физического адаптера, а не сумма независимых движков. ГП 3D OBS и кодирование показаны отдельно. Н/д означает отсутствие доступного счётчика."),
   t("Цифровой входной пик выбранного микрофона OBS. Перегруз при ≥−0,1 dBFS фиксируется, красный сигнал удерживается 4 секунды. Не доказывает аналоговый перегруз до OBS; уменьшайте усиление вручную. Звук не записывается."),
   t("Активное время, чтение/запись, очередь и задержка физических дисков Windows в целом. Это не нагрузка OBS или игры; скорость в МБ/с."),
   t("Занятая физическая память Windows в целом, не только OBS. Доступно, всего, выделено и лимит в ГБ (10⁹ байт); зафиксированная память и чтения страниц с диска при жёстких страничных сбоях не равны объёму ОЗУ."),
   t("Текущая скорость приёма и отправки данных физических сетевых интерфейсов ПК в Мбит/с. Приоритет — один физический интерфейс маршрута по умолчанию; иначе сумма активных физических Ethernet/Wi-Fi интерфейсов, без VPN/виртуальных интерфейсов как отдельных счётчиков; 8 Мбит/с = 1 МБ/с. Включает локальный трафик и зашифрованный трафик VPN на физическом канале, не измеряет доступную пропускную способность интернета и не является тестом скорости или битрейтом OBS.")};
  const std::array<QColor,9> accents={QColor("#65E2C8"),QColor("#70CFF4"),QColor("#FFD087"),QColor("#83B9F5"),QColor("#C4A5F7"),QColor("#A3E5A7"),QColor("#FFAB99"),QColor("#9EDCEB"),QColor("#8DDFCF")};
  connect(&cardDragScroll_,&QTimer::timeout,this,[this]{cardDragScrollStep();});
  for(size_t i=0;i<cards_.size();++i){
   cards_[i]=new ui_detail::MetricCard(titles[i],accents[i],descriptions[i],metricHost_);cards_[i]->setCompactMetricKey(QString::fromLatin1(favoriteSpecs[CompactBaseIndices[i]].key));individual_[CompactBaseIndices[i]]=cards_[i];wireInspector(cards_[i]);wireCompactDrag(cards_[i],CompactBaseIndices[i]);
   cards_[i]->setProperty("doctorGroupIndex",int(i));cards_[i]->setDetachAction([this,i]{openDetailWindow(i);});auto *handle=cards_[i]->dragHandle();
   handle->onDragMove=[this,i](QPoint p){previewExpandedDrag(i,p);};
   handle->onDropped=[this,i](QPoint p){dropExpandedGroup(int(i),p);};
   handle->onCancelled=[this]{clearExpandedDrag();};handle->onKeyboardMove=[this,i](int direction){keyboardExpandedGroup(int(i),direction);};
  }
  attentionBanner_=text({},true);attentionBanner_->setObjectName("doctorAttentionBanner");bodyLayout->addWidget(attentionBanner_);attentionBanner_->hide();
  inspectorFrame_=new QFrame;inspectorFrame_->setObjectName("doctorOverall");inspectorFrame_->setProperty("doctorInspector",true);auto *ins=new QVBoxLayout(inspectorFrame_);ins->setContentsMargins(8,7,8,7);ins->setSpacing(4);
  auto *insHead=new QHBoxLayout;auto *insTitle=text(t("Выбранная точка графика"),true);insTitle->setObjectName("detailTitle");insHead->addWidget(insTitle,1);auto *insClose=new QPushButton(t("×"));insClose->setObjectName("doctorInspectorClose");insClose->setAccessibleName(t("Закрыть инспектор"));insHead->addWidget(insClose);ins->addLayout(insHead);
  inspectorText_=text({},true);inspectorText_->setObjectName("doctorInspectorText");ins->addWidget(inspectorText_);bodyLayout->addWidget(inspectorFrame_);inspectorFrame_->hide();connect(insClose,&QPushButton::clicked,this,[this]{clearInspection(inspectorLocked_);});
  auto *metricRow=new QHBoxLayout;metricRow->setContentsMargins(0,0,0,0);metricRow->setSpacing(0);
  // Only the grid has a positive stretch, so it takes all available width
  // until its cap. Two equal expanding side spacers then share the surplus.
  metricRow->addSpacerItem(new QSpacerItem(0,0,QSizePolicy::Expanding,QSizePolicy::Minimum));
  metricHost_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Maximum);metricRow->addWidget(metricHost_,1);
  metricRow->addSpacerItem(new QSpacerItem(0,0,QSizePolicy::Expanding,QSizePolicy::Minimum));
  bodyLayout->addLayout(metricRow);
  advancedToggle_=new QToolButton;advancedToggle_->setObjectName("doctorAdvancedHardware");advancedToggle_->setAccessibleName(t("Расширенные датчики"));advancedToggle_->setText(t("Расширенные датчики"));advancedToggle_->setCheckable(true);advancedToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);advancedToggle_->setArrowType(Qt::RightArrow);advancedToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);advancedToggle_->setToolTip(t("Только выбранные дополнительные датчики; реальные значения последней выборки."));bodyLayout->addWidget(advancedToggle_);advancedToggle_->hide();
  advancedHost_=new QFrame;advancedHost_->setObjectName("doctorAdvancedHardwareHost");auto *advLayout=new QVBoxLayout(advancedHost_);advLayout->setContentsMargins(0,0,0,0);advLayout->setSpacing(6);
  const std::array<QString,3> advancedNames={t("Диски · чтение и запись"),t("Текущая частота ЦП"),t("Выделенная видеопамять")};
  const std::array<QString,3> advancedHints={t("Реальные скорости I/O физических дисков ПК, МБ/с (10⁶ байт/с). Индексы без локальных путей."),t("Текущая частота по данным Windows (среднее CurrentMhz логических процессоров), МГц. Не паспортная или максимальная частота; короткие изменения Boost могут не отражаться."),t("Только выделенная видеопамять, не общая память системы. Использовано и ёмкость в ГБ (10⁹ байт); процент — измеренное значение. Н/д не означает 0.")};
  for(size_t n=0;n<advancedSections_.size();++n){auto *section=new QFrame;section->setObjectName("doctorOverall");section->setProperty("doctorAdvancedSection",int(n));auto *l=new QVBoxLayout(section);l->setContentsMargins(8,7,8,7);l->setSpacing(5);auto *h=text(advancedNames[n],true);h->setObjectName("detailTitle");l->addWidget(h);advancedValues_[n]=text(t("н/д — ещё нет выборок"),true);advancedValues_[n]->setTextInteractionFlags(Qt::TextSelectableByMouse);advancedValues_[n]->setObjectName(QStringLiteral("doctorAdvancedValue%1").arg(n));l->addWidget(advancedValues_[n]);auto *hint=text(advancedHints[n],true);hint->setObjectName("doctorMuted");l->addWidget(hint);advancedSections_[n]=section;advLayout->addWidget(section);}
  bodyLayout->addWidget(advancedHost_);advancedHost_->hide();connect(advancedToggle_,&QToolButton::toggled,this,[this](bool){updateAdvancedUi();});
  allToggle_=new QToolButton;allToggle_->setObjectName("doctorAllMetrics");allToggle_->setAccessibleName(t("Все показатели и причины н/д"));allToggle_->setText(t("Все показатели и причины н/д"));allToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);allToggle_->setArrowType(Qt::RightArrow);allToggle_->setCheckable(true);
  allToggle_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);allToggle_->setToolTip(t("Показать все измеряемые метрики, включая неподдерживаемые датчики и причины отсутствия показаний."));
  bodyLayout->addWidget(allToggle_);
  allHost_=new QFrame;allHost_->setObjectName("doctorOverall");allLayout_=new QVBoxLayout(allHost_);allLayout_->setContentsMargins(10,8,10,8);allLayout_->setSpacing(5);
  for(const auto &s:ui_detail::specs){
   auto *h=text(t(s.name),true);h->setObjectName("detailTitle");allLayout_->addWidget(h);
   auto *v=text(t("н/д — ещё нет выборок"),true);v->setObjectName("detailText");allValues_.append(v);allLayout_->addWidget(v);
  }
  bodyLayout->addWidget(allHost_);allHost_->hide();
  connect(allToggle_,&QToolButton::toggled,this,[this](bool shown){allHost_->setVisible(shown);allToggle_->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);if(shown)updateAllValues();});
  comparisonFrame_=new QFrame;comparisonFrame_->setObjectName("doctorOverall");comparisonFrame_->setProperty("doctorComparison",true);auto *comp=new QVBoxLayout(comparisonFrame_);comp->setContentsMargins(8,7,8,7);comp->setSpacing(4);auto *compTitle=text(t("Сравнение сеансов"),true);compTitle->setObjectName("detailTitle");comp->addWidget(compTitle);comparisonText_=text({},true);comparisonText_->setObjectName("doctorComparisonText");comp->addWidget(comparisonText_);auto *compClear=new QPushButton(t("Очистить"));compClear->setToolTip(t("Очистить локальное сравнение сеансов; текущий сбор не меняется."));compClear->setObjectName("doctorClearComparison");compClear->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);comp->addWidget(compClear);connect(compClear,&QPushButton::clicked,this,[this]{if(onClearComparison)onClearComparison();else setComparison({});});bodyLayout->addWidget(comparisonFrame_);comparisonFrame_->hide();
  findingTitle_=text(t("Диагностика"),true);findingTitle_->setObjectName("sectionTitle");bodyLayout->addWidget(findingTitle_);
  findingSummary_=text(t("Критичных: 0   Предупреждений: 0   Всего: 0"),true);findingSummary_->setObjectName("doctorMuted");bodyLayout->addWidget(findingSummary_);
  findingHost_=new QWidget;findingHost_->setObjectName("doctorFindingHost");findingLayout_=new QVBoxLayout(findingHost_);findingLayout_->setContentsMargins(0,0,0,0);findingLayout_->setSpacing(7);bodyLayout->addWidget(findingHost_);
  auto *events=new QFrame;events->setObjectName("doctorEvents");auto *el=new QVBoxLayout(events);el->setContentsMargins(10,8,10,8);
  auto *et=text(t("Последние наблюдаемые события"),true);et->setObjectName("detailTitle");el->addWidget(et);
  eventSummary_=text(t("Новых наблюдаемых событий нет."),true);eventSummary_->setObjectName("detailText");el->addWidget(eventSummary_);bodyLayout->addWidget(events);
  bodyLayout->addStretch(1);scroll_->setWidget(body_);main->addWidget(scroll_,1);
  footer_=text(QStringLiteral("by SHADNI"));footer_->setObjectName("doctorMuted");footer_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);main->addWidget(footer_);
  connect(controlsToggle_,&QToolButton::toggled,this,[this](bool expanded){setControlsCollapsed(!expanded);if(onSettingsChanged)onSettingsChanged(settings_);});
  connect(duration_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){controlChanged();});
  connect(mode_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){controlChanged();});
  connect(live_,&QCheckBox::toggled,this,[this](bool){if(!running_)preferenceChanged(false);});
  connect(compactButton_,&QPushButton::clicked,this,[this]{preferenceChanged(true);});
  connect(expandedButton_,&QPushButton::clicked,this,[this]{preferenceChanged(true);});
  connect(theme_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){preferenceChanged(true);});
  connect(fontFamily_,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int){preferenceChanged(true);});
  connect(fontSize_,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){preferenceChanged(true);});
  connect(saveAppearance_,&QPushButton::clicked,this,[this]{if(onSaveSettings)onSaveSettings();});
  connect(defaultAppearance_,&QPushButton::clicked,this,[this]{const auto defaults=resetAppearance(readSettings());setSettings(defaults);if(onSettingsChanged)onSettingsChanged(settings_);});
  connect(start_,&QPushButton::clicked,this,[this]{if(!running_&&hasAcquisition(settings_)&&onStart)onStart(readSettings());});
  connect(stop_,&QPushButton::clicked,this,[this]{if(running_&&onStop)onStop();});
  connect(reset_,&QPushButton::clicked,this,[this]{if(!running_&&onReset)onReset();});
  connect(export_,&QPushButton::clicked,this,[this]{if(!samples_.isEmpty()&&onExport)onExport();});
  setSettings(Settings{});setRunning(false);reflow();
 }
 void setSettings(const Settings &settings){
  settings_=ui_detail::resolveAppearanceSettings(settings);compactPicker_->setSelection(settings_.compactMetrics,settings_.compactOrder);for(size_t i=0;i<metricChecks_.size();++i){QSignalBlocker block(metricChecks_[i]);metricChecks_[i]->setChecked((settings_.enabledMetrics&metricBits_[i])!=0);}QSignalBlocker a(duration_),b(mode_),c(live_),d(compactButton_),e(expandedButton_),f(theme_),g(fontFamily_),h(fontSize_);
  duration_->setCurrentIndex(duration_->findData(settings_.minutes));mode_->setCurrentIndex(mode_->findData(settings_.mode));
  live_->setChecked(settings_.live);compactButton_->setChecked(settings_.compact);expandedButton_->setChecked(!settings_.compact);
  theme_->setCurrentIndex(theme_->findData(settings_.theme));const int fontIndex=fontFamily_->findData(settings_.fontFamily);fontFamily_->setCurrentIndex(fontIndex>=0?fontIndex:0);
  if(fontIndex<0)settings_.fontFamily.clear();
  fontSize_->setValue(settings_.fontPointSize);
  {QSignalBlocker p(attentionEnabled_),q(attentionFps_),r(attentionDrop_),u(attentionCooldown_),v(attentionInterval_),w(comparisonEnabled_),z(incidentEnabled_);attentionEnabled_->setChecked(settings_.attentionEnabled);attentionFps_->setValue(settings_.attentionFpsPercent);attentionDrop_->setValue(settings_.attentionDropPct);attentionCooldown_->setValue(settings_.attentionCooldownSeconds);attentionInterval_->setCurrentIndex(attentionInterval_->findData(settings_.attentionIntervalSeconds));comparisonEnabled_->setChecked(settings_.comparisonEnabled);incidentEnabled_->setChecked(settings_.incidentEnabled);}
  {QSignalBlocker p(advancedDisk_),q(advancedCpuFrequency_),r(advancedVram_);advancedDisk_->setChecked(settings_.advancedDiskEnabled);advancedCpuFrequency_->setChecked(settings_.advancedCpuFrequencyEnabled);advancedVram_->setChecked(settings_.advancedVramEnabled);}
  if(!settings_.attentionEnabled)attention_={};updateAttentionVisuals();updateComparisonUi();updateIncidentPreference();syncPinControl();updateAdvancedUi();syncMicPicker();syncOverview();setControlsCollapsed(settings_.controlsCollapsed);applyCardMode(settings_.compact);applyPresentation();syncDetailPreferences();refreshDetailWindows();dirty_=true;updateControls();if(isVisible())applySnapshot();
  // A preference change never starts the sampler, and must not relabel an
  // existing report (especially a completed live-monitor report).
  if(samples_.isEmpty()&&!running_&&!liveMonitoring_&&!liveFinished_){measuredMode_=settings_.mode;minutes_=settings_.minutes;dirty_=true;if(isVisible())applySnapshot();}
 }
 void setRunning(bool running){
  if(running&&!running_){clearInspection();setAttention({});if(!measuredExplicit_)measuredMask_=settings_.enabledMetrics;measuredExplicit_=false;measuredMode_=readSettings().mode;liveMonitoring_=false;liveFinished_=false;setStatus(t("Сбор данных"));}
  running_=running;if(!running_)setAttention({});reflow();updateControls();dirty_=true;
  if(isVisible())applySnapshot();
 }
 void setLiveMonitoring(bool active){
  if(active&&running_)return; // Controller owns the single sampler.
  if(active==liveMonitoring_)return;
  if(active){clearInspection();setAttention({});if(!measuredExplicit_)measuredMask_=settings_.enabledMetrics;measuredExplicit_=false;measuredMode_="obs";liveFinished_=false;minutes_=0;setStatus(t("Мониторинг активен"));}
  else{liveFinished_=true;setStatus(t("Мониторинг завершён"));}
  liveMonitoring_=active;if(!active)setAttention({});reflow();updateControls();dirty_=true;
  if(isVisible())applySnapshot();
 }
 void setMeasuredMetrics(quint32 mask){measuredMask_=mask&MetricAll;measuredExplicit_=!running_&&!liveMonitoring_;reflow();dirty_=true;if(isVisible())applySnapshot();refreshDetailWindows();}
 void setStatus(QString status){status_->setText(status.isEmpty()?t("Ожидание запуска"):status);status_->setToolTip(status_->text());}
 void updateView(const QVector<Sample> &samples,const QVector<Finding> &findings,qint64 elapsedMs,int minutes){
  const bool newSession=samples_.isEmpty()&&!samples.isEmpty();
  if(samples.isEmpty()||(!samples_.isEmpty()&&!samples.isEmpty()&&samples.last().elapsedMs<samples_.last().elapsedMs))clearInspection();
  if(newSession&&!running_&&!liveMonitoring_&&!liveFinished_)measuredMode_=readSettings().mode;
  if(samples.isEmpty()&&findings.isEmpty()&&elapsedMs<=0&&!running_&&!liveMonitoring_){liveFinished_=false;measuredMode_=readSettings().mode;}
  elapsedMs_=std::max<qint64>(0,elapsedMs);Settings sessionSettings=settings_;sessionSettings.minutes=minutes;sessionSettings.mode=measuredMode_;minutes_=normalize(sessionSettings).minutes;
  samples_.clear();int start=std::max(0,int(samples.size())-liveRawLimit);while(start<int(samples.size())&&samples.last().elapsedMs-samples[start].elapsedMs>=historyWindowMs)++start;samples_.reserve(int(samples.size())-start);
  for(int i=start;i<samples.size();++i)samples_.append(samples[i]);
  totalFindings_=int(findings.size());critical_=warning_=0;findings_.clear();findings_.reserve(std::min(40,totalFindings_));
  for(const auto &f:findings){if(f.severity==Severity::Critical)++critical_;else if(f.severity==Severity::Warning)++warning_;}
  // Keep the most serious forty cards only. Report/export retains full data.
  for(auto severity:{Severity::Critical,Severity::Warning,Severity::Info})for(const auto &f:findings)
   if(f.severity==severity&&findings_.size()<40)findings_.append(f);
  std::stable_sort(findings_.begin(),findings_.end(),[](const Finding &a,const Finding &b){
   if(a.severity!=b.severity)return int(a.severity)>int(b.severity);
   if(a.id!=b.id)return a.id<b.id;
   if(a.category!=b.category)return a.category<b.category;
   if(a.cause!=b.cause)return a.cause<b.cause;
   if(a.check!=b.check)return a.check<b.check;
   if(a.action!=b.action)return a.action<b.action;
   return a.risk<b.risk;
  });
  if(samples_.isEmpty()&&findings_.isEmpty())expanded_.clear();
  dirty_=true;updateControls();
  if(isVisible())applySnapshot(); // hidden Dock: only retain bounded data and refresh explicitly opened details
  refreshDetailWindows();
 }
};
} // namespace doctor









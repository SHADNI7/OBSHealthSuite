#pragma once
#include "model.h"
#include <QLocale>
namespace doctor::ui_detail {
enum class FrameRatioStage { None, Render, Encode, Network };
struct FrameRatio {FrameRatioStage stage=FrameRatioStage::None;std::optional<quint64> lost,passed;QString unavailable;bool intervalPercent=false;QString key;bool available()const{return lost&&passed;}quint64 total()const{return available()?*lost+*passed:0;}};
inline FrameRatioStage frameRatioStage(const QString& key){
 if(key=="render_lag_pct"||key=="render_lag_observed_pct")return FrameRatioStage::Render;
 if(key=="encode_lag_pct"||key=="encode_lag_observed_pct")return FrameRatioStage::Encode;
 if(key=="bitrate_kbps"||key=="network_drop_pct"||key=="network_drop_observed_pct")return FrameRatioStage::Network;
 return FrameRatioStage::None;
}
inline constexpr quint64 frameRatioExactLimit=9007199254740991ULL;
inline std::optional<quint64> frameRatioCount(std::optional<double> v){if(!v||!std::isfinite(*v)||*v<0.||*v>double(frameRatioExactLimit)||std::floor(*v)!=*v)return {};return quint64(*v);}
inline FrameRatio frameRatio(const Sample* sample,const QString& key){
 FrameRatio x;x.stage=frameRatioStage(key);x.key=key;x.intervalPercent=key=="render_lag_pct"||key=="encode_lag_pct"||key=="network_drop_pct";
 if(x.stage==FrameRatioStage::None)return x;
 const char *passed=nullptr,*lost=nullptr;
 switch(x.stage){case FrameRatioStage::Render:passed="render_frames_passed";lost="render_frames_missed";break;case FrameRatioStage::Encode:passed="encode_frames_passed";lost="encode_frames_skipped";break;case FrameRatioStage::Network:passed="network_frames_passed";lost="network_frames_dropped";break;default:break;}
 // The paired total uses only intervals where both counters were valid.
 // Do not divide a paired numerator by the separately observed total.
 if(sample){x.passed=frameRatioCount(metric(*sample,QLatin1String(passed)));x.lost=frameRatioCount(metric(*sample,QLatin1String(lost)));if(x.available()&&*x.passed<=frameRatioExactLimit-*x.lost)return x;
  x.unavailable=sample->unavailable.value(lost).toString();if(x.unavailable.isEmpty())x.unavailable=sample->unavailable.value(passed).toString();}
 x.lost.reset();x.passed.reset();return x;
}
inline QLocale frameRatioRu(){return QLocale(QLocale::Russian,QLocale::Russia);}
inline bool frameRatioEnglish(const QLocale& l){return l.language()==QLocale::English;}
inline QString frameRatioPrefix(const FrameRatio& x,const QLocale& l=frameRatioRu()){
 return frameRatioEnglish(l)?(x.key=="bitrate_kbps"?QStringLiteral("Stream loss · session:"):QStringLiteral("Session:")):(x.key=="bitrate_kbps"?QString::fromUtf8("Сеть за сеанс:"):QString::fromUtf8("За сеанс:"));
}
inline QString frameRatioNumber(quint64 n,const QLocale& l=frameRatioRu()){return l.toString(qulonglong(n));}
inline QString frameRatioValueText(const FrameRatio& x,const QLocale& l=frameRatioRu()){
 if(!x.available())return frameRatioEnglish(l)?QStringLiteral("N/A"):QString::fromUtf8("н/д");
 return frameRatioNumber(*x.lost,l)+QStringLiteral(" / ")+frameRatioNumber(x.total(),l)+(frameRatioEnglish(l)?QStringLiteral(" frames"):QString::fromUtf8(" кадров"));
}
inline QString frameRatioText(const FrameRatio& x,const QLocale& l=frameRatioRu()){return frameRatioPrefix(x,l)+QStringLiteral(" ")+frameRatioValueText(x,l);}
inline QString frameRatioTooltip(const FrameRatio& x,const QLocale& l=frameRatioRu()){
 const bool en=frameRatioEnglish(l);QString stage;
 if(x.stage==FrameRatioStage::Render)stage=en?QStringLiteral("OBS render: missed / scheduled frame slots"):QString::fromUtf8("Рендер OBS: пропущено / всего запланированных кадров");
 else if(x.stage==FrameRatioStage::Encode)stage=en?QStringLiteral("OBS main video output: skipped / total counter (raw and texture paths can be counted together; not unique stream frames)"):QString::fromUtf8("Основной видеовыход OBS: пропущено / всего по счётчику (сырой и текстурный пути могут суммироваться; не уникальные кадры эфира)");
 else stage=en?QStringLiteral("Active stream output: dropped / total reported output video frames"):QString::fromUtf8("Выход трансляции: потеряно / всего видеокадров по счётчикам выхода");
 auto tip=stage+QStringLiteral("\n")+frameRatioText(x,l);
 if(x.available())tip+=QStringLiteral("\n")+(en?QStringLiteral("Passed: "):x.stage==FrameRatioStage::Render?QString::fromUtf8("Успешно отрендерено: "):QString::fromUtf8("Прошло: "))+frameRatioNumber(*x.passed,l);
 else tip+=QStringLiteral("\n")+(x.unavailable.isEmpty()?(en?QStringLiteral("Matching counters unavailable or inactive/reset interval."):QString::fromUtf8("Согласованная пара счётчиков недоступна: нет выборки, активного выхода или интервал сброшен.")):x.unavailable);
 tip+=QStringLiteral("\n")+(en?QStringLiteral("Cumulative during the current Doctor observation, only validated paired intervals. No counts from before this observation or missing/reset intervals."):QString::fromUtf8("Накоплено за текущий сеанс Doctor только по валидным парным интервалам. Кадры до наблюдения и интервалы без подтверждённых счётчиков не включены."));
 if(x.intervalPercent)tip+=QStringLiteral("\n")+(en?QStringLiteral("Main percentage is for the current sampling interval; this row is cumulative."):QString::fromUtf8("Основной процент относится к текущему интервалу выборки; эта строка — сумма за сеанс."));
 return tip;
}
} // namespace doctor::ui_detail

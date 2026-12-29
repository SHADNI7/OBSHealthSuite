#include "frame_ratio.h"
#include <QCoreApplication>
#include <iostream>
using namespace doctor;using namespace doctor::ui_detail;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static bool has(const QString& text,const char* part){return text.contains(QString::fromUtf8(part));}
int main(int argc,char**argv){QCoreApplication app(argc,argv);Sample a;a.values={{"render_frames_passed",12000.},{"render_frames_missed",0.},{"render_frames_observed",15000.},{"render_lag_pct",1.},{"encode_frames_passed",11991.},{"encode_frames_skipped",9.},{"network_frames_passed",11998.},{"network_frames_dropped",2.}};
 const auto ru=frameRatioRu(),en=QLocale(QLocale::English,QLocale::UnitedStates);auto r=frameRatio(&a,"render_lag_pct");CHECK(r.available()&&r.total()==12000&&*r.lost==0&&*r.passed==12000&&r.intervalPercent);CHECK(frameRatioNumber(12000,ru)==ru.toString(qulonglong(12000)));CHECK(frameRatioNumber(12000,en)=="12,000");CHECK(frameRatioText(r,en)=="Session: 0 / 12,000 frames");CHECK(has(frameRatioTooltip(r),"Успешно отрендерено:")&&has(frameRatioTooltip(r),"текущему интервалу"));CHECK(!frameRatioTooltip(r).contains("15000"));CHECK(!frameRatio(&a,"render_lag_observed_pct").intervalPercent);
 auto e=frameRatio(&a,"encode_lag_pct");CHECK(e.available()&&e.total()==12000&&*e.lost==9&&has(frameRatioTooltip(e),"не уникальные кадры эфира"));
 auto n=frameRatio(&a,"bitrate_kbps");CHECK(n.available()&&n.total()==12000&&*n.lost==2&&has(frameRatioTooltip(n),"Выход трансляции"));CHECK(frameRatioText(n,en)=="Stream loss · session: 2 / 12,000 frames");CHECK(frameRatio(&a,"record_bitrate_kbps").stage==FrameRatioStage::None&&frameRatio(&a,"system_net_down_mbps").stage==FrameRatioStage::None);
 a.values["network_frames_passed"]=QJsonValue::Null;a.unavailable["network_frames_passed"]="Inactive";CHECK(!frameRatio(&a,"bitrate_kbps").available()&&frameRatioValueText(frameRatio(&a,"bitrate_kbps"),en)=="N/A"&&has(frameRatioTooltip(frameRatio(&a,"bitrate_kbps")),"Inactive"));CHECK(!frameRatio(nullptr,"render_lag_pct").available());
 a.values["render_frames_passed"]=0.;a.values["render_frames_missed"]=0.;r=frameRatio(&a,"render_lag_pct");CHECK(r.available()&&r.total()==0&&frameRatioValueText(r,en)=="0 / 0 frames");
 a.values["render_frames_passed"]=double(frameRatioExactLimit)-1.;a.values["render_frames_missed"]=1.;r=frameRatio(&a,"render_lag_pct");CHECK(r.available()&&r.total()==frameRatioExactLimit&&frameRatioText(r,en).contains("9,007,199,254,740,991"));a.values["render_frames_missed"]=2.;CHECK(!frameRatio(&a,"render_lag_pct").available());
 for(double invalid:{-1.,.5,double(frameRatioExactLimit)+1.}){a.values["render_frames_passed"]=invalid;CHECK(!frameRatio(&a,"render_lag_pct").available());}
 std::cout<<"PASS exact paired totals, independent observed totals excluded, zero and nonzero, inactive/reset/invalid, 2^53 boundary, RU/EN exact grouped integers, stage/scope and record/network-throughput exclusion\n";
}
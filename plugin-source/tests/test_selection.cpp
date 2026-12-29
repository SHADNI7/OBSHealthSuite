#include "model.h"
#include "rules.h"
#include "report.h"
#include <QCoreApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static bool has(const QVector<Finding>& list,const QString&id){for(const auto &f:list)if(f.id==id)return true;return false;}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);
 const QVector<int> grouped{0,1,2,24,3,4,5,6,7,8,28,29,30,31,32,33,34,35,36,37,38,39,9,10,11,12,23,13,14,27,15,16,17,18,19,20,21,22,25,26};
 QVector<int> ascending;for(int n=0;n<int(favoriteSpecs.size());++n)ascending.append(n);
 auto oldSettings=settingsFromJson({});CHECK(!advancedMask(oldSettings)&&!oldSettings.alwaysOnTop&&!oldSettings.popoutAlwaysOnTop);
 Settings extended;extended.enabledMetrics=0;extended.advancedDiskEnabled=true;extended.advancedCpuFrequencyEnabled=true;extended.advancedVramEnabled=true;CHECK(hasAcquisition(extended)&&advancedMask(extended)==7);
 auto extendedRound=settingsFromJson(settingsJson(extended));CHECK(advancedMask(extendedRound)==7&&!extendedRound.enabledMetrics);
 Sample extra;extra.values={{"disk_0_read_mbps",12.},{"cpu_current_mhz",3200.},{"gpu_0_vram_pct",50.},{"disk_read_mbps",20.},{"system_cpu_pct",30.}};auto advancedFiltered=filterDisabledMetrics(extra,0);CHECK(metric(advancedFiltered,"disk_0_read_mbps")==12.&&metric(advancedFiltered,"cpu_current_mhz")==3200.&&metric(advancedFiltered,"gpu_0_vram_pct")==50.&&!metric(advancedFiltered,"disk_read_mbps")&&!metric(advancedFiltered,"system_cpu_pct"));
 CHECK(!oldSettings.overviewEnabled&&oldSettings.overviewOrder==grouped&&oldSettings.compactOrder==grouped&&oldSettings.favoriteOrder==ascending);
 const QVector<int> groupDefault{0,1,2,3,4,5,6,7,8},groupDirty{8,3,8,-1,999,1},groupExpected{8,3,1,0,2,4,5,6,7},groupSelected{8,3,1};
 CHECK(oldSettings.expandedOrder==groupDefault&&defaultGroupOrder()==groupDefault);
 CHECK(normalizeGroupOrder(groupDirty)==groupExpected&&orderedSelectedGroups(MetricSystemNetwork|MetricCpu|MetricBitrate,groupDirty)==groupSelected);
 CHECK(orderedSelectedGroups(0,groupDirty).isEmpty());
 CHECK(groupOrderFromJson(QJsonArray{8,3,8,-1,999,1,"bad",1.5})==groupExpected);
 CHECK(groupOrderFromJson(QJsonValue(QStringLiteral("[8,3,1]")))==groupExpected);
 CHECK(groupOrderFromJson(QJsonValue(QStringLiteral("not an array")))==groupDefault);
 const QVector<int> dirty{27,23,27,-1,999,0};
 auto sanitized=normalizeMetricOrder(dirty,true);
 CHECK(sanitized.size()==int(favoriteSpecs.size())&&sanitized[0]==27&&sanitized[1]==23&&sanitized[2]==0);
 const QVector<int> chosen{27,23,0};
 CHECK(orderedSelectedIndices(favoriteBit(0)|favoriteBit(23)|favoriteBit(27),sanitized)==chosen);
 auto malformed=metricOrderFromJson(QJsonArray{27,27,"bad",1.5,-1,999,23},true);
 CHECK(malformed[0]==27&&malformed[1]==23&&malformed.size()==grouped.size());
 auto orderTest=oldSettings;orderTest.overviewEnabled=true;orderTest.overviewOrder=dirty;orderTest.compactOrder={5,4};orderTest.favoriteOrder={2,1};orderTest.expandedOrder=groupDirty;
 auto normalized=normalize(orderTest),roundTrip=settingsFromJson(settingsJson(normalized));
 CHECK(roundTrip.overviewEnabled&&roundTrip.overviewOrder==normalized.overviewOrder&&roundTrip.compactOrder==normalized.compactOrder&&roundTrip.favoriteOrder==normalized.favoriteOrder&&roundTrip.expandedOrder==groupExpected);
 CHECK(roundTrip.overviewOrder!=roundTrip.compactOrder&&roundTrip.compactOrder!=roundTrip.favoriteOrder);
 CHECK(roundTrip.enabledMetrics==oldSettings.enabledMetrics&&roundTrip.overviewMetrics==oldSettings.overviewMetrics&&roundTrip.compactMetrics==oldSettings.compactMetrics&&roundTrip.favoriteMetrics==oldSettings.favoriteMetrics);
 CHECK(resetAppearance(roundTrip).overviewEnabled&&resetAppearance(roundTrip).overviewOrder==roundTrip.overviewOrder&&resetAppearance(roundTrip).expandedOrder==groupExpected);
 const QStringList installedFonts{"Segoe UI","Arial","Courier New"};
 CHECK(resolveFontFamilyPreference("  segoe ui  ",installedFonts)=="Segoe UI");
 CHECK(resolveFontFamilyPreference("Arial",installedFonts)=="Arial");
 CHECK(resolveFontFamilyPreference("Uninstalled font",installedFonts).isEmpty());
 CHECK(resolveFontFamilyPreference(" ",installedFonts).isEmpty());
 CHECK(resolveFontFamilyPreference(QString(129,'x'),installedFonts).isEmpty());
 CHECK(resolveFontFamilyPreference("Arial\nother",installedFonts).isEmpty());
 CHECK(settingsFromJson({}).enabledMetrics==MetricAll);
 CHECK(settingsFromJson({{"enabledMetrics",-1}}).enabledMetrics==MetricAll);
 CHECK(settingsFromJson({{"enabledMetrics",64}}).enabledMetrics==MetricAll);
 CHECK(settingsFromJson({{"enabledMetrics",63}}).enabledMetrics==MetricAll);
 CHECK(settingsFromJson({{"enabledMetrics",int(MetricCpu)}}).enabledMetrics==(MetricCpu|MetricDisk|MetricRam|MetricSystemNetwork));
 CHECK(settingsFromJson({{"enabledMetrics",0}}).enabledMetrics==0);
 CHECK(settingsFromJson({{"enabledMetrics",64},{"metricMaskVersion",2}}).enabledMetrics==(MetricDisk|MetricSystemNetwork));
 CHECK(settingsFromJson({{"enabledMetrics","0"}}).enabledMetrics==MetricAll);
 // 6/8-bit profiles gain new groups, intentional all-off remains all-off.
 CHECK(MetricSystemNetwork==256u&&MetricAll==511u&&selectedMetricCount(MetricAll)==9);
 for(int mask=0;mask<64;++mask)CHECK(settingsFromJson({{"enabledMetrics",mask},{"metricMaskVersion",1}}).enabledMetrics==(mask?quint32(mask)|MetricDisk|MetricRam|MetricSystemNetwork:0u));
 for(int mask=0;mask<256;++mask)CHECK(settingsFromJson({{"enabledMetrics",mask},{"metricMaskVersion",2}}).enabledMetrics==(mask?quint32(mask)|MetricSystemNetwork:0u));
 CHECK(settingsFromJson({{"enabledMetrics",256},{"metricMaskVersion",2}}).enabledMetrics==MetricAll);
 CHECK(settingsFromJson({{"enabledMetrics",256},{"metricMaskVersion",3}}).enabledMetrics==MetricSystemNetwork);
 CHECK(settingsJson(Settings{})["metricMaskVersion"].toInt()==3);
 CHECK(QString::fromLatin1(favoriteSpecs[24].key)=="fps_01low"&&QString::fromLatin1(favoriteSpecs[25].key)=="system_net_down_mbps"&&QString::fromLatin1(favoriteSpecs[26].key)=="system_net_up_mbps");
 CHECK(QString::fromLatin1(favoriteSpecs[13].key)=="mic_peak_dbfs"&&QString::fromLatin1(favoriteSpecs[14].key)=="mic_clip_events"&&QString::fromLatin1(favoriteSpecs[27].key)=="mic_clip_active");
 CHECK(settingsFromJson({{"favoriteMetrics",double(favoriteBit(13))}}).favoriteMetrics==favoriteBit(13));
 CHECK(metricCategory("mic_peak_dbfs")==MetricAudio&&metricCategory("mic_clip_events")==MetricAudio&&metricCategory("mic_clip_active")==MetricAudio);
 Sample mic;mic.elapsedMs=1000;mic.values={{"mic_peak_dbfs",-.1},{"mic_clip_events",1.},{"mic_clip_active",1.}};
 CHECK(measuredMetricCount(mic,MetricAudio,"obs")==1&&!metric(filterDisabledMetrics(mic,MetricCpu),"mic_peak_dbfs"));
 RuleEngine micRules;micRules.evaluate(mic,{},MetricAudio);CHECK(has(micRules.active(),"mic_clip"));mic.elapsedMs=2000;micRules.evaluate(mic,{},MetricAudio);CHECK(has(micRules.active(),"mic_clip")&&micRules.findings().first().count==1);
 mic.elapsedMs=3000;mic.values["mic_clip_events"]=2.;micRules.evaluate(mic,{},MetricAudio);CHECK(micRules.findings().first().count==2);
 mic.elapsedMs=7000;mic.values["mic_clip_active"]=0.;micRules.evaluate(mic,{},MetricAudio);CHECK(!has(micRules.active(),"mic_clip"));
 micRules.evaluate(mic,{},MetricCpu);CHECK(!has(micRules.findings(),"mic_clip"));
 CHECK((CompactDefault&favoriteBit(25))&&CompactBaseIndices.back()==25&&!(FavoriteDefault&favoriteBit(25))&&!(OverviewDefault&favoriteBit(25)));
 CHECK(settingsFromJson({{"compactMetrics",double(favoriteBit(23))},{"favoriteMetrics",0},{"overviewMetrics",0}}).compactMetrics==favoriteBit(23));
 for(quint32 mask=0;mask<=MetricAll;++mask){
  Settings x;x.enabledMetrics=mask;x.live=true;x.mode="stream";x.minutes=15;
  auto y=settingsFromJson(settingsJson(x));CHECK(y.enabledMetrics==mask&&y.live&&y.mode=="stream"&&y.minutes==15);
  CHECK(resetAppearance(y).enabledMetrics==mask);
 }
 Sample s;s.elapsedMs=1000;s.values={{"fps",40.},{"frame_ms_max",160.},{"frame_ms_avg",25.},{"render_lag_pct",9.},{"render_total_delta",60.},{"render_lag_delta",5.},{"encode_lag_pct",10.},{"encode_total_delta",60.},{"network_drop_pct",8.},{"network_total_delta",100.},{"bitrate_kbps",2500.},{"target_kbps",6000.},{"obs_cpu_pct",95.},{"system_cpu_pct",99.},{"gpu_3d_pct",98.},{"gpu_encode_pct",99.},{"audio_buffer_ms",200.},{"audio_sample_rate_hz",48000.},{"temperature_c",99.},{"system_net_down_mbps",50.},{"system_net_up_mbps",0.}};
 const auto filtered=filterDisabledMetrics(s,MetricCpu);
 CHECK(metric(filtered,"obs_cpu_pct")==95.&&metric(filtered,"system_cpu_pct")==99.);
 CHECK(!metric(filtered,"fps")&&!metric(filtered,"render_lag_pct")&&!metric(filtered,"gpu_3d_pct")&&!metric(filtered,"bitrate_kbps")&&!metric(filtered,"audio_buffer_ms"));
 CHECK(!metric(filtered,"system_net_down_mbps")&&filtered.unavailable.value("system_net_down_mbps")==disabledMetricReason());
 CHECK(filtered.unavailable.value("fps")==disabledMetricReason()&&filtered.unavailable.value("gpu_3d_pct")==disabledMetricReason());
 CHECK(measuredMetricCount(filtered,MetricCpu,"obs")==1&&sampleUsable(filtered,MetricCpu,"obs")&&!sampleUsable(filtered,0,"obs"));
 RuleEngine engine;engine.evaluate(s,{{"configured_fps",60.}},MetricAll);CHECK(has(engine.findings(),"render_lag"));CHECK(has(engine.findings(),"encode_lag"));CHECK(has(engine.findings(),"gpu_high"));
 engine.evaluate(s,{{"configured_fps",60.}},MetricCpu);
 CHECK(!has(engine.findings(),"render_lag")&&!has(engine.findings(),"encode_lag")&&!has(engine.findings(),"gpu_high"));
 CHECK(!engine.findings().isEmpty());for(const auto &f:engine.findings())CHECK(f.category.contains(QString::fromUtf8("ЦП"))||f.category.contains(QString::fromUtf8("охлаждение")));
 const auto net=filterDisabledMetrics(s,MetricSystemNetwork);
 CHECK(metric(net,"system_net_down_mbps")==50.&&metric(net,"system_net_up_mbps")==0.&&!metric(net,"bitrate_kbps")&&!metric(net,"network_drop_pct"));
 CHECK(measuredMetricCount(net,MetricSystemNetwork,"obs")==1&&sampleUsable(net,MetricSystemNetwork,"obs"));
 engine.evaluate(net,{},MetricSystemNetwork);CHECK(engine.findings().isEmpty()&&engine.active().isEmpty());
 engine.evaluate(s,{{}},0);CHECK(engine.findings().isEmpty()&&engine.active().isEmpty());
 Settings x;x.enabledMetrics=MetricCpu;Session session;session.begin(x,{},false);
 for(int i=1;i<=12;++i){auto row=filtered;row.elapsedMs=i*1000;session.append(row);}
 CHECK(rating(session,{}).contains(QString::fromUtf8("измеренным")));
 auto report=reportJson(session,{});
 auto cov=report["coverage"].toObject();CHECK(cov["total_groups"]==9&&cov["selected_groups"]==1&&cov["latest_measured_groups"]==1&&cov["selection_fixed_for_observation"]==true);
 CHECK(report["settings"].toObject()["enabledMetrics"]==int(MetricCpu)&&report["summary"].toObject()["fps"].toObject()["valid_count"]==0);
 x.enabledMetrics=0;session.begin(x,{},false);CHECK(rating(session,{}).contains(QString::fromUtf8("отключены")));
 std::cout<<"PASS metric mask defaults/roundtrip all512 + legacy6/8-bit migration, appearance reset preserves mask, disabled null/reason, rule suppression and stale cleanup, selected-only coverage and all-off unknown\n";
}

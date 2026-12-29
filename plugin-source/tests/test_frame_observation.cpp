#include "model.h"
#include "metrics_math.h"
#include "report.h"
#include <QCoreApplication>
#include <iostream>
#include <cmath>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static bool equal(const Sample &s,const char *k,double n){auto v=metric(s,k);return v&&std::abs(*v-n)<1e-8;}
static bool missing(const Sample &s,const char *k){return !metric(s,k)&&s.values.contains(k)&&s.values.value(k).isNull()&&!s.unavailable.value(k).toString().isEmpty();}
static Sample in(qint64 ms,QJsonObject values={}){Sample s;s.elapsedMs=ms;s.values=values;return s;}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);Settings settings;Session session;session.begin(settings,{},true);
 session.append(in(1000,{{"render_total_delta",QJsonValue::Null},{"render_lag_delta",QJsonValue::Null}}));
 CHECK(missing(session.recent.last(),"render_frames_observed")&&missing(session.recent.last(),"render_lag_observed_pct"));
 session.append(in(2000,{{"render_total_delta",100.},{"render_lag_delta",4.},{"network_total_delta",80.},{"network_drop_delta",QJsonValue::Null}}));
 const auto first=session.recent.last();CHECK(equal(first,"render_frames_observed",100)&&equal(first,"render_frames_passed",96)&&equal(first,"render_frames_missed",4)&&equal(first,"render_lag_observed_pct",4));
 CHECK(missing(first,"encode_frames_observed")&&equal(first,"network_frames_observed",80)&&missing(first,"network_frames_dropped")&&missing(first,"network_frames_passed"));
 session.append(in(3000,{{"render_total_delta",200.},{"render_lag_delta",1.},{"encode_total_delta",50.},{"encode_lag_delta",0.},{"network_total_delta",120.},{"network_drop_delta",6.}}));
 const auto second=session.recent.last();CHECK(equal(second,"render_frames_observed",300)&&equal(second,"render_frames_passed",295)&&equal(second,"render_frames_missed",5)&&equal(second,"render_lag_observed_pct",100.*5/300));
 CHECK(equal(second,"encode_frames_passed",50)&&equal(second,"encode_lag_observed_pct",0));
 CHECK(equal(second,"network_frames_observed",200)&&equal(second,"network_frames_passed",114)&&equal(second,"network_frames_dropped",6)&&equal(second,"network_drop_observed_pct",5));
 session.append(in(4000,{{"render_total_delta",10.},{"render_lag_delta",20.},{"encode_total_delta",QJsonValue::Null},{"encode_lag_delta",QJsonValue::Null}}));
 CHECK(missing(session.recent.last(),"render_frames_observed")&&missing(session.recent.last(),"render_frames_missed")&&missing(session.recent.last(),"encode_frames_passed"));
 session.append(in(5000,{{"render_total_delta",0.},{"render_lag_delta",0.}}));CHECK(equal(session.recent.last(),"render_frames_observed",300)&&equal(session.recent.last(),"render_lag_observed_pct",100.*5/300));
 // Actual reset/rollover semantics: PairCounter rejects the first/reset sample.
 detail::PairCounter counter;auto appendCounter=[&](qint64 ms,quint64 total,quint64 lost){auto d=counter.step(total,lost);session.append(d?in(ms,{{"render_total_delta",double(d->total)},{"render_lag_delta",double(d->bad)}}):in(ms,{{"render_total_delta",QJsonValue::Null},{"render_lag_delta",QJsonValue::Null}}));};
 appendCounter(6000,4294967290ULL,100);CHECK(missing(session.recent.last(),"render_frames_observed"));appendCounter(7000,10,0);CHECK(missing(session.recent.last(),"render_frames_passed"));appendCounter(8000,60,2);CHECK(equal(session.recent.last(),"render_frames_observed",350)&&equal(session.recent.last(),"render_frames_missed",7)&&equal(session.recent.last(),"render_frames_passed",343));
 auto totals=session.pairedLossTotals();CHECK(totals["render_observed_total"].toDouble()==350&&totals["render_paired_passed"].toDouble()==343&&totals["network_observed_total"].toDouble()==200&&totals["network_paired_total"].toDouble()==120&&totals["network_loss_pct"].toDouble()==5);
 auto report=reportJson(session,{});CHECK(!report["summary"].toObject().contains("render_frames_passed")&&report["raw_samples"].toArray().last().toObject()["values"].toObject()["render_frames_passed"].toDouble()==343);
 // The session ledger does not require the raw/UI history to retain old samples.
 for(int i=9;i<250;++i)session.append(in(i*1000,{{"render_total_delta",1.},{"render_lag_delta",0.}}));
 CHECK(session.recent.first().elapsedMs>8000&&equal(session.recent.last(),"render_frames_passed",343+241));
 Session zero;zero.begin(settings,{});zero.append(in(1000,{{"render_total_delta",0.},{"render_lag_delta",0.}}));CHECK(equal(zero.recent.last(),"render_frames_observed",0)&&equal(zero.recent.last(),"render_frames_passed",0)&&missing(zero.recent.last(),"render_lag_observed_pct"));
 Session overflow;overflow.begin(settings,{});overflow.append(in(1000,{{"render_total_delta",9007199254740991.},{"render_lag_delta",0.}}));CHECK(equal(overflow.recent.last(),"render_frames_observed",9007199254740991.));overflow.append(in(2000,{{"render_total_delta",1.},{"render_lag_delta",0.}}));CHECK(missing(overflow.recent.last(),"render_frames_observed")&&missing(overflow.recent.last(),"render_frames_passed"));
 Session disabled;settings.enabledMetrics=MetricFps;disabled.begin(settings,{});disabled.append(in(1000,{{"render_total_delta",100.},{"render_lag_delta",2.}}));CHECK(!disabled.recent.last().values.contains("render_frames_observed")&&disabled.pairedLossTotals()["render_paired_total"].isNull());
 CHECK(favoriteSpecs.size()==40);const auto oldMask=favoriteBit(0)|favoriteBit(27);auto old=settingsFromJson({{"overviewMetrics",double(oldMask)},{"overviewOrder",QJsonArray{27,0}}});CHECK(!old.overviewEnabled&&old.overviewMetrics==oldMask&&old.overviewOrder.size()==40&&old.overviewOrder[0]==27&&old.overviewOrder[1]==0);
 const auto newMask=favoriteBit(28)|favoriteBit(31)|favoriteBit(39);old.overviewMetrics=newMask;old.compactMetrics=favoriteBit(29)|favoriteBit(38);auto got=settingsFromJson(settingsJson(old));CHECK(got.overviewMetrics==newMask&&got.compactMetrics==old.compactMetrics);
 std::cout<<"PASS cumulative observed frame totals, passed/missed, independently paired denominators, unsupported network total, bad/reset/rollover/zero/overflow, long live history, disabled group and 40-bit profile migration\n";
}

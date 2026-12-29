#include "attention.h"
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static Sample in(qint64 ms,QJsonObject v={}){Sample s;s.elapsedMs=ms;s.values=v;return s;}
int main(){Settings s;AttentionEngine engine;s.attentionIntervalSeconds=2;s.attentionCooldownSeconds=15;
 const auto active=QJsonObject{{"fps",40.},{"target_frame_ms",1000./60.},{"render_lag_pct",2.},{"encode_lag_pct",QJsonValue::Null},{"network_drop_pct",0.}};
 auto a=engine.evaluate(in(1000,active),s,MetricAll);CHECK(a.keys==QStringList({"fps","render_lag_pct"})&&!a.message.isEmpty());
 auto same=engine.evaluate(in(1500,{}),s,MetricAll);CHECK(same.elapsedMs==1000&&same.keys==a.keys);
 auto clear=engine.evaluate(in(3000,{{"fps",60.},{"target_frame_ms",1000./60.},{"render_lag_pct",0.}}),s,MetricAll);CHECK(clear.keys.isEmpty()&&clear.message.isEmpty());
 auto suppressed=engine.evaluate(in(5000,active),s,MetricAll);CHECK(suppressed.keys==a.keys&&suppressed.message.isEmpty());
 engine.evaluate(in(15000,{}),s,MetricAll);auto later=engine.evaluate(in(17000,active),s,MetricAll);CHECK(!later.message.isEmpty());
 auto unknown=engine.evaluate(in(19000,{{"fps",20.},{"render_lag_pct",QJsonValue::Null},{"network_drop_pct",101.}}),s,MetricAll);CHECK(unknown.keys.isEmpty());
 auto disabledGroup=engine.evaluate(in(21000,active),s,MetricCpu);CHECK(disabledGroup.keys.isEmpty());
 s.attentionEnabled=false;CHECK(engine.evaluate(in(22000,active),s,MetricAll).keys.isEmpty());
 s.attentionEnabled=true;s.attentionDropPct=5.;s.attentionFpsPercent=60;CHECK(engine.evaluate(in(23000,active),s,MetricAll).keys.isEmpty());
 s.attentionCooldownSeconds=1000;s.attentionIntervalSeconds=3;s.attentionFpsPercent=200;s.attentionDropPct=100.;s.comparisonEnabled=true;s.incidentEnabled=true;auto n=normalize(s);auto round=settingsFromJson(settingsJson(n));CHECK(round.attentionCooldownSeconds==120&&round.attentionIntervalSeconds==2&&round.attentionFpsPercent==100&&round.attentionDropPct==25.&&round.comparisonEnabled&&round.incidentEnabled);
 std::cout<<"PASS attention cadence, threshold, recovery, quiet cooldown, no missing/disabled warning, preference persistence\n";
}

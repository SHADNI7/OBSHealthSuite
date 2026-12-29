#include "incident.h"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;} } while(0)
using namespace doctor;
int main(){
 IncidentTracker t;const auto utc=QDateTime::fromMSecsSinceEpoch(1770000000000,Qt::UTC);
 Sample s;s.elapsedMs=1000;s.values["fps"]=60.;s.values["secret"]="rtmp://private/token";s.events={"private token"};s.unavailable["fps"]="secret";
 t.observe(s);t.started(1000);CHECK(!t.stopped(-5,1500,utc));
 t.setEnabled(true);CHECK(!t.stopped(-2,2000,utc)); // failed connection before actual STARTED
 for(int i=1;i<=360;++i){s.elapsedMs=i*1000;s.values["fps"]=i%5==0?QJsonValue(QJsonValue::Null):QJsonValue(59.);t.observe(s);}
 t.started(360000);t.stopping(360100);CHECK(!t.stopped(0,360200,utc)); // normal manual stop
 t.started(360300);t.stopping(360400);const auto a=t.stopped(-8,360500,utc,IncidentErrorHint::Encoder);
 CHECK(a&&a->utc==utc&&a->elapsedMs==360500&&a->code==-8&&!a->reconnect);
 CHECK(a->samples.size()==300&&a->samples.first().elapsedMs==61000&&a->samples.last().elapsedMs==360000);
 CHECK(!metric(a->samples.last(),"fps"));CHECK(a->samples.last().events.isEmpty()&&a->samples.last().unavailable.isEmpty()&&!a->samples.last().values.contains("secret"));
 CHECK(!t.stopped(-8,360600,utc)); // duplicate terminal event
 t.started(361000);CHECK(t.reconnect(361100,utc));CHECK(!t.reconnect(361200,utc));t.recovered(361300);CHECK(!t.reconnect(361500,utc)); // cooldown
 t.recovered(361600);CHECK(t.reconnect(392000,utc));t.recovered(392100);CHECK(t.stopped(-99,423000,utc));
 t.started(424000);CHECK(t.reconnect(424100,utc));CHECK(t.stopped(-8,424200,utc));CHECK(!t.stopped(-8,424201,utc)); // terminal failure always replaces earlier reconnect
 t.started(900000);CHECK(t.stopped(-5,900001,utc)->samples.isEmpty()); // expired history
 CHECK(classifyIncidentError(u"rtmp://secret/key?token=hidden authentication failed")==IncidentErrorHint::Authentication);
 CHECK(classifyIncidentError(u"rtmp://secret/key?token=hidden")==IncidentErrorHint::Unknown);
 const auto d=describeIncident(-99,false,IncidentErrorHint::Dns);CHECK(!d.reason.isEmpty()&&!d.cause.isEmpty()&&!d.actions.isEmpty());
 t.reset();t.started(1);for(int i=1;i<=10000;++i){s.elapsedMs=i;t.observe(s);}const auto bounded=t.stopped(-4,10000,utc);CHECK(bounded&&bounded->samples.size()==incidentSampleLimit);
 t.setEnabled(false);t.started(10001);CHECK(!t.stopped(-5,10002,utc));
 std::cout<<"Incident tracker: opt-in, startup/manual stop, official error, reconnect cooldown, expiry, bounded samples, timestamp and redaction PASS\n";
}

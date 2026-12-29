// Mock C ABI at exact OBS header signatures; does not initialize/output to OBS.
#include "stream_incident_observer.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <cstring>
#include <map>
#include <thread>
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
struct signal_handler{std::map<std::string,std::pair<signal_callback_t,void*>> callbacks;};
struct obs_output{int refs=0;signal_handler handler;};
struct SignalData{obs_output_t *output;long long code;const char *error;bool containsCode;};
extern "C" {
void obs_output_release(obs_output_t *output){--output->refs;}
signal_handler_t *obs_output_get_signal_handler(const obs_output_t *output){return const_cast<signal_handler_t*>(&output->handler);}
void signal_handler_connect(signal_handler_t *h,const char *name,signal_callback_t cb,void *data){h->callbacks[name]={cb,data};}
void signal_handler_disconnect(signal_handler_t *h,const char *name,signal_callback_t cb,void *data){auto it=h->callbacks.find(name);if(it!=h->callbacks.end()&&it->second==std::make_pair(cb,data))h->callbacks.erase(it);}
bool calldata_get_data(const calldata_t *data,const char *name,void *out,size_t bytes){const auto *v=reinterpret_cast<const SignalData*>(data->stack);if(!strcmp(name,"output")&&bytes==sizeof(v->output)){memcpy(out,&v->output,bytes);return true;}if(!strcmp(name,"code")&&v->containsCode&&bytes==sizeof(v->code)){memcpy(out,&v->code,bytes);return true;}return false;}
bool calldata_get_string(const calldata_t *data,const char *name,const char **out){const auto *v=reinterpret_cast<const SignalData*>(data->stack);if(strcmp(name,"last_error"))return false;*out=v->error;return true;}
}
static void fire(obs_output &o,const char *name,SignalData d){auto it=o.handler.callbacks.find(name);if(it==o.handler.callbacks.end())return;calldata_t cd{};cd.stack=reinterpret_cast<uint8_t*>(&d);auto cb=it->second;std::thread t([&]{cb.first(cb.second,&cd);});t.join();}
static obs_output_t *own(obs_output &o){++o.refs;return &o;}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);obs_output a,b;int stops=0,retries=0,recovered=0;doctor::IncidentErrorHint hint=doctor::IncidentErrorHint::Unknown;int code=0;bool timestamp=false;
 {doctor::StreamIncidentObserver o;o.onStopped=[&](int c,doctor::IncidentErrorHint h,qint64 elapsed,QDateTime utc){++stops;code=c;hint=h;timestamp=elapsed>=0&&utc.isValid();};o.onReconnect=[&](qint64,QDateTime){++retries;};o.onRecovered=[&](qint64){++recovered;};
 o.attach(own(a));o.attach(own(a));CHECK(a.refs==1&&a.handler.callbacks.size()==3);fire(a,"stop",{&a,-2,"https://example.invalid/redacted-token authentication failed",true});CHECK(stops==0);app.processEvents();CHECK(stops==1&&code==-2&&hint==doctor::IncidentErrorHint::Authentication&&timestamp);
 fire(a,"stop",{&a,-5,"private",false});fire(a,"stop",{&b,-4,"private",true});app.processEvents();CHECK(stops==1);
 fire(a,"reconnect",{&a,0,nullptr,false});fire(a,"reconnect_success",{&a,0,nullptr,false});app.processEvents();CHECK(retries==1&&recovered==1);
 fire(a,"stop",{&a,-4,"private",true});o.attach(own(b));CHECK(a.refs==0&&a.handler.callbacks.empty()&&b.refs==1);app.processEvents();CHECK(stops==1); // stale queued event dropped
 fire(b,"stop",{&b,-5,"private",true});o.detach();app.processEvents();CHECK(stops==1&&b.refs==0&&b.handler.callbacks.empty());
 o.attach(own(b));fire(b,"stop",{&b,-8,"private",true}); } // queued callback must vanish on destructor
 app.processEvents();CHECK(stops==1&&b.refs==0&&b.handler.callbacks.empty());std::cout<<"OBS signal adapter mock ABI: ownership, queued worker callbacks, sanitized classification, stale identity/generation and destructor PASS\n";
}

#pragma once
#include <obs.h>
#include <callback/signal.h>
#include <callback/calldata.h>
#include <QtCore/QObject>
#include <QtCore/QMetaObject>
#include <QtCore/QThread>
#include <QtCore/QElapsedTimer>
#include <functional>
#include <memory>
#include "incident.h"

namespace doctor {
static_assert(IncidentSuccess==OBS_OUTPUT_SUCCESS&&IncidentBadPath==OBS_OUTPUT_BAD_PATH&&
 IncidentConnectFailed==OBS_OUTPUT_CONNECT_FAILED&&IncidentInvalidStream==OBS_OUTPUT_INVALID_STREAM&&
 IncidentError==OBS_OUTPUT_ERROR&&IncidentDisconnected==OBS_OUTPUT_DISCONNECTED&&
 IncidentUnsupported==OBS_OUTPUT_UNSUPPORTED&&IncidentNoSpace==OBS_OUTPUT_NO_SPACE&&
 IncidentEncodeError==OBS_OUTPUT_ENCODE_ERROR,"OBS output code definitions changed; update incident mapping");
#ifdef OBS_OUTPUT_HDR_DISABLED
static_assert(IncidentHdrDisabled==OBS_OUTPUT_HDR_DISABLED,"OBS HDR-disabled code changed");
#endif
// Owns one ref returned by obs_frontend_get_streaming_output(). Attach, detach,
// callback assignment and destruction belong to owner's Qt thread. OBS invokes
// signal callbacks cross-thread; only enqueue bounded, redacted event data.
class StreamIncidentObserver final:public QObject {
 struct Connection {StreamIncidentObserver *owner;obs_output_t *output;quint64 generation;};
 obs_output_t *output_=nullptr;
 signal_handler_t *signals_=nullptr;
 quint64 generation_=0;
 std::unique_ptr<Connection> context_;
 QElapsedTimer clock_;
 enum class Event {Stop,Reconnect,Recovered};
 static bool matches(Connection *c,calldata_t *params){return c&&params&&calldata_ptr(params,"output")==c->output;}
 static void enqueue(Connection *c,Event e,int code=IncidentSuccess,IncidentErrorHint hint=IncidentErrorHint::Unknown){
  auto *self=c->owner;const auto generation=c->generation;auto *identity=c->output;
  const auto when=self->elapsed();const auto utc=QDateTime::currentDateTimeUtc();
  // Qt drops queued calls when the context QObject is destroyed. Disconnect
  // joins callbacks under libobs's signal mutex before owner can be destroyed.
  QMetaObject::invokeMethod(self,[self,generation,identity,e,code,hint,when,utc]{
   if(self->generation_!=generation||self->output_!=identity)return;
   if(e==Event::Stop){if(self->onStopped)self->onStopped(code,hint,when,utc);}
   else if(e==Event::Reconnect){if(self->onReconnect)self->onReconnect(when,utc);}
   else if(self->onRecovered)self->onRecovered(when);
  },Qt::QueuedConnection);
 }
 static void stopped(void *data,calldata_t *params){
  auto *c=static_cast<Connection*>(data);if(!matches(c,params))return;
  long long rawCode=0;if(!calldata_get_int(params,"code",&rawCode))return; // do not invent abnormal code
  const int code=rawCode<std::numeric_limits<int>::min()||rawCode>std::numeric_limits<int>::max()?IncidentError:int(rawCode);
  // Modern OBS snapshots last_error into stop calldata. Use this rather than
  // fetching a potentially changing encoder string after the callback returns.
  IncidentErrorHint hint=IncidentErrorHint::Unknown;const char *raw=nullptr;
  if(code!=IncidentSuccess&&calldata_get_string(params,"last_error",&raw)&&raw){
   qsizetype n=0;while(n<2048&&raw[n]!='\0')++n;
   const auto temporary=QString::fromUtf8(raw,n);hint=classifyIncidentError(QStringView(temporary));
  }
  enqueue(c,Event::Stop,code,hint);
 }
 static void reconnect(void *data,calldata_t *params){auto *c=static_cast<Connection*>(data);if(matches(c,params))enqueue(c,Event::Reconnect);}
 static void recovered(void *data,calldata_t *params){auto *c=static_cast<Connection*>(data);if(matches(c,params))enqueue(c,Event::Recovered);}
public:
 std::function<void(int,IncidentErrorHint,qint64,QDateTime)> onStopped;
 std::function<void(qint64,QDateTime)> onReconnect;
 std::function<void(qint64)> onRecovered;
 explicit StreamIncidentObserver(QObject *parent=nullptr):QObject(parent){clock_.start();}
 ~StreamIncidentObserver() override{detach();}
 qint64 elapsed() const noexcept{return clock_.elapsed();}
 bool attached()const noexcept{return output_!=nullptr;}
 void attach(obs_output_t *ownedRef){
  #if defined(QT_NO_DEBUG) && !defined(QT_FORCE_ASSERTS)
  Q_ASSERT(QThread::currentThread()==thread());
#else
  if(!(QThread::currentThread()==thread())) QT_PREPEND_NAMESPACE(qt_assert)("QThread::currentThread()==thread()", "plugin-source/src/stream_incident_observer.h", __LINE__);
#endif

  if(ownedRef==output_){if(ownedRef)obs_output_release(ownedRef);return;}
  detach();if(!ownedRef)return;
  output_=ownedRef;signals_=obs_output_get_signal_handler(output_);
  if(!signals_){obs_output_release(output_);output_=nullptr;return;}
  context_=std::make_unique<Connection>(Connection{this,output_,generation_});
  signal_handler_connect(signals_,"stop",&stopped,context_.get());
  signal_handler_connect(signals_,"reconnect",&reconnect,context_.get());
  signal_handler_connect(signals_,"reconnect_success",&recovered,context_.get());
 }
 void detach(){
  #if defined(QT_NO_DEBUG) && !defined(QT_FORCE_ASSERTS)
  Q_ASSERT(QThread::currentThread()==thread());
#else
  if(!(QThread::currentThread()==thread())) QT_PREPEND_NAMESPACE(qt_assert)("QThread::currentThread()==thread()", "plugin-source/src/stream_incident_observer.h", __LINE__);
#endif
++generation_;
  // No Qt lock here: libobs waits for in-flight signal callbacks. The callback
  // only queues a nonblocking invocation, so no UI↔output lock cycle.
  if(signals_&&context_){
   signal_handler_disconnect(signals_,"stop",&stopped,context_.get());
   signal_handler_disconnect(signals_,"reconnect",&reconnect,context_.get());
   signal_handler_disconnect(signals_,"reconnect_success",&recovered,context_.get());
  }
  context_.reset();signals_=nullptr;
  if(output_){auto *out=output_;output_=nullptr;obs_output_release(out);}
 }
};
}

#include <obs-module.h>
#include <obs-frontend-api.h>
#include "telemetry.h"

OBS_DECLARE_MODULE()
MODULE_EXPORT const char* obs_module_name(void){return "OBS Health Suite";}
MODULE_EXPORT const char* obs_module_description(void){return "OBS Health Suite 1.0.6 | Stream Health HUD + OBS Stability Doctor | by SHADNI";}
bool healthHudInit();
void healthHudRegisterSources();
void healthHudShutdown();
void healthHudEvent(obs_frontend_event);
bool healthDoctorInit();
void healthDoctorRegisterSources();
void healthDoctorShutdown();
void healthDoctorEvent(obs_frontend_event);

namespace {
bool ready=false;
void frontend(obs_frontend_event event,void*) {
 if (!ready) return;
 switch(event){
 case OBS_FRONTEND_EVENT_FINISHED_LOADING:
 case OBS_FRONTEND_EVENT_PROFILE_CHANGED:
 case OBS_FRONTEND_EVENT_STREAMING_STARTED:
 case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
 case OBS_FRONTEND_EVENT_RECORDING_STARTED:
 case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
  health_suite::invalidate();break;
 default:break;
 }
 healthHudEvent(event);
 healthDoctorEvent(event);
}
}
bool obs_module_load(void) {
 // Both docks must succeed before registering any scene sources. OBS does
 // not expose a source unregister API, so never leave dangling registrations.
 if(!healthDoctorInit())return false;
 if(!healthHudInit()){healthDoctorShutdown();return false;}
 healthHudRegisterSources();
 healthDoctorRegisterSources();
 ready=true;
 obs_frontend_add_event_callback(frontend,nullptr);
 blog(LOG_INFO,"[OBS Health Suite] loaded two independent docks (1.0.6)");
 return true;
}
void obs_module_unload(void) {
 if(!ready)return;
 ready=false;
 obs_frontend_remove_event_callback(frontend,nullptr);
 healthDoctorShutdown();
 healthHudShutdown();
}
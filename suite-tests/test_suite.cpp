#include "telemetry.h"
#include <obs-frontend-api.h>
#include <cassert>
#include <chrono>
#include <thread>
#include <vector>
#include <string>
#include <iostream>

static os_cpu_usage_info_t cpu;
static int starts{},queries{},stops{},fpsQueries{},callbacksAdded{},callbacksRemoved{};
static double fpsResult=60.;
static callback cb=nullptr;
static bool doctorOK=true,hudOK=true;
static std::vector<std::string> ops;
os_cpu_usage_info_t* os_cpu_usage_info_start(){++starts;return &cpu;}
void os_cpu_usage_info_destroy(os_cpu_usage_info_t* h){assert(h==&cpu);++stops;}
double os_cpu_usage_info_query(os_cpu_usage_info_t* h){assert(h==&cpu);++queries;return 12.5;}
double obs_get_active_fps(){++fpsQueries;return fpsResult;}
void blog(int,const char*, ...){}
void obs_frontend_add_event_callback(callback f,void*){assert(!cb);cb=f;++callbacksAdded;}
void obs_frontend_remove_event_callback(callback f,void*){assert(cb==f);cb=nullptr;++callbacksRemoved;}
bool healthDoctorInit(){ops.push_back("doctor.init");return doctorOK;}
bool healthHudInit(){ops.push_back("hud.init");return hudOK;}
void healthHudRegisterSources(){ops.push_back("hud.source");}
void healthDoctorRegisterSources(){ops.push_back("doctor.source");}
void healthHudShutdown(){ops.push_back("hud.shutdown");}
void healthDoctorShutdown(){ops.push_back("doctor.shutdown");}
void healthHudEvent(obs_frontend_event){ops.push_back("hud.event");}
void healthDoctorEvent(obs_frontend_event){ops.push_back("doctor.event");}
bool obs_module_load(void);
void obs_module_unload(void);

int main(){
 using namespace health_suite;
 auto a=cpuStart();auto b=cpuStart();
 assert(a==b&&starts==1);
 assert(cpuQuery(a)==-1 && queries==0);
 std::this_thread::sleep_for(std::chrono::milliseconds(960));
 assert(cpuQuery(a)==12.5&&cpuQuery(b)==12.5&&queries==1);
 cpuStop(a);assert(stops==0&&cpuQuery(b)==12.5);
 cpuStop(b);assert(stops==1&&cpuQuery(b)==-1);
 assert(fps()==60&&fpsQueries==1);fpsResult=30;
 assert(fps()==60&&fpsQueries==1);invalidate();assert(fps()==30&&fpsQueries==2);
 doctorOK=false;assert(!obs_module_load());assert((ops==std::vector<std::string>{"doctor.init"}));ops.clear();
 doctorOK=true;hudOK=false;assert(!obs_module_load());assert((ops==std::vector<std::string>{"doctor.init","hud.init","doctor.shutdown"}));ops.clear();
 hudOK=true;assert(obs_module_load());assert((ops==std::vector<std::string>{"doctor.init","hud.init","hud.source","doctor.source"}));assert(callbacksAdded==1&&cb!=nullptr);ops.clear();
 cb(OBS_FRONTEND_EVENT_PROFILE_CHANGED,nullptr);assert((ops==std::vector<std::string>{"hud.event","doctor.event"}));assert(fps()==30&&fpsQueries==3);ops.clear();
 obs_module_unload();assert(!cb&&callbacksRemoved==1&&((ops==std::vector<std::string>{"doctor.shutdown","hud.shutdown"})));
 obs_module_unload();assert(callbacksRemoved==1);
 std::cout<<"PASS: shared CPU lifecycle, FPS cache, dock rollback, single callback, source registration and unload ordering\n";
}
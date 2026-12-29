#include "telemetry.h"
#include <chrono>
#include <mutex>
#include <cmath>

namespace health_suite {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto cpuTtl=std::chrono::milliseconds(900);
constexpr auto fpsTtl=std::chrono::milliseconds(750);
std::mutex access;
os_cpu_usage_info_t* handle=nullptr;
unsigned users=0;
double cpuValue=-1.0;
double fpsValue=0.0;
Clock::time_point cpuTime{}, fpsTime{};
}
os_cpu_usage_info_t* cpuStart() {
 std::lock_guard guard(access);
 if (!handle) {
  handle=os_cpu_usage_info_start();
  cpuTime=Clock::now();
  cpuValue=-1;
 }
 if(handle) ++users;
 return handle;
}
double cpuQuery(os_cpu_usage_info_t* device) {
 std::lock_guard guard(access);
 if (!device || device!=handle) return -1;
 const auto now=Clock::now();
 if(now-cpuTime>=cpuTtl) {
  const double result=os_cpu_usage_info_query(handle);
  cpuValue=std::isfinite(result)?result:-1;
  cpuTime=now;
 }
 return cpuValue;
}
void cpuStop(os_cpu_usage_info_t* device) {
 std::lock_guard guard(access);
 if (!device || device!=handle || !users) return;
 if(--users==0){os_cpu_usage_info_destroy(handle);handle=nullptr;cpuValue=-1;cpuTime={};}
}
double fps() {
 std::lock_guard guard(access);
 const auto now=Clock::now();
 if(fpsTime==Clock::time_point{} || now-fpsTime>=fpsTtl) {
  fpsValue=obs_get_active_fps();fpsTime=now;
 }
 return fpsValue;
}
void invalidate(){std::lock_guard guard(access);fpsTime={};}
}
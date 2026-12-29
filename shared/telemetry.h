#pragma once
#include <obs.h>
#include <util/platform.h>
namespace health_suite {
os_cpu_usage_info_t* cpuStart();
double cpuQuery(os_cpu_usage_info_t* handle);
void cpuStop(os_cpu_usage_info_t* handle);
double fps();
void invalidate();
}
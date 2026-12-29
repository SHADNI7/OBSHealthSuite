#pragma once
struct os_cpu_usage_info_t {};
os_cpu_usage_info_t* os_cpu_usage_info_start();
double os_cpu_usage_info_query(os_cpu_usage_info_t*);
void os_cpu_usage_info_destroy(os_cpu_usage_info_t*);
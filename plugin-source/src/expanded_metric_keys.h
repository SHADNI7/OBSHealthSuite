#pragma once
#include <QString>
#include <QStringList>
#include <array>
namespace doctor::ui_detail {
struct ExpandedMetricKeys {QString primary;QStringList extra;};
// One shared definition for main expanded cards and independent mirror windows.
inline ExpandedMetricKeys expandedMetricKeys(int group,const QString &bitratePrimary){switch(group){
 case 0:return {QStringLiteral("fps"),{QStringLiteral("frame_ms_avg"),QStringLiteral("frame_ms_max"),QStringLiteral("fps_1low"),QStringLiteral("fps_01low")}};
 case 1:return {bitratePrimary,bitratePrimary==QLatin1String("record_bitrate_kbps")?QStringList{QStringLiteral("bitrate_kbps")}:QStringList{QStringLiteral("target_kbps"),QStringLiteral("congestion_pct"),QStringLiteral("reconnecting")}};
 case 2:return {QStringLiteral("render_lag_pct"),{QStringLiteral("encode_lag_pct"),QStringLiteral("network_drop_pct")}};
 case 3:return {QStringLiteral("system_cpu_pct"),{QStringLiteral("obs_cpu_pct")}};
 case 4:return {QStringLiteral("system_gpu_pct"),{QStringLiteral("gpu_3d_pct"),QStringLiteral("gpu_encode_pct")}};
 case 5:return {QStringLiteral("mic_peak_dbfs"),{QStringLiteral("mic_clip_active"),QStringLiteral("mic_clip_events"),QStringLiteral("mic_last_clip_ms")}};
 case 6:return {QStringLiteral("disk_active_pct"),{QStringLiteral("disk_read_mbps"),QStringLiteral("disk_write_mbps"),QStringLiteral("disk_queue_depth"),QStringLiteral("disk_latency_ms")}};
 case 7:return {QStringLiteral("ram_load_pct"),{QStringLiteral("ram_available_gib"),QStringLiteral("ram_total_gib"),QStringLiteral("ram_commit_total_gib"),QStringLiteral("ram_commit_limit_gib"),QStringLiteral("ram_commit_pct"),QStringLiteral("ram_page_reads_per_sec")}};
 case 8:return {QStringLiteral("system_net_down_mbps"),{QStringLiteral("system_net_up_mbps")}};
 default:return {};
}}
}

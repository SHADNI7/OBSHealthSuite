#pragma once
#include "model.h"
#include <obs-frontend-api.h>
#include <util/config-file.h>
#include <array>
namespace doctor {
inline constexpr const char *profileSection="OBSStabilityDoctor";
using Hotkeys=std::array<obs_hotkey_id,3>;
inline Settings readProfile(const Hotkeys &keys){
 Settings s;
 auto cfg=obs_frontend_get_profile_config();if(!cfg)return s;
 const char *raw=config_get_string(cfg,profileSection,"json");
 auto d=raw?obs_data_create_from_json(raw):nullptr;
 if(!d)d=obs_data_create();
 if(!d)return s;
 // Shared parser handles missing old V1.0 fields and invalid types; hotkeys
 // are still restored through the native OBS data API below.
 if(raw)s=settingsFromJson(QJsonDocument::fromJson(QByteArray(raw)).object());
 const char *names[]={"start","stop","export"};
 for(size_t n=0;n<keys.size();++n){
  if(keys[n]==OBS_INVALID_HOTKEY_ID)continue;
  auto a=obs_data_get_array(d,names[n]);
  if(!a)a=obs_data_array_create();
  if(a){obs_hotkey_load(keys[n],a);obs_data_array_release(a);}
 }
 obs_data_release(d);return normalize(s);
}
inline bool writeProfile(Settings settings,const Hotkeys &keys){
 auto cfg=obs_frontend_get_profile_config();if(!cfg)return false;
 const auto s=normalize(settings);auto d=obs_data_create();if(!d)return false;
 obs_data_set_int(d,"minutes",s.minutes);obs_data_set_string(d,"mode",s.mode.toUtf8().constData());
 obs_data_set_bool(d,"compact",s.compact);obs_data_set_bool(d,"controlsCollapsed",s.controlsCollapsed);obs_data_set_int(d,"favoriteMetrics",static_cast<long long>(s.favoriteMetrics));obs_data_set_int(d,"overviewMetrics",static_cast<long long>(s.overviewMetrics));obs_data_set_bool(d,"overviewCollapsed",s.overviewCollapsed);obs_data_set_bool(d,"overviewEnabled",s.overviewEnabled);obs_data_set_int(d,"compactMetrics",static_cast<long long>(s.compactMetrics));obs_data_set_bool(d,"live",s.live);
 obs_data_set_string(d,"micSourceUuid",s.micSourceUuid.toUtf8().constData());obs_data_set_string(d,"theme",s.theme.toUtf8().constData());obs_data_set_string(d,"fontFamily",s.fontFamily.toUtf8().constData());
 obs_data_set_bool(d,"attentionEnabled",s.attentionEnabled);obs_data_set_int(d,"attentionFpsPercent",s.attentionFpsPercent);obs_data_set_double(d,"attentionDropPct",s.attentionDropPct);obs_data_set_int(d,"attentionCooldownSeconds",s.attentionCooldownSeconds);obs_data_set_int(d,"attentionIntervalSeconds",s.attentionIntervalSeconds);
 obs_data_set_bool(d,"comparisonEnabled",s.comparisonEnabled);obs_data_set_bool(d,"incidentEnabled",s.incidentEnabled);obs_data_set_bool(d,"alwaysOnTop",s.alwaysOnTop);obs_data_set_bool(d,"popoutAlwaysOnTop",s.popoutAlwaysOnTop);obs_data_set_int(d,"popoutX",s.popoutX);obs_data_set_int(d,"popoutY",s.popoutY);obs_data_set_int(d,"popoutW",s.popoutW);obs_data_set_int(d,"popoutH",s.popoutH);obs_data_set_int(d,"popoutDensity",s.popoutDensity);obs_data_set_bool(d,"advancedDiskEnabled",s.advancedDiskEnabled);obs_data_set_bool(d,"advancedCpuFrequencyEnabled",s.advancedCpuFrequencyEnabled);obs_data_set_bool(d,"advancedVramEnabled",s.advancedVramEnabled);
 obs_data_set_int(d,"popoutMetrics",static_cast<long long>(s.popoutMetrics));obs_data_set_int(d,"expandedDetailPins",s.expandedDetailPins);const auto detailGeometryBytes=QJsonDocument(expandedDetailGeometryJson(s)).toJson(QJsonDocument::Compact);obs_data_set_string(d,"expandedDetailGeometry",detailGeometryBytes.constData());
 obs_data_set_int(d,"fontPointSize",s.fontPointSize);obs_data_set_int(d,"enabledMetrics",s.enabledMetrics);obs_data_set_int(d,"metricMaskVersion",3);
 // Native OBS data arrays contain objects, not scalar integers; store bounded
 // index arrays as compact JSON strings in the existing plugin profile object.
 auto saveOrder=[&](const char *name,const QVector<int> &order){
  const auto bytes=QJsonDocument(metricOrderJson(order)).toJson(QJsonDocument::Compact);obs_data_set_string(d,name,bytes.constData());
 };
 saveOrder("overviewOrder",s.overviewOrder);saveOrder("compactOrder",s.compactOrder);saveOrder("favoriteOrder",s.favoriteOrder);saveOrder("expandedOrder",s.expandedOrder);saveOrder("popoutOrder",s.popoutOrder);
 const char *names[]={"start","stop","export"};
 for(size_t n=0;n<keys.size();++n){
  if(keys[n]==OBS_INVALID_HOTKEY_ID)continue;
  auto a=obs_hotkey_save(keys[n]);if(a){obs_data_set_array(d,names[n],a);obs_data_array_release(a);}
 }
 // Only this plugin's own section is changed. OBS writes its profile normally.
 config_set_string(cfg,profileSection,"json",obs_data_get_json(d));obs_data_release(d);
 return config_save_safe(cfg,"tmp","bak")==CONFIG_SUCCESS;
}
}



// Linux fixture for the actual profile read/write entry points; OBS C APIs
// are replaced with a deliberately small in-memory implementation.
#include "settings.h"
#include <iostream>
using namespace doctor;
struct obs_data {QJsonObject object;QByteArray bytes;};
struct obs_data_array {QJsonArray array;};
struct config_data {QMap<QString,QByteArray> values;int saves=0;};
static config_data fixture;
static QMap<obs_hotkey_id,QJsonArray> hotkeys;
static bool available=true,canSave=true;
static QString key(const char *section,const char *name){return QString::fromUtf8(section)+"/"+QString::fromUtf8(name);}
extern "C" {
config_t *obs_frontend_get_profile_config(void){return available?&fixture:nullptr;}
const char *config_get_string(config_t *c,const char *section,const char *name){auto i=c->values.constFind(key(section,name));return i==c->values.cend()?nullptr:i->constData();}
void config_set_string(config_t *c,const char *section,const char *name,const char *value){c->values[key(section,name)]=QByteArray(value);}
int config_save_safe(config_t *c,const char *temp,const char *backup){if(QByteArray(temp)!="tmp"||QByteArray(backup)!="bak")return -1;++c->saves;return canSave?CONFIG_SUCCESS:-1;}
obs_data_t *obs_data_create(void){return new obs_data;}
obs_data_t *obs_data_create_from_json(const char *j){const auto doc=QJsonDocument::fromJson(j);if(!doc.isObject())return nullptr;return new obs_data{doc.object(),{}};}
void obs_data_release(obs_data_t *d){delete d;}
const char *obs_data_get_json(obs_data_t *d){d->bytes=QJsonDocument(d->object).toJson(QJsonDocument::Compact);return d->bytes.constData();}
void obs_data_set_int(obs_data_t *d,const char *n,long long v){d->object[n]=double(v);}
void obs_data_set_double(obs_data_t *d,const char *n,double v){d->object[n]=v;}
void obs_data_set_string(obs_data_t *d,const char *n,const char *v){d->object[n]=QString::fromUtf8(v);}
void obs_data_set_bool(obs_data_t *d,const char *n,bool v){d->object[n]=v;}
obs_data_array_t *obs_data_array_create(void){return new obs_data_array;}
obs_data_array_t *obs_data_get_array(obs_data_t *d,const char *n){auto v=d->object.value(n);return v.isArray()?new obs_data_array{v.toArray()}:nullptr;}
void obs_data_array_release(obs_data_array_t *a){delete a;}
void obs_data_set_array(obs_data_t *d,const char *n,obs_data_array_t *a){d->object[n]=a->array;}
void obs_hotkey_load(obs_hotkey_id id,obs_data_array_t *d){hotkeys[id]=d->array;}
obs_data_array_t *obs_hotkey_save(obs_hotkey_id id){return new obs_data_array{hotkeys.value(id)};}
}
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
 Hotkeys keys{1,2,3};fixture.values["General/Name"]="Original";fixture.values["Video/FPS"]="60";
 fixture.values["OBSStabilityDoctor/json"]=R"({"mode":"record","minutes":15,"start":[{"key":"OBS_KEY_A"}]})";
 auto original=readProfile(keys);CHECK(original.mode=="record"&&original.minutes==15&&original.compact&&!original.live&&original.theme=="cyan"&&original.fontPointSize==10&&original.enabledMetrics==MetricAll&&!original.controlsCollapsed&&original.favoriteMetrics==FavoriteDefault&&original.compactMetrics==CompactDefault&&original.overviewMetrics==OverviewDefault&&!original.overviewCollapsed&&!original.overviewEnabled&&original.popoutDensity==1);CHECK(hotkeys[1].size()==1&&hotkeys[2].isEmpty());CHECK(original.overviewOrder==defaultDisplayOrder()&&original.compactOrder==defaultDisplayOrder()&&original.favoriteOrder==defaultFavoritesOrder()&&original.expandedOrder==defaultGroupOrder());
 auto next=original;next.popoutDensity=2;next.live=true;next.micSourceUuid="12345678-9abc-4def-8123-456789abcdef";next.compact=false;next.theme="violet";next.fontFamily="Example Font";next.fontPointSize=17;next.enabledMetrics=MetricFps|MetricCpu|MetricSystemNetwork;next.controlsCollapsed=true;next.favoriteMetrics=favoriteBit(2)|favoriteBit(26);next.compactMetrics=favoriteBit(1)|favoriteBit(25);next.overviewMetrics=favoriteBit(10)|favoriteBit(24);next.overviewCollapsed=true;next.overviewEnabled=true;next.overviewOrder=normalizeMetricOrder({24,10},true);next.compactOrder=normalizeMetricOrder({25,1},true);next.favoriteOrder=normalizeMetricOrder({26,2});next.expandedOrder=normalizeGroupOrder({8,3,0});
 CHECK(writeProfile(next,keys));CHECK(fixture.saves==1&&fixture.values["General/Name"]=="Original"&&fixture.values["Video/FPS"]=="60"&&fixture.values.size()==3);
 CHECK(QJsonDocument::fromJson(fixture.values["OBSStabilityDoctor/json"]).object()["metricMaskVersion"].toInt()==3);
 const auto got=readProfile(keys);CHECK(got.micSourceUuid==next.micSourceUuid&&got.mode=="record"&&got.minutes==15&&!got.compact&&got.live&&got.theme=="violet"&&got.fontFamily=="Example Font"&&got.fontPointSize==17&&got.enabledMetrics==(MetricFps|MetricCpu|MetricSystemNetwork)&&got.controlsCollapsed&&got.favoriteMetrics==next.favoriteMetrics&&got.compactMetrics==next.compactMetrics&&got.overviewMetrics==next.overviewMetrics&&got.overviewCollapsed&&got.overviewEnabled&&got.popoutDensity==2);CHECK(hotkeys[1].size()==1);CHECK(got.overviewOrder==next.overviewOrder&&got.compactOrder==next.compactOrder&&got.favoriteOrder==next.favoriteOrder&&got.expandedOrder==next.expandedOrder);
 CHECK(writeProfile(resetAppearance(got),keys));auto defaults=readProfile(keys);CHECK(defaults.micSourceUuid==next.micSourceUuid&&defaults.compact&&defaults.live&&defaults.mode=="record"&&defaults.minutes==15&&defaults.theme=="cyan"&&defaults.fontFamily.isEmpty()&&defaults.fontPointSize==10&&defaults.enabledMetrics==(MetricFps|MetricCpu|MetricSystemNetwork)&&!defaults.controlsCollapsed&&defaults.favoriteMetrics==next.favoriteMetrics&&defaults.compactMetrics==next.compactMetrics&&defaults.overviewMetrics==next.overviewMetrics&&!defaults.overviewCollapsed&&defaults.overviewEnabled&&defaults.popoutDensity==2);
 CHECK(defaults.overviewOrder==next.overviewOrder&&defaults.compactOrder==next.compactOrder&&defaults.favoriteOrder==next.favoriteOrder&&defaults.expandedOrder==next.expandedOrder);
 // When loading a profile, the GUI/controller resolves the actual installed
 // family before applying and saving. Missing selections converge to the
 // same system-default preference in the main and auxiliary docks.
 auto missingFont=got;missingFont.fontFamily="Removed family";
 CHECK(writeProfile(missingFont,keys));auto fallback=readProfile(keys);
 CHECK(fallback.fontFamily=="Removed family");
 fallback.fontFamily=resolveFontFamilyPreference(fallback.fontFamily,QStringList{"Arial","Segoe UI"});
 CHECK(fallback.fontFamily.isEmpty()&&writeProfile(fallback,keys));
 auto reloaded=readProfile(keys);CHECK(reloaded.fontFamily.isEmpty()&&reloaded.fontPointSize==missingFont.fontPointSize&&reloaded.overviewOrder==missingFont.overviewOrder&&reloaded.enabledMetrics==missingFont.enabledMetrics);
 // Ten theme IDs survive native profile saves without changing other prefs.
 for(QString theme:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"}){
  auto themed=next;themed.theme=theme;CHECK(writeProfile(themed,keys));
  auto restored=readProfile(keys);CHECK(restored.theme==theme&&restored.fontPointSize==next.fontPointSize&&restored.enabledMetrics==next.enabledMetrics&&restored.expandedOrder==next.expandedOrder);
 }
 auto hidden=next;hidden.overviewEnabled=false;CHECK(writeProfile(hidden,keys));const auto hiddenRoundTrip=readProfile(keys);CHECK(!hiddenRoundTrip.overviewEnabled&&hiddenRoundTrip.overviewOrder==next.overviewOrder&&hiddenRoundTrip.overviewMetrics==next.overviewMetrics&&hiddenRoundTrip.overviewCollapsed==next.overviewCollapsed);
 canSave=false;CHECK(!writeProfile(next,keys));available=false;CHECK(!writeProfile(next,keys)&&!readProfile(keys).live);
 std::cout<<"PASS actual profile read/write API fixture: backward defaults, native JSON keys, explicit Save, theme/font/live roundtrip, hotkeys and unrelated settings preserved, appearance reset, failure paths. Mock OBS APIs only.\n";
}

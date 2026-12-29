#include <QDataStream>
#include <memory>
#include <vector>
#include "dock_controls.h"
#include "dock_scroll_host.h"
#include "strip_scene.h"

// All QPainter work, transition state and metric reads live on the Qt GUI thread.
// The OBS graphics thread sees only an immutable implicitly-shared QImage.
// Registry snapshots retain each OBS source until painting is finished; the GUI
// never holds registry while painting or calling frontend/graphics APIs.
namespace hudintegration {
using Ref = std::shared_ptr<obs_source_t>;
Ref ref(obs_source_t *s) { return s ? Ref(s, obs_source_release) : Ref{}; }
constexpr auto SourceId = "stream_health_hud";
bool isHud(obs_source_t *s) {
 const char *id=s?obs_source_get_unversioned_id(s):nullptr;
 return id && strcmp(id,SourceId)==0;
}
bool cellVisible(const J &j,int i,bool dock) {return hudWidgetVisible(j,i,dock);}
bool drawsGraph(const J &j,int i,bool dock) {
 int layout=val(j,"layout",dock?1:0,0,5);
 return layout!=3 && (layout!=5||j["stripGraphs"].toBool()) &&
        !j["plain"].toBool() && hudanim::validSample(dataHud->cells[i].value);
}
QByteArray signature(const J &j,bool dock) {
 QByteArray bytes;QDataStream out(&bytes,QIODevice::WriteOnly);
 for(int i=0;i<26;i++) if(cellVisible(j,i,dock)){
  const auto &c=dataHud->cells[i];
  out<<qint32(i)<<c.text<<qint32(c.severity);
  if(drawsGraph(j,i,dock)){
   out<<c.value<<c.max<<c.right;
   int window=i==8||i==9?val(j,"audioWindow",20,10,30):val(j,"window",60,10,300);
   qsizetype start=std::max(qsizetype(0), c.history.size()-window);
   out<<qint32(c.history.size()-start);
   for(auto k=start;k<c.history.size();++k)out<<c.history[k];
  }
 }
 return bytes;
}
int motionDuration(const J &j,bool dock) {
 if(j["reduce"].toBool()||j["eco"].toBool())return 0;
 bool textMotion=false;
 int layout=val(j,"layout",dock?1:0,0,5);
 for(int i=0;i<26;i++)if(cellVisible(j,i,dock)){
  auto &c=dataHud->cells[i];
  if(drawsGraph(j,i,dock) && val(j,"graphAnimation",1,0,3)!=0 && c.history.size()>1)return 1000;
  if(layout!=5&&i<privateStart&&!c.previous.isEmpty()&&c.text!=c.previous)textMotion=true;
 }
 return textMotion?200:0;
}
struct PaintCache {
 J options;
 QByteArray lastSignature;
 QImage image;
 double dpi=0;
 quint64 generation=~quint64(0);
 qint64 started=0,lastPaint=-1000;
 int motionMs=0;
 bool valid=false;
 bool moving() const{return motionMs>0;}
 void clear(){*this=PaintCache{};}
 // Return true only if a fresh base image was rendered. Stable metrics and
 // unchanged presets reuse the last image. Graph frames cap at ~15 Hz.
 bool refresh(const J &j,bool dock,double ratio,quint64 gen,qint64 now){
  bool settingsChanged=!valid||options!=j||dpi!=ratio;
  bool dirty=false;
  if(settingsChanged||generation!=gen){
   auto sig=signature(j,dock);
   if(settingsChanged||sig!=lastSignature){
    options=j;dpi=ratio;lastSignature=std::move(sig);
    if(settingsChanged){loadFont(j);motionMs=0;}
    else{motionMs=motionDuration(j,dock);started=now;}
    dirty=true;
   }
   generation=gen;
  }
  bool finished=motionMs&&now-started>=motionMs;
  if(!dirty&&!finished&&(!motionMs||now-lastPaint<66))return false;
  double phase=motionMs?qBound(0.,double(now-started)/1000.,1.):1.;
  if(finished){phase=1.;motionMs=0;}
  image=draw(j,dock,ratio,phase,true);
  lastPaint=now;valid=true;
  return true;
 }
};
}
struct Source {
 obs_source_t* self;
 QMutex mutex;
 J options;
 quint64 revision=0;
 QImage frame,activeFrame;
 qint64 key=-1,activeKey=-1;
 gs_texture_t *texture=nullptr,*activeTexture=nullptr;
 std::atomic_uint32_t width{256},height{96};
 // GUI-thread-only state (lifetime guarded by retained OBS refs).
 hudintegration::PaintCache cache;
 hudanim::Transition transition;
 bool wanted=false,wasShowing=false;
 quint64 publishedRevision=~quint64(0);
 double lastProgress=-1;
 int lastMode=-1,lastAnchor=-1;
 // Active indicator is a bounded independent image, never a full HUD repaint.
 // All scheduler fields are GUI-thread-only; only activeFrame is shared.
 bool activeTicking=false,visibilityTicking=false;
 qint64 lastActivePaint=-1000;
 quint64 activeRevision=~quint64(0);
 int activeWidth=0,activeHeight=0;
 explicit Source(obs_source_t*s):self(s){}
 ~Source(){obs_enter_graphics();if(texture)gs_texture_destroy(texture);if(activeTexture)gs_texture_destroy(activeTexture);obs_leave_graphics();}
 void update(obs_data_t*d){
  J j=QJsonDocument::fromJson(obs_data_get_string(d,"preset")).object();
  for(auto k:{"layout","theme"})if(obs_data_has_user_value(d,k)&&obs_data_get_int(d,k)>=0)j[k]=int(obs_data_get_int(d,k));
  if(obs_data_has_user_value(d,"hudVisible"))j["hudVisible"]=obs_data_get_bool(d,"hudVisible");
  else obs_data_set_default_bool(d,"hudVisible",j["hudVisible"].toBool(true));
  QMutexLocker lock(&mutex);if(options!=j){options=j;++revision;activeFrame={};}
 }
 J snapshot(){QMutexLocker lock(&mutex);return options;}
 void publish(QImage img,quint64 rev,bool baseChanged,QImage overlay,bool overlayChanged){
  QMutexLocker lock(&mutex);
  if(revision!=rev)return; // concurrent OBS property update: never publish stale settings
  if(baseChanged){
   if(!img.isNull()){width=img.width();height=img.height();}
   frame=std::move(img);publishedRevision=rev;
  }
  if(overlayChanged)activeFrame=std::move(overlay);
 }
 bool paint(quint64 generation,qint64 now){
  J j;quint64 rev;
  {QMutexLocker lock(&mutex);j=options;rev=revision;}
  if(!obs_source_showing(self)){
   // OBS eye/scene hide makes render unavailable immediately; do not generate
   // any images until OBS shows the source again. Preserve dimensions for anchors.
   if(wasShowing){cache.clear();transition=hudanim::Transition{};wanted=false;lastProgress=-1;{QMutexLocker lock(&mutex);frame={};activeFrame={};}}
   activeTicking=false;visibilityTicking=false;lastActivePaint=-1000;activeRevision=~quint64(0);activeWidth=activeHeight=0;
   wasShowing=false;return false;
  }
  bool newShowing=!wasShowing;wasShowing=true;
  bool want=j["hudVisible"].toBool(true)&&hudWantsVisible(j,false);
  bool noMotion=j["reduce"].toBool()||j["eco"].toBool();
  int duration=val(j,"durationMs",550,100,2000);
  if(newShowing||want!=wanted){
   wanted=want;
   int mode=noMotion?0:val(j,want?"showAnimation":"hideAnimation",1,0,7);
   transition.start(want,duration,mode,now);
  }else if(noMotion&&transition.active(now))transition.start(want,0,0,now);
  double progress=transition.value(now);
  int mode=transition.mode,anchor=val(j,"anchor",0,0,4);
  bool fresh=false;
  if(want)fresh=cache.refresh(j,false,val(j,"scale",100,50,300)/100.,generation,now);
  // Hide animation holds the last completed base frame; never rerender graphs
  // just to fade out. At 0, release the cached image and upload nothing.
  bool change=fresh||newShowing||progress!=lastProgress||mode!=lastMode||
              anchor!=lastAnchor||publishedRevision!=rev;
  // The active-state overlay is visible only after a show has completed,
  // and disappears before a hide begins. Off/reduce/eco/fully hidden states
  // never create, repaint or upload an overlay.
  const bool transitioning=transition.active(now);visibilityTicking=transitioning;
  const bool activeWanted=want&&!noMotion&&!transitioning&&progress>=1.&&!cache.image.isNull()&&hudActiveOverlayNeeded(j);
  QImage overlay;
  bool overlayChanged=false;
  if(activeWanted){
   int w=cache.image.width(),h=std::min(8,cache.image.height());
   if(!activeTicking||activeRevision!=rev||activeWidth!=w||activeHeight!=h||now-lastActivePaint>=66){
    double phase=double(now%1200)/1200.;
    overlay=drawActiveOverlay(j,w,h,phase);
    overlayChanged=true;lastActivePaint=now;activeRevision=rev;activeWidth=w;activeHeight=h;
   }
  }else if(activeTicking){overlayChanged=true;activeRevision=~quint64(0);}
  activeTicking=activeWanted;
  if(change||overlayChanged){
   QImage img;
   if(change&&progress>0&&!cache.image.isNull())
    img=progress>=1.?cache.image:composeVisibility(cache.image,mode,progress,anchor);
   // Single locked publication avoids showing an active strip over a fading
   // base or reusing one at incorrect dimensions during a layout update.
   publish(std::move(img),rev,change,std::move(overlay),overlayChanged);
   if(change){lastProgress=progress;lastMode=mode;lastAnchor=anchor;}
  }
  if(!want&&progress<=0.)cache.clear();
  return transitioning||(want&&cache.moving());
 }
 // Graphics thread: upload only when the GUI publishes different bytes.
 void render(gs_effect_t*effect){
  if(!effect)return;
  QImage img,overlay;{QMutexLocker lock(&mutex);img=frame;overlay=activeFrame;}
  if(img.isNull())return;
  if(texture&&(gs_texture_get_width(texture)!=uint32_t(img.width())||gs_texture_get_height(texture)!=uint32_t(img.height()))){
   gs_texture_destroy(texture);texture=nullptr;key=-1;
  }
  if(!texture){texture=gs_texture_create(img.width(),img.height(),GS_RGBA,1,nullptr,GS_DYNAMIC);key=-1;}
  if(!texture)return;
  if(key!=img.cacheKey()){gs_texture_set_image(texture,img.constBits(),img.bytesPerLine(),false);key=img.cacheKey();}
  auto param=gs_effect_get_param_by_name(effect,"image");if(!param)return;
  gs_effect_set_texture(param,texture);
  gs_blend_state_push();gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
  gs_draw_sprite(texture,0,0,0);
  // A tiny independent texture is uploaded only on active-overlay ticks.
  // The base texture and its cacheKey remain untouched by the indicator.
  if(!overlay.isNull()){
   if(activeTexture&&(gs_texture_get_width(activeTexture)!=uint32_t(overlay.width())||
                     gs_texture_get_height(activeTexture)!=uint32_t(overlay.height()))){
    gs_texture_destroy(activeTexture);activeTexture=nullptr;activeKey=-1;
   }
   if(!activeTexture){activeTexture=gs_texture_create(overlay.width(),overlay.height(),GS_RGBA,1,nullptr,GS_DYNAMIC);activeKey=-1;}
   if(activeTexture){
    if(activeKey!=overlay.cacheKey()){gs_texture_set_image(activeTexture,overlay.constBits(),overlay.bytesPerLine(),false);activeKey=overlay.cacheKey();}
    gs_effect_set_texture(param,activeTexture);
    gs_draw_sprite(activeTexture,0,uint32_t(img.width()),uint32_t(std::min(8,img.height())));
   }
  }
  gs_blend_state_pop();
 }
};
QMutex registry;
QList<Source*> sources;
QPointer<QWidget> panel;
QPointer<QLabel> canvas;
QPointer<QTextEdit> logView;
QTimer* clockHud=nullptr;
QElapsedTimer hudClock;
qint64 lastHudSample=-1000;
quint64 sampleGeneration=0;
hudintegration::PaintCache dockCache;
QString lastLog;
QMutex hotkeyContextMutex;
QObject* hotkeyContext=nullptr;
bool dockAdded=false;

using SourceHold=std::pair<Source*,hudintegration::Ref>;
std::vector<SourceHold> snapshotSources(){
 std::vector<SourceHold> out;
 QMutexLocker guard(&registry);out.reserve(sources.size());
 for(auto s:sources)if(auto p=obs_source_get_ref(s->self))out.emplace_back(s,hudintegration::ref(p));
 return out;
}
void paintHud(bool forceSample=false){
 if(!dataHud||!clockHud)return;
 auto now=hudClock.elapsed();
 bool sample=forceSample||now-lastHudSample>=1000;
 bool dockVisible=canvas&&canvas->isVisible();
 auto held=snapshotSources();
 if(sample){
  bool track=false;
  for(int i=16;i<=20;i++)track|=enabled(cfg,i,true);
  for(auto &entry:held){
   if(!obs_source_showing(entry.second.get()))continue;
   auto j=entry.first->snapshot();for(int i=16;i<=20;i++)track|=enabled(j,i,false);
  }
  dataHud->poll(track);lastHudSample=now;++sampleGeneration;
 }
 bool motion=false,activeMotion=false,visibilityMotion=false;
 if(dockVisible){
  if(dockCache.refresh(cfg,true,canvas->devicePixelRatioF(),sampleGeneration,now)){
   auto img=dockCache.image;
   if(!img.isNull())img.setDevicePixelRatio(canvas->devicePixelRatioF());
   canvas->setPixmap(QPixmap::fromImage(img));canvas->adjustSize();
  }
  motion|=dockCache.moving();
  if(logView){
   logView->setVisible(enabled(cfg,25,true));
   QStringList lines=journal;for(int i=24;i>=21;i--)if(enabled(cfg,i,true)&&(!(i==22||i==23)||!cfg["privacy"].toBool(true)))lines.prepend(labels()[i]+"  "+dataHud->cells[i].text);
   auto log=lines.join("\n");
   if(log!=lastLog){logView->setPlainText(log);lastLog=log;}
  }
 }else if(dockCache.valid)dockCache.clear();
 for(auto &entry:held){motion|=entry.first->paint(sampleGeneration,now);activeMotion|=entry.first->activeTicking;visibilityMotion|=entry.first->visibilityTicking;}
 // Finer cadence only for a finite visibility transition (up to 2 s);
 // active-only indicators stay near 15 Hz. Idle screens check at 10 Hz
 // and actual metrics remain 1 Hz. Graph/base cache retains its own 66 ms cap.
 int interval=visibilityMotion?25:motion?33:activeMotion?66:100;
 if(clockHud->interval()!=interval)clockHud->setInterval(interval);
}

// Anchors use OBS scene-item alignment and base canvas coordinates. This
// makes a right/bottom anchor stable when the HUD's own dimensions change.
// Existing rotations/scales/crops/bounds are preserved. No other scene
// item's transform, selection, visibility or stacking order is touched.
bool applyHudAnchor(obs_sceneitem_t *item,const J& j){
 int anchor=val(j,"anchor",0,0,4);
 if(!item||!anchor||obs_sceneitem_locked(item)||!hudintegration::isHud(obs_sceneitem_get_source(item)))return false;
 struct obs_video_info vi{};
 if(!obs_get_video_info(&vi)||!vi.base_width||!vi.base_height)return false;
 bool right=anchor==2||anchor==4,bottom=anchor>=3;
 const float x=float(std::min(uint32_t(val(j,"insetX",24,0,500)),vi.base_width));
 const float y=float(std::min(uint32_t(val(j,"insetY",24,0,500)),vi.base_height));
 struct vec2 pos{};pos.x=right?float(vi.base_width)-x:x;pos.y=bottom?float(vi.base_height)-y:y;
 obs_sceneitem_set_alignment(item,(right?OBS_ALIGN_RIGHT:OBS_ALIGN_LEFT)|(bottom?OBS_ALIGN_BOTTOM:OBS_ALIGN_TOP));
 obs_sceneitem_set_pos(item,&pos);
 return true;
}
void applySourceAnchor(obs_source_t* input,const J& j){
 if(!input||val(j,"anchor",0,0,4)==0)return;
 struct obs_frontend_source_list scenes{};
 obs_frontend_get_scenes(&scenes);
 struct Matches{obs_source_t *input;std::vector<obs_sceneitem_t*> items;};
 Matches matches{input,{}};
 // Do not reanchor group children: group coordinates are not base-canvas
 // coordinates, and their transforms could resize or move unrelated sources.
 for(size_t n=0;n<scenes.sources.num;++n){
  if(auto scene=obs_scene_from_source(scenes.sources.array[n])){
   obs_scene_enum_items(scene,[](obs_scene_t*,obs_sceneitem_t* item,void* data){
    auto &m=*static_cast<Matches*>(data);
    if(obs_sceneitem_get_source(item)==m.input){obs_sceneitem_addref(item);m.items.push_back(item);}
    return true;
   },&matches);
  }
 }
 for(auto item:matches.items){applyHudAnchor(item,j);obs_sceneitem_release(item);}
 obs_frontend_source_list_free(&scenes);
}
bool changedAnchor(const J& before,const J& after){
 for(auto key:{"anchor","insetX","insetY"})if(before[key]!=after[key])return true;
 return false;
}
void registerSource(){
 obs_source_info info{};
 info.id=hudintegration::SourceId;info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;
 info.get_name=[](void*){return "Stream Health HUD";};
 info.create=[](obs_data_t*d,obs_source_t*s)->void*{
  auto item=new Source(s);item->update(d);QMutexLocker lock(&registry);sources<<item;return item;
 };
 info.destroy=[](void*p){auto item=(Source*)p;{QMutexLocker lock(&registry);sources.removeAll(item);}delete item;};
 info.update=[](void*p,obs_data_t*d){((Source*)p)->update(d);};
 info.get_width=[](void*p){return ((Source*)p)->width.load();};
 info.get_height=[](void*p){return ((Source*)p)->height.load();};
 info.video_render=[](void*p,gs_effect_t*e){((Source*)p)->render(e);};
 info.get_defaults=[](obs_data_t*d){obs_data_set_default_int(d,"layout",-1);obs_data_set_default_int(d,"theme",-1);obs_data_set_default_bool(d,"hudVisible",true);};
 info.get_properties=[](void*p){
  auto props=obs_properties_create();
  auto visibilityProperty=obs_properties_add_bool(props,"hudVisible",ru?"Показывать HUD (с анимацией)":"Show HUD (animated)");
  if(visibilityProperty)obs_property_set_long_description(visibilityProperty,ru?
   "Переключает видимость плашки без удаления источника из сцены. Использует выбранные эффекты появления и скрытия и их длительность. Чтобы увидеть анимацию скрытия, оставьте глазок источника OBS включённым и снимите этот флажок. Режимы уменьшения движения и экономии ресурсов отключают анимации.":
   "Toggle HUD visibility without removing the scene item. Uses the selected show/hide effects and duration. To see the hide animation, leave the OBS source eye enabled and uncheck this option. Reduced-motion and performance modes disable animation.");
  auto editorProperty=obs_properties_add_button2(props,"edit",ru?"Настроить HUD":"Edit HUD",[](obs_properties_t*,obs_property_t*,void*ptr){
   auto item=(Source*)ptr;if(!item)return false;
   auto src=hudintegration::ref(obs_source_get_ref(item->self));if(!src)return false;
   J j=item->snapshot();
   // Strong reference spans modal dialog and callback. No use of dangling
   // Source* or Qt widgets if the source is removed during editing.
   edit((QWidget*)obs_frontend_get_main_window(),j,false,[src,j](J obj){
    auto d=obs_data_create();obs_data_set_string(d,"preset",QJsonDocument(obj).toJson(QJsonDocument::Compact).constData());
    obs_data_set_int(d,"layout",-1);obs_data_set_int(d,"theme",-1);obs_data_set_bool(d,"hudVisible",obj["hudVisible"].toBool(true));
    obs_source_update(src.get(),d);obs_data_release(d);
    if(changedAnchor(j,obj))applySourceAnchor(src.get(),obj);
    obs_frontend_save();
   });return true;
  },p);
  if(editorProperty)obs_property_set_long_description(editorProperty,ru?
   "Открывает подробные настройки этого источника: темы, макеты, состав виджетов, шрифты, графики, расположение и анимации. Нажмите ОК для сохранения, Отмена — чтобы не применять изменения. Если этот источник используется в нескольких сценах, его настройки общие для всех его экземпляров; прочие источники не меняются.":
   "Open this source's detailed controls: themes, layouts, widgets, fonts, graphs, position and animations. Select OK to apply or Cancel to discard changes. References to this same source in multiple scenes share its settings; unrelated sources are untouched.");
  return props;
 };
 obs_register_source(&info);
}

struct HudSearch{QSet<obs_scene_t*> visited;hudintegration::Ref found;};
void findHudInScene(obs_scene_t* scene,HudSearch &result){
 if(!scene||result.found||result.visited.contains(scene))return;
 result.visited.insert(scene);
 obs_scene_enum_items(scene,[](obs_scene_t*,obs_sceneitem_t* item,void* param){
  auto &r=*static_cast<HudSearch*>(param);auto source=obs_sceneitem_get_source(item);
  if(hudintegration::isHud(source)){r.found=hudintegration::ref(obs_source_get_ref(source));return !r.found;}
  findHudInScene(obs_group_or_scene_from_source(source),r);
  return !r.found;
 },&result);
}
// OBS 33's AddSceneItem frontend handler selects the new item and deselects
// old items (including group children). Capture exactly those flags first;
// restore only altered flags after the synchronous UI-thread scene append.
struct SelectionSnapshot {
 std::vector<std::pair<obs_sceneitem_t*,bool>> items;
 ~SelectionSnapshot(){for(auto &entry:items)obs_sceneitem_release(entry.first);}
 static bool collect(obs_scene_t*,obs_sceneitem_t* item,void* param){
  auto &self=*static_cast<SelectionSnapshot*>(param);
  obs_sceneitem_addref(item);self.items.emplace_back(item,obs_sceneitem_selected(item));
  if(obs_sceneitem_is_group(item))obs_sceneitem_group_enum_items(item,collect,param);
  return true;
 }
 void restore(obs_sceneitem_t *added){
  if(added&&obs_sceneitem_selected(added))obs_sceneitem_select(added,false);
  for(auto &entry:items)if(obs_sceneitem_selected(entry.first)!=entry.second)
   obs_sceneitem_select(entry.first,entry.second);
 }
};
void addHudToCurrentScene(){
 if(!panel||!dataHud)return;
 // In studio mode use the preview (editing) scene, not the live program scene.
 auto active=hudintegration::ref(obs_frontend_preview_program_mode_active()?obs_frontend_get_current_preview_scene():obs_frontend_get_current_scene());
 auto scene=active?obs_scene_from_source(active.get()):nullptr;
 if(!scene){QMessageBox::information(panel,"HUD",L("Сначала выберите существующую сцену.","Select an existing scene first."));return;}
 HudSearch found;findHudInScene(scene,found);
 if(found.found){
  QMessageBox::information(panel,"HUD",L("В этой сцене уже есть Stream Health HUD. Ничего не изменено.","This scene already contains Stream Health HUD. Nothing was changed."));
  return;
 }
 // Names are unique throughout the current collection, including unrelated
 // sources. Never reuse or replace another source solely because of its name.
 QByteArray name;
 for(int n=1;n<=1000;n++){
  QByteArray candidate=n==1?QByteArray("Stream Health HUD"):QByteArray("Stream Health HUD ")+QByteArray::number(n);
  auto taken=hudintegration::ref(obs_get_source_by_name(candidate.constData()));
  if(!taken){name=candidate;break;}
 }
 if(name.isEmpty()){QMessageBox::warning(panel,"HUD",L("Не удалось выбрать свободное имя источника.","Could not choose an unused source name."));return;}
 J j=cfg;
 // Copy the chosen dock look, not private metrics/paths/audio selections.
 for(int i=privateStart;i<ids.size();++i)j.remove(ids[i]);
 for(auto k:{"privacy","microphone","desktop","floor","jump","loss","load","disk","ampm","auto","scenes","hudVisible"})j.remove(k);
 if(!j.contains("layout"))j["layout"]=0;
 if(val(j,"anchor",0,0,4)==0)j["anchor"]=2;
 if(!j.contains("insetX"))j["insetX"]=24;
 if(!j.contains("insetY"))j["insetY"]=24;
 auto d=obs_data_create();obs_data_set_string(d,"preset",QJsonDocument(j).toJson(QJsonDocument::Compact).constData());
 auto input=hudintegration::ref(obs_source_create(hudintegration::SourceId,name.constData(),d,nullptr));obs_data_release(d);
 if(!input||name!=obs_source_get_name(input.get())){QMessageBox::warning(panel,"HUD",L("Источник не создан.","Could not create source."));return;}
 SelectionSnapshot selection;obs_scene_enum_items(scene,SelectionSnapshot::collect,&selection);
 auto item=obs_scene_add(scene,input.get());
 selection.restore(item);
 if(!item){QMessageBox::warning(panel,"HUD",L("Не удалось добавить HUD в сцену.","Could not add HUD to scene."));return;}
 applyHudAnchor(item,j);
 obs_frontend_save();
}

// A direct source in the active scene, not a separate/nested scene. Existing
// old HUD • Stream scenes are deliberately not removed or traversed.
struct NativeStripSceneOps {
 using Ref=hudintegration::Ref;
 Ref current(){
  auto source=hudintegration::ref(obs_frontend_preview_program_mode_active()?obs_frontend_get_current_preview_scene():obs_frontend_get_current_scene());
  return source&&obs_scene_from_source(source.get())?source:Ref{};
 }
 Ref find(const Ref& target){
  Ref found;
  auto scene=obs_scene_from_source(target.get());if(!scene)return found;
  obs_scene_enum_items(scene,[](obs_scene_t*,obs_sceneitem_t* item,void* param){
   auto source=obs_sceneitem_get_source(item);
   if(!hudintegration::isHud(source))return true;
   auto d=obs_source_get_settings(source);if(!d)return true;
   const J j=QJsonDocument::fromJson(obs_data_get_string(d,"preset")).object();
   const int layout=obs_data_has_user_value(d,"layout")&&obs_data_get_int(d,"layout")>=0?int(obs_data_get_int(d,"layout")):val(j,"layout",0,0,5);
   obs_data_release(d);
   if(layout==5||j.value("rowSource").toBool()){
    *static_cast<Ref*>(param)=hudintegration::ref(obs_source_get_ref(source));return false;
   }
   return true;
  },&found);return found;
 }
 void editExisting(const Ref& source){obs_frontend_open_source_properties(source.get());}
 void editNew(J preset,std::function<void(J)> accept){edit(panel,preset,false,std::move(accept));}
 bool nameFree(const QByteArray& name){return !hudintegration::ref(obs_get_source_by_name(name.constData()));}
 Ref create(const QByteArray& name,const J& draft){
  auto d=obs_data_create();obs_data_set_string(d,"preset",QJsonDocument(draft).toJson(QJsonDocument::Compact).constData());
  auto source=hudintegration::ref(obs_source_create(hudintegration::SourceId,name.constData(),d,nullptr));obs_data_release(d);
  return source&&name==obs_source_get_name(source.get())?source:Ref{};
 }
 bool append(const Ref& target,const Ref& source,const J& draft){
  auto scene=obs_scene_from_source(target.get());if(!scene)return false;
  SelectionSnapshot selection;obs_scene_enum_items(scene,SelectionSnapshot::collect,&selection);
  auto item=obs_scene_add(scene,source.get());selection.restore(item);
  if(!item)return false;
  if(val(draft,"anchor",0,0,4)>0)applyHudAnchor(item,draft);
  else{vec2 pos{};pos.x=24;pos.y=24;obs_sceneitem_set_pos(item,&pos);}
  return true;
 }
 void save(){obs_frontend_save();}
 void notify(hudstrip::Problem issue){
  QString text;
  switch(issue){
  case hudstrip::Problem::NoScene:text=L("Выберите сцену OBS, чтобы добавить эфирную строку.","Select an OBS scene to add the stream row.");break;
  case hudstrip::Problem::SceneChanged:text=L("Текущая сцена изменилась. Строка не добавлена; повторите действие.","Active scene changed. Nothing added; try again.");break;
  case hudstrip::Problem::Duplicate:text=L("Эфирная строка уже появилась в этой сцене. Повторите нажатие, чтобы настроить её.","A stream row already exists in this scene. Click again to configure it.");break;
  case hudstrip::Problem::NameUnavailable:text=L("Нет свободного имени источника.","No free source name.");break;
  case hudstrip::Problem::CreateFailed:text=L("Не удалось создать источник эфирной строки.","Could not create stream row source.");break;
  case hudstrip::Problem::AddFailed:text=L("Не удалось добавить источник в текущую сцену.","Could not add source to current scene.");break;
  }
  QMessageBox::information(panel,"HUD",text);
 }
};
void openStripInCurrentScene(){if(!panel||!dataHud)return;NativeStripSceneOps ops;hudstrip::open(ops);}
obs_hotkey_id keys[4];
void profile(bool write){
 auto config=obs_frontend_get_profile_config();if(!config)return;
 const char*section="StreamHealthHUD";
 if(write){
  auto d=obs_data_create();
  obs_data_set_string(d,"settings",QJsonDocument(cfg).toJson(QJsonDocument::Compact).constData());
  for(int i=0;i<4;i++){auto a=obs_hotkey_save(keys[i]);obs_data_set_array(d,QByteArray::number(i),a);obs_data_array_release(a);}
  config_set_string(config,section,"json",obs_data_get_json(d));obs_data_release(d);
 }else{
  auto raw=config_get_string(config,section,"json");auto d=raw?obs_data_create_from_json(raw):nullptr;
  if(!d)d=obs_data_create();
  cfg=QJsonDocument::fromJson(obs_data_get_string(d,"settings")).object();loadFont(cfg);
  for(int i=0;i<4;i++){auto a=obs_data_get_array(d,QByteArray::number(i));if(a)obs_hotkey_load(keys[i],a);obs_data_array_release(a);}
  obs_data_release(d);
 }
}
void saveProfile(){
 profile(true);auto c=obs_frontend_get_profile_config();if(c)config_save_safe(c,"tmp","bak");
}
void hotkey(void*,obs_hotkey_id id,obs_hotkey_t*,bool pressed){
 if(!pressed)return;
 QMutexLocker contextGuard(&hotkeyContextMutex);
 if(!hotkeyContext)return;
 QMetaObject::invokeMethod(hotkeyContext,[id]{
  if(!panel||!dataHud)return;
  if(id==keys[0]){auto dock=panel->parentWidget();if(dock)dock->setVisible(!dock->isVisible());}
  if(id==keys[1])cfg["layout"]=(cfg["layout"].toInt(1)+1)%6;
  if(id==keys[2]){const int count=int(themes.size());if(count>0)cfg["theme"]=(val(cfg,"theme",0,0,count-1)+1)%count;}
  if(id==keys[3]){dataHud->clear();lastHudSample=-1000;}
  saveProfile();
 },Qt::QueuedConnection);
}
void shutdownHud(){
 if(!dataHud)return;
 for(auto id:keys)obs_hotkey_unregister(id);
 {QMutexLocker guard(&hotkeyContextMutex);delete hotkeyContext;hotkeyContext=nullptr;}
 delete clockHud;clockHud=nullptr;
 dockCache.clear();
 delete dataHud;dataHud=nullptr;
}
void eventHud(obs_frontend_event e,void*){
 if(!dataHud)return;
 if(e==OBS_FRONTEND_EVENT_FINISHED_LOADING||e==OBS_FRONTEND_EVENT_PROFILE_CHANGED){
  profile(false);lastHudSample=-1000;clockHud->start();
 }
 if(e==OBS_FRONTEND_EVENT_SCENE_CHANGED||e==OBS_FRONTEND_EVENT_STREAMING_STARTED||e==OBS_FRONTEND_EVENT_STREAMING_STOPPED||e==OBS_FRONTEND_EVENT_RECORDING_STARTED||e==OBS_FRONTEND_EVENT_RECORDING_STOPPED)lastHudSample=-1000;
 if(e==OBS_FRONTEND_EVENT_PROFILE_CHANGING)saveProfile();
 if(e==OBS_FRONTEND_EVENT_EXIT){saveProfile();shutdownHud();}
}
QString hudDockControlsPath(){
 char *p=obs_module_config_path("hud-dock-ui.json");
 const QString path=QString::fromUtf8(p);if(p)bfree(p);return path;
}
QWidget* buildHudDock(const QString& controlsPath,std::function<void()> stripAction={}){
 auto* widget=new QWidget;
 widget->setObjectName("hudDockContent");
 auto* layout=new QVBoxLayout(widget);
 auto* controls=new hudintegration::HudControlsSection(L("Управление HUD","HUD controls"),controlsPath,
    L("Развернуть управление HUD","Expand HUD controls"),
    L("Свернуть управление HUD","Collapse HUD controls"),widget);
 layout->addWidget(controls);
 auto b=new hudintegration::DockActionButton(L("Настройки и пресеты","Settings and presets"),L("Настройки","Settings"));b->setObjectName("hudSettingsAction");controls->addButton(b);
 b->setToolTip(L("Настройте внешний вид док-панели, виджеты и мониторинг. Сохраните или загрузите пресеты; оформление панели используется при добавлении нового HUD в сцену. Уже существующие источники по этой кнопке не изменяются.",
                 "Configure the dock appearance, widgets and monitoring. Save or load presets; the dock look is used when adding a new HUD to a scene. Existing sources are not changed by this button."));
 QObject::connect(b,&QPushButton::clicked,widget,[]{edit(panel,cfg,true,[](J j){cfg=j;saveProfile();});});
 auto addButton=new hudintegration::DockActionButton(L("Добавить HUD в сцену","Add HUD to scene"),L("Добавить HUD","Add HUD"));
 addButton->setToolTip(L("Добавляет отдельный источник Stream Health HUD в выбранную сцену; в студийном режиме — в сцену предпросмотра. Если HUD уже есть, дубликат не создаётся. Другие источники, их порядок и настройки остаются неизменными.",
                         "Add a separate Stream Health HUD source to the selected scene, or to the preview scene in Studio Mode. If a HUD is already present, no duplicate is created. Other sources, their order and settings remain unchanged."));
 addButton->setObjectName("hudAddAction");controls->addButton(addButton);
 QObject::connect(addButton,&QPushButton::clicked,widget,[]{addHudToCurrentScene();});
 // Add a source only to the current editing scene; create after OK.
 auto stripButton=new hudintegration::DockActionButton(L("Эфирная строка · настроить","Stream row · edit"),L("Эфирная строка","Stream row"));
 stripButton->setToolTip(L("Создать отдельный источник эфирной строки в текущей сцене (в студийном режиме — в сцене предпросмотра). Источник появляется после ОК. Повторное нажатие открывает свойства уже имеющейся строки. Если источник используется в нескольких сценах, его свойства общие. Старые сцены и другие источники не меняются.",
                           "Create a separate stream row source in the current scene (preview scene in Studio Mode). Source is added after OK. Click again to open the existing row properties. Source references share properties. Old scenes and other sources are unchanged."));
 stripButton->setObjectName("hudStripAction");controls->addButton(stripButton);
 QObject::connect(stripButton,&QPushButton::clicked,widget,[stripAction]{if(stripAction)stripAction();else openStripInCurrentScene();});
 auto scroll=new QScrollArea;scroll->setObjectName("hudMetricsScroll");canvas=new QLabel;canvas->setObjectName("hudMetricsCanvas");scroll->setWidget(canvas);layout->addWidget(scroll,1);
 canvas->setToolTip(L("Предпросмотр показателей док-панели. Эта область видна только вам в интерфейсе OBS; чтобы показать плашку в эфире, добавьте отдельный источник HUD в сцену.",
                       "Dock metrics preview. This area is visible only in your OBS interface; to show a HUD on stream, add a separate HUD source to the scene."));
 logView=new QTextEdit;logView->setObjectName("hudEventLog");logView->setReadOnly(true);logView->setMaximumHeight(96);layout->addWidget(logView);
 logView->setToolTip(L("Журнал событий и предупреждений мониторинга, доступный только в док-панели OBS. Его содержимое не добавляется автоматически в сцену.",
                        "Monitoring alerts and event history, visible only in the OBS dock. Its contents are not automatically added to a scene."));

 return new health_suite::DockScrollHost(widget,"streamHealthHudDock");
}
bool healthHudInit(){
 ru=QString::fromUtf8(obs_get_locale()).startsWith("ru");
 dataHud=new Metrics;
 panel=buildHudDock(hudDockControlsPath());
 dockAdded=obs_frontend_add_dock_by_id("streamHealthHud","Stream Health HUD",panel);
 if(!dockAdded){delete panel;panel=nullptr;delete dataHud;dataHud=nullptr;blog(LOG_WARNING,"HUD dock unavailable");return false;}
 clockHud=new QTimer;clockHud->setTimerType(Qt::PreciseTimer);clockHud->setInterval(100);
 hudClock.start();
 hotkeyContext=new QObject;
 QObject::connect(clockHud,&QTimer::timeout,[]{paintHud();});
 QStringList actions=L("Панель|Макет|Тема|Сброс графиков","Toggle dock|Layout|Theme|Clear graphs").split('|');
 for(int i=0;i<4;i++)keys[i]=obs_hotkey_register_frontend(("hud."+QByteArray::number(i)).constData(),("HUD · "+actions[i]).toUtf8(),hotkey,nullptr);
 // Frontend events are dispatched once by the suite module.
 return true;
}
void healthHudShutdown(){
 shutdownHud();
 if(dockAdded){obs_frontend_remove_dock("streamHealthHud");dockAdded=false;} if(panel){delete panel;panel=nullptr;}
}






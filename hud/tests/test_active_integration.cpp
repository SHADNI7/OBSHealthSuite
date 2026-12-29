// Offscreen Qt renderer fixture. Deliberately does not initialize libobs or
// execute the supplied plug-in; mirrors only the narrow metric value interface.
#include <QApplication>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QColor>
#include <QElapsedTimer>
#include <QCryptographicHash>
#include <QSet>
#include <QJsonArray>
#include <QJsonObject>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QPolygonF>
#include <QPen>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
#include <stdexcept>
using J=QJsonObject;
bool ru=true;
QString L(const char*r,const char*e){return QString::fromUtf8(ru?r:e);}
QString na(){return L("н/д","N/A");}
QStringList ids=QString("state time rate stats fps network render encoder mic game cpu system gpu encode vram ram rec duration size free remaining clock file error summary alerts").split(' ');
constexpr int privateStart=21;
bool enabled(J j,int i,bool dock){return (dock||i<privateStart)&&j.value(ids[i]).toBool(i<5||(dock&&(i<16||i==21||i>=23)));}
QString num(double n,QString unit="",int digits=1){return n<0||!std::isfinite(n)?na():QString::number(n,'f',digits)+unit;}
struct Cell{
 QString text,previous;double value=-1,max=100,right=-1;int severity=0;
 QList<double> history;
 void set(QString t,double v=-1,double top=100,int warn=0){
  previous=text;text=t;value=v;max=top;severity=warn;history.append(v);
  if(history.size()>300)history.removeFirst();
 }
};
struct Metrics{Cell cells[26];bool live=false,record=false;QString scene="Scene A";};
Metrics *dataHud=nullptr;
#include "render.h"


#include <QIODevice>
#include <QJsonDocument>
#include <QDataStream>
#include <QMutex>
#include <atomic>
#include <memory>
// Narrow mock OBS graphics facade. Actual Source & PaintCache methods are
// extracted verbatim. This is Qt-rendered state/cache test, not libobs.
struct obs_source_t{bool showing=true;};
struct obs_data_t{};
struct gs_texture_t{unsigned width,height;};
struct gs_effect_t{};
int uploads=0,drawCalls=0,creates=0,destroys=0;
std::vector<std::pair<unsigned,unsigned>> drawSizes;
bool obs_source_showing(obs_source_t*s){return s->showing;}
void obs_enter_graphics(){} void obs_leave_graphics(){}
const char*obs_data_get_string(obs_data_t*,const char*){return "{}";}
bool obs_data_has_user_value(obs_data_t*,const char*){return false;}
int obs_data_get_int(obs_data_t*,const char*){return -1;}
bool obs_data_get_bool(obs_data_t*,const char*){return true;}
void obs_data_set_default_bool(obs_data_t*,const char*,bool){}
void gs_texture_destroy(gs_texture_t*t){++destroys;delete t;}
unsigned gs_texture_get_width(gs_texture_t*t){return t->width;}
unsigned gs_texture_get_height(gs_texture_t*t){return t->height;}
constexpr int GS_RGBA=0,GS_DYNAMIC=1,GS_BLEND_ONE=2,GS_BLEND_INVSRCALPHA=3;
gs_texture_t*gs_texture_create(int w,int h,int,int,void*,int){++creates;return new gs_texture_t{unsigned(w),unsigned(h)};}
void gs_texture_set_image(gs_texture_t*,const uchar*,int,bool){++uploads;}
void*gs_effect_get_param_by_name(gs_effect_t*,const char*){static int p;return &p;}
void gs_effect_set_texture(void*,gs_texture_t*){}
void gs_blend_state_push(){}void gs_blend_function(int,int){}
void gs_draw_sprite(gs_texture_t*,int,unsigned w,unsigned h){++drawCalls;drawSizes.emplace_back(w,h);}
void gs_blend_state_pop(){}
void loadFont(J){}
namespace hudintegration {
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
 return textMotion?400:0;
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

#define CHECK(expr) do{if(!(expr)){std::cerr<<"FAIL line "<<__LINE__<<": " #expr << "\n";return 1;}}while(0)
int main(int argc,char **argv){
 QApplication app(argc,argv);Metrics m;dataHud=&m;
 for(auto &c:m.cells){for(int n=0;n<65;++n)c.set("TEST",50+23*std::sin(n*.31));c.previous=c.text;}
 J j;for(auto id:ids)j[id]=false;
 j["rate"]=true;j["layout"]=1;j["graphAnimation"]=0;j["showAnimation"]=0;j["hideAnimation"]=0;j["activeAnimation"]=0;
 gs_effect_t effect;obs_source_t raw;
 {
  Source source(&raw);source.options=j;source.revision++;
  CHECK(!source.paint(1,0));CHECK(!source.frame.isNull());CHECK(source.activeFrame.isNull()&&!source.activeTicking);
  source.render(&effect);CHECK(uploads==1&&drawCalls==1&&creates==1);
  auto baseKey=source.frame.cacheKey();
  for(int n=1;n<100;n++){CHECK(!source.paint(1,n*100));CHECK(source.frame.cacheKey()==baseKey&&source.activeFrame.isNull());}
  source.render(&effect);CHECK(uploads==1&&drawCalls==2&&creates==1);
  for(int mode=1;mode<=4;++mode){
   qint64 now=10100+mode*1000;
   source.options["activeAnimation"]=mode;source.revision++;
   CHECK(!source.paint(1,now));CHECK(source.activeTicking&&!source.activeFrame.isNull());
   CHECK(source.activeFrame.width()<=512&&source.activeFrame.height()==std::min(8,source.frame.height()));
   baseKey=source.frame.cacheKey();auto overlayKey=source.activeFrame.cacheKey();
   source.render(&effect);int before=uploads;
   CHECK(drawSizes.back().first==unsigned(source.frame.width())&&drawSizes.back().second==unsigned(std::min(8,source.frame.height())));
   CHECK(!source.paint(1,now+20));CHECK(source.activeFrame.cacheKey()==overlayKey);
   source.render(&effect);CHECK(uploads==before);
   CHECK(!source.paint(1,now+66));CHECK(source.activeFrame.cacheKey()!=overlayKey&&source.frame.cacheKey()==baseKey);
   source.render(&effect);CHECK(uploads==before+1);
  }
  source.options["hideAnimation"]=7;source.options["durationMs"]=350;source.options["hudVisible"]=false;source.revision++;
  CHECK(source.paint(1,15100));CHECK(source.visibilityTicking&&!source.activeTicking&&source.activeFrame.isNull());CHECK(source.transition.spanMs==350);
  CHECK(source.paint(1,15275));CHECK(!source.frame.isNull()&&source.activeFrame.isNull());
  CHECK(!source.paint(1,15450));CHECK(!source.visibilityTicking&&source.frame.isNull()&&source.activeFrame.isNull());
  source.options["showAnimation"]=5;source.options["hudVisible"]=true;source.revision++;
  CHECK(source.paint(1,15500));CHECK(source.frame.isNull()&&source.activeFrame.isNull());
  CHECK(source.paint(1,15675));CHECK(!source.frame.isNull()&&source.activeFrame.isNull());
  CHECK(!source.paint(1,15850));CHECK(!source.visibilityTicking&&!source.activeFrame.isNull()&&source.activeTicking);
  source.options["reduce"]=true;source.revision++;
  CHECK(!source.paint(1,15900));CHECK(source.activeFrame.isNull()&&!source.activeTicking);
  source.options["reduce"]=false;source.options["eco"]=true;source.revision++;
  CHECK(!source.paint(1,16000));CHECK(source.activeFrame.isNull()&&!source.activeTicking);
  source.options["eco"]=false;source.revision++;
  CHECK(!source.paint(1,16100));CHECK(!source.activeFrame.isNull());
  raw.showing=false;CHECK(!source.paint(1,16200));CHECK(source.frame.isNull()&&source.activeFrame.isNull()&&!source.activeTicking&&!source.visibilityTicking&&!source.cache.valid);
  int d=drawCalls,u=uploads;for(int n=0;n<100;n++) {CHECK(!source.paint(2,16300+n*100));source.render(&effect);}
  CHECK(drawCalls==d&&uploads==u&&!source.cache.valid);
 }
 // Test the new unset duration and extended explicit setting independently;
 // existing explicit 350ms exercised above must remain intact.
 {
  obs_source_t raw;Source source(&raw);
  source.options=j;source.options["showAnimation"]=5;source.revision++;
  CHECK(source.paint(1,0));CHECK(source.visibilityTicking&&source.transition.spanMs==550.);
  CHECK(source.paint(1,125));CHECK(!source.frame.isNull());auto early=source.frame;
  CHECK(source.paint(1,400));CHECK(!source.frame.isNull()&&source.frame!=early);
  CHECK(source.paint(1,525));CHECK(source.visibilityTicking);
  CHECK(!source.paint(1,550));CHECK(!source.visibilityTicking&&!source.frame.isNull());
  source.options["hideAnimation"]=7;source.options["durationMs"]=2000;source.options["hudVisible"]=false;source.revision++;
  CHECK(source.paint(1,600));CHECK(source.visibilityTicking&&source.transition.spanMs==2000.);
  CHECK(source.paint(1,2575));CHECK(source.visibilityTicking);
  CHECK(!source.paint(1,2600));CHECK(!source.visibilityTicking&&source.frame.isNull());
 }
 // Compact/grouped vs legacy separate cards is a settings-driven cache
 // invalidation, not a scene transform. The HUD image and natural dimensions
 // update, while the independent overlay still spans its own 8px strip.
 {
  obs_source_t raw;Source source(&raw);
  source.options=j;source.options["layout"]=2;source.options["activeAnimation"]=3;
  source.options["state"]=true;source.options["fps"]=true;source.options["stats"]=true;
  source.options["separateCards"]=false;source.revision++;
  CHECK(!source.paint(1,0));CHECK(!source.frame.isNull()&&!source.activeFrame.isNull());
  auto grouped=source.frame;
  source.options["separateCards"]=true;source.revision++;
  CHECK(!source.paint(1,100));CHECK(!source.frame.isNull()&&source.frame!=grouped);
  CHECK(source.width.load()==uint32_t(source.frame.width())&&source.height.load()==uint32_t(source.frame.height()));
  CHECK(source.activeFrame.height()==std::min(8,source.frame.height()));
 }
 CHECK(destroys==creates);
 std::cout<<"PASS actual Source/PaintCache with Qt rendering and mocked OBS graphics: 4 active modes, 8px overlay, independent texture uploads at 66ms cap, unchanged base image cacheKey, hide/show modes 5/7, default550/explicit350/explicit2000ms, visibility-only fast-cadence state, reduce/eco disabled, hidden/off zero overlay draw/upload, compact/separate-card cache invalidation, complete GPU texture lifecycle. No native OBS CPU claim.\n";
}

#include "plugin.cpp"
OBS_DECLARE_MODULE()
#include <vector>
#include <utility>
#include <QTemporaryDir>
int main(int argc,char**argv){
 QApplication app(argc,argv);
 QLibrary module(QCoreApplication::applicationDirPath()+"/obs-health-suite.dll");
 if(!module.load()||!module.resolve("obs_module_load")||!module.resolve("obs_module_ver"))return 8;
 ru=true;
 Metrics m;dataHud=&m;
 for(int i=16;i<=20;i++)if(enabled({},i,true)||enabled({},i,false))return 1;
 if(enabled({},22,true))return 9;
 J privateOnly{{"privacy",false},{"file",true},{"error",true},{"summary",true}};
 for(int i=0;i<21;i++)privateOnly[ids[i]]=false;
 if(!draw(privateOnly,false,1,1).isNull())return 10;
 for(int i=21;i<26;i++)if(enabled(J{{ids[i],true}},i,false))return 2;
 if(duration(360001)!="100:00:01")return 3;
 for(auto& c:m.cells)for(int n=0;n<310;n++)c.set("TEST",50+25*sin(n*.4));
 if(m.cells[2].history.size()!=300)return 4;
 for(int i=0;i<20;i++)for(int k=0;k<6;k++){
  J j{{"theme",i},{"layout",k},{"quality",k%5}};
  auto img=draw(j,false,1,1);
  if(img.isNull())return 5;
  j["auto"]=true;if(!draw(j,false,1,1).isNull())return 6;
 }
 J strip{{"layout",5},{"stats",false},{"valueSize",17},{"labelSize",11}};
 J before=strip;loadFont(strip);if(before!=strip)return 13;
 J legacyStrip=strip;legacyStrip["separateCards"]=true;
 auto bar=draw(legacyStrip,false,1,1);
 if(bar.size()!=QSize(588,36))return 11;
 auto joinedStrip=draw(strip,false,1,1);
 printf("Single-row compact default %dx%d; legacy %dx%d\n",joinedStrip.width(),joinedStrip.height(),bar.width(),bar.height());
 if(joinedStrip.isNull()||joinedStrip.width()>bar.width()+24||joinedStrip.height()<46)return 16;
 for(int i=0;i<16;++i)strip[ids[i]]=true;
 if(draw(strip,false,1,1).height()<46)return 12;
 // Every layout defaults to connected compact geometry; the legacy mode
 // retains former independent-card dimensions (row remains one background).
 for(int layout=0;layout<6;layout++){
  J j{{"layout",layout},{"stats",false},{"quality",2}};
  auto joined=draw(j,false,1.,1.);
  j["separateCards"]=true;auto old=draw(j,false,1.,1.);
  printf("Layout %d compact %dx%d; legacy %dx%d\n",layout,joined.width(),joined.height(),old.width(),old.height());
  const qint64 compactArea=qint64(joined.width())*joined.height(),legacyArea=qint64(old.width())*old.height();
  // Side uses measured text reserves: Windows diagnostic measured +0.93%
  // area with less height. This small tolerance is specific to side layout;
  // other card layouts must remain smaller, and row is taller by design.
  if(joined.isNull()||old.isNull()||
    (layout==1&&compactArea*100>legacyArea*102)||
    (layout!=1&&layout!=5&&compactArea>=legacyArea)||
    (layout==5&&joined.height()<46))return 17+layout;
  for(double scale:{.5,1.5,3.}){j["separateCards"]=false;auto image=draw(j,false,scale,.5);if(image.isNull()||image.width()>4096||image.height()>4096)return 24;}
 }
 // Exact ordinary screenshot values: verify the same per-field fonts and
 // rectangles used by the renderer, not merely image dimensions or a hash.
 J exactRow{{"layout",5},{"stats",false},{"valueSize",17},{"labelSize",11}};
 Cell samples[4];samples[0].text="LIVE";samples[1].text="00:42:18";
 samples[2].text="6145 / 6500 kb/s";samples[2].value=6145.;
 samples[3].text="60.0";samples[3].value=60.;
 const int exactIds[]={0,1,2,4};
 int normalWidth=0,narrowWidth=0;
 for(int rowHeight:{48,36,22}){
  J j=exactRow;j["stripHeight"]=rowHeight;
  if(rowHeight==22){j["density"]=60;j["width"]=150;}
  int total=24+3*18;
  for(int n=0;n<4;++n){
   const int id=exactIds[n];
   auto field=compactRowField(j,id,samples[n],typeface(j,0,true),typeface(j,1,true),rowHeight,0,compactRowLegacyWidth(id),true);
   printf("Row %d px metric %d field=%d valueFont=%d labelFont=%d fit=%d\n",rowHeight,id,field.width,field.valueFont.pixelSize(),field.labelFont.pixelSize(),compactRowTextFits(field));
   if(!compactRowTextFits(field)||field.valueFont.pixelSize()<10)return 25+n;
   total+=field.width;
  }
  printf("Exact four metric row at %d px: %d px wide\n",rowHeight,total);
  if(rowHeight==48)normalWidth=total;
  if(rowHeight==22)narrowWidth=total;
 }
 if(normalWidth>612||narrowWidth>=normalWidth)return 29;
 // Explicitly selected recording widgets must appear independently while STOP.
 m.record=false;
 for(bool dock:{false,true})for(int layout:{0,5})for(int metric=16;metric<=20;metric++){
  J j{{"layout",layout},{"hideRec",true}};
  for(int i=0;i<ids.size();++i)j[ids[i]]=false;
  j[ids[metric]]=true;
  if(!hudWidgetVisible(j,metric,dock)||draw(j,dock,1.,1.).isNull())return 20+metric;
  for(int i=16;i<=20;i++)if(i!=metric&&hudWidgetVisible(j,i,dock))return 50;
  j["hideRecGroup"]=true;
  if(!draw(j,dock,1.,1.).isNull())return 51;
  m.record=true;if(draw(j,dock,1.,1.).isNull())return 52;m.record=false;
 }
 // General dimensions affect the single-row renderer, even with a legacy preset.
 J sizeTest{{"layout",5},{"stats",false}};
 auto orig=draw(sizeTest,false,1.,1.).size();
 for(const auto &[key,value]:std::vector<std::pair<QString,int>>{{"gap",22},{"margin",30},{"width",330},{"leading",24}}){
  J j=sizeTest;j[key]=value;
  if(draw(j,false,1.,1.).size()==orig)return 53;
 }
 // Distinct graph modes are compared pixel-for-pixel at the same sample phase.
 J graph{{"layout",2},{"width",280},{"quality",2}};
 for(int i=0;i<ids.size();++i)graph[ids[i]]=false;
 graph["fps"]=true;
 std::vector<QImage> frames;
 for(int i=0;i<4;i++){graph["graphAnimation"]=i;frames.push_back(draw(graph,false,1.,.35));}
 for(size_t a=0;a<frames.size();a++)for(size_t b=a+1;b<frames.size();b++)
  if(frames[a].isNull()||frames[a]==frames[b])return 54;
 // The selected reveal effects produce visible distinct intermediate pixels.
 for(int i=1;i<=7;i++){
  auto img=composeVisibility(frames[0],i,.5,2);
  if(img.isNull()||img==frames[0]||!composeVisibility(frames[0],i,0.,2).isNull()||composeVisibility(frames[0],i,1.,2)!=frames[0])return 55;
 }
 // Verify a bounded raster render workload; this is not OBS process CPU.
 QElapsedTimer bench;bench.start();
 for(int i=0;i<200;i++){graph["graphAnimation"]=i%4;auto img=draw(graph,false,1.,(i%100)/100.);if(img.isNull())return 56;}
 printf("Synthetic renderer: 200 draws, %lld ms\n",(long long)bench.elapsed());
 // Distinct new themes and independent lightweight active overlay modes.
 std::vector<QImage> themed;
 for(int theme=0;theme<20;++theme){J j{{"theme",theme},{"layout",2}};themed.push_back(draw(j,false,1.,1.));}
 for(size_t a=0;a<themed.size();++a)for(size_t b=a+1;b<themed.size();++b)if(themed[a].isNull()||themed[a]==themed[b])return 57;
 std::vector<QImage> active;
 for(int n=1;n<=4;n++){J j{{"activeAnimation",n}};auto frame=drawActiveOverlay(j,1920,8,.37);if(frame.isNull()||frame.width()>512||frame.height()>8)return 58;active.push_back(frame);}
 for(size_t a=0;a<active.size();++a)for(size_t b=a+1;b<active.size();++b)if(active[a]==active[b])return 59;
 if(hudActiveOverlayNeeded(J{})||hudActiveOverlayNeeded(J{{"activeAnimation",2},{"reduce",true}})||hudActiveOverlayNeeded(J{{"activeAnimation",2},{"eco",true}}))return 72;
 // The picker always has three built-ins, even if the config directory is missing.
 QTemporaryDir libraryDir;
 if(!libraryDir.isValid())return 60;
 auto menu=hudpresets::items(libraryDir.path(),true);
 if(menu.size()!=3||hudpresets::items(QString{},true).size()!=3)return 61;
 QComboBox box;
 for(const auto &item:menu){
  if(!item.factory||!hudpresets::filePath(libraryDir.path(),item.key).isEmpty())return 62;
  J obj;QString err;if(!hudpresets::builtin(item.key,obj,err)||obj["version"].toInt()!=2||obj.contains("ttf"))return 63;
  box.addItem(item.label,item.key);
 }
 if(!box.isEnabled()||box.count()!=3||box.currentIndex()!=0)return 64;
 QFile preset(QDir(libraryDir.path()).filePath("custom.json"));
 if(!preset.open(QIODevice::WriteOnly))return 65;
 preset.write(R"json({"version":2,"anchor":4,"insetX":32,"scale":140,"graphAnimation":3,"rec":true,"hideRecGroup":false,"ttf":"private/font.ttf"})json");
 preset.close();
 menu=hudpresets::items(libraryDir.path(),true);
 if(menu.size()!=4||menu.last().factory)return 66;
 J obj;QString err;
 if(!hudpresets::read(hudpresets::filePath(libraryDir.path(),menu.last().key),obj,err)||obj["anchor"].toInt()!=4||obj["graphAnimation"].toInt()!=3||!obj["rec"].toBool())return 67;
 J preserved=obj;
 if(hudpresets::parse("{not-json",obj,err)||obj!=preserved)return 68;
 if(hudpresets::parse(R"json({"version":999})json",obj,err)||obj!=preserved)return 69;
 auto copy=hudpresets::exportCopy(obj);
 if(copy.contains("ttf")||copy["scale"].toInt()!=140||!copy["rec"].toBool()||obj!=preserved)return 70;
 if(!hudpresets::userName("user:../escape.json").isEmpty()||!hudpresets::safeNewName("COM1").isEmpty()||hudpresets::safeNewName("Мой новый")!="Мой новый.json")return 71;
 // Regression: changing previous text must not change any rendered pixel
 // during the transition. Covers all values, including private dock fields,
 // at the actual start/middle/end phases with identical current samples.
 for(int i=0;i<26;++i){
  J opts{{"layout",1},{"quality",2},{"graphAnimation",0}};
  for(int n=0;n<26;++n)opts[ids[n]]=false;
  opts[ids[i]]=true;if(i==22||i==23)opts["privacy"]=false;
  auto &cell=m.cells[i];cell.text="11.4%";cell.severity=0;cell.value=11.4;
  for(double phase:{0.,.04,.1,.2,1.}){
   cell.previous="1.1%";const auto a=draw(opts,true,1.,phase);
   cell.previous="88.8%";const auto b=draw(opts,true,1.,phase);
   if(a.isNull()||a!=b){printf("Ghost regression metric %d phase %.2f\n",i,phase);return 80;}
  }
 }
 const auto preview=qEnvironmentVariable("HUD_TRANSITION_SCREENSHOTS");
 for(int layout=0;layout<6;++layout){
  J opts{{"layout",layout},{"quality",2},{"graphAnimation",0}};
  for(int n=0;n<26;++n)opts[ids[n]]=false;
  for(int n:{10,11,12,13}){opts[ids[n]]=true;auto &cell=m.cells[n];cell.text="1.1%";cell.previous="1.1%";cell.value=1.1;cell.severity=0;}
  const auto before=draw(opts,true,1.,1.);
  for(int n:{10,11,12,13}){auto &cell=m.cells[n];cell.previous="1.1%";cell.text="11.4%";cell.value=11.4;}
  const auto start=draw(opts,true,1.,0.);const auto middle=draw(opts,true,1.,.1);const auto end=draw(opts,true,1.,1.);
  if(before.isNull()||start.isNull()||before.size()!=start.size()||start.size()!=middle.size()||middle.size()!=end.size())return 81;
  for(int n:{10,11,12,13})m.cells[n].previous="88.8%";
  if(start!=draw(opts,true,1.,0.)||middle!=draw(opts,true,1.,.1))return 82;
  if(layout==1&&!preview.isEmpty()){
   if(!before.save(preview+"/HUD_before.png")||!start.save(preview+"/HUD_single_000ms.png")||!middle.save(preview+"/HUD_single_100ms.png")||!end.save(preview+"/HUD_single_final.png"))return 83;
  }
 }
 puts("PASS single current readout, 26 metric values, 5 phases, 6 CPU/GPU layouts, stable canvas dimensions");
 // Exercise the same dock factory used by healthHudInit, not a mock panel.
 // All persistent state lives in a temporary directory, never in real OBS.
 QTemporaryDir controlsTemp;
 if(!controlsTemp.isValid())return 90;
 const auto controlsPath=controlsTemp.filePath("local/hud-dock-ui.json");
 const auto collapseShots=qEnvironmentVariable("HUD_CONTROLS_SCREENSHOTS");
 auto settleDock=[&]{for(int n=0;n<8;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);app.processEvents();}};
 QPalette darkPalette=app.palette();
 darkPalette.setColor(QPalette::Window,QColor("#171e27"));darkPalette.setColor(QPalette::WindowText,QColor("#eaf3fa"));
 darkPalette.setColor(QPalette::Button,QColor("#263542"));darkPalette.setColor(QPalette::ButtonText,QColor("#eaf3fa"));
 darkPalette.setColor(QPalette::Base,QColor("#111c26"));darkPalette.setColor(QPalette::Text,QColor("#eaf3fa"));
 darkPalette.setColor(QPalette::Highlight,QColor("#49bde0"));darkPalette.setColor(QPalette::HighlightedText,QColor("#111c26"));
 // Representative actual HUD readouts/image; no OBS or collection needed.
 J dockSample{{"layout",1},{"quality",2},{"graphAnimation",0}};
 for(int n=0;n<26;++n)dockSample[ids[n]]=false;
 for(int n:{4,10,11,12}){dockSample[ids[n]]=true;auto &cell=m.cells[n];cell.text=n==4?"60.0":"11.4%";cell.previous=cell.text;cell.value=n==4?60.:11.4;cell.severity=0;}
 auto makeDock=[&](int width){
  auto *w=buildHudDock(controlsPath);panel=w;
  w->setPalette(darkPalette);w->setAttribute(Qt::WA_DontShowOnScreen,true);
  canvas->setPixmap(QPixmap::fromImage(draw(dockSample,true,1.,1.)));canvas->adjustSize();
  logView->setPlainText(QString::fromUtf8("Текущие показатели · журнал событий"));
  w->resize(width,520);w->show();settleDock();return w;
 };
 auto* dock=makeDock(320);
 auto* controlToggle=dock->findChild<QToolButton*>("hudControlsToggle");
 auto* controlContent=dock->findChild<QWidget*>("hudControlsContent");
 auto* metricsScroll=dock->findChild<QScrollArea*>("hudMetricsScroll");
 if(!controlToggle||!controlContent||!metricsScroll||!controlToggle->isChecked()||!controlContent->isVisible()||
    controlToggle->arrowType()!=Qt::DownArrow||QFile::exists(controlsPath))return 91;
 for(const char* name:{"hudSettingsAction","hudAddAction","hudStripAction"}){
  auto* b=dock->findChild<QPushButton*>(name);
  if(!b||!b->isVisible()||b->accessibleName().isEmpty())return 92;
 }
 const int expandedViewport=metricsScroll->viewport()->height();
 const auto dockSize=dock->size();
 if(!collapseShots.isEmpty()&&!dock->grab().save(collapseShots+"/HUD_controls_expanded.png"))return 93;
 controlToggle->click();settleDock();
 if(controlToggle->isChecked()||controlToggle->arrowType()!=Qt::RightArrow||controlContent->isVisible()||
    !metricsScroll->isVisible()||!canvas->isVisible()||!logView->isVisible()||
    metricsScroll->viewport()->height()<=expandedViewport+45||dock->size()!=dockSize||
    hudintegration::loadControlsExpanded(controlsPath))return 94;
 const int collapsedViewport=metricsScroll->viewport()->height();
 if(!collapseShots.isEmpty()&&!dock->grab().save(collapseShots+"/HUD_controls_collapsed.png"))return 95;
 delete dock;settleDock();
 // Recreate from disk as on OBS restart: hidden controls, live metrics retained.
 dock=makeDock(210);controlToggle=dock->findChild<QToolButton*>("hudControlsToggle");
 controlContent=dock->findChild<QWidget*>("hudControlsContent");metricsScroll=dock->findChild<QScrollArea*>("hudMetricsScroll");
 if(!controlToggle||controlToggle->isChecked()||controlContent->isVisible()||!canvas->isVisible()||
    controlToggle->geometry().right()>=controlToggle->parentWidget()->width()||dock->width()>220)return 96;
 controlToggle->click();settleDock();
 if(!controlToggle->isChecked()||!controlContent->isVisible()||!hudintegration::loadControlsExpanded(controlsPath)||dock->width()>220)return 97;
 for(const char* name:{"hudSettingsAction","hudAddAction","hudStripAction"}){
  auto* b=dock->findChild<QPushButton*>(name);
  if(!b||!b->isVisible()||b->geometry().right()>=b->parentWidget()->width()||
     b->fontMetrics().horizontalAdvance(b->text())>std::max(1,b->width()-12))return 98;
 }
 delete dock;settleDock();
 dock=makeDock(320);controlToggle=dock->findChild<QToolButton*>("hudControlsToggle");
 if(!controlToggle||!controlToggle->isChecked())return 99;
 delete dock;settleDock();
 // Bad legacy/corrupt state falls back safely; creation never overwrites it.
 {QFile invalid(controlsPath);if(!invalid.open(QIODevice::WriteOnly|QIODevice::Truncate))return 100;invalid.write("{bad-json");}
 dock=makeDock(320);controlToggle=dock->findChild<QToolButton*>("hudControlsToggle");
 if(!controlToggle||!controlToggle->isChecked())return 101;
 delete dock;settleDock();
 printf("PASS real buildHudDock control click collapse/expand, persistence/recreate/corrupt fallback, 210px narrow dock, all actions and metrics/log visibility; viewport grew %d -> %d logical px\n",expandedViewport,collapsedViewport);
 // Exact dock action button under a padded stylesheet and multiple widths.
 {
 const auto shots=qEnvironmentVariable("HUD_EDITOR_SCREENSHOTS");
 for(int width:{210,270,370,500}){
  auto* w=makeDock(width);
  w->setStyleSheet("QPushButton, QToolButton {background:#263542;color:#eaf3fa;border:1px solid #425766;border-radius:4px;padding:5px 16px;}");
  settleDock();auto* strip=w->findChild<QPushButton*>("hudStripAction");auto* toggle=w->findChild<QToolButton*>("hudControlsToggle");
  auto* adapted=static_cast<hudintegration::DockActionButton*>(strip);
  if(!strip||!toggle||!strip->isVisible()||!toggle->isVisible()||strip->text().isEmpty()||
    strip->text().contains(QChar(0x2026))||strip->fontMetrics().horizontalAdvance(strip->text())>adapted->usableCaptionWidth()||
    toggle->arrowType()!=Qt::DownArrow||toggle->fontMetrics().horizontalAdvance(toggle->text())+32>toggle->width()||
    !(strip->text()==L("Эфирная строка · настроить","Stream row · edit")||strip->text()==L("Эфирная строка","Stream row"))){
   printf("Dock caption failure width=%d actual=%d text=%s room=%d\n",width,w->width(),strip?strip->text().toUtf8().constData():"none",strip?adapted->usableCaptionWidth():0);delete w;return 120;
  }
  if(!shots.isEmpty()&&!w->grab().save(shots+QString("/HUD_caption_%1_dpr%2.png").arg(width).arg(qRound(w->devicePixelRatioF()*100)))){delete w;return 121;}
  printf("PASS dock caption width=%d actual=%d DPR=%.2f room=%d textw=%d\n",width,w->width(),w->devicePixelRatioF(),adapted->usableCaptionWidth(),strip->fontMetrics().horizontalAdvance(strip->text()));
  delete w;settleDock();
 }
 // Fake OBS APIs execute the identical production orchestration, via actual
 // dock button click. No actual OBS context or collections are read/written.
 struct FakeStripOps {
  int scene=1,existing=0,creates=0,adds=0,saves=0,edits=0,newEdits=0,notifications=0,edited=0,addedScene=0;
  bool accept=false,changeScene=false,collision=true,addFail=false;
  QByteArray createdName;J saved;hudstrip::Problem issue=hudstrip::Problem::NoScene;
  int current(){return scene;}int find(int target){return target==1?existing:0;}
  void editExisting(int s){++edits;edited=s;}
  void editNew(J draft,std::function<void(J)> callback){++newEdits;if(!accept)return;draft["rowGlass"]=2;if(changeScene)scene=2;callback(draft);}
  bool nameFree(QByteArray n){return !collision||n!="HUD • Strip";}
  int create(QByteArray n,J preset){++creates;createdName=n;saved=preset;return 42;}
  bool append(int target,int source,J){++adds;addedScene=target;if(addFail)return false;existing=source;return true;}
  void save(){++saves;}void notify(hudstrip::Problem p){++notifications;issue=p;}
 } ops;
 auto *w=buildHudDock(controlsPath,[&]{hudstrip::open(ops);});w->setAttribute(Qt::WA_DontShowOnScreen,true);w->resize(370,520);w->show();settleDock();
 auto* action=w->findChild<QPushButton*>("hudStripAction");if(!action){delete w;return 122;}
 action->click();if(ops.newEdits!=1||ops.creates||ops.adds||ops.saves){delete w;return 123;}
 ops.accept=true;action->click();if(ops.newEdits!=2||ops.creates!=1||ops.adds!=1||ops.saves!=1||ops.addedScene!=1||ops.createdName!="HUD • Strip 2"||ops.saved["rowGlass"].toInt()!=2||!ops.saved["rowSource"].toBool()||ops.saved["layout"].toInt()!=5){delete w;return 124;}
 action->click();if(ops.edits!=1||ops.edited!=42||ops.creates!=1||ops.adds!=1||ops.saves!=1){delete w;return 125;}
 ops.scene=0;action->click();if(ops.issue!=hudstrip::Problem::NoScene||ops.creates!=1){delete w;return 126;}
 ops.scene=1;ops.existing=0;ops.changeScene=true;action->click();if(ops.issue!=hudstrip::Problem::SceneChanged||ops.creates!=1){delete w;return 127;}
 ops.scene=1;ops.changeScene=false;ops.addFail=true;action->click();if(ops.issue!=hudstrip::Problem::AddFailed||ops.saves!=1){delete w;return 128;}
 delete w;settleDock();
 puts("PASS actual dock row button via mock OBS source/scene APIs: Cancel no writes, accepted draft current scene only, unique global name, duplicate opens exact source, missing/changed scene guarded, failed append no save");
 }
 // Entry-point editor regression: same modal edit() used by HUD dock/source.
 // Synthetic metrics + temporary preset directory; no live OBS settings.
 QTemporaryDir editorTemp;if(!editorTemp.isValid())return 102;
 const auto editorShots=qEnvironmentVariable("HUD_EDITOR_SCREENSHOTS");
 J initial{{"version",2},{"layout",1},{"theme",0},{"quality",2},{"graphAnimation",0},{"width",246},{"margin",8},{"scale",100},{"anchor",2},{"insetX",24},{"insetY",30},{"fixtureSentinel","untouched"},{"privacy",true}};
 for(int n=0;n<26;++n)initial[ids[n]]=n<16;
 for(int n=0;n<16;++n){auto& cell=m.cells[n];cell.text=(n>=10?QString("11.4%"):QString("59.9"));cell.previous=cell.text;cell.value=59.9;cell.severity=0;}
 auto waitEditor=[&]{for(int n=0;n<8;++n){QCoreApplication::sendPostedEvents(nullptr,QEvent::LayoutRequest);app.processEvents();}};
 // outcome: 0 Cancel, 1 window close, 2 OK. Both dock and source tested.
 auto testEditor=[&](bool isDock,int outcome,bool narrow)->bool{
  QWidget owner;owner.setAttribute(Qt::WA_DontShowOnScreen,true);owner.resize(1000,800);
  J committed=initial;int saves=0;bool passed=true;QString why;
  const auto originalCfg=cfg;const auto originalLive=draw(committed,isDock,1.,1.,true);
  auto checked=[&](bool condition,const char* message){if(!condition&&passed){passed=false;why=QString::fromLatin1(message);}return condition;};
  QTimer::singleShot(60,&owner,[&]{
   auto* d=owner.findChild<QDialog*>("hudEditDialog");
   if(!d){passed=false;why="actual edit dialog not found";for(auto* w:QApplication::topLevelWidgets())if(auto* other=qobject_cast<QDialog*>(w);other&&other->objectName()=="hudEditDialog")other->reject();return;}
   auto* tabs=d->findChild<QTabWidget*>("hudEditTabs");auto* splitter=d->findChild<QSplitter*>("hudEditSplitter");
   auto* sc=d->findChild<QScrollArea*>("hudDraftPreviewScroll");auto* p=d->findChild<QLabel*>("hudDraftPreview");
   auto* theme=d->findChild<QComboBox*>("hudDraftControl_theme");auto* layout=d->findChild<QComboBox*>("hudDraftControl_layout");
   auto* buttons=d->findChild<QDialogButtonBox*>("hudDraftButtons");auto* zoom=d->findChild<QComboBox*>("hudDraftZoom");
   if(!checked(tabs&&splitter&&sc&&p&&theme&&layout&&buttons&&zoom,"missing editor widgets")){d->reject();return;}
   tabs->setCurrentIndex(1);d->resize(narrow?610:1040,780);waitEditor();
   const auto before=p->pixmap().toImage();
   checked(!before.isNull(),"initial preview empty");
   checked(splitter->orientation()==(narrow?Qt::Vertical:Qt::Horizontal),"wrong responsive splitter orientation");
   checked(!narrow||d->width()<=650,"narrow dialog forced too wide");
   checked(sc->verticalScrollBar()->maximum()>80&&p->height()>sc->viewport()->height()+80,"tall HUD squeezed instead of scrollable");
   checked(p->width()>=sc->viewport()->width()-2,"preview not sized to width");
   if(!isDock){auto* focus=d->findChild<QCheckBox*>("hudDraftFocus");checked(focus&&focus->isChecked(),"source preview should start in readable close-up");}
   if(!editorShots.isEmpty()&&isDock&&outcome==0&&!narrow){
    checked(d->grab().save(editorShots+"/HUD_editor_side_before.png"),"before screenshot save");
    for(int tab=0;tab<tabs->count();++tab){tabs->setCurrentIndex(tab);waitEditor();checked(d->grab().save(editorShots+QString("/HUD_editor_tab_%1.png").arg(tab)),"editor tab screenshot");}tabs->setCurrentIndex(1);waitEditor();
    sc->verticalScrollBar()->setValue(sc->verticalScrollBar()->maximum());waitEditor();
    checked(d->grab().save(editorShots+"/HUD_editor_scroll.png"),"scroll screenshot save");
    sc->verticalScrollBar()->setValue(0);
   }
   if(!editorShots.isEmpty()&&!isDock&&outcome==0&&!narrow){for(int tab=0;tab<tabs->count();++tab){tabs->setCurrentIndex(tab);waitEditor();checked(d->grab().save(editorShots+QString("/HUD_source_tab_%1.png").arg(tab)),"source tab screenshot");}tabs->setCurrentIndex(1);waitEditor();}
   const auto initialPixels=p->pixmap().toImage();
   theme->setCurrentIndex(18);waitEditor();
   const auto themed=p->pixmap().toImage();
   checked(!themed.isNull()&&themed!=initialPixels,"theme did not update draft immediately");
   layout->setCurrentIndex(2);waitEditor();
   const auto changed=p->pixmap().toImage();
   checked(!changed.isNull()&&changed!=themed,"layout did not update draft immediately");
   checked(saves==0&&committed==initial&&cfg==originalCfg&&draw(committed,isDock,1.,1.,true)==originalLive,"preview mutated committed/live renderer settings");
   if(!editorShots.isEmpty()&&isDock&&outcome==0&&!narrow)
    checked(d->grab().save(editorShots+"/HUD_editor_side_changed.png"),"changed screenshot save");
   if(!editorShots.isEmpty()&&narrow)
    checked(d->grab().save(editorShots+"/HUD_editor_narrow.png"),"narrow screenshot save");
   if(!passed){d->reject();return;}
   if(outcome==0)buttons->button(QDialogButtonBox::Cancel)->click();
   else if(outcome==1)d->close();
   else buttons->button(QDialogButtonBox::Ok)->click();
  });
  edit(&owner,initial,isDock,[&](J obj){++saves;committed=obj;},editorTemp.path());
  if(!passed){printf("Editor regression failure: %s\n",why.toUtf8().constData());return false;}
  J expected=initial;if(outcome==2){expected["theme"]=18;expected["layout"]=2;}
  if(saves!=(outcome==2?1:0)||committed!=expected||cfg!=originalCfg){puts("Editor commit count/untouched settings regression");return false;}
  return true;
 };
 if(!testEditor(true,0,false)||!testEditor(true,1,false)||!testEditor(true,2,false)||
    !testEditor(false,0,false)||!testEditor(false,1,true)||!testEditor(false,2,false))return 103;
 puts("PASS actual modal HUD editor: immediate right-hand draft renderer, tall scroll/narrow reflow, Cancel/window-close/OK, one commit and untouched settings/live images, dock+source");
 { // Source single row glass, exact alpha, composition and modal controls.
 J strip{{"version",2},{"layout",5},{"theme",0},{"quality",2},{"graphAnimation",0},{"stripHeight",60},{"stripGraphs",true},{"fixtureSentinel","unchanged"}};
 for(int n=0;n<26;++n)strip[ids[n]]=false;
 for(int n:{4,10,12}){strip[ids[n]]=true;auto& c=m.cells[n];c.text=n==4?"59.9":"11.4%";c.value=11.4;c.max=100.;c.severity=0;c.history.clear();for(int k=0;k<60;++k)c.history<<double(20+12*std::sin(k*.4+n));}
 const auto classic=draw(strip,false,1.,1.,true);const auto dockClassic=draw(strip,true,1.,1.,true);
 J other=strip;other["layout"]=2;const auto otherClassic=draw(other,false,1.,1.,true);
 QImage unique[3];
 auto mockBackdrop=[&](const QImage& img){
  QImage bg(img.width()+80,img.height()+100,QImage::Format_ARGB32_Premultiplied);QPainter p(&bg);
  QLinearGradient g(0,0,bg.width(),bg.height());g.setColorAt(0,QColor("#172842"));g.setColorAt(.4,QColor("#416e69"));g.setColorAt(.65,QColor("#c58a4b"));g.setColorAt(1,QColor("#513a6d"));p.fillRect(bg.rect(),g);
  p.setPen(QPen(QColor("#738668"),1));for(int x=0;x<bg.width();x+=32)p.drawLine(x,0,x,bg.height());for(int y=0;y<bg.height();y+=24)p.drawLine(0,y,bg.width(),y);
  p.drawImage(40,42,img);p.end();return bg;
 };
 for(int style=1;style<=3;++style){
  J g=strip;g["rowGlass"]=style;g["rowGlassBg"]=55;g["rowGlassEdge"]=65;
  unique[style-1]=draw(g,false,1.,1.,true);
  if(unique[style-1].isNull()||unique[style-1].size()!=classic.size()||unique[style-1]==classic||draw(g,true,1.,1.,true)!=dockClassic)return 110;
  other=g;other["layout"]=2;if(draw(other,false,1.,1.,true)!=otherClassic)return 111;
  if(!editorShots.isEmpty()&&(!unique[style-1].save(editorShots+QString("/HUD_glass_%1_RGBA.png").arg(style))||!mockBackdrop(unique[style-1]).save(editorShots+QString("/HUD_glass_%1_backdrop.png").arg(style))))return 112;
  g["rowGlassBg"]=0;g["rowGlassEdge"]=0;const auto clear=draw(g,false,1.,1.,true);
  g["rowGlassBg"]=100;const auto opaque=draw(g,false,1.,1.,true);
  g["rowGlassBg"]=55;const auto half=draw(g,false,1.,1.,true);
  // Interior filler with no metrics; alpha must be exactly the selected percentage.
  const QPoint sample(5,clear.height()/2);
  if(clear.pixelColor(sample).alpha()!=0||opaque.pixelColor(sample).alpha()!=255||std::abs(half.pixelColor(sample).alpha()-140)>1){printf("glass alpha: %d %d %d\n",clear.pixelColor(sample).alpha(),opaque.pixelColor(sample).alpha(),half.pixelColor(sample).alpha());return 113;}
  g["rowGlassBg"]=0;g["rowGlassEdge"]=100;const auto rim=draw(g,false,1.,1.,true);
  const QPoint edge(clear.width()/2,1);if(clear.pixelColor(edge).alpha()!=0||rim.pixelColor(edge).alpha()<120||rim.pixelColor(sample).alpha()!=0)return 114;
  int opaqueText=0,graphPixels=0;
  for(int y=3;y<clear.height()-3;++y)for(int x=8;x<clear.width()-8;++x){auto c=clear.pixelColor(x,y);if(c.alpha()==255&&c==opaque.pixelColor(x,y)){if(y>clear.height()-14)++graphPixels;else ++opaqueText;}}
  if(opaqueText<10||graphPixels<1){printf("glass metrics: text=%d graph=%d\n",opaqueText,graphPixels);return 115;}
  J imported;QString error;if(!hudpresets::parse(QJsonDocument(hudpresets::exportCopy(g)).toJson(),imported,error)||imported["rowGlass"].toInt()!=style||imported["rowGlassBg"].toInt()!=0||imported["rowGlassEdge"].toInt()!=100)return 116;
 }
 if(unique[0]==unique[1]||unique[0]==unique[2]||unique[1]==unique[2])return 117;
 J oldStrip=strip;oldStrip["rowGlass"]=0;oldStrip["rowGlassBg"]=0;oldStrip["rowGlassEdge"]=0;
 if(draw(oldStrip,false,1.,1.,true)!=classic)return 118;
 for(bool accept:{false,true}){
  QWidget owner;owner.setAttribute(Qt::WA_DontShowOnScreen,true);J committed=strip;int saves=0;bool valid=true;
  QTimer::singleShot(60,&owner,[&]{
   auto* d=owner.findChild<QDialog*>("hudEditDialog");if(!d){valid=false;for(auto* w:QApplication::topLevelWidgets())if(auto* other=qobject_cast<QDialog*>(w);other&&other->objectName()=="hudEditDialog")other->reject();return;}
   auto* tabs=d->findChild<QTabWidget*>("hudEditTabs");auto* style=d->findChild<QComboBox*>("hudDraftControl_rowGlass");auto* bg=d->findChild<QSpinBox*>("hudDraftControl_rowGlassBg");auto* edge=d->findChild<QSpinBox*>("hudDraftControl_rowGlassEdge");auto* backdrop=d->findChild<QComboBox*>("hudDraftBackdrop");auto* p=d->findChild<QLabel*>("hudDraftPreview");auto* buttons=d->findChild<QDialogButtonBox*>("hudDraftButtons");
   if(!(tabs&&style&&bg&&edge&&backdrop&&p&&buttons&&style->isEnabled()&&!bg->isEnabled()&&!edge->isEnabled())){valid=false;d->reject();return;}
   tabs->setCurrentIndex(1);waitEditor();const auto orig=p->pixmap().toImage();
   style->setCurrentIndex(2);waitEditor();const auto glass=p->pixmap().toImage();
   bg->setValue(28);edge->setValue(17);waitEditor();const auto translucent=p->pixmap().toImage();
   backdrop->setCurrentIndex(1);waitEditor();const auto checked=p->pixmap().toImage();
   valid=style->isEnabled()&&bg->isEnabled()&&edge->isEnabled()&&orig!=glass&&glass!=translucent&&translucent!=checked&&saves==0&&committed==strip&&draw(committed,false,1.,1.,true)==classic;
   if(!editorShots.isEmpty()&&!accept)valid=valid&&d->grab().save(editorShots+"/HUD_glass_editor.png");
   if(!valid){d->reject();return;}buttons->button(accept?QDialogButtonBox::Ok:QDialogButtonBox::Cancel)->click();
  });
  edit(&owner,strip,false,[&](J obj){++saves;committed=obj;},editorTemp.path());
  J expected=strip;if(accept){expected["rowGlass"]=2;expected["rowGlassBg"]=28;expected["rowGlassEdge"]=17;}
  if(!valid||saves!=(accept?1:0)||committed!=expected)return 119;
 }
 puts("PASS 3 distinct glass styles, exact 0/55/100 alpha, independent border, opaque text/graphs, legacy and dock/card unchanged, preset JSON roundtrip, actual editor draft opacity and backdrop, Cancel and one OK");
 }
 m.clear();if(!m.cells[0].history.empty())return 7;
 puts("PASS 120 renders, privacy, independent STOP/REC widgets, row dimensions, 4 graph modes, 7 visibility effects, factory and user preset picker, malformed JSON, history, timer, offline");
 return 0;
}





#include "plugin.cpp"
#include <vector>
#include <utility>
#include <QTemporaryDir>
int main(int argc,char**argv){
 QApplication app(argc,argv);
 QLibrary module(QCoreApplication::applicationDirPath()+"/stream-health-hud.dll");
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
 if(joinedStrip.isNull()||joinedStrip.width()>bar.width()+12||joinedStrip.height()<46)return 16;
 for(int i=0;i<16;++i)strip[ids[i]]=true;
 if(draw(strip,false,1,1).height()<46)return 12;
 // Every layout defaults to connected compact geometry; the legacy mode
 // retains former independent-card dimensions (row remains one background).
 for(int layout=0;layout<6;layout++){
  J j{{"layout",layout},{"stats",false},{"quality",2}};
  auto joined=draw(j,false,1.,1.);
  j["separateCards"]=true;auto old=draw(j,false,1.,1.);
  printf("Layout %d compact %dx%d; legacy %dx%d\n",layout,joined.width(),joined.height(),old.width(),old.height());
  if(joined.isNull()||old.isNull()||(layout!=5&&qint64(joined.width())*joined.height()>=qint64(old.width())*old.height())||(layout==5&&joined.height()<46))return 17+layout;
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
 if(normalWidth>600||narrowWidth>=normalWidth)return 29;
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
 m.clear();if(!m.cells[0].history.empty())return 7;
 puts("PASS 120 renders, privacy, independent STOP/REC widgets, row dimensions, 4 graph modes, 7 visibility effects, factory and user preset picker, malformed JSON, history, timer, offline");
 return 0;
}





#include "animation.h"
QStringList themes=QString("Midnight|Mint|Terminal|Orchid|Ice|Daylight|Coral|Electric|Rose|Mono|Neon Vice|Vinewood Sunset|Brick Builder|Iron Armor|Winter Lights|Emerald Terminal|Amber Industrial|Arctic Blue|Graphite Mono|Soft Violet").split('|');
QStringList roles={"value","label","title","graph","alert"};
QStringList labels(){
 return L("Эфир|В эфире|Поток / цель видео|Мин · сред · макс|FPS OBS|Сеть|Рендер OBS|Кодирование OBS|Микрофон|Игра|CPU OBS|CPU системы|GPU 3D OBS|GPU кодер OBS|VRAM OBS|Память OBS|Запись|Время записи|Файл|Свободно|Осталось ≈|Старт / конец|Путь записи|Ошибки|Итог|События",
 "Stream|Uptime|Stream / video target|Min · avg · max|OBS FPS|Network|OBS render|OBS encode|Mic|Desktop|OBS CPU|System CPU|OBS GPU 3D|OBS GPU encode|OBS VRAM|OBS RAM|Recording|REC time|File size|Disk free|Remaining ≈|Start / end|Recording path|Errors|Summary|Events").split('|');
}
QStringList order(const J &j){
 QStringList out;
 for(auto k:j["order"].toArray())if(ids.contains(k.toString())&&!out.contains(k.toString()))out<<k.toString();
 for(auto k:ids)if(!out.contains(k))out<<k;
 return out;
}
int val(const J &j,QString key,int def,int a=0,int b=100){return qBound(a,j[key].toInt(def),b);}
QFont typeface(const J &j,int role,bool aa){
 QString k=roles[role],name=j[k+"Font"].toString();
 QFont f=role==0&&j["mono"].toBool(true)?QFontDatabase::systemFont(QFontDatabase::FixedFont):QApplication::font();
 if(!name.isEmpty()&&QFontDatabase::families().contains(name))f.setFamily(name);
 f.setPixelSize(val(j,k+"Size",role==0?21:role==3?10:13,7,72));
 f.setWeight(QFont::Weight(val(j,k+"Weight",600,100,900)));
 f.setItalic(j[k+"Italic"].toBool());
 f.setLetterSpacing(QFont::AbsoluteSpacing,val(j,k+"Space",0,-3,12));
 f.setHintingPreference(QFont::HintingPreference(val(j,"hint",0,0,3)));
 f.setStyleStrategy(!aa?QFont::NoAntialias:j["gray"].toBool(true)?QFont::NoSubpixelAntialias:QFont::PreferAntialias);
 return f;
}
bool hudWantsVisible(const J &j,bool dock){
 if(!dataHud)return false;
 return dock||(j["hudVisible"].toBool(true)&&(!j["auto"].toBool()||dataHud->live)&&
   (j["scenes"].toString().isEmpty()||j["scenes"].toString().split('|').contains(dataHud->scene)));
}
bool hudWidgetVisible(const J &j,int i,bool dock){
 if(!dataHud||i<0||i>=ids.size())return false;
 if(!hudanim::recordingWidgetVisible(i,enabled(j,i,dock),dataHud->record,j["hideRecGroup"].toBool(false)))return false;
 return !((i==22||i==23)&&j["privacy"].toBool(true));
}
bool hudGraphNeedsAnimation(const J &j,bool dock){
 if(!dataHud||j["reduce"].toBool()||j["eco"].toBool()||j["plain"].toBool()||
    val(j,"graphAnimation",1,0,3)==0)return false;
 const int mode=val(j,"layout",dock?1:0,0,5);
 if(mode==3||(mode==5&&!j["stripGraphs"].toBool(false)))return false;
 for(int i=0;i<ids.size();++i)
  if(hudWidgetVisible(j,i,dock)&&hudanim::validSample(dataHud->cells[i].value))return true;
 return false;
}
QString themeAccent(int theme){
 static const QStringList values=QString("57dfff 62edbf 71ff65 c79aff 9aeaff 0056ab ff886f eaff37 ff93c6 ffffff 47ffec ffc858 ffe667 ffb342 9cffce 44f5aa ffbf57 8cddff cbd7df e3b6ff").split(' ');
 return "#"+values[qBound(0,theme,19)];
}
QString newThemeBase(int theme){
 static const QStringList values={"#0b3128","#3b2b18","#183b55","#272b32","#392748"};
 return theme>=15&&theme<=19?values[theme-15]:QString("#101829");
}
QColor accentAlpha(QColor c,double fraction){c.setAlphaF(hudanim::unit(c.alphaF()*fraction));return c;}
void decorateNewTheme(QPainter &p,const QRectF &r,int theme,QColor accent,QColor edge){
 if(theme<15||theme>19||r.width()<24||r.height()<16)return;
 const qreal x=r.left(),y=r.top(),w=r.width(),h=r.height();
 // Design details are bounded to the outer 3–10 px, never a repeated full
 // screen effect and never a separate animation. Obey custom palette alpha.
 p.save();
 p.setClipRect(r,Qt::IntersectClip);
 p.setPen(QPen(accentAlpha(edge,.75),1.));
 p.setBrush(Qt::NoBrush);
 if(theme==15){ // Emerald terminal: terminal prompt rails / scanline ticks
  p.drawLine(QPointF(x+9,y+3),QPointF(x+w-9,y+3));
  p.setPen(QPen(accentAlpha(accent,.70),1.5));
  p.drawLine(QPointF(x+3,y+h*.32),QPointF(x+3,y+h*.68));
  p.drawLine(QPointF(x+3,y+h*.32),QPointF(x+8,y+h*.32));
  p.drawLine(QPointF(x+3,y+h*.68),QPointF(x+8,y+h*.68));
  for(qreal k=x+w-32;k<x+w-7;k+=6)p.drawLine(QPointF(k,y+h-4),QPointF(k+2,y+h-4));
 }else if(theme==16){ // Amber industrial: slanted warning hatch and angular fasteners
  p.setPen(QPen(accentAlpha(accent,.72),1.6));
  for(int k=0;k<4;++k){const auto px=x+w-11.-k*7.;p.drawLine(QPointF(px,y+2),QPointF(px-5,y+7));}
  p.setPen(QPen(accentAlpha(edge,.9),1.3));
  p.drawLine(QPointF(x+4,y+h-8),QPointF(x+11,y+h-2));p.drawLine(QPointF(x+11,y+h-2),QPointF(x+27,y+h-2));
  p.drawEllipse(QPointF(x+w-10,y+h-5),2,2);
 }else if(theme==17){ // Arctic blue: icy corner facets and thin crystalline sill
  p.setPen(Qt::NoPen);p.setBrush(accentAlpha(accent,.16));
  p.drawPolygon(QPolygonF{{x+w-34,y+1},{x+w-2,y+1},{x+w-2,y+12},{x+w-18,y+6}});
  p.drawPolygon(QPolygonF{{x+2,y+h-13},{x+24,y+h-2},{x+2,y+h-2}});
  p.setPen(QPen(accentAlpha(accent,.5),1.));
  p.drawLine(QPointF(x+18,y+h-3),QPointF(x+w-20,y+h-3));
 }else if(theme==18){ // Graphite mono: understated dual rails and three machined slots
  p.setPen(QPen(accentAlpha(edge,.9),1.));p.drawLine(QPointF(x+8,y+3),QPointF(x+w-8,y+3));p.drawLine(QPointF(x+8,y+h-3),QPointF(x+w-8,y+h-3));
  p.setPen(Qt::NoPen);p.setBrush(accentAlpha(accent,.46));
  for(int k=0;k<3;++k)p.drawRoundedRect(QRectF(x+w-12-k*5.,y+6,3,7),1.,1.);
 }else{ // Soft violet: luminous double-corner arcs with small pearl accents
  p.setPen(QPen(accentAlpha(accent,.52),1.35));
  p.drawArc(QRectF(x-10,y-10,30,30),270*16,90*16);
  p.drawArc(QRectF(x+w-20,y+h-20,30,30),90*16,90*16);
  p.setPen(Qt::NoPen);p.setBrush(accentAlpha(accent,.6));p.drawEllipse(QPointF(x+w-13,y+6),2.1,2.1);p.setBrush(accentAlpha(accent,.30));p.drawEllipse(QPointF(x+w-20,y+6),1.4,1.4);
 }
 p.restore();
}
bool hudActiveOverlayNeeded(const J &j){
 return !j["reduce"].toBool()&&!j["eco"].toBool()&&val(j,"activeAnimation",0,0,4)>0;
}
QImage drawActiveOverlay(const J &j,int width,int height,double phase){
 if(!hudActiveOverlayNeeded(j)||width<=0||height<=0)return {};
 const int mode=val(j,"activeAnimation",0,0,4);
 const int w=std::min(width,512),h=std::min(height,8);
 QImage img(w,h,QImage::Format_RGBA8888_Premultiplied);
 if(img.isNull())return {};
 img.fill(Qt::transparent);
 const int theme=val(j,"theme",0,0,19);
 QColor color(j["accent"].toString(themeAccent(theme)));if(!color.isValid())color=QColor(themeAccent(theme));
 color.setAlphaF(val(j,"accentAlpha",100)/100.);
 // Continuous phase. Endpoints wrap without the one-second brightness jump.
 const double t=hudanim::unit(phase),pi=3.14159265358979323846;
 const double wave=.5-.5*std::cos(2.*pi*t);
 QPainter p(&img);
 p.setRenderHint(QPainter::Antialiasing,true);
 p.setPen(Qt::NoPen);
 if(mode==1){
  // Cheap vertical alpha gradient; no actual blur or full-frame glow.
  QLinearGradient g(0,0,0,h);
  g.setColorAt(0,accentAlpha(color,.42+.48*wave));g.setColorAt(1,accentAlpha(color,0.));
  p.fillRect(img.rect(),g);
 }else if(mode==2){
  const qreal radius=std::max(.35,std::min(w*.5,h*.43)*(.65+.35*wave));
  const qreal cx=std::min(w*.5,h*.6),cy=h*.5;
  p.setBrush(accentAlpha(color,.30+.28*wave));p.drawEllipse(QPointF(cx,cy),radius,radius);
  p.setBrush(accentAlpha(color,.70+.28*wave));p.drawEllipse(QPointF(cx,cy),radius*.63,radius*.63);
 }else if(mode==3){
  // A wrapped highlight cannot abruptly vanish at the right edge.
  const double span=std::max(3.,w*.28);
  const double center=t*w;
  for(double cx:{center-w,center,center+w}){
   QLinearGradient g(cx-span*.5,0,cx+span*.5,0);
   g.setColorAt(0,accentAlpha(color,0.));g.setColorAt(.5,accentAlpha(color,.92));g.setColorAt(1,accentAlpha(color,0.));
   p.fillRect(QRectF(cx-span*.5,0,span,h),g);
  }
 }else{
  const int count=std::min(8,std::max(1,w/5));
  const double span=double(w)/count;
  for(int i=0;i<count;++i){
   const double beat=.5-.5*std::cos(2.*pi*(t-double(i)/count));
   const double gap=std::min(2.,span*.25);
   p.setBrush(accentAlpha(color,.12+.78*beat));
   p.drawRoundedRect(QRectF(i*span+gap*.5,h*.15,std::max(.5,span-gap),h*.70),h*.2,h*.2);
  }
 }
 p.end();return img;
}
QImage composeVisibility(const QImage &img,int mode,double progress,int anchor){
 if(img.isNull())return {};
 auto t=hudanim::visibility(mode,progress,anchor);
 if(t.opacity<=0.)return {}; // hidden: no allocation or texture upload
 if(t.opacity>=1.&&t.dx==0.&&t.dy==0.&&t.scale==1.&&t.clipW>=1.&&t.clipH>=1.)return img;
 QImage result(img.size(),QImage::Format_RGBA8888_Premultiplied);
 if(result.isNull())return {};
 result.fill(Qt::transparent);
 const qreal w=img.width(),h=img.height();
 QPainter p(&result);
 p.setRenderHint(QPainter::SmoothPixmapTransform,mode==4);
 p.setOpacity(t.opacity);
 if(t.clipW<1.||t.clipH<1.)p.setClipRect(QRectF(w*t.clipX,h*t.clipY,w*t.clipW,h*t.clipH));
 // Fixed-size fallback: slide reveals from the boundary instead of resizing
 // or moving the scene item. The anchored compositor may provide extra space.
 const qreal x=(anchor==2||anchor==4)?w*(1.-t.scale):0.;
 const qreal y=(anchor==3||anchor==4)?h*(1.-t.scale):0.;
 p.drawImage(QRectF(x+t.dx*w,y+t.dy*h,w*t.scale,h*t.scale),img);
 p.end();return result;
}
void drawHistory(QPainter &p,const Cell &c,const QRectF &rect,int window,
                 int animation,double phase,QColor color,qreal weight=1.7){
 if(window<2||rect.width()<2.||rect.height()<2.||!hudanim::validSample(c.value))return;
 phase=hudanim::unit(phase);
 const double step=rect.width()/(window-1);
 const auto sampleCount=std::min(int(c.history.size()),window+(animation==hudanim::SmoothShift&&phase<1.?1:0));
 if(sampleCount<=0)return;
 QPainterPath line;
 bool move=true;QPointF lastValid;int valid=0;
 for(int k=0;k<sampleCount;++k){
  const double x=c.history[c.history.size()-1-k];
  if(!hudanim::validSample(x)){move=true;continue;}
  QPointF pt(hudanim::sampleX(k,phase,rect.right(),step,animation),
             rect.bottom()-rect.height()*hudanim::finiteUnit(x,c.max));
  if(move)line.moveTo(pt);else line.lineTo(pt);
  move=false;lastValid=pt;++valid;
 }
 if(!valid)return;
 p.save();p.setClipRect(rect.adjusted(-.8,-1.,.8,1.),Qt::IntersectClip);
 p.setBrush(Qt::NoBrush);
 auto stroke=[&](QColor ink){if(valid==1){p.setPen(Qt::NoPen);p.setBrush(ink);p.drawEllipse(lastValid,1.3,1.3);p.setBrush(Qt::NoBrush);}else p.strokePath(line,QPen(ink,weight,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));};
 if(animation==hudanim::Trace){
  // Quiet context plus a bright trace travelling from older to newer samples.
  QColor context=color;context.setAlphaF(color.alphaF()*.30);stroke(context);
  const auto reveal=hudanim::traceFraction(phase);
  if(reveal>0.){p.save();p.setClipRect(QRectF(rect.x()-1.,rect.y()-1.,rect.width()*reveal+1.,rect.height()+2.),Qt::IntersectClip);stroke(color);p.restore();}
 }else if(animation==hudanim::FadePulse){
  QColor ink=color;ink.setAlphaF(color.alphaF()*hudanim::pulseOpacity(phase));stroke(ink);
  const QPointF latest(rect.right(),rect.bottom()-rect.height()*hudanim::finiteUnit(c.value,c.max));
  QColor halo=color;halo.setAlphaF(color.alphaF()*(1.-hudanim::smooth(phase))*.55);
  p.setPen(QPen(halo,weight));p.setBrush(Qt::NoBrush);const auto r=1.2+3.0*hudanim::smooth(phase);p.drawEllipse(latest,r,r);
  p.setPen(Qt::NoPen);p.setBrush(ink);p.drawEllipse(latest,1.3,1.3);
 }else stroke(color);
 p.restore();
}
QImage draw(J j,bool dock,double dpi,double phase,bool ignoreVisibility=false){
 if(!dataHud||(!ignoreVisibility&&!hudWantsVisible(j,dock)))return {};
 auto &m=*dataHud;
 phase=hudanim::unit(phase);
 const bool still=j["reduce"].toBool()||j["eco"].toBool();
 const int graphAnimation=still?0:val(j,"graphAnimation",1,0,3);
 QList<int> list;
 for(auto k:order(j)){
  int i=ids.indexOf(k);
  if(!hudWidgetVisible(j,i,dock))continue;
  list<<i;
 }
 if(list.empty())return {};
 int mode=val(j,"layout",dock?1:0,0,5),theme=val(j,"theme",0,0,19);
 int cols=std::min(int(list.size()),mode==0?6:mode==1?1:mode==2?3:mode==3?2:4);
 int gap=val(j,"gap",6,0,32),pad=val(j,"margin",8,0,64),w=val(j,"width",246,150,480);
 int h=(mode==3?52:88)+val(j,"leading",0,0,48);
 int W=2*pad+cols*(w+gap),H=2*pad+((list.size()+cols-1)/cols)*(h+gap);
 QList<int> widths;
 int radStrip=val(j,"radius",10);
 if(mode==5){
  // Common controls affect every layout. Their defaults are neutral offsets
  // so older presets keep their geometry; strip controls remain independent.
  gap=qBound(0,val(j,"stripGap",18,4,50)+gap-6,76);
  pad=qBound(0,val(j,"stripPad",12,4,60)+pad-8,116);
  H=val(j,"stripHeight",36,22,96)+val(j,"leading",0,0,48);W=2*pad-gap;
  for(int i:list){
   int width=i==0?104:i==1?146:i==2?170:i==4?90:i==3||i==8||i==9||i==18||i>=21?245:155;
   width=qBound(24,qRound(width*val(j,"density",100,60,160)/100.*w/246.),768);
   widths<<width;W+=width+gap;
  }
 }
 int quality=j["eco"].toBool()?1:val(j,"quality",2,0,4);
 // Bound the *final* image as well as supersampled intermediates: malformed
 // imported presets or huge scenes cannot request a multi-hundred-MB raster.
 if(W<=0||H<=0)return {};
 const double area=double(W)*double(H);
 if(!std::isfinite(dpi)||dpi<=0.)dpi=1.;
 const double scale=std::min({dpi,4096./W,4096./H,std::sqrt(8000000./area)});
 double ss=quality==4?2.:quality==3?1.5:1.;
 QSize target(qMax(1,qCeil(W*scale)),qMax(1,qCeil(H*scale)));
 if(double(target.width())*target.height()*ss*ss>12000000.||
    target.width()*ss>4096.||target.height()*ss>4096.)ss=1.;
 QSize raster(qMax(1,qRound(target.width()*ss)),qMax(1,qRound(target.height()*ss)));
 QImage img(raster,QImage::Format_RGBA8888_Premultiplied);
 if(img.isNull())return {};
 img.fill(Qt::transparent);QPainter p(&img);
 p.scale(double(raster.width())/W,double(raster.height())/H);
 p.setRenderHint(QPainter::Antialiasing,quality>0);
 p.setRenderHint(QPainter::TextAntialiasing,quality>0);
 auto color=[&](QString k,QString def,int alpha){
  QColor c(j[k].toString(def));if(!c.isValid())c=QColor(def);
  c.setAlphaF(val(j,k+"Alpha",alpha)/100.);return c;
 };
 QColor accent=color("accent",themeAccent(theme),100),ink=color("ink",theme==5?"#102138":theme==18?"#edf3f7":theme==19?"#f5e9ff":"#ffffff",100);
 const QFont fontBase[]={typeface(j,0,quality),typeface(j,1,quality),typeface(j,2,quality),typeface(j,3,quality),typeface(j,4,quality)};
 // A single canvas keeps the strip height independent of widget count.
 if(mode==5){
  auto shortNames=QString("|TIME|NET|MIN AVG MAX|FPS|DROP|RENDER|ENC|MIC|GAME|CPU|SYS|GPU|GPU ENC|VRAM|RAM|REC|TIME|FILE|FREE|LEFT|CLOCK|FILE|ERROR|TOTAL|ALERT").split('|');
  bool plain=j["plain"].toBool(),tags=j["tags"].toBool(true)&&!plain;
  QRectF bar(1,1,W-2,H-2);
  if(!plain){
   QLinearGradient fill(0,0,W,H);
   QColor base=color("bg",theme==5?"#ffffff":theme==10?"#692057":theme==11?"#713e28":newThemeBase(theme),86);
   fill.setColorAt(0,base.lighter(145));fill.setColorAt(1,base.darker(125));
   p.setPen(QPen(color("edge",accent.name(),48),1));p.setBrush(fill);
   p.drawRoundedRect(bar,radStrip,radStrip);
   if(theme>=15){QPainterPath shape;shape.addRoundedRect(bar,radStrip,radStrip);p.save();p.setClipPath(shape,Qt::IntersectClip);decorateNewTheme(p,bar,theme,accent,color("edge",accent.name(),48));p.restore();}
  }
  int x=pad;
  for(int n=0;n<list.size();++n){
   int i=list[n];auto& c=m.cells[i];int width=widths[n];
   QColor signal=c.severity?QColor("#ff685e"):i==0?(m.live?QColor("#58edb0"):QColor("#98aabe")):accent;
   if(n&&!plain&&j["dividers"].toBool(true)){
    p.setPen(color("edge",accent.name(),48));p.drawLine(x-gap/2,H/4,x-gap/2,H*3/4);
   }
   const bool spark=j["stripGraphs"].toBool(false)&&!plain&&hudanim::validSample(c.value)&&width>=24;
   const int contentH=spark?H-qMax(5,H/4):H;
   if(spark){
    const int window=(i==8||i==9)?val(j,"audioWindow",20,10,30):val(j,"window",60,10,300);
    p.setRenderHint(QPainter::Antialiasing,quality>1&&j["smooth"].toBool(true));
    drawHistory(p,c,QRectF(x+2,contentH+1,qMax(3,width-4),qMax(2,H-contentH-3)),window,graphAnimation,phase,signal,1.2);
    p.setRenderHint(QPainter::Antialiasing,quality>0);
   }
   if(i==0&&!plain&&width>=32){p.setPen(Qt::NoPen);p.setBrush(signal);p.drawEllipse(QPointF(x+5,contentH*.5),4,4);x+=16;width-=16;}
   if(tags&&!shortNames[i].isEmpty()){
    auto f=fontBase[1];f.setPixelSize(qMax(7,std::min(contentH/2,f.pixelSize())));
    p.setFont(f);p.setPen(accent);int labelWidth=std::min(width/2,QFontMetrics(f).horizontalAdvance(shortNames[i])+6);
    p.drawText(QRect(x,0,labelWidth,contentH),Qt::AlignVCenter|Qt::AlignLeft,QFontMetrics(f).elidedText(shortNames[i],Qt::ElideRight,labelWidth));
    x+=labelWidth;width-=labelWidth;
   }
   QString t=i==2?num(c.value,"",0)+L(" кбит/с"," kb/s"):c.text;
   QFont f=fontBase[0];f.setPixelSize(qMax(7,std::min(contentH*2/3,f.pixelSize())));
   int tw=QFontMetrics(f).horizontalAdvance(t);
   if(tw>width)f.setPixelSize(std::max(7,f.pixelSize()*width/std::max(1,tw)));
   p.setPen(c.severity||i==0?signal:ink);p.setFont(f);
   p.drawText(QRect(x,0,width,contentH),Qt::AlignVCenter|Qt::AlignLeft,QFontMetrics(f).elidedText(t,Qt::ElideRight,width));
   x+=width+gap;
  }
  p.end();return ss==1?img:img.scaled(target,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
 }
 auto names=labels();
 for(int index=0;index<list.size();index++){
  int i=list[index];auto &c=m.cells[i];bool meter=i==8||i==9;
  p.save();p.translate(pad+index%cols*(w+gap),pad+index/cols*(h+gap));
  QColor a=c.severity?QColor(c.severity==2?"#ff5368":"#ffbb44"):accent;
  if(c.severity&&!still)a.setAlphaF(hudanim::unit(a.alphaF()*(.8+.2*cos(phase*6.283))));
  QRectF box(0,0,w,h);QPainterPath shape;int rad=val(j,"radius",13);
  if(theme==13)shape.addPolygon(QPolygonF{{10,0},{qreal(w),0},{qreal(w),h-10.},{w-10.,qreal(h)},{0,qreal(h)},{0,10},{10,0}});
  else shape.addRoundedRect(box,rad,rad);
  if(!j["plain"].toBool()){
   int shadow=val(j,"shadow",3,0,10);
   if(shadow)p.fillPath(shape.translated(0,shadow),QColor(0,0,0,75));
   QString base=theme==5?"#ffffff":theme==10?"#902476":theme==11?"#96502c":theme==12?QStringList{"#be2534","#095cc4","#007849"}[index%3]:theme==13?"#323835":theme==14?"#073834":newThemeBase(theme);
   QColor bg=color("bg",base,86);
   QLinearGradient g(0,0,w,h);
   g.setColorAt(0,bg.lighter(145));g.setColorAt(.42,bg);
   QColor tail(theme==10?"#392178":theme==11?"#145752":bg.darker(155).name());tail.setAlpha(bg.alpha());g.setColorAt(1,tail);
   p.fillPath(shape,g);p.strokePath(shape,QPen(c.severity?a:color("edge",accent.name(),48),1));
   if(theme==12||theme==14)for(int x=18;x<w-10;x+=24){
    p.setPen(QColor(255,255,255,88));p.setBrush(theme==12?bg.lighter(130):QColor::fromHsv(x*7%360,180,255));
    p.drawEllipse(QPoint(x,6),4,4);
   }
   if(theme==13)for(int x=12;x<w-10;x+=9)p.drawLine(x,4,x,7);
   if(theme>=15){p.save();p.setClipPath(shape,Qt::IntersectClip);decorateNewTheme(p,box,theme,accent,color("edge",accent.name(),48));p.restore();}
  }
  p.setClipPath(shape);
  auto text=[&](QString t,QRect rect,int role,QColor col){
   auto f=fontBase[role];p.setFont(f);
   QFontMetrics fm(f);if(role==0&&fm.horizontalAdvance(t)>rect.width()){f.setPixelSize(std::max(10,f.pixelSize()*rect.width()/std::max(1,fm.horizontalAdvance(t))));p.setFont(f);fm=QFontMetrics(f);}t=fm.elidedText(t,Qt::ElideRight,rect.width());
   int flags=Qt::AlignVCenter|Qt::AlignLeft|Qt::TextSingleLine;
   if(j["back"].toBool())p.fillRect(rect,QColor(0,0,0,75));
   if(j["textShadow"].toBool()){p.setPen(Qt::black);p.drawText(rect.translated(1,2),flags,t);}
   int glow=val(j,"glow",0,0,5);
   for(int d=glow;d>0;--d){
    QColor halo(col);halo.setAlpha(25);p.setPen(halo);
    for(auto offset:{QPoint(d,0),QPoint(-d,0),QPoint(0,d),QPoint(0,-d)})p.drawText(rect.translated(offset),flags,t);
   }
   if(j["outline"].toBool()){
    p.setPen(Qt::black);
    for(auto offset:{QPoint(1,0),QPoint(-1,0),QPoint(0,1),QPoint(0,-1)})p.drawText(rect.translated(offset),flags,t);
   }
   p.setPen(col);p.drawText(rect,flags,t);
  };
  if(!j["plain"].toBool())text(names[i],{12,6,w-24,20},i==0?2:1,a);
  QRect valueRect(12,j["plain"].toBool()?0:22,w-24,h-(mode==3?22:47));
  double t=still||i>=privateStart||c.previous.isEmpty()||c.previous==c.text?1.:qBound(0.,phase*2.5,1.);
  if(t<1){p.setOpacity(1-t);text(c.previous,valueRect.translated(0,-qRound(t*5)),0,ink);}
  p.setOpacity(t);text(c.text,valueRect.translated(0,qRound(5*(1-t))),c.severity?4:0,c.severity?a:ink);p.setOpacity(1);
  if(mode!=3&&hudanim::validSample(c.value)&&!j["plain"].toBool()){
   p.setRenderHint(QPainter::Antialiasing,quality>1&&j["smooth"].toBool(true));
   int window=meter?val(j,"audioWindow",20,10,30):val(j,"window",60,10,300);
   int top=h-23;
   if(meter){
    for(int q=0;q<2;q++)p.fillRect(QRectF(12,top-5+q*4,(w-24)*hudanim::finiteUnit(q?c.right:c.value,60.),3),a);
    top+=5;
   }
   drawHistory(p,c,QRectF(50,top,w-62,h-6-top),window,graphAnimation,phase,a);
   text(QString::number(window)+"s",{12,top,46,16},3,a);
  }
  p.restore();
 }
 p.end();
 return ss==1?img:img.scaled(target,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
}




#include "ui.h"
#include <QApplication>
#include <QMouseEvent>
#include <QScrollBar>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(int n=6){while(n--)QApplication::processEvents();}
static quint64 bit(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return favoriteBit(n);return 0;}
static void hover(ui_detail::SparkGraph *g){const QPointF pos(g->width()*.67,g->height()*.5);const QPointF global=g->mapToGlobal(pos.toPoint());QMouseEvent e(QEvent::MouseMove,pos,pos,global,Qt::NoButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(g,&e);}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(300,900);dock.show();settle();Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;s.fontPointSize=13;s.compactMetrics=0;
 const char *keys[]={"fps","bitrate_kbps","render_lag_pct","mic_peak_dbfs","system_net_down_mbps","system_net_up_mbps","ram_available_gib","fps_01low"};
 for(auto k:keys){const auto b=bit(k);CHECK(b);s.compactMetrics|=b;}
 dock.setSettings(s);dock.setLiveMonitoring(true);settle();
 auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(scroll);
 const QString screenshots=qEnvironmentVariable("DOCTOR_LIVE_STABILITY_SCREENSHOTS");
 QVector<Sample> samples;int checkedLabels=0,stacked=0,horizontal=0,maxExtra=0,maxCard=0,missingCases=0,micAlerts=0;QHash<QString,int> prior;
 auto save=[&](const QString &name){if(screenshots.isEmpty())return true;scroll->verticalScrollBar()->setValue(0);settle();if(name.contains("highfont")){for(auto *card:dock.findChildren<QFrame*>("doctorMetric"))if(card->isVisible()&&card->property("doctorMetricKey").toString()=="bitrate_kbps"){scroll->ensureWidgetVisible(card,0,16);break;}settle();}return dock.grab().save(screenshots+"/"+name+".png");};
  auto saveProblem=[&](const QString &name){if(screenshots.isEmpty())return true;for(auto *card:dock.findChildren<QFrame*>("doctorMetric"))if(card->isVisible()&&card->property("doctorMetricKey").toString()=="render_lag_pct"){scroll->verticalScrollBar()->setValue(card->mapTo(scroll->widget(),QPoint()).y());settle();return dock.grab().save(screenshots+"/"+name+".png");}return false;};
 // Simulate 1,200 successive one-second live updates with changing numbers.
 // Every plateau stays at a width/font long enough for an incremental runaway
 // to become severe; later plateaux deliberately revisit the original layout.
 for(int tick=-1;tick<1200;++tick){
  if(tick==300){s.fontPointSize=20;dock.setSettings(s);dock.resize(260,620);}
  if(tick==600){s.fontPointSize=13;dock.setSettings(s);dock.resize(730,1080);}
  if(tick==900){s.fontPointSize=13;dock.setSettings(s);dock.resize(300,900);}
  Sample x;x.elapsedMs=qint64(tick+1)*1000;
  x.values={{"fps",tick%2?59.9:100.1},{"bitrate_kbps",tick%3==0?999.:tick%3==1?9999.:6200.+tick%80},{"render_lag_pct",tick%2?9.99:10.01},{"mic_peak_dbfs",tick%2?-6.1:-12.3},{"system_net_down_mbps",tick%2?99.99:100.01},{"system_net_up_mbps",tick%2?9.99:10.01},{"ram_available_gib",tick%2?9.99:10.01},{"fps_01low",tick%2?9.9:100.1}};
  if(tick>=300&&tick<600&&tick%3==0)x.values["bitrate_kbps"]=1234567.+tick%80; // explicit number/unit wrapping
  if(tick>=0){
   if(tick%31==9)x.values.remove("system_net_down_mbps");
   if(tick%37==7)x.values.remove("ram_available_gib");
   if(tick%41==11)x.values.remove("mic_peak_dbfs");
   const bool latch=tick%113>=4&&tick%113<8;x.values["mic_clip_active"]=latch?1.:0.;x.values["mic_clip_events"]=tick/113+1.;
   if(latch)x.values["mic_peak_dbfs"]=-.1;
   samples.append(x);while(samples.size()>120)samples.removeFirst();
   dock.updateView(samples,{},x.elapsedMs,0);
  }else dock.updateView({}, {},0,0);
  settle(6);
  if(tick==0){CHECK(save("Live_start_300px"));CHECK(saveProblem("Live_render_mic_start"));}
  if(tick==300)CHECK(save("Live_highfont_start_260px"));
  if(tick==599)CHECK(save("Live_highfont_end_260px"));
  if(tick==1199){CHECK(save("Live_end_300px"));CHECK(saveProblem("Live_render_mic_end"));}
  CHECK(scroll->widget()->width()<=scroll->viewport()->width()+2);
  int visible=0;ui_detail::SparkGraph *graph=nullptr;
  for(auto *w:dock.findChildren<QFrame*>("doctorMetric"))if(w->isVisible()){
   auto *card=dynamic_cast<ui_detail::MetricCard*>(w);CHECK(card&&card->isCompact());++visible;
   const QString key=card->property("doctorMetricKey").toString();auto *title=card->findChild<QLabel*>("metricTitle"),*value=card->findChild<QLabel*>("metricValue");auto *g=card->graph();CHECK(title&&value&&g&&g->count()<=120);if(tick>=0&&x.values.contains(key))CHECK(g->hasValidData());
   if(!graph&&g->count()>3)graph=g;
   const bool hor=card->isHorizontalCompact();if(hor)++horizontal;else ++stacked;
   QString normalized=value->text();normalized.replace(QChar::fromLatin1('\n'),QChar::fromLatin1(' '));CHECK(normalized==ui_detail::number(tick<0?nullptr:&x,key));if(tick>=0&&!x.values.contains(key))++missingCases;if(key=="mic_peak_dbfs"&&tick>=0){const bool expected=x.values.value("mic_clip_active").toDouble()>=.5;CHECK(card->property("micAlert").toBool()==expected);if(expected)++micAlerts;}
   if(value->text().contains(QChar::fromLatin1('\n'))){const auto *sp=ui_detail::spec(key);CHECK(sp&&*sp->unit&&value->text().section(QChar::fromLatin1('\n'),-1)==QString::fromUtf8(sp->unit));}
   // Compare against a fresh unconstrained label. It cannot inherit the
   // live label's fixed min/max height, which was the feedback-loop source.
   for(auto *l:{title,value}){
    QLabel ref(l->text());ref.setTextFormat(l->textFormat());ref.setWordWrap(l->wordWrap());ref.setAlignment(l->alignment());ref.setFont(l->font());ref.setContentsMargins(l->contentsMargins());ref.setMargin(l->margin());ref.setIndent(l->indent());
    const int natural=hor?l->fontMetrics().height():std::max(l->fontMetrics().height(),ref.heightForWidth(l->width()));
    const int extra=l->height()-natural;maxExtra=std::max(maxExtra,extra);
    const int tightInk=l->fontMetrics().boundingRect(QRect(0,0,std::max(1,l->contentsRect().width()),10000),hor?Qt::TextSingleLine:Qt::TextWordWrap|Qt::TextWrapAnywhere,l->text()).height();
    const bool reservedValue=l==value&&!hor&&dock.width()<=320&&s.fontPointSize>=13;const int extraLimit=reservedValue?l->fontMetrics().lineSpacing()+6:6;
    if(extra>extraLimit||l->height()+2<tightInk||(hor&&l->fontMetrics().horizontalAdvance(l->text())>l->contentsRect().width()+2)){
     std::cerr<<"LIVE HEIGHT/INK regression tick="<<tick<<" width="<<dock.width()<<" font="<<s.fontPointSize<<" metric="<<key.toStdString()<<" label="<<l->objectName().toStdString()<<" horizontal="<<hor<<" height="<<l->height()<<" independent-natural="<<natural<<" ink="<<tightInk<<" extra="<<extra<<" text="<<l->text().toStdString()<<"\n";save("Live_regression");return 2;
    }++checkedLabels;
   }
   const QRect tr(title->mapTo(card,QPoint()),title->size()),vr(value->mapTo(card,QPoint()),value->size()),gr(g->mapTo(card,QPoint()),g->size());
   CHECK(card->rect().contains(tr)&&card->rect().contains(vr)&&card->rect().contains(gr));const QFontMetricsF gm(g->font());const int fixedPlot=std::max(28,qCeil(std::max(gm.height(),gm.boundingRect(QString::fromUtf8("Нет данных")).height()))+8);CHECK(gr.height()==fixedPlot&&g->minimumHeight()==fixedPlot&&g->maximumHeight()==fixedPlot);
   const auto *header=dynamic_cast<ui_detail::MetricCard*>(card)->compactDragHandle();const QRect hr(header->mapTo(card,QPoint()),header->size());CHECK(hr.contains(tr)&&hr.contains(vr));int lastBottom=hr.bottom();auto *ratio=card->findChild<QLabel*>("metricFrameRatio");auto *spacer=card->findChild<QWidget*>("doctorCompactRatioSpacer");QWidget *slot=ratio&&ratio->isVisible()?static_cast<QWidget*>(ratio):spacer&&spacer->isVisible()?spacer:nullptr;if(slot){const QRect rr(slot->mapTo(card,QPoint()),slot->size());CHECK(card->rect().contains(rr)&&rr.top()-lastBottom<=12&&rr.top()>lastBottom);lastBottom=rr.bottom();}CHECK(gr.top()-lastBottom<=12&&card->height()-gr.bottom()<=12);
   maxCard=std::max(maxCard,card->height());
   // Fixed geometry independent of value digits, N/A, first sample, and
   // alert latch. Account only for real card width (scrollbar changes).
   const QString signature=QString::number(dock.width())+"/"+QString::number(s.fontPointSize)+"/"+key+"/"+QString::number(card->width());
   if(prior.contains(signature)&&prior.value(signature)!=card->height()){std::cerr<<"Fixed card geometry drift: tick "<<tick<<" "<<signature.toStdString()<<" previous "<<prior.value(signature)<<" current "<<card->height()<<" value "<<value->text().toStdString()<<"\n";save("Live_regression");return 3;}
   if(!prior.contains(signature))prior.insert(signature,card->height());
  }CHECK(visible==8);
  if(tick%31==0){scroll->verticalScrollBar()->setValue(tick%62?scroll->verticalScrollBar()->maximum():0);if(graph)hover(graph);settle(2);}
 }
 CHECK(stacked>0&&horizontal>0&&checkedLabels==1201*8*2&&missingCases>0&&micAlerts>0);dock.setLiveMonitoring(false);
 std::cout<<"PASS 1200 successive live updates, "<<checkedLabels<<" independent label bounds, "<<stacked<<" stacked / "<<horizontal<<" horizontal cards; max extra label height "<<maxExtra<<"px and max card "<<maxCard<<"px, exact fixed height across changing digits/N/A/first sample and mic alerts ("<<missingCases<<" missing / "<<micAlerts<<" latch cases), resize/font/scroll/hover and full number+unit preserved; DPR "<<dock.devicePixelRatioF()<<"\n";
}

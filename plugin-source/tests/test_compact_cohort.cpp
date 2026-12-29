#include "popout_monitor.h"
#include <QApplication>
#include <QScrollBar>
#include <QFontMetricsF>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(int n=10){while(n--)QApplication::processEvents();}
static int idx(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return int(n);return -1;}
static quint64 maskFor(const QVector<int> &ids){quint64 mask=0;for(int n:ids)if(n>=0)mask|=favoriteBit(size_t(n));return mask;}
static QString clean(QString s){s.replace(QChar(0x00a0),' ');s.replace(QChar(0x202f),' ');return s.simplified();}
static QString keyFor(QFrame *c,bool po){if(!po)return c->property("doctorMetricKey").toString();const int n=c->property("metricIndex").toInt();return n>=0&&n<int(favoriteSpecs.size())?QString::fromLatin1(favoriteSpecs[size_t(n)].key):QString{};}
static bool hasRatio(const QString &k){return ui_detail::frameRatioStage(k)!=ui_detail::FrameRatioStage::None;}
struct Cohort {int count=0,height=0,plotY=0,plotH=0,headerH=0,ratioH=0,columns=0,minWidth=0,maxWidth=0;QHash<QString,QPair<int,qreal>> titleExtents;};
static bool verify(QWidget &window,bool po,int expected,const Sample *sample,Cohort &out,int &checks){
 const auto frames=window.findChildren<QFrame*>(po?"doctorPopoutCard":"doctorMetric");QVector<QFrame*> cards;QSet<int> lefts;
 for(auto *c:frames)if(c->isVisible())cards<<c;
 if(cards.size()!=expected){std::cerr<<"Visible cohort "<<po<<" has "<<cards.size()<<" cards expected "<<expected<<"\n";return false;}
 out={};out.count=cards.size();out.minWidth=90000;int maxHeader=0,maxRatio=0,maxPlot=0;bool cohortHasRatio=false;for(auto *c:cards)cohortHasRatio|=hasRatio(keyFor(c,po));
 for(auto *c:cards){
  const QString key=keyFor(c,po);auto *title=c->findChild<QLabel*>(po?"doctorPopoutName":"metricTitle"),*value=c->findChild<QLabel*>(po?"doctorPopoutValue":"metricValue"),*ratio=c->findChild<QLabel*>(po?"doctorPopoutFrameRatio":"metricFrameRatio");auto *g=c->findChild<QWidget*>("doctorSparkGraph");
  if(!title||!value||!g||!title->isVisible()||!value->isVisible()||!g->isVisible()){std::cerr<<"Missing visible card children "<<key.toStdString()<<"\n";return false;}
  out.titleExtents[key]=qMakePair(title->height(),QFontMetricsF(title->font()).height());const QRect tr(title->mapTo(c,QPoint()),title->size()),vr(value->mapTo(c,QPoint()),value->size()),gr(g->mapTo(c,QPoint()),g->size());int lastBottom=std::max(tr.bottom(),vr.bottom());
  if(!c->rect().contains(tr)||!c->rect().contains(vr)||!c->rect().contains(gr)||gr.top()<=lastBottom||c->height()-gr.bottom()>12){std::cerr<<"Intrinsic label/plot bounds violated "<<key.toStdString()<<" card="<<c->height()<<" graph="<<gr.top()<<".."<<gr.bottom()<<" header="<<lastBottom<<"\n";return false;}
  if(hasRatio(key)){
   if(!ratio||!ratio->isVisible()||ratio->text().isEmpty()){std::cerr<<"Applicable ratio absent "<<key.toStdString()<<"\n";return false;}
   const QRect rr(ratio->mapTo(c,QPoint()),ratio->size());if(!c->rect().contains(rr)||rr.top()<=lastBottom||rr.bottom()>=gr.top()){std::cerr<<"Ratio overlaps header/plot "<<key.toStdString()<<"\n";return false;}lastBottom=rr.bottom();
   const auto data=ui_detail::frameRatio(sample,key);const QString text=clean(ratio->text()),tip=clean(ratio->toolTip());if(data.available()){const auto exact=clean(ui_detail::frameRatioNumber(*data.lost))+" / "+clean(ui_detail::frameRatioNumber(data.total()));if(!tip.contains(exact)||(!text.contains(exact)&&!text.contains(QString::fromUtf8("≈")))){std::cerr<<"Ratio values changed by cohort "<<key.toStdString()<<"\n";return false;}}else if(!text.contains(QString::fromUtf8("н/д"))){std::cerr<<"Missing ratio invented "<<key.toStdString()<<"\n";return false;}
  }else if(ratio&&ratio->isVisible()){std::cerr<<"Fake ratio visible on "<<key.toStdString()<<"\n";return false;}
  QWidget *header=nullptr,*ratioSlot=nullptr;
  if(po){header=c->findChild<QWidget*>("doctorPopoutHeader");ratioSlot=c->findChild<QWidget*>("doctorPopoutRatioSlot");}
  else{auto *mc=dynamic_cast<ui_detail::MetricCard*>(c);if(!mc)return false;header=mc->compactDragHandle();auto *blank=c->findChild<QWidget*>("doctorCompactRatioSpacer");
   if(!blank||blank->isVisible()!=(cohortHasRatio&&!hasRatio(key))){std::cerr<<"Blank ratio reserve visibility wrong "<<key.toStdString()<<"\n";return false;}
   ratioSlot=hasRatio(key)?static_cast<QWidget*>(ratio):blank;
   const auto intrinsic=mc->compactIntrinsicHeights();maxHeader=std::max(maxHeader,intrinsic.header);maxRatio=std::max(maxRatio,intrinsic.ratio);maxPlot=std::max(maxPlot,intrinsic.plot);
   if(header->height()<intrinsic.header||g->height()<intrinsic.plot||(hasRatio(key)&&ratioSlot->height()<intrinsic.ratio)){std::cerr<<"Common reserve below intrinsic "<<key.toStdString()<<"\n";return false;}
  }
  if(!header||!header->isVisible()||!ratioSlot||ratioSlot->isVisible()!=cohortHasRatio){std::cerr<<"Shared header/ratio slot not visible as cohort needs "<<key.toStdString()<<"\n";return false;}
  const QRect hr(header->mapTo(c,QPoint()),header->size());if(!hr.contains(tr)||!hr.contains(vr)||hr.bottom()>=gr.top()){std::cerr<<"Header text outside shared host "<<key.toStdString()<<"\n";return false;}
  const int sharedRatio=cohortHasRatio?ratioSlot->height():0;
  if(cohortHasRatio){const QRect sr(ratioSlot->mapTo(c,QPoint()),ratioSlot->size());if(!c->rect().contains(sr)||sr.top()<=hr.bottom()||sr.bottom()>=gr.top()){std::cerr<<"Shared ratio slot overlaps header/plot "<<key.toStdString()<<"\n";return false;}if(hasRatio(key)){const QRect rr(ratio->mapTo(c,QPoint()),ratio->size());if(!sr.contains(rr)){std::cerr<<"Ratio label escapes shared slot "<<key.toStdString()<<"\n";return false;}}}
  const QFontMetricsF gm(g->font());const int plotExpected=std::max(po?32:28,qCeil(std::max(gm.height(),gm.boundingRect(QString::fromUtf8("Нет данных")).height()))+8);
  if(g->height()!=plotExpected||g->minimumHeight()!=plotExpected||g->maximumHeight()!=plotExpected){std::cerr<<"Plot not fixed per font "<<key.toStdString()<<"\n";return false;}
  // All actual label lines must fit their allocated width/height. Do not
  // confuse an explicit new-line unit with one long single-line string.
  for(auto *l:{title,value,ratio})if(l&&l->isVisible()){
   const auto lm=l->fontMetrics();const auto lines=l->text().split(QChar('\n'));
   if(!l->wordWrap()){int inkWidth=0;for(const auto &line:lines)inkWidth=std::max(inkWidth,lm.horizontalAdvance(line));if(inkWidth>l->contentsRect().width()+2||lm.height()+(lines.size()-1)*lm.lineSpacing()>l->height()+2){std::cerr<<"Cohort clipping "<<key.toStdString()<<" "<<l->objectName().toStdString()<<"\n";return false;}}
   else{const int needed=lm.boundingRect(QRect(0,0,std::max(1,l->contentsRect().width()),10000),Qt::TextWordWrap|Qt::TextWrapAnywhere,l->text()).height();if(needed>l->height()+2){std::cerr<<"Wrapped cohort label clipped "<<key.toStdString()<<" "<<l->objectName().toStdString()<<" needed "<<needed<<" actual "<<l->height()<<"\n";return false;}}
  }
  if(out.height==0){out.height=c->height();out.plotY=gr.top();out.plotH=gr.height();out.headerH=header->height();out.ratioH=sharedRatio;}
  else if(out.height!=c->height()||out.plotY!=gr.top()||out.plotH!=gr.height()||out.headerH!=header->height()||out.ratioH!=sharedRatio){
   std::cerr<<"Unequal cohort "<<(po?"popout":"main")<<" "<<key.toStdString()<<" card "<<c->width()<<"x"<<c->height()<<" plot y/h "<<gr.top()<<"/"<<gr.height()<<" expected h/y/h "<<out.height<<"/"<<out.plotY<<"/"<<out.plotH<<"\n";return false;
  }
  out.minWidth=std::min(out.minWidth,c->width());out.maxWidth=std::max(out.maxWidth,c->width());lefts.insert(c->mapTo(&window,QPoint()).x());++checks;
 }
 if(!po&&(out.headerH!=maxHeader||out.ratioH!=maxRatio||out.plotH!=maxPlot)){std::cerr<<"Shared cohort not exact max intrinsic "<<out.headerH<<"/"<<out.ratioH<<"/"<<out.plotH<<" vs "<<maxHeader<<"/"<<maxRatio<<"/"<<maxPlot<<"\n";return false;}
 out.columns=lefts.size();
 if(out.maxWidth-out.minWidth>1||out.columns<1||out.columns>2){std::cerr<<"Unbalanced cohort widths/columns "<<out.minWidth<<".."<<out.maxWidth<<" cols="<<out.columns<<"\n";return false;}
 return true;
}
static Sample sampleAt(int tick){Sample x;x.elapsedMs=qint64(tick+1)*1000;
 x.values={{"fps",tick%2?59.9:100.1},{"bitrate_kbps",tick%3==0?999.:12001.},{"record_bitrate_kbps",tick%2?9012.:999.},{"render_lag_pct",tick%2?.02:9.99},{"encode_lag_pct",tick%2?1.12:10.01},{"network_drop_pct",tick%2?0.:1.2},{"render_lag_observed_pct",tick%2?.03:1.04},{"encode_lag_observed_pct",tick%2?.06:2.05},{"network_drop_observed_pct",tick%2?.01:1.06},{"system_net_down_mbps",tick%2?99.99:100.01},{"system_cpu_pct",34.2},{"system_gpu_pct",59.3},{"mic_peak_dbfs",tick%113>=4&&tick%113<8?-.1:-6.3},{"mic_clip_active",tick%113>=4&&tick%113<8?1.:0.}};
 const char *passed[]={"render_frames_passed","encode_frames_passed","network_frames_passed"},*lost[]={"render_frames_missed","encode_frames_skipped","network_frames_dropped"};
 const char *pct[]={"render_lag_observed_pct","encode_lag_observed_pct","network_drop_observed_pct"};
 for(int n=0;n<3;++n){x.values.remove(pct[n]);if(tick%31==9+n)continue;const double good=12000.+tick*61+n*500.;x.values[passed[n]]=good;if(tick%37==7+n)continue;const double bad=tick%17+n;x.values[lost[n]]=bad;x.values[pct[n]]=100.*bad/(good+bad);}
 if(tick>=300&&tick<600&&tick%3==0)x.values["bitrate_kbps"]=1234567.+tick;
 if(tick%41==11)x.values.remove("mic_peak_dbfs");if(tick%43==19)x.values.remove("system_net_down_mbps");return x;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,900);dock.show();PopoutMonitor monitor;settle();
 const QVector<int> mixed={idx("bitrate_kbps"),idx("record_bitrate_kbps"),idx("render_lag_pct"),idx("encode_lag_pct"),idx("network_drop_pct"),idx("render_lag_observed_pct"),idx("encode_lag_observed_pct"),idx("network_drop_observed_pct"),idx("system_net_down_mbps"),idx("fps"),idx("system_cpu_pct"),idx("system_gpu_pct"),idx("mic_peak_dbfs")};for(int n:mixed)CHECK(n>=0);
 const QVector<int> small={idx("fps"),idx("system_cpu_pct"),idx("system_gpu_pct")};
 Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;s.fontPointSize=13;s.compactMetrics=maskFor(mixed);s.compactOrder=mixed;s.popoutMetrics=s.compactMetrics;s.popoutOrder=mixed;s.popoutW=680;s.popoutH=720;
 s=normalize(s);dock.setSettings(s);monitor.setSettings(s);dock.setMeasuredMetrics(MetricAll);dock.setLiveMonitoring(true);monitor.openMonitor();settle();
 const QString output=qEnvironmentVariable("DOCTOR_COHORT_SCREENSHOTS");auto save=[&](const QString& name){if(output.isEmpty())return true;for(auto *sc:{dock.findChild<QScrollArea*>("doctorMainScroll"),monitor.findChild<QScrollArea*>("doctorPopoutScroll")})sc->verticalScrollBar()->setValue(0);settle();return dock.grab().save(output+"/"+name+"_main.png")&&monitor.grab().save(output+"/"+name+"_popout.png");};
 QVector<Sample> samples;int checks=0;Cohort initialMain,initialPopout;
 auto update=[&](){const auto ms=samples.isEmpty()?0:samples.last().elapsedMs;dock.updateView(samples,{},ms,0);monitor.updateSamples(samples,MetricAll,true);settle();};
 update();if(!verify(dock,false,mixed.size(),nullptr,initialMain,checks)||!verify(monitor,true,mixed.size(),nullptr,initialPopout,checks)){save("Cohort_baseline_failure");return 2;}CHECK(initialMain.columns==2&&initialPopout.columns==2);
 samples<<sampleAt(0);update();Cohort firstMain,firstPopout;CHECK(verify(dock,false,mixed.size(),&samples.last(),firstMain,checks)&&verify(monitor,true,mixed.size(),&samples.last(),firstPopout,checks));CHECK(firstMain.height==initialMain.height&&firstPopout.height==initialPopout.height);CHECK(save("Cohort_mixed_wide"));
 // Shrink selected cohort without retaining a global ratio reserve. All
 // smaller selected metrics are members of the mixed cohort above.
 s.compactMetrics=maskFor(small);s.compactOrder=small;s.popoutMetrics=s.compactMetrics;s.popoutOrder=small;dock.setSettings(s);monitor.setSettings(s);settle();Cohort littleMain,littlePopout;
 CHECK(verify(dock,false,small.size(),&samples.last(),littleMain,checks)&&verify(monitor,true,small.size(),&samples.last(),littlePopout,checks));CHECK(littleMain.height<firstMain.height&&littlePopout.height<firstPopout.height);CHECK(littleMain.columns==2&&littlePopout.columns==2);CHECK(save("Cohort_only_short_no_ratio"));
 s.compactMetrics=maskFor(mixed);s.compactOrder=mixed;s.popoutMetrics=s.compactMetrics;s.popoutOrder=mixed;dock.setSettings(s);monitor.setSettings(s);settle();
 // Same selection restored, geometry recalculated; no stale prior height.
 Cohort restoredMain,restoredPopout;CHECK(verify(dock,false,mixed.size(),&samples.last(),restoredMain,checks)&&verify(monitor,true,mixed.size(),&samples.last(),restoredPopout,checks));auto restored=[&](const Cohort& a,const Cohort& b){if(a.minWidth!=b.minWidth||a.maxWidth!=b.maxWidth||a.columns!=b.columns||a.ratioH!=b.ratioH||a.plotH!=b.plotH)return false;const int delta=b.height-a.height;if(!delta)return a.headerH==b.headerH&&a.plotY==b.plotY;if(std::abs(delta)>2||b.headerH-a.headerH!=delta||b.plotY-a.plotY!=delta)return false;for(auto it=a.titleExtents.cbegin();it!=a.titleExtents.cend();++it){const auto after=b.titleExtents.value(it.key());if(!qFuzzyCompare(it.value().second,after.second)&&after.first-it.value().first==delta){std::cout<<"Selection rebuild native title rounding "<<it.key().toStdString()<<" "<<it.value().first<<"→"<<after.first<<" font height "<<it.value().second<<"→"<<after.second<<"; ratio/plot unchanged\n";return true;}}return false;};CHECK(restored(firstMain,restoredMain)&&restored(firstPopout,restoredPopout));
 QHash<QString,QPair<int,int>> fixed;int oneCol=0,twoCol=0;
 for(int tick=0;tick<1200;++tick){
  if(tick==0){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(300,900);monitor.resize(300,620);}
  if(tick==300){s.fontPointSize=20;dock.setSettings(s);monitor.setSettings(s);dock.resize(260,620);monitor.resize(260,620);}
  if(tick==600){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(730,900);monitor.resize(680,720);}
  if(tick==900){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(300,900);monitor.resize(300,620);}
  auto x=sampleAt(tick);x.elapsedMs=qint64(tick+2)*1000;samples<<x;while(samples.size()>120)samples.removeFirst();update();
  Cohort m,p;if(!verify(dock,false,mixed.size(),&samples.last(),m,checks)||!verify(monitor,true,mixed.size(),&samples.last(),p,checks)){std::cerr<<"Failure tick "<<tick<<" phase "<<tick/300<<"\n";save("Cohort_live_failure");return 3;}
  for(bool po:{false,true}){auto c=po?p:m;if(c.columns==1)++oneCol;else ++twoCol;const QString signature=QString::number(po)+"/"+QString::number(tick/300)+"/"+QString::number(s.fontPointSize)+"/"+QString::number(c.minWidth)+"/"+QString::number(c.maxWidth);
   const auto geometry=qMakePair(c.height,c.plotY);
   if(fixed.contains(signature)&&fixed.value(signature)!=geometry){std::cerr<<"Live cohort geometry drift tick "<<tick<<" "<<signature.toStdString()<<" old h/y "<<fixed.value(signature).first<<"/"<<fixed.value(signature).second<<" new "<<geometry.first<<"/"<<geometry.second<<"\n";return 4;}
   fixed[signature]=geometry;
  }
  if(tick%41==0){for(auto *sc:{dock.findChild<QScrollArea*>("doctorMainScroll"),monitor.findChild<QScrollArea*>("doctorPopoutScroll")})sc->verticalScrollBar()->setValue(tick%82?sc->verticalScrollBar()->maximum():0);settle(2);}
  if(tick==599)CHECK(save("Cohort_high_font"));if(tick==899)CHECK(save("Cohort_live_wide"));if(tick==1199)CHECK(save("Cohort_after_20min"));
 }CHECK(oneCol>0&&twoCol>0);
 std::cout<<"PASS uniform compact cohort main and selected popout: equal fixed card height and aligned plot baseline across mixed long/short/class ratio and no-ratio cards, dynamic smaller no-ratio subset, "<<checks<<" card checks /1200 live ticks, 1/2 columns, missing/alert, no invented ratio, fixed sample-only geometry; DPR "<<dock.devicePixelRatioF()<<"\n";
}

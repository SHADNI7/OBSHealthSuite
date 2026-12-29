#include "popout_monitor.h"
#include <QApplication>
#include <QScrollBar>
#include <QLocale>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(int n=6){while(n--)QApplication::processEvents();}
static int idx(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return int(n);return -1;}
static quint64 maskFor(const QVector<int> &ids){quint64 mask=0;for(int n:ids)if(n>=0)mask|=favoriteBit(size_t(n));return mask;}
static QString clean(QString s){s.replace(QChar(0x00a0),' ');s.replace(QChar(0x202f),' ');return s.simplified();}
static QString grouped(quint64 n){return clean(QLocale(QLocale::Russian,QLocale::Russia).toString(n));}
struct Stage{const char *passed,*lost,*totalDelta,*lostDelta,*observed,*stageHint;};
static const Stage stages[]={
 {"render_frames_passed","render_frames_missed","render_total_delta","render_lag_delta","render_frames_observed","рендер"},
 {"encode_frames_passed","encode_frames_skipped","encode_total_delta","encode_lag_delta","encode_frames_observed","видеовыход"},
 {"network_frames_passed","network_frames_dropped","network_total_delta","network_drop_delta","network_frames_observed","трансляции"}
};
static int stage(const QString &key){if(key=="render_lag_pct"||key=="render_lag_observed_pct")return 0;if(key=="encode_lag_pct"||key=="encode_lag_observed_pct")return 1;if(key=="bitrate_kbps"||key=="network_drop_pct"||key=="network_drop_observed_pct")return 2;return -1;}
static Sample raw(qint64 ms){Sample x;x.elapsedMs=ms;x.values={{"fps",59.9},{"bitrate_kbps",6240.},{"record_bitrate_kbps",8030.},{"system_net_down_mbps",52.3},{"render_lag_pct",0.},{"encode_lag_pct",.02},{"network_drop_pct",.12}};return x;}
static QLabel *ratioFor(QFrame *card,bool popout){return card->findChild<QLabel*>(popout?"doctorPopoutFrameRatio":"metricFrameRatio");}
static QString cardKey(QFrame *card,bool popout){if(!popout)return card->property("doctorMetricKey").toString();const int n=card->property("metricIndex").toInt();return n>=0&&n<int(favoriteSpecs.size())?QString::fromLatin1(favoriteSpecs[size_t(n)].key):QString{};}
static bool verifyCard(QFrame *card,bool popout,const Sample *sample,bool ordinary,int &verified){
 const auto key=cardKey(card,popout);const int n=stage(key);auto *r=ratioFor(card,popout);
 if(n<0){if(r&&r->isVisible()){std::cerr<<"Unrelated card ratio "<<key.toStdString()<<"\n";return false;}return true;}
 if(!r||!r->isVisible()||r->text().isEmpty()){std::cerr<<"Ratio absent for "<<key.toStdString()<<"\n";return false;}
 if(popout&&r->property("metricKey").toString()!=key){std::cerr<<"Wrong popout metric identity\n";return false;}
 const QString shown=clean(r->text()),tip=clean(r->toolTip());const auto &spec=stages[n];
 const auto passed=sample?doctor::metric(*sample,spec.passed):std::nullopt;
 const auto lost=sample?doctor::metric(*sample,spec.lost):std::nullopt;
 const auto valid=[](const std::optional<double> &v){return v&&std::isfinite(*v)&&*v>=0&&*v<=9007199254740991.&&std::floor(*v)==*v;};
 if(valid(passed)&&valid(lost)&&*passed+*lost<=9007199254740991.){
  const auto numerator=quint64(*lost),denominator=quint64(*passed)+numerator;
  const QString exact=grouped(numerator)+" / "+grouped(denominator);
  const bool exactPair=shown.contains(exact);const bool hasFrameUnit=shown.contains(QString::fromUtf8("кадр"));
  const bool fullTip=tip.contains(grouped(numerator))&&tip.contains(grouped(denominator))&&tip.contains(grouped(quint64(*passed)));
  const int colon=r->text().indexOf(QChar::fromLatin1(':'));const int prefixRoom=r->text().contains(QChar::fromLatin1('\n'))||colon<0?0:r->fontMetrics().horizontalAdvance(r->text().left(colon+1)+" ");
  const int countRoom=r->contentsRect().width()-prefixRoom;const bool canFitExact=r->fontMetrics().horizontalAdvance(exact)+8<=countRoom;const bool canFitFullUnit=r->fontMetrics().horizontalAdvance(exact+QString::fromUtf8(" кадров"))+10<=countRoom;
  const bool markedApproximation=shown.contains(QString::fromUtf8("≈"));
  if((ordinary&&canFitExact&&!exactPair)||(ordinary&&canFitFullUnit&&!hasFrameUnit)||(!exactPair&&!markedApproximation)||!fullTip||shown.contains(QString::fromUtf8("н/д"))||!tip.contains(QString::fromUtf8(spec.stageHint),Qt::CaseInsensitive)){
   std::cerr<<key.toStdString()<<" ratio expected "<<exact.toStdString()<<", displayed '"<<shown.toStdString()<<"', tooltip '"<<tip.toStdString()<<"'\n";return false;
  }
 }else if(!shown.contains(QString::fromUtf8("н/д"))||tip.isEmpty()){std::cerr<<"Missing pair shown as real total "<<key.toStdString()<<" "<<shown.toStdString()<<"\n";return false;}
 const QRect rect(r->mapTo(card,QPoint()),r->size());if(!card->rect().contains(rect)||r->height()<r->fontMetrics().height()||r->toolTip().isEmpty()){std::cerr<<"Ratio geometry invalid "<<key.toStdString()<<"\n";return false;}
 // Actual styled label shape must contain the entire ratio; compact extreme
 // abbreviations are fine only with the full exact grouped tooltip above.
 QLabel ref(r->text());ref.setFont(r->font());ref.setWordWrap(r->wordWrap());ref.setTextFormat(r->textFormat());ref.setMargin(r->margin());ref.setIndent(r->indent());ref.setContentsMargins(r->contentsMargins());
 const auto lines=r->text().split(QChar::fromLatin1('\n'));int maxWidth=0;for(auto &line:lines)maxWidth=std::max(maxWidth,r->fontMetrics().horizontalAdvance(line));
 const int inkHeight=r->fontMetrics().height()+(lines.size()-1)*r->fontMetrics().lineSpacing();
 if(inkHeight>r->height()+2||maxWidth>r->contentsRect().width()+2){std::cerr<<"Ratio ink clipped "<<key.toStdString()<<" "<<shown.toStdString()<<" text bounds "<<maxWidth<<"x"<<inkHeight<<" label "<<r->width()<<"x"<<r->height()<<"\n";return false;}
 ++verified;return true;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,900);dock.show();PopoutMonitor monitor;settle();
 const QVector<int> chosen={idx("bitrate_kbps"),idx("render_lag_pct"),idx("encode_lag_pct"),idx("network_drop_pct"),idx("render_lag_observed_pct"),idx("encode_lag_observed_pct"),idx("network_drop_observed_pct"),idx("record_bitrate_kbps"),idx("system_net_down_mbps"),idx("fps")};
 for(int n:chosen)CHECK(n>=0);
 Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;s.fontPointSize=13;s.compactMetrics=maskFor(chosen);s.compactOrder=chosen;s.popoutMetrics=s.compactMetrics;s.popoutOrder=chosen;s.popoutW=680;s.popoutH=720;
 s=normalize(s);dock.setSettings(s);monitor.setSettings(s);dock.setMeasuredMetrics(MetricAll);dock.setLiveMonitoring(true);monitor.openMonitor();settle();
 int verified=0;QHash<QString,QPair<int,int>> fixedAll,appearanceBaselines;QHash<QString,QString> geometryDetails,appearanceDetails;QHash<QString,QPair<int,qreal>> appearanceTitle;int phase=-1,currentTick=-1,onePixelRoundtrips=0;const QString output=qEnvironmentVariable("DOCTOR_FRAME_RATIO_SCREENSHOTS");
 auto update=[&](const QVector<Sample>&recent){const auto ms=recent.isEmpty()?0:recent.last().elapsedMs;dock.updateView(recent,{},ms,0);monitor.updateSamples(recent,MetricAll,true);settle();};
 auto checkAll=[&](const Sample *x,bool ordinary){int a=0,b=0;for(bool po:{false,true}){auto cards=po?monitor.findChildren<QFrame*>("doctorPopoutCard"):dock.findChildren<QFrame*>("doctorMetric");for(auto *c:cards)if(c->isVisible()){if(po)++b;else ++a;if(!verifyCard(c,po,x,ordinary,verified))return false;auto *r=ratioFor(c,po);const QString key=cardKey(c,po);const auto appearance=QString::number(po)+"/"+QString::number(s.fontPointSize)+"/"+QString::number(c->width())+"/"+key;const auto signature=QString::number(phase)+"/"+appearance;const auto pair=qMakePair(c->height(),r&&r->isVisible()?r->height():0);const auto describe=[&](){QString details;for(auto *l:c->findChildren<QLabel*>())if(l->isVisible())details+=QString(" %1:%2x%3 font=%4 fm=%5 pt=%6").arg(l->objectName()).arg(l->width()).arg(l->height()).arg(l->font().family()).arg(QFontMetricsF(l->font()).height()).arg(l->font().pointSizeF());return details;};
 if(fixedAll.contains(signature)&&fixedAll.value(signature)!=pair){std::cerr<<"FIXED LIVE geometry changed tick "<<currentTick<<" "<<signature.toStdString()<<" old "<<fixedAll.value(signature).first<<"/"<<fixedAll.value(signature).second<<" new "<<pair.first<<"/"<<pair.second<<"\nPrevious:"<<geometryDetails.value(signature).toStdString()<<"\nCurrent:"<<describe().toStdString()<<"\n";return false;}
 if(!fixedAll.contains(signature)){const auto details=describe();fixedAll[signature]=pair;geometryDetails[signature]=details;
  // Native font repolish can round a two-line title by 1px per line.
  // Permit only a measured title-font change that explains the full card
  // delta (max 2px); ratio exact and inside each plateau no tolerance.
  const auto *caption=c->findChild<QLabel*>(po?"doctorPopoutName":"metricTitle");const auto titleMetric=qMakePair(caption?caption->height():0,caption?QFontMetricsF(caption->font()).height():0.);
  if(appearanceBaselines.contains(appearance)){const auto before=appearanceBaselines.value(appearance);const int delta=pair.first-before.first;const auto oldTitle=appearanceTitle.value(appearance);const bool explainedRounding=delta!=0&&std::abs(delta)<=2&&!qFuzzyCompare(oldTitle.second,titleMetric.second)&&delta==titleMetric.first-oldTitle.first;
   if(before.second!=pair.second||(delta!=0&&!explainedRounding)){std::cerr<<"Layout round-trip drift at tick "<<currentTick<<" "<<appearance.toStdString()<<" previous "<<before.first<<"/"<<before.second<<" current "<<pair.first<<"/"<<pair.second<<"\nPrevious:"<<appearanceDetails.value(appearance).toStdString()<<"\nCurrent:"<<details.toStdString()<<"\n";return false;}
   if(delta!=0){++onePixelRoundtrips;std::cout<<std::abs(delta)<<"px native title rounding after font round-trip at tick "<<currentTick<<" "<<appearance.toStdString()<<" "<<before.first<<"→"<<pair.first<<"\nPrevious:"<<appearanceDetails.value(appearance).toStdString()<<"\nCurrent:"<<details.toStdString()<<"\n";}}
  else{appearanceBaselines[appearance]=pair;appearanceDetails[appearance]=details;appearanceTitle[appearance]=titleMetric;}
 }}}return a==chosen.size()&&b==chosen.size();};
 auto save=[&](const QString& name){if(output.isEmpty())return true;auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");scroll->verticalScrollBar()->setValue(0);auto *pop=monitor.findChild<QScrollArea*>("doctorPopoutScroll");pop->verticalScrollBar()->setValue(0);settle();return dock.grab().save(output+"/"+name+"_main.png")&&monitor.grab().save(output+"/"+name+"_popout.png");};
 update({});CHECK(checkAll(nullptr,true));
 // The separately observed total deliberately differs from the paired total:
 // missing loss numerator on 3,000 frames contributes to observed only.
 Session session;session.begin(s,{},true);auto first=raw(1000);for(auto &p:stages)first.values[p.totalDelta]=3000.;session.append(first);
 update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 auto paired=raw(2000);for(int n=0;n<3;++n){paired.values[stages[n].totalDelta]=12000.;paired.values[stages[n].lostDelta]=n==0?0.:n==1?3.:15.;}
 session.append(paired);for(int n=0;n<3;++n)CHECK(metric(session.recent.last(),stages[n].observed)==15000.);
 update(session.recent);CHECK(checkAll(&session.recent.last(),true));for(bool po:{false,true}){auto cards=po?monitor.findChildren<QFrame*>("doctorPopoutCard"):dock.findChildren<QFrame*>("doctorMetric");for(auto *c:cards)if(c->isVisible()&&stage(cardKey(c,po))>=0){auto *r=ratioFor(c,po);CHECK(r&&clean(r->text()).contains(QString::fromUtf8("12 000 кадров")));}}CHECK(save("Ratio_paired_12000"));
 auto more=raw(3000);for(int n=0;n<3;++n){more.values[stages[n].totalDelta]=100.;more.values[stages[n].lostDelta]=n+1.;}session.append(more);update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 auto missing=raw(4000);for(auto &p:stages){missing.values[p.totalDelta]=500.;missing.unavailable[p.lostDelta]=QString::fromUtf8("Счётчик недоступен");}session.append(missing);update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 // Reset via genuine new Session: previous 12,100 paired frames must vanish.
 session.begin(s,{},true);auto reset=raw(1000);session.append(reset);update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 auto zero=raw(1500);for(auto &p:stages){zero.values[p.totalDelta]=0.;zero.values[p.lostDelta]=0.;}session.append(zero);update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 auto resumed=raw(2000);for(auto &p:stages){resumed.values[p.totalDelta]=90.;resumed.values[p.lostDelta]=0.;}session.append(resumed);update(session.recent);CHECK(checkAll(&session.recent.last(),true));
 // Largest integer supported by session counters (2^53-1) must remain exactly
 // grouped in the tooltip. Adding one frame crosses the safe-integer limit.
 session.begin(s,{},true);auto huge=raw(1000);for(auto &p:stages){huge.values[p.totalDelta]=9007199254740991.;huge.values[p.lostDelta]=123456789012345.;}session.append(huge);update(session.recent);CHECK(checkAll(&session.recent.last(),false));CHECK(save("Ratio_max_safe_integer"));
 auto overflow=raw(2000);for(auto &p:stages){overflow.values[p.totalDelta]=1.;overflow.values[p.lostDelta]=0.;}session.append(overflow);update(session.recent);CHECK(checkAll(&session.recent.last(),false));
 // 1,200 consecutive samples on one live session; exact fixed card/ratio
 // geometry per actual width, font and metric. Real cumulative counters
 // change digits and paired total; periodic missing denominator/numerator,
 // zero losses, and output inactivity cannot change card geometry.
 session.begin(s,{},true);QHash<QString,QPair<int,int>> fixed;int cardChecks=0,unavailable=0;
 for(int tick=0;tick<1200;++tick){currentTick=tick;phase=tick/300;
  if(tick==0){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(300,900);monitor.resize(300,620);}
  if(tick==300){s.fontPointSize=20;dock.setSettings(s);monitor.setSettings(s);dock.resize(260,620);monitor.resize(260,620);}
  if(tick==600){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(730,900);monitor.resize(680,720);}
  if(tick==900){s.fontPointSize=13;dock.setSettings(s);monitor.setSettings(s);dock.resize(300,900);monitor.resize(300,620);}
  auto x=raw(qint64(tick+1)*1000);x.values["bitrate_kbps"]=tick%2?999.:12001.;
  for(int n=0;n<3;++n){if(tick%31==9+n){++unavailable;continue;}x.values[stages[n].totalDelta]=tick%3==0?100.:61.;if(tick%37==7+n){++unavailable;continue;}x.values[stages[n].lostDelta]=tick%7==0?n+1:0.;}
  session.append(x);update(session.recent);const auto *latest=&session.recent.last();CHECK(checkAll(latest,true));
  for(bool po:{false,true}){auto cards=po?monitor.findChildren<QFrame*>("doctorPopoutCard"):dock.findChildren<QFrame*>("doctorMetric");for(auto *c:cards)if(c->isVisible()){
   const auto key=cardKey(c,po);auto *r=ratioFor(c,po);const int rh=r&&r->isVisible()?r->height():0;
   const QString signature=QString::number(phase)+"/"+QString::number(po)+"/"+QString::number(s.fontPointSize)+"/"+QString::number(c->width())+"/"+key;
   if(fixed.contains(signature)&&fixed.value(signature)!=qMakePair(c->height(),rh)){std::cerr<<"Ratio/card height changed at tick "<<tick<<" "<<signature.toStdString()<<" old "<<fixed.value(signature).first<<"/"<<fixed.value(signature).second<<" new "<<c->height()<<"/"<<rh<<"\n";return 2;}fixed[signature]={c->height(),rh};++cardChecks;
  }}
  if(tick%41==0){auto *sc=dock.findChild<QScrollArea*>("doctorMainScroll");sc->verticalScrollBar()->setValue(tick%82?sc->verticalScrollBar()->maximum():0);auto *pc=monitor.findChild<QScrollArea*>("doctorPopoutScroll");pc->verticalScrollBar()->setValue(tick%82?pc->verticalScrollBar()->maximum():0);settle();}
  if(tick==1199)CHECK(save("Ratio_live_end"));
 }
 CHECK(cardChecks==1200*int(chosen.size())*2&&unavailable>0);
 // Expanded graph cards use the exact same ratio stage for their primary;
 // record bitrate and unrelated throughput must not acquire a loss ratio.
 s.compact=false;s.fontPointSize=13;dock.setSettings(s);dock.resize(730,900);settle();int expandedRatios=0;
 for(auto *c:dock.findChildren<QFrame*>("doctorMetric"))if(c->isVisible()){
  auto *mc=dynamic_cast<ui_detail::MetricCard*>(c);CHECK(mc);const auto key=mc->graph()->metricKey();auto *r=ratioFor(c,false);
  if(stage(key)>=0){CHECK(r&&r->isVisible()&&!r->text().isEmpty());++expandedRatios;}else CHECK(!r||!r->isVisible());
 }
 CHECK(expandedRatios>=2);
 std::cout<<"PASS paired frame ratio UI main + selected popout: real Session unpaired 15k observed vs 12k pair, zero/nonzero, reset/current missing/2^53 overflow, unrelated/record excluded, "<<verified<<" ratio labels and "<<cardChecks<<" strict card geometry checks over 1200 live ticks, "<<unavailable<<" missing intervals, Russian grouping/full tooltip; "<<onePixelRoundtrips<<" explained 1–2px genuine font round-trips; DPR "<<dock.devicePixelRatioF()<<"\n";
}

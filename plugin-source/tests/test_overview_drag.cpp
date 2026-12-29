#include "ui.h"
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtGui/QKeyEvent>
#include <cassert>
#include <iostream>
using doctor::ui_detail::OverviewDragTile;
static void pointer(OverviewDragTile& b,QEvent::Type type,QPoint global,Qt::MouseButton trigger,Qt::MouseButtons buttons){
 const auto local=b.mapFromGlobal(global);
 QMouseEvent event(type,QPointF(local),QPointF(global),trigger,buttons,Qt::NoModifier);
 QApplication::sendEvent(&b,&event);
}
static void key(OverviewDragTile& b,Qt::Key k,Qt::KeyboardModifiers m=Qt::NoModifier){QKeyEvent e(QEvent::KeyPress,k,m);QApplication::sendEvent(&b,&e);}
int main(int argc,char**argv){
 QApplication app(argc,argv);QWidget parent;QHBoxLayout row(&parent);
 OverviewDragTile first("A"),second("B");row.addWidget(&first);row.addWidget(&second);
 parent.resize(360,80);parent.show();app.processEvents();
 int clicks=0,drops=0,cancels=0,moves=0,keyboardMoves=0;QPoint last;
 QObject::connect(&first,&QPushButton::clicked,[&]{++clicks;});
 first.onDropped=[&](QPoint p){++drops;last=p;};first.onDragMove=[&](QPoint){++moves;};first.onCancelled=[&]{++cancels;};first.onKeyboardMove=[&](Qt::Key k){assert(k==Qt::Key_Right);++keyboardMoves;};
 const auto a=first.mapToGlobal(first.rect().center()),b=second.mapToGlobal(second.rect().center());
 auto press=[&]{pointer(first,QEvent::MouseButtonPress,a,Qt::LeftButton,Qt::LeftButton);};
 auto release=[&](QPoint p){pointer(first,QEvent::MouseButtonRelease,p,Qt::LeftButton,Qt::NoButton);};
 press();release(a);assert(clicks==1&&drops==0);
 press();pointer(first,QEvent::MouseMove,a+QPoint(1,0),Qt::NoButton,Qt::LeftButton);release(a);assert(clicks==2&&drops==0);
 press();pointer(first,QEvent::MouseMove,b,Qt::NoButton,Qt::LeftButton);release(b);assert(clicks==2&&drops==1&&last==b&&!first.isDown());
 press();release(b);assert(clicks==2&&drops==2); // coalesced move still recognized
 press();pointer(first,QEvent::MouseMove,b,Qt::NoButton,Qt::LeftButton);release(a);assert(clicks==2&&drops==3); // no click on return
 press();pointer(first,QEvent::MouseMove,b,Qt::NoButton,Qt::LeftButton);key(first,Qt::Key_Escape);release(b);assert(clicks==2&&drops==3&&cancels==1&&!first.pointerActive());
 press();pointer(first,QEvent::MouseMove,b,Qt::NoButton,Qt::LeftButton);QEvent ungrab(QEvent::UngrabMouse);QApplication::sendEvent(&first,&ungrab);release(b);assert(clicks==2&&drops==3&&cancels==2&&moves>=3);
 key(first,Qt::Key_Right,Qt::AltModifier);assert(keyboardMoves==1);
 first.click();assert(clicks==3); // keyboard/accessibility activation path unchanged
 doctor::DoctorDock dock;dock.resize(280,860);
 doctor::Settings settings;settings.overviewEnabled=true;settings.controlsCollapsed=true;
 settings.overviewMetrics=doctor::OverviewDefault;settings.overviewOrder=doctor::defaultDisplayOrder();
 dock.setSettings(settings);dock.show();
 for(int i=0;i<8;++i)app.processEvents();
 doctor::Settings changed;int changes=0;dock.onSettingsChanged=[&](doctor::Settings s){changed=s;++changes;};
 auto tile=[&](const char *key)->OverviewDragTile*{
  for(auto *w:dock.findChildren<QPushButton*>("overviewTile"))if(w->property("metricKey").toString()==QString::fromLatin1(key))return dynamic_cast<OverviewDragTile*>(w);
  return nullptr;
 };
 auto settle=[&]{for(int i=0;i<8;++i)app.processEvents();};
 QVector<doctor::Sample> samples;for(int n=0;n<12;++n){doctor::Sample x;x.elapsedMs=n*1000;x.values={{"fps",60.},{"system_cpu_pct",23.1},{"system_gpu_pct",45.2},{"ram_load_pct",53.3},{"disk_active_pct",8.4}};samples.append(x);}
 dock.setRunning(true);dock.updateView(samples,{},11000,10);settle();
 auto *fps=tile("fps"),*cpu=tile("system_cpu_pct");assert(fps&&cpu&&fps->isVisible()&&cpu->isVisible());
 doctor::ui_detail::SparkGraph *fpsGraph=nullptr;for(auto *w:dock.findChildren<QWidget*>())if(auto *g=dynamic_cast<doctor::ui_detail::SparkGraph*>(w);g&&g->accessibleName().contains(QStringLiteral("FPS OBS"))&&g->isVisible()){fpsGraph=g;break;}
 assert(fpsGraph&&fpsGraph->hasValidData()&&fpsGraph->count()==12);
 auto *ghost=dock.findChild<QLabel*>("doctorOverviewDragGhost");assert(ghost&&ghost->isHidden()&&ghost->testAttribute(Qt::WA_TransparentForMouseEvents));
 const auto fpsBefore=fps->mapToGlobal(fps->rect().center()),cpuBefore=cpu->mapToGlobal(cpu->rect().center());
 const auto initialMask=settings.overviewMetrics;
 auto *scroll=dock.findChild<QScrollArea*>("doctorOverviewScroll");assert(scroll);
 const auto initialRows=[&]{QSet<int> rows;for(auto *w:dock.findChildren<QPushButton*>("overviewTile"))if(w->isVisible())rows.insert(w->mapTo(scroll->viewport(),QPoint()).y());return rows.size();}();
 pointer(*fps,QEvent::MouseButtonPress,fpsBefore,Qt::LeftButton,Qt::LeftButton);
 pointer(*fps,QEvent::MouseMove,cpuBefore,Qt::NoButton,Qt::LeftButton);settle();
 assert(changes==0&&ghost->isVisible()&&fps->property("overviewDragSource").toBool()&&cpu->property("overviewDragTarget").toBool());
 assert(scroll->viewport()->rect().contains(QRect(ghost->mapTo(scroll->viewport(),QPoint()),ghost->size())));
 doctor::Sample next=samples.last();next.elapsedMs=12000;next.values["fps"]=57.2;next.values["system_cpu_pct"]=31.8;samples.append(next);dock.updateView(samples,{},12000,10);settle();
 assert(fps->text().contains("57.2")&&cpu->text().contains("31.8")&&fpsGraph->count()==13&&ghost->isVisible()&&changes==0);
 const QString out=qEnvironmentVariable("DOCTOR_OVERVIEW_DRAG_SCREENSHOTS");if(!out.isEmpty())assert(dock.grab().save(out+"/UI-overview-drag-preview.png"));
 pointer(*fps,QEvent::MouseButtonRelease,cpuBefore,Qt::LeftButton,Qt::NoButton);
 for(int i=0;i<8;++i)app.processEvents();
 assert(changes==1&&changed.overviewMetrics==initialMask&&changed.compactMetrics==settings.compactMetrics&&changed.enabledMetrics==settings.enabledMetrics);
 assert(ghost->isHidden()&&!fps->property("overviewDragSource").toBool()&&!cpu->property("overviewDragTarget").toBool()&&fpsGraph->hasValidData()&&fpsGraph->count()==13);
 assert(doctor::settingsFromJson(doctor::settingsJson(changed)).overviewOrder==changed.overviewOrder);
 if(!out.isEmpty())assert(dock.grab().save(out+"/UI-overview-reordered.png"));
 QSet<int> rows;for(auto *w:dock.findChildren<QPushButton*>("overviewTile"))if(w->isVisible()){const auto top=w->mapTo(scroll->viewport(),QPoint());rows.insert(top.y());assert(scroll->viewport()->rect().contains(QRect(top,w->size())));}
 assert(rows.size()==initialRows);
 auto actual=doctor::orderedSelectedIndices(changed.overviewMetrics,changed.overviewOrder);
 assert(actual[0]==10&&actual[1]==0);
 // Unselected stable indices remain in exactly the same profile slots.
 for(qsizetype i=0;i<settings.overviewOrder.size();++i)
  if(!(initialMask&doctor::favoriteBit(size_t(settings.overviewOrder[i]))))assert(changed.overviewOrder[i]==settings.overviewOrder[i]);
 assert(cpu->mapToGlobal(cpu->rect().center()).x()==fpsBefore.x());
 // A tiny inter-tile gap resolves to the nearest visible card, not a
 // spurious click or a reorder of an invisible card.
 auto fromNow=fps->mapToGlobal(fps->rect().center());auto gap=cpu->mapToGlobal(QPoint(cpu->width(),cpu->height()/2));
 pointer(*fps,QEvent::MouseButtonPress,fromNow,Qt::LeftButton,Qt::LeftButton);pointer(*fps,QEvent::MouseMove,gap,Qt::NoButton,Qt::LeftButton);
 assert(cpu->property("overviewDragTarget").toBool());pointer(*fps,QEvent::MouseButtonRelease,gap,Qt::LeftButton,Qt::NoButton);settle();
 assert(changes==2&&doctor::orderedSelectedIndices(changed.overviewMetrics,changed.overviewOrder)[0]==0&&fpsGraph->count()==13);
 auto begin=[&]{pointer(*fps,QEvent::MouseButtonPress,fps->mapToGlobal(fps->rect().center()),Qt::LeftButton,Qt::LeftButton);};
 auto onCpu=[&]{return cpu->mapToGlobal(cpu->rect().center());};
 begin();pointer(*fps,QEvent::MouseMove,onCpu(),Qt::NoButton,Qt::LeftButton);key(*fps,Qt::Key_Escape);pointer(*fps,QEvent::MouseButtonRelease,onCpu(),Qt::LeftButton,Qt::NoButton);settle();
 assert(changes==2&&ghost->isHidden()&&!cpu->property("overviewDragTarget").toBool());
 const auto outside=dock.mapToGlobal(QPoint(dock.width()/2,dock.height()-5));begin();pointer(*fps,QEvent::MouseMove,onCpu(),Qt::NoButton,Qt::LeftButton);pointer(*fps,QEvent::MouseMove,outside,Qt::NoButton,Qt::LeftButton);assert(ghost->isHidden()&&!cpu->property("overviewDragTarget").toBool());pointer(*fps,QEvent::MouseButtonRelease,outside,Qt::LeftButton,Qt::NoButton);settle();assert(changes==2);
 key(*fps,Qt::Key_Right,Qt::AltModifier);settle();assert(changes==3&&doctor::orderedSelectedIndices(changed.overviewMetrics,changed.overviewOrder)[1]==0&&fpsGraph->count()==13);
 dock.setRunning(false);
 // Reordered whole-row paging matrix: no hidden/duplicate/clipped tile,
 // visual row-major page traversal follows the full persisted permutation.
 auto *pager=dock.findChild<QToolButton*>("doctorOverviewPager");assert(pager);
 auto visibleOrder=[&]{QVector<QPair<QPoint,int>> pairs;for(size_t n=0;n<doctor::favoriteSpecs.size();++n){auto *w=tile(doctor::favoriteSpecs[n].key);if(w&&w->isVisible())pairs.append({w->mapTo(scroll->viewport(),QPoint()),int(n)});}std::sort(pairs.begin(),pairs.end(),[](auto l,auto r){return l.first.y()!=r.first.y()?l.first.y()<r.first.y():l.first.x()<r.first.x();});QVector<int> result;for(auto pair:pairs)result.append(pair.second);return result;};
 doctor::Settings all;all.overviewEnabled=true;all.controlsCollapsed=true;all.overviewMetrics=doctor::FavoriteAll;all.fontPointSize=13;
 dock.setSettings(settings);dock.setSettings(all);dock.resize(280,640);settle();assert(pager->isVisible());pager->click();settle();
 const auto pageText=pager->text();auto visible=visibleOrder();assert(visible.size()>=2);
 auto *src=tile(doctor::favoriteSpecs[size_t(visible.first())].key),*dst=tile(doctor::favoriteSpecs[size_t(visible.last())].key);
 const int before=changes;pointer(*src,QEvent::MouseButtonPress,src->mapToGlobal(src->rect().center()),Qt::LeftButton,Qt::LeftButton);pointer(*src,QEvent::MouseMove,dst->mapToGlobal(dst->rect().center()),Qt::NoButton,Qt::LeftButton);assert(dst->property("overviewDragTarget").toBool());pointer(*src,QEvent::MouseButtonRelease,dst->mapToGlobal(dst->rect().center()),Qt::LeftButton,Qt::NoButton);settle();
 assert(changes==before+1&&pager->text()==pageText&&visibleOrder().last()==visible.first());
 // Keyboard traversal advances into the next whole-row page and keeps the
 // moved tile visible, unlike a mouse drop outside the current page.
 auto current=visibleOrder();auto ordered=doctor::orderedSelectedIndices(changed.overviewMetrics,changed.overviewOrder);assert(ordered.indexOf(current.last())+1<ordered.size());auto *lastTile=tile(doctor::favoriteSpecs[size_t(current.last())].key);
 key(*lastTile,Qt::Key_Right,Qt::AltModifier);settle();assert(changes==before+2&&lastTile->isVisible()&&pager->text()!=pageText);
 // One-column physical row movement, including high font size.
 all.fontPointSize=20;dock.setSettings(settings);dock.setSettings(all);dock.resize(260,1100);settle();visible=visibleOrder();assert(visible.size()>=2);src=tile(doctor::favoriteSpecs[size_t(visible[0])].key);dst=tile(doctor::favoriteSpecs[size_t(visible[1])].key);assert(src->mapToGlobal(QPoint()).x()==dst->mapToGlobal(QPoint()).x());
 const int oneBefore=changes;pointer(*src,QEvent::MouseButtonPress,src->mapToGlobal(src->rect().center()),Qt::LeftButton,Qt::LeftButton);pointer(*src,QEvent::MouseMove,dst->mapToGlobal(dst->rect().center()),Qt::NoButton,Qt::LeftButton);pointer(*src,QEvent::MouseButtonRelease,dst->mapToGlobal(dst->rect().center()),Qt::LeftButton,Qt::NoButton);settle();assert(changes==oneBefore+1&&visibleOrder()[1]==visible[0]);
 for(int width:{260,300,400})for(int height:{500,850})for(int pt:{13,20}){
  doctor::Settings all;all.overviewEnabled=true;all.controlsCollapsed=true;all.overviewMetrics=doctor::FavoriteAll;all.fontPointSize=pt;
  all.overviewOrder=doctor::defaultDisplayOrder();std::reverse(all.overviewOrder.begin(),all.overviewOrder.end());
  dock.setSettings(settings);dock.setSettings(all);dock.resize(width,height);
  for(int i=0;i<8;++i)app.processEvents();
  QVector<int> collected;
  for(size_t page=0;page<doctor::favoriteSpecs.size();++page){
   QVector<QPair<QPoint,int>> visible;
   for(size_t n=0;n<doctor::favoriteSpecs.size();++n){
    auto *w=tile(doctor::favoriteSpecs[n].key);
    if(w&&w->isVisible()){
     const auto top=w->mapTo(scroll->viewport(),QPoint());
     assert(scroll->viewport()->rect().contains(QRect(top,w->size())));
     visible.append({top,int(n)});
    }
   }
   assert(!visible.isEmpty());
   std::sort(visible.begin(),visible.end(),[](auto l,auto r){return l.first.y()!=r.first.y()?l.first.y()<r.first.y():l.first.x()<r.first.x();});
   for(auto item:visible){assert(!collected.contains(item.second));collected.append(item.second);}
   if(collected.size()==all.overviewOrder.size())break;
   assert(pager->isVisible());pager->click();for(int i=0;i<8;++i)app.processEvents();
  }
  assert(collected==all.overviewOrder);
 }


 std::cout<<"PASS native Qt main overview: drag ghost and source/destination outlines during live data update, click/threshold/coalesced motion, gap-aware drop, Escape and grab-loss/outside cancellation, Alt arrows incl cross-page, 1/2-column moves, no graph or collection reset, exactly one persistence callback, hidden slots, reordered whole-row paging 12 cases. No OBS.\n";
}

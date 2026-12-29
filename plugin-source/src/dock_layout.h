#pragma once

#include <QDockWidget>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSaveFile>
#include <QDataStream>
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace doctor {
// Own-dock fallback only. OBS/QMainWindow is the authoritative layout owner.
// Qt state is opaque: a matching current Qt header plus a serialized QString
// ID is a conservative presence test, not a parser. Unknown nonempty formats
// are left alone. No main window restoreState, other-dock or OBS config writes.
class DockLayoutTracker final : public QObject {
 QPointer<QMainWindow> window_;
 QPointer<QDockWidget> docks_[2];
 bool pendingShow_[2]={false,false};
 int pendingDockArea_[2]={0,0};
 QTimer timer_;
 QString path_;
 QJsonObject previouslySaved_, initialSnapshot_;
 bool running_=false;
 static constexpr auto schema="1";
 static bool areaValid(int n){return n==Qt::LeftDockWidgetArea||n==Qt::RightDockWidgetArea||n==Qt::TopDockWidgetArea||n==Qt::BottomDockWidgetArea;}
 static bool reasonable(const QRect &r){return r.width()>0&&r.width()<=100000&&r.height()>0&&r.height()<=100000&&r.x()>=-100000&&r.x()<=100000&&r.y()>=-100000&&r.y()<=100000;}
 static QRect decodeRect(const QJsonObject &o){
  const auto x=o.value("x"),y=o.value("y"),w=o.value("w"),h=o.value("h");
  if(!x.isDouble()||!y.isDouble()||!w.isDouble()||!h.isDouble())return {};
  return {x.toInt(100001),y.toInt(100001),w.toInt(-1),h.toInt(-1)};
 }
 static QRect fit(const QRect &requested, QDockWidget *dock){
  auto screens=QGuiApplication::screens();
  if(screens.isEmpty())return {};
  QRect safe=requested;
  // The geometry below is client geometry. A comfortably accessible top
  // strip is sufficient; do not constrain valid multimonitor windows.
  const QRect title(requested.topLeft(),QSize(requested.width(),std::min(40,requested.height())));
  QScreen *anchor=QGuiApplication::primaryScreen();qint64 biggest=0;
  if(reasonable(requested))for(auto *s:screens){
   const auto avail=s->availableGeometry();const auto overlap=title.intersected(avail);
   if(overlap.width()>=std::min(80,requested.width())&&overlap.height()>=std::min(24,title.height()))return safe;
   const auto inter=requested.intersected(avail);const qint64 area=qint64(inter.width())*inter.height();
   if(area>biggest){biggest=area;anchor=s;}
  }
  if(!anchor)anchor=screens.first();
  const QRect avail=anchor->availableGeometry();
  if(avail.width()<=0||avail.height()<=0)return {};
  const QSize hinted=dock->sizeHint().expandedTo(QSize(300,200));
  const int width=std::clamp(reasonable(safe)?safe.width():hinted.width(),1,avail.width());
  const int height=std::clamp(reasonable(safe)?safe.height():hinted.height(),1,avail.height());
  return QRect(QPoint(avail.x()+(avail.width()-width)/2,avail.y()+(avail.height()-height)/2),QSize(width,height));
 }
 static QString stateStamp(const QByteArray &state){return QString::fromLatin1(QCryptographicHash::hash(state,QCryptographicHash::Sha256).toHex());}
 static bool nativeOwns(QMainWindow *window,const QByteArray &state,const QString &name){
  if(state.isEmpty())return false;
  const auto current=window->saveState();
  // Qt serializes object names with QDataStream. Unknown / corrupt headers
  // may have been reset by OBS; conservatively do not change native layout.
  if(state.size()<8||current.size()<8||state.left(8)!=current.left(8))return true;
  QByteArray encoded;QDataStream stream(&encoded,QIODevice::WriteOnly);stream<<name;
  return state.contains(encoded);
 }
 QJsonObject load() const {
  QFile f(path_);if(!f.open(QIODevice::ReadOnly)||f.size()>65536)return {};
  QJsonParseError err{};const auto doc=QJsonDocument::fromJson(f.readAll(),&err);
  if(err.error!=QJsonParseError::NoError||!doc.isObject())return {};
  auto o=doc.object();if(o.value("schema").toString()!=QLatin1String(schema)||!o.value("docks").isObject())return {};
  return o;
 }
 void correctFloating(QDockWidget *dock,const QRect &desired){
  if(!dock||!dock->isFloating())return;
  const auto adjusted=fit(desired,dock);
  if(adjusted.isValid()&&adjusted!=dock->geometry())dock->setGeometry(adjusted);
 }
 void restore(int index,QDockWidget *dock,const QJsonObject &saved,const QByteArray &state,bool matchingNative){
  if(!dock)return;
  const bool owns=nativeOwns(window_,state,dock->objectName());
  if(!owns&&saved.value("floating").isBool()&&saved.value("visible").isBool()){
   const bool floating=saved.value("floating").toBool();
   const bool visible=saved.value("visible").toBool();
   const int area=saved.value("area").toInt();
   if(!floating&&areaValid(area)&&dock->allowedAreas().testFlag(Qt::DockWidgetArea(area))){
    if(window_->dockWidgetArea(dock)!=Qt::DockWidgetArea(area))window_->addDockWidget(Qt::DockWidgetArea(area),dock);
    dock->setFloating(false);
   }else if(floating){
    dock->setFloating(true);
    // Restore only normal / maximized floating windows, never fullscreen or
    // minimized startup state. Set normal geometry before maximizing.
    dock->setWindowState(Qt::WindowNoState);
    correctFloating(dock,decodeRect(saved.value("geometry").toObject()));
    if(saved.value("maximized").toBool())dock->setWindowState(Qt::WindowMaximized);
   }
   // Native may be starting hidden in tray. Don't force a floating dock into
   // visibility independently of its hidden parent; normal native restore
   // and the menu remain available. Record no false visibility preference.
   if(window_->isVisible()||!visible||!dock->isFloating())dock->setVisible(visible);
   else pendingShow_[index]=true;
  }
  // Qt 6 native saveState preserves floating geometry but loses the maximized
  // window flag. Repair only if the previous complete native-state digest
  // matches exactly, and the same dock is still floating. Never use an old
  // maximized preference to override a changed native layout.
  if(owns&&matchingNative&&saved.value("floating").toBool()&&saved.value("maximized").toBool()&&dock->isFloating()&&!dock->isMaximized()&&!dock->isFullScreen()&&!dock->isMinimized()){
   correctFloating(dock,decodeRect(saved.value("geometry").toObject()));
   dock->setWindowState(Qt::WindowMaximized);
  }
  // OBS 33/Qt on Windows may restore an explicitly hidden dock as floating
  // although its native state and our matching backup say docked. Wait for
  // the actual first show (OBS menu blocks dock signals). Keep the old
  // docked placement while it remains hidden, including a restart without
  // ever opening it. A changed native digest is never overridden.
  const int savedArea=saved.value("area").toInt();
  if(owns&&matchingNative&&saved.value("floating").isBool()&&!saved.value("floating").toBool()&&saved.value("visible").isBool()&&!saved.value("visible").toBool()&&areaValid(savedArea)&&dock->allowedAreas().testFlag(Qt::DockWidgetArea(savedArea))&&dock->isHidden()&&(dock->isFloating()||window_->dockWidgetArea(dock)==Qt::NoDockWidgetArea))pendingDockArea_[index]=savedArea;
  // Native floating geometry is authoritative unless no accessible top strip
  // remains on any currently available display (e.g. monitor disconnected).
  if(dock->isFloating()&&!dock->isMaximized()&&!dock->isFullScreen()&&!dock->isMinimized())correctFloating(dock,dock->geometry());
 }
 QJsonObject capture() const {
  QJsonObject entries;
  for(int i=0;i<2;++i)if(auto *dock=docks_[i].data()){
   if(pendingDockArea_[i]&&dock->isHidden()){
    entries.insert(dock->objectName(),QJsonObject{{"visible",false},{"floating",false},{"area",pendingDockArea_[i]}});
    continue;
   }
   const QRect normal=dock->normalGeometry();
   const QRect rect=dock->isFloating()&&(dock->isMaximized()||dock->isFullScreen()||dock->isMinimized())&&reasonable(normal)?normal:dock->geometry();
   QJsonObject item{{"visible",pendingShow_[i]||!dock->isHidden()},{"floating",dock->isFloating()},{"area",int(window_->dockWidgetArea(dock))}};
   if(dock->isFloating()){
    item.insert("maximized",dock->isMaximized());
    if(reasonable(rect))item.insert("geometry",QJsonObject{{"x",rect.x()},{"y",rect.y()},{"w",rect.width()},{"h",rect.height()}});
   }
   entries.insert(dock->objectName(),item);
  }
  return {{"schema",QLatin1String(schema)},{"docks",entries},{"native_stamp",stateStamp(window_->saveState())}};
 }
 bool saveObject(const QJsonObject &value){
  if(!QDir().mkpath(QFileInfo(path_).absolutePath()))return false;
  QSaveFile file(path_);file.setDirectWriteFallback(false);
  const auto bytes=QJsonDocument(value).toJson(QJsonDocument::Compact);
  return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size()&&file.commit();
 }
 void retireFavoritesBackup(){
  // 1.4.1 no longer creates the separate favorites dock. Remove only its
  // exact entry in this module-owned backup; keep main geometry/native hash
  // and all other state, and never write OBS BasicWindow/DockState.
  auto entries=previouslySaved_.value("docks").toObject();
  if(!entries.contains("obs-stability-doctor-favorites"))return;
  entries.remove("obs-stability-doctor-favorites");
  auto updated=previouslySaved_;updated.insert("docks",entries);
  if(saveObject(updated))previouslySaved_=updated;
 }
 void flush(bool final=false,const QByteArray &nativeSavedState={}){
  if(!running_||!window_||path_.isEmpty())return;
  auto value=capture();
  if(final&&!nativeSavedState.isEmpty())value.insert("native_stamp",stateStamp(nativeSavedState));
  // Initial restore / hidden tray startup is not a user layout change.
  // A normal close may establish the current native backup even without an
  // intervening move. A window never shown preserves its existing backup.
  if(value==previouslySaved_||(value==initialSnapshot_&&(!final||!window_->isVisible())))return;
  if(saveObject(value)){previouslySaved_=value;initialSnapshot_=value;}
 }
 void repairFirstShow(int index){
  if(!running_||!window_||!docks_[index]||!pendingDockArea_[index])return;
  auto *dock=docks_[index].data();
  const auto desired=Qt::DockWidgetArea(pendingDockArea_[index]);
  pendingDockArea_[index]=0; // one shot, clear before any Qt reentrant events
  if(dock->isHidden()||!dock->allowedAreas().testFlag(desired))return;
  if(dock->isFloating()||window_->dockWidgetArea(dock)==Qt::NoDockWidgetArea){
   // First try Qt's own remembered dock slot, which can retain native
   // tab/split placement. Reinsert only this dock when no correct slot
   // survived. restoreDockWidget is for late-added widgets, not an already
   // registered managed dock; do not invoke it on a live managed slot.
   if(dock->isFloating())dock->setFloating(false);
   if(dock->isFloating()||window_->dockWidgetArea(dock)!=desired){window_->addDockWidget(desired,dock);dock->setFloating(false);}
   dock->show();
  }
  timer_.start();
 }
 protected:
 bool eventFilter(QObject *watched,QEvent *event)override{
  if(watched==window_){
   if(running_&&event->type()==QEvent::Show){
    QTimer::singleShot(0,this,[this]{if(!running_||!window_||!window_->isVisible())return;for(int i=0;i<2;++i)if(pendingShow_[i]&&docks_[i]){pendingShow_[i]=false;docks_[i]->show();}});
   }
   return false;
  }
  if(running_&&event->type()==QEvent::Show){
   for(int i=0;i<2;++i)if(watched==docks_[i]&&pendingDockArea_[i])QTimer::singleShot(0,this,[this,i]{repairFirstShow(i);});
  }
  if(running_)switch(event->type()){
   case QEvent::Show:case QEvent::Hide:case QEvent::Close:case QEvent::Move:case QEvent::Resize:case QEvent::WindowStateChange:timer_.start();break;
   default:break;
  }
  return false;
 }
 public:
 explicit DockLayoutTracker(QObject *parent=nullptr):QObject(parent){timer_.setSingleShot(true);timer_.setInterval(350);QObject::connect(&timer_,&QTimer::timeout,this,[this]{flush();});}
 ~DockLayoutTracker()override{stop();}
 void start(QMainWindow *window,QDockWidget *main,QDockWidget *favorites,const QString &path,const QByteArray &nativeState){
  if(running_||!window||!main)return;
  window_=window;docks_[0]=main;docks_[1]=favorites;path_=path;
  previouslySaved_=load();if(!favorites)retireFavoritesBackup();const auto entries=previouslySaved_.value("docks").toObject();
  const bool matchingNative=!nativeState.isEmpty()&&previouslySaved_.value("native_stamp").toString()==stateStamp(nativeState);
  for(int i=0;i<2;++i)if(auto *dock=docks_[i].data()){
   pendingShow_[i]=false;pendingDockArea_[i]=0;
   restore(i,dock,entries.value(dock->objectName()).toObject(),nativeState,matchingNative);
   dock->installEventFilter(this);
   QObject::connect(dock,&QDockWidget::topLevelChanged,this,[this,i](bool){if(running_){if(pendingDockArea_[i]&&docks_[i]&&!docks_[i]->isFloating()&&window_->dockWidgetArea(docks_[i])!=Qt::NoDockWidgetArea)pendingDockArea_[i]=0;timer_.start();}});
   QObject::connect(dock,&QDockWidget::dockLocationChanged,this,[this,i](Qt::DockWidgetArea area){if(running_){if(pendingDockArea_[i]&&area!=Qt::NoDockWidgetArea&&area!=Qt::DockWidgetArea(pendingDockArea_[i]))pendingDockArea_[i]=0;timer_.start();}});
  }
  initialSnapshot_=capture();window_->installEventFilter(this);running_=true;
 }
 void stop(const QByteArray &nativeSavedState={}){
  if(!running_)return;
  timer_.stop();flush(true,nativeSavedState);running_=false;
  if(window_)window_->removeEventFilter(this);
  for(auto &guard:docks_)if(auto *dock=guard.data()){
   dock->removeEventFilter(this);QObject::disconnect(dock,nullptr,this,nullptr);guard=nullptr;
  }
  window_=nullptr;
 }
};
}

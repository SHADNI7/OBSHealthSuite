#pragma once
#include <QDockWidget>
#include <QPointer>
#include <QTimer>
#include <QEvent>
#include <functional>
namespace doctor {
// This object is bound to the single *owned* native main QDockWidget. Never
// mutate OBS's QMainWindow or a docked child window's flags. Docking disables
// the button but leaves the saved preference intact for the next float.
class FloatingPin final:public QObject {
 QPointer<QDockWidget> dock_;bool preferred_=false,applying_=false,queued_=false;
 void notify(){if(onAvailability)onAvailability(dock_&&dock_->isFloating());}
 void queue(){if(queued_)return;queued_=true;QTimer::singleShot(0,this,[this]{queued_=false;apply();notify();});}
 void apply(){
  auto *d=dock_.data();if(!d||!d->isFloating()||applying_)return;
  if(d->windowFlags().testFlag(Qt::WindowStaysOnTopHint)==preferred_)return;
  // Recreating Qt tool-window flags while minimized restores it on Windows.
  // Keep the saved request and apply it on the next restore, without exposing the window.
  if(d->isMinimized())return;
  const bool explicitlyHidden=d->isHidden(),visible=d->isVisible();
  // If parent/tray hides a logically visible floating widget, defer until
  // the actual Show event. Never expose a hidden dock or steal focus.
  if(!explicitlyHidden&&!visible)return;
  applying_=true;
  const auto state=d->windowState();const QRect geometry=d->geometry(),normal=d->normalGeometry();
  const bool nonNormal=state.testFlag(Qt::WindowMaximized)||state.testFlag(Qt::WindowMinimized)||state.testFlag(Qt::WindowFullScreen);
  const bool noActivate=d->testAttribute(Qt::WA_ShowWithoutActivating);d->setAttribute(Qt::WA_ShowWithoutActivating,true);
  d->setWindowFlag(Qt::WindowStaysOnTopHint,preferred_);
  if(d->isFloating()){
   if(nonNormal){d->setWindowState(Qt::WindowNoState);if(normal.isValid())d->setGeometry(normal);d->setWindowState(state);}
   else if(geometry.isValid())d->setGeometry(geometry);
   if(visible&&!explicitlyHidden){if(state.testFlag(Qt::WindowMinimized))d->showMinimized();else if(state.testFlag(Qt::WindowFullScreen))d->showFullScreen();else if(state.testFlag(Qt::WindowMaximized))d->showMaximized();else d->show();}
   else d->hide();
  }
  d->setAttribute(Qt::WA_ShowWithoutActivating,noActivate);applying_=false;
 }
 protected:
 bool eventFilter(QObject *watched,QEvent *event)override{
  if(watched==dock_&&!applying_&&(event->type()==QEvent::Show||event->type()==QEvent::WindowStateChange))queue();
  return false;
 }
 public:
 std::function<void(bool)> onAvailability;
 ~FloatingPin()override{detach();}
 void attach(QDockWidget *dock){
  if(dock_==dock){apply();notify();return;}detach();dock_=dock;
  if(dock_){dock_->installEventFilter(this);QObject::connect(dock_,&QDockWidget::topLevelChanged,this,[this](bool){if(!applying_){notify();queue();}});}
  apply();notify();
 }
 void detach(){if(dock_){dock_->removeEventFilter(this);QObject::disconnect(dock_,nullptr,this,nullptr);dock_=nullptr;}}
 void setPreference(bool pin){preferred_=pin;apply();notify();}
};
}

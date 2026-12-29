#pragma once
#include <QtWidgets/QWidget>
#include <QtWidgets/QApplication>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QFocusEvent>
#include <QtGui/QPainter>
#include <QtCore/QPointer>
#include <functional>
namespace doctor::ui_detail {
// The header itself is the drag surface. No arrow, button, extra layout cell,
// or overlay covers the graph. The title/value labels forward ordinary mouse
// events and use the same cursor as the header; the graph is independent.
class CardDragHandle final:public QWidget{
 bool armed_=false,dragging_=false,suppressRelease_=false,ownsGrab_=false,keyboardFocus_=false;
 QPoint origin_;QPointer<QWidget> title_,value_;
 void cursorShape(Qt::CursorShape shape){setCursor(shape);if(title_)title_->setCursor(shape);if(value_)value_->setCursor(shape);}
 void resetGesture(bool cancel){
  const bool active=dragging_,releaseGrab=ownsGrab_;armed_=dragging_=ownsGrab_=false;
  if(cancel)suppressRelease_=true;cursorShape(Qt::OpenHandCursor);
  if(releaseGrab&&QWidget::mouseGrabber()==this)releaseMouse();
  if(active&&cancel&&onCancelled)onCancelled();
 }
public:
 std::function<void(QPoint)> onDragMove,onDropped;
 std::function<void()> onCancelled;
 std::function<void(int)> onKeyboardMove;
 explicit CardDragHandle(QWidget *parent=nullptr):QWidget(parent){
  setObjectName("doctorCardDragHeader");setCursor(Qt::OpenHandCursor);setFocusPolicy(Qt::StrongFocus);setMouseTracking(true);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
 }
 void registerSurfaces(QWidget *title,QWidget *value){title_=title;value_=value;for(auto *surface:{title,value})if(surface){surface->setCursor(Qt::OpenHandCursor);surface->setMouseTracking(true);}}
 bool forwardPointer(QMouseEvent *e){
  if(e->type()==QEvent::MouseButtonPress){if(e->button()!=Qt::LeftButton||!isEnabled())return false;mousePressEvent(e);return true;}
  if(e->type()==QEvent::MouseMove){if(!armed_)return false;mouseMoveEvent(e);return true;}
  if(e->type()==QEvent::MouseButtonRelease){if(e->button()!=Qt::LeftButton||(!armed_&&!suppressRelease_))return false;mouseReleaseEvent(e);return true;}
  return false;
 }
 void cancelDrag(){if(armed_)resetGesture(true);}
protected:
 void paintEvent(QPaintEvent *e)override{QWidget::paintEvent(e);if(!keyboardFocus_||!hasFocus())return;QPainter p(this);p.setPen(QPen(palette().color(QPalette::WindowText),1.,Qt::DotLine));p.setBrush(Qt::NoBrush);p.drawRoundedRect(QRectF(rect()).adjusted(1.5,1.5,-1.5,-1.5),3.,3.);}
 void focusInEvent(QFocusEvent *e)override{keyboardFocus_=e->reason()==Qt::TabFocusReason||e->reason()==Qt::BacktabFocusReason;QWidget::focusInEvent(e);update();}
 void focusOutEvent(QFocusEvent *e)override{keyboardFocus_=false;QWidget::focusOutEvent(e);update();}
 void mousePressEvent(QMouseEvent *e)override{
  if(e->button()!=Qt::LeftButton||!isEnabled()){QWidget::mousePressEvent(e);return;}
  suppressRelease_=false;origin_=e->globalPosition().toPoint();armed_=true;dragging_=false;setFocus(Qt::MouseFocusReason);keyboardFocus_=false;update();e->accept();
  // Labels may have the implicit grab. Transfer it to this header on real
  // desktops so dragging across other cards/scroll viewport stays coherent.
  const auto platform=QApplication::platformName();if(isVisible()&&platform!="offscreen"&&platform!="minimal"&&QWidget::mouseGrabber()!=this){grabMouse();ownsGrab_=QWidget::mouseGrabber()==this;}
 }
 void mouseMoveEvent(QMouseEvent *e)override{
  if(!armed_){QWidget::mouseMoveEvent(e);return;}
  if(!(e->buttons()&Qt::LeftButton)){resetGesture(true);e->accept();return;}
  const auto p=e->globalPosition().toPoint();
  if(!dragging_&&(p-origin_).manhattanLength()>=QApplication::startDragDistance()){dragging_=true;cursorShape(Qt::ClosedHandCursor);}
  if(dragging_&&onDragMove)onDragMove(p);e->accept();
 }
 void mouseReleaseEvent(QMouseEvent *e)override{
  if(e->button()==Qt::LeftButton&&suppressRelease_){suppressRelease_=false;e->accept();return;}
  if(!armed_||e->button()!=Qt::LeftButton){QWidget::mouseReleaseEvent(e);return;}
  const auto p=e->globalPosition().toPoint();const bool drag=dragging_||(p-origin_).manhattanLength()>=QApplication::startDragDistance();
  resetGesture(false);e->accept();if(drag&&onDropped)onDropped(p);
 }
 void keyPressEvent(QKeyEvent *e)override{
  if(e->key()==Qt::Key_Escape&&armed_){resetGesture(true);e->accept();return;}
  if((e->modifiers()&Qt::AltModifier)&&(e->key()==Qt::Key_Up||e->key()==Qt::Key_Down)){
   if(!armed_&&onKeyboardMove)onKeyboardMove(e->key()==Qt::Key_Up?-1:1);e->accept();return;
  }
  QWidget::keyPressEvent(e);
 }
 bool event(QEvent *e)override{
  if(armed_&&(e->type()==QEvent::UngrabMouse||e->type()==QEvent::Hide||e->type()==QEvent::WindowDeactivate||e->type()==QEvent::FocusOut||(e->type()==QEvent::EnabledChange&&!isEnabled())))resetGesture(true);
  return QWidget::event(e);
 }
};
} // namespace doctor::ui_detail

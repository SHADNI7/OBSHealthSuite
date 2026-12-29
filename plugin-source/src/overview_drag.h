#pragma once
#include <QtWidgets/QPushButton>
#include <QtWidgets/QApplication>
#include <QtGui/QMouseEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtCore/QPoint>
#include <functional>

namespace doctor::ui_detail {
// Full-tile drag gesture, distinct from an ordinary click. The active source
// captures the pointer where necessary; feedback is painted over (not laid
// out into) the tile, so an ongoing measurement never loses its widgets.
class OverviewDragTile final:public QPushButton{
 bool armed_=false,dragging_=false,suppressRelease_=false,ownsGrab_=false;
 bool dragSource_=false,dragTarget_=false;QColor feedbackColor_;
 QPoint origin_;
 void resetPointer(bool cancelled){
  const bool active=dragging_,releaseGrab=ownsGrab_;
  armed_=dragging_=ownsGrab_=false;
  if(cancelled)suppressRelease_=true;
  setDown(false);setCursor(Qt::OpenHandCursor);
  if(releaseGrab&&QWidget::mouseGrabber()==this)releaseMouse();
  if(active&&cancelled&&onCancelled)onCancelled();
 }
 void beginDrag(){
  dragging_=true;setDown(false);setCursor(Qt::ClosedHandCursor);
  // Qt normally grants an implicit mouse grab on button-down. Acquire one
  // explicitly if missing (e.g. a native host forwards pointer events).
  // Offscreen/minimal test backends have no desktop mouse to capture.
  if(!QWidget::mouseGrabber()&&QApplication::platformName()!=QStringLiteral("offscreen")&&QApplication::platformName()!=QStringLiteral("minimal")){
   grabMouse();ownsGrab_=QWidget::mouseGrabber()==this;
  }
 }
public:
 std::function<void(QPoint)> onDragMove,onDropped;
 std::function<void()> onCancelled;
 std::function<void(Qt::Key)> onKeyboardMove;
 explicit OverviewDragTile(const QString &label,QWidget *parent=nullptr):QPushButton(label,parent){setCursor(Qt::OpenHandCursor);}
 void setDragFeedback(bool source,bool target){
  if(dragSource_==source&&dragTarget_==target)return;
  dragSource_=source;dragTarget_=target;
  setProperty("overviewDragSource",source);setProperty("overviewDragTarget",target);update();
 }
 void setFeedbackColor(QColor color){if(feedbackColor_!=color){feedbackColor_=color;if(dragSource_||dragTarget_)update();}}
 bool pointerActive()const{return armed_;}
 void cancelDrag(){if(armed_)resetPointer(true);}
protected:
 void paintEvent(QPaintEvent *e)override{
  QPushButton::paintEvent(e);
  if(!dragSource_&&!dragTarget_)return;
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing,true);
  QColor color=feedbackColor_.isValid()?feedbackColor_:palette().color(QPalette::Highlight);if(!color.isValid())color=QColor("#65E2C8");
  QPen pen(color,2.,dragTarget_?Qt::SolidLine:Qt::DashLine,Qt::RoundCap,Qt::RoundJoin);p.setPen(pen);p.setBrush(Qt::NoBrush);
  p.drawRoundedRect(QRectF(rect()).adjusted(2.5,2.5,-2.5,-2.5),4.,4.);
 }
 void mousePressEvent(QMouseEvent *e)override{
  if(e->button()!=Qt::LeftButton||!isEnabled()){QPushButton::mousePressEvent(e);return;}
  suppressRelease_=false;origin_=e->globalPosition().toPoint();armed_=true;dragging_=false;
  setFocus(Qt::MouseFocusReason);setDown(true);e->accept();
 }
 void mouseMoveEvent(QMouseEvent *e)override{
  if(!armed_){QPushButton::mouseMoveEvent(e);return;}
  if(!(e->buttons()&Qt::LeftButton)){resetPointer(true);e->accept();return;}
  const QPoint p=e->globalPosition().toPoint();
  if(!dragging_&&(p-origin_).manhattanLength()>=QApplication::startDragDistance())beginDrag();
  if(dragging_){if(onDragMove)onDragMove(p);}
  else setDown(rect().contains(e->position().toPoint()));
  e->accept();
 }
 void mouseReleaseEvent(QMouseEvent *e)override{
  if(e->button()==Qt::LeftButton&&suppressRelease_){suppressRelease_=false;e->accept();return;}
  if(e->button()!=Qt::LeftButton||!armed_){QPushButton::mouseReleaseEvent(e);return;}
  const QPoint end=e->globalPosition().toPoint();
  // Coalesced OS motion may omit a move event completely.
  const bool drag=dragging_||(end-origin_).manhattanLength()>=QApplication::startDragDistance();
  const bool activate=!drag&&rect().contains(e->position().toPoint());
  resetPointer(false);e->accept();
  if(drag){if(onDropped)onDropped(end);}
  else if(activate)click();
 }
 void keyPressEvent(QKeyEvent *e)override{
  if(e->key()==Qt::Key_Escape&&armed_){resetPointer(true);e->accept();return;}
  if(e->modifiers()&Qt::AltModifier){
   const auto key=Qt::Key(e->key());
   if(key==Qt::Key_Left||key==Qt::Key_Right||key==Qt::Key_Up||key==Qt::Key_Down){
    if(!armed_&&onKeyboardMove)onKeyboardMove(key);e->accept();return;
   }
  }
  QPushButton::keyPressEvent(e);
 }
 bool event(QEvent *e)override{
  if(armed_&&(e->type()==QEvent::UngrabMouse||e->type()==QEvent::Hide||e->type()==QEvent::WindowDeactivate||e->type()==QEvent::FocusOut||(e->type()==QEvent::EnabledChange&&!isEnabled())))resetPointer(true);
  return QPushButton::event(e);
 }
};
} // namespace doctor::ui_detail

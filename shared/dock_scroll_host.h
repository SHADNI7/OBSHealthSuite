#pragma once
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QSizePolicy>
#include <QtWidgets/QFrame>
#include <QtWidgets/QScrollBar>
#include <QtGui/QResizeEvent>
#include <QtCore/QTimer>
#include <QtCore/QEvent>
namespace health_suite {
// Do not propagate pinned controls/card minima into OBS's tabified dock
// stack. Keep the existing layout at ordinary heights; only scroll when its
// actual minimum cannot fit. A manual resize avoids QScrollArea's automatic
// height-for-width preference enlarging already-scrollable inner content.
class DockScrollHost final:public QScrollArea {
 bool queued_=false,busy_=false;
 void fitContent(){
  auto* content=widget();if(!content||busy_)return;busy_=true;
  const QSize before=viewport()->size();
  const QSize minimum=content->minimumSize().expandedTo(content->minimumSizeHint()).expandedTo(QSize(0,0));
  const QSize target=before.expandedTo(minimum);
  if(content->size()!=target)content->resize(target);
  busy_=false;
  if(viewport()->size()!=before)scheduleFit();
 }
 void scheduleFit(){
  if(queued_||busy_)return;queued_=true;
  QTimer::singleShot(0,this,[this]{queued_=false;fitContent();});
 }
protected:
 void resizeEvent(QResizeEvent* e)override{QScrollArea::resizeEvent(e);scheduleFit();}
 bool eventFilter(QObject* object,QEvent* event)override{
  if((object==widget()||object==viewport())&&(event->type()==QEvent::LayoutRequest||event->type()==QEvent::Resize||event->type()==QEvent::FontChange||event->type()==QEvent::StyleChange||event->type()==QEvent::Show))scheduleFit();
  return QScrollArea::eventFilter(object,event);
 }
public:
 explicit DockScrollHost(QWidget* content,const QString& name):QScrollArea(){
  setObjectName(name);setFrameShape(QFrame::NoFrame);
  setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  setWidgetResizable(false);setMinimumSize(0,0);setWidget(content);
  content->installEventFilter(this);viewport()->installEventFilter(this);
  connect(verticalScrollBar(),&QScrollBar::rangeChanged,this,[this]{scheduleFit();});
  connect(horizontalScrollBar(),&QScrollBar::rangeChanged,this,[this]{scheduleFit();});
  setFocusPolicy(Qt::StrongFocus);scheduleFit();
 }
 QSize minimumSizeHint()const override{return QSize(80,64);}
 QSize sizeHint()const override{return QSize(360,500);}
};
}
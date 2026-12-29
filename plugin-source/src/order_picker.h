#pragma once
#include "model.h"
#include "font_helpers.h"
#include <QListWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QSignalBlocker>
#include <QDropEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QTimer>
#include <functional>
namespace doctor {
class OrderPicker final:public QWidget{
 class List final:public QListWidget{
 public:
  std::function<void()> changed;
  std::function<void(int)> move;
  explicit List(QWidget *p):QListWidget(p){}
 protected:
  void dropEvent(QDropEvent *e)override{QListWidget::dropEvent(e);if(e->isAccepted()&&changed)changed();}
  void keyPressEvent(QKeyEvent *e)override{
   if(e->modifiers()&Qt::AltModifier){if(e->key()==Qt::Key_Up||e->key()==Qt::Key_Down){if(move)move(e->key()==Qt::Key_Up?-1:1);e->accept();return;}}
   QListWidget::keyPressEvent(e);
  }
 };
 List *list_;QPushButton *up_,*down_;bool fitQueued_=false;
 void fitButtonNames(){
  const int room=std::max(1,(width()-8)/2-22);
  auto fit=[&](QPushButton *b,const char *full,const char *brief,const char *symbol){const auto f=t(full),s=t(brief),g=t(symbol);const auto fm=b->fontMetrics();const auto next=fm.horizontalAdvance(f)<=room?f:fm.horizontalAdvance(s)<=room?s:g;if(b->text()!=next)b->setText(next);};
  fit(up_,"↑ Вверх","Вверх","↑");fit(down_,"↓ Вниз","Вниз","↓");
 }
 protected:
 void resizeEvent(QResizeEvent *event)override{QWidget::resizeEvent(event);if(!fitQueued_){fitQueued_=true;QTimer::singleShot(0,this,[this]{fitQueued_=false;fitButtonNames();});}}
 private:
 bool applying_=false;QFont pickerFont_;bool hasPickerFont_=false;QString colorCss_;
 quint64 lastMask_=0;QVector<int> lastOrder_;
 void buttons(){const int r=list_->currentRow();up_->setEnabled(r>0);down_->setEnabled(r>=0&&r+1<list_->count());}
 void notify(){
  buttons();if(applying_)return;
  const auto mask=selectionMask();const auto order=selectionOrder();
  if(mask==lastMask_&&order==lastOrder_)return;
  lastMask_=mask;lastOrder_=order;
  if(onChanged)onChanged(mask,order);
 }
 void moveCurrent(int by){const int r=list_->currentRow(),next=r+by;if(r<0||next<0||next>=list_->count())return;
  applying_=true;auto *item=list_->takeItem(r);list_->insertItem(next,item);list_->setCurrentItem(item);applying_=false;notify();
 }
 static QString t(const char *s){return QString::fromUtf8(s);}
 public:
 std::function<void(quint64,const QVector<int>&)> onChanged;
 explicit OrderPicker(QWidget *parent=nullptr):QWidget(parent){
  setObjectName("metricOrderPicker");setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
  auto *layout=new QVBoxLayout(this);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
  auto *tip=new QLabel(t("Перетащите строки или используйте ↑/↓. Галочки сохраняют выбор."));tip->setWordWrap(true);layout->addWidget(tip);
  list_=new List(this);list_->setObjectName("metricOrderList");list_->setAccessibleName(t("Выбор и порядок показателей"));list_->setSelectionMode(QAbstractItemView::SingleSelection);
  list_->setDragDropMode(QAbstractItemView::InternalMove);list_->setDefaultDropAction(Qt::MoveAction);list_->setDropIndicatorShown(true);list_->setDragEnabled(true);list_->setAcceptDrops(true);list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);list_->setTextElideMode(Qt::ElideRight);list_->setMinimumHeight(190);layout->addWidget(list_);
  auto *row=new QHBoxLayout;up_=new QPushButton(t("↑ Вверх"));up_->setObjectName("metricOrderUp");up_->setAccessibleName(t("Переместить показатель вверх"));down_=new QPushButton(t("↓ Вниз"));down_->setObjectName("metricOrderDown");down_->setAccessibleName(t("Переместить показатель вниз"));up_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);down_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);row->addWidget(up_);row->addWidget(down_);layout->addLayout(row);
  up_->setToolTip(t("Переместить выбранную строку вверх (Alt+↑)"));down_->setToolTip(t("Переместить выбранную строку вниз (Alt+↓)"));
  connect(up_,&QPushButton::clicked,this,[this]{moveCurrent(-1);});connect(down_,&QPushButton::clicked,this,[this]{moveCurrent(1);});
  connect(list_,&QListWidget::itemChanged,this,[this](QListWidgetItem*){notify();});connect(list_,&QListWidget::currentRowChanged,this,[this](int){buttons();});
  connect(list_->model(),&QAbstractItemModel::rowsMoved,this,[this]{notify();});
  list_->changed=[this]{notify();};list_->move=[this](int i){moveCurrent(i);};
  setSelection(0,{});
 }
 void setSelection(quint64 mask,const QVector<int>&order){
  const auto normalized=normalizeMetricOrder(order);
  mask&=FavoriteAll;if(list_->count()&&mask==selectionMask()&&normalized==selectionOrder()){lastMask_=mask;lastOrder_=normalized;return;}
  applying_=true;QSignalBlocker guard(list_);list_->clear();
  for(int n:normalized){auto *item=new QListWidgetItem(t(favoriteSpecs[size_t(n)].name));item->setData(Qt::UserRole,n);item->setToolTip(t(favoriteSpecs[size_t(n)].name));item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable|Qt::ItemIsUserCheckable|Qt::ItemIsDragEnabled);item->setCheckState(mask&favoriteBit(size_t(n))?Qt::Checked:Qt::Unchecked);if(hasPickerFont_)item->setFont(pickerFont_);list_->addItem(item);}
  if(list_->count())list_->setCurrentRow(0);
  applying_=false;lastMask_=mask;lastOrder_=normalized;buttons();
 }
 quint64 selectionMask()const{quint64 mask=0;for(int n=0;n<list_->count();++n){auto *i=list_->item(n);if(i->checkState()==Qt::Checked)mask|=favoriteBit(size_t(i->data(Qt::UserRole).toInt()));}return mask&FavoriteAll;}
 QVector<int> selectionOrder()const{QVector<int> order;for(int n=0;n<list_->count();++n)order<<list_->item(n)->data(Qt::UserRole).toInt();return normalizeMetricOrder(order);}
 void setPickerFont(const QFont &font){
  pickerFont_=font;hasPickerFont_=true;
  const auto css=ui_detail::doctorFontCss(font);
  setFont(font);setStyleSheet(QStringLiteral("QWidget{")+css+QStringLiteral("}"));
  for(auto *w:findChildren<QWidget*>())w->setFont(font);
  for(int n=0;n<list_->count();++n)list_->item(n)->setFont(font);
  list_->setStyleSheet(colorCss_+QStringLiteral("QListWidget,QListWidget::item{")+css+QStringLiteral("}"));
  list_->doItemsLayout();fitButtonNames();
 }
 void setColors(const QColor& bg,const QColor& ink,const QColor& selected,const QColor& stroke,const QColor& accent){
  QPalette p=list_->palette();for(auto g:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}){p.setColor(g,QPalette::Base,bg);p.setColor(g,QPalette::Text,ink);p.setColor(g,QPalette::Highlight,selected);p.setColor(g,QPalette::HighlightedText,ink);}list_->setPalette(p);list_->viewport()->setPalette(p);
  colorCss_=QString("QListWidget{background:%1;color:%2;border:1px solid %4;}QListWidget::item{padding:3px;color:%2;background:%1;}QListWidget::item:selected{background:%3;color:%2;}QListWidget::indicator{width:15px;height:15px;border:1px solid %4;background:%1;}QListWidget::indicator:checked{background:%5;border-color:%5;}").arg(bg.name(),ink.name(),selected.name(),stroke.name(),accent.name());
  list_->setStyleSheet(colorCss_+(hasPickerFont_?QStringLiteral("QListWidget,QListWidget::item{")+ui_detail::doctorFontCss(pickerFont_)+QStringLiteral("}"):QString{}));
 }
};
}

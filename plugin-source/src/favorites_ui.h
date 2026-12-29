#pragma once
#include "favorites_model.h"
#include "ui.h"
#include "order_picker.h"
#include <QMouseEvent>
#include <QScrollBar>

namespace doctor {
class FavoritesDock final:public QWidget{
 static constexpr size_t N=favoriteSpecs.size();
 struct Row{
  QWidget *host=nullptr,*content=nullptr;QBoxLayout *layout=nullptr;QLabel *name=nullptr,*value=nullptr,*handle=nullptr;
 };
 Settings settings_{};
 std::optional<Sample> latest_;
 quint32 measuredMask_=MetricAll;
 std::array<Row,N> rows_{};
 OrderPicker *picker_=nullptr;QVBoxLayout *rowLayout_=nullptr;
 QWidget *body_=nullptr,*choices_=nullptr,*rowHost_=nullptr;
 QScrollArea *scroll_=nullptr;
 QLabel *status_=nullptr,*empty_=nullptr;
 QToolButton *select_=nullptr;
 QPushButton *defaults_=nullptr;
 bool dirty_=true,configured_=false,fitQueued_=false;
 int lastWidth_=-1;
 int dragIndex_=-1,dropIndex_=-1;bool dragging_=false;QPoint dragStart_,dragPosition_;QWidget *dragOwner_=nullptr;QTimer *dragTimer_=nullptr;
 quint64 visibleUpdateCount_=0;
 static QString t(const char *s){return QString::fromUtf8(s);}
 static void textIfChanged(QLabel *label,const QString &text){if(label->text()!=text)label->setText(text);}
 quint64 selectedMask()const{return settings_.favoriteMetrics&FavoriteAll;}
 void fitRow(Row &r){
  if(r.host->isHidden())return;
  const int room=std::max(1,r.host->width()-14-r.handle->width()-3);
  const int nw=r.name->fontMetrics().horizontalAdvance(r.name->text())+6;
  const int vw=r.value->fontMetrics().horizontalAdvance(r.value->text())+6;
  const bool inlineRow=nw+vw+6<=room;
  const auto wanted=inlineRow?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom;
  if(r.layout->direction()!=wanted)r.layout->setDirection(wanted);
  r.name->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
  r.value->setAlignment((inlineRow?Qt::AlignRight:Qt::AlignLeft)|Qt::AlignVCenter);
  const auto measure=[&](QLabel *l,int available){
   const auto fm=l->fontMetrics();
   const int h=std::max(fm.height()+3,fm.boundingRect(QRect(0,0,std::max(1,available),10000),Qt::TextWordWrap,l->text()).height()+3);
   if(l->minimumHeight()!=h)l->setMinimumHeight(h);
  };
  if(inlineRow){r.layout->setStretch(0,nw);r.layout->setStretch(1,vw);measure(r.name,nw);measure(r.value,vw);}
  else{r.layout->setStretch(0,0);r.layout->setStretch(1,0);measure(r.name,room);measure(r.value,room);}
 }
 void fitRows(){for(auto &r:rows_)fitRow(r);}
 void markDrop(int index){
  if(dropIndex_==index)return;
  if(dropIndex_>=0){auto *w=rows_[size_t(dropIndex_)].host;w->setProperty("dragTarget",false);w->style()->unpolish(w);w->style()->polish(w);}
  dropIndex_=index;
  if(dropIndex_>=0){auto *w=rows_[size_t(dropIndex_)].host;w->setProperty("dragTarget",true);w->style()->unpolish(w);w->style()->polish(w);}
 }
 void targetAt(const QPoint&global){
  auto *vp=scroll_->viewport();
  if(!vp->rect().contains(vp->mapFromGlobal(global))){markDrop(-1);return;}
  const auto order=orderedSelectedIndices(selectedMask(),settings_.favoriteOrder);
  int target=-1,best=2147483647;
  for(int n:order){auto *w=rows_[size_t(n)].host;QRect rect(w->mapTo(vp,QPoint(0,0)),w->size());if(!rect.intersects(vp->rect()))continue;
   const int y=vp->mapFromGlobal(global).y();const int d=std::abs(rect.center().y()-y);if(d<best){best=d;target=n;}
  }markDrop(target);
 }
 void cancelDrag(){
  auto *owner=dragOwner_;dragOwner_=nullptr;dragIndex_=-1;dragging_=false;markDrop(-1);
  if(dragTimer_)dragTimer_->stop();
  if(owner&&QWidget::mouseGrabber()==owner)owner->releaseMouse();
 }
 void commitDrag(){
  const int from=dragIndex_,to=dropIndex_;const bool moved=dragging_&&from>=0&&to>=0&&from!=to;
  cancelDrag();if(!moved)return;
  auto selected=orderedSelectedIndices(selectedMask(),settings_.favoriteOrder);
  const int a=selected.indexOf(from),b=selected.indexOf(to);if(a<0||b<0)return;
  selected.move(a,b);auto full=normalizeMetricOrder(settings_.favoriteOrder);int i=0;
  for(int &n:full)if(selectedMask()&favoriteBit(size_t(n)))n=selected[i++];
  userSelection(selectedMask(),full);
 }
 void applySelection(){
  cancelDrag();
  const auto mask=selectedMask();
  picker_->setSelection(mask,settings_.favoriteOrder);
  for(auto &r:rows_){rowLayout_->removeWidget(r.host);r.host->hide();}
  for(int n:orderedSelectedIndices(mask,settings_.favoriteOrder)){rowLayout_->addWidget(rows_[size_t(n)].host);rows_[size_t(n)].host->show();}
  empty_->setVisible(!mask);rowHost_->setVisible(mask!=0);
  dirty_=true;
  if(isVisible())refreshVisible();
 }
 void userSelection(quint64 mask,const QVector<int>&order){
  if(mask==selectedMask()&&order==settings_.favoriteOrder)return;
  settings_.favoriteMetrics=mask;settings_.favoriteOrder=normalizeMetricOrder(order);applySelection();if(onSettingsChanged)onSettingsChanged(mask,settings_.favoriteOrder);
 }
 void refreshVisible(){
  if(!isVisible()||!dirty_)return;
  dirty_=false;++visibleUpdateCount_;
  textIfChanged(status_,latest_?t("Текущие показатели наблюдения"):t("Запустите наблюдение в основной панели"));
  for(size_t n=0;n<N;++n){
   if(!(selectedMask()&favoriteBit(n)))continue;
   const QString key=QLatin1String(favoriteSpecs[n].key);
   const bool disabled=!metricEnabled(measuredMask_,favoriteSpecs[n].group);
   const Sample *sample=latest_?&*latest_:nullptr;
   const QString shown=disabled?t("н/д"):ui_detail::number(sample,key);
   const QString detail=disabled?t("Показатель отключён в настройках текущего наблюдения."):ui_detail::fullMetric(sample,key);
   auto &r=rows_[n];
   const bool overload=!disabled&&key.startsWith("mic_")&&sample&&doctor::metric(*sample,"mic_clip_active").value_or(0.)>=.5;
   textIfChanged(r.name,overload?t("ПЕРЕГРУЗ"):t(favoriteSpecs[n].name));
   textIfChanged(r.value,shown);
   const auto tooltip=ui_detail::metricName(key)+QStringLiteral("\n")+detail;
   if(r.value->toolTip()!=tooltip){r.value->setToolTip(tooltip);r.name->setToolTip(tooltip);r.host->setToolTip(tooltip);r.value->setAccessibleDescription(detail);}
   const bool unavailable=disabled||!sample||!doctor::metric(*sample,key).has_value();
   const auto role=overload?QStringLiteral("overload"):unavailable?QStringLiteral("unavailable"):QStringLiteral("available");
   if(r.value->property("availability").toString()!=role){r.value->setProperty("availability",role);r.value->style()->unpolish(r.value);r.value->style()->polish(r.value);}
   fitRow(r);
  }
 }
 void appearance(){
  const auto c=ui_detail::themeColors(settings_.theme);setPalette(ui_detail::controlPalette(palette(),c));
  QFont font=ui_detail::resolvedDoctorFont(settings_.fontFamily,settings_.fontPointSize);setFont(font);
  QString css=QStringLiteral("QWidget{")+ui_detail::doctorFontCss(font)+QStringLiteral("}");css+=QString::fromUtf8(R"css(
 QWidget#favoritesRoot,QWidget#favoritesBody,QWidget#favoritesViewport,QWidget#favoritesRows{background:@bg@;color:@ink@;font-size:@base@pt;}
 QFrame#favoritesRow,QFrame#favoritesChoices{background:@card@;border:1px solid @stroke@;border-radius:5px;}
 QFrame#favoritesRow[dragTarget="true"]{border:1px solid @accent@;}
 QLabel#favoriteGrip{color:@muted@;font-size:@base@pt;font-weight:700;}
 QLabel{color:@ink@;background:transparent;}
 QLabel#favoritesTitle{font-size:@title@pt;font-weight:700;color:@ink@;}
 QLabel#favoritesStatus,QLabel#favoritesEmpty,QLabel#favoritesCredit{color:@muted@;font-size:@small@pt;}
 QLabel#favoriteName{font-weight:500;color:@ink@;font-size:@base@pt;}
 QLabel#favoriteValue{color:@ink@;font-size:@value@pt;font-weight:700;}
 QLabel#favoriteValue[availability="unavailable"]{color:@muted@;}
 QLabel#favoriteValue[availability="overload"]{color:@critical@;font-weight:700;}
 QToolButton,QPushButton{background:@button@;color:@ink@;border:1px solid @stroke@;border-radius:4px;padding:3px 6px;}
 QToolButton:hover,QPushButton:hover{background:@hover@;color:@ink@;}
 QToolButton:focus,QPushButton:focus{border:2px solid @accent@;}
 QCheckBox{color:@ink@;background:transparent;}
 QCheckBox::indicator{width:15px;height:15px;border:1px solid @stroke@;border-radius:3px;background:@button@;}
 QCheckBox::indicator:checked{background:@accent@;border-color:@accent@;}
 QScrollArea{background:@bg@;border:none;}
 QScrollBar:vertical{background:@bg@;width:8px;margin:0;}
 QScrollBar::handle:vertical{background:@stroke@;border-radius:4px;min-height:24px;}
 QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
 )css");
  const auto replace=[&](const char *key,const char *value){css.replace(QStringLiteral("@")+QLatin1String(key)+QStringLiteral("@"),QLatin1String(value));};
  replace("bg",c.bg);replace("card",c.card);replace("stroke",c.stroke);replace("ink",c.ink);replace("muted",c.muted);replace("accent",c.accent);replace("critical",c.critical);replace("button",c.button);replace("hover",c.hover);
  css.replace("@base@",QString::number(settings_.fontPointSize));css.replace("@small@",QString::number(std::max(9,settings_.fontPointSize-1)));css.replace("@title@",QString::number(settings_.fontPointSize+2));css.replace("@value@",QString::number(settings_.fontPointSize+1));setStyleSheet(css);for(auto *w:findChildren<QWidget*>())w->setFont(font);picker_->setPickerFont(font);picker_->setColors(QColor(c.card),QColor(c.ink),QColor(c.selected),QColor(c.stroke),QColor(c.accent));
  for(auto *w:{static_cast<QWidget*>(this),scroll_->viewport(),body_,rowHost_}){w->setAttribute(Qt::WA_StyledBackground,true);w->setAutoFillBackground(true);}
  fitRows();
 }
 protected:
 bool eventFilter(QObject *watched,QEvent *event)override{
  auto *widget=qobject_cast<QWidget*>(watched);const auto key=watched->property("favoriteIndex");
  if(widget&&key.isValid()){
   if(event->type()==QEvent::MouseButtonPress){auto *m=static_cast<QMouseEvent*>(event);if(m->button()==Qt::LeftButton){cancelDrag();dragIndex_=key.toInt();dragOwner_=widget;dragStart_=dragPosition_=m->globalPosition().toPoint();widget->grabMouse();return true;}}
   if(widget==dragOwner_&&event->type()==QEvent::MouseMove){auto *m=static_cast<QMouseEvent*>(event);dragPosition_=m->globalPosition().toPoint();if(!(m->buttons()&Qt::LeftButton)){cancelDrag();return true;}if(!dragging_&&(dragStart_-dragPosition_).manhattanLength()>=QApplication::startDragDistance()){dragging_=true;dragTimer_->start();}if(dragging_)targetAt(dragPosition_);return true;}
   if(widget==dragOwner_&&event->type()==QEvent::MouseButtonRelease){auto *m=static_cast<QMouseEvent*>(event);if(m->button()==Qt::LeftButton){if(dragging_)targetAt(m->globalPosition().toPoint());commitDrag();return true;}}
   if(widget==dragOwner_&&(event->type()==QEvent::UngrabMouse||event->type()==QEvent::Hide)){cancelDrag();}
  }
  if(event->type()==QEvent::Resize&&isVisible()){
   auto *resize=static_cast<QResizeEvent*>(event);
   if(resize->oldSize().width()!=resize->size().width()&&!fitQueued_){fitQueued_=true;QTimer::singleShot(0,this,[this]{fitQueued_=false;if(isVisible())fitRows();});}
  }
  return QWidget::eventFilter(watched,event);
 }
 void hideEvent(QHideEvent *e)override{cancelDrag();QWidget::hideEvent(e);}
 void showEvent(QShowEvent *e)override{QWidget::showEvent(e);dirty_=true;refreshVisible();fitRows();}
 void resizeEvent(QResizeEvent *e)override{QWidget::resizeEvent(e);if(width()!=lastWidth_){lastWidth_=width();fitRows();}}
 public:
 std::function<void(quint64,const QVector<int>&)> onSettingsChanged;
 explicit FavoritesDock(QWidget *parent=nullptr):QWidget(parent){
  setObjectName("favoritesRoot");dragTimer_=new QTimer(this);dragTimer_->setInterval(45);connect(dragTimer_,&QTimer::timeout,this,[this]{if(!dragging_||!isVisible()){cancelDrag();return;}auto *vp=scroll_->viewport();int y=vp->mapFromGlobal(dragPosition_).y();auto *bar=scroll_->verticalScrollBar();if(y>=0&&y<20)bar->setValue(bar->value()-12);else if(y<vp->height()&&y>=vp->height()-20)bar->setValue(bar->value()+12);targetAt(dragPosition_);});setMinimumWidth(210);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
  auto *main=new QVBoxLayout(this);main->setContentsMargins(7,6,7,5);main->setSpacing(4);
  auto *head=new QHBoxLayout;head->setSpacing(4);
  auto *title=ui_detail::label(t("Избранное"),true);title->setObjectName("favoritesTitle");head->addWidget(title,1);
  select_=new QToolButton;select_->setObjectName("favoritesSelect");select_->setText(t("Выбрать"));select_->setAccessibleName(t("Выбрать избранные показатели"));select_->setToolTip(t("Показать список избранных показателей. Выбор влияет только на отображение, не запускает сбор."));select_->setCheckable(true);select_->setArrowType(Qt::RightArrow);select_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);head->addWidget(select_);main->addLayout(head);
  status_=ui_detail::label(t("Запустите наблюдение в основной панели"),true);status_->setObjectName("favoritesStatus");main->addWidget(status_);
  scroll_=new QScrollArea;scroll_->setWidgetResizable(true);scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);scroll_->setFrameShape(QFrame::NoFrame);scroll_->viewport()->setObjectName("favoritesViewport");
  body_=new QWidget;body_->setObjectName("favoritesBody");body_->setMinimumWidth(0);auto *bl=new QVBoxLayout(body_);bl->setContentsMargins(0,0,1,1);bl->setSpacing(4);bl->setAlignment(Qt::AlignTop);
  choices_=new QFrame;choices_->setObjectName("favoritesChoices");auto *cl=new QVBoxLayout(choices_);cl->setContentsMargins(7,6,7,6);cl->setSpacing(3);
  auto *note=ui_detail::label(t("Выбор сохраняется автоматически. Сбор включается в основной панели."),true);note->setObjectName("favoritesStatus");cl->addWidget(note);
  picker_=new OrderPicker;picker_->setObjectName("favoritesOrderPicker");cl->addWidget(picker_);
  picker_->onChanged=[this](quint64 mask,const QVector<int>&order){userSelection(mask,order);};
  defaults_=new QPushButton(t("По умолчанию"));defaults_->setObjectName("favoritesDefaults");defaults_->setToolTip(t("Восстановить пять избранных показателей; остальные настройки не изменятся."));cl->addWidget(defaults_);bl->addWidget(choices_);choices_->hide();
  connect(defaults_,&QPushButton::clicked,this,[this]{if(selectedMask()==FavoriteDefault&&settings_.favoriteOrder==defaultMetricOrder())return;settings_.favoriteMetrics=FavoriteDefault;settings_.favoriteOrder=defaultMetricOrder();applySelection();if(onSettingsChanged)onSettingsChanged(FavoriteDefault,settings_.favoriteOrder);});
  connect(select_,&QToolButton::toggled,this,[this](bool shown){choices_->setVisible(shown);select_->setArrowType(shown?Qt::DownArrow:Qt::RightArrow);});
  rowHost_=new QWidget;rowHost_->setObjectName("favoritesRows");auto *rl=new QVBoxLayout(rowHost_);rowLayout_=rl;rl->setContentsMargins(0,0,0,0);rl->setSpacing(2);rl->setAlignment(Qt::AlignTop);
  for(size_t n=0;n<N;++n){
   auto &r=rows_[n];r.host=new QFrame;r.host->setObjectName("favoritesRow");r.host->setProperty("metricKey",QLatin1String(favoriteSpecs[n].key));r.host->installEventFilter(this);r.host->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);auto *outer=new QHBoxLayout(r.host);outer->setContentsMargins(6,2,6,2);outer->setSpacing(3);
   r.handle=ui_detail::label(t("⋮⋮"));r.handle->setObjectName("favoriteGrip");r.handle->setAccessibleName(t("Перетащить показатель"));r.handle->setAlignment(Qt::AlignCenter);r.handle->setFixedWidth(16);r.handle->setCursor(Qt::OpenHandCursor);outer->addWidget(r.handle);
   r.content=new QWidget;outer->addWidget(r.content,1);r.layout=new QBoxLayout(QBoxLayout::LeftToRight,r.content);r.layout->setContentsMargins(0,0,0,0);r.layout->setSpacing(3);
   r.name=ui_detail::label(t(favoriteSpecs[n].name),true);r.name->setObjectName("favoriteName");r.value=ui_detail::label(t("н/д"),true);r.value->setObjectName("favoriteValue");r.value->setAccessibleName(t(favoriteSpecs[n].name));r.layout->addWidget(r.name,1);r.layout->addWidget(r.value,1);for(auto *w:{r.host,static_cast<QWidget*>(r.handle),static_cast<QWidget*>(r.name),static_cast<QWidget*>(r.value)}){w->setProperty("favoriteIndex",int(n));w->installEventFilter(this);}r.handle->setToolTip(t("Перетащить строку вверх или вниз. Альтернатива: кнопки порядка в списке выбора."));rl->addWidget(r.host);
  }
  bl->addWidget(rowHost_);
  empty_=ui_detail::label(t("Нет избранных. Нажмите «Выбрать», чтобы добавить показатели."),true);empty_->setObjectName("favoritesEmpty");bl->addWidget(empty_);
  bl->addStretch(1);scroll_->setWidget(body_);main->addWidget(scroll_,1);
  auto *credit=ui_detail::label(QStringLiteral("by SHADNI"));credit->setObjectName("favoritesCredit");credit->setAlignment(Qt::AlignRight|Qt::AlignVCenter);main->addWidget(credit);
  setSettings(Settings{});
 }
 void setSettings(const Settings &s){
  const auto normalized=ui_detail::resolveAppearanceSettings(s);
  const bool repaint=!configured_||settings_.theme!=normalized.theme||settings_.fontFamily!=normalized.fontFamily||settings_.fontPointSize!=normalized.fontPointSize;
  const bool selection=!configured_||selectedMask()!=normalized.favoriteMetrics||settings_.favoriteOrder!=normalized.favoriteOrder;
  settings_=normalized;configured_=true;
  if(repaint)appearance();
  if(selection)applySelection();
  if(repaint){dirty_=true;if(isVisible())refreshVisible();}
 }
 void updateSample(const Sample *sample,quint32 measuredMask){
  measuredMask_=measuredMask&MetricAll;
  if(sample)latest_=*sample;else latest_.reset();
  dirty_=true;if(isVisible())refreshVisible();
 }
 quint64 visibleUpdateCount()const{return visibleUpdateCount_;}
};
} // namespace doctor

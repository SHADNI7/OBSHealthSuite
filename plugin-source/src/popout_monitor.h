#pragma once
#include "ui.h" // shared presentation, formatting and bounded graph; no collection
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QCloseEvent>
#include <QtGui/QMoveEvent>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QDialogButtonBox>
#include "order_picker.h"
#include <functional>

namespace doctor {
// This is an ordinary top-level, read-only view, not a registered OBS dock,
// overlay or separate observer. The Controller owns exactly one instance.
class PopoutMonitor final:public QWidget {
 struct Row{QFrame *card=nullptr;QWidget *header=nullptr,*ratioSlot=nullptr;QBoxLayout *line=nullptr;IncidentWrapLabel *name=nullptr,*value=nullptr;QLabel *ratio=nullptr;ui_detail::FrameRatio ratioData;ui_detail::SparkGraph *graph=nullptr;int index=-1;QString rawValue=ui_detail::tr("н/д");};
 Settings settings_{};QRect suppliedGeometry_;QRect reportedGeometry_;
 bool configured_=false,applying_=false,dirty_=true,active_=false,fitQueued_=false;
 quint32 measuredMask_=MetricAll;QVector<Sample> samples_;QVector<Row> rows_;
 QCheckBox *pin_=nullptr;QLabel *status_=nullptr;QScrollArea *scroll_=nullptr;QWidget *body_=nullptr;QGridLayout *rowsLayout_=nullptr;QLabel *empty_=nullptr;QPushButton *choose_=nullptr;int columns_=0;QTimer saveTimer_;
 quint64 refreshCount_=0;
 static QString t(const char *s){return QString::fromUtf8(s);}
 static QRect savedGeometry(const Settings &s){return QRect(s.popoutX,s.popoutY,s.popoutW,s.popoutH);}
 int densityPlot()const{return settings_.popoutDensity==0?18:settings_.popoutDensity==2?46:32;}
 int densityPad()const{return settings_.popoutDensity==0?1:settings_.popoutDensity==2?6:3;}
 int densityX()const{return settings_.popoutDensity==0?5:settings_.popoutDensity==2?10:8;}
 static size_t groupIndex(quint32 bit){size_t i=0;while(bit>1&&i<8){bit>>=1;++i;}return i;}
 void scheduleSave(){if(!applying_&&configured_&&isVisible()&&!isMinimized()&&!isMaximized())saveTimer_.start();}
 void emitPreferences(bool force=false){
  saveTimer_.stop();if(applying_||!configured_)return;const auto g=(isMinimized()||isMaximized())?normalGeometry():geometry();if(!g.isValid())return;if(!force&&g==reportedGeometry_)return;
  reportedGeometry_=g;settings_.popoutX=g.x();settings_.popoutY=g.y();settings_.popoutW=g.width();settings_.popoutH=g.height();
  // Mark the value sent to the Controller; a synchronous setSettings echo
  // will not reposition an actively dragged window.
  suppliedGeometry_=g;if(onPreferencesChanged)onPreferencesChanged(settings_.popoutAlwaysOnTop,g);
 }
 void applyPin(bool pinned){
  if(windowFlags().testFlag(Qt::WindowStaysOnTopHint)==pinned)return;
  const bool wasVisible=isVisible();const bool old=applying_;applying_=true;const auto state=windowState();const auto g=(isMinimized()||isMaximized())?normalGeometry():geometry();
  setWindowFlag(Qt::WindowStaysOnTopHint,pinned);setAttribute(Qt::WA_ShowWithoutActivating,true);
  if(g.isValid())setGeometry(g);setWindowState(state);if(wasVisible)show();applying_=old;
 }
 void layoutRows(){
  const int room=scroll_->viewport()->width();const int cols=room>=std::max(500,2*QFontMetrics(font()).horizontalAdvance(t("Показатель: 100,00 %"))+50)?2:1;
  if(columns_==cols)return;columns_=cols;
  while(auto *item=rowsLayout_->takeAt(0))delete item;
  rowsLayout_->setColumnStretch(0,1);rowsLayout_->setColumnStretch(1,cols==2?1:0);
  for(int n=0;n<rows_.size();++n)rowsLayout_->addWidget(rows_[n].card,n/cols,n%cols,Qt::AlignTop);
  if(empty_)rowsLayout_->addWidget(empty_,0,0,1,cols,Qt::AlignTop);rowsLayout_->invalidate();if(body_->layout())body_->layout()->activate();
 }
 void fitRows(){
  layoutRows();ui_detail::CompactCohortHeights common;
  for(auto &r:rows_){if(!r.card||r.card->width()<20)continue;
   r.graph->setCompactPlotBase(densityPlot());if(auto *cl=r.card->layout()){const QMargins desired(densityX(),densityPad(),densityX(),densityPad());if(cl->contentsMargins()!=desired)cl->setContentsMargins(desired);}
   const int room=std::max(1,r.card->width()-2*densityX()-6);const QString key=QString::fromLatin1(favoriteSpecs[size_t(r.index)].key);
   const auto f=ui_detail::compactTextFit(r.name->font(),r.value->font(),r.name->text(),key,r.rawValue,room,4);
   const auto direction=f.horizontal?QBoxLayout::LeftToRight:QBoxLayout::TopToBottom;
   if(r.line->direction()!=direction)r.line->setDirection(direction);r.line->setSpacing(f.horizontal?4:1);
   r.value->setAlignment((f.horizontal?Qt::AlignRight:Qt::AlignLeft)|Qt::AlignVCenter);
   for(auto *l:{r.name,r.value}){if(l->wordWrap()==f.horizontal)l->setWordWrap(!f.horizontal);l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);l->setContentsMargins(3,0,5,0);}
   if(r.value->text()!=f.display)r.value->setText(f.display);
   r.line->setStretch(0,f.horizontal?f.titleWidth:0);r.line->setStretch(1,f.horizontal?f.valueWidth:0);
   // IncidentWrapLabel's override is pure QTextLayout with 4px paint
   // inset (not QLabel's clamped HFW). Static name plus a reserved
   // value block ensure fixed fit even at high font/width.
   const int nameHeight=std::max(f.titleHeight,r.name->heightForWidth(f.horizontal?f.titleWidth:room));
   const int valueHeight=f.valueHeight+4;
   if(r.name->minimumHeight()!=nameHeight||r.name->maximumHeight()!=nameHeight)r.name->setFixedHeight(nameHeight);
   if(r.value->minimumHeight()!=valueHeight||r.value->maximumHeight()!=valueHeight)r.value->setFixedHeight(valueHeight);
   const int headerHeight=f.horizontal?std::max(nameHeight,valueHeight):nameHeight+valueHeight+1;
   int ratioHeight=0;if(r.ratio){const auto f=ui_detail::compactFrameRatioFit(r.ratio->font(),r.ratioData,std::max(1,r.card->width()-2*densityX()-4));if(r.ratio->text()!=f.text)r.ratio->setText(f.text);ratioHeight=f.height;}
   common.include({headerHeight,ratioHeight,r.graph->compactIntrinsicPlotHeight()});
  }
  if(common.header<=0)return;
  // Maximum intrinsic dimensions for the whole selected set. The slots are
  // non-data widgets; missing/non-applicable ratios stay empty, not zero.
  for(auto &r:rows_){if(r.header->minimumHeight()!=common.header||r.header->maximumHeight()!=common.header)r.header->setFixedHeight(common.header);r.line->setAlignment(Qt::AlignTop);
   if(r.ratioSlot->isHidden()==(common.ratio>0))r.ratioSlot->setVisible(common.ratio>0);
   if(common.ratio>0&&(r.ratioSlot->minimumHeight()!=common.ratio||r.ratioSlot->maximumHeight()!=common.ratio))r.ratioSlot->setFixedHeight(common.ratio);
   if(r.ratio&&(r.ratio->minimumHeight()!=common.ratio||r.ratio->maximumHeight()!=common.ratio))r.ratio->setFixedHeight(common.ratio);
   r.graph->setCompactCohortPlotHeight(common.plot);const int height=common.header+common.plot+1+2*densityPad()+4+(common.ratio>0?common.ratio+1:0);
   if(r.card->minimumHeight()!=height||r.card->maximumHeight()!=height)r.card->setFixedHeight(height);
  }
 }
 void queueFit(){if(fitQueued_)return;fitQueued_=true;QTimer::singleShot(0,this,[this]{fitQueued_=false;if(isVisible())fitRows();});}
 // Only the popout's compact preset changes text size. Standard retains the
 // same font exactly; the large preset expands the graph/padding, not text.
 void applyDensityFonts(){
  const auto base=ui_detail::resolvedDoctorFont(settings_.fontFamily,settings_.fontPointSize);
  auto compact=base;
  if(settings_.popoutDensity==0)compact.setPointSizeF(std::max(9.,double(base.pointSizeF())-2.));
  const auto css=ui_detail::doctorFontFamilyCss(compact)+QString("font-size:%1pt;").arg(compact.pointSizeF(),0,'f',1);
  auto ratioFont=base;ratioFont.setPointSize(std::max(9,settings_.fontPointSize-(settings_.popoutDensity==0?3:1)));
  for(auto &r:rows_){
   for(auto *w:{static_cast<QWidget*>(r.name),static_cast<QWidget*>(r.value),static_cast<QWidget*>(r.graph)}){
    if(settings_.popoutDensity==0){w->setFont(compact);w->setStyleSheet(css);}
    else{w->setStyleSheet(QString());w->setFont(base);}
   }
   if(r.ratio){r.ratio->setFont(ratioFont);r.ratio->setStyleSheet(ui_detail::doctorFontFamilyCss(ratioFont)+QString("font-size:%1pt;").arg(ratioFont.pointSize()));}
  }
 }
 void styleView(){
  const auto c=ui_detail::themeColors(settings_.theme);const auto f=ui_detail::resolvedDoctorFont(settings_.fontFamily,settings_.fontPointSize);setFont(f);setPalette(ui_detail::controlPalette(palette(),c));
  QString css=QStringLiteral("QWidget{")+ui_detail::doctorFontCss(f)+QStringLiteral("color:")+QString::fromLatin1(c.ink)+QStringLiteral(";}");
  css+=QString::fromUtf8(R"css(
 QWidget#doctorPopout,QWidget#doctorPopoutBody,QScrollArea#doctorPopoutScroll{background:@bg@;border:0;}
 QFrame#doctorPopoutCard{background:@card@;border:1px solid @stroke@;border-radius:8px;}
 QLabel#doctorPopoutName{font-weight:600;background:transparent;}
 QLabel#doctorPopoutValue{font-weight:600;background:transparent;color:@accent@;}
 QLabel#doctorPopoutValue[availability="missing"]{color:@muted@;}
 QLabel#doctorPopoutValue[availability="overload"]{color:@critical@;}
 QLabel#doctorPopoutStatus,QLabel#doctorPopoutFrameRatio{color:@muted@;background:transparent;}
 QPushButton#doctorPopoutChoose{background:@button@;border:1px solid @stroke@;border-radius:5px;padding:3px 9px;}
 QPushButton#doctorPopoutChoose:hover{border:1px solid @accent@;}
 QCheckBox{spacing:6px;color:@ink@;background:transparent;}
 QCheckBox::indicator{width:16px;height:16px;border:1px solid @stroke@;border-radius:3px;background:@button@;}
 QCheckBox::indicator:checked{background:@accent@;border:1px solid @accent@;}
 QScrollBar:vertical{background:@bg@;border:0;width:10px;margin:0;}
 QScrollBar::handle:vertical{background:@stroke@;min-height:22px;border-radius:4px;}
 QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
 QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:@bg@;}
 )css");
 for(const auto &pair:{std::pair<const char*,const char*>("@bg@",c.bg),{"@card@",c.card},{"@stroke@",c.stroke},{"@ink@",c.ink},{"@muted@",c.muted},{"@accent@",c.accent},{"@critical@",c.critical},{"@button@",c.button}})css.replace(QString::fromLatin1(pair.first),QString::fromLatin1(pair.second));
 setStyleSheet(css);for(auto *w:{static_cast<QWidget*>(this),scroll_->viewport(),body_}){w->setAttribute(Qt::WA_StyledBackground,true);w->setAutoFillBackground(true);}
 for(auto &r:rows_)r.graph->setPaletteColors(QColor(c.metric[groupIndex(favoriteSpecs[size_t(r.index)].group)]),QColor(c.grid),QColor(c.muted));applyDensityFonts();
 }
 void buildRows(){
  while(auto *item=rowsLayout_->takeAt(0))delete item;for(auto &r:rows_)delete r.card;rows_.clear();delete empty_;empty_=nullptr;columns_=0;
  const auto c=ui_detail::themeColors(settings_.theme);
  for(const int index:orderedSelectedIndices(settings_.popoutMetrics,settings_.popoutOrder)){
   const auto &spec=favoriteSpecs[size_t(index)];Row r;r.index=index;r.card=new QFrame(body_);r.card->setObjectName("doctorPopoutCard");r.card->installEventFilter(this);r.card->setProperty("metricIndex",index);r.card->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
   auto *cardLayout=new QVBoxLayout(r.card);cardLayout->setSpacing(1);cardLayout->setContentsMargins(densityX(),densityPad(),densityX(),densityPad());
   r.header=new QWidget(r.card);r.header->setObjectName("doctorPopoutHeader");r.header->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);auto *line=new QBoxLayout(QBoxLayout::TopToBottom,r.header);r.line=line;line->setContentsMargins(0,0,0,0);line->setSpacing(4);line->setAlignment(Qt::AlignTop);const auto shortName=ui_detail::shortObservedFrameName(QString::fromLatin1(spec.key));r.name=new IncidentWrapLabel(shortName.isEmpty()?t(spec.name):shortName,r.header);r.name->setAccessibleName(t(spec.name));r.name->setObjectName("doctorPopoutName");r.name->setWordWrap(true);
   r.value=new IncidentWrapLabel(t("н/д"),r.header);r.value->setObjectName("doctorPopoutValue");r.value->setProperty("metricKey",QString::fromLatin1(spec.key));r.value->setWordWrap(true);r.value->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
   line->addWidget(r.name,3);line->addWidget(r.value,2);cardLayout->addWidget(r.header);
   r.ratioSlot=new QWidget(r.card);r.ratioSlot->setObjectName("doctorPopoutRatioSlot");r.ratioSlot->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);auto *ratioLayout=new QVBoxLayout(r.ratioSlot);ratioLayout->setContentsMargins(0,0,0,0);ratioLayout->setSpacing(0);cardLayout->addWidget(r.ratioSlot);r.ratioSlot->hide();
   r.ratioData=ui_detail::frameRatio(nullptr,QString::fromLatin1(spec.key));if(r.ratioData.stage!=ui_detail::FrameRatioStage::None){r.ratio=new QLabel(r.ratioSlot);r.ratio->setTextFormat(Qt::PlainText);r.ratio->setObjectName("doctorPopoutFrameRatio");r.ratio->setProperty("metricKey",QString::fromLatin1(spec.key));r.ratio->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);r.ratio->setContentsMargins(2,0,2,0);ratioLayout->addWidget(r.ratio);}
   r.graph=new ui_detail::SparkGraph(QColor(c.metric[groupIndex(spec.group)]),r.card);r.graph->setCompactPlotBase(densityPlot());r.graph->setPaletteColors(QColor(c.metric[groupIndex(spec.group)]),QColor(c.grid),QColor(c.muted));r.graph->setFocusPolicy(Qt::NoFocus);r.graph->setToolTip(t("Из основной панели: последние 120 секунд доступных измерений."));cardLayout->addWidget(r.graph);
   rows_.append(r);
  }
  if(rows_.isEmpty()){empty_=new QLabel(t("Нет выбранных показателей. Нажмите «Выбор»."),body_);empty_->setWordWrap(true);}layoutRows();dirty_=true;
 }
 void chooseMetrics(){
  QDialog dialog(this);dialog.setObjectName("doctorPopoutSelection");dialog.setWindowTitle(t("Показатели окна мониторинга"));dialog.resize(440,440);
  const auto c=ui_detail::themeColors(settings_.theme);dialog.setPalette(ui_detail::controlPalette(dialog.palette(),c));dialog.setStyleSheet(QString::fromLatin1("QDialog#doctorPopoutSelection{background:%1;color:%2;} QPushButton{background:%3;color:%2;border:1px solid %4;border-radius:4px;padding:4px 8px;} QPushButton:hover{background:%5;} QPushButton:focus{border:2px solid %6;} QPushButton:disabled{background:%7;color:%8;}").arg(c.bg,c.ink,c.button,c.stroke,c.hover,c.accent,c.disabled,c.disabledInk));
  auto *layout=new QVBoxLayout(&dialog);auto *densityTitle=new QLabel(t("Размер карточек"),&dialog);layout->addWidget(densityTitle);auto *density=new ui_detail::ThemeCombo(&dialog);density->setObjectName("doctorPopoutDensity");density->addItem(t("Меньше"),0);density->addItem(t("Стандартный"),1);density->addItem(t("Крупнее"),2);density->setCurrentIndex(density->findData(settings_.popoutDensity));density->setToolTip(t("Изменить высоту графиков и отступы только в выносном окне."));density->setTheme(c,font());layout->addWidget(density);auto *picker=new OrderPicker(&dialog);picker->setSelection(settings_.popoutMetrics,settings_.popoutOrder);
  picker->setPickerFont(font());picker->setColors(QColor(c.card),QColor(c.ink),QColor(c.button),QColor(c.stroke),QColor(c.accent));layout->addWidget(picker,1);
  auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);buttons->button(QDialogButtonBox::Ok)->setText(t("Применить"));buttons->button(QDialogButtonBox::Cancel)->setText(t("Отмена"));layout->addWidget(buttons);
  connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
  if(dialog.exec()!=QDialog::Accepted)return;const auto mask=picker->selectionMask();const auto order=picker->selectionOrder();const int chosen=density->currentData().toInt();const bool selection=mask!=settings_.popoutMetrics||order!=settings_.popoutOrder;const bool resized=chosen!=settings_.popoutDensity;
  if(!selection&&!resized)return;
  settings_.popoutMetrics=mask;settings_.popoutOrder=order;settings_.popoutDensity=chosen;
  if(selection){buildRows();styleView();}else if(resized){applyDensityFonts();}dirty_=true;refresh();queueFit();
  if(selection&&onSelectionChanged)onSelectionChanged(mask,order);if(resized&&onDensityChanged)onDensityChanged(chosen);
 }
 void refresh(){
  if(!isVisible()||!dirty_)return;dirty_=false;++refreshCount_;
  status_->setText(active_?t("Текущее наблюдение · общие измерения"):samples_.isEmpty()?t("Запустите наблюдение в основной панели"):t("Последний замер · наблюдение остановлено"));
  const Sample *last=samples_.isEmpty()?nullptr:&samples_.last();
  const QVector<Sample> none;
  for(auto &r:rows_){
   const auto &spec=favoriteSpecs[size_t(r.index)];const QString key=QString::fromLatin1(spec.key);const bool enabled=metricEnabled(measuredMask_,spec.group);
   const bool has=enabled&&last&&doctor::metric(*last,key).has_value();const bool clip=has&&key.startsWith("mic_")&&doctor::metric(*last,"mic_clip_active").value_or(0.)>=.5;
   const auto value=has?ui_detail::number(last,key):t("н/д");r.rawValue=value;if(r.ratio){r.ratioData=ui_detail::frameRatio(enabled&&metricEnabled(measuredMask_,MetricDrops)?last:nullptr,key);const auto tip=ui_detail::frameRatioTooltip(r.ratioData);if(r.ratio->toolTip()!=tip)r.ratio->setToolTip(tip);}
   const QString role=clip?QStringLiteral("overload"):has?QStringLiteral("available"):QStringLiteral("missing");
   if(r.value->property("availability").toString()!=role){r.value->setProperty("availability",role);r.value->style()->unpolish(r.value);r.value->style()->polish(r.value);}
   const auto why=enabled?ui_detail::fullMetric(last,key):disabledMetricReason();if(r.value->toolTip()!=why){r.value->setToolTip(why);r.value->setAccessibleDescription(why);r.name->setToolTip(ui_detail::metricName(key)+QStringLiteral(": ")+why);}
   r.graph->setSeries(enabled?samples_:none,key);
  }
  fitRows();queueFit();
 }
protected:
 bool eventFilter(QObject* watched,QEvent* event)override{if(event->type()==QEvent::Resize){auto *resize=static_cast<QResizeEvent*>(event);if(resize->oldSize().width()!=resize->size().width()){for(const auto &row:rows_)if(row.card==watched){queueFit();break;}}}return QWidget::eventFilter(watched,event);}
 void showEvent(QShowEvent *e)override{QWidget::showEvent(e);dirty_=true;refresh();}
 void closeEvent(QCloseEvent *e)override{emitPreferences();hide();e->ignore();} // one reusable object
 void moveEvent(QMoveEvent *e)override{QWidget::moveEvent(e);scheduleSave();}
 void resizeEvent(QResizeEvent *e)override{QWidget::resizeEvent(e);scheduleSave();queueFit();}
public:
 std::function<void(bool,QRect)> onPreferencesChanged;
 std::function<void(quint64,const QVector<int>&)> onSelectionChanged;
 std::function<void(int)> onDensityChanged;
 explicit PopoutMonitor(QWidget *parent=nullptr):QWidget(nullptr,Qt::Window){
  Q_UNUSED(parent);setObjectName("doctorPopout");setWindowTitle(t("Doctor · Мониторинг"));setAttribute(Qt::WA_ShowWithoutActivating,true);setAttribute(Qt::WA_DeleteOnClose,false);setMinimumSize(240,180);resize(360,300);
  auto *layout=new QVBoxLayout(this);layout->setSpacing(5);layout->setContentsMargins(8,7,8,7);
  pin_=new QCheckBox(t("Поверх окон"),this);pin_->setObjectName("doctorPopoutPin");pin_->setToolTip(t("Закрепляет только это отдельное окно."));auto *top=new QHBoxLayout;top->addWidget(pin_);top->addStretch(1);choose_=new QPushButton(t("Выбор"),this);choose_->setObjectName("doctorPopoutChoose");choose_->setToolTip(t("Выбрать и упорядочить графики этого окна."));top->addWidget(choose_);layout->addLayout(top);connect(choose_,&QPushButton::clicked,this,[this]{chooseMetrics();});
  status_=new QLabel(t("Запустите наблюдение в основной панели"),this);status_->setObjectName("doctorPopoutStatus");status_->setWordWrap(true);layout->addWidget(status_);
  scroll_=new QScrollArea(this);scroll_->setObjectName("doctorPopoutScroll");scroll_->setFrameShape(QFrame::NoFrame);scroll_->setWidgetResizable(true);scroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  body_=new QWidget;body_->setObjectName("doctorPopoutBody");auto *outer=new QVBoxLayout(body_);outer->setContentsMargins(0,0,1,1);outer->setSpacing(0);rowsLayout_=new QGridLayout;rowsLayout_->setSpacing(4);rowsLayout_->setContentsMargins(0,0,0,0);outer->addLayout(rowsLayout_);outer->addStretch(1);scroll_->setWidget(body_);layout->addWidget(scroll_,1);
  saveTimer_.setSingleShot(true);saveTimer_.setInterval(500);connect(&saveTimer_,&QTimer::timeout,this,[this]{emitPreferences();});
  connect(pin_,&QCheckBox::toggled,this,[this](bool on){if(applying_)return;settings_.popoutAlwaysOnTop=on;applyPin(on);emitPreferences(true);});
 }
 static QRect clampedGeometry(QRect g,const QVector<QRect> &displays,QRect primary){
  const bool sentinel=g.x()>=100000||g.y()>=100000||g.x()<=-100000||g.y()<=-100000;
  const int w=std::clamp(g.width(),240,1600),h=std::clamp(g.height(),180,1200);g.setSize(QSize(w,h));
  // Respect cross-display placements (including negative coordinates). Only
  // recover a saved rectangle if its top/title region is inaccessible.
  QRect nearest; qint64 best=0;
  if(!sentinel)for(const auto &a:displays){
   const auto caption=QRect(g.x(),g.y()-20,g.width(),44).intersected(a);
   if(caption.width()>=96&&caption.height()>=20)return g;
   const auto i=a.intersected(g);const qint64 area=i.isValid()?qint64(i.width())*i.height():0;
   if(area>best){best=area;nearest=a;}
  }
  if(!nearest.isValid())nearest=primary;if(!nearest.isValid())return QRect(20,40,w,h);
  QRect a=nearest.adjusted(10,36,-10,-10);if(a.width()<240||a.height()<180)a=nearest;
  int ww=std::min(a.width(),w),hh=std::min(a.height(),h);
  return QRect(sentinel||!best?a.right()-ww+1:std::clamp(g.x(),a.left(),a.right()-ww+1),sentinel||!best?a.top():std::clamp(g.y(),a.top(),a.bottom()-hh+1),ww,hh);
 }
 static QRect clampedGeometry(QRect g){
  QVector<QRect> displays;for(auto *s:QGuiApplication::screens())displays.append(s->availableGeometry());
  const auto *s=QGuiApplication::primaryScreen();return clampedGeometry(g,displays,s?s->availableGeometry():QRect());
 }
 void setSettings(const Settings &s){
  const auto next=ui_detail::resolveAppearanceSettings(s);const auto incoming=savedGeometry(next);const bool init=!configured_;
  const bool reselect=init||next.popoutMetrics!=settings_.popoutMetrics||next.popoutOrder!=settings_.popoutOrder;
  const bool restyle=init||next.theme!=settings_.theme||next.fontFamily!=settings_.fontFamily||next.fontPointSize!=settings_.fontPointSize||next.popoutDensity!=settings_.popoutDensity;
  const bool move=init||incoming!=suppliedGeometry_;const bool old=applying_;applying_=true;
  // Do not move on every sampling tick or stale settings echo.
  settings_=next;suppliedGeometry_=incoming;configured_=true;
  {QSignalBlocker block(pin_);pin_->setChecked(next.popoutAlwaysOnTop);}applyPin(next.popoutAlwaysOnTop);
  if(move){saveTimer_.stop();setGeometry(clampedGeometry(incoming));reportedGeometry_=geometry();}
  if(reselect)buildRows();if(restyle||reselect)styleView();dirty_=true;applying_=old;refresh();
 }
 void updateSamples(const QVector<Sample> &samples,quint32 measuredMask,bool active){
  measuredMask_=measuredMask&MetricAll;active_=active;samples_=samples.size()>liveRawLimit?samples.mid(samples.size()-liveRawLimit):samples;dirty_=true;refresh();
 }
 void openMonitor(){if(!configured_)setSettings(settings_);if(isVisible()){if(isMinimized())showNormal();raise();activateWindow();return;}const bool old=applying_;applying_=true;setAttribute(Qt::WA_ShowWithoutActivating,true);setGeometry(clampedGeometry(geometry()));show();reportedGeometry_=geometry();applying_=old;}
 // Tests/Controller can inspect without collecting metrics.
 quint64 visibleRefreshCount()const noexcept{return refreshCount_;}
};
}

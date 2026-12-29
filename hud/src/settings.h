#include "presets.h"
#include "tooltips.h"
#include <QSplitter>
#include <QGridLayout>
#include <QResizeEvent>
#include <QScrollBar>
QMap<QString,int> fonts;
void loadFont(const J &j){
 auto path=j.value("ttf").toString();
 if(path.isEmpty())return;
 if(!fonts.contains(path)){
  int id=QFontDatabase::addApplicationFont(path);
  if(id<0)return;
  fonts[path]=id;
 }
}
QString library(){
 char *p=obs_module_config_path("presets");QString path=QString::fromUtf8(p);bfree(p);
 if(path.isEmpty()||!QDir::isAbsolutePath(path)||!QDir().mkpath(path))return {};
 return path;
}
namespace hudpreview {
class EditorDialog final: public QDialog{
public:
 std::function<void()> resized;
 using QDialog::QDialog;
protected:
 void resizeEvent(QResizeEvent* e)override{QDialog::resizeEvent(e);if(resized)resized();}
};
class PreviewScroll final: public QScrollArea{
public:
 std::function<void()> resized;
 using QScrollArea::QScrollArea;
protected:
 void resizeEvent(QResizeEvent* e)override{QScrollArea::resizeEvent(e);if(resized)resized();}
};
}
void edit(QWidget*parent,J initial,bool dock,std::function<void(J)> save,QString presetRootOverride={}){
 // This copy is the entire dialog's draft. No renderer/source settings
 // are mutated until the single accepted() commit at the end.
 J j=initial;
 hudpreview::EditorDialog dialog(parent);dialog.setObjectName("hudEditDialog");dialog.setWindowTitle("Stream Health HUD");
 if(parent&&parent->testAttribute(Qt::WA_DontShowOnScreen))dialog.setAttribute(Qt::WA_DontShowOnScreen,true);
 auto root=new QVBoxLayout(&dialog);
 auto splitter=new QSplitter(Qt::Horizontal,&dialog);splitter->setObjectName("hudEditSplitter");splitter->setChildrenCollapsible(false);root->addWidget(splitter,1);
 auto editorPane=new QWidget(splitter);editorPane->setMinimumWidth(280);
 auto main=new QVBoxLayout(editorPane);main->setContentsMargins(0,0,4,0);
 auto previewPane=new QWidget(splitter);previewPane->setMinimumWidth(260);
 auto previewLayout=new QVBoxLayout(previewPane);previewLayout->setContentsMargins(4,0,0,0);
 auto previewHeading=new QLabel(L("Предпросмотр","Preview"),previewPane);auto headingFont=previewHeading->font();headingFont.setBold(true);headingFont.setPointSizeF(headingFont.pointSizeF()+2);previewHeading->setFont(headingFont);previewLayout->addWidget(previewHeading);
 auto draftNotice=new QLabel(L("Только здесь · изменения применяются после ОК","Preview only · changes apply after OK"),previewPane);draftNotice->setObjectName("hudDraftNotice");draftNotice->setWordWrap(true);previewLayout->addWidget(draftNotice);
 auto zoom=new QComboBox(previewPane);zoom->setObjectName("hudDraftZoom");
 zoom->addItem(L("Авто по ширине","Auto fit width"),0);zoom->addItem(L("Масштаб 100%","Zoom 100%"),100);zoom->addItem(L("Масштаб 150%","Zoom 150%"),150);
 zoom->setToolTip(L("Длинные HUD прокручиваются, а не сжимаются по высоте. Для очень широкого HUD доступна горизонтальная прокрутка.","Tall HUDs scroll instead of shrinking vertically. Very wide HUDs can scroll horizontally."));
 previewLayout->addWidget(zoom);
 QComboBox* previewBackdrop=nullptr;
 if(!dock){
  previewBackdrop=new QComboBox(previewPane);previewBackdrop->setObjectName("hudDraftBackdrop");
  previewBackdrop->addItems(L("Фон: тёмный|Фон: прозрачность (шахматы)|Фон: светлый|Фон: контрастный","Backdrop: dark|Backdrop: transparency grid|Backdrop: light|Backdrop: contrast").split('|'));
  previewBackdrop->setToolTip(L("Тестовый фон виден только в редакторе и помогает оценить прозрачность эфирной строки.","Test backdrop appears only in the editor and helps check row transparency."));
  previewLayout->addWidget(previewBackdrop);
 }
 auto previewScroll=new hudpreview::PreviewScroll(previewPane);previewScroll->setObjectName("hudDraftPreviewScroll");previewScroll->setWidgetResizable(false);previewScroll->setAlignment(Qt::AlignHCenter|Qt::AlignTop);previewScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
 previewScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);previewScroll->setMinimumHeight(100);
 auto preview=new QLabel;preview->setObjectName("hudDraftPreview");preview->setAlignment(Qt::AlignCenter);preview->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
 auto previewPalette=previewScroll->viewport()->palette();previewPalette.setColor(QPalette::Window,QColor("#18212a"));previewPalette.setColor(QPalette::Base,QColor("#18212a"));previewScroll->viewport()->setPalette(previewPalette);previewScroll->viewport()->setAutoFillBackground(true);
 previewScroll->setWidget(preview);previewLayout->addWidget(previewScroll,1);
 splitter->addWidget(editorPane);splitter->addWidget(previewPane);splitter->setStretchFactor(0,3);splitter->setStretchFactor(1,2);
 splitter->setSizes({620,400});
 std::function<void()> renderPreview;
 bool previewQueued=false;
 auto requestPreview=[&]{
  if(previewQueued)return;previewQueued=true;
  QTimer::singleShot(0,&dialog,[&]{previewQueued=false;if(renderPreview)renderPreview();});
 };
 previewScroll->resized=requestPreview;
 QObject::connect(zoom,&QComboBox::currentIndexChanged,&dialog,[&](int){requestPreview();});
 if(previewBackdrop)QObject::connect(previewBackdrop,&QComboBox::currentIndexChanged,&dialog,[&](int){requestPreview();});
 dialog.resized=[&]{
  const auto orientation=dialog.width()<760?Qt::Vertical:Qt::Horizontal;
  if(splitter->orientation()!=orientation){
   splitter->setOrientation(orientation);
   const int space=orientation==Qt::Vertical?dialog.height():dialog.width();
   splitter->setSizes({space*3/5,space*2/5});
  }
  requestPreview();
 };
 QElapsedTimer previewClock;previewClock.start();
 double previewFrom=1.;bool previewShowing=true;qint64 previewStart=0;
 int previewAnimation=0,previewDuration=550;
 QCheckBox *focusPreview=nullptr;
 auto previewProgress=[&](){
  double target=previewShowing?1.:0.;
  if(!previewAnimation||previewDuration<1)return target;
  double t=qBound(0.,double(previewClock.elapsed()-previewStart)/previewDuration,1.);
  return previewFrom+(target-previewFrom)*t;
 };
 if(!dock){
  auto previewControls=new QGridLayout;previewLayout->insertLayout(previewLayout->count()-1,previewControls);
  auto show=new QPushButton(L("▶ Появление","▶ Show"));auto hide=new QPushButton(L("◀ Скрытие","◀ Hide"));
  previewControls->addWidget(show,0,0);previewControls->addWidget(hide,0,1);show->setToolTip(L("Проиграть выбранную анимацию появления только в предпросмотре.","Replay the selected show effect in preview only."));hide->setToolTip(L("Проиграть выбранную анимацию скрытия только в предпросмотре.","Replay the selected hide effect in preview only."));
  focusPreview=new QCheckBox(L("Крупный план HUD","HUD close-up"));
  focusPreview->setToolTip(L("Приблизить плашку и эффекты в предпросмотре. Выключите для просмотра привязки на всём холсте OBS. Реальное положение и размер не меняются.","Zoom into the HUD and effects in preview. Disable to see canvas anchoring. Does not change actual position or scale."));
  focusPreview->setChecked(true);focusPreview->setObjectName("hudDraftFocus");previewControls->addWidget(focusPreview,1,0,1,2);QObject::connect(focusPreview,&QCheckBox::toggled,&dialog,[&](bool){requestPreview();});
  auto startPreview=[&](bool on){
   if(focusPreview)focusPreview->setChecked(true);
   previewFrom=previewProgress();
   // Replay from the opposite endpoint when already at the requested state.
   if((on&&previewFrom>=1.)||(!on&&previewFrom<=0.))previewFrom=on?0.:1.;
   previewShowing=on;previewStart=previewClock.elapsed();
   previewAnimation=j.value("reduce").toBool()||j.value("eco").toBool()?0:val(j,on?"showAnimation":"hideAnimation",1,0,7);
   previewDuration=qMax(1,qRound(val(j,"durationMs",550,100,2000)*std::abs((on?1.:0.)-previewFrom)));requestPreview();
  };
  QObject::connect(show,&QPushButton::clicked,&dialog,[startPreview]{startPreview(true);});
  QObject::connect(hide,&QPushButton::clicked,&dialog,[startPreview]{startPreview(false);});
 }
 auto tabs=new QTabWidget;tabs->setObjectName("hudEditTabs");tabs->setUsesScrollButtons(true);tabs->setElideMode(Qt::ElideRight);main->addWidget(tabs,1);
 auto row=new QGridLayout;main->addLayout(row);int presetButtonIndex=0;
 auto presets=new QComboBox;presets->setMinimumWidth(0);
 presets->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
 presets->setMinimumContentsLength(12);row->addWidget(presets,0,0,1,4);
 const QString userRoot=presetRootOverride.isEmpty()?library():presetRootOverride;
 QDir dir(userRoot.isEmpty()?QDir::homePath():userRoot);
 QPushButton *openButton=nullptr,*renameButton=nullptr,*removeButton=nullptr;
 auto selection=[&](){return presets->currentData(Qt::UserRole).toString();};
 auto editableFile=[&](){return hudpresets::filePath(userRoot,selection());};
 auto syncButtons=[&]{
  const auto key=selection();bool isUser=!editableFile().isEmpty();
  if(openButton)openButton->setEnabled(!key.isEmpty());
  if(renameButton)renameButton->setEnabled(isUser);
  if(removeButton)removeButton->setEnabled(isUser);
  presets->setToolTip(isUser?L("Пользовательский пресет JSON; можно открыть, переименовать или удалить.","User JSON preset; load, rename or delete."):L("Заводской пресет: только чтение. Нажмите Открыть, чтобы применить в редакторе, ↑ JSON — сохранить свою копию.","Factory preset: read only. Load into editor, export JSON to save a copy."));
 };
 auto refresh=[&](QString preferred=QString{}){
  if(preferred.isEmpty())preferred=selection();
  presets->blockSignals(true);presets->clear();
  for(const auto &item:hudpresets::items(userRoot,ru))presets->addItem(item.label,item.key);
  const int index=presets->findData(preferred);
  presets->setCurrentIndex(index>=0?index:0);presets->blockSignals(false);
  syncButtons();
 };
 auto button=[&](QString label,std::function<void()> fn){
  auto b=new QPushButton(label);const int n=presetButtonIndex++;row->addWidget(b,1+n/4,n%4);QObject::connect(b,&QPushButton::clicked,&dialog,fn);
  if(label==L("Открыть","Load"))b->setToolTip(L("Загрузить выбранный пресет в редактор и предпросмотр; сохранение в OBS только по OK.","Load selected preset into the editor and preview; apply to OBS on OK."));
  else if(label=="↓ JSON")b->setToolTip(L("Прочитать JSON из выбранного файла без автоматической записи.","Read a JSON file without automatically writing any file."));
  else if(label=="↑ JSON")b->setToolTip(L("Сохранить переносимую копию настроек JSON; локальный путь TTF исключается.","Save a portable JSON copy; local TTF path is omitted."));
  else if(label=="✎")b->setToolTip(L("Переименовать только выбранный пользовательский JSON. Заводской пресет неизменяем.","Rename the selected user JSON only. Factory presets are immutable."));
  else if(label=="−")b->setToolTip(L("Удалить только выбранный пользовательский JSON после подтверждения. Сцены не меняются.","Delete selected user JSON only after confirmation; scenes are unchanged."));
  else b->setToolTip(L("Сбросить текущие настройки редактора к значениям по умолчанию; применятся только по OK.","Reset editor settings to defaults; applied only on OK."));
  return b;
 };
 auto ok=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);ok->setObjectName("hudDraftButtons");main->addWidget(ok);
 if(auto b=ok->button(QDialogButtonBox::Ok))b->setToolTip(L("Применить изменения к этому HUD (не к другим источникам).","Apply changes to this HUD only."));
 if(auto b=ok->button(QDialogButtonBox::Cancel))b->setToolTip(L("Закрыть редактор без применения изменений к HUD.","Close without applying HUD changes."));
 QObject::connect(ok,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
 QObject::connect(ok,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
 std::function<void()> rebuild=[&]{
  const int previousTab=tabs->currentIndex();while(tabs->count()){auto old=tabs->widget(0);tabs->removeTab(0);old->deleteLater();}
  auto list=new QListWidget;tabs->addTab(list,L("Виджеты","Widgets"));
  list->setDragDropMode(QAbstractItemView::InternalMove);list->setToolTip(L("Отметьте нужные виджеты и перетащите их для изменения порядка.","Check desired widgets and drag to reorder."));
  for(auto k:order(j)){
   int i=ids.indexOf(k);if(!dock&&i>=privateStart)continue;
   auto item=new QListWidgetItem(labels()[i],list);item->setData(Qt::UserRole,k);
   item->setCheckState(enabled(j,i,dock)?Qt::Checked:Qt::Unchecked);item->setToolTip(hudtip::metric(i));
  }
  QObject::connect(list,&QListWidget::itemChanged,&dialog,[&](QListWidgetItem*i){j[i->data(Qt::UserRole).toString()]=i->checkState()==Qt::Checked;requestPreview();});
  QObject::connect(list->model(),&QAbstractItemModel::rowsMoved,&dialog,[&,list]{
   QJsonArray a;for(int n=0;n<list->count();n++)a.append(list->item(n)->data(Qt::UserRole).toString());j["order"]=a;requestPreview();
  });
  QFormLayout *form=nullptr;
  auto page=[&](QString name){
   auto sc=new QScrollArea;auto body=new QWidget;form=new QFormLayout(body);
   sc->setWidgetResizable(true);sc->setWidget(body);int tabIndex=tabs->addTab(sc,name);tabs->setTabToolTip(tabIndex,L("Настройки раздела: ","Settings section: ")+name);
  };
  auto setTip=[&](QWidget *w,const QString &key,const QString &extra=QString{}){
   const auto text=hudtip::setting(key)+(extra.isEmpty()?QString{}:QStringLiteral("\n")+extra);
   w->setToolTip(text);if(auto fieldLabel=form->labelForField(w))fieldLabel->setToolTip(text);
  };
  auto check=[&](QString key,QString label,bool def=false){
   auto box=new QCheckBox;box->setObjectName(QStringLiteral("hudDraftControl_")+key);box->setChecked(j.value(key).toBool(def));form->addRow(label,box);setTip(box,key);
   QObject::connect(box,&QCheckBox::toggled,&dialog,[&,key](bool v){j[key]=v;requestPreview();});return box;
  };
  auto spin=[&](QString key,QString label,int def,int min=0,int max=100){
   auto box=new QSpinBox;box->setObjectName(QStringLiteral("hudDraftControl_")+key);box->setRange(min,max);box->setValue(val(j,key,def,min,max));form->addRow(label,box);setTip(box,key,L("Диапазон: ","Range: ")+QString::number(min)+"–"+QString::number(max)+L("; по умолчанию: ","; default: ")+QString::number(def));
   QObject::connect(box,&QSpinBox::valueChanged,&dialog,[&,key](int v){j[key]=v;requestPreview();});return box;
  };
  auto choice=[&](QString key,QString label,QStringList values,int def=0){
   auto box=new QComboBox;box->setObjectName(QStringLiteral("hudDraftControl_")+key);box->addItems(values);box->setCurrentIndex(val(j,key,def,0,values.size()-1));form->addRow(label,box);setTip(box,key);for(int i=0;i<values.size();++i)box->setItemData(i,hudtip::option(key,i),Qt::ToolTipRole);
   QObject::connect(box,&QComboBox::currentIndexChanged,&dialog,[&,key](int v){j[key]=v;requestPreview();});return box;
  };
  page(L("Вид","Layout"));
  choice("theme",L("Тема","Theme"),themes);
  auto layoutControl=choice("layout",L("Макет","Layout"),L("Полоса|Панель|Сетка|Мини|Полный|Одна строка","Strip|Side|Grid|Mini|Full|Single row").split('|'),dock?1:0);
  if(!dock){
   auto glass=choice("rowGlass",L("Стекло · эфирная строка","Glass · stream row"),L("Обычная тема|Ледяное стекло|Аметистовое стекло|Янтарное стекло","Classic theme|Ice glass|Amethyst glass|Amber glass").split('|'),0);
   auto glassBg=spin("rowGlassBg",L("Стекло · непрозрачность фона %","Glass · background opacity %"),55,0,100);
   auto glassEdge=spin("rowGlassEdge",L("Стекло · непрозрачность рамки %","Glass · border opacity %"),65,0,100);
   glassBg->setSuffix("%");glassEdge->setSuffix("%");
   glassBg->setToolTip(L("0% — полностью прозрачно, 100% — непрозрачный фон. Текст и графики не становятся прозрачнее.","0% fully clear, 100% opaque backdrop. Text and graphs remain opaque."));
   glassEdge->setToolTip(L("0% — без рамки и разделителей, 100% — яркая рамка. Фон управляется отдельно.","0% no rim or separators; 100% strong rim. Backdrop is independent."));
   auto glassNote=new QLabel(L("Стекло работает только в макете «Одна строка», для источника в сцене. Оно пропускает фон сцены, но не размывает его. Текст и графики остаются непрозрачными.","Glass applies only to the Single row scene source. It transmits the scene backdrop but does not blur it. Text and graphs stay opaque."));
   glassNote->setWordWrap(true);form->addRow(glassNote);
   auto syncGlass=[layoutControl,glass,glassBg,glassEdge]{const bool row=layoutControl->currentIndex()==5;glass->setEnabled(row);glassBg->setEnabled(row&&glass->currentIndex()>0);glassEdge->setEnabled(row&&glass->currentIndex()>0);};
   QObject::connect(layoutControl,&QComboBox::currentIndexChanged,&dialog,[syncGlass](int){syncGlass();});
   QObject::connect(glass,&QComboBox::currentIndexChanged,&dialog,[syncGlass](int){syncGlass();});syncGlass();
  }
  auto separateControl=check("separateCards",L("Старый вид (раздельные карточки)","Legacy style (separate cards)"),false);
  auto joinedNote=new QLabel(L("По умолчанию выбранные показатели объединены в компактную плашку и автоматически подбирают ширину. Старый вид сохраняет прежнюю геометрию, а «Одна строка» всегда остаётся единой.","By default selected metrics use one compact panel with automatically sized fields. Legacy style restores previous geometry; Single row always stays connected."));
  joinedNote->setWordWrap(true);form->addRow(joinedNote);
  auto rowHeight=spin("stripHeight",L("Строка · высота, px","Row height, px"),j.value("separateCards").toBool(false)?36:48,22,96);
  QObject::connect(separateControl,&QCheckBox::toggled,&dialog,[&,rowHeight](bool legacy){
   if(!j.contains("stripHeight")){
    rowHeight->blockSignals(true);rowHeight->setValue(legacy?36:48);rowHeight->blockSignals(false);
   }
  });
  auto fitNote=new QLabel(L("В компактной строке текст автоматически уменьшается, если высота мала; при необходимости сохраняется безопасный минимум. Высоту и размеры шрифта можно задать отдельно.","The compact row automatically fits text when height is constrained, preserving a safe minimum when necessary. Row height and font sizes remain separately adjustable."));
  fitNote->setWordWrap(true);form->addRow(fitNote);
  spin("density",L("Строка · ширина полей %","Row field width %"),100,60,160);
  spin("stripGap",L("Строка · промежуток","Row gap"),18,4,50);
  spin("stripPad",L("Строка · поля","Row padding"),12,4,60);
  check("tags",L("Строка · подписи","Row labels"),true);
  check("dividers",L("Строка · разделители","Row separators"),true);
  check("stripGraphs",L("Строка · мини-графики","Row mini graphs"),false);
  auto note=new QLabel(L("Параметры строки действуют в макете «Одна строка». Общие размеры ниже действуют во всех макетах.","Row settings apply to Single row. General sizes below apply to all layouts."));
  note->setWordWrap(true);form->addRow(note);
  spin("gap",L("Зазор","Gap"),6,0,32);spin("margin",L("Поля","Margins"),8,0,64);
  spin("width",L("Ширина","Width"),246,150,480);
  spin("leading",L("Доп. высота","Extra height"),0,0,48);
  spin("window",L("История, с","History, s"),60,30,300);
  spin("audioWindow",L("Звук, с","Audio, s"),20,10,30);
  check("plain",L("Только значения","Values only"));check("hideRecGroup",L("Скрывать все показатели записи, когда STOP","Hide all recording widgets when stopped"),false);
  if(!dock){
   choice("anchor",L("Угол экрана / положение","Screen corner / position"),
     L("Вручную (как раньше)|Верхний левый|Верхний правый|Нижний левый|Нижний правый","Manual (legacy)|Top left|Top right|Bottom left|Bottom right").split('|'),0);
   spin("insetX",L("Отступ по X, px","Horizontal inset, px"),24,0,500);
   spin("insetY",L("Отступ по Y, px","Vertical inset, px"),24,0,500);
   spin("scale",L("Масштаб %","Scale %"),100,50,300);
   auto note=new QLabel(L("Привязка использует размер холста OBS. Вручную — стандартное перемещение источника. Отступы применяются только при выборе угла.","Anchoring uses the OBS canvas. Manual positioning uses normal source transforms; insets apply to corners."));
   note->setWordWrap(true);form->addRow(note);
   check("hudVisible",L("Показывать HUD (с анимацией)","Show HUD (animated)"),true);
   check("auto",L("Только в эфире","Live only"));
   auto field=new QLineEdit(j.value("scenes").toString());form->addRow(L("Сцены через |","Scenes separated by |"),field);setTip(field,"scenes");
   QObject::connect(field,&QLineEdit::textChanged,&dialog,[&](QString t){j["scenes"]=t;requestPreview();});
  }else{
   check("privacy",L("Скрыть путь и ошибки","Privacy"),true);check("ampm","AM/PM");
   QStringList sources={""};
   if(obs_initialized())obs_enum_sources([](void*p,obs_source_t*s){
    if(obs_source_get_output_flags(s)&OBS_SOURCE_AUDIO)static_cast<QStringList*>(p)->append(obs_source_get_name(s));return true;
   },&sources);
   for(QString k:{"microphone","desktop"}){
    auto box=new QComboBox;box->addItems(sources);box->setCurrentText(j.value(k).toString());form->addRow(k,box);setTip(box,k);
    QObject::connect(box,&QComboBox::currentTextChanged,&dialog,[&,k](QString t){j[k]=t;requestPreview();});
   }
   spin("floor",L("Минимум кбит/с","Min kb/s"),3000,0,1000000);
   spin("jump",L("Потери за интервал","Drops per interval"),5,1,10000);
   spin("loss",L("Потери %","Loss %"),1,1);
   spin("load","CPU / GPU %",90,1);spin("disk",L("Диск GiB","Disk GiB"),10,1,9999);
  }
  page(L("Анимации","Animations"));
  if(!dock){
   auto effects=L("Без анимации|Плавная прозрачность|Сдвиг по горизонтали|Сдвиг по вертикали|Масштабирование|Шторка сбоку|Раскрытие из центра|Разворачивание по вертикали","None|Fade|Horizontal slide|Vertical slide|Zoom|Side wipe|Center reveal|Vertical unfold").split('|');
   choice("showAnimation",L("Появление HUD","Show HUD"),effects,1);
   choice("hideAnimation",L("Скрытие HUD","Hide HUD"),effects,1);
   spin("durationMs",L("Длительность, мс","Duration, ms"),550,100,2000);
   auto note=new QLabel(L("Эффекты работают при переключателе показа HUD, условиях эфира/сцен и в предпросмотре. Штатный глаз OBS скрывает сразу, для него используйте переходы показа/скрытия OBS.","Effects apply to Show HUD, Live only and scene conditions, and in preview. The OBS eye hides immediately; use OBS show/hide transitions for it."));
   note->setWordWrap(true);form->addRow(note);
  }
  choice("graphAnimation",L("Анимация графика","Graph animation"),
    L("Без анимации|Плавный сдвиг|Прорисовка|Плавное затухание","Static|Smooth scroll|Trace|Fade").split('|'),1);
  auto graphNote=new QLabel(L("График виден в карточках с числовой историей; в «Одной строке» включите мини-графики. «Меньше движения» и «Экономия» отключают движение.","Graphs appear in numeric widgets; enable row mini graphs in Single row. Reduce motion and Performance disable motion."));
  graphNote->setWordWrap(true);form->addRow(graphNote);
  if(!dock)choice("activeAnimation",L("Анимация активного HUD","Active HUD animation"),
    L("Выкл|Свечение верхней границы|Пульсирующая точка|Бегущий блик|Ритмичные сегменты","Off|Top-edge glow|Pulse dot|Traveling highlight|Rhythm segments").split('|'),0);
  page(L("Палитра","Palette"));
  for(QString k:{"bg","ink","edge","accent"}){
   auto b=new QPushButton(j.value(k).toString("Auto"));form->addRow(k,b);setTip(b,k);
   QObject::connect(b,&QPushButton::clicked,&dialog,[&,k,b]{
    auto c=QColorDialog::getColor(QColor(j.value(k).toString()),&dialog);
    if(c.isValid()){j[k]=c.name();b->setText(c.name());requestPreview();}
   });
   spin(k+"Alpha",k+" α",k=="bg"?86:k=="edge"?48:100);
  }
  spin("radius",L("Радиус","Radius"),13);spin("shadow",L("Тень","Shadow"),3,0,10);
  page(L("Шрифт","Fonts"));
  auto fontFile=new QPushButton("TTF / OTF");form->addRow(fontFile);setTip(fontFile,"ttf");
  QObject::connect(fontFile,&QPushButton::clicked,&dialog,[&]{
   auto path=QFileDialog::getOpenFileName(&dialog,"Font",{},"Fonts (*.ttf *.otf)");
   if(path.isEmpty())return;j["ttf"]=path;loadFont(j);
   if(!fonts.contains(path))QMessageBox::warning(&dialog,"Font",na());else rebuild();
  });
  check("mono",L("Моно по умолчанию","Default mono"),true);
  for(QString k:roles){
   auto box=new QFontComboBox;box->setCurrentFont(typeface(j,roles.indexOf(k),true));form->addRow(k,box);setTip(box,k+"Font");
   QObject::connect(box,&QFontComboBox::currentFontChanged,&dialog,[&,k](QFont f){j[k+"Font"]=f.family();requestPreview();});
   spin(k+"Size","px",k=="value"?21:k=="graph"?10:13,7,72);spin(k+"Weight","Weight",600,100,900);
   check(k+"Italic","Italic");spin(k+"Space","Tracking",0,-3,12);
  }
  page(L("Качество","Quality"));
  choice("quality","AA",L("Нет|Низкое|Среднее|Высокое|Максимум","Off|Low|Medium|High|Max").split('|'),2);
  check("smooth",L("Графики AA","Graph AA"),true);check("reduce",L("Меньше движения","Reduce motion"));
  check("eco",L("Экономия","Performance"));check("gray","Grayscale",true);
  choice("hint","Hinting",{"Default","None","Vertical","Full"});
  check("back",L("Подложка","Text background"));check("outline","Outline");check("textShadow","Shadow");spin("glow","Glow",0,0,5);
  form->addRow(new QLabel(L("Стекло без blur сцены. ClearType не гарантирован.","No scene blur. ClearType is platform dependent.")));
  if(tabs->count()>0)tabs->setCurrentIndex(qBound(0,previousTab,tabs->count()-1));requestPreview();
 };
 auto apply=[&](J obj){
  if(!obj.value("ttf").toString().isEmpty()&&QMessageBox::question(&dialog,"Font",L("Загрузить шрифт из файла? ","Load font file? ")+obj.value("ttf").toString(),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)obj.remove("ttf");
  loadFont(obj);j=obj;previewShowing=true;previewAnimation=0;previewFrom=1.;rebuild();
 };
 auto invalid=[&](const QString &error){
  QMessageBox::warning(&dialog,"JSON",L("Не удалось открыть пресет. Текущие настройки не изменены. ","Cannot open preset. Current settings are unchanged. ")+error);
 };
 auto read=[&](QString path){
  if(path.isEmpty())return;J obj;QString error;
  if(!hudpresets::read(path,obj,error)){invalid(error);return;}
  apply(obj);
 };
 auto write=[&](QString path){
  if(path.isEmpty())return;
  QSaveFile f(path);const auto bytes=QJsonDocument(hudpresets::exportCopy(j)).toJson();
  // Avoid partial saves; QFileDialog already asked before replacing a user file.
  if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit()){
   QMessageBox::warning(&dialog,"JSON",f.errorString());return;
  }
  QString key;
  if(!userRoot.isEmpty()&&QFileInfo(path).absolutePath()==QDir(userRoot).absolutePath())key=hudpresets::userKey(QFileInfo(path).fileName());
  refresh(key);
 };
 openButton=button(L("Открыть","Load"),[&]{
  const auto key=selection();if(key.isEmpty())return;
  if(key.startsWith("factory:")){J obj;QString error;if(hudpresets::builtin(key,obj,error))apply(obj);else invalid(error);}
  else{auto path=editableFile();if(path.isEmpty()){invalid(L("Файл недоступен","File unavailable"));refresh();return;}read(path);}
 });
 button("↓ JSON",[&]{read(QFileDialog::getOpenFileName(&dialog,"JSON",dir.path(),"JSON (*.json)"));});
 button("↑ JSON",[&]{
  const auto key=selection();QString suggested=key.startsWith("factory:")?key.mid(8)+"-copy.json":QStringLiteral("HUD-copy.json");
  write(QFileDialog::getSaveFileName(&dialog,L("Сохранить копию JSON","Save JSON copy"),dir.filePath(suggested),"JSON (*.json)"));
 });
 renameButton=button("✎",[&]{
  const auto path=editableFile();if(path.isEmpty())return;
  bool accepted=false;auto input=QInputDialog::getText(&dialog,"JSON",L("Новое имя пресета","New preset name"),QLineEdit::Normal,QFileInfo(path).completeBaseName(),&accepted);
  if(!accepted)return;if(editableFile()!=path){invalid(L("Файл изменился или недоступен","File changed or unavailable"));return;}const auto name=hudpresets::safeNewName(input);
  if(name.isEmpty()){invalid(L("Недопустимое имя файла","Invalid filename"));return;}
  if(name==QFileInfo(path).fileName())return;
  const auto dest=QDir(userRoot).filePath(name);
  if(QFileInfo::exists(dest)||QFileInfo(dest).isSymLink()||!QFile::rename(path,dest)){
   invalid(L("Файл не переименован (имя занято или нет доступа)","Rename failed (name exists or access denied)"));return;
  }
  refresh(hudpresets::userKey(name));
 });
 removeButton=button("−",[&]{
  const auto path=editableFile();if(path.isEmpty())return;
  if(QMessageBox::question(&dialog,"JSON",L("Удалить только пользовательский пресет ","Remove only user preset ")+QFileInfo(path).fileName()+"?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  // Recheck identity after the modal confirmation.
  if(editableFile()!=path||!QFile::remove(path)){invalid(L("Файл не удалён","File not removed"));return;}
  refresh();
 });
 button(L("Сброс","Reset"),[&]{j=J{};previewShowing=true;previewAnimation=0;previewFrom=1.;rebuild();});
 QObject::connect(presets,&QComboBox::currentIndexChanged,&dialog,[&](int){syncButtons();});
 refresh();
 rebuild();QTimer timer;timer.setTimerType(Qt::PreciseTimer);
 J previewCached;QImage previewBase;bool previewCacheValid=false;
 qint64 previewLastSample=-1,previewLastPaint=-1000;double previewRatio=0.;
 QSize lastViewport;double lastProgress=-1.;int lastZoom=-1,lastBackdrop=-1;bool lastCloseup=false;
 renderPreview=[&]{
  if(!dataHud||!previewScroll->isVisible())return;
  J demo=j;demo.remove("auto");demo.remove("scenes");demo.remove("hudVisible");
  const auto elapsed=dataHud->timer.isValid()?dataHud->timer.elapsed()-dataHud->last:1000;
  auto phase=qBound(0.,double(elapsed)/1000.,1.);
  const QSize viewport=previewScroll->viewport()->size();
  const int w=std::max(80,viewport.width()),h=std::max(80,viewport.height());
  const double ratio=dock?1.:val(j,"scale",100,50,300)/100.;
  const auto now=previewClock.elapsed();
  const bool transitioning=previewAnimation&&now-previewStart<previewDuration;
  const double progress=dock?1.:previewProgress();
  const bool repaintBase=!previewCacheValid||previewCached!=demo||previewRatio!=ratio||previewLastSample!=dataHud->last||
       (phase<1.&&now-previewLastPaint>=200&&!demo.value("eco").toBool()&&!demo.value("reduce").toBool());
  if(repaintBase&&(progress>0.||transitioning)){
   previewBase=draw(demo,dock,ratio,phase,true);previewCached=demo;previewRatio=ratio;
   previewLastSample=dataHud->last;previewLastPaint=now;previewCacheValid=true;
  }
  const auto image=previewBase;
  const bool overlayNeeded=!dock&&progress>=1.&&!transitioning&&hudActiveOverlayNeeded(demo)&&!image.isNull();
  const int zoomPercent=zoom->currentData().toInt();
  const bool closeup=dock||(focusPreview&&focusPreview->isChecked())||val(j,"anchor",0,0,4)==0;
  const int backdrop=previewBackdrop?previewBackdrop->currentIndex():0;
  if(!repaintBase&&!overlayNeeded&&!transitioning&&lastViewport==viewport&&lastProgress==progress&&lastZoom==zoomPercent&&lastCloseup==closeup&&lastBackdrop==backdrop)return;
  lastViewport=viewport;lastProgress=progress;lastZoom=zoomPercent;lastCloseup=closeup;lastBackdrop=backdrop;
  int viewW=w,viewH=h;double iw=0.,ih=0.,x=0.,y=0.;
  double canvasW=1920,canvasH=1080,fit=1.,ox=0.,oy=0.;
  if(!image.isNull()){
   if(closeup){
    // Fit WIDTH only. Tall HUD stays readable and scrolls, never squashed
    // into the visible viewport height. Wide rows can scroll horizontally.
    fit=zoomPercent?double(zoomPercent)/100.:std::clamp(double(std::max(1,w-16))/image.width(),.75,1.5);
    iw=image.width()*fit;ih=image.height()*fit;
    viewW=std::max(w,qCeil(iw)+16);viewH=std::max(h,qCeil(ih)+16);
    x=(viewW-iw)/2.;y=8.;
   }else{
    obs_video_info vi{};
    if(obs_initialized()&&obs_get_video_info(&vi)&&vi.base_width&&vi.base_height){canvasW=vi.base_width;canvasH=vi.base_height;}
    fit=std::min(w/canvasW,h/canvasH);iw=image.width()*fit;ih=image.height()*fit;
    ox=(w-canvasW*fit)/2;oy=(h-canvasH*fit)/2;
    const int a=val(j,"anchor",0,0,4);const double ex=val(j,"insetX",24,0,500)*fit,ey=val(j,"insetY",24,0,500)*fit;
    x=ox+((a==2||a==4)?canvasW*fit-iw-ex:ex);y=oy+((a==3||a==4)?canvasH*fit-ih-ey:ey);
   }
  }
  QImage view(viewW,viewH,QImage::Format_RGBA8888_Premultiplied);if(view.isNull())return;
  view.fill(QColor(backdrop==2?"#a3afbb":"#18212a"));QPainter painter(&view);painter.setRenderHint(QPainter::SmoothPixmapTransform);
  if(backdrop==1){for(int yy=0;yy<viewH;yy+=20)for(int xx=0;xx<viewW;xx+=20)painter.fillRect(xx,yy,20,20,QColor(((xx/20+yy/20)%2)?"#778594":"#b1bcc8"));}
  if(backdrop==3){QLinearGradient contrast(0,0,viewW,viewH);contrast.setColorAt(0,QColor("#141d34"));contrast.setColorAt(.32,QColor("#42685f"));contrast.setColorAt(.58,QColor("#c58343"));contrast.setColorAt(1,QColor("#27385c"));painter.fillRect(view.rect(),contrast);}
  if(!image.isNull()){
   if(!closeup){painter.setPen(QPen(QColor("#435364"),1));painter.drawRect(QRectF(ox,oy,canvasW*fit,canvasH*fit));}
   auto shown=progress>=1.?image:composeVisibility(image,previewAnimation,progress,val(j,"anchor",0,0,4));
   if(!shown.isNull())painter.drawImage(QRectF(x,y,iw,ih),shown);
   if(overlayNeeded){
    const int stripH=std::min(8,image.height());auto overlay=drawActiveOverlay(demo,image.width(),stripH,double(now%1200)/1200.);
    if(!overlay.isNull())painter.drawImage(QRectF(x,y,iw,stripH*fit),overlay);
   }
  }else{
   painter.setPen(QColor("#a8b7c5"));painter.drawText(view.rect(),Qt::AlignCenter,L("Нет выбранных показателей","No selected metrics"));
  }
  painter.end();
  preview->setPixmap(QPixmap::fromImage(view));preview->setFixedSize(view.size());
  timer.setInterval(transitioning?25:overlayNeeded?66:200);
 };
 QObject::connect(&timer,&QTimer::timeout,&dialog,[&]{renderPreview();});timer.start(100);
 requestPreview();
 dialog.resize(1040,780);
 const bool accepted=dialog.exec()==QDialog::Accepted;timer.stop();dialog.resized={};previewScroll->resized={};if(accepted){j["version"]=2;save(j);}
}




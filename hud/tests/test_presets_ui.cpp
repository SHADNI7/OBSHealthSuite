// Real editor/UI and preset helper integration test, with minimal mocked OBS
// config-path and enumeration API. Does not load or execute any plugin DLL.
#include <cstdlib>
#include <iostream>
#include <QTemporaryDir>
#include "plugin_ui.cpp"
static QString configRoot;
extern "C" char *obs_module_get_config_path(obs_module_t *,const char *) {
 if(configRoot.isEmpty())return nullptr;
 return ::strdup(configRoot.toUtf8().constData());
}
extern "C" void bfree(void *p){std::free(p);}
extern "C" bool obs_get_video_info(struct obs_video_info *){return false;}
extern "C" void obs_enum_sources(bool (*)(void *,obs_source_t *),void *){}
extern "C" uint32_t obs_source_get_output_flags(const obs_source_t *){return 0;}
extern "C" const char *obs_source_get_name(const obs_source_t *){return "";}
#define CHECK(x) do {if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";std::abort();}} while(0)
static void put(const QString &path,const QByteArray &bytes){QFile f(path);CHECK(f.open(QIODevice::WriteOnly));CHECK(f.write(bytes)==bytes.size());}
static QJsonObject fromFile(const QString &path){QFile f(path);CHECK(f.open(QIODevice::ReadOnly));return QJsonDocument::fromJson(f.readAll()).object();}
static QComboBox *presetBox(QDialog *d){
 for(auto box:d->findChildren<QComboBox*>())if(box->findData("factory:air")>=0)return box;
 CHECK(false);return nullptr;
}
static QPushButton *button(QDialog *d,const QString &label){
 for(auto b:d->findChildren<QPushButton*>())if(b->text()==label)return b;
 CHECK(false);return nullptr;
}
static J runEditor(J initial,const std::function<void(QDialog*,QComboBox*)> &action,bool dock=false){
 J saved;bool accepted=false;
 QTimer::singleShot(0,qApp,[&]{
  auto d=qobject_cast<QDialog*>(QApplication::activeModalWidget());CHECK(d);
  auto box=presetBox(d);CHECK(box);action(d,box);d->accept();
 });
 edit(nullptr,initial,dock,[&](J value){saved=value;accepted=true;});
 CHECK(accepted);return saved;
}
int main(int argc,char **argv){
 QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
 QApplication app(argc,argv);ru=false;dataHud=nullptr;
 QTimer::singleShot(40000,&app,[]{std::cerr<<"Fixture timed out\n";std::abort();});
 CHECK(argc>=2);
 const QString original=QString::fromLocal8Bit(argv[1]);
 const QStringList keys={"air","monitor","strip"};
 J current{{"version",2},{"layout",4},{"scale",175}};
 for(const auto &id:keys){
  QString error;J direct;const auto key="factory:"+id;
  CHECK(hudpresets::builtin(key,direct,error));
  CHECK(direct==fromFile(QDir(original).filePath(id+".json")));
  CHECK(hudpresets::filePath("",key).isEmpty());
  CHECK(hudpresets::filePath(QDir::currentPath(),key).isEmpty());
  CHECK(!hudpresets::userName(key).size());
  auto chosen=runEditor(current,[&](QDialog *d,QComboBox *box){
   CHECK(box->count()==3);CHECK(box->itemData(0).toString()=="factory:air");CHECK(box->itemData(1).toString()=="factory:monitor");CHECK(box->itemData(2).toString()=="factory:strip");
   box->setCurrentIndex(box->findData(key));CHECK(box->currentData()==key);
   CHECK(button(d,"Load")->isEnabled());CHECK(!button(d,"✎")->isEnabled());CHECK(!button(d,"−")->isEnabled());
   button(d,"Load")->click();
  });
  CHECK(chosen==direct);
 }
 QTemporaryDir temp;CHECK(temp.isValid());configRoot=temp.path();
 const auto userFile=QDir(configRoot).filePath("air.json");
 J user{{"version",2},{"layout",4},{"valueFont","DejaVu Sans"},{"scale",123}};
 put(userFile,QJsonDocument(user).toJson());
 put(QDir(configRoot).filePath("broken.json"),"{ malformed");
 QFile::link(userFile,QDir(configRoot).filePath("symlink.json"));
 CHECK(QFileInfo(QDir(configRoot).filePath("symlink.json")).isSymLink());
 CHECK(hudpresets::filePath(configRoot,"user:symlink.json").isEmpty());
 CHECK(hudpresets::filePath(configRoot,"user:../escape.json").isEmpty());
 CHECK(hudpresets::filePath(configRoot,"user:../air.json").isEmpty());
 CHECK(hudpresets::filePath(configRoot,"factory:air").isEmpty());
 CHECK(hudpresets::items(configRoot,false).size()==5);
 for(int i=0;i<2;++i){
  auto chosen=runEditor(current,[&](QDialog *d,QComboBox *box){
   CHECK(box->count()==5);CHECK(box->findData("factory:air")>=0&&box->findData("user:air.json")>=0);
   box->setCurrentIndex(box->findData("user:air.json"));
   CHECK(button(d,"Load")->isEnabled()&&button(d,"✎")->isEnabled()&&button(d,"−")->isEnabled());
   box->setCurrentIndex(box->findData("factory:air"));CHECK(!button(d,"✎")->isEnabled()&&!button(d,"−")->isEnabled());
   box->setCurrentIndex(box->findData("user:air.json"));button(d,"Load")->click();
  });
  CHECK(chosen==user);CHECK(fromFile(userFile)==user);
 }
 auto unchanged=runEditor(current,[&](QDialog *d,QComboBox *box){
  box->setCurrentIndex(box->findData("user:broken.json"));
  QTimer::singleShot(0,qApp,[]{auto msg=qobject_cast<QMessageBox*>(QApplication::activeModalWidget());CHECK(msg);msg->accept();});
  button(d,"Load")->click();
 });
 CHECK(unchanged==current);
 QString error;J untouched=current;
 for(auto bad:{QByteArray(),QByteArray("[]"),QByteArray("{}"),QByteArray("{x"),QByteArray("{\"version\":3,\"layout\":1}"),QByteArray("{\"version\":1.5,\"layout\":1}"),QByteArray("{\"version\":\"2\",\"layout\":1}"),QByteArray(1048577,' ')}) {
  CHECK(!hudpresets::parse(bad,untouched,error));CHECK(untouched==current);
 }
 CHECK(hudpresets::safeNewName(" CON ").isEmpty()&&hudpresets::safeNewName("../x").isEmpty());
 CHECK(hudpresets::safeNewName("Мой новый.json")=="Мой новый.json");
 J exportInitial{{"version",1},{"valueFont","DejaVu Sans"},{"ttf","C:/Example/TestFont.ttf"},{"layout",5}};
 const auto exportPath=QDir(configRoot).filePath("portable-copy.json");
 auto exported=runEditor(exportInitial,[&](QDialog *d,QComboBox *box){
  CHECK(box->currentData()=="factory:air");
  QTimer::singleShot(0,qApp,[&]{
   auto file=qobject_cast<QFileDialog*>(QApplication::activeModalWidget());CHECK(file);
   file->selectFile(exportPath);
   CHECK(QMetaObject::invokeMethod(file,"accept",Qt::DirectConnection));
  });
  button(d,"↑ JSON")->click();
  CHECK(QFileInfo::exists(exportPath));CHECK(box->findData("user:portable-copy.json")>=0);
  CHECK(box->currentData()=="user:portable-copy.json");
 });
 auto copy=fromFile(exportPath);CHECK(copy["valueFont"].toString()=="DejaVu Sans"&&!copy.contains("ttf")&&copy["version"].toInt()==2);
 CHECK(exported["ttf"].toString()==exportInitial["ttf"].toString()); // editing state not changed by export
 CHECK(fromFile(userFile)==user);
 for(bool language:{false,true})for(bool dock:{false,true}){
  ru=language;
  int fields=0,optionTips=0,listTips=0,buttonTips=0;
  bool gotTheme=false,gotLayout=false,gotShow=false,gotHide=false,gotGraph=false,gotActive=false;
  runEditor(current,[&](QDialog *d,QComboBox *preset){
   CHECK(!preset->toolTip().trimmed().isEmpty());
   auto *tabs=d->findChild<QTabWidget*>();CHECK(tabs&&tabs->count()>=5);
   for(int t=0;t<tabs->count();++t){
    tabs->setCurrentIndex(t);QApplication::processEvents();
    auto *page=tabs->widget(t);CHECK(page);
    if(auto *list=qobject_cast<QListWidget*>(page)){
     CHECK(!list->toolTip().trimmed().isEmpty());
     for(int i=0;i<list->count();++i){CHECK(!list->item(i)->toolTip().trimmed().isEmpty());++listTips;}
    }
    for(auto *form:page->findChildren<QFormLayout*>())for(int row=0;row<form->rowCount();++row){
     auto *item=form->itemAt(row,QFormLayout::FieldRole);
     if(!item)item=form->itemAt(row,QFormLayout::SpanningRole);
     auto *w=item?item->widget():nullptr;
     if(!w||qobject_cast<QLabel*>(w))continue;
     // Only direct actual form fields: Qt's private line edits, popup views
     // and spinbox arrow widgets are deliberately excluded.
     auto *label=qobject_cast<QLabel*>(form->labelForField(w));
     const auto name=label?label->text():QString{};
     if(w->toolTip().trimmed().isEmpty())std::cerr<<"Missing field tip: "<<name.toStdString()<<" class="<<w->metaObject()->className()<<"\n";
     CHECK(!w->toolTip().trimmed().isEmpty());if(label)CHECK(!label->toolTip().trimmed().isEmpty());++fields;
     auto *combo=qobject_cast<QComboBox*>(w);
     if(!combo||qobject_cast<QFontComboBox*>(combo))continue;
     if(name==L("Тема","Theme")){CHECK(combo->count()==20);gotTheme=true;}
     if(name==L("Макет","Layout")){CHECK(combo->count()==6);gotLayout=true;}
     if(name==L("Появление HUD","Show HUD")){CHECK(combo->count()==8);gotShow=true;}
     if(name==L("Скрытие HUD","Hide HUD")){CHECK(combo->count()==8);gotHide=true;}
     if(name==L("Анимация графика","Graph animation")){CHECK(combo->count()==4);gotGraph=true;}
     if(name==L("Анимация активного HUD","Active HUD animation")){CHECK(combo->count()==5);gotActive=true;}
     if(name=="microphone"||name=="desktop")continue; // live sources are enumeration data, not fixed setting values
     for(int i=0;i<combo->count();++i){
      auto tip=combo->itemData(i,Qt::ToolTipRole).toString();
      if(tip.isEmpty())std::cerr<<"Missing option tip "<<name.toStdString()<<" ["<<i<<"]\n";
      CHECK(!tip.trimmed().isEmpty());++optionTips;
     }
    }
   }
   for(auto *b:d->findChildren<QPushButton*>()){
    if(b->toolTip().trimmed().isEmpty())std::cerr<<"Missing direct button tip: "<<b->text().toStdString()<<"\n";
    CHECK(!b->toolTip().trimmed().isEmpty());++buttonTips;
   }
   CHECK(gotTheme&&gotLayout&&gotGraph);
   CHECK(gotActive==!dock&&gotShow==!dock&&gotHide==!dock);
   CHECK(fields>40&&optionTips>30&&listTips>=21&&buttonTips>=8);
  },dock);
  std::cout<<"PASS actual "<<(dock?"Dock":"Source")<<" dialog tips "<<(language?"RU":"EN")<<": "<<fields<<" fields, "<<optionTips<<" choice options, "<<listTips<<" metric items, "<<buttonTips<<" buttons\n";
 }
 // New grouped default and explicitly selectable legacy mode, plus
 // animation preview close-up that does not alter source settings.
 ru=true;J initial{{"version",2},{"layout",0}};
 auto result=runEditor(initial,[&](QDialog *d,QComboBox *){
  QCheckBox *legacy=nullptr,*focus=nullptr;
  for(auto b:d->findChildren<QCheckBox*>()){
   if(b->toolTip().startsWith(QString::fromUtf8("По умолчанию выключено: единый фон")))legacy=b;
   if(b->text()==QString::fromUtf8("Крупный план HUD"))focus=b;
  }
  CHECK(legacy&&focus&&!legacy->isChecked()&&!focus->isChecked());
  QSpinBox *height=nullptr;
  for(auto b:d->findChildren<QSpinBox*>())if(b->toolTip().startsWith(QString::fromUtf8("Высота строки в пикселях.")))height=b;
  CHECK(height&&height->value()==48);
  legacy->setChecked(true);CHECK(height->value()==36);
  legacy->setChecked(false);CHECK(height->value()==48);
  CHECK(!legacy->toolTip().isEmpty()&&!focus->toolTip().isEmpty());
  button(d,QString::fromUtf8("▶ Появление"))->click();
  CHECK(focus->isChecked());legacy->setChecked(true);
 });
 CHECK(result.value("separateCards").toBool()&&!result.contains("focusPreview")&&!result.contains("stripHeight"));
 std::cout<<"PASS compact legacy toggle, 48/36 dynamic default (not persisted), magnified animation preview\n";
 std::cout<<"PASS actual Qt editor: 3 immutable exact factory presets with no config path, read-only controls, selectable custom file and same-name built-in, reopen, symlink/traversal rejection, malformed load preservation, portable Save JSON copy with no TTF\n";
}

#include "favorites_ui.h"
#include <QApplication>
#include <QFontInfo>
#include <QFontDatabase>
#include <QImage>
#include <QCryptographicHash>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<10;++n)QApplication::processEvents();}
static bool matches(QWidget *w,const QString &family,int pt,const char* name){
 if(!w){std::cerr<<"missing "<<name<<"\n";return false;}QFontInfo f(w->font());
 if(f.family().compare(family,Qt::CaseInsensitive)||std::abs(f.pointSizeF()-pt)>.5){std::cerr<<name<<" actual "<<f.family().toStdString()<<" "<<f.pointSizeF()<<" expected "<<family.toStdString()<<" "<<pt<<"\n";return false;}return true;
}
static QByteArray ink(QWidget *w){
 auto im=w->grab().toImage().convertToFormat(QImage::Format_ARGB32);QColor bg=im.pixelColor(0,0);QRect bounds;
 for(int y=0;y<im.height();++y)for(int x=0;x<im.width();++x){auto p=im.pixelColor(x,y);if(p.alpha()>50&&(bg.alpha()<50||std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>55))bounds=bounds.united(QRect(x,y,1,1));}
 if(bounds.isEmpty())return {};
 QImage mask(bounds.size(),QImage::Format_Grayscale8);mask.fill(0);
 for(int y=0;y<bounds.height();++y)for(int x=0;x<bounds.width();++x){auto p=im.pixelColor(x+bounds.left(),y+bounds.top());mask.scanLine(y)[x]=(p.alpha()>50&&(bg.alpha()<50||std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>55))?255:0;}
 QByteArray data=QByteArray::number(mask.width())+"x"+QByteArray::number(mask.height())+":"+QByteArray(reinterpret_cast<const char*>(mask.constBits()),mask.sizeInBytes());return QCryptographicHash::hash(data,QCryptographicHash::Sha256);
}
int main(int argc,char **argv){
 QApplication a(argc,argv);
 const auto available=QFontDatabase::families();QStringList chosen;
 for(const auto *name:{"DejaVu Sans","DejaVu Sans Mono","Segoe UI","Consolas","Arial","Courier New"})if(available.contains(QLatin1String(name),Qt::CaseInsensitive)&&chosen.size()<2)chosen<<QLatin1String(name);
 for(const auto &name:available)if(chosen.size()<2&&!chosen.contains(name))chosen<<name;
 if(chosen.isEmpty())chosen<<QApplication::font().family();
 const auto hostFont=a.font();const auto hostPalette=a.palette();const QString hostile=QStringLiteral("QWidget,QLabel,QPushButton,QToolButton,QComboBox,QListWidget,QAbstractItemView{font-family: \"")+hostFont.family()+QStringLiteral("\";font-size:9pt;}");
 a.setStyleSheet(hostile);
 QWidget outside;QLabel external("External",&outside);outside.show();settle();const auto externalFont=external.font();
 DoctorDock dock;FavoritesDock favorites;dock.resize(730,1080);favorites.resize(320,400);dock.show();favorites.show();settle();
 Settings s;s.overviewEnabled=true;s.overviewMetrics=favoriteBit(0);s.favoriteMetrics=favoriteBit(0);s.compactMetrics=favoriteBit(0);s.controlsCollapsed=false;
 Sample sample;sample.values={{"fps",60.}};sample.elapsedMs=1000;
 QHash<int,QByteArray> previousMain,previousFav;QHash<int,QString> previousFamily;QByteArray sameFamily10,sameFavorite10;int comparisons=0;
 for(const auto &requested:chosen)for(int pt:{10,20})for(auto theme:{"cyan","light"}){
  s.fontFamily=requested;s.fontPointSize=pt;s.theme=theme;s.compact=true;
  dock.setSettings(s);favorites.setSettings(s);dock.updateView({sample},{},1000,10);favorites.updateSample(&sample,MetricAll);settle();
  const QString family=QFontInfo(ui_detail::resolvedDoctorFont(requested,pt)).family();
  auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");CHECK(grid&&grid->count()==1);auto *card=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(0)->widget());CHECK(card);
  auto *title=card->findChild<QLabel*>("metricTitle"),*value=card->findChild<QLabel*>("metricValue");
  auto *favName=favorites.findChild<QLabel*>("favoriteName"),*favValue=favorites.findChild<QLabel*>("favoriteValue");
  CHECK(matches(title,family,pt,"compact title")&&matches(value,family,pt+4,"compact value"));
  CHECK(matches(dock.findChild<QLabel*>("doctorTitle"),family,pt+4,"Dock title")&&matches(dock.findChild<QLabel*>("sectionTitle"),family,pt+1,"section title"));
  CHECK(matches(dock.findChild<QPushButton*>("doctorCompact"),family,pt,"compact mode button")&&matches(dock.findChild<QPushButton*>("doctorStart"),family,pt,"start button"));
  CHECK(matches(dock.findChild<QSpinBox*>("doctorFontSize"),family,pt,"font size spin"));
  CHECK(matches(favName,family,pt,"favorite name")&&matches(favValue,family,pt+1,"favorite value"));
  auto *tile=dock.findChild<QPushButton*>("overviewTile");CHECK(matches(tile,family,pt,"overview tile"));
  auto *combo=dock.findChild<QComboBox*>("doctorDuration");CHECK(matches(combo,family,pt,"duration"));
  combo->showPopup();settle();CHECK(matches(combo->view(),family,pt,"popup view"));combo->hidePopup();settle();
  auto *picker=dock.findChild<QWidget*>("doctorCompactOrderPicker");auto *favoritePicker=favorites.findChild<QWidget*>("favoritesOrderPicker");CHECK(picker&&favoritePicker);
  CHECK(matches(picker->findChild<QListWidget*>("metricOrderList"),family,pt,"compact list")&&matches(favoritePicker->findChild<QListWidget*>("metricOrderList"),family,pt,"favorite list"));
  // Real foreground pixels of same visible text at different sizes/families
  // must change, not merely widget font metadata.
  const auto mainInk=ink(title),favInk=ink(favName);CHECK(!mainInk.isEmpty()&&!favInk.isEmpty());
  if(QString(theme)=="cyan"){
   if(pt==10){sameFamily10=mainInk;sameFavorite10=favInk;}else{CHECK(mainInk!=sameFamily10&&favInk!=sameFavorite10);++comparisons;}
   if(previousFamily.contains(pt)&&previousFamily.value(pt)!=family){CHECK(mainInk!=previousMain.value(pt)&&favInk!=previousFav.value(pt));++comparisons;}
   previousFamily[pt]=family;previousMain[pt]=mainInk;previousFav[pt]=favInk;
  }
  s.compact=false;dock.setSettings(s);settle();CHECK(grid->count()==9);auto *expanded=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(0)->widget());CHECK(matches(expanded->findChild<QLabel*>("metricTitle"),family,pt+3,"expanded title")&&matches(expanded->findChild<QLabel*>("metricValue"),family,pt+7,"expanded value"));
  for(auto *l:expanded->findChildren<QLabel*>("metricSecondary"))if(l->isVisible())CHECK(matches(l,family,pt+2,"expanded secondary"));
  for(auto *w:expanded->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(w))CHECK(matches(g,family,pt,"graph"));
  CHECK(a.styleSheet()==hostile&&a.font()==hostFont&&a.palette()==hostPalette&&external.font()==externalFont);
 }
 s.fontFamily="Definitely missing Doctor test family";s.fontPointSize=10;s.compact=true;
 dock.setSettings(s);favorites.setSettings(s);settle();const auto fallback=QFontInfo(ui_detail::resolvedDoctorFont({},10)).family();
 CHECK(matches(favorites.findChild<QLabel*>("favoriteName"),fallback,10,"invalid direct favorites fallback"));
 // Narrow reordered views retain actual family/size and empty graph text.
 s.fontFamily=chosen.first();s.fontPointSize=20;s.compact=true;s.compactMetrics=favoriteBit(0)|favoriteBit(1);s.compactOrder=normalizeMetricOrder(QVector<int>{1,0});s.favoriteMetrics=s.compactMetrics;s.favoriteOrder=s.compactOrder;
 dock.resize(260,620);favorites.resize(260,380);dock.setSettings(s);favorites.setSettings(s);dock.updateView({sample},{},1000,10);favorites.updateSample(&sample,MetricAll);settle();
 const auto family=QFontInfo(ui_detail::resolvedDoctorFont(s.fontFamily,20)).family();
 auto *grid=dock.findChild<QGridLayout*>("doctorMetricGrid");auto *rows=favorites.findChild<QWidget*>("favoritesRows");CHECK(grid&&grid->count()==2&&rows&&rows->layout()->count()==2);
 CHECK(grid->itemAt(0)->widget()->property("doctorMetricKey").toString()==QString::fromLatin1(favoriteSpecs[1].key));
 CHECK(rows->layout()->itemAt(0)->widget()->property("metricKey").toString()==QString::fromLatin1(favoriteSpecs[1].key));
 auto *card=dynamic_cast<ui_detail::MetricCard*>(grid->itemAt(0)->widget());CHECK(matches(card->findChild<QLabel*>("metricTitle"),family,20,"reordered compact title"));
 for(auto *w:card->findChildren<QWidget*>())if(auto *g=dynamic_cast<ui_detail::SparkGraph*>(w)){CHECK(!g->hasValidData());auto e=g->emptyLabelLayout();CHECK(!e.text.isEmpty()&&e.safeRect.contains(e.inkRect)&&QFontInfo(e.font).family().compare(family,Qt::CaseInsensitive)==0);}
 auto *mainScroll=dock.findChild<QScrollArea*>("doctorMainScroll");auto *favScroll=favorites.findChild<QScrollArea*>();CHECK(mainScroll&&favScroll);if(mainScroll->widget()->width()>mainScroll->viewport()->width()+2||favScroll->widget()->width()>favScroll->viewport()->width()+2){std::cerr<<"narrow widths main "<<mainScroll->widget()->width()<<"/"<<mainScroll->viewport()->width()<<" favorites "<<favScroll->widget()->width()<<"/"<<favScroll->viewport()->width()<<" dock "<<dock.width()<<" favoritesDock "<<favorites.width()<<" family "<<family.toStdString()<<"\n";for(auto *w:mainScroll->widget()->findChildren<QWidget*>())if(w->isVisible()&&(w->minimumSizeHint().width()>220||w->minimumWidth()>220))std::cerr<<w->objectName().toStdString()<<" "<<w->metaObject()->className()<<" minhint "<<w->minimumSizeHint().width()<<" min "<<w->minimumWidth()<<" width "<<w->width()<<"\n";return 2;}
 CHECK(comparisons>=1);std::cout<<"PASS actual resolved main/favorites/overview/controls/popup/list fonts and foreground glyph change; hostile host unchanged, "<<comparisons<<" actual raster changes\n";
}

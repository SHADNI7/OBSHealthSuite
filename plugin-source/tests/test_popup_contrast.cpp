#include "ui.h"
#include <QApplication>
#include <QComboBox>
#include <QListView>
#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QPushButton>
#include <QToolButton>
#include <QStyleOptionComboBox>
#include <QPixmap>
#include <QImage>
#include <QHash>
#include <QDir>
#include <iostream>
using namespace doctor;
static double lum(QColor c){
 const auto linear=[](double s){return s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);};
 return .2126*linear(c.redF())+.7152*linear(c.greenF())+.0722*linear(c.blueF());
}
static double contrast(QColor a,QColor b){
 double x=lum(a),y=lum(b);if(x<y)std::swap(x,y);return (x+.05)/(y+.05);
}
static QRect physicalRect(QRect logical,const QImage &im){
 const double s=im.devicePixelRatio();
 return QRect(qCeil(logical.left()*s),qCeil(logical.top()*s),
              qFloor((logical.right()+1)*s)-qCeil(logical.left()*s),
              qFloor((logical.bottom()+1)*s)-qCeil(logical.top()*s)).intersected(im.rect());
}
struct RasterContrast{double peak=0;int ink=0;QColor background;};
static RasterContrast rasterContrast(const QImage &im,QRect logical,double minimum){
 const QRect r=physicalRect(logical,im);RasterContrast out;if(r.isEmpty())return out;
 QHash<QRgb,int> frequencies;
 for(int y=r.top();y<=r.bottom();++y)for(int x=r.left();x<=r.right();++x)++frequencies[im.pixel(x,y)];
 int most=0;QRgb bg=0;for(auto i=frequencies.cbegin();i!=frequencies.cend();++i)if(i.value()>most){most=i.value();bg=i.key();}
 out.background=QColor::fromRgba(bg);
 for(auto i=frequencies.cbegin();i!=frequencies.cend();++i){const double c=contrast(out.background,QColor::fromRgba(i.key()));out.peak=std::max(out.peak,c);if(c>=minimum)out.ink+=i.value();}
 return out;
}
static bool visibleInk(const QImage &im,QRect logical,double minimum,const QString &label,int required=5){
 const auto a=rasterContrast(im,logical,minimum);
 if(a.ink>=required)return true;
 std::cerr<<label.toStdString()<<" unreadable: bg "<<a.background.name().toStdString()<<", contrast "<<a.peak<<", contrasting ink pixels "<<a.ink<<" (need "<<required<<" at "<<minimum<<":1)\n";return false;
}
static void settle(){for(int n=0;n<6;++n)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);
 // An OBS-like hostile host: white foregrounds, dark controls, and a
 // separate white popup background. The light theme must not inherit
 // white item text or highlighted text from this application-wide style.
 QPalette host=app.palette();
 for(auto group:{QPalette::Active,QPalette::Inactive,QPalette::Disabled}){
  host.setColor(group,QPalette::Window,QColor("#22262B"));host.setColor(group,QPalette::Base,Qt::white);host.setColor(group,QPalette::Button,QColor("#33383D"));
  host.setColor(group,QPalette::WindowText,Qt::white);host.setColor(group,QPalette::Text,Qt::white);host.setColor(group,QPalette::ButtonText,Qt::white);host.setColor(group,QPalette::HighlightedText,Qt::white);host.setColor(group,QPalette::Highlight,Qt::white);
 }
 app.setPalette(host);
 const QString hostile="QComboBox { color: white; background: #33383D; } QComboBox QAbstractItemView, QComboBox QListView { background: white; color: white; selection-background-color: white; selection-color: white; } QPushButton { color:white; background:#33383D; }";
 app.setStyleSheet(hostile);
 QWidget outside;QComboBox external(&outside);external.addItems({"Host one","Host two"});external.resize(210,30);outside.resize(250,80);outside.show();settle();
 const QPalette externalBefore=external.palette();
 const QPalette hostBefore=app.palette();
 DoctorDock dock;dock.resize(730,1080);dock.show();settle();
 auto *appearance=dock.findChild<QToolButton*>("doctorAppearance");
 if(!appearance)return 1;
 appearance->click();settle();
 const char *names[]={"doctorDuration","doctorMode","doctorTheme","doctorFontFamily"};
 const char *buttonNames[]={"doctorStart","doctorStop","doctorReset","doctorExport","doctorCompact","doctorExpanded","doctorSave","doctorDefaults"};
 int rowsChecked=0,selectedRows=0,unselectedRows=0,disabledButtons=0,enabledButtons=0,arrows=0,popups=0;
 const QString screenshots=qEnvironmentVariable("DOCTOR_POPUP_SCREENSHOTS");
 if(!screenshots.isEmpty())QDir().mkpath(screenshots);
 for(const auto *theme:{"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"}){
  Settings settings;settings.theme=theme;settings.compact=true;dock.setSettings(settings);settle();
  for(const char *name:names){
   auto *combo=dock.findChild<QComboBox*>(name);if(!combo||!combo->isVisible()||combo->count()<1){std::cerr<<"missing combo "<<name<<"\n";return 2;}
   QStyleOptionComboBox option;option.initFrom(combo);option.editable=combo->isEditable();option.frame=combo->hasFrame();option.currentText=combo->currentText();
   QRect arrow=combo->style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxArrow,combo);
   const QRect arrowInner(arrow.center()-QPoint(6,5),QSize(13,11));
   if(!visibleInk(combo->grab().toImage(),arrowInner,3.0,QString(theme)+" "+name+" arrow"))return 3;
   ++arrows;
   combo->showPopup();settle();auto *view=combo->view();
   if(!view||!view->isVisible()||!view->viewport()->isVisible()){std::cerr<<"popup failed to open "<<name<<"\n";return 4;}
   const QModelIndex current=combo->model()->index(combo->currentIndex(),combo->modelColumn(),combo->rootModelIndex());
   view->setCurrentIndex(current);view->selectionModel()->select(current,QItemSelectionModel::ClearAndSelect);view->scrollTo(current);settle();
   const QImage im=view->viewport()->grab().toImage();
   int localSelected=0,localOther=0;
   for(int row=0;row<combo->count();++row){
    const auto index=combo->model()->index(row,combo->modelColumn(),combo->rootModelIndex());
    const QRect full=view->visualRect(index);
    const QRect item=full.intersected(view->viewport()->rect());
    if(item.isEmpty()||item.height()<full.height()-2)continue;
    // Inset from borders and restrict to the text zone so selection
    // borders/scrollbars cannot falsely pass as readable glyphs.
    const int textWidth=view->fontMetrics().horizontalAdvance(index.data().toString());
    const int w=std::min(item.width()-8,std::max(16,textWidth+12));
    const QRect textRect(item.left()+3,item.top()+2,w,std::max(1,item.height()-4));
    const bool selected=view->selectionModel()->isSelected(index);
    if(!visibleInk(im,textRect,4.5,QString(theme)+" "+name+" "+(selected?"selected ":"normal ")+index.data().toString()))return 5;
    ++rowsChecked;if(selected){++localSelected;++selectedRows;}else{++localOther;++unselectedRows;}
   }
   if(localSelected<1||(combo->count()>1&&localOther<1)){std::cerr<<theme<<" "<<name<<" selection/unselected row not visible; count "<<combo->count()<<" selected "<<localSelected<<" other "<<localOther<<"\n";return 6;}
   ++popups;
   if(!screenshots.isEmpty()&&QString(theme)=="light")im.save(screenshots+"/"+QString(name)+".png");
   combo->hidePopup();settle();
  }
  for(const auto *name:buttonNames){
   auto *button=dock.findChild<QPushButton*>(name);if(!button||!button->isVisible())continue;
   // Ignore the outer frame; count contrasting foreground in center text region.
   const int w=std::min(button->width()-8,button->fontMetrics().horizontalAdvance(button->text())+12);
   const QRect region((button->width()-w)/2,4,w,button->height()-8);
   const bool disabled=!button->isEnabled();
   if(!visibleInk(button->grab().toImage(),region,disabled?3.0:4.5,QString(theme)+" "+name+(disabled?" disabled":" enabled")))return 7;
   if(disabled)++disabledButtons;else ++enabledButtons;
  }
  // Formal observation locks both selectors, including their painted arrows.
  dock.setRunning(true);settle();
  for(const char *name:{"doctorDuration","doctorMode"}){
   auto *combo=dock.findChild<QComboBox*>(name);if(!combo||combo->isEnabled())return 8;
   QStyleOptionComboBox option;option.initFrom(combo);option.frame=combo->hasFrame();option.currentText=combo->currentText();
   QRect arrow=combo->style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxArrow,combo);
   if(!visibleInk(combo->grab().toImage(),QRect(arrow.center()-QPoint(6,5),QSize(13,11)),3.0,QString(theme)+" disabled arrow "+name))return 9;
   ++arrows;
  }
  dock.setRunning(false);settle();
  if(app.styleSheet()!=hostile||app.palette()!=hostBefore||external.palette()!=externalBefore){std::cerr<<"host appearance was modified\n";return 10;}
  std::cout<<theme<<" PASS real selected/unselected popup rows, enabled/disabled controls and arrows\n";
 }
 if(popups!=40||arrows!=60||selectedRows!=40||unselectedRows<18||enabledButtons<6||disabledButtons<6)return 11;
 std::cout<<"PASS "<<popups<<" actual popup openings; "<<rowsChecked<<" painted rows ("<<selectedRows<<" selected, "<<unselectedRows<<" unselected), "<<arrows<<" arrows, "<<enabledButtons<<" enabled/"<<disabledButtons<<" disabled buttons; ten themes; outside OBS host unchanged\n";
}

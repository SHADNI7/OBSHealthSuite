#include "ui.h"
#include <QApplication>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int n=0;n<12;++n)QApplication::processEvents();}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();settle();
 auto *main=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(main);
 auto *live=dock.findChild<QLabel*>("doctorLiveCaption");auto *section=dock.findChild<QToolButton*>("doctorCompactOptions");CHECK(live&&section&&section->text()==QString::fromUtf8("Компактный режим"));
 auto *appearance=dock.findChild<QToolButton*>("doctorAppearance"),*metric=dock.findChild<QToolButton*>("doctorMetricOptions"),*attention=dock.findChild<QToolButton*>("doctorAttentionOptions");CHECK(appearance&&metric&&attention);
 auto *exportButton=dock.findChild<QPushButton*>("doctorExport");auto *compact=dock.findChild<QPushButton*>("doctorCompact"),*expanded=dock.findChild<QPushButton*>("doctorExpanded");CHECK(exportButton&&compact&&expanded);
 Sample sample;sample.elapsedMs=1000;sample.values={{"fps",59.97},{"bitrate_kbps",6240.},{"system_cpu_pct",35.},{"system_gpu_pct",59.},{"mic_peak_dbfs",-6.5},{"system_net_down_mbps",81.}};
 dock.updateView({sample},{},1000,10);
 constexpr const char *themes[]={"cyan","graphite","light","blue","amber","violet","emerald","festive","obsidian","arctic"};
 int cases=0,buttons=0,combos=0,sectionRows=0;const QString out=qEnvironmentVariable("DOCTOR_CONTROL_BOUNDS_SCREENSHOTS");
 for(const auto *theme:themes)for(int w:{260,280,300,304,310,320,350,730})for(int pt:{10,13,16,20}){
  Settings s;s.controlsCollapsed=false;s.compact=true;s.overviewEnabled=false;s.theme=theme;s.fontPointSize=pt;dock.setSettings(s);dock.resize(w,1080);settle();
  CHECK(dock.width()==w&&main->widget()->width()<=main->viewport()->width()+2);
  CHECK(exportButton->text()==QString::fromUtf8("Экспорт отчёта")&&compact->text()==QString::fromUtf8("Компактный")&&expanded->text()==QString::fromUtf8("Расширенный")&&section->text()==QString::fromUtf8("Компактный режим"));
  if(!out.isEmpty()&&QString(theme)=="cyan"&&((w==304&&pt==10)||(w==310&&pt==13)||(w==260&&pt==20)))CHECK(dock.grab().save(out+QString("/Controls_%1px_%2pt.png").arg(w).arg(pt)));
  if(!appearance->isChecked())appearance->click();if(!metric->isChecked())metric->click();if(!attention->isChecked())attention->click();if(!section->isChecked())section->click();settle();
  CHECK(dock.width()==w&&main->widget()->width()<=main->viewport()->width()+2);
  // Actual styled content rectangle (not entire button). Focus and checked
  // bold state are covered; don't assume a hardcoded per-character width.
  for(auto *b:dock.findChildren<QPushButton*>())if(b->isVisible()&&!b->text().isEmpty()&&b->objectName()!="overviewTile"){
   QStyleOptionButton opt;opt.initFrom(b);opt.text=b->text();if(b->isChecked())opt.state|=QStyle::State_On;
   const QRect r=b->style()->subElementRect(QStyle::SE_PushButtonContents,&opt,b);const auto fm=QFontMetricsF(b->font());const int ink=ui_detail::controlInkWidth(b->font(),b->text());
   if(ink>r.width()+1||fm.height()>r.height()+2){std::cerr<<theme<<" "<<w<<" "<<pt<<" button "<<b->objectName().toStdString()<<" '"<<b->text().toStdString()<<"' ink="<<ink<<"x"<<fm.height()<<" contents="<<r.width()<<"x"<<r.height()<<" widget="<<b->width()<<"\n";return 2;}++buttons;
  }
  for(const char *id:{"doctorMode","doctorDuration","doctorTheme","doctorAttentionInterval"}){auto *b=dock.findChild<QComboBox*>(id);CHECK(b&&b->isVisible());QStyleOptionComboBox opt;opt.initFrom(b);opt.currentText=b->currentText();opt.editable=false;
   const auto r=b->style()->subControlRect(QStyle::CC_ComboBox,&opt,QStyle::SC_ComboBoxEditField,b);
   for(int n=0;n<b->count();++n){int ink=ui_detail::controlInkWidth(b->font(),b->itemText(n));if(ink>r.width()+1){std::cerr<<theme<<" "<<w<<" "<<pt<<" combo "<<id<<" '"<<b->itemText(n).toStdString()<<"' ink="<<ink<<" field="<<r.width()<<" widget="<<b->width()<<"\n";return 3;}++combos;}
  }
  CHECK(live->fontMetrics().horizontalAdvance(live->text())<=live->width()+1&&live->height()>=live->fontMetrics().height());
  auto *wrap=dynamic_cast<ui_detail::WrapSectionButton*>(section);CHECK(wrap&&section->height()+2>=wrap->heightForWidth(section->width()));if(ui_detail::controlInkWidth(section->font(),section->text())>wrap->textRoom(section->width()))++sectionRows;
  if(!out.isEmpty()&&QString(theme)=="cyan"&&w==260&&pt==20){main->ensureWidgetVisible(section);settle();CHECK(dock.grab().save(out+QString("/Controls_settings_%1px_%2pt.png").arg(w).arg(pt)));}
  // Common 304/10 should keep mode buttons on same row, and export must fit
  // without clipping (asymmetric columns allowed).
  if(w==304&&pt==10)CHECK(compact->mapTo(&dock,QPoint()).y()==expanded->mapTo(&dock,QPoint()).y());
  attention->click();metric->click();appearance->click();section->click();settle();++cases;
 }
 std::cout<<"PASS "<<cases<<" concrete layouts, "<<buttons<<" visible styled pushbutton text extents, "<<combos<<" combo option extents, "<<sectionRows<<" wrapped exact Compact mode captions; all ten themes, width260–730, 10–20pt, DPR "<<dock.devicePixelRatioF()<<"\n";
}

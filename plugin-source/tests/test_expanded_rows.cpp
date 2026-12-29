#include "ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1400);dock.show();
 QVector<Sample> samples;for(int n=0;n<40;++n){
  Sample s;s.elapsedMs=n*1000;s.values={{"fps",60.},{"frame_ms_avg",16.7},{"bitrate_kbps",6000.},{"render_lag_pct",.1},{"obs_cpu_pct",4.},{"gpu_3d_pct",25.},{"audio_sample_rate_hz",48000.},{"audio_buffer_ms",10.},{"mic_peak_dbfs",-12.4},{"mic_clip_events",0.},{"mic_clip_active",0.},{"disk_active_pct",23.},{"disk_read_mbps",42.5},{"disk_write_mbps",5.2},{"disk_queue_depth",.8},{"disk_latency_ms",2.4},{"ram_load_pct",64.},{"ram_available_gib",11.4},{"ram_total_gib",32.},{"ram_commit_total_gib",17.5},{"ram_commit_limit_gib",40.},{"ram_commit_pct",43.75},{"ram_page_reads_per_sec",2.},{"fps_01low",42.5},{"system_net_down_mbps",72.8},{"system_net_up_mbps",12.4}};samples<<s;
 }
 dock.updateView(samples,{},40000,10);QVector<ui_detail::MetricCard*> cards;for(auto *w:dock.findChildren<QWidget*>())if(auto *c=dynamic_cast<ui_detail::MetricCard*>(w))cards<<c;CHECK(cards.size()==9);
 auto *scroll=dock.findChild<QScrollArea*>("doctorMainScroll");auto *host=dock.findChild<QWidget*>("doctorMetricHost");
 Settings compact;dock.setSettings(compact);dock.resize(280,900);for(int pass=0;pass<4;++pass)QApplication::processEvents();
 std::array<QSize,9> baseline{};for(size_t n=0;n<size_t(cards.size());++n){baseline[n]=cards[n]->size();auto *card=cards[n];auto *header=card->compactDragHandle();auto *graph=card->graph();std::cout<<"280px fixed "<<card->property("doctorMetricKey").toString().toStdString()<<" "<<baseline[n].width()<<"x"<<baseline[n].height()<<" header="<<header->height()<<" graph="<<graph->height()<<" horizontal="<<card->isHorizontalCompact()<<"\n";auto *ratio=card->findChild<QLabel*>("metricFrameRatio");auto *spacer=card->findChild<QWidget*>("doctorCompactRatioSpacer");const int reserved=ratio&&ratio->isVisible()?ratio->height()+1:spacer&&spacer->isVisible()?spacer->height()+1:0;const auto intrinsic=card->compactIntrinsicHeights();CHECK(baseline[n].height()==header->height()+graph->height()+9+reserved&&graph->minimumHeight()==graph->maximumHeight()&&graph->height()==graph->compactIntrinsicPlotHeight()&&header->height()>=intrinsic.header&&reserved>=intrinsic.ratio);if(card->isHorizontalCompact())CHECK(intrinsic.header+intrinsic.plot+9<=72);if(card->isVisible()){CHECK(header->isVisible()&&header->focusPolicy()==Qt::StrongFocus&&!card->findChild<QPushButton*>("doctorCompactDragHandle")&&!card->findChild<QPushButton*>("doctorCardDragHandle"));const QRect headRect(header->mapTo(card,QPoint()),header->size()),graphRect(graph->mapTo(card,QPoint()),graph->size());CHECK(!headRect.intersects(graphRect)&&graph->minimumHeight()>=28&&graph->maximumHeight()==graph->minimumHeight()&&graph->height()==graph->minimumHeight());}}
 for(size_t n=1;n<baseline.size();++n)CHECK(baseline[n].height()==baseline[0].height());
 const auto checkBaseline=[&](){for(size_t n=0;n<size_t(cards.size());++n){if(std::abs(cards[n]->height()-baseline[n].height())>1||std::abs(cards[n]->width()-baseline[n].width())>1){std::cerr<<"baseline drift "<<n<<" "<<baseline[n].width()<<"x"<<baseline[n].height()<<" -> "<<cards[n]->width()<<"x"<<cards[n]->height()<<"\n";return false;}}return true;};
 for(int width:{730,280,260,730})for(int pt:{10,20}){
  Settings settings;settings.compact=false;settings.fontPointSize=pt;dock.setSettings(settings);dock.resize(width,1400);for(int pass=0;pass<4;++pass)QApplication::processEvents();
  CHECK(scroll->widget()->width()<=scroll->viewport()->width()+2);
  CHECK(dock.width()==width);
  CHECK(host->width()<=586);
  const int left=host->mapTo(scroll->widget(),QPoint(0,0)).x();
  const int right=scroll->widget()->width()-left-host->width();
  CHECK(std::abs(left-right)<=4);
  for(auto *card:cards){
   CHECK(card->width()<=290&&card->width()>=std::min(width-40,230));
   if(width==730)CHECK(card->width()>=285);
   if(width==280||width==260)CHECK(card->width()<=width-20);
   int rows=0;QRect previous;for(auto *l:card->findChildren<QLabel*>("metricSecondary"))if(l->isVisible()){
    ++rows;auto r=QRect(l->mapTo(card,QPoint(0,0)),l->size());CHECK(card->rect().contains(r));if(!previous.isNull())CHECK(r.top()-previous.bottom()>=2&&r.top()-previous.bottom()<=4);previous=r;
    CHECK(l->font().pointSize()==pt+2);
   }
   for(auto *l:card->findChildren<QLabel*>())if(l->isVisible()){
    QRect r(l->mapTo(card,QPoint(0,0)),l->size());CHECK(card->rect().contains(r));
    const auto needed=l->fontMetrics().boundingRect(QRect(0,0,l->width(),100000),Qt::TextWordWrap|Qt::TextWrapAnywhere,l->text()).height();
    if(needed>l->height()+2){std::cerr<<width<<"/"<<pt<<" "<<l->objectName().toStdString()<<" "<<l->text().toStdString()<<" size="<<l->width()<<"x"<<l->height()<<" need="<<needed<<"\n";return 2;}
   }
   auto *more=card->findChild<QToolButton*>("metricMore");auto *description=card->findChild<QLabel*>("metricDescription");auto *hint=card->findChild<QLabel*>("metricHint");
   CHECK(more&&description&&hint&&more->isVisible()&&!more->isChecked()&&!description->isVisible()&&!hint->isVisible());
   CHECK(!more->toolTip().isEmpty()&&!more->accessibleName().isEmpty());
   CHECK(card->findChild<QLabel*>("metricTitle")->font().pointSize()==pt+3);
   CHECK(card->findChild<QLabel*>("metricValue")->font().pointSize()==pt+7);
   // All visible top-level label/graph/secondary-host vertical gaps must
   // remain natural 4px spacing even if the outer row has equal height.
   QVector<QRect> blocks;
   for(auto *w:card->findChildren<QWidget*>(QString{},Qt::FindDirectChildrenOnly))if(w->isVisible())blocks<<w->geometry();
   std::sort(blocks.begin(),blocks.end(),[](QRect a,QRect b){return a.top()<b.top();});
   for(int n=1;n<blocks.size();++n){const int gap=blocks[n].top()-blocks[n-1].bottom()-1;if(gap>5||gap<0){std::cerr<<"layout gap "<<gap<<" card "<<card->width()<<"x"<<card->height()<<"\n";return 3;}}

   if(card==cards[6])CHECK(rows==4);
   if(card==cards[7])CHECK(rows==6);
   if(card==cards[8])CHECK(rows>=1);
  }
  const int diskClosed=cards[6]->height(),ramClosed=cards[7]->height();
  // Independently open all eight descriptions, verify measurement and
  // collapse back with no persistent geometry growth.
  for(auto *card:cards){
   const int closed=card->height();auto *more=card->findChild<QToolButton*>("metricMore");auto *desc=card->findChild<QLabel*>("metricDescription");
   more->click();for(int pass=0;pass<6;++pass)QApplication::processEvents();
   CHECK(more->isChecked()&&desc->isVisible()&&card->height()>closed);
   CHECK(card->rect().contains(QRect(desc->mapTo(card,QPoint(0,0)),desc->size())));
   const auto fm=desc->fontMetrics();CHECK(fm.boundingRect(QRect(0,0,desc->width(),100000),Qt::TextWordWrap,desc->text()).height()<=desc->height());
   more->click();for(int pass=0;pass<6;++pass)QApplication::processEvents();
   CHECK(!more->isChecked()&&!desc->isVisible()&&std::abs(card->height()-closed)<=1);
  }
  std::cout<<width<<"px "<<pt<<"pt disk "<<cards[6]->width()<<"x"<<diskClosed<<" RAM "<<cards[7]->width()<<"x"<<ramClosed<<" (descriptions collapsed; all disclosure cycles PASS)\n";
  if(argc>1&&width==730&&pt==10){
   const auto save=[&](const QString &file){auto img=host->grab().toImage();QRect disk(cards[6]->mapTo(host,QPoint(0,0)),cards[6]->size()),ram(cards[7]->mapTo(host,QPoint(0,0)),cards[7]->size());img.copy(disk.united(ram)).save(QString::fromLocal8Bit(argv[1])+file);};
   save("/expanded-disk-ram.png");
   auto *diskMore=cards[6]->findChild<QToolButton*>("metricMore");auto *ramMore=cards[7]->findChild<QToolButton*>("metricMore");
   diskMore->click();ramMore->click();for(int pass=0;pass<6;++pass)QApplication::processEvents();save("/expanded-disk-ram-open.png");
   diskMore->click();ramMore->click();for(int pass=0;pass<6;++pass)QApplication::processEvents();
  }
 }
 dock.setSettings(compact);dock.resize(280,900);for(int pass=0;pass<4;++pass)QApplication::processEvents();CHECK(checkBaseline());std::cout<<"compact baseline "<<baseline[0].width()<<"x"<<baseline[0].height()<<" -> "<<cards[0]->width()<<"x"<<cards[0]->height()<<"\n";for(auto *card:cards)for(auto *l:card->findChildren<QLabel*>("metricSecondary"))CHECK(!l->isVisible());
 std::cout<<"PASS 9-card expanded independently spaced rows, exact font sizes/geometry at 260/280/730 and 10/20pt; compact baseline preserved with <=1px tolerance, independent disclosure cycles\n";
}



#include "ui.h"
#include <QApplication>
#include <QPixmap>
#include <iostream>
using namespace doctor;
struct Ink{int first=-1,last=-1,rows=0,pixels=0;};
static Ink ink(const QImage &im){
 Ink result;const QColor bg=im.pixelColor(0,0);
 for(int y=0;y<im.height();++y){int row=0;for(int x=0;x<im.width();++x){const QColor p=im.pixelColor(x,y);
  if(p.alpha()>32&&(std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>45))++row;
 }if(row){if(result.first<0)result.first=y;result.last=y;++result.rows;result.pixels+=row;}}
 return result;
}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1400);dock.show();
 Sample sample;sample.elapsedMs=1000;sample.values={{"fps",60.},{"frame_ms_avg",16.7},{"bitrate_kbps",6000.},{"render_lag_pct",.1},{"obs_cpu_pct",4.},{"gpu_3d_pct",25.},{"audio_sample_rate_hz",48000.},{"audio_buffer_ms",10.},{"mic_peak_dbfs",-12.4},{"mic_clip_events",0.},{"mic_clip_active",0.},{"disk_active_pct",23.},{"disk_read_mbps",42.5},{"disk_write_mbps",5.2},{"disk_queue_depth",.8},{"disk_latency_ms",2.4},{"ram_load_pct",64.},{"ram_available_gib",11.4},{"ram_total_gib",32.},{"ram_commit_total_gib",17.5},{"ram_commit_limit_gib",40.},{"ram_commit_pct",43.75},{"ram_page_reads_per_sec",2.},{"fps_01low",42.5},{"system_net_down_mbps",72.8},{"system_net_up_mbps",12.4}};
 dock.updateView({sample},{},1000,10);
 QVector<ui_detail::MetricCard*> cards;for(auto *w:dock.findChildren<QWidget*>())if(auto *c=dynamic_cast<ui_detail::MetricCard*>(w))cards<<c;
 if(cards.size()!=9)return 1;
 int labels=0;
 for(const auto *theme:{"cyan","light"})for(int width:{730,280,260,730})for(int pt:{10,20}){
  Settings settings;settings.theme=theme;settings.compact=false;settings.fontPointSize=pt;dock.setSettings(settings);dock.resize(width,1400);
  for(int pass=0;pass<8;++pass)QApplication::processEvents();
  for(auto *card:cards){
   auto *more=card->findChild<QToolButton*>("metricMore");auto *desc=card->findChild<QLabel*>("metricDescription");
   if(!more||!desc||!more->isVisible()||more->isChecked()||desc->isVisible())return 3;
   // Compare *actual painted foreground pixels*, not just nominal bounding
   // rectangles. An identical QLabel with unconstrained ample height and
   // top alignment provides the expected first and last glyph rows.
   for(int opened=0;opened<2;++opened){
    if(opened){more->click();for(int pass=0;pass<8;++pass)QApplication::processEvents();if(!desc->isVisible())return 4;}
   for(auto *l:card->findChildren<QLabel*>())if(l->isVisible()&&!l->text().isEmpty()&&(!opened||l==desc)){
    QLabel ref(l->text(),l->parentWidget());ref.setObjectName(l->objectName());ref.setTextFormat(l->textFormat());ref.setWordWrap(l->wordWrap());ref.setAlignment(Qt::AlignLeft|Qt::AlignTop);
    ref.setMargin(l->margin());ref.setIndent(l->indent());ref.setContentsMargins(l->contentsMargins());ref.setFrameStyle(l->frameStyle());ref.setLineWidth(l->lineWidth());ref.setMidLineWidth(l->midLineWidth());ref.setFont(l->font());ref.setPalette(l->palette());ref.setStyleSheet(l->styleSheet());ref.ensurePolished();
    const int natural=ref.heightForWidth(l->width());ref.resize(l->width(),std::max(400,natural+40));
    const auto actual=l->grab().toImage(),expected=ref.grab().toImage();
    const Ink a=ink(actual),b=ink(expected);
    // Qt rasterization may vary a pixel at fractional DPR origin. Require
    // every line's ink span + foreground population to match within a tiny
    // tolerance, far smaller than a clipped text line.
    const double ratio=b.pixels?double(a.pixels)/b.pixels:0.;
    const bool match=a.first>=0&&b.first>=0&&std::abs(a.rows-b.rows)<=2&&std::abs((a.last-a.first)-(b.last-b.first))<=2&&ratio>=.97&&ratio<=1.03&&l->height()>=natural;
    if(!match){std::cerr<<"FAIL "<<theme<<" "<<width<<" "<<pt<<" "<<l->objectName().toStdString()<<" "<<l->width()<<"x"<<l->height()<<" reference HFW="<<natural<<" ink actual="<<a.first<<":"<<a.last<<" ("<<a.rows<<" rows,"<<a.pixels<<"px) expected="<<b.first<<":"<<b.last<<" ("<<b.rows<<" rows,"<<b.pixels<<"px), ratio="<<ratio<<" text="<<l->text().toStdString()<<"\n";return 2;}
    ++labels;
   }
    if(opened){more->click();for(int pass=0;pass<8;++pass)QApplication::processEvents();if(desc->isVisible())return 5;}
   }
  }
  std::cout<<theme<<" "<<width<<" "<<pt<<" all actual label glyph pixels match ample-height references\n";
 }
 std::cout<<"PASS "<<labels<<" painted labels; all 9 expanded cards incl opened explanations, dark/light, 260/280/730 widths, 10/20pt, repeated resize/font changes\n";
}

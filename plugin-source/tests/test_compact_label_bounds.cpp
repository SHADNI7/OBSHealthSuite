#include "ui.h"
#include <QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
struct Ink{int first=-1,last=-1,rows=0,pixels=0,left=-1,right=-1;};
static Ink ink(const QImage &im){Ink r;const QColor bg=im.pixelColor(0,0);for(int y=0;y<im.height();++y){int row=0;for(int x=0;x<im.width();++x){const QColor p=im.pixelColor(x,y);if(p.alpha()>32&&(std::abs(p.red()-bg.red())+std::abs(p.green()-bg.green())+std::abs(p.blue()-bg.blue())>45)){++row;if(r.left<0||x<r.left)r.left=x;r.right=std::max(r.right,x);}}if(row){if(r.first<0)r.first=y;r.last=y;++r.rows;r.pixels+=row;}}return r;}
static void settle(){for(int i=0;i<10;++i)QApplication::processEvents();}
static quint64 bit(const char *k){for(size_t n=0;n<favoriteSpecs.size();++n)if(QLatin1String(favoriteSpecs[n].key)==k)return favoriteBit(n);return 0;}
int main(int argc,char **argv){
 QApplication app(argc,argv);DoctorDock dock;dock.resize(730,1080);dock.show();Settings s;s.controlsCollapsed=true;s.compact=true;s.overviewEnabled=false;s.compactMetrics=0;
 const std::pair<const char*,double> fields[]={{"bitrate_kbps",1234567.},{"system_net_down_mbps",12345.67},{"system_net_up_mbps",98765.43},{"disk_read_mbps",54321.98},{"disk_write_mbps",1234.56},{"mic_peak_dbfs",-123.4},{"system_cpu_pct",99.9},{"ram_available_gib",12345.6},{"fps_01low",123.4},{"render_lag_pct",99.99}};
 Sample x;x.elapsedMs=1000;for(auto [k,v]:fields){const auto b=bit(k);if(b){s.compactMetrics|=b;x.values[k]=v;}}CHECK(s.compactMetrics!=0);
 const auto out=qEnvironmentVariable("DOCTOR_COMPACT_BOUNDS_SCREENSHOTS");int labels=0;
 for(const auto *theme:{"cyan","light","obsidian","arctic"})for(int width:{260,280,320,730})for(int pt:{10,13,16,20}){s.theme=theme;s.fontPointSize=pt;dock.setSettings(s);dock.resize(width,1080);dock.updateView({x},{},1000,10);settle();auto *main=dock.findChild<QScrollArea*>("doctorMainScroll");CHECK(dock.width()==width&&main->widget()->width()<=main->viewport()->width()+2);
  for(auto *w:dock.findChildren<QFrame*>("doctorMetric"))if(w->isVisible()){auto *card=dynamic_cast<ui_detail::MetricCard*>(w);CHECK(card&&card->isCompact());const auto key=card->property("doctorMetricKey").toString();for(auto *l:{card->findChild<QLabel*>("metricTitle"),card->findChild<QLabel*>("metricValue")}){CHECK(l&&l->isVisible()&&!l->text().isEmpty());if(l->objectName()=="metricValue"){QString normalized=l->text();normalized.replace(QChar::fromLatin1('\n'),QChar::fromLatin1(' '));CHECK(normalized==ui_detail::number(&x,key));if(l->text().contains(QChar::fromLatin1('\n'))){const auto *sp=ui_detail::spec(key);CHECK(sp&&*sp->unit);const QString unit=QString::fromUtf8(sp->unit);CHECK(l->text().section(QChar::fromLatin1('\n'),-1)==unit);CHECK(l->fontMetrics().horizontalAdvance(unit)<=l->contentsRect().width());}}const QRect rect(l->mapTo(card,QPoint()),l->size());CHECK(card->rect().contains(rect));
   QLabel ref(l->text(),l->parentWidget());ref.setObjectName(l->objectName());ref.setTextFormat(l->textFormat());ref.setWordWrap(l->wordWrap());ref.setAlignment(card->isHorizontalCompact()?l->alignment():((l->alignment()&(Qt::AlignLeft|Qt::AlignRight|Qt::AlignHCenter))|Qt::AlignTop));ref.setMargin(l->margin());ref.setIndent(l->indent());ref.setContentsMargins(l->contentsMargins());ref.setFrameStyle(l->frameStyle());ref.setLineWidth(l->lineWidth());ref.setMidLineWidth(l->midLineWidth());ref.setFont(l->font());ref.setPalette(l->palette());ref.setStyleSheet(l->styleSheet());ref.ensurePolished();
   const int rw=card->isHorizontalCompact()?l->width()+80:l->width();ref.resize(rw,card->isHorizontalCompact()?l->height():std::max(400,ref.heightForWidth(rw)+80));const auto actual=l->grab().toImage(),expected=ref.grab().toImage();const auto a=ink(actual),b=ink(expected);const double ratio=b.pixels?double(a.pixels)/b.pixels:0.;const bool match=a.first>=0&&b.first>=0&&std::abs(a.rows-b.rows)<=2&&std::abs((a.last-a.first)-(b.last-b.first))<=2&&ratio>=.95&&ratio<=1.05&&a.right<actual.width()-1;
   if(!match){std::cerr<<theme<<"/"<<width<<"/"<<pt<<" "<<key.toStdString()<<" "<<l->objectName().toStdString()<<" text="<<l->text().toStdString()<<" actual="<<l->width()<<"x"<<l->height()<<" ink="<<a.pixels<<" vs "<<b.pixels<<" ratio="<<ratio<<" right="<<a.right<<"\n";return 2;}++labels;
  }}
  if(!out.isEmpty()&&QString(theme)=="cyan"&&width==280&&pt==20)CHECK(dock.grab().save(out+"/UI-compact-unit-bounds-narrow.png")); if(!out.isEmpty()&&QString(theme)=="cyan"&&width==260&&pt==20)CHECK(dock.grab().save(out+"/UI-compact-unit-bounds-260.png")); if(!out.isEmpty()&&QString(theme)=="cyan"&&width==730&&pt==10)CHECK(dock.grab().save(out+"/UI-compact-unit-bounds-normal.png"));
 }
 std::cout<<"PASS "<<labels<<" actual compact label glyph raster comparisons; full number+unit preserved/right-edge inset, 260/280/320/730 widths, 10/13/16/20pt, four representative palettes, no oversized scroll body. No OBS.\n";
}






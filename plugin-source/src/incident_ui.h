#pragma once
#include "incident.h"
#include "graph_curve.h"
#include <QtGui/QPainter>
#include <QtGui/QTextLayout>
#include <QtGui/QResizeEvent>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QFrame>

namespace doctor {
// A plain, exact text label which also wraps an unbroken numeric token. QLabel
// WordWrap alone cannot break a long counter. Use QTextLayout for both measuring
// and drawing so large fonts and narrow dock widths never disagree with layout.
class IncidentWrapLabel final:public QLabel {
 qreal measure(int width,QPainter *p=nullptr)const{
  const qreal w=std::max(1,width-4);QTextLayout layout(text(),font());QTextOption opt;opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);opt.setAlignment(alignment()&Qt::AlignHorizontal_Mask);layout.setTextOption(opt);qreal y=0;
  layout.beginLayout();for(;;){auto line=layout.createLine();if(!line.isValid())break;line.setLineWidth(w);line.setPosition(QPointF(0,y));y+=line.height();}layout.endLayout();if(p){p->setPen(palette().color(foregroundRole()));layout.draw(p,QPointF(2,2));}return std::max(y,QFontMetricsF(font()).height())+4;
 }
public:
 explicit IncidentWrapLabel(const QString &text,QWidget *parent=nullptr):QLabel(text,parent){setTextFormat(Qt::PlainText);setWordWrap(true);QSizePolicy policy(QSizePolicy::Ignored,QSizePolicy::Preferred);policy.setHeightForWidth(true);setSizePolicy(policy);}
 int heightForWidth(int w)const override{return qCeil(measure(w));}
 QSize sizeHint()const override{const int w=std::min(500,qCeil(QFontMetricsF(font()).horizontalAdvance(text()))+4);return {w,heightForWidth(w)};}
 QSize minimumSizeHint()const override{return {0,qCeil(QFontMetricsF(font()).height())+4};}
protected:
 void paintEvent(QPaintEvent *)override{QPainter p(this);p.setRenderHint(QPainter::TextAntialiasing);measure(width(),&p);}
};
class IncidentGraph final:public QWidget {
 IncidentSnapshot snap_;size_t selected_=0;
 double maximum(int *count=nullptr)const{double m=0.;int n=0;const QString key=QString::fromLatin1(incidentMetrics[selected_].key);for(const auto &s:snap_.samples){const auto v=doctor::metric(s,key);if(v&&*v>=0){m=std::max(m,*v);++n;}}if(count)*count=n;const bool percent=QString::fromUtf8(incidentMetrics[selected_].unit)==QStringLiteral("%");if(percent)return std::max(100.,m);return std::max(1.,m<=std::numeric_limits<double>::max()/1.08?m*1.08:m);}
 QString graphTitle()const{return QString::fromUtf8(incidentMetrics[selected_].name)+QStringLiteral(" · ")+QString::fromUtf8(incidentMetrics[selected_].unit);}
 QFont axisFont()const{auto f=font();if(f.pointSizeF()>0)f.setPointSizeF(std::max(9.,f.pointSizeF()-1.5));return f;}
 int titleHeight(int w)const{QFontMetrics fm(font());return std::max(fm.height(),fm.boundingRect(QRect(0,0,std::max(1,w-16),10000),Qt::TextWordWrap|Qt::TextWrapAnywhere,graphTitle()).height())+4;}
 void fitHeight(){const int needed=std::max(190,titleHeight(width())+2*QFontMetrics(axisFont()).height()+75);if(minimumHeight()!=needed)setMinimumHeight(needed);}
 QString tickText(double v)const{return QLocale().toString(v,v>=100000.?'g':'f',v>=100000.?4:v<10.?1:0);}
public:
 struct AxisLabel{QRectF rect;QString text;};
 struct AxisLayout{QRectF title,plot;QVector<AxisLabel> y,x;QFont font;};
 AxisLayout axisLayout()const{
  AxisLayout a;a.font=axisFont();const QFontMetrics fm(a.font);const int th=titleHeight(width());a.title=QRectF(8,3,std::max(0,width()-16),th);
  QStringList labels;int maxw=0;const double max=maximum();for(int i=0;i<=4;++i){const auto label=tickText(max*(double(i)/4.));labels.append(label);maxw=std::max(maxw,fm.horizontalAdvance(label));}
  const int left=std::max(36,maxw+12),right=10,top=th+fm.height()/2+8,bottom=fm.height()+11;a.plot=QRectF(left,top,width()-left-right,height()-top-bottom);if(a.plot.width()<20||a.plot.height()<25)return a;
  for(int i=0;i<=4;++i){const double y=a.plot.bottom()-a.plot.height()*i/4.;a.y.append({QRectF(3,y-fm.height()/2.-1,left-8,fm.height()+2),labels[i]});}
  auto labelRect=[&](int i,QString label){const auto px=a.plot.left()+a.plot.width()*i/5.;const auto tw=fm.horizontalAdvance(label)+6;return AxisLabel{QRectF(std::clamp(px-tw/2.,1.,std::max(1.,double(width()-tw-1))),a.plot.bottom()+4,tw,fm.height()+2),label};};
  auto first=labelRect(0,QStringLiteral("−5 мин")),last=labelRect(5,QString::fromUtf8("Сбой"));if(first.rect.intersects(last.rect))first=labelRect(0,QStringLiteral("−5м"));if(!first.rect.intersects(last.rect))a.x.append(first);for(int i:{2,4}){auto q=labelRect(i,QStringLiteral("−%1 мин").arg(5-i));if(!q.rect.intersects(last.rect)&&std::none_of(a.x.begin(),a.x.end(),[&](const auto& v){return q.rect.intersects(v.rect);}))a.x.append(q);}a.x.append(last);return a;
 }
 IncidentGraph(IncidentSnapshot snapshot,QWidget *parent=nullptr):QWidget(parent),snap_(std::move(snapshot)){setMinimumHeight(190);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);setObjectName("incidentGraph");}
 void setMetric(int n){if(n<0||size_t(n)>=incidentMetrics.size())return;selected_=size_t(n);fitHeight();update();}
 QString currentSummary()const{
  const auto &m=incidentMetrics[selected_];const auto key=QString::fromLatin1(m.key);
  for(auto it=snap_.samples.crbegin();it!=snap_.samples.crend();++it){const auto v=doctor::metric(*it,key);if(v&&*v>=0){const auto at=snap_.utc.addMSecs(it->elapsedMs-snap_.elapsedMs).toLocalTime().toString("HH:mm:ss.zzz");return QString::fromUtf8("Последнее измерение: %1 %2 · %3").arg(QLocale().toString(*v,'f',2),QString::fromUtf8(m.unit),at);}}return QString::fromUtf8("Нет измерений этого показателя в сохранённом интервале.");
 }
protected:
 void resizeEvent(QResizeEvent *e)override{QWidget::resizeEvent(e);fitHeight();}
 void changeEvent(QEvent *e)override{QWidget::changeEvent(e);if(e->type()==QEvent::FontChange)fitHeight();}
 void paintEvent(QPaintEvent *)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const auto pal=palette();const auto text=pal.color(QPalette::WindowText);const auto base=pal.color(QPalette::Base);auto grid=text;grid.setAlpha(45);p.fillRect(rect(),base);
  const auto a=axisLayout();const auto box=a.plot;p.setFont(font());p.setPen(text);p.drawText(a.title,Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWordWrap|Qt::TextWrapAnywhere,graphTitle());if(box.width()<20||box.height()<25)return;
  int count=0;const double max=maximum(&count);const QString key=QString::fromLatin1(incidentMetrics[selected_].key);const auto x=[&](qint64 ms){return box.right()+box.width()*double(static_cast<long double>(ms)-snap_.elapsedMs)/double(incidentWindowMs);};const auto y=[&](double v){return box.bottom()-box.height()*std::clamp(v/max,0.,1.);};
  p.setFont(a.font);for(int i=0;i<a.y.size();++i){const auto py=box.bottom()-box.height()*i/4.;p.setPen(grid);p.drawLine(QPointF(box.left(),py),QPointF(box.right(),py));p.setPen(text);p.drawText(a.y[i].rect,Qt::AlignRight|Qt::AlignVCenter,a.y[i].text);}
  for(int i=0;i<=5;++i){const auto px=box.left()+box.width()*i/5.;p.setPen(grid);p.drawLine(QPointF(px,box.top()),QPointF(px,box.bottom()));}p.setPen(text);for(const auto &l:a.x)p.drawText(l.rect,Qt::AlignCenter,l.text);
  // Visual smoothing only between adjacent valid real samples less than 2.5 seconds apart. Exact sample markers remain.
  p.save();p.setClipRect(box.adjusted(-2,-2,2,2));const auto ink=pal.color(QPalette::Highlight);p.setPen(QPen(ink,2.1,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));QVector<QPointF> run; qint64 priorMs=0; auto flush=[&]{if(run.isEmpty())return;if(run.size()>1)p.drawPath(ui_detail::smoothGraphPath(run));p.drawPoints(run.data(),run.size());run.clear();};
  for(const auto &s:snap_.samples){const auto v=doctor::metric(s,key);if(!v||*v<0){flush();continue;}if(!run.isEmpty()&&(s.elapsedMs<=priorMs||static_cast<long double>(s.elapsedMs)-static_cast<long double>(priorMs)>incidentGapMs))flush();run.append(QPointF(x(s.elapsedMs),y(*v)));priorMs=s.elapsedMs;}flush();
  p.setPen(QPen(QColor(210,82,70),1.5,Qt::DashLine));p.drawLine(box.topRight(),box.bottomRight());p.restore();if(!count){p.setPen(text);p.drawText(box,Qt::AlignCenter|Qt::TextWordWrap,QString::fromUtf8("Нет данных"));}
 }
};
inline QDialog *showIncidentDialog(QWidget *parent,const IncidentSnapshot &snapshot){
 auto *dialog=new QDialog(parent);dialog->setObjectName("streamIncidentDialog");dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setModal(false);dialog->setWindowTitle(snapshot.title+QStringLiteral(" · OBS Stability Doctor"));dialog->resize(620,560);
 auto *layout=new QVBoxLayout(dialog);layout->setContentsMargins(14,12,14,12);layout->setSpacing(8);
 auto *title=new IncidentWrapLabel(snapshot.title,dialog);QFont bold=title->font();bold.setBold(true);bold.setPointSizeF(bold.pointSizeF()+2);title->setFont(bold);layout->addWidget(title);
 auto *scroll=new QScrollArea(dialog);scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);scroll->setFrameShape(QFrame::NoFrame);auto *body=new QWidget;body->setMinimumWidth(0);auto *form=new QVBoxLayout(body);form->setContentsMargins(1,1,1,1);form->setSpacing(8);
 auto label=[&](const QString &str){auto *l=new QLabel(str,body);l->setTextFormat(Qt::PlainText);l->setWordWrap(true);l->setTextInteractionFlags(Qt::TextSelectableByMouse);form->addWidget(l);return l;};
 label(QString::fromUtf8("Событие: %1 · %2").arg(snapshot.utc.toLocalTime().toString("dd.MM.yyyy HH:mm:ss.zzz"),snapshot.reconnect?QString::fromUtf8("переподключение"):QStringLiteral("OBS: %1").arg(snapshot.code)));
 label(snapshot.reason);label(snapshot.cause);label(QString::fromUtf8("Рекомендации: ")+snapshot.actions);
 label(QString::fromUtf8("Последние 5 минут до события · %1 измерений. Пробелы означают отсутствие данных.").arg(snapshot.samples.size()));
 auto *combo=new QComboBox(body);combo->setObjectName("incidentMetric");combo->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);combo->setMinimumContentsLength(4);for(const auto &m:incidentMetrics)combo->addItem(QString::fromUtf8(m.name));form->addWidget(combo);
 auto *graph=new IncidentGraph(snapshot,body);form->addWidget(graph,1);auto *summary=new IncidentWrapLabel(graph->currentSummary(),body);summary->setObjectName("incidentSummary");summary->setToolTip(summary->text());form->addWidget(summary);combo->setToolTip(combo->currentText());
 QObject::connect(combo,qOverload<int>(&QComboBox::currentIndexChanged),graph,[graph,summary,combo](int i){graph->setMetric(i);summary->setText(graph->currentSummary());summary->setToolTip(summary->text());combo->setToolTip(combo->currentText());summary->updateGeometry();});
 label(QString::fromUtf8("Данные сохранены в памяти. Если OBS полностью аварийно закроется, это окно не может появиться."));
 scroll->setWidget(body);layout->addWidget(scroll,1);
 auto *close=new QPushButton(QString::fromUtf8("Закрыть"),dialog);QObject::connect(close,&QPushButton::clicked,dialog,&QDialog::close);auto *buttons=new QHBoxLayout;buttons->addStretch();buttons->addWidget(close);layout->addLayout(buttons);
 dialog->show();return dialog;
}
}


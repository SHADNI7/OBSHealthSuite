#include "ui.h"
#include <QtWidgets/QApplication>
#include <iostream>
using namespace doctor;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static void settle(){for(int i=0;i<12;++i)QApplication::processEvents();}
static Sample sample(qint64 ms,std::optional<double> fps){Sample s;s.elapsedMs=ms;s.values["fps"]=fps?QJsonValue(*fps):QJsonValue(QJsonValue::Null);return s;}
int main(int argc,char **argv){
 QApplication app(argc,argv);ui_detail::SparkGraph graph(QColor("#65E2C8"));graph.resize(500,40);graph.show();
 QVector<Sample> samples={sample(0,60.),sample(1000,45.),sample(2000,58.),sample(3000,{}),sample(4000,52.),sample(8000,57.),sample(9000,38.),sample(10000,61.),sample(10000,42.),sample(11000,50.),sample(7000,49.),sample(12000,60.)};
 graph.setSeries(samples,QStringLiteral("fps"));settle();CHECK(graph.count()==12&&graph.hasValidData()&&graph.minimumHeight()==graph.compactIntrinsicPlotHeight()&&graph.maximumHeight()==graph.minimumHeight()&&graph.height()==graph.minimumHeight()&&graph.height()>=28);
 const auto trace=graph.visualTrace();CHECK(trace.hasLatest&&trace.isolated.size()==3);int moves=0,cubics=0,lines=0;QPointF previous;
 for(int i=0;i<trace.path.elementCount();++i){const auto e=trace.path.elementAt(i);if(e.type==QPainterPath::MoveToElement){++moves;previous=QPointF(e.x,e.y);}else if(e.type==QPainterPath::CurveToElement){CHECK(i+2<trace.path.elementCount());const auto c1=e,c2=trace.path.elementAt(i+1),end=trace.path.elementAt(i+2);CHECK(c1.x>=previous.x()&&c2.x>=c1.x&&end.x>=c2.x);const auto lo=std::min(previous.y(),end.y),hi=std::max(previous.y(),end.y);CHECK(c1.y>=lo-1e-8&&c1.y<=hi+1e-8&&c2.y>=lo-1e-8&&c2.y<=hi+1e-8);previous=QPointF(end.x,end.y);++cubics;i+=2;}else if(e.type==QPainterPath::LineToElement)++lines;}
 CHECK(moves==3&&cubics==5&&lines==0); // invalid, >3500ms, duplicate, nonmonotone split runs
 CHECK(trace.latest.x()==graph.width()-3&&trace.latest==trace.isolated.last());
 const qreal x4=3.+(graph.width()-6.)*(4000./12000.);CHECK(graph.nearestSampleAt(x4)==4000);qint64 inspected=-1;bool wasLocked=false;graph.onInspect=[&](ui_detail::SparkGraph*,qint64 ms,QPoint,bool lock){wasLocked=lock;inspected=ms;};
 const auto local=QPointF(x4,graph.height()/2.);QMouseEvent click(QEvent::MouseButtonPress,local,QPointF(graph.mapToGlobal(local.toPoint())),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(&graph,&click);CHECK(inspected==4000&&wasLocked);graph.setInspection(4000,true);CHECK(graph.inspectionTime()==4000&&graph.count()==12);
 graph.setSeries({sample(0,{}),sample(1000,{}),sample(2000,{})},"fps");CHECK(!graph.visualTrace().hasLatest&&graph.visualTrace().path.isEmpty()&&graph.visualTrace().isolated.isEmpty());graph.setCompact(false);CHECK(graph.minimumHeight()==36&&graph.maximumHeight()==42); // expanded unchanged
 // Actual full-dock synthetic demo: moving and peaked values make cubic traces
 // visibly curved, and two explicit missing samples make a real line gap.
 DoctorDock dock;dock.resize(730,980);Settings s;s.controlsCollapsed=true;s.compact=true;dock.setSettings(s);dock.show();QVector<Sample> demo;const std::array<double,12> fps={59,42,55,60,44,58,50,62,47,56,40,59};
 for(size_t n=0;n<fps.size();++n){Sample v;v.elapsedMs=qint64(n)*1000;v.values={{"fps",fps[n]},{"bitrate_kbps",5000.+fps[n]*18.},{"render_lag_pct",(60.-fps[n])*.13},{"system_cpu_pct",30.+(n%4)*8.},{"system_gpu_pct",45.+(n%3)*15.},{"disk_active_pct",10.+(n%5)*7.},{"ram_load_pct",53.+(n%3)*2.},{"mic_peak_dbfs",-25.+(n%4)*4.},{"system_net_down_mbps",15.+(n%4)*12.}};if(n==5||n==6)v.values["fps"]=QJsonValue(QJsonValue::Null);demo.append(v);}
 dock.updateView(demo,{},11000,10);settle();const auto out=qEnvironmentVariable("DOCTOR_GRAPH_TRACE_SCREENSHOTS");if(!out.isEmpty())CHECK(dock.grab().save(out+"/UI-smooth-compact-graphs.png"));
 std::cout<<"PASS actual SparkGraph trace: bounded cubic path exact sample endpoints, explicit N/A/time/duplicate/nonmonotone gaps and singleton/latest points, actual inspector nearest timestamp, fixed compact height only, no interpolated measured data. No OBS.\n";
}

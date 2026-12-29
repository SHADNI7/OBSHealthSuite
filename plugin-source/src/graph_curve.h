#pragma once
#include <QPainterPath>
#include <QPointF>
#include <QVector>
#include <algorithm>
#include <cmath>
namespace doctor::ui_detail {
// Visual interpolation only: the caller passes one valid, time-contiguous run
// in plot coordinates. Every real sample is an exact endpoint. Minmod tangents
// give C1 joins and zero tangent at a local extremum, with monotone control Y
// values confined to adjacent measured extrema. No denser measurement series.
inline QPainterPath smoothGraphPath(const QVector<QPointF>& points){
 QPainterPath out;out.reserve(points.size()*3+1);
 auto finite=[](const QPointF &p){return std::isfinite(p.x())&&std::isfinite(p.y());};
 auto dx=[](const QPointF& a,const QPointF& b){return static_cast<long double>(b.x())-static_cast<long double>(a.x());};
 auto slope=[&](int a,int b){const auto w=dx(points[a],points[b]);const auto dy=static_cast<long double>(points[b].y())-static_cast<long double>(points[a].y());return w>0&&std::isfinite(dy/w)?dy/w:0.L;};
 auto tangent=[&](int n,int first,int last){if(n==first)return slope(n,n+1);if(n==last)return slope(n-1,n);const auto a=slope(n-1,n),b=slope(n,n+1);if(a==0||b==0||std::signbit(a)!=std::signbit(b))return 0.L;return std::copysign(std::min(std::abs(a),std::abs(b)),a);};
 for(int first=0;first<points.size();){
  if(!finite(points[first])){++first;continue;}
  int last=first;while(last+1<points.size()&&finite(points[last+1])&&dx(points[last],points[last+1])>0)++last;
  out.moveTo(points[first]);
  for(int n=first;n<last;++n){const auto a=points[n],b=points[n+1];const auto w=dx(a,b),third=w/3.L;
   const long double ay=a.y(),by=b.y(),lo=std::min(ay,by),hi=std::max(ay,by);
   const auto c1y=std::clamp(ay+tangent(n,first,last)*third,lo,hi),c2y=std::clamp(by-tangent(n+1,first,last)*third,lo,hi);
   const QPointF c1(qreal(static_cast<long double>(a.x())+third),qreal(c1y)),c2(qreal(static_cast<long double>(b.x())-third),qreal(c2y));
   if(finite(c1)&&finite(c2))out.cubicTo(c1,c2,b);else out.lineTo(b);
  }
  first=last+1;
 }
 return out;
}
}

#include "graph_curve.h"
#include <iostream>
#include <limits>
using namespace doctor::ui_detail;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
static bool checkRun(const QVector<QPointF>& points){auto path=smoothGraphPath(points);if(points.empty())return path.isEmpty();if(points.size()==1)return path.elementCount()==1&&path.elementAt(0).x==points[0].x()&&path.elementAt(0).y==points[0].y();if(path.elementCount()!=1+3*(points.size()-1))return false;
 for(int n=0;n+1<points.size();++n){const auto a=points[n],b=points[n+1];const auto c1=path.elementAt(1+3*n),c2=path.elementAt(2+3*n),end=path.elementAt(3+3*n);if(c1.type!=QPainterPath::CurveToElement||end.x!=b.x()||end.y!=b.y())return false;const auto lo=std::min(a.y(),b.y()),hi=std::max(a.y(),b.y());if(c1.x<a.x()||c1.x>c2.x||c2.x>b.x()||c1.y<lo||c1.y>hi||c2.y<lo||c2.y>hi)return false;
 for(int j=0;j<=100;++j){const double t=j/100.,u=1-t;const double y=u*u*u*a.y()+3*u*u*t*c1.y+3*u*t*t*c2.y+t*t*t*b.y();if(y<lo-1e-9||y>hi+1e-9||!std::isfinite(y))return false;}}
 return true;}
int main(){CHECK(checkRun({}));CHECK(checkRun({{5,6}}));CHECK(checkRun({{0,2},{10,8}}));CHECK(checkRun({{0,2},{1,2},{2,2}}));CHECK(checkRun({{0,0},{.5,50},{1.5,-25},{3,70},{6,5}}));CHECK(checkRun({{0,-1000000},{.001,1000000},{.002,0},{.003,1000000}}));CHECK(checkRun({{0,0},{2,10},{2.1,100},{10,110},{20,130}}));auto p=smoothGraphPath({{0,0},{1,10},{2,0}});CHECK(p.elementAt(2).y==10&&p.elementAt(4).y==10);const qreal nan=std::numeric_limits<qreal>::quiet_NaN();auto gap=smoothGraphPath({{0,0},{1,10},{nan,nan},{4,5},{5,7},{5,9},{6,2}});int moves=0;for(int n=0;n<gap.elementCount();++n){const auto e=gap.elementAt(n);CHECK(std::isfinite(e.x)&&std::isfinite(e.y));if(e.type==QPainterPath::MoveToElement)++moves;}CHECK(moves==3);std::cout<<"PASS shape-preserving cubic: exact endpoints, monotonic controls, flat/two/single/empty, sharp spike/reversal, irregular/narrow/extreme, separate gap/nonmonotonic runs\n";}

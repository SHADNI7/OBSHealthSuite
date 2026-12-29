#include "animation.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace hudanim;
bool near(double x,double y){return std::abs(x-y)<1e-8;}
int main(){
 assert(unit(-1)==0&&unit(2)==1&&unit(std::numeric_limits<double>::quiet_NaN())==0);
 for(int m=0;m<8;++m)for(int a=0;a<5;++a){
  auto h=visibility(m,0,a),v=visibility(m,1,a);
  assert(near(h.opacity,0)&&near(v.opacity,1)&&near(v.dx,0)&&near(v.dy,0)&&near(v.scale,1));
  double lastCoverage=-1.;
  for(int i=0;i<=100;++i){
   auto p=visibility(m,i/100.,a);
   assert(p.scale>=.50&&p.scale<=1.&&p.opacity>=0.&&p.opacity<=1.);
   assert(std::abs(p.dx)<=.70&&std::abs(p.dy)<=.82);
   assert(p.clipX>=0.&&p.clipY>=0.&&p.clipW>=0.&&p.clipH>=0.);
   assert(p.clipX+p.clipW<=1.+1e-8&&p.clipY+p.clipH<=1.+1e-8);
   double coverage=p.opacity*p.clipW*p.clipH*p.scale*p.scale;
   assert(coverage>=lastCoverage-1e-8);lastCoverage=coverage;
  }
 }
 assert(visibility(2,0,1).dx<0&&visibility(2,0,2).dx>0);
 assert(visibility(3,0,1).dy<0&&visibility(3,0,3).dy>0);
 assert(near(visibility(5,.5,1).clipX,0.)&&near(visibility(5,.5,2).clipX,.5));
 assert(near(visibility(6,.5,1).clipX,.25)&&near(visibility(6,.5,1).clipY,.25));
 assert(near(visibility(7,.5,1).clipY,0.)&&near(visibility(7,.5,3).clipY,.5));
 Transition t;t.reset(false,100);t.start(true,400,1,100);
 assert(t.active(100)&&near(t.value(300),.5)&&near(t.value(500),1)&&!t.active(500));
 t.start(false,400,2,300);assert(near(t.value(300),.5)&&near(t.value(400),.25)&&near(t.value(500),0));
 t.start(true,100,0,500);assert(near(t.value(500),1)&&!t.active(500));
 t.reset(false);t.start(true,100,7,0);assert(t.mode==7&&near(t.value(50),.5));
 t.reset(false);t.start(true,100,1,0);t.start(true,100,1,20);assert(near(t.value(30),.3));
 for(int k=1;k<50;++k)
  assert(near(sampleX(k,0,100,3,SmoothShift),sampleX(k-1,1,100,3,SmoothShift)));
 assert(near(sampleX(0,0,100,3,SmoothShift),103)&&near(sampleX(0,1,100,3,SmoothShift),100));
 assert(near(sampleX(1,.5,100,3,Static),97)&&near(traceFraction(.5),.5));
 assert(near(pulseOpacity(0),pulseOpacity(1))&&pulseOpacity(.5)>pulseOpacity(0));
 assert(finiteUnit(-1,100)==0&&finiteUnit(200,100)==1&&finiteUnit(4,0)==0&&!validSample(INFINITY));
 for(int i=16;i<=20;++i){
  assert(recordingWidgetVisible(i,true,false,false));
  assert(!recordingWidgetVisible(i,false,false,false));
  assert(!recordingWidgetVisible(i,true,false,true));
  assert(recordingWidgetVisible(i,true,true,true));
  for(int j=16;j<=20;++j)assert(recordingWidgetVisible(j,j==i,false,false)==(j==i));
 }
 assert(recordingWidgetVisible(4,true,false,true));
 std::cout<<"PASS visibility endpoints/directions, bounded transforms, reversals, no-animation snap, graph continuity/trace/pulse/invalid samples, all five independent recording toggles\n";
}

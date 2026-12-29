#pragma once
#include <algorithm>
#include <cmath>

namespace hudanim {
// Normalized progress. All callers may pass potentially malformed JSON-derived values.
inline double unit(double x) noexcept {
 return std::isfinite(x) ? std::clamp(x,0.,1.) : 0.;
}
inline double smooth(double x) noexcept {x=unit(x);return x*x*(3.-2.*x);}
inline double lerp(double a,double b,double t) noexcept {return a+(b-a)*unit(t);}
inline double finiteUnit(double value,double maximum) noexcept {
 return std::isfinite(value)&&std::isfinite(maximum)&&maximum>0.?unit(value/maximum):0.;
}
inline bool validSample(double x) noexcept {return std::isfinite(x)&&x>=0.;}
// Group auto-hide is opt-in. The old hideRec flag unintentionally suppressed
// explicitly selected widgets. The renderer calls this for every metric.
inline bool recordingWidgetVisible(int index,bool checked,bool recording,bool hideGroup) noexcept {
 return checked&&(!(index>=16&&index<=20)||recording||!hideGroup);
}

// Anchor IDs: 0 manual, 1 top-left, 2 top-right, 3 bottom-left, 4 bottom-right.
// Offset units are fractions of the HUD's natural width/height, not the canvas.
struct Visibility {
 double opacity=1.,dx=0.,dy=0.,scale=1.;
 // Unit clip rectangle for wipe/unfold effects, full frame for modes 0..4.
 double clipX=0.,clipY=0.,clipW=1.,clipH=1.;
};
inline Visibility visibility(int mode,double progress,int anchor) noexcept {
 double p=unit(progress),e=smooth(p);
 if(mode<1||mode>7)return {p>0.?1.:0.,0.,0.,1.};
 Visibility out{e,0.,0.,1.};
 const bool right=anchor==2||anchor==4, bottom=anchor==3||anchor==4;
 if(mode==2)out.dx=(right?1.:-1.)*.70*(1.-e);
 if(mode==3)out.dy=(bottom?1.:-1.)*.82*(1.-e);
 if(mode==4)out.scale=.50+.50*e;
 if(mode>=5){
  // No scaling, position change or full-frame blur: reveal only the
  // selected natural-size source region. At zero area the source is hidden.
  out.opacity=p>0.?1.:0.;
  if(mode==5){out.clipW=e;out.clipX=right?1.-e:0.;}
  if(mode==6){out.clipW=e;out.clipH=e;out.clipX=(1.-e)/2.;out.clipY=(1.-e)/2.;}
  if(mode==7){out.clipH=e;out.clipY=bottom?1.-e:0.;}
 }

 return out;
}

// Finite, reversible progress. A transition starts at the currently evaluated
// visibility, so reversal never jumps alpha. Motion mode is caller-selected
// (show vs hide). A zero-duration/None setting snaps to the endpoint.
struct Transition {
 double from=0.,to=0.,beganMs=0.,spanMs=0.;
 int mode=0;
 bool initialized=false;
 void reset(bool shown,double nowMs=0.) noexcept {
  from=to=shown?1.:0.;beganMs=std::isfinite(nowMs)?nowMs:0.;spanMs=0.;mode=0;initialized=true;
 }
 double value(double nowMs) const noexcept {
  if(spanMs<=0.)return to;
  if(!std::isfinite(nowMs))return from;
  return lerp(from,to,(nowMs-beganMs)/spanMs);
 }
 bool active(double nowMs) const noexcept {
  return spanMs>0.&&std::isfinite(nowMs)&&nowMs<beganMs+spanMs;
 }
 void start(bool shown,int durationMs,int animation,double nowMs) noexcept {
  const double target=shown?1.:0.;
  if(!std::isfinite(nowMs))nowMs=beganMs;
  if(initialized&&target==to&&animation==mode)return;
  from=value(nowMs);to=target;beganMs=nowMs;mode=std::clamp(animation,0,7);initialized=true;
  spanMs=(mode&&durationMs>0)?std::clamp(durationMs,100,2000)*std::abs(to-from):0.;
  if(spanMs<=0.)from=to;
 }
};

enum GraphAnimation : int {Static=0, SmoothShift=1, Trace=2, FadePulse=3};
// SmoothShift places the new sample just outside the right edge at t=0,
// revealing it continuously as the old history slides left by one sample.
inline double sampleX(int age,double phase,double right,double step,int animation) noexcept {
 double travel=animation==SmoothShift?1.-smooth(phase):0.;
 return right-(static_cast<double>(age)-travel)*step;
}
inline double traceFraction(double phase) noexcept {return smooth(phase);}
inline double pulseOpacity(double phase) noexcept {
 const double t=unit(phase);
 // Start/end match exactly, no flicker at sample boundaries.
 return .70+.30*std::sin(3.14159265358979323846*t);
}
} // namespace hudanim

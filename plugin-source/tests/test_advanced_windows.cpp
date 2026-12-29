#include "advanced_hardware.h"
#include "vram_provider.h"
#include <QCoreApplication>
#include <QThread>
#include <iostream>
using namespace doctor;using namespace doctor::detail;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(int argc,char **argv){QCoreApplication a(argc,argv);AdvancedHardwarePoll hardware;VramPoll vram;hardware.start(true,true);vram.start(true);Sample first;hardware.sample(first);vram.sample(first);QThread::msleep(1100);Sample sample;hardware.sample(sample);vram.sample(sample);int disk=0,cpu=0,graphics=0,missing=0;
 for(auto it=sample.values.constBegin();it!=sample.values.constEnd();++it){const auto group=advancedMetricCategory(it.key());CHECK(group);auto v=metric(sample,it.key());if(!v){++missing;continue;}CHECK(std::isfinite(*v)&&*v>=0.);if(group==1)++disk;else if(group==2){CHECK(*v>0.);++cpu;}else if(group==4){if(it.key().endsWith("_pct"))CHECK(*v<=100.);++graphics;}}
 for(int i=0;i<8;i++){const auto k=QString("gpu_%1_vram_").arg(i);auto used=metric(sample,k+"used_gib"),capacity=metric(sample,k+"capacity_gib"),pct=metric(sample,k+"pct");if(pct)CHECK(used&&capacity&&*capacity>0.&&*used<=*capacity&&std::abs(*pct-100.*(*used)/(*capacity))<1e-6);}
 hardware.stop();vram.stop();Sample disabled;hardware.sample(disabled);vram.sample(disabled);CHECK(disabled.values.isEmpty());
 std::cout<<"PASS actual Windows read-only advanced provider smoke: disk values="<<disk<<", CPU="<<cpu<<", VRAM values="<<graphics<<", n/a="<<missing<<" (unavailable counters honest; no benchmark or OBS)\n";}

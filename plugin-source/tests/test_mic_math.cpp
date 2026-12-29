#include "mic_math.h"
#include <cassert>
#include <thread>
#include <iostream>
using namespace doctor::detail;
int main(){
 assert(micInputType("wasapi_input_capture"));
 assert(!micInputType("wasapi_output_capture")&&!micInputType("ffmpeg_source")&&!micInputType(""));
 MicPeakMailbox meter;
 auto r=meter.drain();assert(!r.peakDbfs&&!r.everSeen&&!r.clipEvents);
 float silence[]={-std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()};
 meter.push(silence,100);r=meter.drain();assert(r.peakDbfs==-120.&&r.everSeen&&r.clipEvents==0);
 float invalid[]={std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()};
 meter.push(invalid,101);assert(!meter.drain().peakDbfs);
 float low[]={-23.4f,-8.2f};float hot[]={-0.1f,-4.f};float above[]={1.2f,-1.f};float below[]={-0.1001f};
 meter.push(low,110);meter.push(hot,120);meter.push(above,130);
 r=meter.drain();assert(r.peakDbfs&&std::abs(*r.peakDbfs-1.2)<1e-8&&r.clipEvents==1&&r.lastHotNs==130);
 assert(micClipLatched(130,130+micClipLatchNs-1));
 assert(!micClipLatched(130,130+micClipLatchNs));assert(!micClipLatched(130,129));
 assert(micLastClipMs(100,130,150)==0.00003&&!micLastClipMs(140,130,150)&&!micLastClipMs(100,160,150));
 meter.push(below,140);meter.push(hot,150);r=meter.drain();assert(r.clipEvents==2&&r.lastHotNs==150);
 meter.clearAttachment();meter.push(hot,160);assert(meter.drain().clipEvents==3);
 meter.resetSession();assert(!meter.drain().everSeen&&meter.drain().clipEvents==0&&meter.drain().lastHotNs==0);
 // One serialized audio producer, aggressive concurrent GUI drains.
 constexpr std::uint64_t count=100000;
 std::atomic<bool> finished{false};
 std::thread producer([&]{
  for(std::uint64_t i=1;i<=count;++i){meter.push(low,i*10);meter.push(hot,i*10+1);}
  finished.store(true,std::memory_order_release);
 });
 std::uint64_t previous=0;
 while(!finished.load(std::memory_order_acquire)){
  r=meter.drain();assert(r.clipEvents>=previous);previous=r.clipEvents;
  if(r.peakDbfs)assert(*r.peakDbfs>=-120.&&*r.peakDbfs<=120.);
 }
 producer.join();r=meter.drain();assert(r.clipEvents==count&&r.lastHotNs==count*10+1);
 std::cout<<"PASS mic input IDs, silence/no callback/invalid distinction, max channel/interval dBFS, exact threshold crossings, cumulative events, 4s latch, elapsed time, attachment reset, 100000 concurrent runs without lost clips. Synthetic only, no microphone/PCM capture.\n";
}

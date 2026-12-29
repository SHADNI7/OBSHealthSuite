#include "metrics_math.h"
#include <cassert>
#include <thread>
#include <iostream>
using namespace doctor::detail;
int main(){
 PairCounter p;assert(!p.step(100,4));auto delta=p.step(200,9);assert(delta&&delta->total==100&&delta->bad==5&&delta->percent()==5.);
 assert(!p.step(1,0));delta=p.step(1,0);assert(delta&&delta->total==0&&!delta->percent());
 delta=p.step(2,3);assert(delta&&delta->bad>delta->total&&!delta->percent());assert(!p.step(3,1));
 ByteCounter b;assert(!b.step(1000,1000));assert(b.step(126000,2000)==1000.);
 assert(!b.step(1,3000));assert(b.step(125001,4000)==1000.);assert(!b.step(126001,4000));
 std::vector<U64> times(99,10000000);assert(!tailFps(times,.01,100));times.push_back(50000000);assert(tailFps(times,.01,100)==20.);
 std::vector<U64> many(1000,10000000);many[0]=100000000;assert(tailFps(many,.001,1000)==10.);
 TickRing<4> q;q.tick(1);for(U64 i=1;i<=6;++i)q.tick(1+i*10000000);
 auto batch=q.drain();assert(batch.intervals.size()==4&&batch.dropped==2&&batch.discontinuities==0);
 for(auto n:batch.intervals)assert(n==10000000);
 q.tick(70000001);batch=q.drain();assert(batch.intervals.size()==1&&batch.intervals[0]==10000000);
 q.tick(10);batch=q.drain();assert(batch.discontinuities==1&&batch.intervals.empty());
 q.reset();q.tick(1);q.tick(60000000002ULL);assert(q.drain().discontinuities==1);
 TickRing<256> ring;std::atomic<bool> done{false};constexpr U64 n=200000;
 std::thread producer([&]{ring.tick(1);for(U64 i=1;i<=n;++i)ring.tick(1+i*1000);done.store(true,std::memory_order_release);});
 U64 seen=0,lost=0;
 auto drain=[&]{auto a=ring.drain();seen+=a.intervals.size();lost+=a.dropped;assert(a.discontinuities==0);for(auto t:a.intervals)assert(t==1000);};
 while(!done.load(std::memory_order_acquire)){drain();std::this_thread::yield();}producer.join();drain();assert(seen+lost==n);
 std::cout<<"PASS counter baselines/resets/invalid percent, exact bitrate units, low samples/tails, bounded ring overflow/clock reversal/gap, 200000 concurrent producer/consumer ticks with exact accounting and uncorrupted values. Synthetic only, no OBS execution.\n";
}

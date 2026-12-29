#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace doctor::detail {
using U64=std::uint64_t;
struct PairDelta {
 U64 total=0,bad=0;
 std::optional<double> percent() const {
  if(!total||bad>total)return std::nullopt;
  return 100.*double(bad)/double(total);
 }
};
struct PairCounter {
 bool valid=false;
 U64 total=0,bad=0;
 void reset(){valid=false;total=bad=0;}
 std::optional<PairDelta> step(U64 nextTotal,U64 nextBad){
  if(!valid||nextTotal<total||nextBad<bad){
   valid=true;total=nextTotal;bad=nextBad;return std::nullopt;
  }
  PairDelta d{nextTotal-total,nextBad-bad};total=nextTotal;bad=nextBad;return d;
 }
};
struct ByteCounter {
 bool valid=false;U64 bytes=0;std::int64_t ms=0;
 void reset(){valid=false;bytes=0;ms=0;}
 std::optional<double> step(U64 next,std::int64_t now){
  if(!valid||next<bytes||now<=ms){valid=true;bytes=next;ms=now;return std::nullopt;}
  // Decimal kilobits/s = bytes * 8 / milliseconds. Convert before multiply.
  double value=double(next-bytes)*8./double(now-ms);
  bytes=next;ms=now;
  return std::isfinite(value)?std::optional<double>(value):std::nullopt;
 }
};
struct TickBatch {
 std::vector<U64> intervals;
 U64 dropped=0,discontinuities=0;
};
// Single-producer (OBS graphics tick), single-consumer (GUI sample). No locks,
// heap work or blocking on producer; if GUI stalls, drop new intervals instead
// of overwriting unread storage. Reader copies payload after acquire head and
// releases consumed storage only after reading all of them.
template<std::size_t Capacity=4096>
class TickRing {
 static_assert(Capacity>1);
 static_assert(std::atomic<U64>::is_always_lock_free,"x64 lock-free counters required");
 std::array<U64,Capacity> storage{};
 alignas(64) std::atomic<U64> head{0};
 alignas(64) std::atomic<U64> tail{0};
 std::atomic<U64> dropped{0},discontinuities{0};
 U64 lastNs=0; // producer only; reset before registration/after removal
 public:
 void reset(){
  head.store(0,std::memory_order_relaxed);tail.store(0,std::memory_order_relaxed);
  dropped.store(0,std::memory_order_relaxed);discontinuities.store(0,std::memory_order_relaxed);
  lastNs=0;
 }
 void tick(U64 now) noexcept {
  const U64 last=lastNs;lastNs=now;
  if(!last)return;
  // Reject a clock reversal or an extreme discontinuity (>60s), not ordinary
  // multi-frame stalls. Report rejected samples explicitly on the GUI thread.
  if(now<=last||now-last>60000000000ULL){discontinuities.fetch_add(1,std::memory_order_relaxed);return;}
  const U64 h=head.load(std::memory_order_relaxed);
  if(h-tail.load(std::memory_order_acquire)>=Capacity){dropped.fetch_add(1,std::memory_order_relaxed);return;}
  storage[h%Capacity]=now-last;
  head.store(h+1,std::memory_order_release);
 }
 TickBatch drain(){
  TickBatch out;
  U64 t=tail.load(std::memory_order_relaxed),h=head.load(std::memory_order_acquire);
  out.intervals.reserve(static_cast<std::size_t>(h-t));
  for(U64 i=t;i<h;i++)out.intervals.push_back(storage[i%Capacity]);
  tail.store(h,std::memory_order_release);
  out.dropped=dropped.exchange(0,std::memory_order_relaxed);
  out.discontinuities=discontinuities.exchange(0,std::memory_order_relaxed);
  return out;
 }
};
inline std::optional<double> tailFps(std::vector<U64>& times,double fraction,std::size_t minimum){
 if(times.size()<minimum||!(fraction>0.)||fraction>1.)return std::nullopt;
 const auto n=std::max<std::size_t>(1,static_cast<std::size_t>(std::ceil(double(times.size())*fraction)));
 auto first=times.end()-n;
 std::nth_element(times.begin(),first,times.end());
 long double sum=0;for(auto it=first;it!=times.end();++it)sum+=*it;
 if(sum<=0.)return std::nullopt;
 return double(1000000000.L*n/sum);
}
} // namespace doctor::detail

#pragma once
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace doctor::detail {
constexpr float micClipThresholdDbfs=-0.1f;
constexpr std::uint64_t micClipLatchNs=4'000'000'000ULL;
constexpr double micPeakFloorDbfs=-120.,micPeakCeilingDbfs=120.;
constexpr std::size_t micMaxChannels=8;
inline bool micInputType(std::string_view id){
 return id=="wasapi_input_capture"||id=="coreaudio_input_capture"||id=="pulse_input_capture"||id=="alsa_input_capture";
}
inline bool micClipLatched(std::uint64_t lastHotNs,std::uint64_t nowNs){
 return lastHotNs&&nowNs>=lastHotNs&&nowNs-lastHotNs<micClipLatchNs;
}
inline std::optional<double> micLastClipMs(std::uint64_t sessionStartNs,std::uint64_t lastHotNs,std::uint64_t nowNs){
 if(!lastHotNs||lastHotNs<sessionStartNs||lastHotNs>nowNs)return std::nullopt;
 return double(lastHotNs-sessionStartNs)/1.e6;
}
struct MicReading{
 std::optional<double> peakDbfs;
 bool everSeen=false;
 std::uint64_t clipEvents=0,lastHotNs=0;
};
// OBS serializes callbacks for a volmeter. A fixed bitset of quantized
// peak levels gives a wait-free producer (one fetch_or), no float CAS loop,
// locks, allocations, PCM storage or queued objects on the audio thread.
// The GUI exchanges the words to obtain the maximum. Concurrent boundary
// samples may fall in either adjacent interval, never disappear due to CAS.
class MicPeakMailbox{
 static constexpr unsigned bins=2401,words=(bins+63)/64; // -120..+120 dBFS, 0.1 dB
 std::array<std::atomic<std::uint64_t>,words> peaks{};
 std::atomic<std::uint64_t> events{0},lastHot{0};
 std::atomic<bool> above{false},seen{false};
 static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
 static_assert(std::atomic<bool>::is_always_lock_free);
 static unsigned quantize(float db) noexcept {
  if(db<=float(micPeakFloorDbfs))return 0;
  if(db>=float(micPeakCeilingDbfs))return bins-1;
  return unsigned(std::lround((double(db)-micPeakFloorDbfs)*10.));
 }
public:
 // Caller must quiesce callbacks (remove callback/detach) before resetting.
 void clearAttachment()noexcept{
  for(auto&w:peaks)w.store(0,std::memory_order_relaxed);
  above.store(false,std::memory_order_relaxed);
 }
 void resetSession()noexcept{
  clearAttachment();events.store(0,std::memory_order_relaxed);
  lastHot.store(0,std::memory_order_relaxed);seen.store(false,std::memory_order_relaxed);
 }
 void push(std::span<const float> inputPeaks,std::uint64_t nowNs)noexcept{
  if(inputPeaks.empty()||inputPeaks.size()>micMaxChannels)return;
  bool valid=false;
  float db=-std::numeric_limits<float>::infinity();
  for(float v:inputPeaks){
   if(std::isfinite(v)||v==-std::numeric_limits<float>::infinity()){
    valid=true;if(v>db)db=v;
   }
  }
  if(!valid)return;
  const auto b=quantize(db);
  peaks[b/64].fetch_or(std::uint64_t(1)<<(b%64),std::memory_order_relaxed);
  const bool hot=db>=micClipThresholdDbfs;
  if(hot)lastHot.store(nowNs,std::memory_order_release);
  const bool was=above.exchange(hot,std::memory_order_relaxed);
  if(hot&&!was)events.fetch_add(1,std::memory_order_release);
  seen.store(true,std::memory_order_release);
 }
 MicReading drain()noexcept{
  int highest=-1;
  for(unsigned i=0;i<words;++i){
   const auto bits=peaks[i].exchange(0,std::memory_order_relaxed);
   if(bits)highest=int(i*64+std::bit_width(bits)-1);
  }
  MicReading result;
  if(highest>=0&&highest<int(bins))result.peakDbfs=micPeakFloorDbfs+double(highest)/10.;
  result.everSeen=seen.load(std::memory_order_acquire);
  result.clipEvents=events.load(std::memory_order_acquire);
  result.lastHotNs=lastHot.load(std::memory_order_acquire);
  return result;
 }
};
} // namespace doctor::detail

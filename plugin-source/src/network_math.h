#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace doctor::detail {
enum class NetFamily { IPv4, IPv6 };
struct NetAdapterKey {
 std::uint64_t luid=0; // internal only, never exported
 std::uint32_t index=0;
 NetFamily family=NetFamily::IPv4;
 bool operator==(const NetAdapterKey&) const=default;
};
struct DefaultRouteCandidate {
 NetAdapterKey adapter;
 std::uint32_t routeMetric=0,interfaceMetric=0;
};
enum class NetRouteStatus { Selected, NoDefault, Ambiguous, Invalid };
struct NetRouteChoice {
 std::optional<NetAdapterKey> adapter;
 NetRouteStatus status=NetRouteStatus::NoDefault;
};
// All candidates must already be connected and have a valid metric. IPv4
// preference is explicit, never based on an arbitrary interface name.
// Equal best routes on the same adapter do not double count; equal best
// routes on different adapters cannot justify a single default adapter.
inline NetRouteChoice chooseDefaultRoute(std::span<const DefaultRouteCandidate> candidates){
 if(candidates.empty())return {};
 bool ipv4=false;
 for(const auto&r:candidates){
  if(!r.adapter.luid||!r.adapter.index)return {{},NetRouteStatus::Invalid};
  ipv4|=r.adapter.family==NetFamily::IPv4;
 }
 const NetFamily family=ipv4?NetFamily::IPv4:NetFamily::IPv6;
 std::optional<NetAdapterKey> best;
 std::uint64_t bestMetric=0;
 bool ambiguous=false;
 for(const auto&r:candidates){
  if(r.adapter.family!=family)continue;
  const auto cost=std::uint64_t(r.routeMetric)+std::uint64_t(r.interfaceMetric);
  if(!best||cost<bestMetric){best=r.adapter;bestMetric=cost;ambiguous=false;}
  else if(cost==bestMetric&&r.adapter!=*best)ambiguous=true;
 }
 if(ambiguous)return {{},NetRouteStatus::Ambiguous};
 return {best,best?NetRouteStatus::Selected:NetRouteStatus::NoDefault};
}
struct NetworkCounters {
 NetAdapterKey adapter;
 std::uint64_t downOctets=0,upOctets=0;
 std::int64_t monotonicNs=0;
};
struct NetworkRate {double downMbps=0.,upMbps=0.;};
enum class NetRateStatus { Ready, Baseline, AdapterChanged, CounterReset, TimeInvalid, InvalidSnapshot };
struct NetworkRateResult{
 std::optional<NetworkRate> rate;
 NetRateStatus status=NetRateStatus::Baseline;
};
inline std::optional<double> octetsToMbps(std::uint64_t delta,std::uint64_t elapsedNs){
 if(!elapsedNs)return std::nullopt;
 // Decimal megabits/sec: octets * 8 bits/octet * 1e9 ns/s / 1e6.
 // Convert BEFORE multiplying, so 64-bit counter deltas never overflow.
 const double rate=double(delta)*8000./double(elapsedNs);
 if(!std::isfinite(rate)||rate<0.)return std::nullopt;
 return rate;
}
class NetworkDelta{
 std::optional<NetworkCounters> previous;
public:
 static constexpr std::uint64_t maxGapNs=10'000'000'000ULL;
 void reset(){previous.reset();}
 NetworkRateResult step(NetworkCounters current){
  if(!current.adapter.luid||!current.adapter.index){reset();return {{},NetRateStatus::AdapterChanged};}
  const auto old=previous;previous=current;
  if(!old)return {{},NetRateStatus::Baseline};
  if(old->adapter!=current.adapter)return {{},NetRateStatus::AdapterChanged};
  if(current.monotonicNs<=old->monotonicNs)return {{},NetRateStatus::TimeInvalid};
  // Ordered signed timestamps can be converted and subtracted modulo 2^64
  // without signed overflow, including a steady-clock epoch before zero.
  const auto duration=std::uint64_t(current.monotonicNs)-std::uint64_t(old->monotonicNs);
  if(duration>maxGapNs)return {{},NetRateStatus::TimeInvalid};
  if(current.downOctets<old->downOctets||current.upOctets<old->upOctets)return {{},NetRateStatus::CounterReset};
  const auto down=octetsToMbps(current.downOctets-old->downOctets,duration);
  const auto up=octetsToMbps(current.upOctets-old->upOctets,duration);
  if(!down||!up)return {{},NetRateStatus::TimeInvalid};
  return {NetworkRate{*down,*up},NetRateStatus::Ready};
 }
};
// A scope switch or physical-adapter set change invalidates the entire
// interval, even if a common adapter's counter could be measured alone.
enum class NetTrafficScope { DefaultRoute, PhysicalAggregate };
class NetworkAggregateDelta {
public:
 static constexpr std::size_t maxAdapters=128;
private:
 std::array<NetworkCounters,maxAdapters> previous{};
 std::size_t previousCount=0;
 std::optional<NetTrafficScope> previousScope;
 std::int64_t previousNs=0;
 static bool sameInterface(const NetworkCounters&a,const NetworkCounters&b){
  return a.adapter.luid==b.adapter.luid||a.adapter.index==b.adapter.index;
 }
public:
 void reset(){previousCount=0;previousScope.reset();previousNs=0;}
 NetworkRateResult step(NetTrafficScope scope,std::span<NetworkCounters> current,std::int64_t monotonicNs){
  if(current.empty()||current.size()>maxAdapters||(scope==NetTrafficScope::DefaultRoute&&current.size()!=1)){
   reset();return {{},NetRateStatus::InvalidSnapshot};
  }
  for(const auto&r:current)if(!r.adapter.luid||!r.adapter.index){
   reset();return {{},NetRateStatus::InvalidSnapshot};
  }
  // Sorting makes OS enumeration order irrelevant. Reject ANY duplicated
  // hardware identity (including mismatched index or address family)
  // instead of counting one logical interface twice or guessing.
  std::sort(current.begin(),current.end(),[](const auto&a,const auto&b){
   if(a.adapter.luid!=b.adapter.luid)return a.adapter.luid<b.adapter.luid;
   return a.adapter.index<b.adapter.index;
  });
  for(std::size_t i=0;i<current.size();++i)
   for(std::size_t j=0;j<i;++j)if(sameInterface(current[i],current[j])){
    reset();return {{},NetRateStatus::InvalidSnapshot};
   }
  auto commit=[&]{
   std::copy(current.begin(),current.end(),previous.begin());
   previousCount=current.size();previousScope=scope;previousNs=monotonicNs;
  };
  auto baseline=[&](NetRateStatus status){commit();return NetworkRateResult{{},status};};
  if(!previousScope)return baseline(NetRateStatus::Baseline);
  if(*previousScope!=scope||previousCount!=current.size())return baseline(NetRateStatus::AdapterChanged);
  for(std::size_t i=0;i<current.size();++i)
   if(current[i].adapter!=previous[i].adapter)return baseline(NetRateStatus::AdapterChanged);
  if(monotonicNs<=previousNs)return baseline(NetRateStatus::TimeInvalid);
  const auto duration=std::uint64_t(monotonicNs)-std::uint64_t(previousNs);
  if(duration>NetworkDelta::maxGapNs)return baseline(NetRateStatus::TimeInvalid);
  NetworkRate total{};
  for(std::size_t i=0;i<current.size();++i){
   const auto &now=current[i];const auto &old=previous[i];
   if(now.downOctets<old.downOctets||now.upOctets<old.upOctets)
    return baseline(NetRateStatus::CounterReset);
   auto down=octetsToMbps(now.downOctets-old.downOctets,duration);
   auto up=octetsToMbps(now.upOctets-old.upOctets,duration);
   if(!down||!up)return baseline(NetRateStatus::TimeInvalid);
   // Sum rate AFTER conversion, not raw octets into a finite-width integer.
   total.downMbps+=*down;total.upMbps+=*up;
  }
  if(!std::isfinite(total.downMbps)||!std::isfinite(total.upMbps))return baseline(NetRateStatus::TimeInvalid);
  commit();return {total,NetRateStatus::Ready};
 }
};
} // namespace doctor::detail

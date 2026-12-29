#pragma once
#include "network_math.h"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <chrono>
#include <memory>
#include <array>

namespace doctor::detail {
enum class NetPollStatus { Ready, NoPhysical, InterfaceUnavailable, Baseline, AdapterChanged, CounterReset, TimeInvalid };
struct NetPollResult{
 std::optional<NetworkRate> rate;
 NetPollStatus status=NetPollStatus::InterfaceUnavailable;
 std::optional<NetTrafficScope> scope;
};
class WindowsNetworkPoll{
 NetworkAggregateDelta rates;
 // Query only local route/interface tables, never DNS, sockets, ping or
 // remote endpoints. Bound table work and avoid per-adapter double counting.
 static constexpr ULONG maxRoutes=8192,maxInterfaceRows=4096;
 static constexpr std::size_t maxDefaultRoutes=128;
 static std::int64_t nowNs(){
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
 }
 static NetRouteChoice chooseFamily(ADDRESS_FAMILY family){
  PMIB_IPFORWARD_TABLE2 raw=nullptr;
  const auto rc=GetIpForwardTable2(family,&raw);
  const std::unique_ptr<MIB_IPFORWARD_TABLE2,decltype(&FreeMibTable)> table(raw,FreeMibTable);
  if(rc==ERROR_NOT_FOUND||rc==ERROR_NO_DATA||rc==ERROR_NOT_SUPPORTED)return {{},NetRouteStatus::NoDefault};
  if(rc!=NO_ERROR||!table||table->NumEntries>maxRoutes)return {{},NetRouteStatus::Invalid};
  std::array<DefaultRouteCandidate,maxDefaultRoutes> candidates{};
  std::size_t count=0,seen=0;
  for(ULONG i=0;i<table->NumEntries;++i){
   const auto &r=table->Table[i];
   if(r.DestinationPrefix.Prefix.si_family!=family||r.DestinationPrefix.PrefixLength!=0||r.Loopback||!r.ValidLifetime)continue;
   if(++seen>maxDefaultRoutes||!r.InterfaceLuid.Value||!r.InterfaceIndex)return {{},NetRouteStatus::Invalid};
   // Interface metric is independent of route metric; both determine cost.
   // If a valid default route's metric/state is unknown, selection is
   // ambiguous. Never skip an unknown (potentially preferred) adapter.
   MIB_IPINTERFACE_ROW iface{};
   iface.Family=family;iface.InterfaceLuid=r.InterfaceLuid;
   if(GetIpInterfaceEntry(&iface)!=NO_ERROR||iface.InterfaceLuid.Value!=r.InterfaceLuid.Value||iface.InterfaceIndex!=r.InterfaceIndex)
    return {{},NetRouteStatus::Invalid};
   if(!iface.Connected||iface.DisableDefaultRoutes)continue;
   candidates[count++]={{r.InterfaceLuid.Value,r.InterfaceIndex,family==AF_INET?NetFamily::IPv4:NetFamily::IPv6},r.Metric,iface.Metric};
  }
  return chooseDefaultRoute(std::span<const DefaultRouteCandidate>(candidates.data(),count));
 }
 static bool physical(const MIB_IF_ROW2 &r){
  const auto &f=r.InterfaceAndOperStatusFlags;
  // HardwareInterface is the OS hardware classification. ConnectorPresent
  // is deliberately not required: genuine hardware drivers do not always
  // advertise that separately. Exclude virtual switches, bridge, tunnel,
  // endpoint, loopback and filter interfaces by type / documented flags.
  return (r.Type==IF_TYPE_ETHERNET_CSMACD||r.Type==IF_TYPE_IEEE80211)&&
    r.TunnelType==TUNNEL_TYPE_NONE&&f.HardwareInterface&&!f.FilterInterface&&!f.EndPointInterface;
 }
 static bool active(const MIB_IF_ROW2 &r){
  const auto &f=r.InterfaceAndOperStatusFlags;
  return r.OperStatus==IfOperStatusUp&&r.AdminStatus==NET_IF_ADMIN_STATUS_UP&&
    r.MediaConnectState==MediaConnectStateConnected&&!f.NotMediaConnected&&!f.NotAuthenticated&&!f.Paused&&!f.LowPower;
 }
 NetPollResult unavailable(NetPollStatus why){rates.reset();return {{},why,{}};}
 NetPollResult calculate(NetTrafficScope scope,std::span<NetworkCounters> snapshots){
  const auto result=rates.step(scope,snapshots,nowNs());
  if(result.rate)return {result.rate,NetPollStatus::Ready,scope};
  switch(result.status){
   case NetRateStatus::AdapterChanged:return {{},NetPollStatus::AdapterChanged,scope};
   case NetRateStatus::CounterReset:return {{},NetPollStatus::CounterReset,scope};
   case NetRateStatus::TimeInvalid:return {{},NetPollStatus::TimeInvalid,scope};
   case NetRateStatus::InvalidSnapshot:return unavailable(NetPollStatus::InterfaceUnavailable);
   default:return {{},NetPollStatus::Baseline,scope};
  }
 }
 NetPollResult aggregatePhysical(){
  PMIB_IF_TABLE2 raw=nullptr;
  const auto rc=GetIfTable2(&raw);
  const std::unique_ptr<MIB_IF_TABLE2,decltype(&FreeMibTable)> table(raw,FreeMibTable);
  if(rc!=NO_ERROR||!table||table->NumEntries>maxInterfaceRows)return unavailable(NetPollStatus::InterfaceUnavailable);
  std::array<NetworkCounters,NetworkAggregateDelta::maxAdapters> snapshots{};
  std::size_t count=0;
  for(ULONG i=0;i<table->NumEntries;++i){
   const auto &r=table->Table[i];
   if(!physical(r)||!active(r))continue;
   if(count>=snapshots.size()||!r.InterfaceLuid.Value||!r.InterfaceIndex)return unavailable(NetPollStatus::InterfaceUnavailable);
   // Interface table counters count physical ingress/egress regardless of
   // IP family. Use the same fixed internal family marker across snapshots
   // and do not enumerate IPv4 + IPv6 copies of the same interface.
   snapshots[count++]={{r.InterfaceLuid.Value,r.InterfaceIndex,NetFamily::IPv4},r.InOctets,r.OutOctets,0};
  }
  if(!count)return unavailable(NetPollStatus::NoPhysical);
  return calculate(NetTrafficScope::PhysicalAggregate,{snapshots.data(),count});
 }
public:
 void reset(){rates.reset();}
 NetPollResult sample(){
  auto choice=chooseFamily(AF_INET);
  if(choice.status==NetRouteStatus::NoDefault)choice=chooseFamily(AF_INET6);
  if(choice.status==NetRouteStatus::Selected&&choice.adapter){
   const auto key=*choice.adapter;
   MIB_IF_ROW2 row{};
   row.InterfaceLuid.Value=key.luid;
   if(GetIfEntry2(&row)==NO_ERROR&&row.InterfaceLuid.Value==key.luid&&row.InterfaceIndex==key.index&&physical(row)&&active(row)){
    std::array<NetworkCounters,1> snapshot{{{key,row.InOctets,row.OutOctets,0}}};
    return calculate(NetTrafficScope::DefaultRoute,snapshot);
   }
  }
  // If the default route is virtual/VPN, ambiguous, absent or otherwise
  // cannot be confirmed physical, use exactly one snapshot of all active
  // confirmed physical Ethernet/Wi-Fi interfaces. No logical VPN counters;
  // encrypted VPN traffic is counted at its underlying physical interface.
  return aggregatePhysical();
 }
};
} // namespace doctor::detail
#endif

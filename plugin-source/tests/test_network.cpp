#include "network_math.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <array>
using namespace doctor::detail;
int main(){
 const NetAdapterKey a{1,1,NetFamily::IPv4},b{2,2,NetFamily::IPv4},c{3,3,NetFamily::IPv6},a6{1,1,NetFamily::IPv6};
 assert(chooseDefaultRoute({}).status==NetRouteStatus::NoDefault);
 std::array rows{DefaultRouteCandidate{a,20,10},DefaultRouteCandidate{b,10,30},DefaultRouteCandidate{c,1,1}};
 assert(chooseDefaultRoute(rows).adapter==a); // IPv4 preferred, metric sum (not route offset only).
 rows[1]={b,10,20};assert(chooseDefaultRoute(rows).status==NetRouteStatus::Ambiguous);
 rows[1]={a,10,20};assert(chooseDefaultRoute(rows).adapter==a); // duplicate same adapter
 rows[1]={b,0,0};assert(chooseDefaultRoute(rows).adapter==b);
 rows[0]={a,UINT32_MAX,UINT32_MAX};rows[1]={b,1,UINT32_MAX};assert(chooseDefaultRoute(rows).adapter==b);
 std::array ipv6{DefaultRouteCandidate{c,3,4},DefaultRouteCandidate{a6,1,2}};assert(chooseDefaultRoute(ipv6).adapter==a6);
 ipv6[1].adapter.index=0;assert(chooseDefaultRoute(ipv6).status==NetRouteStatus::Invalid);
 assert(octetsToMbps(125000,1'000'000'000)==1.);
 assert(octetsToMbps(250000,500'000'000)==4.);
 assert(octetsToMbps(0,1)==0.);
 assert(!octetsToMbps(1,0));
 assert(octetsToMbps(UINT64_MAX,1)&&std::isfinite(*octetsToMbps(UINT64_MAX,1)));
 NetworkDelta delta;
 assert(delta.step({a,100,200,0}).status==NetRateStatus::Baseline);
 auto v=delta.step({a,125100,250200,1'000'000'000});assert(v.rate&&v.rate->downMbps==1.&&v.rate->upMbps==2.);
 v=delta.step({a,125100,250200,1'500'000'000});assert(v.rate&&v.rate->downMbps==0.&&v.rate->upMbps==0.);
 assert(delta.step({b,5000,6000,2'000'000'000}).status==NetRateStatus::AdapterChanged);
 assert(delta.step({b,1,7000,3'000'000'000}).status==NetRateStatus::CounterReset);
 v=delta.step({b,125001,132000,4'000'000'000});assert(v.rate&&v.rate->downMbps==1.&&v.rate->upMbps==1.);
 assert(delta.step({b,125001,132000,3'000'000'000}).status==NetRateStatus::TimeInvalid);
 assert(delta.step({b,125001,132000,14'000'000'000}).status==NetRateStatus::TimeInvalid);
 delta.reset();assert(delta.step({a,UINT64_MAX,100,-1}).status==NetRateStatus::Baseline);
 assert(delta.step({a,2,200,1}).status==NetRateStatus::CounterReset); // rollover discarded, no guessing
 assert(delta.step({a6,3,300,2}).status==NetRateStatus::AdapterChanged); // family failover
 delta.reset();delta.step({a,1,1,std::numeric_limits<std::int64_t>::min()});
 assert(delta.step({a,2,2,std::numeric_limits<std::int64_t>::max()}).status==NetRateStatus::TimeInvalid);
 NetworkAggregateDelta aggregate;
 constexpr auto physical=NetTrafficScope::PhysicalAggregate,route=NetTrafficScope::DefaultRoute;
 std::array adapters{NetworkCounters{a,0,0,0},NetworkCounters{b,100,200,0}};
 assert(aggregate.step(physical,adapters,0).status==NetRateStatus::Baseline);
 adapters={NetworkCounters{b,250100,125200,0},NetworkCounters{a,125000,250000,0}};
 v=aggregate.step(physical,adapters,1'000'000'000);
 assert(v.rate&&v.rate->downMbps==3.&&v.rate->upMbps==3.); // both adapters, reordered list
 v=aggregate.step(physical,adapters,2'000'000'000);assert(v.rate&&v.rate->downMbps==0.&&v.rate->upMbps==0.);
 adapters={NetworkCounters{a,1,250000,0},NetworkCounters{b,250100,250200,0}};
 assert(aggregate.step(physical,adapters,3'000'000'000).status==NetRateStatus::CounterReset);
 adapters={NetworkCounters{a,125001,375000,0},NetworkCounters{b,375100,375200,0}};
 v=aggregate.step(physical,adapters,4'000'000'000);assert(v.rate&&v.rate->downMbps==2.&&v.rate->upMbps==2.);
 std::array one{NetworkCounters{a,250001,500000,0}};
 assert(aggregate.step(physical,one,5'000'000'000).status==NetRateStatus::AdapterChanged);
 assert(aggregate.step(route,one,6'000'000'000).status==NetRateStatus::AdapterChanged);
 one[0].downOctets+=125000;
 v=aggregate.step(route,one,7'000'000'000);assert(v.rate&&v.rate->downMbps==1.&&v.rate->upMbps==0.);
 assert(aggregate.step(physical,one,8'000'000'000).status==NetRateStatus::AdapterChanged);
 assert(aggregate.step(physical,one,19'000'000'000).status==NetRateStatus::TimeInvalid);
 adapters={NetworkCounters{a,0,0,0},NetworkCounters{a6,0,0,0}}; // same interface by IPv4/IPv6, no double count
 assert(aggregate.step(physical,adapters,20'000'000'000).status==NetRateStatus::InvalidSnapshot);
 adapters={NetworkCounters{a,0,0,0},NetworkCounters{{5,1,NetFamily::IPv4},0,0,0}};
 assert(aggregate.step(physical,adapters,21'000'000'000).status==NetRateStatus::InvalidSnapshot); // same index, inconsistent LUID
 assert(aggregate.step(physical,{},22'000'000'000).status==NetRateStatus::InvalidSnapshot);
 adapters={NetworkCounters{a,0,0,0},NetworkCounters{b,0,0,0}};
 assert(aggregate.step(physical,adapters,23'000'000'000).status==NetRateStatus::Baseline);
 adapters={NetworkCounters{a,UINT64_MAX,UINT64_MAX,0},NetworkCounters{b,UINT64_MAX,UINT64_MAX,0}};
 v=aggregate.step(physical,adapters,24'000'000'000);assert(v.rate&&std::isfinite(v.rate->downMbps)&&v.rate->downMbps>*octetsToMbps(UINT64_MAX,1'000'000'000)); // no integer overflow while summing
 std::cout<<"PASS default-route metric/interface tie/IPv4 preference, rate units, idle zero, baseline/route change/rollover/reset/time gap, overflow-safe octet delta; aggregate physical adapters, scope/topology changes, per-interface reset, duplicate identity exclusion and finite sum. Synthetic only, no network traffic.\n";
}

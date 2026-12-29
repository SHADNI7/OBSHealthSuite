#include "vram_provider.h"
#include <iostream>
using namespace doctor;
using namespace doctor::detail;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
 auto a=parseVramInstance(L"luid_0x00000001_0xABCDEFGHI_phys_0");CHECK(!a);
 a=parseVramInstance(L"luid_0x00000001_0xABCDEF01_phys_0#5");CHECK(a&&a->luid.high==1&&a->luid.low==0xABCDEF01u&&a->physical==0);
 auto b=parseVramInstance(L"LUID_0x00000000_0x000A0B0C_PHYS_3");CHECK(b&&b->luid.low==0xA0B0Cu&&b->physical==3);
 CHECK(!parseVramInstance(L"_Total")&&!parseVramInstance(L"luid_0x0_0x1_phys_4294967296")&&!parseVramInstance(L"pid_123_luid_0x1_0x2_phys_0")&&!parseVramInstance(L"luid_0x0_0x1_phys_0#")&&!parseVramInstance(L"luid_0x0_0x1_phys_0_shared"));
 constexpr uint64_t gi=1073741824ULL;
 VramCapacity cap{a->luid,8*gi};
 std::vector<VramReading> rows{{*a,3*gi},{*b,gi}};
 auto r=matchVram(cap,rows);CHECK(r.capacityGiB&&*r.capacityGiB==8.&&r.usedGiB&&*r.usedGiB==3.&&r.percent&&*r.percent==37.5);
 rows={{{a->luid,0},uint64_t(0)}};
 r=matchVram(cap,rows);CHECK(r.usedGiB&&*r.usedGiB==0.&&r.percent&&*r.percent==0.);
 rows.push_back({{a->luid,0},uint64_t(0)});CHECK(matchVram(cap,rows).percent==0.);
 rows.push_back({{a->luid,0},gi});CHECK(!matchVram(cap,rows).percent); // contradictory duplicate
 rows={{{a->luid,0},gi},{{a->luid,1},gi}};r=matchVram(cap,rows);CHECK(r.capacityGiB&& !r.usedGiB&&!r.percent); // multi-node ambiguity
 rows={{{a->luid,0},9*gi}};CHECK(!matchVram(cap,rows).percent&&!matchVram(cap,rows).usedGiB); // no clamp
 rows={{{a->luid,0},std::nullopt}};CHECK(!matchVram(cap,rows).percent);
 rows={{{b->luid,3},gi}};CHECK(!matchVram(cap,rows).usedGiB); // wrong LUID
 CHECK(!matchVram(cap,rows,false).usedGiB);
 CHECK(!matchVram({a->luid,0},rows).capacityGiB);
 CHECK(!matchVram({a->luid,maxExactVramBytes+1},rows).capacityGiB);
 VramSlots ledger;ledger.update({cap,{b->luid,4*gi}});
 CHECK(ledger.entries()[0].present&&ledger.entries()[1].present&&ledger.entries()[0].luid==a->luid);
 ledger.update({{b->luid,4*gi}});CHECK(!ledger.entries()[0].present&&ledger.entries()[0].assigned&&ledger.entries()[1].present);
 ledger.update({{b->luid,4*gi},cap});CHECK(ledger.entries()[0].present&&ledger.entries()[1].present);
 ledger.update({cap,cap,{b->luid,4*gi}});CHECK(!ledger.entries()[0].present&&ledger.entries()[1].present);
 ledger.update({},false);CHECK(!ledger.entries()[0].present&&!ledger.entries()[1].present);
 std::vector<VramCapacity> many;for(uint32_t n=1;n<40;++n)many.push_back({{9,n},gi});ledger.clear();ledger.update(many);
 size_t n=0;for(auto &slot:ledger.entries())if(slot.present)++n;CHECK(n==maxVramAdapters);
 VramPoll poll;Sample sample;poll.start(false);poll.sample(sample);CHECK(sample.values.isEmpty()&&sample.unavailable.isEmpty());
#ifndef _WIN32
 poll.start(true);poll.sample(sample);CHECK(sample.values.value("gpu_0_vram_used_gib").isNull()&&sample.values.value("gpu_0_vram_capacity_gib").isNull()&&sample.values.value("gpu_0_vram_pct").isNull());
 CHECK(sample.unavailable.contains("gpu_0_vram_used_gib"));poll.stop();Sample after;poll.sample(after);CHECK(after.values.isEmpty());
#endif
 std::cout<<"PASS VRAM LUID/physical-node exact matching, valid zero/missing, duplicate/ambiguous/over-cap, hotplug slots and disabled provider\n";
}

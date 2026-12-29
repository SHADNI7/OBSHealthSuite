#pragma once
#include "gpu_system_math.h"
#include <array>
#include <limits>
#include <optional>
#include <vector>

// Portable, non-Windows tests validate matching and slot continuity. LUIDs
// are process-internal only; never export a hardware id or adapter name.
namespace doctor::detail {
inline constexpr std::size_t maxVramAdapters=8;
inline constexpr std::size_t maxVramRows=128;
inline constexpr uint64_t maxExactVramBytes=9007199254740991ULL;
struct VramLuid {
 uint32_t high=0,low=0;
 bool operator==(const VramLuid &o)const{return high==o.high&&low==o.low;}
};
struct VramInstance {
 VramLuid luid;uint32_t physical=0;
};
inline std::optional<VramInstance> parseVramInstance(std::wstring_view name){
 if(name.empty()||name.size()>maxGpuInstanceName)return std::nullopt;
 VramInstance r;
 if(!consume(name,L"luid_")||!uintField(name,r.luid.high,true)||
    !consume(name,L"_")||!uintField(name,r.luid.low,true)||
    !consume(name,L"_phys_")||!uintField(name,r.physical))return std::nullopt;
 // PerfLib may append an instance disambiguation suffix. It is not a
 // separate physical device and must not be summed.
 if(!name.empty()){
  uint32_t duplicate=0;
  if(!consume(name,L"#")||!uintField(name,duplicate)||!name.empty())return std::nullopt;
 }
 return r;
}
struct VramCapacity {
 VramLuid luid;uint64_t dedicatedBytes=0;
};
struct VramReading {
 VramInstance instance;std::optional<uint64_t> dedicatedBytes;
};
struct VramMeasures {
 std::optional<double> usedGiB,capacityGiB,percent;
};
inline std::optional<double> vramGiB(uint64_t bytes){
 if(bytes>maxExactVramBytes)return std::nullopt;
 return double(bytes)/1073741824.;
}
// DXGI's adapter-wide DedicatedVideoMemory is not a per-node capacity.
// Only one distinct physical node measurement may be associated with that
// capacity. Never combine unrelated LUIDs, shared memory, budgets or PIDs.
inline VramMeasures matchVram(const VramCapacity &capacity,const std::vector<VramReading> &rows,bool complete=true){
 VramMeasures result;
 if(!capacity.dedicatedBytes||capacity.dedicatedBytes>maxExactVramBytes)return result;
 result.capacityGiB=vramGiB(capacity.dedicatedBytes);
 if(!complete||rows.size()>maxVramRows)return result;
 std::optional<uint32_t> physical;std::optional<uint64_t> bytes;
 for(const auto &row:rows){
  if(!(row.instance.luid==capacity.luid))continue;
  if(!row.dedicatedBytes||*row.dedicatedBytes>maxExactVramBytes)return result;
  if(physical&&(*physical!=row.instance.physical||*bytes!=*row.dedicatedBytes))return result;
  physical=row.instance.physical;bytes=row.dedicatedBytes;
 }
 // A valid observed 0 is not a missing reading. Do not cap an incoherent
 // value to 100%; that would disguise unmatched capacity/usage.
 if(!bytes||*bytes>capacity.dedicatedBytes)return result;
 result.usedGiB=vramGiB(*bytes);
 result.percent=100.*(double(*bytes)/double(capacity.dedicatedBytes));
 return result;
}
struct VramSlot {
 VramLuid luid{};bool assigned=false,present=false;
 uint64_t capacity=0;
};
class VramSlots {
 std::array<VramSlot,maxVramAdapters> slots_{};
public:
 void clear(){slots_={};}
 const auto &entries()const{return slots_;}
 // On a hotplug preserve the numeric generic adapter label for a known
 // LUID for this monitoring run. Never silently reuse a disconnected slot.
 void update(const std::vector<VramCapacity> &capacities,bool complete=true){
  for(auto &slot:slots_){slot.present=false;slot.capacity=0;}
  if(!complete||capacities.size()>maxVramRows)return;
  for(size_t n=0;n<capacities.size();++n){
   const auto &cap=capacities[n];
   bool duplicate=false;for(size_t k=0;k<capacities.size();++k)if(k!=n&&capacities[k].luid==cap.luid){duplicate=true;break;}
   if(duplicate)continue; // DXGI identity ambiguous
   auto it=std::find_if(slots_.begin(),slots_.end(),[&](const auto &s){return s.assigned&&s.luid==cap.luid;});
   if(it==slots_.end())it=std::find_if(slots_.begin(),slots_.end(),[](const auto &s){return !s.assigned;});
   if(it!=slots_.end()){it->assigned=it->present=true;it->luid=cap.luid;it->capacity=cap.dedicatedBytes;}
  }
 }
};
} // namespace doctor::detail

#include "selected_popout_snapshot.h"
#include <iostream>
using namespace doctor;
using namespace doctor::ui_detail;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
 Settings s;s.compact=true;
 // Four mixed checked metrics incl high bits, same group, disabled group and
 // unavailable values. Selection depends only on actual displayed graph state.
 s.compactMetrics=favoriteBit(39)|favoriteBit(28)|favoriteBit(26)|favoriteBit(10)|favoriteBit(0)|favoriteBit(15);
 s.compactOrder={39,39,-1,26,10,28,400,0,15};
 s.overviewMetrics=favoriteBit(3);s.overviewOrder={3};s.enabledMetrics=MetricAll;
 auto a=selectedPopoutSnapshot(s,MetricDrops|MetricSystemNetwork|MetricCpu|MetricFps,QStringLiteral("bitrate_kbps"));
 CHECK(a.order==QVector<int>({39,26,10,28,0}));CHECK(a.keys()==QStringList({"network_drop_observed_pct","system_net_up_mbps","system_cpu_pct","render_frames_observed","fps"}));
 CHECK(a.mask==(favoriteBit(39)|favoriteBit(26)|favoriteBit(10)|favoriteBit(28)|favoriteBit(0)));
 CHECK(s.overviewMetrics==favoriteBit(3)&&s.overviewOrder==QVector<int>({3}));CHECK(s.compactOrder.size()==9);
 // Snapshot remains independent after subsequent source edits.
 s.compactMetrics=0;CHECK(selectedPopoutSnapshot(s,MetricAll,"bitrate_kbps").empty());CHECK(a.order.size()==5);
 s.compactMetrics=FavoriteAll;CHECK(selectedPopoutSnapshot(s,0,"bitrate_kbps").mask==0);CHECK(selectedPopoutSnapshot(s,1u<<30,"bitrate_kbps").empty());
 for(quint32 mask=0;mask<=MetricAll;++mask){
  auto r=selectedPopoutSnapshot(s,mask,"bitrate_kbps");quint64 expected=0;
  for(size_t n=0;n<favoriteSpecs.size();++n)if(mask&favoriteSpecs[n].group)expected|=favoriteBit(n);
  CHECK(r.mask==expected);CHECK(r.order==orderedSelectedIndices(expected,s.compactOrder));CHECK(r.empty()==(expected==0));
 }
 s.compact=false;s.expandedOrder={8,1,1,-1,6,0,4,3,7,5,2,100};
 const quint32 selected=MetricSystemNetwork|MetricBitrate|MetricDisk|MetricFps|MetricGpu;
 auto b=selectedPopoutSnapshot(s,selected,"record_bitrate_kbps");
 CHECK(b.order==QVector<int>({25,4,15,0,23}));
 CHECK(b.keys()==QStringList({"system_net_down_mbps","record_bitrate_kbps","disk_active_pct","fps","system_gpu_pct"}));
 CHECK(b.mask==(favoriteBit(25)|favoriteBit(4)|favoriteBit(15)|favoriteBit(0)|favoriteBit(23)));
 auto c=selectedPopoutSnapshot(s,selected,"bitrate_kbps");CHECK(c.order==QVector<int>({25,3,15,0,23}));
 CHECK(selectedPopoutSnapshot(s,MetricBitrate,"fps").empty());CHECK(selectedPopoutSnapshot(s,MetricBitrate,QString{}).empty());
 CHECK(selectedPopoutSnapshot(s,0,"record_bitrate_kbps").empty());
 const std::array<int,9> primary={0,4,6,10,23,13,15,20,25};
 for(quint32 mask=0;mask<=MetricAll;++mask){
  auto r=selectedPopoutSnapshot(s,mask,"record_bitrate_kbps");QVector<int> expected;quint64 bits=0;
  for(int n:orderedSelectedGroups(mask,s.expandedOrder)){expected.append(primary[n]);bits|=favoriteBit(primary[n]);}
  CHECK(r.order==expected&&r.mask==bits);CHECK(r.empty()==(mask==0));CHECK(orderedSelectedIndices(r.mask,r.order)==r.order);
 }
 std::cout<<"PASS selected popout: 1024 mask/mode combinations, high bits, exact visible record/stream, order+duplicates, empty, independent snapshot/no N/A omission\n";
}

// Optional Windows-native, read-only smoke. Only SystemPoll is constructed;
// no OBS startup, source/output/profile access, writes or test workload.
// Compile against the project's headers/QtCore, PDH and PSAPI.
#include "metrics.h"
#include <QCoreApplication>
#include <QTextStream>
#include <chrono>
#include <thread>
#include <cmath>

using namespace doctor;
static bool validRange(const QJsonValue &v,double low,double high){
 return v.isDouble()&&std::isfinite(v.toDouble())&&v.toDouble()>=low&&v.toDouble()<=high;
}
int main(int argc,char **argv){
 QCoreApplication app(argc,argv);QTextStream out(stdout),err(stderr);
#ifndef _WIN32
 out<<"SKIP: Windows SystemPoll counters are not available on this platform.\n";return 0;
#else
 detail::SystemPoll system;
 system.start(false,false,true,true);
 const char* keys[]={"disk_active_pct","disk_read_mbps","disk_write_mbps","disk_queue_depth","disk_latency_ms",
   "ram_load_pct","ram_available_gib","ram_total_gib","ram_commit_total_gib","ram_commit_limit_gib","ram_commit_pct","ram_page_reads_per_sec"};
 int validDisk=0,validRam=0;
 auto fail=[&](const QString &why){err<<"FAIL: "<<why<<"\n";system.stop();return 1;};
 for(int n=0;n<3;n++){
  std::this_thread::sleep_for(std::chrono::milliseconds(1100));
  Sample sample;sample.elapsedMs=(n+1)*1100;system.sample(sample);
  out<<"Sample "<<n+1<<" (PhysicalDisk _Total / system RAM)\n";
  for(auto key:keys){
   const QString k=QString::fromLatin1(key);const auto v=sample.values.value(k);
   if(v.isDouble()){
    const bool percent=k=="disk_active_pct"||k=="ram_load_pct"||k=="ram_commit_pct";
    if(!std::isfinite(v.toDouble())||v.toDouble()<0.||(percent&&v.toDouble()>100.))return fail(k+" out of valid range");
    if(k.startsWith("disk_"))++validDisk;else ++validRam;
    out<<"  "<<k<<" = "<<QString::number(v.toDouble(),'g',9)<<"\n";
   }else if(v.isNull()&&sample.unavailable.contains(k)){
    out<<"  "<<k<<" = N/A ("<<sample.unavailable.value(k).toString()<<")\n";
   }else return fail(k+" has neither numeric observation nor explicit N/A reason");
  }
  const auto avail=sample.values.value("ram_available_gib"),total=sample.values.value("ram_total_gib");
  if(avail.isDouble()&&total.isDouble()&&(total.toDouble()<=0.||avail.toDouble()>total.toDouble()))
   return fail("RAM available exceeds total");
  const auto usedCommit=sample.values.value("ram_commit_total_gib");
  const auto limitCommit=sample.values.value("ram_commit_limit_gib");
  const auto pctCommit=sample.values.value("ram_commit_pct");
  if(pctCommit.isDouble()){
   if(!usedCommit.isDouble()||!limitCommit.isDouble()||limitCommit.toDouble()<=0.||usedCommit.toDouble()>limitCommit.toDouble())
    return fail("Commit percentage without valid total/limit");
   const double expected=100.*usedCommit.toDouble()/limitCommit.toDouble();
   if(std::abs(expected-pctCommit.toDouble())>1e-6)return fail("Commit percentage does not match total/limit");
  }
  // The disabled CPU/GPU backends must not publish measurements in this test.
  for(auto key:{"system_cpu_pct","gpu_3d_pct","gpu_encode_pct","system_gpu_pct","system_net_down_mbps","system_net_up_mbps"})
   if(sample.values.contains(key))return fail(QString::fromLatin1(key)+" unexpectedly polled");
 }
 system.stop();
 // One independent read-only GPU phase. OBS process-specific counters refer
 // to this smoke executable PID, not obs64.exe; do not require them to exist.
 system.start(false,true,false,false);
 int validGpu=0;
 for(int n=0;n<3;n++){
  std::this_thread::sleep_for(std::chrono::milliseconds(1100));
  Sample sample;sample.elapsedMs=(n+1)*1100;system.sample(sample);
  for(auto key:{"system_gpu_pct","gpu_3d_pct","gpu_encode_pct"}){
   const QString k=QString::fromLatin1(key);const auto v=sample.values.value(k);
   if(v.isDouble()){
    if(!validRange(v,0.,100.))return fail(k+" out of valid range");
    if(k=="system_gpu_pct")++validGpu;
    out<<"  "<<k<<" = "<<QString::number(v.toDouble(),'g',9)<<"\n";
   }else if(v.isNull()&&sample.unavailable.contains(k)){
    out<<"  "<<k<<" = N/A ("<<sample.unavailable.value(k).toString()<<")\n";
   }else return fail(k+" has neither numeric observation nor explicit N/A reason");
  }
  for(auto key:{"system_cpu_pct","disk_active_pct","ram_load_pct","system_net_down_mbps","system_net_up_mbps"})
   if(sample.values.contains(key))return fail(QString::fromLatin1(key)+" unexpectedly polled in GPU phase");
 }
 system.stop();
 if(!validGpu)out<<"SKIP system GPU backend: no complete valid GPU counter snapshots; not a positive measurement test.\n";
 else out<<"PASS: Windows system GPU read-only smoke: "<<validGpu<<" complete snapshots in [0,100].\n";
 // System network is independent from CPU/GPU/Disk/RAM and OBS outputs.
 // Observe existing adapter counters; no DNS, sockets, ping or test traffic.
 system.start(false,false,false,false,true);
 int validNetwork=0;
 for(int n=0;n<3;n++){
  std::this_thread::sleep_for(std::chrono::milliseconds(1100));
  Sample sample;sample.elapsedMs=(n+1)*1100;system.sample(sample);
  const auto down=sample.values.value("system_net_down_mbps");
  const auto up=sample.values.value("system_net_up_mbps");
  if(n==0&&(down.isDouble()||up.isDouble()))return fail("First network snapshot must be baseline or unavailable");
  if(down.isDouble()||up.isDouble()){
   if(!down.isDouble()||!up.isDouble()||!std::isfinite(down.toDouble())||!std::isfinite(up.toDouble())||down.toDouble()<0.||up.toDouble()<0.)
    return fail("Network rates invalid or incomplete");
   ++validNetwork;
   out<<"  system_net_down_mbps = "<<QString::number(down.toDouble(),'g',9)<<"\n";
   out<<"  system_net_up_mbps = "<<QString::number(up.toDouble(),'g',9)<<"\n";
  }else if(down.isNull()&&up.isNull()&&sample.unavailable.contains("system_net_down_mbps")&&sample.unavailable.contains("system_net_up_mbps")){
   out<<"  system network = N/A ("<<sample.unavailable.value("system_net_down_mbps").toString()<<")\n";
  }else return fail("Network keys have neither paired rates nor explicit unavailable reasons");
  for(auto key:{"system_cpu_pct","gpu_3d_pct","system_gpu_pct","disk_active_pct","ram_load_pct"})
   if(sample.values.contains(key))return fail(QString::fromLatin1(key)+" unexpectedly polled in network-only phase");
 }
 system.stop();
 if(validNetwork)out<<"PASS: read-only system network smoke, validated "<<validNetwork<<" measured paired samples (including possible zero idle). No traffic generated.\n";
 else out<<"SKIP system network: no confirmed usable physical default-route interface/samples; explicit N/A, not a positive throughput measurement.\n";
 if(!validDisk)out<<"SKIP disk backend: no valid counters in this run.\n";
 if(!validRam)out<<"SKIP RAM backend: no valid counters in this run.\n";
 if(!validDisk&&!validRam){out<<"SKIP: no valid Windows disk/RAM counters; not a positive measurement test.\n";return 0;}
 out<<"PASS: Windows SystemPoll read-only smoke; validated "<<validDisk<<" disk and "<<validRam<<" RAM readings. Unavailable counters remain N/A.\n";
 return 0;
#endif
}

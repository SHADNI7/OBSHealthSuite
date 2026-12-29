#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#pragma comment(lib,"pdh.lib")
struct SystemStats {
 PDH_HQUERY query{};
 PDH_HCOUNTER engine{},memory{},cpu{};
 SystemStats(){
  if(PdhOpenQueryW(nullptr,0,&query))return;
  PdhAddEnglishCounterW(query,LR"(\GPU Engine(*)\Utilization Percentage)",0,&engine);
  PdhAddEnglishCounterW(query,LR"(\GPU Process Memory(*)\Dedicated Usage)",0,&memory);
  PdhAddEnglishCounterW(query,LR"(\Processor(_Total)\% Processor Time)",0,&cpu);
  PdhCollectQueryData(query);
 }
 ~SystemStats(){if(query)PdhCloseQuery(query);}
 void poll(double& load,double& gpu,double& enc,double& ram){
  if(!query||PdhCollectQueryData(query))return;
  PDH_FMT_COUNTERVALUE v{};
  if(cpu&&!PdhGetFormattedCounterValue(cpu,PDH_FMT_DOUBLE,nullptr,&v)&&v.CStatus<=1)load=v.doubleValue;
  QString pid=QString("pid_%1_").arg(GetCurrentProcessId());
  for(auto c:{engine,memory}){
   DWORD size=0,count=0;
   if(!c||PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&size,&count,nullptr)!=PDH_MORE_DATA)continue;
   QByteArray buf(size,0);auto items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
   if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&size,&count,items))continue;
   for(DWORD i=0;i<count;i++){
    QString name=QString::fromWCharArray(items[i].szName);
    auto value=items[i].FmtValue;
    if(!name.startsWith(pid)||value.CStatus>1)continue;
    if(c==memory)ram=std::max(0.,ram)+value.doubleValue/1048576.;
    else if(name.contains("engtype_3D"))gpu=std::max(gpu,value.doubleValue);
    else if(name.contains("engtype_VideoEncode"))enc=std::max(enc,value.doubleValue);
   }
  }
 }
};
#else
struct SystemStats{void poll(double&,double&,double&,double&){}};
#endif


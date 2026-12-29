#pragma once
// The orchestration is the exact production path and can be exercised with
// synthetic OBS APIs. Scene is retained through the modal editor; no write
// occurs before accepted callback, and target/duplicate are rechecked.
namespace hudstrip {
enum class Problem {NoScene, SceneChanged, Duplicate, NameUnavailable, CreateFailed, AddFailed};
inline J defaultPreset(){return J{{"version",2},{"layout",5},{"stats",false},{"stripHeight",48},{"valueSize",17},{"labelSize",11},{"radius",10},{"theme",0},{"rowSource",true}};}
template<class Ops> void open(Ops& ops){
 auto scene=ops.current();
 if(!scene){ops.notify(Problem::NoScene);return;}
 if(auto existing=ops.find(scene)){ops.editExisting(existing);return;}
 ops.editNew(defaultPreset(),[&ops,scene](J draft){
  if(ops.current()!=scene){ops.notify(Problem::SceneChanged);return;}
  if(ops.find(scene)){ops.notify(Problem::Duplicate);return;}
  QByteArray name;
  for(int n=1;n<=1000;++n){
   QByteArray candidate=n==1?QByteArray("HUD • Strip"):QByteArray("HUD • Strip ")+QByteArray::number(n);
   if(ops.nameFree(candidate)){name=candidate;break;}
  }
  if(name.isEmpty()){ops.notify(Problem::NameUnavailable);return;}
  draft["rowSource"]=true;draft["version"]=2;
  auto source=ops.create(name,draft);
  if(!source){ops.notify(Problem::CreateFailed);return;}
  if(!ops.append(scene,source,draft)){ops.notify(Problem::AddFailed);return;}
  ops.save();
 });
}
}
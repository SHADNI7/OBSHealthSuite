#include "observation.h"
#include <iostream>
using namespace doctor;
#define CHECK(x) do {if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": " #x "\n";return 1;}}while(0)
int main(){
 ObservationState a;CHECK(!a.active()&&!a.live()&&!a.formal());
 CHECK(!a.begin(ObservationKind::Idle));CHECK(!a.end());
 CHECK(a.begin(ObservationKind::Live));CHECK(a.active()&&a.live()&&!a.formal());
 // A single acquisition slot; changing dock presentation/visibility cannot
 // implicitly start another acquisition or reclassify the active samples.
 for(int i=0;i<1000;++i){CHECK(!a.begin(ObservationKind::Formal));CHECK(!a.begin(ObservationKind::Live));}
 CHECK(a.end()&&!a.active());CHECK(a.begin(ObservationKind::Formal));CHECK(a.formal()&&!a.live());
 CHECK(!a.begin(ObservationKind::Live));CHECK(a.end());CHECK(a.begin(ObservationKind::Live));
 CHECK(a.end());CHECK(!a.active()&&!a.end());
 std::cout<<"PASS single acquisition slot: live/formal exclusivity, duplicate start rejected, stop and switch transitions\n";
}

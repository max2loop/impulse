#include "../Source/Impulse/WeaponArt.h"
#include "../Source/Impulse/MatchRules.h"
#include <cassert>
#include <iterator>
int main(){
 using namespace PulseArt;
 static_assert(std::size(Models)==std::size(PulseRules::Items));
 for(int i=0;i<6;++i){
    const Shape& s=Models[i]; int flash=0;
    for(int j=0;j<s.count;++j){
       auto b=s.parts[j];assert(b.length>0&&b.height>0&&b.width>0);
       flash+=b.motion==Spark;
    }
    assert(flash==(i<4));
    auto idle=Sample(i,2,0,.36f);
    assert(!idle.kick&&!idle.cycle&&!idle.drop&&!idle.clip&&!idle.tilt);
    assert(Sample(i,.06f,0,.18f).kick>0&&Sample(i,2,0,.18f).drop>.99f);
    if(i<4){
       PulseRules::Loadout gear;gear.credits=5000;
       assert(gear.Select(i,true));gear.Tick(.37f);assert(gear.Use());
       gear.Reload();gear.Tick(gear.reload*.5f);
       assert(Sample(i,2,gear.reload,.36f).clip>.98f);
       gear.Tick(2);assert(!gear.reload&&gear.ammo[i]==PulseRules::Items[i].capacity);
    }
 }
}

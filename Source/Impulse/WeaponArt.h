#pragma once
#include <cmath>

// Local coordinates in cm. X runs forward, Z up. The grip is the pivot.
namespace PulseArt {
enum Paint { Slate, Carbon, Steel, Orange, Ice, Edge, Light };
enum Motion { Fixed, Clip, Slide, Pump, Spark, Bolt, Arrow };
struct Block {
 double x,y,z, length,width,height;
 Paint paint;
 double pitch=0;
 Motion motion=Fixed;
};
inline constexpr Block Pistol[]={
 {0,0,-5,4,3.8,12,Carbon,12},{0,0,-10,5,4,2,Orange,0,Clip},
 {6,0,1,18,4,4,Slate},{6,0,4,20,4.2,3,Steel,0,Slide},
 {7,-2.16,4,12,.25,.7,Orange,0,Slide},{7,2.16,4,12,.25,.7,Orange,0,Slide},
 {14,0,6,1,1.3,1.4,Ice,0,Slide},{-2,0,6,2,3,1.5,Carbon,0,Slide},
 {5,0,-3,7,1,1,Slate},{8,0,-1.5,1,1,3,Slate},
 {16,0,3.6,3,2.8,2.8,Carbon},{20,0,3.6,5,4,4,Light,0,Spark}
};
inline constexpr Block Scatter[]={
 {-7,0,-1,12,5,6,Slate,10},{0,0,-4,4,4,12,Carbon,15},
 {6,0,1,17,6,7,Steel},{6,0,5,14,4,1.5,Orange},
 {26,0,2.6,27,3.4,3.4,Carbon},{23,0,-1.4,22,3,3,Slate},
 {24,0,-2,13,5.6,4.2,Orange,0,Pump},
 {20,0,-2,1.3,6,4.6,Slate,0,Pump},{28,0,-2,1.3,6,4.6,Slate,0,Pump},
 {37,0,2.6,5,4,4,Steel},{36,0,5,1.5,1,1.6,Ice},
 {6,0,-3,8,4,2,Carbon,0,Clip},{43,0,2.6,7,6,6,Light,0,Spark}
};
inline constexpr Block Auto[]={
 {-8,0,1,13,4,4,Slate},{-13,0,0,3,5,9,Carbon},
 {0,0,-5,4,4,11,Carbon,15},{6,0,2,18,5,7,Slate},
 {9,0,-7,6,4,13,Steel,12,Clip},{11,0,-13,6.6,4.4,2,Orange,12,Clip},
 {21,0,2,14,5,5,Steel},{20,0,2,8,5.3,1.5,Ice},
 {30,0,2.5,10,3,3,Carbon},{35,0,2.5,5,4,4,Slate},
 {7,0,6,15,3,1,Carbon},{3,0,8,3,3,3,Steel},
 {24,0,6,1,1,3,Ice},{8,3,3,4,2,1,Orange,0,Slide},
 {40,0,2.5,5,4,4,Light,0,Spark}
};
inline constexpr Block Rifle[]={
 {-8,0,0,13,4,6,Carbon},{0,0,-5,4,4,11,Slate,14},
 {10,0,1,28,5,6,Steel},{21,0,0,10,5.2,2,Orange},
 {8,0,-5,7,4,7,Carbon,0,Clip},{7,0,5,9,3,4,Slate},
 {9,0,9,19,4,4,Carbon},{17,0,9,6,6,6,Slate},{-1,0,9,4,5,5,Slate},
 {-3,0,9,.5,3.7,3.7,Ice},{4,4,3,3,4,2,Orange,0,Bolt},
 {34,0,2,22,2.6,2.6,Carbon},{45,0,2,7,4,4,Slate},
 {51.5,0,2,6,5,5,Light,0,Spark}
};
inline constexpr Block Bow[]={
 {0,0,0,4,4,15,Carbon},{1,0,9,5,4,6,Orange},{1,0,-9,5,4,6,Orange},
 {0,0,17,14,3,3,Steel,103},{0,0,-17,14,3,3,Steel,-103},
 {-4,0,28,11,2,2,Slate,119},{-4,0,-28,11,2,2,Slate,-119},
 {-7,0,33,4,3,4,Ice},{-7,0,-33,4,3,4,Ice},
 {2,-2.6,2,33,.65,.65,Steel,0,Arrow},{19,-2.6,2,4,1.6,1.6,Ice,0,Arrow},
 {-12,-2.6,2,4,.9,2,Orange,0,Arrow}
};
inline constexpr Block Blade[]={
 {0,0,0,12,3,3,Carbon},{-5,0,0,2,3.4,3.4,Orange},
 {5,0,0,1.6,4,8,Slate},{12,0,1,13,1.3,4,Steel},
 {13,0,-1,15,.8,1,Edge},{20,0,.4,6,.9,2.5,Steel,-19},
 {23,0,-.55,3,.6,1.2,Edge,-19},{11,-.72,1.5,9,.3,.7,Ice}
};
inline constexpr int Capacity=16;
struct Shape { const Block* parts; int count; };
template<int N> constexpr Shape Make(const Block (&b)[N]){
 static_assert(N<=Capacity);return {b,N};
}
inline constexpr Shape Models[]={Make(Pistol),Make(Scatter),Make(Auto),Make(Rifle),Make(Bow),Make(Blade)};
inline float Wave(float t){return t<=0||t>=1?0.f:std::sin(t*3.14159265f);}
struct Pose {float kick,cycle,tilt,drop,clip;};
inline Pose Sample(int id,float age,float remaining,float swap){
 const float duration=id==1?1.7f:1.35f;
 const float reload=remaining>0?1-remaining/duration:0;
 const float tilt=Wave(reload);
 const float kick=Wave(age/(id==2?.135f:id==5?.32f:id==4?.28f:.22f));
 const float cycle=Wave((age-.09f)/(id==4?.95f:.48f));
 return {kick,cycle,tilt,Wave(swap/.36f),Wave((reload-.15f)/.68f)};
}
}

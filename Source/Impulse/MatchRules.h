#pragma once
namespace PulseRules {
struct Item { int price, capacity, power; float interval; };
inline constexpr Item Items[]={{1000,10,25,.52f},{2000,6,13,.8f},{3000,30,14,.14f},{5000,5,90,.95f},{0,0,17,1.15f},{0,0,35,.42f}};
struct Loadout {
    int hp=100, credits=1000, active=4, mask=48;
    int ammo[4]{}, reserve[4]{};
    float wait=0, reload=0;
    bool Has(int i) const {return i>=0 && i<6 && (mask&(1<<i));}
    void Fill(int i){if(i>=0 && i<4){ammo[i]=Items[i].capacity;reserve[i]=2*ammo[i];}}
    void Spawn(bool survived){
        if(!survived){mask=48; active=4;}
        hp=100;wait=reload=0;
        for(int i=0;i<4;i++){ammo[i]=reserve[i]=0;if(Has(i))Fill(i);}
    }
    bool Select(int i,bool shop){
        if(!hp||i<0||i>5)return false;
        if(!Has(i)){
            if(!shop||credits<Items[i].price)return false;
            credits-=Items[i].price;mask|=1<<i;Fill(i);
        }
        if(i!=active){active=i;reload=0;if(wait<.36f)wait=.36f;}
        return true;
    }
    void Reload(){
        if(active<4 && !reload && ammo[active]<Items[active].capacity && reserve[active]>0)
            reload=active==1?1.7f:1.35f;
    }
    void Tick(float dt){
        if(wait>0)wait=wait>dt?wait-dt:0;
        if(reload>0 && (reload-=dt)<=0){
            reload=0;
            int n=Items[active].capacity-ammo[active];
            if(n>reserve[active])n=reserve[active];
            ammo[active]+=n;reserve[active]-=n;
        }
    }
    bool Use(){
        if(!hp||wait>0||reload>0)return false;
        if(active<4){if(!ammo[active]){Reload();return false;}--ammo[active];}
        wait=Items[active].interval;return true;
    }
    void Result(bool won){credits+=won?2000:600;Spawn(hp>0);}
};
}

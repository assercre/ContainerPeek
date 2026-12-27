#include "../src/DevicePanel.h"
#include <cassert>
#include <fstream>
#include <iostream>

using namespace peek;
using namespace peek::device;
using namespace std::chrono;

static Clock::time_point at(int ms){return Clock::time_point{}+milliseconds(ms);}
static Preview block(int x,int n,int cool,int lock=0){
    Preview p{{0,x,80,0},false,std::vector<Slot>(5)};
    if(n)p.slots[0]={"minecraft:stone",uint8_t(n)};
    p.machine=machines::hopper(lock,cool,0);
    return p;
}
static Preview cart(uint64_t id,int n,bool locked=false){
    auto p=block(0,n,0);
    p.machine=machines::hopperCart(locked);
    p.target=forEntity(0,id);
    return p;
}
int main(int argc,char** argv){
    for(int sign:{-1,0,1}){
        HopperMotion h;
        // Six seconds, ten frames per observation. Balanced flow still
        // has a steady 2.5 cycles/sec without an inventory delta.
        for(int ms=0;ms<6000;ms+=10){
            auto p=block(0,20+sign*(ms/400),4-(ms/100)%4);
            auto flow=h.sample(p,at(ms));
            if(ms<800)assert(h.rate.tenths<0);
            else{
                assert(h.rate.tenths==25);
                assert(flow==(sign<0?Flow::Sending:sign?Flow::Receiving:Flow::Unknown));
                assert(h.rate.label(loc::Lang::Chinese)=="约2.5 次/秒");
            }
        }
        h.sample(block(0,12,4),at(6000));assert(h.rate.tenths==25);
        h.sample(block(0,12,4),at(6450));
        h.sample(block(0,12,4),at(6800));assert(h.rate.tenths==-1);
    }
    for(int what=0;what<7;++what){
        HopperMotion h;
        for(int i=0;i<=10;++i)h.sample(cart(8,4+i*2),at(i*100));
        assert(h.rate.tenths==200);
        assert(h.rate.label(loc::Lang::Chinese)=="净吸收约20 件/秒");
        for(int lang=0;lang<5;++lang)assert(h.rate.label(loc::Lang(lang)).find("20")!=std::string::npos);
        auto p=cart(8,20);
        if(what==0)p.target=forEntity(0,9);
        if(what==1)p.machine=machines::hopperCart(true);
        if(what==2)p.slots.resize(4);
        if(what==3)p.pendingLoot=true;
        h.sample(p,at(what==4?2000:what==5?900:1100),what==6);
        assert(h.rate.label(loc::Lang::Chinese).empty());
    }
    HopperMotion moving;
    for(int i=0;i<=20;++i)moving.sample(cart(8,20+std::min(i,10)),at(i*100));
    assert(moving.rate.tenths==0);
    for(int i=0;i<=10;++i)moving.sample(cart(8,30-i),at(2000+i*100));
    assert(moving.rate.tenths==0);
    std::cout<<"PASS: hopper directions, cooldown, cart rolling net, frozen/locked/cross-target resets and stale data\n";
    if(argc>1)for(int step:{1,2}){
        std::array<HopperMotion,4> taps{};
        std::array<int,4> measured{};
        std::ifstream data(argv[1]);
        int tick,x,n,lock,cool,move,speed;
        while(data>>tick>>x>>n>>lock>>cool>>move>>speed){
            if(tick%step)continue;
            auto p=block(x,n,std::max(0,cool),lock);
            auto decoded=decode(encode(p,true,true,true),true);
            assert(decoded);
            auto& h=taps[x/3];
            h.sample(*decoded,at(tick*50));
            if(h.rate.tenths<0)continue;
            assert(!lock && cool>0 && h.rate.tenths==25);
            ++measured[x/3];
        }
        assert(data.eof() && measured[0] && measured[1] && measured[2] && !measured[3]);
        std::cout<<"PASS: recorded BDS step "<<step<<", 2.5/s samples "<<measured[0]
                 <<" outbound, "<<measured[1]<<" inbound, "<<measured[2]<<" balanced\n";
    }
}

#include "../src/WorkBudget.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace peek;
using namespace std::chrono_literals;
int main(){
    auto t=Clock::time_point{}+100s;
    camera::Pose p{0,{125.25,77.25,-204.5},{0,0,1}};
    Target a{0,125,77,-201}, b{0,126,77,-201};
    work::Relay relay;
    work::Ray memo;
    work::Display displays;
    int casts=0,reads=0,sends=0,original=0;
    auto prev=t-1s;
    auto next=t;
    auto cast=[&](){++casts;return sightLine(p.dim,a,p.eye,p.forward,cameraReach);};
    auto read=[&](Target target){
        ++reads;Preview snapshot{target};
        snapshot.slots.resize(3);snapshot.slots[0].id="minecraft:stone";snapshot.slots[0].count=1;
        return std::optional{snapshot};
    };
    constexpr int fps=144;
    camera::Lease remote;
    for(int i=0;i<fps*10;++i){
        auto now=t+std::chrono::nanoseconds(int64_t(i)*1000000000/fps);
        auto tick=i*20/fps;
        if(now>=next){next=now+80ms;++original;}
        if(relay.due(p,now)){
            if(sends)assert(now-prev<225ms);
            assert(remote.update(camera::serialize(p),now));
            prev=now;
            relay.mark(p,now);++sends;
        }
        assert(remote.active(now));
        auto ray=memo.trace(10,tick,now,p,cast);
        assert(ray.direct==a);displays.sample(a,tick,now,read);
        assert(displays.view({})->target==a);
    }
    assert(original==120 && sends==50 && casts==200 && reads==200);
    std::cout<<"10s at 144 fps / 20 tps, static: ray tests 1440 -> "<<casts
             <<", shelf samples 1440 -> "<<reads<<", pose packets "<<original<<" -> "<<sends<<"\n";
    auto now=t+10s;
    auto moved=p;moved.eye[0]+=.0001;
    assert(relay.due(moved,now));
    relay.mark(moved,now);
    assert(!relay.due(p,now+79ms) && relay.due(p,now+80ms));
    assert(relay.stop() && !relay.stop() && relay.due(moved,now));
    assert(remote.update("off",now)&&!remote.active(now));
    memo.trace(10,201,now,p,cast);
    memo.trace(10,201,now+1ms,moved,cast);
    memo.trace(11,201,now+2ms,moved,cast);
    memo.trace(11,201,now+52ms,moved,cast);
    moved.dim=2;memo.trace(11,201,now+53ms,moved,cast);
    moved.forward={1,0,0};memo.trace(11,201,now+54ms,moved,cast);
    assert(casts==206);
    displays.sample(a,204,now,read);
    displays.sample(b,204,now+1ms,read);
    assert(displays.view({})->target==b && reads==202);
    displays.sample({},204,now+2ms,read);
    assert(!displays.view({}));
    auto getBundle=[&](Target t){Preview v{t};v.slots.push_back(Slot{"minecraft:bundle",1});return std::optional{v};};
    displays.sample(a,204,now+3ms,getBundle);
    assert(displays.bundle);
    auto one=*getBundle(a);
    one.slots[0].contents.push_back({0,"minecraft:copper_ingot",2});
    auto extra=std::make_shared<Preview const>(one);
    assert(displays.view(extra)->slots[0].contents.front().count==2);
    assert(displays.view({})->slots[0].contents.empty());
    one.slots[0].contents.front().count=7;
    extra=std::make_shared<Preview const>(one);
    assert(displays.view(extra)->slots[0].contents.front().count==7);
    displays.reset();
    assert(!displays.view({}));
    std::cout<<"PASS: movement, camera lease, tick rollover, world change, bundle updates, empty aim\n";
}

#include "../src/Flight.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <thread>
using namespace peek;
using namespace peek::camera;
class IClientInstance {};
int main(){
    assert(chooseInternal(0,false) && !chooseInternal(0,true));
    assert(chooseInternal(1,false) && chooseInternal(1,true));
    assert(!chooseInternal(2,false) && !chooseInternal(2,true));
    for(int fps:{24,30,60,144,240})for(int speed:{1,8,40})for(bool boost:{false,true})
    for(int x=-1;x<=1;x++)for(int z=-1;z<=1;z++)for(int y=-1;y<=1;y++){
        FlightPath p;
        assert(p.begin({0,{10,64,9},{0,0,1}}));
        for(int i=0;i<fps;++i)p.advance(1./fps,{double(z),double(x),double(y),boost},speed);
        double d=distance(p.view.eye,{10,64,9});
        assert(std::abs(d-((x||y||z)?speed*(boost?3.:1.):0.))<1.e-6);
        assert((x==0 || x*(p.view.eye[0]-10)<0) && (z==0 || z*(p.view.eye[2]-9)>0));
        assert(y==0 || y*(p.view.eye[1]-64)>0);
    }
    FlightPath p;
    assert(!p.begin({0,{1,2,3},{0,0,0}}));
    assert(!p.begin({0,{NAN,2,3},{0,0,1}}));
    assert(p.begin({1,{0,100,2},{0,0,1}}));
    assert(!p.face({0,0,0}) && !p.face({0,NAN,0}));
    assert(p.face({-.6,.8,0}));
    p.advance(.02,{1},8);
    assert(p.view.eye[0]<0 && p.view.eye[1]==100 && p.view.eye[2]==2);
    assert(p.face({0,1,0}));
    p.advance(.02,{1},8);
    assert(std::abs(p.delta()[0]+.32)<1e-7);
    for(int i=0;i<5000;i++){
        auto before=p.view.eye;
        double a=i*.006,b=std::sin(i*.012)*1.55;
        assert(p.face({std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b)}));
        p.advance(i%2?.016:1,{1,-1,0,i%2==1},8);
        assert(valid(p.view) && distance(before,p.view.eye)<=.08*24+.001 && p.view.eye[1]==100);
        auto r=parse(serialize(p.view));
        assert(r && length(r->forward)>.999 && distance(r->eye,p.view.eye)<.002);
    }
    IClientInstance c,other;
    using namespace std::chrono_literals;
    auto t=Clock::now()-350ms;
    Pose start{0,{5,66,5},{0,0,1}};
    assert(flight.begin(&c,start,t) && !flightPose(&other));
    assert(!flight.begin(&other,start,t));
    assert(!flight.input(&other,{1},t) && !flight.observe(&other,{1,0,0}));
    assert(flight.input(&c,{1},t));
    assert(flight.update(&c,0,10,true,t+40ms));
    auto frozen=flightPose(&c);
    assert(frozen && frozen->eye==start.eye && frozen->forward==start.forward);
    auto step=flight.update(&c,0,10,false,t+80ms);
    assert(step && std::abs((*step)[2]-.4)<1e-7);
    assert(std::abs(flightPose(&c)->eye[2]-5.4)<1e-7);
    assert(flight.observe(&c,{-1,0,0}));
    auto turned=flight.update(&c,0,10,false,t+120ms);
    assert(turned && std::abs((*turned)[0]+.4)<1.e-7);
    assert(flight.update(&c,0,10,false,t+300ms)==turned);
    assert(!flight.update(&c,1,10,false,t+320ms) && flight.stop());
    assert(flight.begin(&c,start,t-2s));
    assert(!flightPose(&c) && !flight.observe(&c,{1,0,0}));
    assert(!flight.update(&c,0,10,false,t) && flight.stop());
    assert(flight.begin(&c,start,Clock::now()));
    std::thread input([&]{for(int i=0;i<10000;++i)flight.input(&c,{1,-1},Clock::now());});
    std::thread render([&]{for(int i=0;i<10000;++i){
        flight.observe(&c,{1,0,0});if(auto a=flightPose(&c))assert(valid(*a));
    }});
    for(int i=0;i<10000;++i)flight.update(&c,0,8,false,Clock::now());
    input.join();render.join();
    assert(flight.stop() && !flight.enabled() && !flightPose(&c) && !flight.stop());
    std::cout<<"PASS: 810 flight combinations, 5000 aim/relay frames, Alt, boost, dimensions, stalling, input/render concurrency, Lamium fallback\n";
}
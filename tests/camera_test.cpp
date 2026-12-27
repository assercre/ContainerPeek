#include "../src/CameraRay.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace peek;
using namespace peek::camera;
using namespace std::chrono_literals;

int main(){
    Pose f{0,{1300.25,92.75,-950.5},{0,0,-1}};
    assert(inWorld(f,0) && !inWorld(f,1));
    auto bytes=serialize(f);
    assert(bytes.size()==56);
    auto p=parse(bytes);
    assert(p && p->eye==f.eye && p->forward==f.forward && p->dim==f.dim);
    for(size_t n=0;n<bytes.size();++n)assert(!parse(bytes.substr(0,n)));
    assert(!parse(bytes+'0'));
    auto bad=bytes;bad[21]='q';assert(!parse(bad));
    bad=bytes;bad.replace(8,8,"0000c07f");assert(!parse(bad));
    bad=bytes;bad.replace(48,8,"00000000");assert(!parse(bad));
    bad=bytes;bad.replace(48,8,"0000807f");assert(!parse(bad));
    bad=bytes;bad.replace(48,8,"00000040");assert(!parse(bad));
    auto now=Clock::time_point{}+20s;
    Lease relay;
    assert(!relay.active(now));
    assert(relay.update(bytes,now) && relay.active(now+440ms));
    assert(!relay.update("invalid",now+50ms) && !relay.active(now+451ms));
    assert(relay.update(bytes,now+500ms) && relay.update("off",now+501ms));
    assert(!relay.active(now+502ms));
    // Camera coordinates have no distance relation to the player.
    for(int x:{0,12,128,256,2048,50000,-13000}){
        Pose g{2,{x+.5,70.5,-3.5},{0,0,1}};
        auto v=parse(serialize(g));
        assert(v && inWorld(*v,2));
        auto ray=sightLine(2,{},v->eye,v->forward,6);
        std::vector<Target> crossed;
        walk(ray,[&](Target t){crossed.push_back(t);return true;});
        assert(crossed.size()==7 && crossed.front().z==-4 && crossed.back().z==2);
        for(auto t:crossed)assert(t.x==x && t.y==70);
        Preview body{Target{2,x+1,70,-2}};
        Preview cameraBox{Target{2,x,70,0}};
        ray.direct=cameraBox.target;
        assert(matches(cameraBox,ray) && !matches(body,ray));
        ray.direct.reset();
        assert(!matches(cameraBox,ray) && !matches(body,ray));
        auto chestBehindWall=Target{2,x,70,1};
        walk(ray,[&](Target t){
            assert(t!=chestBehindWall);
            if(t.z!=-1)return true;
            ray.direct=t;return false;
        });
        assert(!matches(cameraBox,ray));
    }
    for(int i=-100;i<=100;++i){
        auto ray=sightLine(0,{},Point{.1,64.9,-.5},Point{double(i),-100,30},6.);
        auto end=at(ray,ray.limit);
        int count=0;Target last{};
        walk(ray,[&](Target t){last=t;++count;return true;});
        assert(count<=16 && count>0);
        assert(last.x==int(std::floor(end[0])) && last.y==int(std::floor(end[1])) && last.z==int(std::floor(end[2])));
    }
    static_assert(cameraReach==15. && bodyReach==6.);
    for(int reach=1;reach<=maxViewDistance;++reach) {
        auto ray=sightLine(0,{},Point{0.125,20.04,0.08},{1,1,1},reach);
        assert(ray.limit==reach);
        auto end=at(ray,reach);
        Target last{};
        walk(ray,[&](Target t,double d){last=t;assert(d<=reach);return true;});
        assert(last.x==int(std::floor(end[0])) && last.y==int(std::floor(end[1])) && last.z==int(std::floor(end[2])));
    }
    assert(sightLine(0,{},Point{},Point{1,1,1},999).limit==64);
    int maxCells=0;
    for(int x=-45;x<=45;++x)for(int z=-45;z<=45;++z){
        auto ray=sightLine(0,{},Point{-.43,71.153,-51.19},{double(x),-41.,double(z)},cameraReach);
        assert(ray.limit==15.);
        int count=0;Target last{};double entry=0;
        walk(ray,[&](Target t,double d){assert(d>=entry && d<=15.);entry=d;++count;last=t;return true;});
        auto end=at(ray,15.);
        assert(last.x==int(std::floor(end[0])) && last.y==int(std::floor(end[1])) && last.z==int(std::floor(end[2])));
        maxCells=std::max(count,maxCells);
    }
    assert(maxCells>16 && maxCells<sightCellBudget);
    Target left{0,-2,65,-2},right{0,-1,65,-2};
    auto line=sightLine(0,{},Point{-1,65.4,-16.9},{0,0,1},cameraReach);
    double depth{};
    assert(seamHit(line,left,right,&depth) && depth>14.9 && depth<=15.);
    line.limit=bodyReach;assert(!seamHit(line,left,right));
    line.limit=15.;line.seamsChecked=true;
    int calls=0;auto result=resolveSight(line,[&](Target){++calls;return std::optional{left};});
    assert(!result && !calls && !matches(Preview{left,false,{},right},line));
    line.direct=right;
    assert(matches(Preview{left,false,{},right},line));
    std::cout<<"PASS: 6-block player, 1-64 adjustable camera (15 default), 8281 long rays, max "<<maxCells<<" cells, paired seam, occlusion, lease and dimension\n";
}

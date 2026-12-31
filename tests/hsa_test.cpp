#include "../src/HsaMap.h"
#include "../src/Localize.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace peek::hsa;
int main(){
    for(int x=-4097;x<=4097;++x)assert(chunk(x)==int(std::floor(x/16.)));
    assert((center(1,-.01,-16.01)==Center{1,-1,-2}));
    assert(!center(0,NAN,0) && !center(1,31000000,0));
    assert(structure("minecraft:swamp_hut")==Kind::Hut);
    assert(structure("WitchHut")==Kind::Hut);
    assert(structure("minecraft:pillager_outpost")==Kind::Outpost);
    assert(structure("minecraft:monument")==Kind::Monument);
    assert(structure("OceanMonument")==Kind::Monument);
    assert(structure("Nether_Fortress")==Kind::Fortress);
    assert(structure("minecraft:fortress")==Kind::Fortress);
    for(auto id:{"custom:monument","temple","minecraft:village","monumental","minecraft:stronghold"})
        assert(structure(id)==Kind::Other);
    std::cout<<"PASS: signed chunks, registry identifiers and unknown IDs\n";
    FocusOptions f;assert(!f.showHsa());f.hsa=true;assert(f.showHsa());
    f.hsaOther=f.hsaFortress=f.hsaHut=f.hsaOutpost=f.hsaMonument=false;assert(!f.showHsa());
    f.hsaOutpost=true;assert(f.showHsa() && visible(Kind::Outpost,f) && !visible(Kind::Other,f));
    for(auto title:titles)for(int i=0;i<5;++i)assert(!loc::text(title,loc::Lang(i)).empty());
    Center origin{1,-1,-1};
    Snapshot s{origin};
    Pos a{-16,64,-1},b{-16,88,-1},c{-5,67,-3};
    Box lower{{-16,64,-9},{-12,72,-1},Kind::Fortress},upper{{-16,72,-9},{-12,88,-1},Kind::Outpost};
    recordChunk(s,origin,true,{a,b,a,a,c},{lower,upper,lower,{{-7,80,-3},{-6,84,-1},Kind::Other}});
    assert(!s.partial && s.points.size()==3 && s.boxes.size()==2);
    assert((s.points[0]==Spot{a,Kind::Fortress,3} && s.points[1]==Spot{b,Kind::Outpost,1}));
    assert(s.points[2].kind==Kind::Other);
    Snapshot v{origin};
    {
        Center tower{0,24,26};
        Snapshot post{tower};
        Box piece{{384,63,417},{399,84,431},Kind::Outpost};
        Box whole{{384,63,416},{399,319,431},Kind::Outpost};
        recordChunk(post,tower,true,{{392,81,424},{392,81,424},{385,316,416}},{piece,piece},{whole});
        assert(!post.partial && post.boxes.size()==1 && post.boxes.front()==piece);
        assert(post.points.size()==2 && post.points.front().count==2);
        assert(post.points.back().kind==Kind::Outpost && !boundary(post.points.back(),post.boxes));
    }
    recordChunk(v,origin,true,{}, {lower});
    assert(v.points.empty() && v.boxes.size()==1);
    recordChunk(v,origin,false,{{-16,72,-1},c}, {lower,upper},{{{-18,0,-16},{3,100,15},Kind::Monument}});
    assert(v.points[0].kind==Kind::Other && v.points[1].kind==Kind::Monument && v.boxes.size()==1);
    recordChunk(v,origin,true,{{0,80,-1}},{});assert(v.partial && v.points.size()==2);
    auto sight=sightLine(1,{}, {-15.5,63.5,-.5},{0,1,0},6);
    assert(rank(a,sight)<rank(b,sight) && rank(b,sight)<rank(c,sight));
    assert(rank(c,sight)>0);
    std::cout<<"PASS: inclusive edges, overlapping layers, repeats, visual filters, selection, no synthetic points\n";
    {
        Snapshot edge{origin};
        Box piece{{-19,40,-5},{16,79,2},Kind::Hut};
        Box anon=piece;anon.kind=Kind::Other;
        Box clipped{{-16,40,-5},{-1,79,-1},Kind::Hut};
        recordChunk(edge,origin,true,{{-1,55,-1}},{anon,piece,anon,{{1,20,1},{6,29,6},Kind::Outpost}});
        assert(edge.points.size()==1 && edge.points[0].kind==Kind::Hut);
        assert(!edge.partial && edge.boxes.size()==1 && edge.boxes[0]==clipped);
        assert(Snapshot::unpack(edge.pack(8),{8,1,true},origin)==edge);
        recordChunk(edge,{1,0,0},true,{{0,55,0}},{piece,anon});
        assert((edge.boxes.size()==2 && edge.boxes[1]==Box{{0,40,0},{15,79,2},Kind::Hut}));
        edge.origin={1,0,0};
        auto next=edge.overlap({1,1,0},1);
        assert(next.points.size()==1 && next.points.front().at.x==0 && next.boxes.size()==1 && next.partial);
        assert(edge.overlap({0,0,0},2).points.empty() && edge.overlap({1,2,0},2).boxes.empty());
        recordChunk(edge,origin,true,{{-13,64,-14}},{{{-16,-100,-16},{-1,412,-1},Kind::Hut}});
        assert(edge.points.back().kind==Kind::Other && edge.boxes.size()==2);
        std::cout<<"PASS: signed seam clipping, typed/anonymous deduplication, invalid bounds and overlap isolation\n";
    }
    Request q{123,2,true};
    assert(Request::parse(q.wire())==q);
    for(auto bad:{"","H 0 1 1","H -1 2 0","H 8 0 1","H 8 3 0","H 3 1 2","H 4 1 0 x","H 2147483648 1 1","A 4 1 1"})
        assert(!Request::parse(bad));
    auto wire=s.pack(q.serial);
    assert(Snapshot::unpack(wire,q,origin)==s);
    assert(!Snapshot::unpack(wire,{124,2,true},origin));
    assert(!Snapshot::unpack(wire,{123,2,false},origin));
    assert(!Snapshot::unpack(wire,q,{0,-1,-1}) && !Snapshot::unpack(wire,q,{1,-1,0}));
    for(size_t i=0;i<wire.size();++i)assert(!Snapshot::unpack(std::string_view(wire).substr(0,i),q,origin));
    for(auto bad:{"-1 0","97 0","0 93","1 0 50 65 0 1 1","1 0 0 0 0 1 0","1 0 0 0 0 5 2",
                  "1 0 0 0 0 1 256","2 0 1 2 3 2 1 1 2 3 2 1","0 1 0 0 0 16 0 0 2","0 1 1 0 0 0 1 1 0",
                  "0 1 0 0 0 0 4096 0 0","0 0 x","1 0 -2147483648 1 1 0 1"})
        assert(!Snapshot::unpack(std::string("H 123 1 -1 -1 0 ")+bad,q,origin));
    assert(!Snapshot::unpack(std::string(8193,' '),q,origin));
    assert(Snapshot::unpack(Snapshot{origin}.pack(123),q,origin)->points.empty());
    Lease lease;auto now=Clock::now();
    assert(!lease.due(now));
    lease.update(q.wire(),now);assert(lease.due(now));
    lease.update("H 124 1 0",now+1ms);
    assert(!lease.due(now+1s) && lease.due(now+1200ms) && !lease.due(now+3s));
    lease.update(q.wire(),now+4s);
    lease.update("H 0",now+4s);
    assert(!lease.due(now+4s));
    for(auto [type,base,ceiling,top]:std::vector<std::tuple<Kind,int,int,int>>{
        {Kind::Hut,64,67,70},{Kind::Outpost,63,81,84},{Kind::Outpost,63,316,319},
        {Kind::Monument,39,61,61},{Kind::Fortress,50,59,59},{Kind::Fortress,53,60,60}}){
        Spot s{{3,ceiling,7},type};
        Box section{{1,base,1},{9,top,10},type};
        auto r=column(s,{section});
        assert(r.lo.y==base+1 && r.hi==s.at && r.lo.x==3 && r.lo.z==7);
        assert(column(s,{}).lo==s.at);
        auto ray=sightLine(0,{}, {3.5,base+1.5,4.5},{0,0,1},7);
        assert(columnRank(r,ray)<0 && rank(s.at,ray)>0);
        auto above=sightLine(0,{}, {3.5,ceiling+1.5,4.5},{0,0,1},7);
        assert(columnRank(r,above)>0);
        ++section.hi.y;assert(column(s,{section}).lo==s.at);
    }
    Snapshot full{origin};
    for(int y=0;y<=150;++y){
        full.addPoint({-16,y,-1},Kind::Hut);
        full.addBox({{-16,y,-1},{-16,y,-1},Kind::Hut});
    }
    assert(full.partial && full.points.size()==96 && full.boxes.size()==92);
    Request expanded{123,2,true,true};
    assert(Request::parse(expanded.wire())==expanded);
    assert(!Request::parse("H 123 2 0 +") && !Request::parse("H 123 2 1 ++"));
    assert(Snapshot::unpack(full.pack(123),expanded,origin)==full);
    auto old=Snapshot::unpack(full.pack(123,false),q,origin);
    assert(old && old->partial && old->boxes.size()==48);
    Center far{1,-1875000,-1875000};
    Snapshot dense{far};
    for(int i=0;i<96;++i){
        Pos pos{-30000000,-4096+i,-30000000};
        dense.addPoint(pos,Kind::Fortress);dense.points.back().count=255;
        if(i<92)dense.addBox({pos,pos,Kind::Fortress});
    }
    expanded.serial=2147483647;
    assert(!dense.partial && dense.pack(expanded.serial).size()<=8192);
    assert(Snapshot::unpack(dense.pack(expanded.serial),expanded,far)==dense);
    std::cout<<"PASS: negotiated data, malformed messages, source/dimension changes, limits and request expiry\n";
}

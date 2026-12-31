"""Compare HSA with exhaustive box submission using the actual HUD projection."""
from village_render_test import hud_fixture, build

panel = (build.ROOT/'src/HsaPanel.h').read_text('utf8')
focus = (build.ROOT/'src/SpecialFocus.h').read_text('utf8')
code = hud_fixture + r"""
#include "HsaMap.h"
namespace peek::camera {
""" + focus[focus.index('inline VillageCanvas focusCanvas'):focus.index('// No inventory pointers')] + r"""
}
namespace peek::hsa {
""" + panel[panel.index('struct ViewPlanes'):panel.index('struct Panel {')] + r"""
struct Draw {
    std::vector<Spot> points;
    std::vector<Box> boxes,columns;
""" + panel[panel.index('    void paint('):panel.index('    // Return true when')] + r"""
    // Submit everything in painter's order, without the whole-box prefilter.
    void exhaustive(MinecraftUIRenderContext& ui,Sight const& sight,Layout const& l,
                    float w,float h,float pixel,int chosen){
        auto c=camera::focusCanvas(ui,sight,w,h,pixel);
        camera::VillageBatch batch(ui,4*(13*points.size()+12*boxes.size()));
        c.batch=&batch;c.lightFrames=true;
        float width=std::min(2.5f,linkWeight(l.villageWidth).frame);
        auto pos=[&](Pos p){return Vec3{p.x-c.eye.x,p.y-c.eye.y,p.z-c.eye.z};};
        auto draw=[&](Pos lo,Pos hi,float weight,unsigned ink){
            auto b=pos(hi);
            c.mesh.box(pos(lo),{b.x+1,b.y+1,b.z+1},weight,512);
            c.submit(ink,c.mesh.count);
        };
        for(auto b:boxes)draw(b.lo,b.hi,1,0x9ab0be);
        auto point=[&](int i){
            auto s=points[i];draw(columns[i].lo,s.at,width+(i==chosen?1.f:0.f),color(s.kind));
        };
        for(int i=0;i<int(points.size());++i)if(i!=chosen)point(i);
        if(chosen>=0)point(chosen);
        if(l.focus.hsaCorner)for(int i=0;i<int(points.size());++i){
            auto p=pos(columns[i].lo);
            c.mesh.segment(p,{p.x,pos(points[i].at).y+1,p.z},width+(i==chosen?2.f:1.f));
            c.submit(0xfff492,c.mesh.count);
        }
        c.flush();
    }
};
}
int main(){
    using namespace peek::hsa;
    IClientInstance client;MinecraftUIRenderContext ui{client};
    auto& screen=ui.mScreenContext;
    mce::MaterialPtr::available=true;
    Layout l;l.focus.hsaCorner=true;
    Draw fixture;
    for(int i=0;i<96;++i){
        Pos p{(i%12)*5-28,(i%5)*3+55,(i/12)*7-24};
        fixture.points.push_back({p,Kind(i%5)});
        if(i%2==0)fixture.boxes.push_back({p,{p.x+3,p.y+8,p.z+2},Kind::Fortress});
    }
    fixture.boxes.front()={{-7,-64,-7},{7,319,7},Kind::Fortress};
    fixture.points.front().at={0,64,0};
    for(auto s:fixture.points){
        auto lo=s.at;lo.y-=int(fixture.columns.size()%26);
        fixture.columns.push_back({lo,s.at,s.kind});
    }
    size_t checked=0,visible=0,edges=0,accepted=0;
    for(int i=0;i<480;++i){
        double yaw=i*.041,pitch=std::sin(i*.133)*1.570796;
        Point dir{std::cos(yaw)*std::cos(pitch),std::sin(pitch),std::sin(yaw)*std::cos(pitch)};
        Point eye{.5,64.5,.5};
        if(i%3==0)eye={std::sin(i*.08)*32,65.+i%8,std::cos(i*.09)*32};
        if(i%5==0)eye={-.01,64.,-.025};
        auto sight=sightLine(0,{},eye,dir,6);
        float w=i%2?960:288,h=i%3?540:220,pixel=1.f/float(1+i%4);
        l.focus.hsaCorner=i%7!=0;
        l.villageWidth=i%4+1;
        int chosen=i%96;
        if(i%4==0){
            auto& v=peek::camera::frame;
            v.owner=&client;v.eye=eye;v.forward=dir;v.when=Clock::now();
            v.right={-std::sin(yaw),0.,std::cos(yaw)};
            v.up={-std::cos(yaw)*std::sin(pitch),std::cos(pitch),-std::sin(yaw)*std::sin(pitch)};
            v.zoom=i%8?6.f:.3f;
        }else peek::camera::frame={};
        screen.data.clear();
        fixture.exhaustive(ui,sight,l,w,h,pixel,chosen);
        auto baseline=std::move(screen.data);screen.data.clear();
        fixture.paint(ui,sight,l,w,h,pixel,chosen);
        assert(baseline==screen.data);
        visible+=screen.data.size();
        ++checked;
        auto canvas=peek::camera::focusCanvas(ui,sight,w,h,pixel);
        ViewPlanes view(canvas);
        auto count=[&](Pos a,Pos b,unsigned lines){
            edges+=lines;
            if(view.sees({a.x-canvas.eye.x,a.y-canvas.eye.y,a.z-canvas.eye.z},
                         {b.x-canvas.eye.x+1,b.y-canvas.eye.y+1,b.z-canvas.eye.z+1}))accepted+=lines;
        };
        for(auto p:fixture.columns)count(p.lo,p.hi,l.focus.hsaCorner?13:12);
        for(auto b:fixture.boxes)count(b.lo,b.hi,12);
    }
    assert(visible>0 && accepted<edges/2);
    std::cout<<"PASS: "<<checked<<" projections, "<<visible<<" identical HUD vertices, "
             <<edges<<" candidate lines -> "<<accepted<<" before projection\n";
}
"""
(build.BUILD/'hsa-render.cpp').write_text(code,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/O2','/MD','/utf-8','/I'+str(build.ROOT/'src'),'hsa-render.cpp','/Fe:hsa-render.exe')
build.run(build.BUILD/'hsa-render.exe')

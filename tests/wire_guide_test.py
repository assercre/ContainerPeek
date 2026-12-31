"""Exercise the live wire graph and UI rendering without game assets."""
from village_render_test import hud_fixture, build
code=hud_fixture.replace('struct MinecraftUIRenderContext {',r"""
namespace ui { enum class TextAlignment {Left}; }
struct TextMeasureData {float size,x;bool a,b,c;ui::TextAlignment align;};
struct CaretMeasureData {int x;bool y;};
struct MinecraftUIRenderContext {
    std::vector<std::string> labels;
    void drawDebugText(RectangleArea r,std::string text,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){
        assert(r.x0>=0 && r.x1<=w && r.y0>=0 && r.y1<=h);
        labels.push_back(text);
    }
    void flushText(int,std::nullopt_t){}
""")+r"""
#include "WireOverlay.h"
using namespace peek::wire;
int main(){
    Guide g;
    std::map<Pos,Part> field;
    auto scan=[&](Pos p=Pos{0,0,0}){
        std::set<Pos> seen;
        g.trace(p,[&](Pos q){
            assert(seen.insert(q).second);
            return field.contains(q)?field[q]:Part{Space};
        });
        assert(seen.size()<=1+9*Guide::limit);
        int length=0;
        for(auto& s:g.spans)length+=s.length;
        assert(length==g.edges.size());
    };
    for(int i=0;i<=9;++i)field[{i,0,0}]={Dust,15-i};
    field[{4,0,0}]={Repeat,15,5,3};
    field[{4,0,1}]={Dust,15}; // side is insulated
    scan();assert(g.nodes.size()==10 && g.edges.size()==9 && g.repeaters==1 && !g.forks);
    assert(g.spans.size()==2 && g.spans[0].length==4 && g.spans[1].length==5);
    for(auto e:g.edges)assert(e.arrow==1 && e.live);
    field[{4,0,0}].output=4;scan();assert(g.edges[3].arrow==-1 && g.edges[4].arrow==-1);
    field[{4,0,0}]={Compare,0,5,1};scan();assert(g.nodes.size()==11 && g.spans.size()==3);
    field[{4,0,0}]={Repeat,15,-1,0};scan();assert(g.partial && g.nodes.size()==4);
    field[{4,0,0}]={Repeat,15,5,0};field[{5,0,0}]={Repeat,0,4,1};
    scan();assert(g.nodes.size()==5 && g.edges.size()==4);
    field.clear();
    for(int i=0;i<7;++i)field[{i,0,0}]={Dust,std::max(0,3-i)};
    scan();assert(g.edges[2].fade && !g.edges[3].arrow && !g.edges[3].live);
    field[{3,0,-1}]={Dust,0};scan();assert(g.forks==1 && g.spans.size()==3);
    field.clear();
    for(int x:{0,1})for(int z:{0,1})field[{x,0,z}]={Dust,0};
    scan();assert(g.edges.size()==4 && g.spans.size()==1 && g.spans[0].length==4);
    field.clear();field[{0,0,0}]={Dust,2};field[{1,0,0}]={Support};field[{1,1,0}]={Dust,1};
    scan();assert(g.nodes.size()==2);scan({1,1,0});assert(g.nodes.size()==2);
    field[{0,1,0}]={Support};scan();assert(g.nodes.size()==1);
    field[{0,1,0}]={Space};field[{1,1,0}]={Missing};scan();assert(g.partial && g.nodes.size()==1);
    field.clear();
    for(int x=0;x<200;++x)field[{x,0,0}]={Dust,0};
    scan();assert(g.partial && g.nodes.size()==Guide::limit);
    for(int z=-20;z<=20;++z)for(int x=-20;x<=20;++x)field[{x,0,z}]={Dust,0};
    scan();assert(g.partial && g.nodes.size()==Guide::limit && g.edges.size()<=2*Guide::limit);
    std::cout<<"PASS: isolated sides, diode directions, splits, attenuation, loops, steps, unloaded blocks and bounded dense paths\n";

    using namespace peek::camera;
    IClientInstance client;MinecraftUIRenderContext ui{{},client};
    auto ray=sightLine(0,{}, {0,1.7,0},{0,0,-1},6.);
    Layout prefs;
    prefs.setFrame(Preferences::DustFrame,0x9922aa);
    field.clear();
    for(int x=-4;x<=4;++x)field[{x,0,-8}]={Dust,10-x};
    field[{0,0,-8}]={Repeat,15,5,2};
    scan({-4,0,-8});
    for(int mode:{0,1,2})for(float pixel:{.25f,.5f,1.f}){
        mce::MaterialPtr::available=mode==1;mce::MaterialPtr::solidAvailable=mode==2;
        ui.labels.clear();draws.clear();ui.mScreenContext.data.clear();
        auto c=VillageCanvas::create(ui,ray,ui.w,ui.h,pixel,{});
        VillageBatch batch(ui,std::max(VillageBatch::capacity,WireOverlay::reserve(g)));
        if(batch.usable())c.batch=&batch;
        WireOverlay{}.draw(c,g,prefs);
        assert(ui.labels.size()==3);
        assert(ui.labels[0]=="+3红石刻" && ui.labels[1]=="4格" && ui.labels[2]=="4格");
        if(!mode)assert(draws.contains(0x9922aa) && draws.contains(0xffcc61));
        else assert(!ui.mScreenContext.data.empty());
    }
    SightCache cache{};OverlayRules rules;rules.set(OverlayKind::Dust,2,false);
    OverlaySight sight(cache,rules,Clock::now(),1,0,[](Vec3,Vec3,bool){return false;});
    auto c=VillageCanvas::create(ui,ray,ui.w,ui.h,.5f,{});
    ui.labels.clear();draws.clear();WireOverlay{}.draw(c,g,prefs);
    assert(draws.empty() && ui.labels.empty());
    std::cout<<"PASS: redstone spans, 3-tick label, custom ink, 9 renderer/scale combinations, occlusion\n";
}
"""
out=build.BUILD/'wire-fixture'
out.mkdir(exist_ok=True)
(out/'wire.cpp').write_text(code,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8','/I'+str(build.ROOT/'src'),'wire-fixture/wire.cpp','/Fe:wire-fixture/wire.exe')
build.run(out/'wire.exe')

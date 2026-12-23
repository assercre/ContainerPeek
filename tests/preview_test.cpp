#include "../src/Preview.h"
#include "../src/Sight.h"
#include "../src/Panel.h"
#include "../src/StatueIcons.h"
#include "../src/MenuLayout.h"
#include "../src/HudLayout.h"
#include <cassert>
#include <iostream>
#include <random>
using namespace peek;
int main() {
    using namespace std::chrono_literals;
    for(auto wax:{"","waxed_"}) for(auto stage:{"","weathered_","oxidized_","exposed_"}) {
        auto statue=std::string("minecraft:")+wax+stage+"copper_golem_statue";
        assert(statues::isStatue(statue));
    }
    for(auto id:{"minecraft:scaffolding","minecraft:copper_golem_spawn_egg","minecraft:stone","custom:copper_golem_statue","minecraft:raw_copper_golem_statue"})
        assert(!statues::isStatue(id));
    std::cout<<"PASS: 8 statue variants, scaffolding, other mods\n";
    for(auto top:{"hud_screen","hud","hud.hud_screen","hud_screen - hud_screen"})assert(gameplayTop(top));
    for(auto top:{"inventory_screen","container_screen","chest_screen","shulker_box_screen","pause_screen","chat_screen","ui://inventory",""})assert(!gameplayTop(top));
    assert(containerItemId("minecraft:lit_blast_furnace")=="minecraft:blast_furnace");
    assert(containerItemId("lit_furnace")=="minecraft:furnace");
    assert(containerItemId("lit_smoker")=="minecraft:smoker");
    assert(containerItemId("minecraft:blue_shulker_box")=="minecraft:blue_shulker_box");
    assert(containerItemId("custom:chest")=="custom:chest");
    assert(containerItemId("frame")=="minecraft:frame");
    assert(containerItemId("minecraft:glow_frame")=="minecraft:glow_frame");
    for(float w:{200.f,320.f,638.f,960.f}) for(float h:{120.f,333.f,480.f}) {
        for(float scale:{.35f,.75f,1.f,1.5f}) for(bool header:{false,true}) for(float edge:{0.f,.5f,1.f}) {
            Layout l; l.scale=scale; l.showHeader=header;l.x=l.y=l.pivotX=l.pivotY=edge;
            Preview frame{{0,5,64,1},false,{{"minecraft:diamond_sword",1,0,true}}};
            auto g=panelFor(frame,w,h,l);
            assert(g.columns==1 && g.rows==1 && g.head==0);
            auto cell=slotCell(g,0,false);
            assert(cell.x>=g.x && cell.y>=g.y && cell.x+cell.size<=g.x+g.w && cell.y+cell.size<=g.y+g.h);
            assert(hoverIndex(frame,g,initialPointer(g))==0);
            Preview shelf{{0,2,65,-5},false,{{"minecraft:bow",1},{},{"minecraft:apple",5}}};
            auto shelfGrid=panelFor(shelf,w,h,l);
            assert(shelfGrid.columns==3 && shelfGrid.rows==1 && !shelf.furnace);
            assert(hoverIndex(shelf,shelfGrid,initialPointer(shelfGrid))==1);
            for(int i=0;i<3;++i) {
                auto s=slotCell(shelfGrid,i,false);
                assert(s.x>=shelfGrid.x && s.x+s.size<=shelfGrid.x+shelfGrid.w);
                assert(s.y>=shelfGrid.y+shelfGrid.head && s.y+s.size<=shelfGrid.y+shelfGrid.h);
                assert(hoverIndex(shelf,shelfGrid,{s.x+s.size*.5f,s.y+s.size*.5f})==i);
            }
            if(header) assert(hoverIndex(frame,g,{g.x+11*g.k,g.y+12*g.k})==-1);
            assert(g.x>=2 && g.y>=2 && g.x+g.w<=w-1.99f && g.y+g.h<=h-1.99f);
        }
    }
    std::cout<<"PASS: 288 layouts each for item frames and shelves, title clearance and Alt focus\n";
    for(float w:{200.f,320.f,641.f,1280.f}) for(float h:{150.f,240.f,343.f,720.f}) {
        menu::HudLayout e;
        e.w=w; e.h=h; e.instructions={(w-180)/2,std::round(std::max(0.f,h*.5f-100)),180,88};
        auto r=e.instructions; r.y+=6;r.h=14;
        assert(menu::editorPanel("HUD layout",r,w,h));
        for(int n=0;n<menu::HudLayout::count;++n) for(float s:{.35f,.72f,1.f,1.5f}) for(bool header:{false,true}) {
            Layout l;
            e.sample=n;l.scale=s;l.showHeader=header;
            for (float x:{-50.f, w*.4f, w+60}) for(float y:{-50.f,h*.5f,h+30}) {
                e.place(l,x,y);
                e.selected=true;
                auto p=e.parts(l);
                for(auto r:{p.prev,p.kind,p.next,p.reset,p.done,p.tag})
                    assert(r.x>=1 && r.y>=1 && r.w>0 && r.x+r.w<=w && r.y+r.h<=h);
                auto grid=e.panel(l);
                for(int i=0;i<e.current().slots;++i){
                    auto c=slotCell(grid,i,e.current().oven);
                    assert(c.x>=grid.x-.01f && c.x+c.size<=grid.x+grid.w+.01f);
                    assert(c.y>=grid.y-.01f && c.y+c.size<=grid.y+grid.h+.01f);
                }
                assert(e.press(l,{p.next.x+3,p.next.y+3}));
                auto alt=e.parts(l);
                assert(alt.next.x==p.next.x && alt.next.y==p.next.y);
                assert(e.sample==(n+1)%e.count && e.press(l,{p.prev.x+3,p.prev.y+3}) && e.sample==n && !e.dirty);
                e.selected=false;
                p=e.parts(l);
                assert(l.x>=0 && l.x<=1 && l.y>=0 && l.y<=1);
                assert(p.box.x>=2 && p.box.y>=2 && p.box.x+p.box.w<=w-1.99f && p.box.y+p.box.h<=h-1.99f);
                assert(p.tag.x>=1 && p.tag.y>=1 && p.tag.x+p.tag.w<=w && p.tag.y+p.tag.h<=h);
            }
        }
    }
    for(float k:{.45f,.62f,.8f,1.f}) for(float width:{456.f,520.f,641.f,850.f}) {
        float left=std::round((width-std::min(640.f,width-16))*.5f);
        auto layout=menu::place(width*k,343*k,(left+6)*k,12*k,14*k);
        assert(layout && layout->entry.x+layout->entry.w < (width-left-240)*k+.1f);
        assert(layout->left>=0 && layout->top>=0);
        assert(!menu::place(width*k,343*k,(left+6)*k,80*k,14*k));
        int count=0;
        menu::buttons([&](menu::Button button){
            auto r=layout->map(button.box);
            assert(r.x>0 && r.x+r.w<width*k && r.y>0 && r.y+r.h<343*k);
            auto p=layout->local({r.x+r.w*.5f,r.y+r.h*.5f});
            int hits=0;
            menu::buttons([&](menu::Button b){ hits+=b.box.hit(p); });
            assert(hits==1 && button.box.hit(p)); ++count;
        });
        assert(count==24);
    }
    menu::Draft draft;
    draft.change(menu::Header,1); draft.change(menu::Size,1);
    draft.change(menu::Key,1); draft.change(menu::OffsetY,-1);
    assert(!draft.display.showHeader && draft.key==162 && draft.display.dy==-11 && draft.label(menu::Size)=="73%");
    draft.change(menu::Reset,1);
    assert(draft.display.showHeader && draft.display.dy==-10 && draft.key==164);
    for (int n:{3,5,9,27,54}) {
        Preview p{{-1,-1544048,65,883},false,{}};
        p.slots.resize(n);
        p.slots[0]={"minecraft:arrow",64,4,false};
        p.slots.back()={"minecraft:bow",1,-1,true};
        auto b=encode(p);
        assert(decode(b)==p);
        auto wire=toText(b);
        assert(fromText(wire)==p);
        assert(!fromText(wire+"0"));
        assert(!fromText(wire.substr(2)));
        assert(!fromText("zz"+wire.substr(2)));
        for (size_t i=0;i<b.size();++i) assert(!decode(std::string_view(b).substr(0,i)));
        assert(!decode(b+"x"));
        auto bad=b;
        bad[17]=55;
        assert(!decode(bad));
        bad=b;
        bad[22]=0;
        assert(!decode(bad));
        auto now=Clock::now();
        Recent last{p,now};
        assert(last.visible(p.target,now+1s));
        assert(!last.visible(p.target,now+1300ms));
        assert(!last.visible({1,-1544048,65,883},now+1ms));
        assert(!last.visible({-1,-1544048,65,882},now+1ms));
        assert(!last.needsUpdate(p,now+100ms));
        assert(last.needsUpdate(p,now+600ms));
        p.slots[0].count=12;
        assert(last.needsUpdate(p,now+10ms));
        p.slots.assign(n,{});
        assert(decode(encode(p))==p);
        p.pendingLoot=true;
        assert(decode(encode(p))==p);
        p.slots.back()={"minecraft:carrot",1,0,false};
        assert(encode(p).empty());
        auto grid=arrange(n,640,360,{});
        assert(grid.columns*grid.rows==n);
        assert(grid.y+grid.h<=171);
        assert(std::abs(grid.x+grid.w/2-320)<1);
        if (n==9) assert(grid.columns==3);
        for(float x:{0.f,.5f,1.f}) for(float y:{0.f,.5f,1.f}) {
            Layout l;
            l.x=x; l.y=y; l.dx=800*x-400; l.dy=400*y-200; l.scale=1.5f;
            auto small=arrange(n,180,120,l);
            assert(small.x>=2 && small.y>=2 && small.x+small.w<=178.1 && small.y+small.h<=118.1);
        }
    }
    assert(!validId("minecraft::item") && !validId("gold\n") && !validId(std::string(129,'a')));
    Preview full{{0,0,0,0},false,std::vector<Slot>(54,Slot{std::string(maxName,'a'),64,0,true})};
    assert(encode(full).size()<=maxWire && decode(encode(full))==full);
    assert(fromText(toText(encode(full)))==full);
    assert(!fromText(std::string(maxWire*2+2,'a')));
    assert(toText(std::string(maxWire+1,'a')).empty());
    Target a{0,-7,64,-2}, b{0,-6,64,-2};
    Preview large{a,false,std::vector<Slot>(54),b};
    auto mate=[&](Target t)->std::optional<Target>{if (t==a) return b; if(t==b) return a; return {};};
    for (int i=-200;i<=200;++i) {
        double x=-6.+i*.004;
        auto ray=sightLine(0,{}, {x,64.55,-5.},{0,0,1},5);
        if (std::abs(i)>15) ray.direct=i<0?a:b;
        assert(matches(large,ray));
        auto q=resolveSight(ray,mate);
        assert(q && (*q==a || *q==b));
    }
    auto over=sightLine(0,{}, {-6.,68.,-1.5},{0,-1,0},6);
    assert(resolveSight(over,mate) && matches(large,over));
    auto through=sightLine(0,Target{0,-6,64,0},{-6.,64.5,-5.},{0,0,1},5);
    assert(resolveSight(through,mate)==b && matches(large,through));
    auto front=through; front.limit=1.5; front.direct=Target{0,-6,64,-4};
    assert(!matches(large,front) && resolveSight(front,mate)==front.direct);
    auto side=sightLine(0,{}, {1.,64.5,-1.5},{-1,0,0},6);
    assert(!matches(large,side));
    assert(!resolveSight(over,[](Target)->std::optional<Target>{return {};}));
    Preview north{{2,2,0,1},false,std::vector<Slot>(54),Target{2,2,0,2}};
    auto sideways=sightLine(2,{}, {-.5,.42,2.},{1,0,0},6);
    assert(matches(north,sideways));
    assert(resolveSight(sideways,[&](Target t){return t==north.target?north.mate:std::optional<Target>{north.target};}));
    assert(!matches(north,over));
    assert((furnaceState(800,1600,100,200)==Furnace{7,11}));
    assert((furnaceState(400,800,50,100)==Furnace{7,11}));
    assert((furnaceState(0,0,0,0)==Furnace{}));
    assert((furnaceState(1,1600,300,200)==Furnace{1,22}));
    Preview oven{a,false,std::vector<Slot>(3),{},Furnace{12,7}};
    auto g=panelFor(oven,380,240,{});
    auto grab=[&](float x,float y){return hoverIndex(oven,g,{g.x+x*g.k,g.y+g.head+y*g.k});};
    assert(g.head>0 && hoverIndex(oven,g,{g.x+12*g.k,g.y+9*g.k})==-1);
    Layout compact;
    compact.showHeader=false;
    auto plain=panelFor(oven,380,240,compact);
    assert(!plain.head && std::abs(plain.h+g.head-g.h)<.01f);
    assert(std::abs(slotCell(plain,0,true).y-slotCell(g,0,true).y)<=1.01f);
    assert(grab(15,14)==0 && grab(15,50)==1 && grab(69,32)==2);
    assert(grab(15,32)==-1 && grab(39,32)==-1);
    drawGauges(g,*oven.furnace,[&](float x,float y,float w,float h,unsigned){
        assert(w>0 && h>0 && x>=g.x && y>=g.y && x+w<g.x+g.w && y+h<g.y+g.h);
    });
    assert(decode(encode(oven))==oven);
    assert(!decode(encode(oven,false))->furnace);
    large.slots[0]={"minecraft:diamond_pickaxe",1,0,true,153,1561,3,false,"挖矿","说明",{{15,4},{17,3}}};
    auto& box=large.slots[53];
    box={"minecraft:red_shulker_box",1,0,false};
    box.contents={{0,"minecraft:diamond",64,0,false},{26,"minecraft:bow",1,0,true}};
    auto encoded=encode(large);
    assert(decode(encoded)==large && fromText(toText(encoded))==large);
    auto legacy=decode(encode(large,false));
    assert(legacy && !legacy->mate && legacy->slots.size()==54 && legacy->slots.back().contents.empty());
    for(size_t i=0;i<encoded.size();++i) assert(!decode(std::string_view(encoded).substr(0,i)));
    auto panel=panelFor(large,520,320,{});
    for(int i=0;i<54;++i) {
        auto s=slotCell(panel,i,false);
        assert(hoverIndex(large,panel,{s.x+s.size*.5f,s.y+s.size*.5f})==i);
    }
    assert(std::abs(slotCell(panel,27,false).y-slotCell(panel,18,false).y-18*panel.k)<.001f);
    for (auto& slot:full.slots) {
        slot.id="minecraft:shulker_box";
        slot.title=std::string(256,'a');
        slot.lore=std::string(1024,'b');
        slot.enchants.assign(32,{1,1});
        for(uint8_t i=0;i<27;++i)slot.contents.push_back({i,std::string(128,'x'),64,0,false});
    }
    assert(decode(encode(full))==full);
    for(uint64_t id:std::array<uint64_t,4>{1,0x80000000ull,0x0000000800000001ull,0xffffffffffffffffull}) {
        auto t=forEntity(-1,id);
        assert(entityTarget(t) && runtimeId(t)==id);
        Preview view{t,false,std::vector<Slot>(6)};
        assert(matches(view,Sight{-1,t}));
        assert(!matches(view,Sight{-1,forEntity(-1,id-1)}));
        assert(!matches(view,Sight{0,t}) && !matches(view,Sight{-1,Target{-1,1,64,1}}));
        auto& bag=view.slots[1];
        bag={"minecraft:cyan_bundle",1};
        for(int n=0;n<64;++n)bag.contents.push_back({uint8_t(n),"minecraft:apple",1,0,false});
        auto wire=encode(view);
        auto oldView=view;
        oldView.target={0,12,64,-2};
        auto v2=decode(encode(oldView,true,false));
        assert(v2 && v2->slots[1].contents.empty() && v2->slots[1].id==bag.id);
        assert(!wire.empty() && decode(wire)==view && fromText(toText(wire))==view);
        for(size_t len=0;len<wire.size();++len)assert(!decode(std::string_view(wire).substr(0,len)));
        bag.contents[63].index=64;assert(encode(view).empty());
        bag.contents[63].index=32;assert(encode(view).empty());
        bag.contents[63].index=63;bag.id="minecraft:shulker_box";assert(encode(view).empty());
        bag.id="minecraft:stone";assert(encode(view).empty());
    }
    assert(isBundle("minecraft:bundle") && !isBundle("minecraft:bundle_something"));
    std::cout<<"PASS: all HUD samples, stationary switching, runtime IDs, 64-slot bundles and truncated data\n";
    std::mt19937 gen(4542);
    for (int i=0;i<30000;++i) {
        auto str=std::string(gen()%500,' ');
        for (char& c:str) c=char(gen()&255);
        auto p=decode(str);
        if (p) assert(encode(*p)==str);
        assert(fromText(toText(str))==p);
    }
    std::cout<<"OK: menu at 16 sizes, title and furnace slots, chest seams and blockers, gauges, hover targets, damage, shulkers, v1/v2, malformed packets\n";
}

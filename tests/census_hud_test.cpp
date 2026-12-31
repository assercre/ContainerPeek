// Exercise the production census draw path on a deterministic, client-only world.
#include "../src/Preview.h"
#include "../src/Localize.h"
#include <cassert>
#include <iostream>
#include <vector>
namespace ui {enum class TextAlignment{Left,Center};}
namespace mce {struct Color {Color(unsigned){} Color(int,int,int,int){}};}
struct TextMeasureData {float size,pad;bool a,b,c;ui::TextAlignment align;};
struct CaretMeasureData {int index;bool enabled;};
struct HashedString {char const* name;};
struct Rect {float x0,x1,y0,y1;};
struct MinecraftUIRenderContext {
    Rect bounds{};
    std::vector<std::string> rows;
    bool painting=false;
    void fillRectangle(Rect r,mce::Color,float){
        if(!painting){bounds=r;rows.clear();painting=true;}
        assert(r.x0>=bounds.x0 && r.x1<=bounds.x1 && r.y0>=bounds.y0 && r.y1<=bounds.y1);
    }
    void flushImages(mce::Color,float,HashedString){painting=false;}
    void drawDebugText(Rect r,std::string text,mce::Color,float,ui::TextAlignment,TextMeasureData style,CaretMeasureData){
        assert(r.x0>=bounds.x0 && r.x1<=bounds.x1 && r.y0>=bounds.y0 && r.y1<=bounds.y1);
        assert(style.size>0 && style.size<=1);
        rows.push_back(std::move(text));
    }
    void flushText(int,std::nullopt_t){}
};
enum class ActorType {Mob};
struct Vec {float x=0,y=64,z=0;};
struct Actor {
    std::string type;
    Vec position;
    bool mRemoved=false,mob=true,alive=true,invisible=false;
    int dim=0;
    inline static uint64_t serial=0;
    uint64_t uid=++serial, runtime=++serial;
    struct ID{uint64_t rawID;};
    bool hasUniqueID()const{return uid!=0;}
    ID getOrCreateUniqueID()const{return {uid};}
    ID getRuntimeID()const{return {runtime};}
    bool hasRuntimeID()const{return true;}
    bool isInWorld()const{return true;}
    bool isPlayer()const{return type=="minecraft:player";}
    bool hasType(ActorType)const{return mob;}
    bool isAlive()const{return alive;}
    bool isInvisible()const{return invisible;}
    int getDimensionId()const{return dim;}
    Vec getPosition()const{return position;}
    Vec getFeetBlockPos()const{return {std::floor(position.x),std::floor(position.y),std::floor(position.z)};}
    std::string const& getTypeName()const{return type;}
};
struct Player : Actor {
    std::vector<Actor*> actors;
    int reads=0;
    Player& getLevel(){return *this;}
    auto const& getRuntimeActorList(){++reads;return actors;}
};
#include "../src/MobCensus.h"
using namespace std::chrono_literals;
int main(){
    using namespace peek;
    area::Census c;
    Layout l;
    MinecraftUIRenderContext ui;
    Player p;
    Actor cow{"minecraft:cow",{-1,63,-1}},pig{"minecraft:pig",{1.99f,65.99f,1.99f}},
          item{"minecraft:item"},stand{"minecraft:armor_stand"},dead{"minecraft:pig"},
          removed{"minecraft:cow"},other{"mod:crab"},hidden{"minecraft:villager"},wrong{"minecraft:villager"},
          person{"minecraft:player"},outside{"minecraft:cow",{2,64,1}};
    item.mob=false;dead.alive=false;removed.mRemoved=true;hidden.invisible=true;wrong.dim=1;
    p.actors={nullptr,&person,&outside,&dead,&cow,&pig,&item,&stand,&other,&removed,&hidden,&wrong};
    auto& o=l.census;
    o.radius=o.vertical=1;o.other=false;
    area::Census::T t{};
    auto draw=[&](int ms,int w=320,int h=200){
        c.draw(ui,p,l,float(w),float(h),t+std::chrono::milliseconds(ms));
    };
    draw(0);assert(!p.reads);
    c.begin(0,0,64,0,o,t);draw(0);
    assert(p.reads==1 && c.total==2 && c.counts.at("cow")==1 && c.counts.at("pig")==1 && c.events.empty());
    assert(c.visitors()==2 && c.arrivals.at("pig")==1 && c.dimensions()=="3×3×3");
    assert(ui.rows[2]==c.pastTitle && ui.rows[3]==c.presentTitle);
    for(int i=1;i<1000;++i)draw(i);
    assert(p.reads==4);
    pig.position.y=66;draw(1000);
    assert(c.total==1 && c.events.size()==1 && c.events.front().delta==-1 && c.events.front().species=="pig");
    assert(ui.rows.back().find("-1")!=std::string::npos);
    for(int x:{0,100})for(int y:{0,100})for(int w:{120,240,768})for(int h=68;h<210;++h){
        o.x=x;o.y=y;draw(1100,w,h);auto b=ui.bounds;
        assert(b.x0>=0 && b.y0>=0 && b.x1<=w && b.y1<=h && c.events.size()==1);
    }
    assert(c.visitors()==2 && c.lines[1].past=="1" && c.lines[1].present=="0");
    pig.position.y=65;draw(2000);assert(c.total==2 && c.visitors()==2);
    pig.uid=0;draw(3000);assert(c.total==2 && c.visitors()==3 && c.arrivals.at("pig")==2);
    draw(4000);assert(c.visitors()==3);
    o.changes=false;draw(4050);assert(c.visitors()==3 && c.events.empty());
    o.changes=true;pig.position.y=66;
    o.excluded.set(types::lookup("cow"));o.other=true;draw(4150);assert(c.visitors()==3);
    assert(c.total==1 && c.counts.at("mod:crab")==1 && c.events.empty());
    p.position.x=65;draw(5200);assert(c.partial && c.events.empty());
    p.position.x=0;draw(6300);assert(!c.partial && c.total==1 && c.events.empty() && c.visitors()==3);
    p.actors.resize(4097,nullptr);draw(7300);assert(c.partial && c.events.empty());
    p.actors.clear();draw(8300);assert(!c.partial && c.events.empty());
    c.mark(0,{0,64,0},o,t+8400ms);assert(c.selecting && c.visitors()==0);
    c.mark(0,{1,65,1},o,t+8400ms);p.actors={&pig,&cow};pig.position.y=65;draw(8400);
    assert(c.boxed && c.visitors()==1 && c.total==1 && c.dimensions()=="2×2×2");
    c.zero(t+8500ms);draw(8500);assert(c.boxed && c.total==1 && !c.visitors() && c.events.empty());
    pig.runtime++;draw(9600);assert(c.total==1 && c.visitors()==1);
    o.key=0;draw(9700);assert(!c.active);
    c.followArea(0,{0,64,0},{1,65,1},o,t+9800ms);draw(9800);
    assert(c.active && c.linked && c.total==1 && c.visitors()==1);
    p.dim=1;draw(9900);assert(!c.active);
    p.dim=0;o=CensusOptions{};
    Actor zombie{"minecraft:zombie"},skel{"minecraft:skeleton"},z2{"minecraft:zombie"};
    p.actors={&zombie};c.begin(0,0,64,0,o,t);draw(0);
    assert(c.lines.size()==1 && c.lines[0].speed=="–" && c.visitors()==1);
    p.actors={&zombie,&skel,&z2};draw(1000);
    assert(c.rate("zombie")=="3600" && c.rate("skeleton")=="3600" && c.visitors()==3);
    p.actors={&zombie};draw(2000);assert(c.lines.size()==2 && c.rate("skeleton")=="1800");
    o.unit=0;draw(2010);assert(c.rate("zombie")=="0.5");
    o.unit=1;o.rows=1;draw(2020);assert(c.rate("skeleton")=="30" && ui.rows[0].find("1/2")!=std::string::npos);
    o.excluded.set(types::lookup("skeleton"));draw(2030);assert(c.lines.size()==1 && c.visitors()==2);
    o.excluded.reset();draw(2040);assert(c.lines.size()==2 && c.visitors()==3);
    p.actors={&zombie,&skel};draw(3040);assert(c.visitors()==3 && c.rate("skeleton")=="20");
    c.zero(t+3100ms);draw(3100);draw(4100);
    assert(!c.visitors() && c.total==2 && c.rate("skeleton")=="0");
    p.actors.push_back(&z2);draw(5100);assert(c.visitors()==1 && c.rate("zombie")=="30");
    p.position.x=100;draw(6100);assert(c.rate("zombie")=="–");
    p.position.x=0;draw(12000);assert(c.rate("zombie")=="30" && c.visitors()==1);
    std::cout<<"PASS: census HUD, per-species rate units and filtering, counts, changes, filters, panel limits, movement and dimension\n";
}

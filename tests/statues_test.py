"""Exercise the shulker tooltip using the real drawing callbacks and a recording UI."""
from pathlib import Path
import sys,subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build

header=Path("src/StatueIcons.h").read_text(encoding="utf8")
code=r"""
#include <cassert>
#include <chrono>
#include <optional>
#include <variant>
#include <iostream>
#include <vector>
#include <array>
#include <atomic>
#include "StatueIcons.h"
struct ItemStack {
    bool mItem=false,mShowPickUp=true,mWasPickedUp=true;
    int count=0;
    std::string model;
    std::chrono::steady_clock::time_point mPickupTime{};
    static ItemStack EMPTY_ITEM(){return {};}
    bool isNull() const {return !mItem;}
    void reinit(std::string_view id,int n,int aux) {assert(!aux);mItem=true;model=id;count=n;}
};
struct Stamp {std::string id;float x,y;int n;};
std::vector<Stamp> results;
struct RectangleArea {float _x0,_x1,_y0,_y1;};
struct Renderer {
    void renderGuiItemNew(auto&,ItemStack const& m,int frame,float x,float y,bool foil,float,float,float scale,int z) {
        assert(frame==0 && !foil && scale==1 && z==0 && !m.mShowPickUp && !m.mWasPickedUp);
        results.push_back({m.model,x,y,m.count});
    }
};
struct BaseActorRenderContext {Renderer mItemRenderer;BaseActorRenderContext(int,auto&,int){}};
struct Client{int getMinecraftGame_DEPRECATED(){return 0;}};
namespace mce{struct Color{Color(float,float,float,float){} Color(unsigned){}};}
struct HashedString{std::string id;};
struct LabelText{RectangleArea mArea;std::variant<std::string,std::string_view> mText;};
struct List{std::vector<LabelText> items;auto const& get(){return items;}};
namespace ui{enum class TextAlignment{Right};}
struct TextMeasureData {float a,b;bool c,d,e;ui::TextAlignment f;};
struct CaretMeasureData {int a;bool b;};
struct MinecraftUIRenderContext {
    int mScreenContext=0,fills=0,labels=0;
    Client mClient;
    List mTextToDraw;
    void fillRectangle(RectangleArea a,auto,float){assert(a._x1-a._x0==16 && a._y1-a._y0==16);++fills;}
    void flushImages(auto,float,HashedString tag){assert(tag.id=="ui_fillColor");}
    void drawDebugText(RectangleArea,std::string n,auto,float,auto,auto,auto){assert(!n.empty());++labels;}
    void flushText(float,auto){}
};
namespace ll::event{
struct AfterUIRenderEvent {MinecraftUIRenderContext ui;auto& uiRenderContext(){return ui;}};
}
"""
code+=header[header.index("namespace peek::statues {",header.index("#ifdef")):header.index("inline void beforeView(")]
code+=header[header.index("inline void paint("):header.index("inline bool install(")]
code+=r"""
}
int main(){
    using namespace peek::statues;
    std::string real="minecraft:scaffolding",statue="minecraft:oxidized_copper_golem_statue";
    std::string text="潜影盒\n方块";
    for(int i=0;i<6;i++){
        text+="\n§r";
        for(int j=0;j<41;j++)text+=blank;
        text+="§7";
        if(i<5) assert(!marker(text));
    }
    text+="\nminecraft:undyed_shulker_box";
    auto m=marker(text);
    assert(m && m->line==2 && m->glyphs==41);
    assert(!marker("food\n"+std::string(blank)) && !locate(*m,0,0,8,.25));
    auto a=locate(*m,280.5,184,4,.25);
    assert(a && a->x==282.5 && a->y==208);
    ll::event::AfterUIRenderEvent event;
    auto& ui=event.ui;
    active.store(true);
    pass.inventory=true;
    auto& b=pass.box;
    b.set(27,statue,"",1);b.set(0,statue,"",0);
    assert(!b.clear());
    b.set(26,real,"",3);
    assert(!b.copper && b.clear() && !b.slots[26].count);
    for(int i=0;i<100000;++i)assert(!b.clear() && !takeStages());
    b.set(26,statue,"",1);
    assert(b.copper && b.clear() && !b.copper && !b.slots[26].count);
    stages.fetch_or(8);stages.fetch_or(512);
    assert(takeStages()==520 && !takeStages());
    std::cout<<"PASS: 100000 idle layers, ordinary and statue slot reuse, coalesced diagnostic flags\n";
    int counts[]={64,64,64,1,64,64,63,64,63,64};
    for(int i=0;i<10;i++){
        b.set(i,i==1||i==5?statue:real,"",counts[i]);
        if(counts[i]==1) continue;
        float x=a->x+18*(i%9),y=a->y+18*(i/9);
        ui.mTextToDraw.items.push_back({{x+5,x+17,y+8,y+18},std::to_string(counts[i])});
    }
    beforeCounts(ui);
    assert(results.size()==2 && ui.fills==2 && ui.labels==0 && pass.drawn);
    assert(results[0].x==300.5 && results[1].x==372.5 && results[1].y==208 && results[0].n==64);
    assert(results[0].id==statue && results[1].id==statue);
    finish(event);assert(results.size()==2);
    pass.drawn=false;pass.inventory=true;
    ui.mTextToDraw.items[3].mArea._y1+=1;
    beforeCounts(ui);assert(results.size()==2);
    pass.position=a;finish(event);assert(results.size()==4 && ui.labels==2);
    pass.drawn=false;pass.inventory=true;
    b.clear();b.set(26,"",statue,1);
    finish(event);assert(results.size()==5 && results.back().x==426.5 && results.back().y==244 && ui.labels==2);
    for(int i=0;i<27;i++)for(int scale=1;scale<=8;scale++){
        b.clear();b.set(i,statue,"",1);
        pass.position=locate(*m,280.5f,184,4,1./scale);pass.inventory=true;pass.drawn=false;
        finish(event);
        assert(results.back().x==pass.position->x+18*(i%9) && results.back().y==pass.position->y+18*(i/9));
    }
    results.clear();
    b.clear();b.set(2,real,"",64);
    pass.drawn=false;pass.inventory=true;finish(event);assert(results.empty());
    b.set(5,statue,"",1);pass.inventory=true;pass.position.reset();finish(event);assert(results.empty());
    active.store(false);pass.position=a;pass.inventory=true;finish(event);assert(results.empty());
    std::cout<<"PASS: 9x3 tooltip, captured layout, slots 2/6 x64, genuine scaffolding, labels, singletons, 216 slot/scale pairs, isolation\n";
}
"""
build.toolchain()
(build.BUILD/"statue-test.cpp").write_text(code,encoding="utf8")
build.run("clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8","/I"+str(build.ROOT/"src"),"statue-test.cpp","/Fe:statue-test.exe")
build.run(build.BUILD/"statue-test.exe")

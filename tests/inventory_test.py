"""Run the standalone HUD / inventory tooltip code with a small recording UI."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

hud=Path('src/Hud.h').read_text(encoding='utf8')
desc=Path('src/ItemDisplay.h').read_text(encoding='utf8')
inv=Path('src/InventoryHover.h').read_text(encoding='utf8')
code=r"""
#include "InventoryHover.h"
#include <sstream>
#include <memory>
#include <utility>
#include <atomic>
#include <cassert>
#include <iostream>
struct Level {};
struct Text {std::string mUnredactedString;std::optional<std::string> mRedactedString;};
struct ItemStack {
    std::string model;
    bool mItem=false, mShowPickUp=true,mWasPickedUp=true;
    std::chrono::steady_clock::time_point mPickupTime{};
    peek::Slot metadata;
    static ItemStack EMPTY_ITEM(){return {};}
    void reinit(std::string_view name,int n,int aux){model=name;mItem=true;}
    bool isNull() const{return !mItem;}
    Text getFormattedHovertext(Level&,bool) const {
        std::string label=metadata.title.empty()?"潜影盒":metadata.title;
        if(!metadata.contents.empty())label+="\n石头 x64\n还有 5 个...";
        return {label+"\n"+metadata.lore,{}};
    }
};
struct Lang{
    int getCurrentLanguage(){return 1;}
    std::string get(std::string,int){return "存储";}
};
Lang& getI18n(){static Lang i;return i;}
struct RectangleArea {float x,x1,y,y1;};
struct HashedString {std::string name;};
namespace mce{struct Color{Color(unsigned){} Color(float,float,float,float){}};}
namespace ui{enum class TextAlignment{Left,Right,Center};}
struct TextMeasureData{float a,b;bool c,d,e;ui::TextAlignment f;};
struct CaretMeasureData{int a;bool b;};
struct Client{int getMinecraftGame_DEPRECATED(){return 0;}};
struct MinecraftUIRenderContext {
    int mScreenContext=0;
    Client mClient;
    std::vector<std::string> lines;
    RectangleArea tip{};
    int fills=0,slots=0;
    void fillRectangle(RectangleArea rect,auto,float){if(++fills==1)tip=rect;}
    void flushImages(auto,float,auto){}
    void flushText(float,auto){}
    void drawDebugText(RectangleArea,std::string s,auto,float,auto,auto,auto){lines.push_back(s);}
};
struct Stamp {std::string id;float x,y;};
std::vector<Stamp> stamps;
struct Renderer {
    void renderGuiItemNew(auto&,ItemStack const& m,int frame,float x,float y,bool foil,float,float,float scale,int) {
        assert(frame==0 && !m.mWasPickedUp && !m.mShowPickUp);
        if(!foil)stamps.push_back({m.model,x,y});
    }
};
struct BaseActorRenderContext {Renderer mItemRenderer;BaseActorRenderContext(int,auto&,int){}};
namespace peek{
struct Vanilla {
    MinecraftUIRenderContext& ui;
    Vanilla(MinecraftUIRenderContext& u,float):ui(u){}
    bool slots(Grid const&,int n,bool){ui.slots=n;return true;}
};
void restoreDisplay(ItemStack& i,Slot const& s){i.metadata=s;}
"""
code+=desc[desc.index("inline std::vector<std::string> splitLines"):desc.index("// Only local")]
code+=desc[desc.index("struct HoverText {"):]
code+=hud[hud.index("namespace peek {"):hud.index("    void setHeading(")]
code+=hud[hud.index("    std::optional<Slot> described;"):hud.index("    unsigned draw(")]
code+=r"""
};
}
int main() {
    using namespace peek;
    using namespace peek::inventoryTip;
    Hover h;
    h.enter(10,"inventory_items",2);assert(h.matches(10));
    h.enter(10,"inventory_items",6);h.leave(10,"inventory_items",2);
    assert(h.index==6 && h.matches(10) && !h.matches(11));
    h.leave(10,"inventory_items",6);assert(!h.matches(10));
    h.enter(11,"container_items",0);assert(h.matches(11));
    assert(!previewable("minecraft:bundle") && !previewable("minecraft:stone"));
    assert(previewable("minecraft:undyed_shulker_box") && previewable("minecraft:purple_shulker_box"));
    Level level;
    Slot src{"minecraft:undyed_shulker_box",1};
    std::string golem="minecraft:waxed_oxidized_copper_golem_statue";
    const std::string ids[]={"minecraft:chiseled_quartz_block",golem,"minecraft:resin_block","minecraft:cooked_chicken",
        "minecraft:nether_brick",golem,"minecraft:oak_trapdoor","minecraft:netherite_scrap","minecraft:hopper","minecraft:honey_block"};
    for(int i=0;i<10;++i)
        src.contents.push_back({uint8_t(i),ids[i],uint8_t(i==3?1:i==6||i==8?63:64)});
    src.title="仓库";src.lore="保留这行 x64";
    auto original=src;
    ItemStack item;item.metadata=src;
    auto tip=describe(&item,src,level,true);
    assert(tip.rows.size()==4 && tip.rows[0]=="仓库" && tip.rows[1]=="§9存储" &&
        tip.rows[2]==src.lore && tip.rows[3]=="§8"+src.id);
    assert(src==original && item.metadata==original);
    assert(describe(&item,src,level,false).rows[1]=="石头 x64");
    Hud hud;
    for(float w:{200.f,320.f,641.f,1130.f}) for(float height:{96.f,343.f,500.f}) {
        for(Pointer p:{Pointer{1,1},Pointer{w-2,height-2},Pointer{w*.5f,height*.5f}}) {
            MinecraftUIRenderContext ctx;
            stamps.clear();
            auto flags=hud.inventory(ctx,src,level,w,height,p);
            assert((flags&2) && ctx.slots==27 && stamps.size()==10);
            assert(ctx.tip.x>=1 && ctx.tip.x1<=w && ctx.tip.y>=1 && ctx.tip.y1<=height);
            assert(stamps[1].id==golem && stamps[5].id==golem && stamps[9].y>stamps[0].y);
            assert(std::count(ctx.lines.begin(),ctx.lines.end(),"64")==7);
            assert(std::count(ctx.lines.begin(),ctx.lines.end(),"63")==2);
            assert(ctx.lines.size()==13 && ctx.lines[3]=="§8"+src.id);
        }
    }
    MinecraftUIRenderContext ctx;
    stamps.clear();src.contents.clear();
    hud.inventory(ctx,src,level,641,343,{120,75});
    assert(ctx.slots==27 && stamps.empty());
    std::cout<<"PASS: inventory and chest hover, out-of-order leave, 36 placements, no list or stale icons, name/category/lore/ID, golems 2/6 x64\n";
}
"""
build.toolchain()
(build.BUILD/"inventory-test.cpp").write_text(code,encoding="utf8")
build.run("clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8","/I"+str(build.ROOT/"src"),"inventory-test.cpp","/Fe:inventory-test.exe")
build.run(build.BUILD/"inventory-test.exe")

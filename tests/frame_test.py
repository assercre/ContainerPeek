"""Compile the frame selection path with a small read-only block source."""
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

source = Path("src/ReadContainer.h").read_text(encoding="utf8")
code = r"""
#include "Panel.h"
#include <cassert>
#include <iostream>
using namespace peek;
enum class BlockActorType {ItemFrame, GlowItemFrame, Chest, Shelf};
struct BlockPos { int x,y,z; };
struct ItemStackBase {
    std::string name;
    uint8_t mCount{};
    bool mItem=true;
    bool isNull() const {return name.empty();}
    bool isEnchanted() const {return true;}
    short getAuxValue() const {return 3;}
    std::string getTypeName() const {return name;}
};
struct ItemInstance: ItemStackBase {};
struct BlockActor {
    BlockActorType kind;
    BlockActorType getType()const{return kind;}
};
struct ItemFrameBlockActor:BlockActor {
    struct {ItemInstance item;ItemInstance const& get() const {return item;}} mItem;
};
struct GlowItemFrameBlockActor: ItemFrameBlockActor {};
struct ShelfBlockActor: BlockActor {
    int size=3;
    std::array<ItemStackBase,3> items;
    int getContainerSize() const{return size;}
    ItemStackBase const& getItem(int index) const{return items.at(index);}
};
struct BlockSource {
    BlockActor const* actor=nullptr;
    BlockActor const* getBlockEntity(BlockPos pos)const {
        assert(pos.x==4 && pos.y==66 && pos.z==-5);
        return actor;
    }
};
// This fixture models an already-loaded display. live_container_test covers detach and replacement.
BlockActor const* liveActor(BlockSource const& region,BlockPos pos){return region.getBlockEntity(pos);}
void readDisplay(ItemStackBase const&,Slot& slot) {
    slot.title="Named item";slot.damage=12;slot.maximum=100;
    slot.enchants.push_back({1,3});
}
#define LL_PLAT_C
"""
code += source[source.index("inline Slot displaySlot("):source.index("inline bool supported(")]
code += r"""
int main(){
    Target target{0,4,66,-5};
    BlockSource region;
    assert(!displayedItems(region,target));
    BlockActor chest{BlockActorType::Chest};
    region.actor=&chest;
    assert(!displayedItems(region,target));
    ItemFrameBlockActor normal;
    GlowItemFrameBlockActor glow;
    normal.kind=BlockActorType::ItemFrame;
    glow.kind=BlockActorType::GlowItemFrame;
    for(auto frame:{&normal,static_cast<ItemFrameBlockActor*>(&glow)}){
        region.actor=frame;
        auto& item=frame->mItem.item;
        assert(!displayedItems(region,target));
        item.name="minecraft:bow";item.mCount=1;
        auto view=displayedItems(region,target);
        assert(view && view->target==target && view->slots.size()==1 && !view->mate && !view->furnace);
        auto& slot=view->slots.front();
        assert(slot.id==item.name && slot.count==1 && slot.foil && slot.aux==3 && slot.damage==12);
        assert(slot.title=="Named item" && slot.enchants.size()==1);
        item.name="minecraft:apple";
        assert(slot.id=="minecraft:bow" && displayedItems(region,target)->slots[0].id==item.name);
        item.mCount=0;
        assert(!displayedItems(region,target));
    }
    std::cout<<"PASS: both frame types, direct hit, empty frames, item change, display details, unrelated blocks\n";
    ShelfBlockActor shelf;
    shelf.kind=BlockActorType::Shelf;region.actor=&shelf;
    for(int mask=0;mask<8;++mask) {
        for(int i=0;i<3;++i)
            shelf.items[i]={"minecraft:sample_"+std::to_string(i),uint8_t((mask&(1<<i))?i+1:0)};
        auto p=displayedItems(region,target);
        if(!mask){assert(!p);continue;}
        assert(p && p->slots.size()==3 && p->target==target && !p->furnace && !p->mate);
        for(int i=0;i<3;++i){
            auto& s=p->slots[i];
            assert(s.count==shelf.items[i].mCount);
            if(s.count)assert(s.id==shelf.items[i].name && s.foil && s.damage==12 && s.title=="Named item");
            else assert(s.id.empty());
        }
    }
    shelf.size=2;assert(!displayedItems(region,target));
    std::cout<<"PASS: all eight shelf occupancy patterns, original order, counts and item details\n";
}
"""
root = Path(".build")
(root / "frame-fixture.cpp").write_text(code, encoding="utf8")
build.toolchain()
subprocess.run(["clang-cl.exe", "/nologo", "/std:c++20", "/MD", "/O2", "/utf-8", "/EHsc",
                "/I"+str(Path("src").resolve()), "frame-fixture.cpp", "/Fe:frame-fixture.exe"],
               cwd=root, check=True)
subprocess.run([str((root / "frame-fixture.exe").resolve())], cwd=root, check=True)

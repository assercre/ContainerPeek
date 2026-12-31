"""Native standalone checks for machine cards and bounded nested reads."""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

source=Path("src/ReadContainer.h").read_text(encoding="utf8")
code=r"""
#define LL_PLAT_C
#include "Preview.h"
#include "DevicePanel.h"
#include <map>
#include <cassert>
#include <iostream>
#include <memory>
using namespace peek;
struct CompoundTag;
namespace Tag{enum {Compound};}
struct Val{
    int number=0;
    std::string text;
    std::shared_ptr<CompoundTag> obj;
    bool hold(int)const{return bool(obj);}
    bool is_number_integer()const{return !obj && text.empty();}
    explicit operator int()const{return number;}
    template<class T>T const& get()const{return *obj;}
};
struct CompoundTag{
    std::map<std::string,Val,std::less<>> mTags;
    std::vector<CompoundTag> list;
    bool contains(std::string_view name)const{return mTags.contains(name);}
};
int tagNumber(CompoundTag const& t,std::string_view key,int d=0){
    auto it=t.mTags.find(key);
    return it==t.mTags.end()?d:it->second.number;
}
std::string tagText(CompoundTag const& t,std::string_view key,size_t limit){
    auto it=t.mTags.find(key);
    return it==t.mTags.end()?"":it->second.text.substr(0,limit);
}
template<class Fn>void forItems(CompoundTag const& tag,std::string_view key,int limit,Fn fn){
    if(key=="Items")for(auto& v:tag.list)if(limit-->0)fn(v);
}
struct ItemStackBase{
    std::string name;
    std::shared_ptr<CompoundTag> mUserData;
    bool mItem=true;
    uint8_t mCount=1;
    bool isNull()const{return !mItem;}
    bool isEnchanted()const{return false;}
    std::string getTypeName()const{return name;}
    int16_t getAuxValue()const{return 0;}
};
void readDisplayFields(ItemStackBase const&,Slot& s){s.maxStack=64;}
struct Container {
    std::vector<ItemStackBase> items;
    int getContainerSize()const{return int(items.size());}
    ItemStackBase const& getItem(int i)const{return items.at(i);}
};
enum class ContainerEnumName{DynamicContainer};
struct FullContainerName{
    ContainerEnumName mName;
    struct Number{unsigned v;unsigned& get(){return v;}} mDynamicId;
};
struct Level{
    Container content;
    int calls=0;
    Level* getContainerRegistryAccess(){return this;}
    Container* getBackingContainer(FullContainerName n){++calls;return n.mDynamicId.v==17?&content:nullptr;}
};
"""
code+=source[source.index("struct NestedBudget {"):source.index("inline Slot displaySlot(")]
code+=source[source.index("inline Slot worldSlot("):source.index("inline std::optional<Preview> inspectActor(")]
code+=r"""
int main(){
    using namespace machines;
    for(bool on:{false,true}){
        Preview cart{forEntity(0,42),false,std::vector<Slot>(5)};
        cart.slots[0]={"minecraft:stone",12};
        cart.machine=hopperCart(on);
        auto bytes=encode(cart,true,true,true);
        auto result=decode(bytes,true);
        assert(result && result->machine==cart.machine && !result->localAge && !decode(bytes));
        auto lines=device::rows(result->machine);
        assert(lines.count==1 && lines.lines[0].text==(on?"已锁定":"未锁定"));
        assert(lines.lines[0].icon==(on?device::Mark::Lock:device::Mark::Open));
        auto legacy=decode(encode(cart));
        assert(legacy && legacy->slots.size()==5 && legacy->slots.front().count==12 && legacy->machine.summary.empty());
        cart.localAge=BlockInfo{InfoKind::Animal};assert(encode(cart,true,true,true).empty());
        cart.localAge.reset();cart.slots.resize(4);assert(encode(cart,true,true,true).empty());
        bytes[19]=2;assert(!decode(bytes,true));
        assert(!live::valid(cart.machine.readout,false,5));
        for(bool activator:{false,true})for(int n=-1;n<=16;n++){
            Preview p{{0,12,64,12},false,{}};
            p.machine=rail(activator,on,n);
            int expected=!on?0:(n>0 && n<=15?n:-1);
            auto packed=encode(p,true,true,true);
            auto decoded=decode(packed,true);
            assert(decoded && decoded->machine==p.machine && !decode(packed) && encode(p).empty());
            assert(decoded->machine.readout.values[2]==expected);
            assert(decoded->machine.summary==(on?"已通电":"未通电"));
            assert(decoded->machine.detail==(expected<0?std::string{}:"信号 "+std::to_string(expected)+"/15"));
            auto rows=device::rows(decoded->machine);
            assert(rows.count==2 && rows.lines[1].icon==device::Mark::Signal);
            assert(rows.lines[1].text==(expected<0?"信号 --/15":decoded->machine.detail));
            assert(!live::valid(p.machine.readout,true,0) && !live::valid(p.machine.readout,false,1));
            packed[27]=16;assert(!decode(packed,true));
        }
    }
    assert(rail(false,-1,15).summary.empty() && rail(true,2,1).summary.empty());
    std::cout<<"PASS: cart lock, 72 rail states, optional numeric strength, older clients and invalid data\n";
    assert(ticks(0)=="0 秒" && ticks(1)=="0.05 秒" && ticks(2)=="0.1 秒" && ticks(199)=="9.95 秒");
    assert(ticks(200)=="0:10" && ticks(1200)=="1:00" && ticks(1201)=="1:01");
    assert(hopper(0,-1,-1).detail.empty() && hopper(1,0,0).summary=="已锁定");
    assert(hopper(0,3,5).detail=="收取 3 · 传输 5 刻");
    for(int s=0;s<=15;s++)assert(wire(s).summary=="信号 "+std::to_string(s)+"/15");
    assert(wire(-1).summary.empty() && wire(16).summary.empty());
    assert(repeater(3,true,1).detail=="已通电 · 已锁定");
    assert(repeater(0,false,-1).detail=="未通电" && repeater(4,true,1).summary.empty());
    assert(comparator(0,-1,-1,-1).summary=="比较模式");
    assert(comparator(1,6,12,6).detail=="后端 12 · 侧端 6" && comparator(1,6,12,6).summary=="减法模式 · 输出 6");
    for(int i=0;i<512;++i)assert(crafter(0,0,i).disabled==i);
    assert(crafter(1,1,-1).detail.empty());
    assert(hive(true,5,3).detail=="巢内 3 只" && hive(false,4,-1).detail.empty());
    assert(furnace(100,200,100,200).detail=="烧制 50% · 剩 5 秒");
    assert(furnace(0,0,50,100).detail=="烧制 50%");
    assert(brew(200,4,20).summary=="酿造 50% · 剩 0:10" && brew(200,4,20).detail=="燃料 4/20 次");
    assert(spawner("minecraft:cave_spider",-1,false).summary=="生物 洞穴蜘蛛");
    assert(spawner("minecraft:blaze",200,true).detail=="下次尝试 0:10");
    assert(spawner("minecraft:blaze",200,false).detail=="暂停计时 0:10");
    MachineInfo info;
    breed(info,100,0,6000);assert(info.summary=="求偶剩余 5 秒");
    breed(info,0,2000,6000);assert(info.summary=="繁殖冷却 1:40");
    breed(info,-1,-1,6000);assert(info.summary=="可繁殖" && info.readout.values[1]==0);
    breed(info,-35,0,-1);assert(info.summary=="可繁殖" && info.readout.values[2]==0);
    breed(info,0,2000,1000);assert(info.summary=="繁殖冷却 1:40");
    breed(info,100,-1,0);assert(info.summary=="求偶剩余 5 秒");
    std::cout<<"PASS: 9 machine groups, 512 slot masks, timers and public status fallbacks\n";
    // Read tags with sparse slots, malformed duplicates, depth and width limits.
    using TagPtr=std::shared_ptr<CompoundTag>;
    auto put=[](TagPtr tag,int pos,std::string name,TagPtr sub){
        auto& entry=tag->list.emplace_back();
        entry.mTags["Name"].text=name;
        entry.mTags["Slot"].number=pos;
        entry.mTags["Count"].number=1;
        if(sub)entry.mTags["tag"].obj=sub;
    };
    {
        Level game;
        std::vector<ItemStackBase> boxes;
        for(int i=0;i<54;++i){
            auto tag=std::make_shared<CompoundTag>();
            for(int j=0;j<27;++j)put(tag,j,"minecraft:copper_ingot",{});
            boxes.push_back({"minecraft:shulker_box",tag});
        }
        auto scan=[&](int index){
            DetailRead d{index};
            Preview p{{0,1,70,1}};
            for(int i=0;i<54;++i)p.slots.push_back(worldSlot(game,boxes[i],d.wants(i)));
            return p;
        };
        auto total=[](Preview const& p){size_t n=0;for(auto& s:p.slots)n+=s.contents.size();return n;};
        Container cargo;cargo.items.assign(boxes.begin(),boxes.begin()+27);
        auto inspectCart=[&](DetailRead details,bool pending=false){
            Preview cart{forEntity(0,41)};cart.pendingLoot=pending;
            readCargo(game,cart,cargo,27,details);return cart;
        };
        auto simple=inspectCart({DetailRead::outer}),all=inspectCart({});
        assert(total(simple)==0 && total(all)==729 && !encode(all).empty());
        assert(simple.slots.front().outerUsage==27);
        auto lost=all;lost.slots[0].contents.pop_back();assert(!DetailRead::completePin(lost,simple));
        assert(DetailRead{}.missing(simple) && DetailRead::completePin(all,simple));
        assert(total(inspectCart({},true))==0);
        for(int i=0;i<27;++i){
            auto one=inspectCart({i});
            assert(total(one)==27 && one.slots[i]==all.slots[i] && !DetailRead{i}.missing(one));
        }
        auto cartBench=[&](int index){
            auto start=Clock::now();size_t count=0;
            for(int n=0;n<400;++n)count+=total(inspectCart({index}));
            assert(count==400u*(index==-2?729:index==-1?0:27));
            return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/400;
        };
        std::cout<<"27 x 27 cart mock us/read: full "<<cartBench(-2)<<", outer "<<cartBench(-1)<<", one "<<cartBench(7)<<"\n";
        auto outer=scan(-1),full=scan(-2);
        assert(total(outer)==0 && total(full)==1458 && encode(outer).empty());
        assert(DetailRead{}.missing(outer) && !DetailRead{}.missing(full) && !DetailRead{-1}.missing(outer));
        assert(DetailRead::completePin(full,outer) && total(full)==1458);
        for(int i=0;i<54;++i){
            auto p=scan(i);
            assert(DetailRead{i}.missing(outer) && !DetailRead{i}.missing(p) && total(p)==27);
            assert(p.slots[i]==full.slots[i]);
            for(int j=0;j<54;++j)assert(p.slots[j].deferred==(i!=j));
        }
        auto other=full;other.target.z++;assert(!DetailRead::completePin(other,outer));
        auto changed=full;changed.slots[6].id="minecraft:bundle";assert(!DetailRead::completePin(changed,outer));
        boxes[9].mUserData->list[7].mTags["Name"].text="minecraft:apple";
        auto fresh=scan(9);
        assert(fresh.slots[9]!=full.slots[9] && fresh.slots[9].contents[7].id=="minecraft:apple");
        assert(scan(-1)==outer && DetailRead::completePin(full,scan(7)));
        auto bench=[&](int index){
            auto start=Clock::now();size_t count=0;
            for(int n=0;n<200;++n)count+=total(scan(index));
            assert(count==200u*(index==-2?1458:index==-1?0:27));
            return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/200;
        };
        std::cout<<"54 x 27 mock average us/read: full "<<bench(-2)<<", outer "<<bench(-1)<<", one "<<bench(7)<<"\n";
    }
    auto box=std::make_shared<CompoundTag>();
    auto bag=std::make_shared<CompoundTag>();
    auto chest=std::make_shared<CompoundTag>();
    auto barrel=std::make_shared<CompoundTag>();
    put(box,18,"minecraft:bundle",bag);put(box,18,"minecraft:dirt",{});
    put(box,40,"minecraft:stone",{});put(box,3,"minecraft:apple",{});
    put(bag,2,"minecraft:chest",chest);
    put(chest,4,"minecraft:barrel",barrel);
    put(barrel,0,"minecraft:stone",{});
    Slot v{"minecraft:shulker_box",1};NestedBudget bu;
    readNested(*box,v,nullptr,1,bu);
    assert(v.contents.size()==2 && v.contents[0].index==18 && v.contents[1].index==3);
    auto& mid=v.contents.at(0).nestedDetail.at(0);
    auto& last=mid.contents.at(0).nestedDetail.at(0);
    assert(mid.contents[0].index==2 && last.contents[0].id=="minecraft:barrel");
    assert(last.contents[0].nestedDetail.empty() && bu.left==124);
    Preview before{{},false,{v}};
    auto packet=encode(before,true,true);
    auto after=decode(packet);
    assert(after && after->slots[0].contents.size()==2 && after->slots[0].contents[0].nestedDetail.empty());
    // Simulate recursive backing references: at most 128 items, parent stays intact.
    Level live;
    auto pointer=std::make_shared<CompoundTag>();pointer->mTags["bundle_id"].number=17;
    live.content.items.resize(64,ItemStackBase{"minecraft:bundle",pointer});
    Slot dynamic{"minecraft:bundle",1};
    NestedBudget cap;
    readNested(*pointer,dynamic,&live,1,cap);
    assert(cap.left==0 && live.calls==2 && dynamic.contents.size()==64);
    assert(dynamic.contents[0].nestedDetail[0].contents.size()==64);
    assert(dynamic.contents[1].nestedDetail.empty());
    Slot remote{"minecraft:bundle",1};NestedBudget lim;
    readNested(*pointer,remote,nullptr,1,lim);
    assert(remote.contents.empty() && lim.left==128);
    std::cout<<"PASS: sparse NBT and dynamic bundles, 3 levels, 128-item cap, first-layer protocol\n";
}
"""
build.toolchain()
with tempfile.TemporaryDirectory(prefix="machine-test-",dir=build.BUILD) as temp:
    folder=Path(temp)
    (folder/"machines.cpp").write_text(code,encoding="utf8")
    subprocess.run(["clang-cl.exe","/nologo","/std:c++20","/MD","/O2","/utf-8","/EHsc",
                    "/I"+str(build.ROOT/"src"),"machines.cpp","/Fe:machines.exe"],cwd=folder,check=True)
    subprocess.run([str(folder/"machines.exe")],cwd=folder,check=True)

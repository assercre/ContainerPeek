#pragma once
#include "ExtraData.h"
#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <string_view>
#ifndef PEEK_SIGNALS_TEST
#include "ReadContainer.h"
#include <mc/world/level/block/actor/PistonBlockActor.h>
#include <mc/world/redstone/circuit/components/PulseCapacitor.h>
#include <mc/world/inventory/CraftingContainer.h>
#endif

namespace peek::extra::circuitry {
using S=std::string_view;
using std::to_string;
struct Step {int x,y,z;};
constexpr Step offsets[]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
constexpr S names[]={"下","上","北","南","西","东","未知"};
inline std::string direction(int d){return std::string(names[d>=0&&d<6?d:6]);}
constexpr int face(int x,int y,int z){
    for(int i=0;i<6;++i)if(offsets[i].x==x && offsets[i].y==y && offsets[i].z==z)return i;
    return -1;
}
// Each powered/activator rail has one connection on each side, at
// either track height or one block higher for a rising end.
constexpr int railHeight(int shape,int d){
    if(d<2 || d>5 || shape<0 || shape>5)return -1;
    bool eastWest=shape==1 || shape==2 || shape==3;
    if(eastWest!=(d>=4))return -1;
    return (shape==2 && d==5) || (shape==3 && d==4) || (shape==4 && d==2) || (shape==5 && d==3);
}
struct Heat { int capacity,seconds; };
// Duration is measured in ticks per fuel item, whereas the burn interval
// is ticks per recipe. A burning item's time is already included in lit.
inline int fuelDuration(S id,int interval,int observed,float reported){
    if(interval<=0 || interval>36000)return -1;
    if(observed>0 && observed<1000000)return observed;
    if(std::isfinite(reported) && reported>=1 && reported<1000000)return int(reported);
    // 26.60 can return no duration for accepted vanilla coal. Only use the
    // vanilla ratio for exact IDs and never for unrelated/custom fuels.
    if(id.starts_with("minecraft:"))id.remove_prefix(10);
    if(id=="coal" || id=="charcoal")return interval*8;
    if(id=="coal_block")return interval*80;
    return -1;
}
inline Heat heat(int lit,int progress,int interval,int reserve,int count){
    if(interval<=0 || interval>36000 || progress<0 || progress>interval || lit<0 || reserve<0)return {-1,-1};
    return {int((int64_t(lit)+reserve+progress)/interval),
            count>0?int((int64_t(count)*interval-progress+19)/20):0};
}
inline bool isSolidStop(S id){
    return id=="bedrock" || id=="obsidian" || id=="crying_obsidian" || id=="reinforced_deepslate" ||
           id=="barrier" || id=="end_portal_frame" || id=="end_portal" || id=="end_gateway" ||
           id=="enchanting_table" || id=="ender_chest" || id=="spawner" || id=="mob_spawner" ||
           id=="structure_block" || id=="structure_void" || id=="jigsaw" || id.ends_with("command_block");
}
struct Pulse {
    bool initialized=false,powered=false,observed=false;
    uint64_t seen=0,last=0;
    int update(uint64_t tick,bool high){
        if(initialized && (tick<seen || tick-seen>10))*this={};
        if(initialized && high && !powered){last=tick;observed=true;}
        seen=tick;powered=high;initialized=true;
        return observed?int(std::min<uint64_t>((tick-last)/20,3600)):-1;
    }
};
// Returned value is the per-craft ingredient limit, not a promise that a
// powered machine has a clock, a free output or continuous supplies.
inline int limit(std::array<int,9> const& counts,int disabled){
    int n=100000;
    for(int i=0;i<9;++i)if(!(disabled&(1<<i)) && counts[i]>0)n=std::min(n,counts[i]);
    return n==100000?0:n;
}
inline std::string compare(int sub,int out,int rear,int side){
    if(sub<0 || sub>1 || out<0 || rear<0 || side<0 || out>15 || rear>15 || side>15)return "输入未同步";
    return to_string(rear)+(sub?" − ":rear>=side?" ≥ ":" < ")+to_string(side)+" → "+to_string(out);
}
constexpr int hopperOutlet(int state,S name={}){
    // Down, north, south, west, east. An upward or unknown state has no
    // usable outlet: never guess that the hopper points down.
    constexpr S names[]={"down","","north","south","west","east"};
    if(state>=0 && state<6)return state==1?-1:state;
    if(!name.empty())for(int i=0;i<6;++i)if(name==names[i])return i;
    return -1;
}
inline std::string outletLabel(int d){
    constexpr S axis[]={"-Y","","-Z","+Z","-X","+X"};
    return hopperOutlet(d)<0?"出口未同步":"出口 "+direction(d)+" ("+std::string(axis[d])+")";
}
struct Hop {
    enum Kind { Missing,Container,Blocked,Hopper } kind=Missing;
    int d=-1;
    bool locked=false,pullSource=false,stalled=false,pullBlocked=false;
};
// Only a running hopper below the locked source can pull by itself.
// A receiving chest is also one block below, but cannot extract anything.
constexpr unsigned runningHopper=0x59e4fc;
inline bool pullsFromAbove(ExtraMark const& source,ExtraMark const& below){
    return source.id==19 && below.id==19 && below.rgb==runningHopper &&
           below.x==source.x && below.z==source.z && below.y==source.y-1;
}
// A lower, running hopper can extract during the upper hopper's cooldown.
// Prefer that route for a fresh item on a horizontal line. This is a
// prediction, not a transfer event. A full or powered extractor cannot pull.
// Never treat the block below a missed outlet as a receiver.
template<class Position,class Read>
inline void path(Position pos,ExtraData& e,Read read,ExtraData* alternative=nullptr){
    std::array<Position,31> visited{};
    int n=0;S end="已达追踪上限";
    bool pulled=false;
    auto target=read(pos);
    while(n<31 && e.marks.size()<32){
        for(int i=0;i<n;++i)if(pos.x==visited[i].x && pos.y==visited[i].y && pos.z==visited[i].z){
            e.mark(19,pos.x,pos.y,pos.z,0xff5147);e.add(19,"漏斗环路 "+to_string(n));return;
        }
        if(target.kind==Hop::Missing){end="出口未加载";break;}
        if(target.kind!=Hop::Hopper){
            bool connected=target.kind==Hop::Container;
            if(connected && target.pullSource && e.marks.size()<31){
                auto below=pos;--below.y;
                auto lower=read(below);
                if(lower.kind==Hop::Hopper && !lower.locked){
                    e.mark(19,pos.x,pos.y,pos.z,0x7fff86);
                    pos=below;target=lower;pulled=true;continue;
                }
            }
            end=connected?"到达容器":"无接收容器";
            e.mark(19,pos.x,pos.y,pos.z,connected?0x7fff86:0xff5147);break;
        }
        visited[n++]=pos;
        e.mark(19,pos.x,pos.y,pos.z,target.locked?0xff903b:runningHopper);
        if(n==31 || e.marks.size()==32)break;
        int d=hopperOutlet(target.d);
        if(d<0){end="出口未同步";break;}
        auto next=pos;
        auto delta=offsets[d];next.x+=delta.x;next.y+=delta.y;next.z+=delta.z;
        auto out=read(next);
        if(d!=0 && !target.pullBlocked){
            auto below=pos;--below.y;
            auto lower=read(below);
            if(lower.kind==Hop::Hopper && !lower.locked){
                if(alternative && alternative->marks.empty() && !target.locked && !target.stalled &&
                   (out.kind==Hop::Hopper || out.kind==Hop::Container)){
                    alternative->mark(19,pos.x,pos.y,pos.z,runningHopper);
                    path(next,*alternative,read,nullptr);
                }
                next=below;out=lower;pulled=true;
            }else if(lower.kind==Hop::Hopper && out.kind==Hop::Blocked){
                e.mark(19,below.x,below.y,below.z,0xff903b);end="下方漏斗已锁定";break;
            }
        }
        pos=next;target=out;
    }
    e.add(19,"路线 "+to_string(n)+" · "+(pulled?"下方抽取 · ":"")+std::string(end));
}
// The HUD may request cleanup on a different thread from the world's
// owner. Invalidate by generation, release observations on the next read.
inline std::atomic<uint64_t> epoch{0};
template<class T,size_t N>
inline auto& observed(){
    static thread_local std::array<T,N> values{};
    static thread_local uint64_t last=0;
    auto generation=epoch.load(std::memory_order_relaxed);
    if(last!=generation){values={};last=generation;}
    return values;
}
#ifndef PEEK_SIGNALS_TEST
inline bool loaded(BlockSource& r,BlockPos const& b){
    return b.y>=r.getMinHeight() && b.y<r.getMaxHeight() && r.getChunkAt(b)!=nullptr;
}
inline BlockPos step(BlockPos const& b,int d,int dy=0){
    auto v=offsets[d];return {b.x+v.x,b.y+v.y+dy,b.z+v.z};
}
inline int prop(Block const& block,S name){
    auto tag=blockStates(block);
    return tag?tagNumber(*tag,name,-1):-1;
}
inline int facing(Block const& block){
    auto tag=blockStates(block);
    if(!tag)return -1;
    auto d=tagNumber(*tag,"facing_direction",-1);
    if(d>=0 && d<6)return d;
    auto key=tagText(*tag,"minecraft:facing_direction",10);
    constexpr S ids[]{"down","up","north","south","west","east"};
    for(int i=0;i<6;++i)if(key==ids[i])return i;
    return -1;
}
inline int hopperFacing(Block const& block){
    auto tag=blockStates(block);
    if(!tag)return -1;
    for(S key:{"facing_direction","minecraft:facing_direction","minecraft:cardinal_direction","cardinal_direction"}){
        int d=tagNumber(*tag,key,-1);
        if(d!=-1)return hopperOutlet(d);
        auto name=tagText(*tag,key,12);
        if(!name.empty())return hopperOutlet(-1,name);
    }
    return -1;
}
inline int strength(BlockSource& r,BlockPos const& pos){
    auto c=machines::node(r,pos);
    return c?machines::measured(c->getStrength()):-1;
}
inline std::string hopperOutput(BlockSource& r,BlockPos pos,int d){
    auto source=r.getBlockEntity(pos);
    if(!source || source->getType()!=BlockActorType::Hopper)return "未同步";
    auto input=inventory(*source);
    if(!input || input->getContainerSize()!=5)return "未同步";
    if(hopperOutlet(d)<0)return "未同步";
    bool empty=true;
    for(int i=0;i<5;++i)if(!input->getItem(i).isNull()){empty=false;break;}
    if(empty)return "暂无物品";
    auto dest=step(pos,d);
    if(!loaded(r,dest))return "出口未加载";
    auto output=r.getBlockEntity(dest);
    if(!output || !supported(output->getType()) || output->getType()==BlockActorType::EnderChest)
        return "无接收容器";
    bool available=false,full=true;
    auto check=[&](BlockActor const* a){
        if(!a || pendingLoot(*a))return false;
        auto inv=inventory(*a);
        if(!inv)return false;
        int n=inv->getContainerSize();
        if(n<=0 || n>54)return false;
        for(int j=0;j<n && !available;++j){
            if(inv->isSlotDisabled(j))continue;
            auto const& slot=inv->getItem(j);
            if(!slot.isNull() && slot.mCount>=std::min(int(slot.getMaxStackSize()),inv->getMaxStackSize()))continue;
            full=false;
            for(int i=0;i<5;++i){
                auto const& item=input->getItem(i);
                if(!item.isNull() && (slot.isNull() || slot.isStackable(item)) &&
                   inv->canPushInItem(j,d^1,item)){available=true;break;}
            }
        }
        return true;
    };
    if(!check(output))return "出口未同步";
    if(!available && output->getType()==BlockActorType::Chest){
        auto const& chest=static_cast<ChestBlockActor const&>(*output);
        if(chest.mLargeChestPaired){
            auto other=chest.mLargeChestPairedPosition.get();
            if(!loaded(r,other))return "出口未加载";
            auto pair=livePartner(r,chest);
            if(!pair || !check(pair))return "出口未同步";
        }
    }
    return available?"出口畅通":full?"出口已满":"物品不匹配";
}
inline bool stoppedOutlet(S state){
    return state=="无接收容器" || state=="出口已满" || state=="物品不匹配";
}
inline std::string hopperState(BlockSource& r,BlockPos pos,Block const& block,int d){
    bool locked=prop(block,"toggle_bit")==1;
    auto state=locked?std::string("红石锁定"):hopperOutput(r,pos,d);
    if(!locked && (d<=0 || state=="暂无物品"))return state;
    auto below=step(pos,0);
    if(!loaded(r,below))return state;
    auto const& lower=r.getBlock(below);
    if(types::base(lower.getTypeName())!="hopper")return state;
    if(prop(lower,"toggle_bit")==1)return d==0 || locked || !stoppedOutlet(state)?state:"下方漏斗已锁定";
    auto pull=hopperOutput(r,pos,0);
    if(pull=="出口畅通")return locked?"红石锁定 · 下方可抽取":"下方可抽取";
    if(!locked && !stoppedOutlet(state))return state;
    if(pull=="出口已满")return "下方漏斗已满";
    if(pull=="物品不匹配")return "下方物品不匹配";
    return locked?state:pull;
}
inline std::string xyz(BlockPos p){return to_string(p.x)+" "+to_string(p.y)+" "+to_string(p.z);}
inline void route(BlockSource& r,BlockPos pos,ExtraData& e){
    path(pos,e,[&](BlockPos const& cursor)->Hop {
        if(!loaded(r,cursor))return {};
        auto const& b=r.getBlock(cursor);
        if(types::base(b.getTypeName())=="hopper"){
            int d=hopperFacing(b);
            bool locked=prop(b,"toggle_bit")==1;
            bool pullBlocked=false;
            if(d>1){
                auto below=step(cursor,0);
                if(loaded(r,below) && types::base(r.getBlock(below).getTypeName())=="hopper"){
                    auto status=hopperOutput(r,cursor,0);
                    pullBlocked=stoppedOutlet(status);
                    if(status=="暂无物品"){
                        auto lower=r.getBlockEntity(below);
                        auto inv=lower && lower->getType()==BlockActorType::Hopper?inventory(*lower):nullptr;
                        if(inv && inv->getContainerSize()==5){
                            pullBlocked=true;
                            for(int i=0;i<5;++i){
                                auto const& stack=inv->getItem(i);
                                if(stack.isNull() || stack.mCount<std::min(int(stack.getMaxStackSize()),inv->getMaxStackSize())){pullBlocked=false;break;}
                            }
                        }
                    }
                }
            }
            return {Hop::Hopper,d,locked,false,false,pullBlocked};
        }
        auto dest=r.getBlockEntity(cursor);
        bool connected=dest && supported(dest->getType()) && dest->getType()!=BlockActorType::EnderChest;
        return {connected?Hop::Container:Hop::Blocked,-1,false,
                connected && (dest->getType()==BlockActorType::Chest || types::base(b.getTypeName())=="barrel")};
    });
    // Inspect the first obstruction, not every empty hopper's output. The
    // simulation owns the inventory. Do not retain an actor after this call.
    for(size_t i=0;i<e.marks.size();++i){
        auto& m=e.marks[i];if(m.id!=19)continue;
        bool pull=i+1<e.marks.size() && pullsFromAbove(m,e.marks[i+1]);
        BlockPos cursor{m.x,m.y,m.z};
        if(!loaded(r,cursor))break;
        auto const& block=r.getBlock(cursor);
        std::string reason;
        if(m.rgb==0xff903b && !pull)reason="红石锁定";
        else if(m.rgb==0xff5147){
            if(types::base(block.getTypeName())=="hopper")break; // The red closing edge is a loop.
            reason="无接收容器";
        }
        else if(types::base(block.getTypeName())=="hopper"){
            auto state=hopperState(r,cursor,block,hopperFacing(block));
            if(stoppedOutlet(state) || state=="下方漏斗已满" || state=="下方物品不匹配")reason=state;
        }
        if(reason.empty())continue;
        if(m.rgb!=0xff903b)m.rgb=0xff5147;
        e.add(19,"堵点 "+xyz(cursor)+" · "+reason);break;
    }
}
// Planar wire tracing, not a simulation of quasi-connectivity. The scan is
// bounded even for dense dust carpets. Cache only coordinates and readings.
inline void network(BlockSource& r,Target t,BlockPos pos,ExtraData& e){
    struct Network{Target key{};uint64_t tick=0;bool valid=false;ExtraData data;};
    auto& recent=observed<Network,8>();
    auto& memo=recent[(unsigned(t.x)*7u+unsigned(t.z))%recent.size()];
    auto tick=r.getLevel().getCurrentTick().tickID;
    if(!memo.valid || memo.key!=t || tick<memo.tick || tick-memo.tick>=4){
        memo={t,tick,true,{}};
        auto& data=memo.data;
        std::array<BlockPos,64> queue{};queue[0]=pos;
        int n=1,devices=0;
        for(int i=0;i<n && data.marks.size()<32;++i){
            auto b=queue[i];if(!loaded(r,b))continue;
            auto const& block=r.getBlock(b);
            auto key=types::key(block.getTypeName());
            bool wire=key=="redstone_wire";
            if(wire){
                auto signal=machines::measured(prop(block,"redstone_signal"));
                if(signal>=0)data.mark(11,b.x,b.y,b.z,signal?0x682423u+unsigned(signal)*0xa0000u:0x625b58u);
            }else if(devices<3 && i && (key=="unpowered_repeater" || key=="unpowered_comparator" ||
                        key=="observer" || key=="dispenser" || key=="dropper" || key=="hopper")){
                auto v=strength(r,b);
                if(v<0 && (key=="dispenser" || key=="dropper" || key=="hopper")){
                    int state=prop(block,key=="hopper"?"toggle_bit":"triggered_bit");
                    if(state==0 || state==1)v=state*15;
                }
                if(v>=0){++devices;data.add(11,"设备 "+std::string(key)+" "+xyz(b)+" · "+to_string(v)+"/15");}
            }
            if(i && !wire)continue;
            for(int d=2;d<=5 && n<int(queue.size());++d){
                auto next=step(b,d);bool seen=false;
                for(int j=0;j<n;++j)if(queue[j]==next){seen=true;break;}
                if(!seen)queue[n++]=next;
            }
        }
    }
    for(auto& m:memo.data.marks)e.mark(m.id,m.x,m.y,m.z,m.rgb);
    for(auto& l:memo.data.lines)e.add(l.id,l.text);
}
inline void piston(BlockSource& r,BlockPos const& pos,ExtraData& e){
    auto actor=r.getBlockEntity(pos);
    if(!actor || actor->getType()!=BlockActorType::PistonArm){e.add(14,"未同步");return;}
    auto const& arm=static_cast<PistonBlockActor const&>(*actor);
    auto const& delta=arm.getFacingDir(r);
    int d=face(delta.x,delta.y,delta.z);
    if(d<0){e.add(14,"未同步");return;}
    auto state=arm.mState;
    e.add(14,"推动方向 "+direction(d)+" · "+(state==PistonState::Retracted?"已收回":
             state==PistonState::Expanded?"已伸出":state==PistonState::Expanding?"伸出中":"收回中"));
    if(state!=PistonState::Retracted){
        auto attached=arm.mAttachedBlocks->size();
        if(state!=PistonState::Expanded || attached)e.add(14,"移动方块 "+to_string(attached));
        return;
    }
    // Never call _checkAttachedBlocks: it mutates the actor's own work lists.
    // For a resting arm, report a conservative axial scan and label every
    // estimate. Sticky side branches are measured only while moving.
    auto cursor=pos;
    for(int i=0;i<=12;++i){
        cursor=step(cursor,d);
        if(cursor.y<r.getMinHeight() || cursor.y>=r.getMaxHeight()){e.add(14,"世界边界");return;}
        if(!loaded(r,cursor)){e.add(14,"前方未加载");return;}
        auto const& b=r.getBlock(cursor);
        auto id=types::base(b.getTypeName());
        if(b.isAir() || id=="water" || id=="flowing_water" || id=="lava" || id=="flowing_lava" ||
           b.getBlockType().detachesOnPistonMove(r,cursor)){e.add(14,"直线估计 "+to_string(i)+"/12");return;}
        if(isSolidStop(id)){e.add(14,"前方阻挡 "+std::string(id));return;}
        if(i==12){e.add(14,"超过推动上限");return;}
        if(id=="slime" || id=="slime_block" || id=="honey_block"){e.add(14,"黏附数量待测");return;}
    }
}
inline void observer(BlockSource& r,BlockPos const& pos,Block const& b,Target t,ExtraData& e){
    auto out=machines::circuit<PulseCapacitor>(r,pos,CircuitComponentType::PulseCapacitor);
    int d=out?out->getPoweroutDirection():-1;
    if(d<0 || d>5){auto direction=facing(b);d=direction<0?-1:direction^1;}
    if(d>=0)e.add(15,"检测 "+direction(d^1)+" · 输出 "+direction(d));
    if(e.signal<0){e.add(15,"未同步");return;}
    struct Sample{Target key{};Pulse pulse;};
    // Bounded, per-tick observations. Do not invent an edge on first sight.
    auto& cache=observed<Sample,64>();
    auto& slot=cache[(uint32_t(t.x)*31u+uint32_t(t.z)*17u+uint32_t(t.y)*7u+uint32_t(t.dim))%cache.size()];
    if(slot.key!=t)slot={t};
    auto since=slot.pulse.update(r.getLevel().getCurrentTick().tickID,e.signal>0);
    if(since<0)e.add(15,e.signal?"正在触发":"等待触发");
    else e.add(15,"距上次触发 "+to_string(since)+(since==3600?"+s":"s"));
}
inline void furnace(BlockSource& r,BlockPos const& pos,ExtraData& e){
    auto actor=r.getBlockEntity(pos);
    if(!actor || (actor->getType()!=BlockActorType::Furnace && actor->getType()!=BlockActorType::BlastFurnace &&
       actor->getType()!=BlockActorType::Smoker))return;
    auto const& f=static_cast<FurnaceBlockActor const&>(*actor);
    auto data=inventory(f);if(!data || data->getContainerSize()!=3)return;
    auto const& fuel=data->getItem(1);
    auto interval=int(f.mBurnInterval);
    if(interval<=0 || interval>36000)return;
    bool reserveUnknown=false;
    int reserve=0;
    if(!fuel.isNull() && fuel.mItem && FurnaceBlockActor::isItemAllowedInFuelSlot(1,fuel,fuel.mCount)){
        auto const& last=f.mLastFuelItem.get();
        bool same=f.mLitTime>0 && last.mItem && &*last.mItem==&*fuel.mItem && last.mAuxValue==fuel.mAuxValue;
        int observed=same?int(f.mLitDuration):0;
        float reported=FurnaceBlockActor::getItemBurnDuration(*fuel.mItem,float(interval));
        int duration=fuelDuration(fuel.getTypeName(),interval,observed,reported);
        if(duration>0)reserve=duration*int(fuel.mCount);
        else reserveUnknown=true;
    }
    auto const& in=data->getItem(0);
    int n=in.isNull()?0:int(in.mCount);
    auto result=heat(f.mLitTime,f.mCookingProgress,interval,reserve,n);
    if(result.capacity<0){e.add(17,"未同步");return;}
    e.add(17,std::string(reserveUnknown?"余火可烧 ":"燃料可烧约 ")+to_string(result.capacity));
    if(!n)return;
    auto const& product=data->getItem(2);
    if(!product.isNull() && product.mCount>=product.getMaxStackSize())e.add(17,"成品已满");
    else if(result.capacity<n && !reserveUnknown)e.add(17,"燃料不足 · 缺口 "+to_string(n-result.capacity)+" 件");
    else if(result.capacity<n)e.add(17,"未同步");
    else if(f.mLitTime>0 && f.mCookingProgress>0)e.add(17,"预计烧完 "+to_string(result.seconds)+"s");
}
struct RecipeMemo {
    struct Grid {
        std::array<std::string,9> input{};
        std::array<int,9> aux{},counts{};
        // 0 = no tag, 1 = empty compound, 2 = a single integer Damage field.
        // Preserve the distinction even for Damage=0. Never retain item NBT.
        std::array<int,9> kind{},damage{};
        bool operator==(Grid const&)const=default;
    };
    Target key{};
    int disabled=0;
    uint64_t seen=0,queried=0,matched=0;
    bool valid=false,positive=false;
    // An exact miss can still be a partial match for the last successful recipe.
    Grid snapshot,lastGood;
    std::string output;
};
inline void crafter(BlockSource& r,BlockPos const& pos,Target t,ExtraData& e){
    auto actor=r.getBlockEntity(pos);
    if(!actor || actor->getType()!=BlockActorType::Crafter || pendingLoot(*actor))return;
    auto data=inventory(*actor);if(!data || data->getContainerSize()!=9)return;
    auto const& crafter=static_cast<CrafterBlockActor const&>(*actor);
    int disabled=int(crafter.mDisabledSlots->to_ulong());
    auto& recent=observed<RecipeMemo,16>();
    auto& cache=recent[(uint32_t(t.x)*17u+uint32_t(t.y)+uint32_t(t.z)*31u)%recent.size()];
    auto tick=r.getLevel().getCurrentTick().tickID;
    if(cache.key!=t || cache.disabled!=disabled || tick<cache.seen)cache={};
    cache.key=t;cache.disabled=disabled;cache.seen=tick;
    if(!cache.output.empty() && tick-cache.matched>1200)cache.output.clear();
    RecipeMemo::Grid current;
    auto& [input,aux,counts,kind,damage]=current;
    bool clean=true,compatible=!cache.output.empty();
    int missing=0,empty=0;
    for(int i=0;i<9;++i){
        auto const& item=data->getItem(i);
        if(!item.isNull()){
            input[i]=item.getTypeName();counts[i]=item.mCount;aux[i]=item.getAuxValue();
            if(item.mUserData){
                auto const& fields=(*item.mUserData).mTags;
                if(fields.empty())kind[i]=1;
                else if(fields.size()==1 && fields.begin()->first=="Damage" && fields.begin()->second.hold(Tag::Int)){
                    kind[i]=2;damage[i]=int(fields.begin()->second);
                }else clean=false;
            }
            if(input[i]!=cache.lastGood.input[i] || aux[i]!=cache.lastGood.aux[i] ||
               kind[i]!=cache.lastGood.kind[i] || damage[i]!=cache.lastGood.damage[i])compatible=false;
        }else{
            if(!(disabled&(1<<i)))++empty;
            if(!cache.lastGood.input[i].empty())missing|=1<<i;
        }
    }
    int operations=limit(counts,disabled);
    if(!clean || !compatible)cache.output.clear();
    if(!clean || !operations)cache.valid=false;
    if(!operations && !(missing && !cache.output.empty())){e.add(16,"暂无材料");return;}
    // Do not extend the expiry on hits. Recheck unchanged inputs periodically
    // in case recipes have been reloaded without a world transition.
    bool cached=cache.valid && tick-cache.queried<(cache.positive?60u:10u) && current==cache.snapshot;
    std::string output;
    if(cached){if(cache.positive)output=cache.output;}
    else if(operations){
        // Query against a private copy, never the live inventory or its LRU.
        CraftingContainer grid(3,3);
        for(int i=0;i<9;++i)if(counts[i])grid.setItem(i,data->getItem(i));
        auto list=CrafterBlockActor::getCraftableItem(grid,r.getLevel());
        if(!list.empty() && !list.front().isNull()){
            auto id=list.front().getTypeName();
            if(validId(id))output=std::string(types::base(id));
        }
        if(clean){
            cache.snapshot=std::move(current);
            cache.valid=true;cache.queried=tick;cache.positive=!output.empty();
            if(cache.positive){
                cache.matched=tick;cache.output=output;cache.lastGood=cache.snapshot;
            }
        }
    }
    if(!output.empty()){
        e.add(16,"配方 "+output);
        e.add(16,"预计可合成 "+to_string(operations));
    }else if(missing && !cache.output.empty()){
        e.add(16,"上次配方 "+cache.output);
        for(int i=0,shown=0;i<9 && shown<3;++i)if(missing&(1<<i)){
            auto const& key=cache.lastGood.input[i];int n=0;
            for(int j=i;j<9;++j)if((missing&(1<<j)) && cache.lastGood.input[j]==key){missing&=~(1<<j);++n;}
            e.add(16,"缺少 "+std::string(types::base(key))+" ×"+to_string(n));++shown;
        }
    }else{
        e.add(16,"没有匹配配方");
        if(empty)e.add(16,"空材料格 "+to_string(empty));
    }
}
#endif
}
namespace peek::extra {
inline void clearSignalCaches(){circuitry::epoch.fetch_add(1,std::memory_order_relaxed);}
#ifndef PEEK_SIGNALS_TEST
inline void signals(Player& player,Target t,std::optional<Preview>& p,uint64_t features){
    using namespace circuitry;
    if(!(features&((bit(20)-1)^ (bit(8)-1))) || entityTarget(t) || (p && p->pendingLoot))return;
    auto& r=player.getDimensionBlockSource();
    BlockPos pos{t.x,t.y,t.z};
    if(!loaded(r,pos))return;
    auto const& b=r.getBlock(pos);
    auto key=types::key(b.getTypeName());
    bool hopper=key=="hopper",rail=key=="golden_rail" || key=="activator_rail",pistonBlock=key=="piston" || key=="sticky_piston";
    bool observerBlock=key=="observer",comparator=key=="unpowered_comparator";
    bool eject=key=="dropper" || key=="dispenser";
    bool plot=enabled(features,11) || enabled(features,12);
    if(!eject && !hopper && !rail && !pistonBlock && !observerBlock && !comparator &&
       key!="redstone_wire" && key!="unpowered_repeater" && key!="crafter" && key!="detector_rail" &&
       key!="furnace" && key!="smoker" && key!="blast_furnace")return;
    ExtraData append;
    auto& e=p?p->extra:append;
    if(enabled(features,11) && (key=="redstone_wire" || comparator || observerBlock || eject || key=="unpowered_repeater"))
        network(r,t,pos,e);
    if(plot || (enabled(features,15) && observerBlock) || (enabled(features,18) && key=="detector_rail")){
        if(p && p->machine.power.side!=Connector::None)e.signal=p->machine.power.value;
        else if(key=="redstone_wire")e.signal=machines::measured(prop(b,"redstone_signal"));
        else if(comparator && p && p->machine.readout.kind==Meter::Compare)e.signal=machines::measured(p->machine.readout.values[1]);
        else if(eject){auto trigger=prop(b,"triggered_bit");if(trigger==0 || trigger==1)e.signal=trigger*15;}
        else if(rail || comparator)e.signal=strength(r,pos);
        else if(auto port=machines::connector(types::base(b.getTypeName()));port!=Connector::None)
            e.signal=machines::analog(r,pos,port);
    }
    if(hopper){
        auto d=hopperFacing(b);
        if(enabled(features,8))e.add(8,outletLabel(d));
        if(enabled(features,9))e.add(9,hopperState(r,pos,b,d));
        if(enabled(features,19))route(r,pos,e);
    }else if(key=="detector_rail" && enabled(features,18) && (!p || p->machine.power.side==Connector::None)){
        e.add(18,e.signal<0?"未同步":"信号 "+to_string(e.signal)+"/15");
    }
    else if(observerBlock && enabled(features,15))observer(r,pos,b,t,e);
    else if(comparator && enabled(features,13)){
        auto read=p && p->machine.readout.kind==Meter::Compare?p->machine:machines::read<true>(r,pos,r.getBlockEntity(pos),&b);
        auto [sub,out,rear,side]=read.readout.values;
        e.add(13,compare(sub,out,rear,side));
    }else if(pistonBlock && enabled(features,14))piston(r,pos,e);
    else if(key=="crafter" && enabled(features,16))crafter(r,pos,t,e);
    else if((key=="furnace" || key=="smoker" || key=="blast_furnace") && enabled(features,17))furnace(r,pos,e);
    if(!p && !append.empty()){p.emplace(Preview{t});p->extra=std::move(append);}
}
#endif
}

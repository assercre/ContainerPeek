#pragma once
#include "AreaLedger.h"
#include "SurveyChunks.h"
#include "ReadContainer.h"
#include "ExtraWire.h"
#include <mc/world/actor/item/ItemActor.h>

namespace peek::area {
inline bool nearby(Player& p,Target t){
    if(t.dim!=int(p.getDimensionId()))return false;
    auto pos=p.getPosition();
    double dx=pos.x-(t.x+.5),dy=pos.y-(t.y+.5),dz=pos.z-(t.z+.5);
    return dx*dx+dy*dy+dz*dz<=16*16;
}
// Created on the stack for one owning server tick. Only complete totals of
// public block inventories are reusable. Never cache a player, actor, drop,
// entity list, request serial or permission result.
struct TickStock {
    struct Entry {void const* source;Target center;int radius;decltype(Sample::items) totals;std::optional<Target> corner;};
    std::vector<Entry> entries;
    bool restore(void const* source,Query const& q,Sample& out) const {
        for(auto const& e:entries)if(e.source==source && e.center==q.at && e.radius==q.radius && e.corner==q.corner){
            out.items=e.totals;
            return true;
        }
        return false;
    }
};
// Owning level tick only. Never read storage from client-side block actors.
inline Sample collect(Player& player,Query q,TickStock* cache=nullptr){
    Sample s;
    auto& region=player.getDimensionBlockSource();
    auto t=q.at;
    int r=q.radius;
    if(!q.validShape()){s.partial=true;return s;}
    auto a0=q.low(),b0=q.high();
    if(!(q.mask&1))cache=nullptr;
    if(!cache || !cache->restore(&region,q,s)){
        int boxes=0;
        std::vector<Target> mates;
        int bottom=std::max(a0.y,int(region.getMinHeight()));
        int top=std::min(b0.y+1,int(region.getMaxHeight()));
        SurveyChunks chunks(a0.x,a0.z,b0.x,b0.z,[&](int x,int z){return bool(region.getChunkAt(BlockPos{x,t.y,z}));});
        s.partial=chunks.partial;
        if(q.mask&1)for(int x=a0.x;x<=b0.x;x++)for(int z=a0.z;z<=b0.z;z++){
            if(!chunks.loaded(x,z))continue;
            for(int y=bottom;y<top;y++){
                BlockPos pos{x,y,z};
                auto const& b=region.getBlock(pos);
                if(wire52::publicKind(b.getTypeName())==wire52::PublicKind::None)continue;
                Target here{t.dim,x,y,z};
                if(std::find(mates.begin(),mates.end(),here)!=mates.end())continue;
                if(++boxes>64){s.partial=true;continue;}
                auto a=loadedActor(region,pos,b);
                if(!a || pendingLoot(*a)){s.partial=true;continue;}
                auto preview=inspectBlock(player.getLevel(),region,here,nullptr,false,false,DetailRead{DetailRead::counts});
                if(!preview || preview->pendingLoot){s.partial=true;continue;}
                if(preview->mate)mates.push_back(*preview->mate);
                for(auto& slot:preview->slots)if(slot.count)s.add(slot.id,slot.count,false);
            }
        }
        if(cache && !s.partial && cache->entries.size()<16)
            cache->entries.push_back({&region,t,r,s.items,q.corner});
    }
    Vec3 lo{float(a0.x),float(a0.y),float(a0.z)},hi{float(b0.x+1),float(b0.y+1),float(b0.z+1)};
    int visited=0;
    for(Actor* a:region.fetchEntities(&player,AABB{lo,hi},true,false)){
        if(++visited>512){s.partial=true;break;}
        if(!a || a->mRemoved || !a->isInWorld() || a->isPlayer() || !a->isAlive() ||
           int(a->getDimensionId())!=t.dim)continue;
        auto p=a->getPosition();
        if(!q.contains(p.x,p.y,p.z))continue;
        if(a->isType(ActorType::ItemEntity)){
            if(q.mask&1){
                auto const& stack=static_cast<ItemActor const*>(a)->mItem.get();
                if(stack.mItem && stack.mCount && !stack.isNull())s.add(stack.getTypeName(),stack.mCount,true);
            }
        }else if((q.mask&2) && a->hasType(ActorType::Mob) && !a->isInvisible()){
            auto id=a->getTypeName();
            if(types::base(id)!="armor_stand")s.mob(id);
        }
    }
    return s;
}
#ifndef LL_PLAT_C
struct Lease {
    std::optional<Query> query;
    Clock::time_point expiry{},next{},resumeUntil{};
    std::string block;
    void update(std::string_view msg,Clock::time_point now){
        if(msg=="A 0"){query.reset();block.clear();expiry={};resumeUntil={};return;}
        auto incoming=Query::parse(msg);
        if(query!=incoming || now>=resumeUntil)block.clear();
        query=incoming;
        expiry=now+2800ms;
    }
    void tick(Player& p,std::optional<Target> hit,Clock::time_point now,TickStock* cache=nullptr){
        if(!query)return;
        auto t=query->at;
        if(!nearby(p,t) || (query->corner && !nearby(p,*query->corner))){query.reset();return;}
        // Stop all reads after missed heartbeats. Keep just the confirmed center
        // for a brief screen transition. A changed request must pass the ray again.
        if(now>=expiry){
            if(now>=resumeUntil)query.reset();
            return;
        }
        if(now<next)return;
        if(block.empty()){
            if(query->standing){
                auto at=p.getFeetBlockPos();
                if(t.x!=at.x || t.y!=at.y || t.z!=at.z)return;
            }else if(hit!=t)return;
        }
        next=now+1s;
        auto& region=p.getDimensionBlockSource();
        BlockPos pos{t.x,t.y,t.z};
        if(t.y<region.getMinHeight() || t.y>=region.getMaxHeight() || !region.getChunkAt(pos)){query.reset();return;}
        if(query->standing)block="@feet";
        else{
            auto const& b=region.getBlock(pos);
            if(b.isAir() || (!block.empty() && b.getTypeName()!=block)){query.reset();return;}
            block=b.getTypeName();
        }
        resumeUntil=now+90s;
        auto q=*query;
        script::send(p,script::interest,collect(p,q,cache).pack(q.serial));
    }
};
#endif
}

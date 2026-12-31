#pragma once
#include "ScriptChannel.h"
#include "CameraPick.h"
#include "ExtraSignals.h"
#include "ContainerTitle.h"
#include "ExtraNature.h"
#include <mc/world/level/block/actor/component/IVanillaMainBlockActorComponent.h>
#include <mc/safety/RedactableString.h>
namespace peek::extra {
// The two providers operate only on the owning simulation thread. Keep the
// ordinary preview even if an optional component is absent or throws.
inline void enrich(Player& player,Target t,std::optional<Preview>& p,uint64_t flags,bool showChief=true,bool wide=false){
    if(!flags)return;
    if(p && !entityTarget(t) && !p->pendingLoot && !p->slots.empty() && t.dim==int(player.getDimensionId()))try{
        auto& r=player.getDimensionBlockSource();
        auto add=[&](Target where){
            BlockPos b{where.x,where.y,where.z};
            if(!circuitry::loaded(r,b))return TitleResult::Suppressed;
            auto* a=liveActor(r,b);
            if(!a || !supported(a->getType()) || pendingLoot(*a))return TitleResult::Suppressed;
            return addContainerTitle(p->extra,a->_getMainComponent(),[&]{return inventory(*a);});
        };
        if(add(t)==TitleResult::Missing && p->mate)add(*p->mate);
    }catch(...){/* Unavailable optional names leave the ordinary title intact. */}
    if(flags&((bit(20)-1)&~(bit(8)-1)))try{signals(player,t,p,flags);}catch(...){if(enabled(flags,52))throw;}
    if(flags&((bit(36)-1)&~(bit(20)-1)))try{nature(player,t,p,flags,showChief,wide);}catch(...){if(enabled(flags,52))throw;}
}
}

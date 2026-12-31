#pragma once
#include "LastSeen.h"
#include "ReadContainer.h"
#include <mc/world/containers/managers/models/ContainerManagerModel.h>
#include <variant>
namespace peek {
inline bool screenMatches(SharedTypes::Legacy::ContainerType type,std::string_view key) {
    using T=SharedTypes::Legacy::ContainerType;
    switch(type) {
    case T::Container:return expectedSlots(key)==27;
    case T::Hopper:return key=="hopper";
    case T::Dispenser:return key=="dispenser";
    case T::Dropper:return key=="dropper";
    case T::Crafter:return key=="crafter";
    case T::BrewingStand:return key=="brewing_stand";
    case T::Furnace:return key=="furnace";
    case T::BlastFurnace:return key=="blast_furnace";
    case T::Smoker:return key=="smoker";
    default:return false;
    }
}
inline bool historyMatches(BlockSource& region,Preview const& v,std::string_view id) {
    BlockPos pos{v.target.x,v.target.y,v.target.z};
    if(!region.getChunkAt(pos) || region.getBlock(pos).getTypeName()!=id)return false;
    return liveSlots(region,v,region.getBlock(pos));
}
template<class Observe>
inline bool captureVisible(LastSeen& history,ll::event::BeforeUIRenderEvent& ev,Layout const& layout,Observe&& observe,bool keep) {
    auto& screen=ev.screenView();
    auto controller=screen.mController.get();
    if(!controller || !controller->_isContainerScreen() || screen.mIsExiting || screen.mIsTerminating)return false;
    auto now=Clock::now();
    if(now<history.next)return false;
    auto player=ev.uiRenderContext().mClient.getLocalPlayer();
    if(!player || !player->isInWorld() || !player->isAlive())return false;
    auto manager=player->mContainerManager.get();
    if(!manager)return false;
    auto const& context=manager->mScreenContext.get();
    auto const* pos=std::get_if<BlockPos>(&context.mOwner.get());
    if(!pos || (context.mPlayer && context.mPlayer!=player))return false;
    auto& region=player->getDimensionBlockSource();
    if(!liveActor(region,*pos))return false;
    auto const& id=region.getBlock(*pos).getTypeName();
    auto key=types::key(id);
    if(!screenMatches(manager->getContainerType(),key))return false;
    auto target=asTarget(*player,*pos);
    Preview v{target,false,{}};
    v.mate=chestMate(region,target);
    if(!layout.filters.allows(id,false,v.mate.has_value()))return false;
    history.next=now+std::chrono::milliseconds(125);
    auto items=manager->getItemCopies();
    if(items.size()!=expectedSlots(key)*(v.mate?2:1))return false;
    if(items.size()==3)v.furnace=Furnace{};
    v.slots.reserve(items.size());
    for(auto const& item:items)v.slots.push_back(displaySlot(item));
    observe(v,id);
    if(keep)history.remember(std::move(v),id,now);
    return true;
}
}

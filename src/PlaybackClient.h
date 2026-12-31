#pragma once
#include "PlaybackTrack.h"
#include <ll/api/event/world/ClientLevelTickEvent.h>

namespace peek::movie {
inline PlaybackApiV1 const* apiFor(HMODULE mod){
    if(!mod)return nullptr;
    auto acquire=reinterpret_cast<decltype(&playback_acquire_api)>(GetProcAddress(mod,"playback_acquire_api"));
    auto api=acquire?acquire(PLAYBACK_API_VERSION):nullptr;
    if(!api || api->structSize<sizeof(PlaybackApiV1) || api->apiVersion!=PLAYBACK_API_VERSION ||
       !api->getState || !api->registerChannel || !api->unregisterChannel || !api->writeRecord)return nullptr;
    return api;
}
inline bool shuttingDown(){
    using Check=BOOLEAN(NTAPI*)();
    auto dll=GetModuleHandleW(L"ntdll.dll");
    auto check=dll?reinterpret_cast<Check>(GetProcAddress(dll,"RtlDllShutdownInProgress")):nullptr;
    return check && check();
}
struct PlaybackClient {
    Bridge data;
    std::atomic<PlaybackApiV1 const*> api=nullptr;
    std::atomic_bool replay=false,writing=false;
    // The render pass may request one legacy sample. Never keep a
    // ClientLevel, block entity or container pointer across a frame.
    struct Legacy {
        Target hit{};
        uint64_t generation{};
        std::string type;
        bool operator==(Legacy const&)const=default;
    };
    std::mutex legacyMutex;
    std::optional<Legacy> requested,checked;
    Sample fallback;
    Clock::time_point checkedAt{};
    void forgetLegacy(){
        std::lock_guard guard(legacyMutex);
        requested.reset();checked.reset();fallback={};checkedAt={};
    }
    Sample legacy(Target t,std::string_view id,PlaybackState const& state){
        std::lock_guard guard(legacyMutex);
        if(!requested || requested->hit!=t || requested->type!=id || requested->generation!=state.seekGeneration)
            requested=Legacy{t,state.seekGeneration,std::string(id)};
        if(checked==requested && fallback.tick<=state.currentTick)return fallback;
        return {};
    }
    void sampleLegacy(Level& level){
        Legacy key;
        auto now=Clock::now();
        {
            std::lock_guard guard(legacyMutex);
            if(!requested || (requested==checked && now-checkedAt<std::chrono::milliseconds(150)))return;
            key=*requested;
            requested.reset();
        }
        auto s=state();
        if(!visible(s) || s.seekGeneration!=key.generation || s.currentTick<0 || entityTarget(key.hit))return;
        auto client=ll::service::getClientInstance();
        auto p=client?client->getLocalPlayer():nullptr;
        if(!p || !p->isInWorld() || &p->getLevel()!=&level || int(p->getDimensionId())!=key.hit.dim)return;
        auto& region=p->getDimensionBlockSource();
        auto t=key.hit;
        BlockPos pos{t.x,t.y,t.z};
        if(!region.getChunkAt(pos) || region.getBlock(pos).getTypeName()!=key.type ||
           !expectedSlots(types::key(key.type)) || types::base(key.type)=="ender_chest")return;
        // Only the offline replay's reconstructed client level. A null
        // viewer cannot resolve private inventories. Skip NBT and machines.
        auto v=inspectBlock(level,region,t,nullptr,false,false,DetailRead{DetailRead::counts});
        Sample sample;
        if(v && supported(key.type,*v) && historyMatches(region,*v,key.type) &&
           std::any_of(v->slots.begin(),v->slots.end(),[](auto const& item){return item.count;}))
            sample={std::make_shared<Preview const>(std::move(*v)),key.type,s.currentTick};
        std::lock_guard guard(legacyMutex);
        checked=std::move(key);checkedAt=now;fallback=std::move(sample);
    }
    Clock::time_point retry{};
    void close(){
        auto before=api.exchange(nullptr);
        writing=false;replay=false;forgetLegacy();
        data.unbind(before && !shuttingDown() && apiFor(GetModuleHandleW(L"playback.dll"))==before?before:nullptr);
        retry={};
    }
    PlaybackState state()const{
        PlaybackState s{sizeof(PlaybackState)};
        auto current=api.load();
        if(current && current->getState(&s) && s.structSize>=sizeof(s) && s.apiVersion==PLAYBACK_API_VERSION)return s;
        return {};
    }
    template<class Log> void update(Log log){
        auto active=api.load();
        auto now=Clock::now();
        if(!active){
            if(now<retry)return;
            retry=now+std::chrono::seconds(2);
            auto mod=ll::mod::ModManagerRegistry::getInstance().getMod("playback");
            if(!mod || !mod->isEnabled())return;
            active=apiFor(GetModuleHandleW(L"playback.dll"));
            if(!active)return;
            api.store(active);
            retry={};
            log(184,"Playback API v1 detected");
        }
        auto s=state();
        replay=bool(s.flags&PLAYBACK_STATE_REPLAY_ACTIVE);
        if(!data.registered && now>=retry){
            retry=now+std::chrono::seconds(3);
            data.bind(*active);
            if(data.registered)log(185,"Playback state channels ready");
        }
        writing=recording(s) && data.registered;
        if(data.tick(*active,s))log(186,"Playback snapshot recorded");
    }
};
}

#pragma once
#include "LastSeen.h"
#include "playback/abi.h"
#include <mutex>
#include <utility>

namespace peek::movie {
// Retained Playback state is keyed by (channel, actor). Use a bounded pool
// of global channels so different boxes survive a seek without fake actor IDs.
constexpr size_t containers=24,lanes=containers+8;
constexpr uint32_t schema=1;
using Image=std::shared_ptr<Preview const>;
struct Sample {
    Image value;
    std::string type;
    int64_t tick{};
    bool covers(Target t)const{return value && LastSeen::samePosition(*value,t);}
    bool intersects(Preview const& p)const{return covers(p.target) || (p.mate && covers(*p.mate));}
};
inline bool supported(std::string_view type,Preview const& p){
    if(!validId(type) || p.pendingLoot || p.slots.size()>maxSlots)return false;
    if(entityTarget(p.target))
        return types::base(type)!="player" && runtimeId(p.target) && !p.mate &&
               (p.health || p.info || p.localAge || p.resident || !p.slots.empty());
    auto key=types::key(type);
    if(key=="ender_chest" || !expectedSlots(key))return false;
    if(p.mate && ((key!="chest" && key!="trapped_chest" && key!="copper_chest") ||
                  !pairDirection(p.target,*p.mate)))return false;
    return p.slots.size()==expectedSlots(key)*(p.mate?2:1);
}
// Only public grid values are recorded, never player inventories, private
// ender chests, item text, nested stacks, player notes or village links.
inline Preview snapshot(Preview const& src,std::optional<Health> hp={}){
    Preview p{src.target};
    p.mate=src.mate;p.furnace=src.furnace;
    if(entityTarget(src.target)){
        p.health=hp?hp:src.health;
        if(src.info && src.info->animal())p.info=src.info;
        p.localAge=src.localAge;
        p.resident=src.resident;
    }
    p.slots.reserve(src.slots.size());
    for(auto const& s:src.slots){
        auto& out=p.slots.emplace_back();
        if(s.count){out.id=s.id;out.count=s.count;out.aux=s.aux;out.foil=s.foil;}
    }
    return p;
}
inline std::string pack(Sample const& s){
    if(!s.value || s.tick<0 || !supported(s.type,*s.value))return {};
    auto payload=encode(*s.value,true,true,true,true,true,true);
    if(payload.empty() || payload.size()+s.type.size()+9>PLAYBACK_MOD_DATA_MAX_RECORD_SIZE)return {};
    std::string out;
    for(int i=0;i<8;++i)out.push_back(char((uint64_t(s.tick)>>(8*i))&255));
    out.push_back(char(s.type.size()));
    out+=s.type;out+=payload;
    return out;
}
inline Sample unpack(PlaybackRecord const& r,bool actor){
    if(r.structSize<sizeof(r) || r.channelVersion!=schema || r.actorRuntimeId || !r.data ||
       r.size<=9 || r.size>PLAYBACK_MOD_DATA_MAX_RECORD_SIZE || r.tick<0)return {};
    std::string_view bytes(reinterpret_cast<char const*>(r.data),r.size);
    uint64_t tick=0;
    for(int i=0;i<8;++i)tick|=uint64_t(r.data[i])<<(8*i);
    size_t size=r.data[8];
    if(tick>uint64_t(INT32_MAX) || 9+size>=bytes.size())return {};
    auto type=bytes.substr(9,size);
    if(!validId(type))return {};
    auto p=decode(bytes.substr(9+size),true,true,true,true);
    if(!p || entityTarget(p->target)!=actor || !supported(type,*p))return {};
    // Reject payloads containing fields our recorder does not emit.
    auto clean=snapshot(*p);
    if(clean!=*p)return {};
    return {std::make_shared<Preview const>(std::move(clean)),std::string(type),int64_t(tick)};
}
inline bool recording(PlaybackState const& s){
    return (s.flags&PLAYBACK_STATE_RECORDING) && !(s.flags&(PLAYBACK_STATE_RECORDING_PAUSED|
            PLAYBACK_STATE_REPLAY_ACTIVE|PLAYBACK_STATE_EXPORTING|PLAYBACK_STATE_CATCHING_UP)) && s.currentTick>=0;
}
inline bool visible(PlaybackState const& s){
    if(!(s.flags&PLAYBACK_STATE_REPLAY_ACTIVE) || (s.flags&(PLAYBACK_STATE_HIDE_HUD_ACTIVE|
       PLAYBACK_STATE_EXPORTING|PLAYBACK_STATE_CATCHING_UP)))return false;
    // An interactive freecam inspection is editor-only. Never overlay a
    // cinematic preview or exported frame with the editor readout.
    return (s.flags&PLAYBACK_STATE_SHOW_MOD_HUD) ||
           (s.cameraMode==PLAYBACK_CAMERA_FREECAM && !(s.flags&PLAYBACK_STATE_PREVIEWING));
}
struct Track {
    std::array<Sample,lanes> rows{};
    void clear(){for(auto& r:rows)r={};}
    size_t choose(Preview const& p)const{
        bool actor=entityTarget(p.target);
        size_t begin=actor?containers:0,end=actor?lanes:containers,index=begin;
        for(size_t i=begin;i<end;++i){
            if(rows[i].intersects(p))return i;
            if(!rows[i].value || (rows[index].value && rows[i].tick<rows[index].tick))index=i;
        }
        return index;
    }
    void assign(size_t i,Sample sample){
        if(sample.value)for(auto& row:rows)if(row.intersects(*sample.value)){
            if(row.tick>sample.tick)return;
            row={};
        }
        rows[i]=std::move(sample);
    }
    Sample lookup(Target hit,std::string_view type,int64_t now)const{
        for(auto const& s:rows)
            if(s.covers(hit) && s.tick<=now && types::key(s.type,entityTarget(hit))==types::key(type,entityTarget(hit)))
                return s;
        return {};
    }
};
struct Bridge {
    struct Lane {Bridge* self{};size_t index{};uint32_t handle{};};
    std::array<Lane,lanes> channels{};
    std::mutex lock;
    Track sent,loaded;
    Sample queued;
    int64_t previous=-1;
    bool registered=false;
    static void receive(void* user,PlaybackRecord const* r)noexcept{
        auto& c=*static_cast<Lane*>(user);
        try{
            auto sample=r?unpack(*r,c.index>=containers):Sample{};
            std::lock_guard guard(c.self->lock);
            c.self->loaded.assign(c.index,std::move(sample));
        }catch(...){}
    }
    static void reset(void* user)noexcept{
        auto& c=*static_cast<Lane*>(user);
        try{std::lock_guard guard(c.self->lock);c.self->loaded.rows[c.index]={};}catch(...){}
    }
    Sample read(Target hit,std::string_view id,int64_t now){
        std::lock_guard guard(lock);
        return loaded.lookup(hit,id,now);
    }
    void submit(PlaybackState const& s,Preview const& p,std::string_view type,std::optional<Health> hp={}){
        if(!recording(s) || p.pendingLoot || p.slots.size()>maxSlots)return;
        std::lock_guard guard(lock);
        if(queued.value && queued.tick==s.currentTick && queued.covers(p.target))return;
        auto clean=snapshot(p,hp);
        if(!supported(type,clean))return;
        queued={std::make_shared<Preview const>(std::move(clean)),std::string(type),s.currentTick};
    }
    // Client tick is the sole writer to the Playback ABI. HUD callbacks
    // only enqueue value copies. Never hold lock during synchronous catch-up.
    void bind(PlaybackApiV1 const& api){
        if(registered)return;
        for(size_t i=0;i<channels.size();++i){
            auto& c=channels[i];
            c={this,i,0};
            auto name="containerpeek.snapshot."+std::to_string(i);
            PlaybackChannelDesc desc{sizeof(PlaybackChannelDesc),PLAYBACK_CHANNEL_STATE,schema,0,
                                     name.c_str(),&c,receive,reset};
            c.handle=api.registerChannel(&desc);
            if(!c.handle){unbind(&api);return;}
        }
        registered=true;
    }
    void unbind(PlaybackApiV1 const* api){
        for(auto& c:channels){
            if(c.handle && api)api->unregisterChannel(c.handle);
            c.handle=0;
        }
        registered=false;
        std::lock_guard guard(lock);
        queued={};sent.clear();loaded.clear();previous=-1;
    }
    bool tick(PlaybackApiV1 const& api,PlaybackState const& state){
        if(!registered)return false;
        Sample sample;
        {
            std::lock_guard guard(lock);
            sample=std::exchange(queued,Sample{});
        }
        if(!recording(state) || state.currentTick<previous){
            if(previous>=0)sent.clear();
            previous=-1;return false;
        }
        previous=state.currentTick;
        if(!sample.value || sample.tick>previous || previous-sample.tick>3)return false;
        auto i=sent.choose(*sample.value);
        auto& last=sent.rows[i];
        if(last.value && last.type==sample.type && *last.value==*sample.value && previous-last.tick<20)return false;
        sample.tick=previous;
        auto bytes=pack(sample);
        if(bytes.empty() || !api.writeRecord(channels[i].handle,0,bytes.data(),uint32_t(bytes.size())))return false;
        sent.assign(i,std::move(sample));
        return true;
    }
};
}

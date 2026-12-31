#include <utility>
#include "../src/PlaybackTrack.h"
#include <cassert>
#include <iostream>
#include <map>
using namespace peek;
using namespace peek::movie;
namespace {
std::map<uint32_t,PlaybackChannelDesc> handlers;
std::map<uint32_t,std::string> baseline;
int64_t tick;
uint32_t created;
bool fail;
PlaybackState state{sizeof(PlaybackState),1,PLAYBACK_STATE_RECORDING};
void deliver(PlaybackChannelDesc const& d,std::string const& payload,uint32_t flags=0){
    PlaybackRecord r{sizeof(PlaybackRecord),flags,tick,0,schema,uint32_t(payload.size()),
        reinterpret_cast<uint8_t const*>(payload.data())};
    d.onRecord(d.userData,&r);
}
uint32_t add(PlaybackChannelDesc const* d){
    assert(d && d->kind==PLAYBACK_CHANNEL_STATE && d->version==schema);
    auto id=++created;
    if(fail && id==3)return 0;
    handlers[id]=*d;
    if(baseline.contains(id))deliver(*d,baseline[id],PLAYBACK_RECORD_BASELINE|PLAYBACK_RECORD_CATCH_UP);
    return id;
}
void removeLane(uint32_t id){assert(handlers.erase(id)==1);}
bool send(uint32_t id,int64_t actor,void const* data,uint32_t n){
    assert(!actor && n<=PLAYBACK_MOD_DATA_MAX_RECORD_SIZE && handlers.contains(id));
    if(fail)return false;
    baseline[id].assign(static_cast<char const*>(data),n);
    return true;
}
PlaybackApiV1 api{sizeof(PlaybackApiV1),1,nullptr,add,removeLane,send};
}
int main(){
    static_assert(sizeof(PlaybackState)==72);
    Bridge bridge;
    fail=true;bridge.bind(api);assert(!bridge.registered && handlers.empty());
    fail=false;created=0;bridge.bind(api);
    assert(bridge.registered && handlers.size()==lanes);
    auto record=[&](int at,Preview const& v,std::string_view id){
        tick=state.currentTick=at;bridge.submit(state,v,id);
        return bridge.tick(api,state);
    };
    Target a{0,1,64,0},b{0,2,64,0},c{0,5,64,0};
    Preview large{a,false,std::vector<Slot>(54),b};
    large.slots[53]={"minecraft:diamond",42};large.slots[53].title="DO_NOT_SAVE";
    large.slots[2].deferred=true;
    assert(record(1,large,"minecraft:chest"));
    assert(!record(2,large,"minecraft:chest"));
    auto first=baseline;
    auto [h,bytes]=*first.begin();
    assert(bytes.find("DO_NOT_SAVE")==std::string::npos);
    auto desc=handlers.at(h);
    deliver(desc,bytes);
    assert(!bridge.read(a,"chest",0).value && !bridge.read({1,1,64,0},"chest",2).value);
    auto result=bridge.read(b,"chest",1);
    assert(result.value && result.value->slots[53].count==42 && result.value->slots[53].title.empty());
    assert(!bridge.read(a,"barrel",2).value);
    Preview small{c,false,std::vector<Slot>(27)};
    assert(!record(3,small,"ender_chest"));
    assert(record(4,small,"barrel"));
    small.pendingLoot=true;assert(!record(5,small,"barrel"));small.pendingLoot=false;
    large.slots[53].count=17;
    fail=true;assert(!record(6,large,"chest"));fail=false;
    assert(record(7,large,"chest"));assert(baseline.size()==2);
    deliver(desc,baseline[h]);assert(bridge.read(a,"chest",7).value->slots[53].count==17);
    for(auto const& [id,d]:handlers)d.onReset(d.userData);
    assert(!bridge.read(a,"chest",7).value);
    deliver(desc,bytes,PLAYBACK_RECORD_BASELINE);
    assert(bridge.read(b,"chest",2).value->slots[53].count==42);
    for(size_t n=0;n<bytes.size();++n){
        deliver(desc,bytes.substr(0,n));assert(!bridge.read(a,"chest",7).value);
    }
    Preview mob{forEntity(0,37)};mob.health=Health{13,20};
    assert(record(8,mob,"minecraft:cow"));
    assert(!record(9,mob,"minecraft:player"));
    state.flags|=PLAYBACK_STATE_RECORDING_PAUSED;assert(!record(10,small,"barrel"));
    state.flags=PLAYBACK_STATE_RECORDING;
    int index=11;
    for(auto [key,n]:{std::pair{"hopper",5},{"furnace",3},{"dropper",9},{"shulker_box",27},{"chest",27},
                      {"dispenser",9},{"brewing_stand",5},{"crafter",9}}){
        Preview p{{1,n,64,10},false,std::vector<Slot>(n)};
        p.slots.back()={"minecraft:apple",3};
        if(n==3)p.furnace=Furnace{1,2};
        assert(record(index++,p,key));
    }
    bridge.unbind(&api);created=0;tick=100;
    bridge.bind(api);
    auto animal=bridge.read(mob.target,"cow",100);
    assert(animal.value && animal.value->health->current==13);
    state.flags=PLAYBACK_STATE_REPLAY_ACTIVE|PLAYBACK_STATE_REPLAY_PAUSED;
    state.cameraMode=PLAYBACK_CAMERA_FREECAM;
    assert(visible(state) && !record(20,large,"chest"));
    state.flags|=PLAYBACK_STATE_PREVIEWING;assert(!visible(state));
    state.flags|=PLAYBACK_STATE_SHOW_MOD_HUD;assert(visible(state));
    for(unsigned flag:{PLAYBACK_STATE_EXPORTING,PLAYBACK_STATE_HIDE_HUD_ACTIVE,PLAYBACK_STATE_CATCHING_UP}){
        state.flags|=flag;assert(!visible(state));state.flags&=~flag;
    }
    bridge.unbind(&api);assert(handlers.empty());
    std::cout<<"Playback ABI v1: double chest, 8 other grids, privacy, mob, seek, late join, malformed data, pause and export passed\n";
}

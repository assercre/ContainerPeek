#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <string>
#include <optional>


namespace peek::village {
enum class State : uint8_t { Resident, NeedsWeakness, NeedsApple, Curing, Vacant, Linked, LastKnown, Unloaded, Unavailable,
    DrownWait, Drowning, HuskWait, ToZombie, Freezing, PiglinTurning, HoglinTurning };
inline constexpr uint8_t unknown=255;
inline constexpr std::string_view jobs[]{
    "无业","农民","渔夫","牧羊人","制箭师","图书管理员","制图师","牧师",
    "盔甲匠","武器匠","工具匠","屠夫","皮匠","石匠","傻子"
};
inline constexpr uint8_t profession(int variant,bool modern=true){
    return modern && variant>=0 && variant<int(std::size(jobs))?uint8_t(variant):unknown;
}
inline constexpr uint16_t secondsLeft(int ticks){
    return ticks>0 && ticks<=1200000?uint16_t((ticks+19)/20):0;
}
inline constexpr bool villager(std::string_view id){return id=="villager_v2" || id=="villager";}
inline constexpr bool zombie(std::string_view id){return id=="zombie_villager_v2" || id=="zombie_villager";}
inline constexpr bool bed(std::string_view id){return id=="bed" || id.ends_with("_bed");}
// Names here are normalized Bedrock block identifiers, including legacy aliases.
inline constexpr bool onlySite(std::string_view id){
    return id=="cartography_table" || id=="grindstone" || id=="fletching_table" ||
           id=="loom" || id=="smithing_table" || id=="stonecutter_block" || id=="stonecutter";
}
inline constexpr bool work(std::string_view id){
    if(id.starts_with("lit_"))id.remove_prefix(4);
    return onlySite(id) || id=="barrel" || id=="composter" || id=="cauldron" ||
           id.ends_with("_cauldron") || id=="brewing_stand" || id=="smoker" ||
           id=="blast_furnace" || id=="lectern";
}
inline constexpr bool adjacentBed(int x,int y,int z){
    return y==0 && ((x==0 && (z==1 || z==-1)) || (z==0 && (x==1 || x==-1)));
}
// A timed change occupies the same three-line actor panel as curing.
inline constexpr bool canConvert(std::string_view id){
    return id=="zombie" || id=="husk" || id=="skeleton" ||
           id=="piglin" || id=="piglin_brute" || id=="hoglin";
}
inline constexpr bool sourceMatches(State s,std::string_view id){
    switch(s){
    case State::DrownWait:case State::Drowning:return id=="zombie";
    case State::HuskWait:case State::ToZombie:return id=="husk";
    case State::Freezing:return id=="skeleton";
    case State::PiglinTurning:return id=="piglin" || id=="piglin_brute";
    case State::HoglinTurning:return id=="hoglin";
    default:return false;
    }
}
inline constexpr bool soaking(State s){return s==State::DrownWait || s==State::HuskWait;}
inline constexpr bool waterPhase(State s){return soaking(s) || s==State::Drowning || s==State::ToZombie;}
inline constexpr int duration(State s){return soaking(s)?30:s==State::Freezing?20:15;}
inline constexpr State phase(std::string_view id,bool wait){
    if(id=="zombie")return wait?State::DrownWait:State::Drowning;
    if(id=="husk")return wait?State::HuskWait:State::ToZombie;
    if(id=="skeleton")return State::Freezing;
    if(id=="hoglin")return State::HoglinTurning;
    return State::PiglinTurning;
}
struct Info {
    State state{};
    uint8_t job=unknown;
    uint16_t seconds{};
    int32_t x{},y{},z{};
    uint32_t rank{},claimed{},population{};
    uint64_t runtime{}; // Session-only handle for smooth rendering. Never a persistent actor ID.
    bool estimated=false; // Local display only. Do not serialize an inferred countdown.
    bool operator==(Info const&)const=default;
    bool site()const{return state>=State::Vacant && state<=State::Unavailable;}
    bool transforming()const{return state>=State::DrownWait && state<=State::HoglinTurning;}
    bool patient()const{return state>=State::NeedsWeakness && state<=State::Curing;}
    bool located()const{return state==State::Resident || state==State::Linked || state==State::LastKnown;}
    bool valid(bool entity)const{
        if(estimated)return false;
        if(transforming())return entity && job==unknown && seconds<=duration(state)
            && !x && !y && !z && !rank && !claimed && !population && !runtime;
        if(state>State::Unavailable || entity==site() || (job!=unknown && job>=std::size(jobs)))return false;
        if(seconds>60000 || (seconds && state!=State::Curing))return false;
        if((state==State::Linked)!=bool(runtime) || (state==State::LastKnown && job!=unknown))return false;
        if(!located() && (x || y || z))return false;
        if(x< -30000000 || x>30000000 || z< -30000000 || z>30000000 || y< -32768 || y>32767)return false;
        if(population>1000000 || claimed>1000000 || rank>claimed)return false;
        if(!site())return !patient() || (!rank && !claimed && !population);
        if(state==State::Vacant || state==State::Unavailable)return job==unknown && !runtime && !rank && !claimed && !population;
        return claimed>0 && (state==State::Linked || job==unknown);
    }
    int rows()const{
        if(waterPhase(state) || state==State::PiglinTurning)return 2;
        if(patient() || transforming())return 3;
        if(state==State::Resident)return population || rank?3:2;
        if(state==State::Vacant || state==State::Unavailable)return 1;
        return located()?3:2;
    }
};

// A one-shot timer keeps its original length in mTime. The timestamp is
// absolute and may already have rolled forward while mHasExecuted is true.
inline std::optional<Info> timedPhase(std::string_view id,uint64_t now,uint64_t expiry,
                                      int total,bool executed,bool loop){
    State s=phase(id,true);
    if(!sourceMatches(s,id) || total!=duration(s)*20 || loop)return {};
    if(executed || expiry<=now){
        if(!soaking(s))return {};
        return Info{phase(id,false),unknown,15};
    }
    if(expiry-now>unsigned(total))return {};
    return Info{s,unknown,secondsLeft(int(expiry-now))};
}
// Use one entry per villager regardless of how many sites they hold.
// The current POI roster matches the server list, not historic join times.
template<class List,class Match>
inline auto findResident(List const& list,Info& v,Match match){
    uint32_t number=0;
    for(auto it=list.begin();it!=list.end();++it){
        ++number;
        if(match(*it)){
            v.rank=number;
            v.claimed=uint32_t(list.size());
            return it;
        }
    }
    return list.end();
}
} // namespace peek::village

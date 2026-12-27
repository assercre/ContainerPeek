#pragma once
#include "Preview.h"
#include "EquipmentLabels.h"

namespace peek::livestock {
// Only bridge the owning-world handoff for the current animal. Never show
// a stale animal's data, and never wait indefinitely on an unmodified server.
struct Arrival {
    std::optional<Target> pending,shown;
    bool firstSample(std::optional<Target> t,bool partial,Clock::time_point now,bool remote){
        if(!t){pending.reset();shown.reset();return false;}
        if(shown==t){pending.reset();return false;}
        if(partial && wait(t,now,remote))return true;
        pending.reset();shown=t;return false;
    }
    Clock::time_point since{};
    bool wait(std::optional<Target> t,Clock::time_point now,bool remote){
        if(!t){pending.reset();return false;}
        if(t!=pending || now<since){pending=t;since=now;}
        return now-since<std::chrono::milliseconds(remote?145:90);
    }
};
enum class Stage { Young, Wild, Blocked, Waiting, Busy, Ready, Observed };
struct Status { Stage stage;std::string text; };
// A server may always include age, even if local progress is hidden. Filter
// those fields only. Equipment, rule facts and verified links are independent.
inline Preview withoutProgress(Preview const& p){
    Preview out=p;
    if(out.info && out.info->animal())out.info.reset();
    if(out.resident && out.resident->transforming())out.resident.reset();
    out.localAge.reset();
    if(out.machine.readout.kind==Meter::Breed)out.machine={};
    return out;
}
// Use exactly one status row, including for mounts. Eligibility comes
// from the owning world. Never infer a zero cooldown from missing data.
inline Status status(BlockInfo age,MachineInfo const& m,std::string_view id,
                     std::optional<extra::gear::State> const& actor){
    if(age.level)return {Stage::Young,ageLabel(age)};
    id=types::base(id);
    if(actor){
        auto const& f=actor->facts;
        if(f.remaining>0)return {Stage::Busy,"复制冷却 "+machines::ticks(f.remaining*20)};
        if(!f.primary.empty())return {Stage::Observed,std::string(f.primary)};
        if(f.laying)return {Stage::Busy,"正在产卵"};
        if(f.egg)return {Stage::Busy,id=="turtle"?"怀卵中 · 等待上岸":"怀卵中 · 等待产卵"};
    }
    auto const& r=m.readout;
    if(r.kind==Meter::Breed){
        if(r.values[0]>0)return {Stage::Busy,"求偶剩余 "+machines::ticks(r.values[0])};
        if(r.values[1]>0)return {Stage::Busy,"不可繁殖 · 冷却 "+machines::ticks(r.values[1])};
        if(!r.values[0] && !r.values[1])return {Stage::Ready,"可繁殖"};
    }
    auto diet=actor && actor->diet?actor->diet:extra::breeding::lookup(id);
    if(actor && diet){
        if(diet->tame && !actor->tame)return {Stage::Wild,"未驯服"};
        if(diet->full && !actor->full)return {Stage::Blocked,"不可繁殖"};
    }
    if(id=="ocelot")return actor && !actor->facts.trusting?Status{Stage::Wild,"先喂生鱼获得信任"}:Status{Stage::Waiting,"需两只信任你的豹猫"};
    if(id=="turtle")return {Stage::Waiting,"给两只海龟喂海草"};
    if(id=="frog")return {Stage::Waiting,"给两只青蛙喂黏液球"};
    if(id=="mule" || id=="polar_bear" || id=="dolphin" || id=="happy_ghast")
        return {Stage::Blocked,"不可繁殖"};
    if(auto slot=types::lookup(types::key(id,true));slot<types::count && types::all[slot].observationOnly)
        return {Stage::Observed,"状态未同步"};
    return {Stage::Waiting,"繁殖状态未同步"};
}
} // namespace peek::livestock

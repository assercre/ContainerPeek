#pragma once
#include "BlockInfo.h"
#include "ExtraData.h"
#include "PreviewTypes.h"
#include "MachineInfo.h"
#include "LiveReadout.h"
#include "Preferences.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace peek {
using Clock = std::chrono::steady_clock;
struct Target {
    int32_t dim{}, x{}, y{}, z{};
    bool operator==(Target const&) const = default;
};
// Reserve a Y outside every buildable dimension for the two words of a
// runtime ID. Never convert an entity target to a BlockPos.
inline bool entityTarget(Target t) { return t.y==INT32_MIN; }
inline Target forEntity(int dim,uint64_t id) {
    return {dim,std::bit_cast<int32_t>(uint32_t(id)),INT32_MIN,std::bit_cast<int32_t>(uint32_t(id>>32))};
}
inline uint64_t runtimeId(Target t) { return uint32_t(t.x)|(uint64_t(uint32_t(t.z))<<32); }
inline bool isBundle(std::string_view id) {
    auto name=id.substr(id.find(':')+1);
    return name=="bundle" || name.ends_with("_bundle");
}
inline unsigned nestedLimit(std::string_view id) {
    if (isBundle(id)) return 64;
    if (id.ends_with("shulker_box") || id.ends_with(":chest") || id.ends_with("_chest") ||
        id.ends_with(":barrel")) return 27;
    if (id.ends_with(":chiseled_bookshelf")) return 6;
    if (id.ends_with("_shelf")) return 3;
    if (id.ends_with(":hopper")) return 5;
    if (id.ends_with(":dispenser") || id.ends_with(":dropper") || id.ends_with(":crafter")) return 9;
    if (id.ends_with(":decorated_pot") || id.ends_with(":jukebox") || id.ends_with(":lectern")) return 1;
    return 0;
}
struct Slot;
struct StoredItem {
    uint8_t index{};
    std::string id;
    uint8_t count{};
    int16_t aux{};
    bool foil{};
    std::vector<Slot> nestedDetail; // Optional full detail from the local world only.
    bool operator==(StoredItem const&) const;
};
struct Enchantment {
    int16_t id{}, level{};
    bool operator==(Enchantment const&) const = default;
};
struct Slot {
    std::string id;
    uint8_t count{};
    int16_t aux{};
    bool foil{};
    uint16_t damage{}, maximum{};
    int32_t repair{};
    bool unbreakable{};
    std::string title,lore;
    std::vector<Enchantment> enchants;
    std::vector<StoredItem> contents;
    uint16_t maxStack{}; // Client-local, classic payloads do not carry it.
    int8_t outerUsage=-1; // Quick local shulker count without nested stack decoding.
    bool deferred=false; // Only local world reads can defer the nested item list.
    bool detailed() const {
        return maximum || repair || unbreakable || !title.empty() || !lore.empty()
            || !enchants.empty() || !contents.empty();
    }
    bool operator==(Slot const&) const = default;
};
inline bool StoredItem::operator==(StoredItem const&)const=default;
struct Furnace {
    uint8_t fire{}, cook{};
    bool operator==(Furnace const&) const = default;
};
constexpr int flameHeight=14, arrowWidth=22;
inline Furnace furnaceState(int lit,int duration,int progress,int interval) {
    auto remaining=duration>0 ? std::clamp(lit,0,duration) : 0;
    auto cooked=interval>0 ? std::clamp(progress,0,interval) : 0;
    return {uint8_t(remaining ? (int64_t(remaining)*flameHeight+duration-1)/duration : 0),
            uint8_t(cooked ? int64_t(cooked)*arrowWidth/interval : 0)};
}
inline unsigned pairDirection(Target a, Target b) {
    if (entityTarget(a) || a.dim!=b.dim || a.y!=b.y) return 0;
    auto dx=int64_t(b.x)-a.x, dz=int64_t(b.z)-a.z;
    if (dz==0 && (dx==1 || dx==-1)) return dx==1?1:2;
    if (dx==0 && (dz==1 || dz==-1)) return dz==1?3:4;
    return 0;
}
inline std::optional<Target> neighbor(Target a,unsigned dir) {
    int64_t x=int64_t(a.x)+(dir==1)-(dir==2), z=int64_t(a.z)+(dir==3)-(dir==4);
    if (dir<1 || dir>4 || x<INT32_MIN || x>INT32_MAX || z<INT32_MIN || z>INT32_MAX) return {};
    return Target{a.dim,int32_t(x),a.y,int32_t(z)};
}
struct VillagerSites {
    std::optional<Target> job,bed;
    bool operator==(VillagerSites const&)const=default;
    bool valid(int dim)const{
        for(auto const& t:{job,bed})
            if(t && (t->dim!=dim || t->x< -30000000 || t->x>30000000 ||
                t->z< -30000000 || t->z>30000000 || t->y< -32768 || t->y>32767))return false;
        return !job || job!=bed;
    }
};
struct Health {
    int current{},maximum{};
    bool operator==(Health const&)const=default;
    bool valid()const{return maximum>0 && maximum<=1000000 && current>=0 && current<=maximum;}
    float fraction()const{return valid()?float(current)/maximum:0.f;}
};
// Optional owner-tick measurements. A session spans consecutive samples of
// one target only. Zero durations mean that no complete interval was seen.
struct PulseStamp {
    uint32_t session{},edges{};
    uint16_t high{},period{},interval{};
    bool operator==(PulseStamp const&)const=default;
};
struct Preview {
    Target target;
    bool pendingLoot{};
    std::vector<Slot> slots;
    std::optional<Target> mate;
    std::optional<Furnace> furnace;
    std::optional<BlockInfo> info;
    std::optional<BlockInfo> localAge; // Carried animals. Never sent to legacy clients.
    MachineInfo machine{};
    std::optional<village::Info> resident;
    VillagerSites sites;
    std::optional<Health> health;
    ExtraData extra;
    std::optional<PulseStamp> pulses;
    bool operator==(Preview const&) const = default;
};
namespace livestock {
inline bool nautilus(std::string_view id){
    id=types::base(id);return id=="zombie_nautilus" || id=="nautilus";
}
inline bool camel(std::string_view id){
    id=types::base(id);return id=="camel" || id=="camel_husk";
}
inline bool packMount(std::string_view id){
    id=types::base(id);
    return id=="llama" || id=="trader_llama" || id=="donkey" || id=="mule";
}
inline bool saddleMount(std::string_view id){
    id=types::base(id);
    return id=="donkey" || id=="mule";
}
inline bool saddle(Slot const& s){return s.count && types::base(s.id)=="saddle";}
// Discard hidden cargo without copying any of its item data, even with a
// pre-update host. Preserve the independent saddle and the animal's state.
inline Preview withoutCargo(Preview const& src,std::string_view type,std::optional<BlockInfo> seenAge){
    Preview out{src.target};
    if(!src.slots.empty() && (camel(type) || (saddleMount(type) && saddle(src.slots[0]))))
        out.slots.push_back(src.slots[0]);
    auto age=src.localAge?src.localAge:seenAge;
    if(out.slots.empty())out.info=age;else out.localAge=age;
    out.health=src.health;out.machine=src.machine;out.extra=src.extra;
    return out;
}
}
constexpr size_t maxSlots = 54, maxName = 128;
struct DetailRead {
    static constexpr int counts=-3, all=-2, outer=-1;
    int slot=all;
    bool wants(int i)const{return slot==all || i==slot;}
    bool missing(Preview const& p)const{
        if(slot==all)return std::any_of(p.slots.begin(),p.slots.end(),[](auto const& s){return s.deferred;});
        return slot>=0 && size_t(slot)<p.slots.size() && p.slots[slot].deferred;
    }
    // Freeze only the original container. Keep its outer contents and metadata.
    static bool completePin(Preview& full,Preview const& original){
        if(full.target!=original.target || full.mate!=original.mate || full.pendingLoot ||
           full.slots.size()!=original.slots.size())return false;
        for(size_t i=0;i<full.slots.size();++i){
            auto const& prior=original.slots[i];
            auto& field=full.slots[i];
            if(field.deferred)return false;
            if(!prior.deferred){
                if(field!=prior)return false;
            }else{
                if(prior.outerUsage>=0 && size_t(prior.outerUsage)!=field.contents.size())return false;
                auto inner=std::move(field.contents);
                field.contents.clear();field.deferred=true;field.outerUsage=prior.outerUsage;
                bool matchesPrior=field==prior;
                field.deferred=false;field.outerUsage=-1;field.contents=std::move(inner);
                if(!matchesPrior)return false;
            }
        }
        full.resident=original.resident;full.machine=original.machine;full.extra=original.extra;
        full.info=original.info;full.localAge=original.localAge;full.furnace=original.furnace;
        return true;
    }
};
constexpr size_t maxWire = 300*1024;
inline bool validId(std::string_view id) {
    if (id.empty() || id.size() > maxName || id.front()==':' || id.back()==':') return false;
    int separators = 0;
    for (char c : id) {
        if (c==':' && ++separators==1) continue;
        if ((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9')
            || c=='_' || c=='.' || c=='-' || c=='/') continue;
        return false;
    }
    return true;
}
// Little-endian, only a visible slot description. Never transmit an item's NBT.
inline std::string encode(Preview const& p,bool enhanced=true,bool extended=true,bool negotiated=false,bool villageCap=false,bool links=false,bool vitals=false) {
    bool actor=entityTarget(p.target);
    bool withHealth=vitals && links && villageCap && negotiated && enhanced && extended && p.health.has_value();
    if(withHealth && (!actor || !p.health->valid() || p.pendingLoot))return {};
    bool extraVillage=villageCap && negotiated && enhanced && extended && p.resident.has_value();
    if(extraVillage && (!p.resident->valid(actor) || p.mate || p.pendingLoot ||
       (actor && (!p.slots.empty() || p.info || p.localAge || p.machine.readout.kind!=Meter::Idle))))return {};
    auto age=negotiated?(p.slots.empty()?p.info:p.localAge):std::nullopt;
    if(age && !age->animal())age.reset();
    auto const& meter=p.machine.readout;
    bool data=negotiated && !p.machine.summary.empty() && meter.kind!=Meter::Idle;
    if((age || data) && (!extended || !enhanced || p.pendingLoot || p.mate || (p.info && !age)))return {};
    if(age && (!actor || !live::ageValid(*age) || (p.info && !p.slots.empty())))return {};
    if(data && (!live::valid(meter,actor,p.slots.size()) || (actor && (meter.kind==Meter::Cart?bool(age):(!age || age->level)))))return {};
    if (p.info && !age && (!enhanced || !extended || p.pendingLoot || p.mate || p.furnace || entityTarget(p.target) || !p.info->valid(p.slots.size()))) return {};
    if ((!p.info && p.slots.empty() && !data && !extraVillage && !withHealth) || p.slots.size()>maxSlots || (entityTarget(p.target) && (p.furnace || !runtimeId(p.target)))) return {};
    unsigned dir=p.mate?pairDirection(p.target,*p.mate):0;
    if (p.mate && (p.slots.size()!=54 || !dir)) return {};
    if (p.furnace && (p.pendingLoot || p.slots.size()!=3 ||
        p.furnace->fire>flameHeight || p.furnace->cook>arrowWidth)) return {};
    std::string b;
    auto put = [&](uint32_t v, int bytes) {
        for (int i=0; i<bytes; ++i) b.push_back(static_cast<char>((v>>(8*i))&255u));
    };
    for (auto v : {p.target.dim,p.target.x,p.target.y,p.target.z}) put(v,4);
    put(unsigned(p.pendingLoot) | (age?128u:p.info?32u:0u) | (data?64u:0u) | (enhanced ? ((dir<<1) | (p.furnace?16u:0u)) : 0u),1);
    // v7 uses the high size bit only on the negotiated village channel.
    put(static_cast<uint32_t>(p.slots.size())|(extraVillage?128u:0u)|(withHealth?64u:0u),1);
    if(withHealth){put(p.health->current,4);put(p.health->maximum,4);}
    if(extraVillage){
        auto const& r=*p.resident;
        unsigned mask=links?((p.sites.job?64u:0u)|(p.sites.bed?128u:0u)):0u;
        if(mask && (!actor || r.state!=village::State::Resident || !p.sites.valid(p.target.dim)))return {};
        put(unsigned(r.state)|mask,1);put(r.job,1);put(r.seconds,2);
        put(r.x,4);put(r.y,4);put(r.z,4);
        put(r.rank,4);put(r.claimed,4);put(r.population,4);
        put(uint32_t(r.runtime),4);put(uint32_t(r.runtime>>32),4);
        if(mask)for(auto const& site:{p.sites.job,p.sites.bed}){
            if(!site)continue;
            put(site->x,4);put(site->y,4);put(site->z,4);
        }
    }
    if(age){put(age->level,1);put(age->a,1);put(age->color,3);}
    if(data){
        put(unsigned(meter.kind),1);
        for(auto value:meter.values)put(uint32_t(value),4);
        put(unsigned(meter.species.size()),1);b+=meter.species;
    }
    if(p.info && !age) {
        auto s=*p.info;
        put(unsigned(s.kind),1);put(s.level,1);put(s.a,1);put(s.b,1);put(s.color,3);
    }
    if (enhanced && p.furnace) {
        put(p.furnace->fire,1);
        put(p.furnace->cook,1);
    }
    for (auto const& s : p.slots) {
        put(s.count,1);
        if (!s.count) continue;
        if (!validId(s.id) || p.pendingLoot || s.deferred) return {};
        put(static_cast<uint16_t>(s.aux),2);
        bool extra=enhanced && s.detailed();
        put(unsigned(s.foil)|(extra?2:0),1);
        put(static_cast<uint32_t>(s.id.size()),1);
        b+=s.id;
        if (!extra) continue;
        if (s.damage>s.maximum || s.maximum>32767 || s.repair<0 || s.title.size()>256 ||
            s.lore.size()>1024 || s.enchants.size()>32 || s.contents.size()>nestedLimit(s.id)) return {};
        put(s.damage,2); put(s.maximum,2); put(s.repair,4); put(s.unbreakable,1);
        for (auto line:{&s.title,&s.lore}) { put(uint32_t(line->size()),2); b+=*line; }
        put(uint32_t(s.enchants.size()),1);
        for(auto const& e:s.enchants) { put(uint16_t(e.id),2); put(uint16_t(e.level),2); }
        if(!extended && !s.id.ends_with("shulker_box")) { put(0,1);continue; }
        put(uint32_t(s.contents.size()),1);
        uint64_t occupied=0;
        for(auto const& it:s.contents) {
            if (it.index>=nestedLimit(s.id) || (occupied&(1ull<<it.index)) || !it.count || !validId(it.id)) return {};
            occupied|=1ull<<it.index;
            put(it.index,1); put(it.count,1); put(uint16_t(it.aux),2); put(it.foil,1);
            put(uint32_t(it.id.size()),1); b+=it.id;
        }
    }
    if (b.size()>maxWire) return {};
    return b;
}
inline std::optional<Preview> decode(std::string_view b,bool negotiated=false,bool villageCap=false,bool links=false,bool vitals=false) {
    if (b.size()<18 || b.size()>maxWire) return {};
    auto get = [&](int bytes) {
        uint32_t n=0;
        for (int i=0;i<bytes;++i) n|=uint32_t(static_cast<unsigned char>(b[i]))<<(8*i);
        b.remove_prefix(bytes);
        return n;
    };
    Preview p{};
    for (auto v : {&p.target.dim,&p.target.x,&p.target.y,&p.target.z}) *v=std::bit_cast<int32_t>(get(4));
    auto flags=get(1), size=get(1), dir=(flags>>1)&7u;
    bool age=(flags&128)!=0, data=(flags&64)!=0, actor=entityTarget(p.target);
    flags&=63;
    if(size&64u){
        if(!vitals || !links || !villageCap || !negotiated || !actor || flags || b.size()<8)return {};
        Health hp{std::bit_cast<int32_t>(get(4)),std::bit_cast<int32_t>(get(4))};
        if(!hp.valid())return {};
        p.health=hp;size&=~64u;
    }
    if(size&128u){
        if(!villageCap || !negotiated || b.size()<36 || dir || (flags&1) || (actor && (age || data || flags || size!=128)))return {};
        size&=127u;
        village::Info r;
        unsigned state=get(1),mask=state&192u;
        r.state=village::State(state&63u);r.job=uint8_t(get(1));r.seconds=uint16_t(get(2));
        r.x=std::bit_cast<int32_t>(get(4));r.y=std::bit_cast<int32_t>(get(4));r.z=std::bit_cast<int32_t>(get(4));
        r.rank=get(4);r.claimed=get(4);r.population=get(4);
        r.runtime=get(4);r.runtime|=uint64_t(get(4))<<32;
        if(!r.valid(actor))return {};
        if(mask){
            if(!links || !actor || r.state!=village::State::Resident ||
               b.size()!=12u*std::popcount(mask))return {};
            auto point=[&](){return Target{p.target.dim,std::bit_cast<int32_t>(get(4)),
                  std::bit_cast<int32_t>(get(4)),std::bit_cast<int32_t>(get(4))};};
            if(mask&64u)p.sites.job=point();
            if(mask&128u)p.sites.bed=point();
            if(!p.sites.valid(p.target.dim))return {};
        }
        p.resident=r;
    }
    if((age || data) && (!negotiated || (flags!=0 && flags!=16)))return {};
    if ((flags>31 && flags!=32) || (!size && flags!=32 && !data && !age && !p.resident && !p.health) || size>maxSlots || (actor && (flags>1 || !runtimeId(p.target)))) return {};
    if(age){
        if(!actor || b.size()<5)return {};
        BlockInfo a{InfoKind::Animal,uint8_t(get(1)),uint8_t(get(1)),0,get(3)};
        if(!live::ageValid(a) || (data && a.level))return {};
        if(size)p.localAge=a;else p.info=a;
    }
    if(data){
        if(b.size()<18)return {};
        Readout read;
        read.kind=Meter(get(1));
        for(auto& v:read.values)v=std::bit_cast<int32_t>(get(4));
        auto n=get(1);
        if(n>64 || b.size()<n)return {};
        read.species=b.substr(0,n);b.remove_prefix(n);
        if(!live::valid(read,actor,size) || (actor && ((read.kind==Meter::Cart)==age)))return {};
        p.machine=live::format(read);
        if(p.machine.summary.empty() || p.machine.readout!=read)return {};
    }
    if(flags==32) {
        if(b.size()<7) return {};
        p.info=BlockInfo{InfoKind(get(1)),uint8_t(get(1)),uint8_t(get(1)),uint8_t(get(1)),get(3)};
        if(!p.info->valid(size)) return {};
    }
    p.pendingLoot=(flags&1)!=0;
    if (dir) {
        if (size!=54) return {};
        p.mate=neighbor(p.target,dir);
        if (!p.mate) return {};
    }
    if (flags&16) {
        if (size!=3 || p.pendingLoot || b.size()<2) return {};
        auto fire=get(1), cook=get(1);
        if (fire>flameHeight || cook>arrowWidth) return {};
        p.furnace=Furnace{uint8_t(fire),uint8_t(cook)};
    }
    p.slots.resize(size);
    for (auto& s : p.slots) {
        if (b.empty()) return {};
        s.count=static_cast<uint8_t>(get(1));
        if (!s.count) continue;
        if (b.size()<4 || p.pendingLoot) return {};
        s.aux=std::bit_cast<int16_t>(static_cast<uint16_t>(get(2)));
        auto foil=get(1), len=get(1);
        if (foil>3 || len>b.size() || !validId(b.substr(0,len))) return {};
        s.foil=(foil&1)!=0;
        s.id=b.substr(0,len);
        b.remove_prefix(len);
        if (!(foil&2)) continue;
        if (b.size()<9) return {};
        s.damage=uint16_t(get(2)); s.maximum=uint16_t(get(2));
        auto repair=get(4),ub=get(1);
        if (s.maximum>32767 || s.damage>s.maximum || repair>INT32_MAX || ub>1) return {};
        s.repair=int32_t(repair); s.unbreakable=ub!=0;
        for (auto line:{&s.title,&s.lore}) {
            if (b.size()<2) return {};
            auto bytes=get(2);
            if (bytes>b.size() || bytes>(line==&s.title?256:1024)) return {};
            *line=b.substr(0,bytes);
            b.remove_prefix(bytes);
        }
        if (b.empty()) return {};
        auto ne=get(1);
        if (ne>32 || b.size()<4*ne+1) return {};
        for(unsigned i=0;i<ne;++i) {
            auto id=get(2), lvl=get(2);
            if (id>32767 || lvl>32767) return {};
            s.enchants.push_back({int16_t(id),int16_t(lvl)});
        }
        auto nc=get(1);
        if (nc>nestedLimit(s.id)) return {};
        uint64_t occupied=0;
        for(unsigned i=0;i<nc;++i) {
            if (b.size()<6) return {};
            auto index=get(1), count=get(1), aux=get(2), glow=get(1), bytes=get(1);
            if (index>=nestedLimit(s.id) || (occupied&(1ull<<index)) || !count || glow>1 || bytes>b.size() ||
                !validId(b.substr(0,bytes))) return {};
            occupied|=1ull<<index;
            s.contents.push_back({uint8_t(index),std::string(b.substr(0,bytes)),uint8_t(count),
                                  std::bit_cast<int16_t>(uint16_t(aux)),glow!=0});
            b.remove_prefix(bytes);
        }
    }
    if (!b.empty()) return {};
    return p;
}

// ScriptMessage fields are text. Keep binary slot data out of UTF-8 strings.
inline std::string toText(std::string_view data) {
    if (data.size()>maxWire) return {};
    constexpr char digits[]="0123456789abcdef";
    std::string result;
    result.reserve(data.size()*2);
    for (unsigned char byte:data) {
        result.push_back(digits[byte>>4]);
        result.push_back(digits[byte&15]);
    }
    return result;
}
inline std::optional<Preview> fromText(std::string_view text,bool negotiated=false,bool villageCap=false,bool links=false,bool vitals=false) {
    if (text.size()<36 || text.size()>2*maxWire || text.size()%2) return {};
    auto digit=[](char c) -> int {
        if (c>='0' && c<='9') return c-'0';
        if (c>='a' && c<='f') return c-'a'+10;
        return -1;
    };
    std::string data;
    data.reserve(text.size()/2);
    for (size_t i=0;i<text.size();i+=2) {
        int hi=digit(text[i]),lo=digit(text[i+1]);
        if (hi<0 || lo<0) return {};
        data.push_back(static_cast<char>((hi<<4)|lo));
    }
    return decode(data,negotiated,villageCap,links,vitals);
}

inline constexpr int maxViewDistance=64;
struct Layout : Preferences {
    bool operator==(Layout const&)const=default;
    void useCameraPlacement(){
        x=cameraX;y=cameraY;scale=cameraScale;
        pivotX=pivotY=.5f;dx=dy=0;
    }
    bool enabled=true;
    float x=.5f, y=.5f, pivotX=.5f, pivotY=1.f, dx=0, dy=-10, scale=.72f, opacity=.95f;
    bool showHeader=true, showProgress=true, adaptiveColors=true;
    types::Filter filters;
    float freeCameraDistance=15.f;
};
struct Grid {
    float x,y,w,h,k;
    int columns,rows;
    float head=0;
    bool focusBottle=false;
    bool saddleChest=false; // columns and rows describe the cargo alone.
    Grid body() const { return {x,y+head,w,h-head,k,columns,rows,0,focusBottle,saddleChest}; }
};
inline constexpr float saddleChestOffset=18.f+10.f; // One saddle well and the clear gap.
inline Grid arrange(int n,float w,float h,Layout const& l,bool furnace=false,bool saddleChest=false) {
    n=std::clamp(n,1,54);
    saddleChest=saddleChest && !furnace && n==16;
    if(saddleChest)--n;
    int cols=n==9 || n==6 ? 3 : n==4 ? 2 : n==15 || n==10 ? 5 : n==16 ? 8 : std::min(9,n);
    int rows=(n+cols-1)/cols;
    float width=18.f*cols+8, height=18.f*rows+8;
    if(saddleChest)width+=saddleChestOffset;
    if (furnace && n==3) { width=90; height=63; }
    float header=l.showHeader?17.f:0.f;
    if(n==1 && l.showHeader) { width=126.f; header=0; }
    if((n==3 || n==4 || n==6) && !furnace && l.showHeader) width=104.f;
    height+=header;
    float k=std::min({std::clamp(l.scale,.35f,1.5f),(w-4)/width,(h-4)/height});
    width*=k;
    height*=k;
    float x=std::clamp(std::round(w*l.x+l.dx-width*l.pivotX),2.f,std::max(2.f,w-2-width));
    float y=std::clamp(std::round(h*l.y+l.dy-height*l.pivotY),2.f,std::max(2.f,h-2-height));
    return {x,y,width,height,k,cols,rows,k*header,false,saddleChest};
}
inline bool isCurrent(Target const& previous,Target const& target,Clock::time_point arrived,Clock::time_point now) {
    return previous==target && now-arrived<std::chrono::milliseconds(1250);
}
struct Recent {
    std::optional<Preview> value;
    Clock::time_point arrived{};
    bool visible(Target const& t, Clock::time_point now) const {
        return value && isCurrent(value->target,t,arrived,now);
    }
    bool needsUpdate(Preview const& p, Clock::time_point now) const {
        return !value || *value!=p || now-arrived>=std::chrono::milliseconds(600);
    }
};
} // namespace peek

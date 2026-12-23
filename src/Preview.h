#pragma once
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
struct StoredItem {
    uint8_t index{};
    std::string id;
    uint8_t count{};
    int16_t aux{};
    bool foil{};
    bool operator==(StoredItem const&) const = default;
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
    bool detailed() const {
        return maximum || repair || unbreakable || !title.empty() || !lore.empty()
            || !enchants.empty() || !contents.empty();
    }
    bool operator==(Slot const&) const = default;
};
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
struct Preview {
    Target target;
    bool pendingLoot{};
    std::vector<Slot> slots;
    std::optional<Target> mate;
    std::optional<Furnace> furnace;
    bool operator==(Preview const&) const = default;
};
constexpr size_t maxSlots = 54, maxName = 128;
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
inline std::string encode(Preview const& p,bool enhanced=true,bool extended=true) {
    if (p.slots.empty() || p.slots.size()>maxSlots || (entityTarget(p.target) && (p.furnace || !runtimeId(p.target)))) return {};
    unsigned dir=p.mate?pairDirection(p.target,*p.mate):0;
    if (p.mate && (p.slots.size()!=54 || !dir)) return {};
    if (p.furnace && (p.pendingLoot || p.slots.size()!=3 ||
        p.furnace->fire>flameHeight || p.furnace->cook>arrowWidth)) return {};
    std::string b;
    auto put = [&](uint32_t v, int bytes) {
        for (int i=0; i<bytes; ++i) b.push_back(static_cast<char>((v>>(8*i))&255u));
    };
    for (auto v : {p.target.dim,p.target.x,p.target.y,p.target.z}) put(v,4);
    put(unsigned(p.pendingLoot) | (enhanced ? ((dir<<1) | (p.furnace?16u:0u)) : 0u),1);
    put(static_cast<uint32_t>(p.slots.size()),1);
    if (enhanced && p.furnace) {
        put(p.furnace->fire,1);
        put(p.furnace->cook,1);
    }
    for (auto const& s : p.slots) {
        put(s.count,1);
        if (!s.count) continue;
        if (!validId(s.id) || p.pendingLoot) return {};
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
inline std::optional<Preview> decode(std::string_view b) {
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
    if (flags>31 || !size || size>maxSlots || (entityTarget(p.target) && (flags>1 || !runtimeId(p.target)))) return {};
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
inline std::optional<Preview> fromText(std::string_view text) {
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
    return decode(data);
}

struct Layout {
    bool enabled=true;
    float x=.5f, y=.5f, pivotX=.5f, pivotY=1.f, dx=0, dy=-10, scale=.72f, opacity=.95f;
    bool showHeader=true;
};
struct Grid {
    float x,y,w,h,k;
    int columns,rows;
    float head=0;
    Grid body() const { return {x,y+head,w,h-head,k,columns,rows}; }
};
inline Grid arrange(int n,float w,float h,Layout const& l,bool furnace=false) {
    n=std::clamp(n,1,54);
    int cols=n==9 || n==6 ? 3 : n==4 ? 2 : n==15 || n==10 ? 5 : n==16 ? 8 : std::min(9,n);
    int rows=(n+cols-1)/cols;
    float width=18.f*cols+8, height=18.f*rows+8;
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
    return {x,y,width,height,k,cols,rows,k*header};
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

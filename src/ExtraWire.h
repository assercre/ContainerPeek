#pragma once
#include "Preview.h"
#include "PreviewStream.h"
#include <utility>

namespace peek::wire52 {
// All frames are inside the existing revision envelope. No peer that only
// requested '+', 'h' or a legacy packet is sent one of these frames.
constexpr unsigned full=0xf1,patch=0xf2,only=0xf3;
inline void put(std::string& out,uint64_t n,unsigned size=1){
    for(unsigned i=0;i<size;++i)out.push_back(char((n>>(8*i))&255));
}
struct Reader {
    std::string_view b;
    bool ok=true;
    uint64_t get(unsigned size=1){
        if(!ok || size>b.size()){ok=false;return 0;}
        uint64_t n=0;
        for(unsigned i=0;i<size;++i)n|=uint64_t(uint8_t(b[i]))<<(8*i);
        b.remove_prefix(size);return n;
    }
    int number(){return std::bit_cast<int32_t>(uint32_t(get(4)));}
    std::string_view take(size_t n){
        if(!ok || n>b.size()){ok=false;return {};}
        auto s=b.substr(0,n);b.remove_prefix(n);return s;
    }
    std::string_view field(){return take(get(4));}
};
inline bool textOK(std::string_view s){
    if(s.empty() || s.size()>140)return false;
    while(!s.empty()){
        unsigned c=uint8_t(s.front());s.remove_prefix(1);
        if(c<32 || c==127)return false;
        if(c<128)continue;
        unsigned n=(c>=194 && c<=223)?1:(c>=224 && c<=239)?2:(c>=240 && c<=244)?3:0;
        if(!n || s.size()<n)return false;
        unsigned x=c&((1u<<(6-n))-1);
        for(unsigned i=0;i<n;++i){
            unsigned b=uint8_t(s[i]);
            if((b&192)!=128)return false;
            x=(x<<6)|(b&63);
        }
        if((n==2 && x<2048)||(n==3 && x<65536)||x>0x10ffff || (x>=0xd800 && x<=0xdfff))return false;
        s.remove_prefix(n);
    }
    return true;
}
inline bool pointOK(ExtraMark const& m){
    return m.id>=1 && m.id<=52 && m.x>=-31000000 && m.x<=31000000 &&
           m.z>=-31000000 && m.z<=31000000 && m.y>=-4096 && m.y<=4096 && m.rgb<=0xffffffu;
}
inline bool writeExtra(std::string& out,ExtraData const& x,bool wide=false){
    if(x.lines.size()>(wide?ExtraData::expandedRows:ExtraData::legacyRows) || x.marks.size()>32 || x.signal< -1 || x.signal>15)return false;
    put(out,x.signal+1);put(out,x.lines.size());put(out,x.marks.size());
    for(auto const& s:x.lines){
        if(s.id<1 || s.id>52 || !textOK(s.text))return false;
        put(out,s.id);put(out,s.text.size());out+=s.text;
    }
    for(auto const& m:x.marks){
        if(!pointOK(m))return false;
        put(out,m.id);put(out,m.x,4);put(out,m.y,4);put(out,m.z,4);put(out,m.rgb,3);
    }
    return true;
}
inline bool readExtra(Reader& r,ExtraData& x,bool wide=false){
    x.signal=int(r.get())-1;
    unsigned n=unsigned(r.get()),m=unsigned(r.get());
    if(!r.ok || x.signal>15 || n>(wide?ExtraData::expandedRows:ExtraData::legacyRows) || m>32)return false;
    x.wideDetails=wide && n>ExtraData::legacyRows;
    for(unsigned i=0;i<n;++i){
        int id=int(r.get());
        auto s=r.take(r.get());
        if(!r.ok || id<1 || id>52 || !textOK(s))return false;
        x.add(id,std::string(s));
    }
    for(unsigned i=0;i<m;++i){
        ExtraMark mark{int(r.get()),r.number(),r.number(),r.number(),unsigned(r.get(3))};
        if(!r.ok || !pointOK(mark))return false;
        x.marks.push_back(mark);
    }
    return true;
}
// Additional nesting uses bounded child descriptions, never raw tags. A
// child is attached by its parent's item index, not its order in the list.
inline bool writeChildren(std::string& out,Slot const& s,unsigned depth,int& left){
    if(s.contents.size()>64 || (left-=int(s.contents.size()))<0)return false;
    auto count=out.size();put(out,0);
    unsigned sent=0;
    for(auto const& entry:s.contents){
        if(entry.nestedDetail.empty())continue;
        if(depth>=3 || entry.nestedDetail.size()!=1 || !nestedLimit(entry.id))return false;
        auto const& item=entry.nestedDetail.front();
        if(entry.id!=item.id || entry.count!=item.count || entry.aux!=item.aux)return false;
        Preview single{{0,0,0,0},false,{item}};
        auto bytes=encode(single);
        if(bytes.empty() || out.size()+bytes.size()>maxWire)return false;
        put(out,entry.index);put(out,bytes.size(),4);out+=bytes;
        if(!writeChildren(out,item,depth+1,left))return false;
        ++sent;
    }
    out[count]=char(sent);return true;
}
inline bool readChildren(Reader& r,Slot& s,unsigned depth,int& left){
    if((left-=int(s.contents.size()))<0)return false;
    unsigned n=unsigned(r.get());
    if(!r.ok || n>s.contents.size() || (depth>=3 && n))return false;
    for(unsigned i=0;i<n;++i){
        int id=int(r.get());
        auto it=std::find_if(s.contents.begin(),s.contents.end(),[id](auto const& e){return e.index==id;});
        if(it==s.contents.end() || !it->nestedDetail.empty() || !nestedLimit(it->id))return false;
        auto child=decode(r.field());
        if(!r.ok || !child || child->target!=Target{} || child->slots.size()!=1 || child->pendingLoot || child->info)return false;
        auto& item=child->slots.front();
        if(it->id!=item.id || it->count!=item.count || it->aux!=item.aux || !readChildren(r,item,depth+1,left))return false;
        it->nestedDetail.push_back(std::move(item));
    }
    return true;
}
inline uint64_t allSlots(Preview const& p){return (uint64_t{1}<<p.slots.size())-1;}
inline std::string core(Preview const& p){return encode(p,true,true,true,true,true,true);}
inline void field(std::string& out,std::string_view data){put(out,data.size(),4);out+=data;}
// For sparse updates send the new non-slot metadata followed by only the
// changed indices (including clears). The existing codec validates both.
inline std::string pack(Preview const& p,Preview const* baseline,uint32_t sequence,bool deep,bool wide=false,bool pulses=false){
    if(!sequence || p.slots.size()>maxSlots)return {};
    // New electrical blocks need no new meter or framing flag. Their
    // synchronized block state is read by the viewer, strength comes here.
    bool blank=p.slots.empty() && !p.info && !p.resident && !p.health &&
               (p.machine.summary.empty() || (p.machine.readout.kind==Meter::Idle && p.machine.power.side!=Connector::None));
    if(blank && (p.extra.empty() || p.pendingLoot || p.mate || p.furnace))return {};
    bool diff=baseline && !p.slots.empty() && !p.pendingLoot && !baseline->pendingLoot &&
              p.target==baseline->target && p.mate==baseline->mate && p.slots.size()==baseline->slots.size();
    uint64_t mask=allSlots(p);
    if(diff){
        for(unsigned i=0;i<p.slots.size();++i)
            if(p.slots[i]==baseline->slots[i])mask&=~(uint64_t{1}<<i);
        if(mask==allSlots(p))diff=false;
    }
    std::string out;
    put(out,blank?only:diff?patch:full);put(out,sequence,4);
    if(blank){
        if(entityTarget(p.target) && !runtimeId(p.target))return {};
        for(int n:{p.target.dim,p.target.x,p.target.y,p.target.z})put(out,n,4);
    }else if(diff){
        Preview meta{p.target};
        meta.slots.resize(p.slots.size());meta.mate=p.mate;meta.furnace=p.furnace;
        meta.info=p.info;meta.localAge=p.localAge;meta.machine=p.machine;
        meta.resident=p.resident;meta.sites=p.sites;meta.health=p.health;
        auto header=core(meta);
        if(header.size()<18+p.slots.size())return {};
        header.resize(header.size()-p.slots.size());
        field(out,header);put(out,mask,8);
        if(mask){
            Preview sparse{};
            for(auto bits=mask;bits;bits&=bits-1)sparse.slots.push_back(p.slots[std::countr_zero(bits)]);
            auto packed=encode(sparse);
            if(packed.empty())return {};
            field(out,std::string_view(packed).substr(18));
        }
    }else{
        auto encoded=core(p);
        if(encoded.empty() && !p.slots.empty())encoded=encode(p);
        if(encoded.empty())return {};
        field(out,encoded);
    }
    auto beforeExtra=out.size();
    if(!writeExtra(out,p.extra,wide)){
        if(blank)return {};
        out.resize(beforeExtra);writeExtra(out,{});
    }
    auto at=out.size();put(out,0);
    if(deep){
        bool good=true;unsigned n=0;
        for(auto bits=mask;bits;bits&=bits-1){
            auto i=std::countr_zero(bits);
            auto const& slot=p.slots[i];
            if(std::none_of(slot.contents.begin(),slot.contents.end(),[](auto& item){return !item.nestedDetail.empty();}))continue;
            int left=128;
            put(out,i);
            if(!writeChildren(out,slot,1,left) || out.size()>maxWire){good=false;break;}
            ++n;
        }
        if(good)out[at]=char(n);else out.resize(at+1);
    }
    // The low six bits count nested slots. Only negotiated frames can carry
    // stack limits, so non-stackable equipment stays separate in remote HUDs.
    // Equal limits occupy two bytes total, regardless of inventory size.
    uint16_t limit=0;
    bool mixed=false;
    for(auto bits=mask;bits;bits&=bits-1){
        auto const& slot=p.slots[std::countr_zero(bits)];
        if(!slot.count)continue;
        if(!slot.maxStack || (limit && limit!=slot.maxStack))mixed=true;
        if(slot.maxStack)limit=slot.maxStack;
    }
    if(limit){
        size_t end=out.size();
        if(mixed){
            for(auto bits=mask;bits;bits&=bits-1){
                auto const& slot=p.slots[std::countr_zero(bits)];
                if(slot.count)put(out,slot.maxStack,2);
            }
        }else put(out,limit,2);
        if(out.size()>maxWire)out.resize(end);
        else out[at]=char(unsigned(out[at])|(mixed?128u:64u));
    }
    if(out.size()>maxWire && !blank){out.resize(beforeExtra);writeExtra(out,{});put(out,0);}
    if(out.size()>maxWire)return {};
    if(pulses && p.pulses && out.size()+14<=maxWire && uint8_t(out[beforeExtra]) && !entityTarget(p.target)){
        auto const& s=*p.pulses;
        put(out,s.session,4);put(out,s.edges,4);
        put(out,s.high,2);put(out,s.period,2);put(out,s.interval,2);
    }
    return out;
}
inline uint32_t successor(uint32_t n){return ++n?n:1;}
inline bool newer(uint32_t n,uint32_t old){return n && (!old || (n!=old && uint32_t(n-old)<0x80000000u));}
inline std::optional<Preview> unpack(Reader& r,unsigned kind,Preview const* baseline,bool wide=false,bool pulses=false){
    std::optional<Preview> p;
    uint64_t mask=0;
    if(kind==only){
        Target t{r.number(),r.number(),r.number(),r.number()};
        if(!r.ok || (entityTarget(t) && !runtimeId(t)))return {};
        p.emplace(Preview{t});
    }else if(kind==full){
        p=decode(r.field(),true,true,true,true);
        if(!r.ok || !p)return {};
        mask=allSlots(*p);
    }else if(kind==patch){
        if(!baseline || baseline->slots.empty() || baseline->pendingLoot)return {};
        std::string header(r.field());
        if(!r.ok || header.size()<18 || header.size()>384)return {};
        header.append(baseline->slots.size(),char(0));
        p=decode(header,true,true,true,true);
        if(!p || p->target!=baseline->target || p->mate!=baseline->mate ||
           p->pendingLoot || p->slots.size()!=baseline->slots.size())return {};
        mask=r.get(8);
        if(!r.ok || (mask&~allSlots(*p)))return {};
        std::optional<Preview> changes;
        if(mask){
            std::string slots(18,char(0));slots[17]=char(std::popcount(mask));
            slots+=r.field();
            changes=decode(slots);
            if(!r.ok || !changes || changes->slots.size()!=size_t(std::popcount(mask)))return {};
        }
        size_t row=0;
        for(size_t i=0;i<p->slots.size();++i){
            if((mask>>i)&1)p->slots[i]=std::move(changes->slots[row++]);
            else p->slots[i]=baseline->slots[i];
        }
    }else return {};
    if(!readExtra(r,p->extra,wide) || (kind==only && p->extra.empty()))return {};
    if(p->extra.signal>=0)machines::mergeSignal(p->machine,p->extra.signal);
    unsigned descriptors=unsigned(r.get()),stacks=descriptors&63,limits=descriptors>>6;
    if(stacks>p->slots.size() || limits==3)return {};
    auto changed=mask;
    for(unsigned j=0;j<stacks;++j){
        unsigned i=unsigned(r.get());
        if(i>=p->slots.size() || !((mask>>i)&1) || p->slots[i].contents.empty())return {};
        int left=128;
        if(!readChildren(r,p->slots[i],1,left))return {};
        mask&=~(uint64_t{1}<<i);
    }
    if(limits){
        if(!changed)return {};
        auto shared=limits==1?uint16_t(r.get(2)):uint16_t{};
        if(limits==1 && !shared)return {};
        for(auto bits=changed;bits;bits&=bits-1){
            auto& slot=p->slots[std::countr_zero(bits)];
            if(slot.count)slot.maxStack=shared?shared:uint16_t(r.get(2));
        }
    }
    if(pulses && r.ok && r.b.size()==14 && !entityTarget(p->target) && p->extra.signal>=0){
        PulseStamp s{uint32_t(r.get(4)),uint32_t(r.get(4)),uint16_t(r.get(2)),uint16_t(r.get(2)),uint16_t(r.get(2))};
        if(!s.session || s.high>10000 || s.period>10000 || s.interval>350 ||
           (!s.edges && s.high) || (s.edges<2 && s.period))return {};
        p->pulses=s;
    }
    if(!r.ok || !r.b.empty())return {};
    return p;
}
inline bool unhex(std::string_view value,std::string& decoded){
    if(value.empty() || value.size()>2*maxWire || value.size()%2)return false;
    auto digit=[](char c){return c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:-1;};
    decoded.reserve(value.size()/2);
    for(size_t i=0;i<value.size();i+=2){
        int high=digit(value[i]),low=digit(value[i+1]);
        if(high<0 || low<0)return false;
        decoded.push_back(char(high*16+low));
    }
    return true;
}
struct Receiver {
    std::optional<Preview> previous;
    uint32_t revision=0,sequence=0;
    bool resync=false;
    std::optional<Preview> read(std::string_view data,bool text,uint32_t current,bool wide=false,bool pulses=false){
        if(!current)return {};
        if(current!=revision){previous.reset();sequence=0;revision=current;}
        resync=false;
        std::string buffer;
        if(text){
            if(!unhex(data,buffer)){resync=true;return {};}
            data=buffer;
        }
        if(data.size()>maxWire || data.size()<5){resync=true;return {};}
        Reader r{data};
        unsigned kind=unsigned(r.get());
        uint32_t n=uint32_t(r.get(4));
        if(!newer(n,sequence))return {};
        if(kind==patch && (!previous || n!=successor(sequence))){resync=true;return {};}
        auto p=unpack(r,kind,previous?&*previous:nullptr,wide,pulses);
        if(!p){resync=true;return {};}
        sequence=n;
        if(!p->slots.empty() && !p->pendingLoot)previous=*p;
        else previous.reset();
        return p;
    }
};
// Resynchronization is implicit at most 600 ms after the last complete packet,
// or immediately after a fresh nonce generated by the receiver.
struct Sender {
    uint32_t sequence=0;
    Clock::time_point complete{};
    // An early server ray can change chests without changing the subscription.
    // Track this pair's budget separately from the monotonic wire sequence.
    unsigned chestConfirms{};
    bool due(Clock::time_point now)const{
        return sequence && (now<complete || now-complete>=std::chrono::milliseconds(600));
    }
    std::string write(Preview const& p,Preview const* prior,Clock::time_point now,uint64_t flags,bool wide=false,bool pulses=false){
        uint32_t n=successor(sequence);
        bool canPatch=sequence && !due(now) && extra::enabled(flags,48);
        pulses=pulses && extra::enabled(flags,12);
        auto payload=pack(p,canPatch?prior:nullptr,n,extra::enabled(flags,4),wide,pulses);
        if(payload.empty() && canPatch)payload=pack(p,nullptr,n,extra::enabled(flags,4),wide,pulses);
        if(!payload.empty()){
            if(uint8_t(payload.front())!=patch){
                complete=now;
                bool pair=p.mate && p.slots.size()==54 && !p.pendingLoot && pairDirection(p.target,*p.mate);
                bool same=pair && prior && ((prior->target==p.target && prior->mate==p.mate) ||
                                            (prior->target==*p.mate && prior->mate==p.target));
                // Neither a periodic full refresh nor crossing the seam earns
                // more confirms. Changes on a scheduled read use a slot too.
                chestConfirms=pair && !same ? 2u : 0u;
            }else if(chestConfirms)--chestConfirms;
            sequence=n;
        }
        return payload;
    }
};
// Shared entries are created only after per-player ray, access and block
// checks. They live on one level-tick stack, never in a connection.
enum class PublicKind { None, Chest, Barrel, Box, Hopper, Dropper, Dispenser, Crafter, Furnace };
inline PublicKind publicKind(std::string_view id){
    if(!id.starts_with("minecraft:"))return PublicKind::None;
    id.remove_prefix(10);
    if(id=="chest" || id=="trapped_chest" || id.ends_with("copper_chest"))return PublicKind::Chest;
    if(id=="barrel")return PublicKind::Barrel;
    if(id.ends_with("shulker_box"))return PublicKind::Box;
    if(id=="hopper")return PublicKind::Hopper;
    if(id=="dropper")return PublicKind::Dropper;
    if(id=="dispenser")return PublicKind::Dispenser;
    if(id=="crafter")return PublicKind::Crafter;
    if(id.starts_with("lit_"))id.remove_prefix(4);
    if(id=="furnace" || id=="smoker" || id=="blast_furnace")return PublicKind::Furnace;
    return PublicKind::None;
}
// Avoid copying full inventories at targets that only one player observes.
// Hints hold no items or player IDs. A miss simply asks for a fresh read.
struct ShareHints {
    struct Hint {Target target; Clock::time_point at; bool shared;};
    std::array<Hint,16> seen{};
    size_t size{},next{};
    bool wantsCopy(Target t,Clock::time_point now){
        for(size_t i=0;i<size;++i){
            auto& row=seen[i];
            if(row.target!=t)continue;
            if(row.at==now){row.shared=true;return true;}
            bool copy=row.shared || now<row.at || now-row.at>=std::chrono::seconds(1);
            row={t,now,false};
            return copy;
        }
        seen[next]={t,now,false};
        next=(next+1)%seen.size();
        if(size<seen.size())++size;
        return true;
    }
};
struct TickCache {
    struct Entry { Preview p; PublicKind kind; unsigned profile; };
    std::vector<Entry> entries;
    ShareHints* hints{};
    Clock::time_point frame{};
    TickCache()=default;
    TickCache(ShareHints& history,Clock::time_point now):hints(&history),frame(now){}
    template<class Inspect>
    std::optional<Preview> get(Target t,PublicKind kind,unsigned profile,Inspect&& inspect){
        if(kind==PublicKind::None || entityTarget(t))return inspect();
        if(hints && !hints->wantsCopy(t,frame))return inspect();
        for(auto const& e:entries)
            if(e.p.target==t && e.kind==kind && e.profile==profile)return e.p;
        auto p=inspect();
        if(p && !p->pendingLoot && p->target==t && !p->slots.empty() && entries.size()<16)
            entries.push_back({*p,kind,profile});
        return p;
    }
};
// A new stream revision invalidates the old snapshot. At the default
// two-tick cadence only, allow the next tick to acquire a fresh target
// after a recent double chest. This carries no target or item data forward.
// Bound repeated requests, even if the user alternates targets every tick.
struct ChestRefresh {
    Clock::time_point next{};
    // At most two unchanged deltas for a newly acquired pair, on already scheduled
    // authorized reads (~200 and ~400 ms). This also covers a ~500 ms look
    // each way without extending the client's 800 ms receipt lifetime.
    static bool confirm(Sender const& tx,Recent const& last,Clock::time_point now,
                        uint64_t flags,int interval){
        if(interval!=2 || !tx.sequence || !tx.chestConfirms || !extra::enabled(flags,45) || !extra::enabled(flags,48) ||
           !last.value || last.arrived<tx.complete || now-last.arrived<std::chrono::milliseconds(175) ||
           tx.due(now))return false;
        if(tx.chestConfirms==2 ? last.arrived!=tx.complete : last.arrived-tx.complete<std::chrono::milliseconds(175))return false;
        auto const& p=*last.value;
        return !p.pendingLoot && p.slots.size()==54 && p.mate && pairDirection(p.target,*p.mate);
    }
    bool schedule(PreviewStream const& stream, Recent const* previous, Clock::time_point now,
                  int interval, uint64_t allowed){
        if(interval!=2 || !stream.active() || stream.paused || !stream.extras ||
           !extra::enabled(allowed & stream.features,45) || now<next ||
           !previous || !previous->value || now<previous->arrived ||
           now-previous->arrived>=std::chrono::milliseconds(800))return false;
        auto const& sample=*previous->value;
        if(!sample.mate || sample.pendingLoot || sample.slots.size()!=54 ||
           !pairDirection(sample.target,*sample.mate))return false;
        next=now+std::chrono::milliseconds(150);
        return true;
    }
};
struct Poll {
    Target previous{};
    PublicKind kind{};
    Clock::time_point check{};
    bool defer(Target t,PublicKind current,Clock::time_point now,bool stableSample){
        bool staticBox=current==PublicKind::Chest || current==PublicKind::Barrel || current==PublicKind::Box;
        if(!staticBox || entityTarget(t)){kind=PublicKind::None;return false;}
        if(stableSample && kind==current && previous==t && now>=check &&
           now-check<std::chrono::milliseconds(175))return true;
        previous=t;kind=current;check=now;
        return false;
    }
};
struct Backoff {
    std::optional<Target> target;
    Clock::time_point expires{};
    bool skip(Target t,Clock::time_point now)const{return target==t && now<expires;}
    void failed(Target t,Clock::time_point now){target=t;expires=now+std::chrono::milliseconds(750);}
};
} // namespace peek::wire52

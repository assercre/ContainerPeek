#pragma once
#include "SignalLabels.h"
#include "Production30.h"
#include "PulseSample.h"
#include "EquipmentLabels.h"
#include "DetailMarks.h"
#include "VillageSurvey.h"
#include <cstdio>
namespace peek::extra {
// Only the client translates the ID. Keep counts and unknown identifiers intact.
inline std::string recipeItem(std::string_view raw,loc::Lang lang){
    auto id=types::base(raw);
    if(id.find(':')!=id.npos)return std::string(raw);
    auto name=gear::item(raw,lang,true);
    if(name!=raw)return name;
    auto i=types::lookup(id);
    if(i<types::count){
        auto group=types::all[i].group;
        if(group==types::Storage || group==types::Devices || group==types::Machinery)
            return loc::text(types::all[i].label,lang);
    }
    static constexpr loc::Phrase fallback[]={
#include "RecipeNames.inc"
    };
    for(auto const& entry:fallback)if(entry.key==id)return std::string(entry.get(lang));
    return name;
}
inline std::string signalRow(int id,std::string_view raw,loc::Lang lang){
    if(id==16 && (raw.starts_with("配方 ") || raw.starts_with("上次配方 ") || raw.starts_with("缺少 "))){
        auto split=raw.find(' ')+1;
        auto key=raw.substr(split);
        auto end=key.find(' ');
        auto label=recipeItem(key.substr(0,end),lang);
        return translateSignals(raw.substr(0,split),lang)+label+(end==key.npos?"":std::string(key.substr(end)));
    }
    constexpr std::string_view prefix="设备 ";
    if(id==11 && raw.starts_with(prefix)){
        auto rest=raw.substr(prefix.size());
        auto end=rest.find(' ');
        if(end!=std::string_view::npos){
            auto key=rest.substr(0,end);
            auto i=types::lookup(key);
            if(i<types::count && (key=="hopper" || key=="dispenser" || key=="dropper" ||
               key=="observer" || key=="unpowered_repeater" || key=="unpowered_comparator"))
                return translateSignals(prefix,lang)+loc::text(types::all[i].label,lang)+std::string(rest.substr(end));
        }
    }
    return translateSignals(raw,lang);
}
inline int millis(Clock::time_point t,Clock::time_point since){
    auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(t-since).count();
    return int(std::clamp<int64_t>(ms,0,1000000));
}
struct Trace {
    std::array<unsigned char,40> samples{};
    int pos=0,count=0,last=-1,high=-1,period=-1;
    Clock::time_point sampled{},seen{},rise{};
    bool rising=false;
    uint64_t edges=0;
    // Rendering can replay a single packet many times. Report the interval
    // between distinct readings, not frame time or the 50 ms chart grid.
    std::optional<Clock::time_point> reading;
    std::optional<PulseStamp> owner;
    uint32_t baseline=0;
    int interval=-1;
    bool missed=false;
    void push(int v,Clock::time_point t,bool pulses=true,bool sameDevice=false,
              std::optional<Clock::time_point> readingAt={},std::optional<PulseStamp> stamp={}){
        // A missing wire value is not a low edge. Keep the observed total
        // across a short gap, but never time or count a transition across it.
        // Use the last real reading, not the chart's quantized 50 ms tick.
        auto source=readingAt.value_or(t);
        auto timeout=sameDevice?resumeDeviceWithin:std::chrono::seconds(1);
        bool expired=reading && (source<*reading || source-*reading>timeout ||
                                 (source==*reading && t-*reading>timeout));
        if(expired || ((count || edges || reading) && (t<seen || t-seen>timeout)))*this={};
        // Stable remote devices send a heartbeat only every 600 ms. Allow four
        // normal server ticks of jitter; a longer silence breaks continuity.
        constexpr auto stale=std::chrono::milliseconds(800);
        bool valid=v>=0 && v<=15 && t-source<=stale;
        bool continuous=stamp && owner && stamp->session==owner->session;
        bool broken=count && (t-seen>(continuous?stale:std::chrono::milliseconds(350)) ||
                              (readingAt && reading && source-*reading>stale));
        if(!valid || broken){
            missed|=count>0;
            owner.reset();
            interval=-1;
            pos=count=0;
            last=high=period=-1;rising=false;
        }
        if(!pulses){edges=0;last=high=period=-1;rising=false;missed=false;interval=-1;owner.reset();stamp.reset();}
        if(!valid)return;
        if(pulses && reading && source>*reading && count)
            interval=std::max(1,millis(source,*reading));
        reading=source;
        seen=t;
        if(stamp){
            // The owner observes every tick; the HUD may display only the
            // final low snapshot. Never mix local and owner edge counters.
            // Bound catch-up to eight rises (800 ms at 20 ticks per second).
            auto delta=owner?stamp->edges-owner->edges:0u;
            if(!owner || owner->session!=stamp->session || delta>8 || stamp->edges<owner->edges){
                missed|=owner.has_value();
                baseline=stamp->edges;
                high=period=-1;
            }else{
                edges+=delta;
                auto n=stamp->edges-baseline;
                high=n && !v && stamp->high?stamp->high:-1;
                period=n>=2 && stamp->period?stamp->period:-1;
            }
            owner=stamp;last=-1;rising=false;
            interval=stamp->interval?stamp->interval:-1;
        }else{
            if(owner){owner.reset();high=period=-1;missed=true;}
            if(rising && millis(source,rise)>10000){rising=false;period=high=-1;}
            if(v && last==0){
                ++edges;
                if(rising)period=millis(source,rise);
                rise=source;rising=true;
            }
            if(!v && last>0 && rising)high=millis(source,rise);
            last=pulses?v:-1;
        }
        int steps=count?millis(t,sampled)/50:1;
        if(!steps)return;
        sampled=count?sampled+std::chrono::milliseconds(steps*50):t;
        for(int i=1;i<=steps;++i){
            samples[pos]=i==steps?v:samples[(pos+39)%40];pos=(pos+1)%40;
            count=std::min(count+1,40);
        }
    }
    std::string label(loc::Lang lang,int units=0)const{
        auto time=[units](int m){
            if(m<=0)return std::string("—");
            if(!units)return std::to_string(m)+" ms";
            char tmp[40];std::snprintf(tmp,sizeof tmp,"%.1f %s",double(m)/(units==1?50:100),units==1?"GT":"RT");
            return std::string(tmp);
        };
        auto s=loc::text("脉宽",lang)+" "+time(high)+"   "+loc::text("周期",lang)+" "+time(period);
        if(period>0){
            char b[32];std::snprintf(b,sizeof b,"   ~%.2f Hz",1000./period);s+=b;
        }
        return s;
    }
    std::string observed(loc::Lang lang)const{
        constexpr loc::Phrase title{"","已观察","Seen","観測","관측","Đã thấy"};
        constexpr loc::Phrase spacing{"","间隔","Gap","間隔","간격","Cách"};
        constexpr loc::Phrase lost{"","断样","Missed","欠測","누락","Gián đoạn"};
        std::string s(title.get(lang));
        s+=" ↑"+(edges || interval>=0?std::to_string(edges):std::string("—"));
        s+="  ";s+=spacing.get(lang);
        s+=interval<0?" —":" "+std::to_string(interval)+" ms";
        if(missed){s+="  ";s+=lost.get(lang);}
        return s;
    }
};
struct Ease {
    float from=-1,to=-1;
    Clock::time_point at{};
    float get(Clock::time_point t)const{return std::lerp(from,to,std::min(1.f,millis(t,at)/145.f));}
    float step(float v,Clock::time_point t,bool fade){
        if(to!=v){from=to<0 || !fade?v:get(t);at=t;to=v;}
        return fade?get(t):v;
    }
};
struct FramePace {
    Clock::time_point prev{};
    int debt=0;bool reduced=false;
    void sample(Clock::time_point t){
        int ms=millis(t,prev);
        if(prev==Clock::time_point{} || ms>=500 || t<prev){debt=0;reduced=false;}
        else if(ms>0){
            debt=std::clamp(debt+(ms>=38?2:-1),0,30);
            if(debt>=16)reduced=true;
            if(debt<=2)reduced=false;
        }
        prev=t;
    }
};
inline int room(Preview const& p,int i,int limit){
    if(i<0 || i>=int(p.slots.size()) || limit<=0 || limit>255)return -1;
    auto const& src=p.slots[i];
    if(!src.count || src.id.empty() || src.id=="containerpeek:unknown")return -1;
    int count=0;
    for(auto const& item:p.slots){
        if(!item.count)count+=limit;
        else if(limit>1 && !src.deferred && !item.deferred && sameStack(src,item))
            count+=std::max(0,limit-int(item.count));
    }
    return count;
}
inline bool harvest(BlockInfo const& b){
    if(!b.plant())return false;
    auto stage=PlantStage(b.b);
    return stage==PlantStage::PumpkinFruit || ((stage==PlantStage::Crop || stage==PlantStage::Berries ||
           stage==PlantStage::Propagule) && b.a && b.level>=b.a);
}
// A read-only count of observed input and output over one continuous look.
// Match by item type across all five slots, so a sort or split is not a
// transfer. An unobservable push + pull of the same item is never guessed.
struct HopperLedger {
    struct Entry {std::string id;int aux=0,count=0;};
    std::array<Entry,5> last{};
    Clock::time_point start{},seen{};
    uint64_t incoming=0,outgoing=0;
    bool active=false,estimated=false;
    int cooldown=-1;
    void sample(Preview const& p,Clock::time_point now,bool sameDevice=false){
        if(active && (now<seen || now-seen>resumeDeviceWithin))*this={};
        bool gap=active && flowInterrupted(now-seen,sameDevice);
        bool same=active && !gap;
        for(int i=0;i<5 && same;++i){
            auto const& a=last[i];auto const& b=p.slots[i];
            same=a.count==b.count && (!a.count || (a.aux==b.aux && a.id==b.id));
        }
        // The push and pull can run in one tick and replace one item
        // with the same item. Only count a fresh, unlocked transfer edge.
        // A repeated HUD frame, the first sample and unlocking are baselines.
        auto const& r=p.machine.readout;
        int next=r.values[0]==0?r.values[1]:-1;
        bool cycle=!gap && cooldown>=0 && next>cooldown;
        cooldown=next;
        seen=now;
        if(same){
            if(cycle && std::any_of(last.begin(),last.end(),[](Entry const& s){return s.count>0;})){
                ++incoming;++outgoing;estimated=true;
            }
            return;
        }
        if(!active){start=now;active=true;}
        else if(gap){
            if(sameDevice){
                int delta=0;
                for(int i=0;i<5;++i)delta+=int(p.slots[i].count)-last[i].count;
                if(countNet(delta,incoming,outgoing))estimated=true;
            }
        }else{
            for(auto const& stack:p.slots){
                int remaining=stack.count;
                for(auto& a:last){
                    if(!remaining)break;
                    if(!a.count || a.aux!=stack.aux || a.id!=stack.id)continue;
                    auto matched=std::min(a.count,remaining);
                    a.count-=matched;remaining-=matched;
                }
                incoming+=remaining;
            }
            for(auto const& a:last)outgoing+=a.count;
        }
        for(int i=0;i<5;++i){
            auto const& s=p.slots[i];
            last[i]={s.id,s.aux,s.count};
        }
    }
    template<class Canvas>
    void draw(Canvas& c,float x,float y,float w,float k,loc::Lang lang)const{
        constexpr loc::Phrase columns[]={
            {"","观测时长","Observed","観測時間","관측 시간","Theo dõi"},
            {"","输入","In","搬入","입력","Vào"},
            {"","输出","Out","搬出","출력","Ra"}};
        auto seconds=std::chrono::duration_cast<std::chrono::seconds>(seen-start).count();
        auto label=std::to_string(seconds/60)+(seconds%60<10?":0":":")+std::to_string(seconds%60);
        float row=w/3;
        c.box(x,y,w,11*k,0xb0b6b7);
        for(int i=1;i<3;++i)c.box(x+i*row,y,k,22*k,0x858e92);
        c.flushFill();
        for(int i=0;i<3;++i){
            float left=x+i*row+3*k;
            auto ink=i==1?0x115537u:i==2?0x714329u:0x253542u;
            c.line(left,y+k,row-6*k,.85f*k,std::string(columns[i].get(lang)),ink);
            c.line(left,y+12*k,row-6*k,.95f*k,i?(estimated?(lang==loc::Lang::Chinese?"约":"~"):"")+std::to_string(i==1?incoming:outgoing):label,ink);
        }
    }
};
struct Dashboard {
    struct Delta {
        int count=0,diff=0;
        Clock::time_point changed{};
        Ease shown;
        std::string id;
        int aux=0;
    };
    std::array<Delta,maxSlots> slots{};
    std::optional<Target> target,mate;
    std::string inventoryType;
    size_t inventorySize=0;
    bool verifiedDevice=false;
    Clock::time_point measured{};
    Trace trace;
    std::string idleType;
    HopperLedger ledger;
    Production production;
    // Keep only totals, never inventory contents, pointers or the old signal.
    // A mob may pass in front of the device while the next grid is in flight.
    struct DeviceTotals {
        Target target;
        std::string type;
        size_t size;
        Clock::time_point captured,begin,changed,start;
        uint64_t edges,in,out,incoming,outgoing;
        bool estimated,productionEstimated;
    };
    std::optional<DeviceTotals> interrupted;
    int units=0,farmRange=0;
    Ease fill,power,plant,deviceSignal,life,conversion;
    village::State conversionState{};
    uint64_t changes=0;
    std::vector<std::string> lines;
    std::vector<uint8_t> icons,sections;
    bool villageCard=false,needsRestock=false;
    village::Options villagePrefs;
    std::vector<unsigned char> villageWarnings;
    float columnWidth=152.f,footerWidth=0.f;
    int columns=1,wantedPage=0;
    bool fullFood=false;
    enum class Mark : uint8_t { Plain, Spawn, Despawn, Dot, Link };
    std::array<Mark,10> marks{}; // Rule and coordinate rows precede free-form detail lines.
    ExtraData prev;
    std::optional<gear::State> actorState;
    Clock::time_point now{};
    uint64_t flags=0;
    loc::Lang lang{};
    int page=0;
    bool pagingActive=true;
    bool plot=false,pulse=false,rate=false,detail=true,compact=false,changed=true,mature=false;
    bool same(Preview const& p)const{
        return target && ((*target==p.target && mate==p.mate) || (mate && *mate==p.target && p.mate==target));
    }
    void clear(){if(target || interrupted)*this={};}
    void watchDevice(Preview const& p,std::string_view type,Clock::time_point t,bool live){
        if(!live){interrupted.reset();return;}
        bool mob=entityTarget(p.target) && types::all[types::index(type,true)].group>=types::Friendly;
        if(!interrupted && target && !mate && !entityTarget(*target) && !p.mate &&
           (mob || (p.target==*target && p.slots.empty() && type==inventoryType)) &&
           ((verifiedDevice && !inventorySize && inventoryType=="redstone_wire" && mob) ||
            (inventorySize==5 && inventoryType=="hopper") ||
            (inventorySize==9 && (inventoryType=="dropper" || inventoryType=="dispenser"))) &&
           (trace.count || trace.edges || production.visible() || ledger.incoming || ledger.outgoing)){
            interrupted.emplace(DeviceTotals{*target,inventoryType,inventorySize,measured,production.begin,
                production.changed,ledger.start,trace.edges,production.in,production.out,
                ledger.incoming,ledger.outgoing,ledger.estimated,production.estimated});
        }
        if(!interrupted)return;
        auto& prior=*interrupted;
        if(t<prior.captured || t-prior.captured>resumeDeviceWithin || p.target.dim!=prior.target.dim ||
           (!mob && (p.target!=prior.target || p.mate || type!=prior.type ||
                      (!p.slots.empty() && p.slots.size()!=prior.size))))interrupted.reset();
    }
    void update(Preview const& p,Layout const& l,Clock::time_point t,bool expanded,int& requested,
                bool frozen=false,bool isCompact=false,std::optional<gear::State> actor={},
                bool clientOnly=false,std::string_view blockType={},
                std::optional<Clock::time_point> readingAt={}){
        // A position can acquire a different container between two HUD frames.
        // Rebase the whole card before sampling, including per-slot deltas and
        // the 150 ms production throttle. A status-only packet has no grid size.
        auto base=types::base(blockType);
        if(base.starts_with("lit_"))base.remove_prefix(4);
        bool inventory=!entityTarget(p.target) && !p.slots.empty();
        bool isNew=!same(p) || (inventoryType=="redstone_wire" && base!=inventoryType) || (inventorySize && (
            (inventory && inventorySize!=p.slots.size()) ||
            (!base.empty() && !inventoryType.empty() && base!=inventoryType)));
        auto const& tools=l.tools;
        bool live=l.machineDetails && !frozen && !p.pendingLoot && (expanded || !tools.on(41));
        bool wire=!entityTarget(p.target) && base=="redstone_wire" && p.slots.empty();
        if(interrupted || (inventorySize && (isNew || p.slots.empty())) ||
           (verifiedDevice && inventoryType=="redstone_wire" && isNew))
            watchDevice(p,base,t,live && !((flags^tools.flags)&(bit(10)|bit(12))));
        if(isNew){
            auto keep=std::move(interrupted);
            clear();target=p.target;mate=p.mate;requested=0;
            interrupted=std::move(keep);
        }
        if(inventory){
            inventorySize=p.slots.size();
            if(inventoryType.empty() && !base.empty())inventoryType=base;
        }
        if(wire)inventoryType="redstone_wire";
        now=t;
        detail=expanded || !tools.on(41);
        mature=tools.on(30) && p.info && harvest(*p.info);
        compact=isCompact;
        bool listAll=expanded && actor && actor->diet;
        bool resident=p.resident && p.resident->state==village::State::Resident;
        bool checkRestock=resident && clientOnly && p.resident->job>=1 && p.resident->job<=13 && tools.on(20);
        units=tools.signalUnits;
        if(isNew || farmRange!=tools.farmRange || flags!=tools.flags || lang!=l.language || prev!=p.extra || actor!=actorState ||
           fullFood!=listAll || villageCard!=resident || needsRestock!=checkRestock || villagePrefs!=l.village){
            villagePrefs=l.village;villageWarnings.clear();
            villageCard=resident;needsRestock=checkRestock;sections.clear();
            actorState=actor;fullFood=listAll;farmRange=tools.farmRange;
            lang=l.language;flags=tools.flags;prev=p.extra;lines.clear();marks.fill(Mark::Plain);
            if(actor){
                auto add=[&](Mark m,std::string_view label){
                    if(label.empty())return;
                    if(lines.size()<marks.size())marks[lines.size()]=m;
                    lines.push_back(loc::text(label,lang));
                };
                auto coords=[&](std::string_view label,int x,int y,int z){
                    add(Mark::Link,label);
                    lines.back()+=std::to_string(x)+" "+std::to_string(y)+" "+std::to_string(z);
                };
                auto const& f=actor->facts;
                if(actor->source==heart::State::Linked){
                    auto xyz=actor->position;coords("嘎枝坐标 ",xyz[0],xyz[1],xyz[2]);
                }else if(actor->source!=heart::State::None){
                    add(Mark::Link,actor->source==heart::State::Empty?"未生成嘎枝":
                        actor->source==heart::State::Missing?"嘎枝未加载":"绑定信息未同步");
                }else if(f.primary=="已绑定树心"){
                    for(auto const& m:p.extra.marks)if(m.id==22){
                        coords("树心坐标 ",m.x,m.y,m.z);break;
                    }
                }
                if(f.retention=="树心被破坏"){
                    add(Mark::Despawn,"消失条件");
                    for(auto word:{f.retention,f.reason2,f.reason3})add(Mark::Dot,word);
                }else add(Mark::Despawn,f.retention);
                add(Mark::Plain,f.hint);add(Mark::Plain,f.exposure);
                if(!f.spawn.empty()){
                    add(Mark::Spawn,"生成条件");
                    add(Mark::Dot,f.spawn);add(Mark::Dot,f.spawn2);
                }
            }
            icons.assign(lines.size(),0);
            if(actor && !villageCard)livestock::detailRows(actor->details,lang,
                [&](std::string_view slot){return translateNature(slot,lang);},
                [&](int icon,std::string value){lines.emplace_back(std::move(value));icons.push_back(uint8_t(icon));});
            if(tools.on(26) && (actor || !p.extra.lines.empty())){
                gear::foodRows(lines,p.extra,lang,actor,listAll);
                icons.resize(lines.size(),26);
            }
            auto append=[&](ExtraLine const& line,uint8_t section){
                if(line.id==35 && ((line.text.starts_with("5×5 ") && !farmRange) ||
                    ((line.text.starts_with("9×9 ") || line.text.starts_with("同层 9×9")) && farmRange)))return;
                if(line.id==2 || line.id==26)return;
                if(line.id==23){
                    if(!village::showStat(line.text,l.village,tools.on(23)))return;
                }else if(!tools.on(line.id))return;
                // Older hosts can still send rail spans and directions on #18.
                // Keep only detector rail strength. Never reserve space for a span.
                if(line.id==18 && (p.machine.readout.kind==Meter::Rail || p.machine.icon=="minecraft:detector_rail" ||
                   (!line.text.starts_with("信号 ") && line.text!="未同步")))return;
                size_t before=lines.size();
                if(line.id<=19)lines.push_back(signalRow(line.id,line.text,lang));
                else gear::append(lines,line,lang,actor);
                if(lines.size()>before && line.id>=20 && line.id<=25){
                    bool distant=line.id==25 && village::farStation(line.text,l.village.stationLimit);
                    if(distant)lines.back()+=translateNature(" · 距离偏远",lang);
                    if(distant || village::warning(line)){
                        villageWarnings.resize(lines.size());
                        villageWarnings.back()=1;
                    }
                }
                icons.resize(lines.size(),uint8_t(detailIcon(line.id,line.text)));
                if(villageCard)sections.resize(lines.size(),section);
            };
            if(villageCard){
                // Keep the short location, claim and work summaries above
                // potentially long offer lists. Preserve order within groups.
                sections.resize(lines.size(),0);
                auto group=[](ExtraLine const& line){
                    if(line.id==22 || line.id==23)return 1;
                    if(line.id==24 || line.id==25)return 2;
                    if(line.id==20){
                        auto mark=detailIcon(line.id,line.text);
                        return mark==36 || mark==37?2:3;
                    }
                    return line.id==21?4:5;
                };
                bool hasWork=false;
                for(int section=1;section<=5;++section){
                    for(auto const& line:p.extra.lines)if(group(line)==section){
                        hasWork|=line.id==20 && detailIcon(20,line.text)==38;append(line,uint8_t(section));
                    }
                    if(section==3 && needsRestock && !hasWork)append({20,"补货状态未同步"},3);
                }
            }else for(auto const& line:p.extra.lines)append(line,0);
            // Measure on content changes only. A long translated trade can widen
            // the panel without making every short list a double-width panel.
            columnWidth=152.f;
            for(size_t i=0;i<lines.size();++i){
                float pad=icons[i] || (i<marks.size() && marks[i]!=Mark::Plain)?28.f:16.f;
                columnWidth=std::max(columnWidth,std::min(320.f,pad+std::ceil(.9f*loc::width(lines[i]))));
            }
        }
        int v=p.extra.signal;
        if(v<0){
            auto const& r=p.machine.readout;
            if(r.kind==Meter::Dust)v=r.values[0];
            else if(r.kind==Meter::Compare)v=r.values[1];
            else if(r.kind==Meter::Rail)v=r.values[2];
            else if(p.machine.power.value>=0)v=p.machine.power.value;
        }
        bool waiting=interrupted && !entityTarget(p.target) && ((interrupted->size?p.slots.empty():v<0) ||
            (interrupted->size==5 && (interrupted->incoming || interrupted->outgoing) &&
             p.machine.readout.kind!=Meter::Transfer));
        bool resume=interrupted && (inventory || wire) && !waiting;
        // Require two adjacent live grids for the same verified block. A mob,
        // status packet or missing type breaks continuity, even at the same XYZ.
        bool drop=base=="dropper" || base=="dispenser";
        bool verified=live && !waiting && !p.mate &&
            ((wire && v>=0 && v<=15 && tools.on(12)) ||
             (inventory && ((base=="hopper" && p.slots.size()==5 && p.machine.readout.kind==Meter::Transfer) ||
              (drop && p.slots.size()==9))));
        bool sameDevice=verifiedDevice && verified && !isNew && !resume;
        verifiedDevice=verified;
        if(resume){
            trace={};trace.seen=t;trace.edges=interrupted->edges;trace.missed=true;
            ledger={};production={};
        }
        if(waiting || !l.machineDetails || !(tools.on(11) || tools.on(12))){
            if(trace.count || trace.edges || trace.reading || trace.missed)trace={};
            idleType.clear();
            v=-1;
        }else{
            if(frozen || v>15)v=-1;
            if(v>=0){
                auto id=idleDevice(p,base);
                if(id!=idleType){
                    if(!idleType.empty() && !id.empty())trace={};
                    idleType=id;
                }
            }
            if(v>=0 || trace.count || trace.edges || trace.reading)
                trace.push(v,t,tools.on(12),sameDevice,readingAt,p.pulses);
            if(clientOnly && !readingAt)trace.interval=-1;
        }
        // Optional charts keep their size while analog strength is in flight.
        bool rail=!frozen && detail && l.machineDetails && p.machine.readout.kind==Meter::Rail;
        bool detector=!frozen && detail && l.machineDetails && p.machine.readout.kind==Meter::Idle &&
                      (p.machine.icon=="minecraft:detector_rail" || (!p.extra.lines.empty() && p.extra.lines.front().id==18));
        bool chart=detail && (v>=0 || rail || detector || (!frozen && !waiting && trace.missed));
        plot=chart && tools.on(11);pulse=chart && tools.on(12);
        rate=detail && !frozen && tools.on(10) && l.machineDetails &&
             (p.machine.readout.kind==Meter::Transfer || p.machine.readout.kind==Meter::Cart);
        // Repainted snapshots must not bridge a network interruption.
        measured=verified?readingAt.value_or(t):t;
        if(rate && p.machine.readout.kind==Meter::Transfer && !p.pendingLoot && p.slots.size()==5)
            ledger.sample(p,measured,sameDevice);
        else if(ledger.active)ledger={};
        if(live && !waiting && tools.on(10) &&
           !entityTarget(p.target) && (drop || p.slots.size()==5 || p.slots.size()==27 || p.slots.size()==54))
            production.sample(p,measured,drop,sameDevice);
        else if(production.active)production={};
        if(resume){
            // The first fresh inventory and power value are the new baselines.
            // Never infer a transfer, a rising edge or a period through a blind interval.
            auto const& prior=*interrupted;
            if(production.active && (prior.in || prior.out)){
                production.begin=prior.begin;production.changed=prior.changed;
                production.in=prior.in;production.out=prior.out;
                production.estimated=prior.productionEstimated;
            }
            if(ledger.active && (prior.incoming || prior.outgoing)){
                ledger.start=prior.start;ledger.estimated=prior.estimated;
                ledger.incoming=prior.incoming;ledger.outgoing=prior.outgoing;
            }
            interrupted.reset();
        }
        // A conservative fallback also works in the settings preview which has
        // no viewport yet. fitDetails sizes live cards after the header is known.
        columns=1;wantedPage=requested;footerWidth=detail?columnWidth:0.f;
        pageSize=std::clamp(9-fixedRows(),4,8);
        page=requested=std::clamp(requested,0,std::max(0,(int(lines.size())-1)/pageSize));
    }
    int pageSize=8;
    int shown()const{return detail?std::clamp(int(lines.size())-page*pageSize,0,pageSize):0;}
    int textRows()const{return (shown()+columns-1)/columns;}
    int fixedRows()const{return compact+plot+2*pulse+rate+production.visible()+(ledger.active?2:0);}
    int rows()const{return fixedRows()+textRows()+(detail && int(lines.size())>pageSize);}
    void fitDetails(float w,float h,Layout const& l,Card const& base,int& requested){
        if(!detail || lines.empty() || !(base.frame.k>0))return;
        // The probe card includes the title, contents and one footer row.
        float scale=base.frame.k;
        float header=base.frame.h/scale-20.f;
        float allowedW=std::max(152.f,(w-6.f)/scale);
        float reserve=l.tools.on(36) && h>=180 && w>=190 ? 34.f : 5.f;
        int available=std::clamp(int(((h-reserve)/scale-header-8.f)/12.f)-fixedRows(),1,36);
        int n=int(lines.size());
        // Fill down, then across. Avoid splitting a short group across columns.
        int limit=std::clamp(int(allowedW/std::max(152.f,columnWidth*.78f)),1,3);
        columns=std::clamp((n+available-1)/available,1,limit);
        if(n>available*columns){
            available=std::max(1,available-1); // also show the page counter
        }
        pageSize=available*columns;
        page=requested=std::clamp(wantedPage,0,(n-1)/pageSize);
        footerWidth=std::min(allowedW,columnWidth*columns);
    }
    void collect(Preview const& p,bool stable){
        if(!target || !same(p) || (p.slots.empty() && !changes))return;
        if(!stable || changed){
            for(int i=0;i<int(p.slots.size()) && i<maxSlots;++i){
                auto const& s=p.slots[i];auto& v=slots[i];
                bool sameId=v.id==s.id && v.aux==s.aux;
                if(v.shown.to>=0 && (v.count!=s.count || (!sameId && s.count))){
                    v.diff=sameId || !s.count?int(s.count)-v.count:int(s.count);
                    v.changed=now;changes|=1ull<<i;
                }
                v.id=s.id;v.aux=s.aux;v.count=s.count;
                v.shown.step(s.count,now,sameId && enabled(flags,37));
            }
            changed=false;
        }
        for(auto m=changes;m;m&=m-1){
            int i=std::countr_zero(m);
            if(i>=int(p.slots.size()) || millis(now,slots[i].changed)>850)changes&=~(1ull<<i);
        }
    }
    template<class Canvas,class Rate>
    void footer(Canvas& c,Grid const& g,float height,float k,Rate const& flow,double fullness=-1)const{
        if(height<=0)return;
        float x=g.x+7*k,y=g.y+g.h+3*k,w=g.w-14*k;
        c.box(x,y,w,k,0x797e83);y+=3*k;c.flushFill();
        auto add=[&](std::string const& s,unsigned col=0x24343d){
            c.line(x,y,w,.9f*k,s,col);y+=12*k;
        };

        if(compact)add(loc::text("空",lang));
        if(production.visible())add(production.summary(fullness,lang),0x154953);
        if(ledger.active){ledger.draw(c,x,y,w,k,lang);y+=24*k;}
        if(rate){
            auto r=flow.tenths;
            auto s=loc::text(flow.cart?"净吸收估算":"传输估算",lang)+"  ";
            if(r<0)s+="—";
            else s+=std::to_string(6LL*r)+" / min    "+std::to_string(360LL*r)+" / h";
            add(s,0x154953);
        }
        auto left=x,top=y,fullWidth=w;
        int depth=textRows();
        float gutter=12*k,cell=(fullWidth-(columns-1)*gutter)/columns;
        if(columns>1 && depth){
            for(int j=1;j<columns && j*depth<shown();++j)
                c.box(left+j*(cell+gutter)-gutter*.5f,top,k,(depth*12-2)*k,0x888f90);
        }
        // Draw the group symbol at the first visible row of a group or column.
        // Batch the coloured marks before the text, sharing a single flush.
        for(int i=0;i<shown();++i){
            size_t idx=size_t(page*pageSize+i);
            bool split=idx<sections.size() && i%depth && sections[idx]!=sections[idx-1];
            if(split)c.box(left+(i/depth)*(cell+gutter),top+(i%depth*12-1.5f)*k,cell,k,0x888f90);
            if(idx>=icons.size() || !icons[idx] || (!split && i%depth && icons[idx]==icons[idx-1]))continue;
            paintDetail(icons[idx],left+(i/depth)*(cell+gutter),top+(i%depth)*12*k,k,
                        [&](auto... args){c.box(args...);});
        }
        c.flushFill();
        for(int i=0;i<shown();++i){
            x=left+(i/depth)*(cell+gutter);y=top+(i%depth)*12*k;w=cell;
            auto idx=size_t(page*pageSize+i);
            auto mark=idx<marks.size()?marks[idx]:Mark::Plain;
            if(mark==Mark::Plain){
                if(idx<icons.size() && icons[idx]){auto pad=std::min(12.f*k,w*.25f);x+=pad;w-=pad;}
                unsigned ink=0x24343d;
                if(idx<sections.size()){
                    if(sections[idx]==1)ink=0x254563;
                    else if(sections[idx]==3)ink=0x613617;
                    else if(sections[idx]==4)ink=0x155437;
                }
                if(idx<villageWarnings.size() && villageWarnings[idx])ink=0x9b2015;
                add(lines[idx],ink);continue;
            }
            auto col=mark==Mark::Spawn?0x155d33u:mark==Mark::Despawn?0x843922u:
                     mark==Mark::Link?0x70501eu:0x263943u;
            auto dot=[&](int dx,int dy,int a,int b){c.box(x+dx*k,y+dy*k,a*k,b*k,col);};
            if(mark==Mark::Spawn){
                dot(4,4,1,5);dot(0,2,3,2);dot(2,4,2,1);dot(6,1,3,2);dot(5,3,2,1);dot(2,9,5,1);
            }else if(mark==Mark::Despawn){
                dot(0,2,2,6);dot(2,1,4,1);dot(2,8,4,1);dot(4,4,5,2);dot(8,1,1,1);dot(8,8,1,1);
            }else if(mark==Mark::Link){
                dot(1,2,7,4);dot(2,1,5,1);dot(2,6,5,1);dot(3,7,3,1);dot(4,8,1,2);
                c.box(x+3*k,y+3*k,3*k,2*k,0xffdb87);
            }else dot(6,4,2,2);
            c.flushFill();
            auto pad=std::min(12.f*k,w*.25f);
            c.line(x+pad,y,w-pad,.9f*k,lines[idx],col);y+=12*k;
        }
        x=left;y=top+depth*12*k;w=fullWidth;
        if(detail && int(lines.size())>pageSize){
            constexpr loc::Phrase preview{"","预览","Preview","プレビュー","미리 보기","Xem trước"};
            add(std::string(pagingActive?"> ":"")+std::string(preview.get(lang))+"  "+
                std::to_string(page+1)+" / "+std::to_string((lines.size()+pageSize-1)/pageSize),0x274879);
        }
        if(pulse){
            add(trace.label(lang,units));
            add(trace.observed(lang),trace.missed?0x873918:0x154953);
        }
        if(plot){
            c.box(x,y,w,10*k,0x393539);
            float dx=w/40;
            for(int i=0;i<trace.count;++i){
                float h=k*(1+trace.samples[(trace.pos+39-i)%40]*.55f);
                c.box(x+(39-i)*dx,y+10*k-h,dx,h,h>k?0xff654d:0x98716c);
            }
        }
    }
};
// A filtered mob has no card and may never receive an owner snapshot. Clear
// the entire HUD as usual, retaining only the same bounded device totals as
// a visible mob. Repeated hidden frames do not renew the capture timestamp.
template<class View>
inline bool filteredBlocker(View& hud,Target actor,std::string_view type,Layout const& l,
                            Clock::time_point now,bool expanded,bool unavailable=false){
    if(!entityTarget(actor) || (!unavailable && l.filters.allows(type,true)))return false;
    auto& d=hud.dashboard;
    bool live=l.machineDetails && (expanded || !l.tools.on(41)) &&
              !((d.flags^l.tools.flags)&(bit(10)|bit(12)));
    d.watchDevice(Preview{actor},type,now,live);
    auto totals=std::move(d.interrupted);
    hud.clear();
    if(totals){
        d.flags=l.tools.flags;
        d.interrupted=std::move(totals);
    }
    return true;
}
// Prefer the saved position. If another visible panel covers it, try the
// nearest free edge. No repeated feedback from the previous preview frame.
inline void avoidPanels(Card& c,float w,float h,std::array<std::array<float,4>,6> const& cards){
    auto& g=c.frame;
    if(g.w<=0 || g.h<=0 || g.w+4>w || g.h+4>h)return;
    constexpr float gap=3;
    auto score=[&](float x,float y){
        float area=0;
        auto add=[&](float l,float r,float top,float bottom){
            area+=std::max(0.f,std::min(x+g.w,r)-std::max(x,l))*std::max(0.f,std::min(y+g.h,bottom)-std::max(y,top));
        };
        for(auto const& b:cards)if(b[1]>b[0] && b[3]>b[2])add(b[0]-gap,b[1]+gap,b[2]-gap,b[3]+gap);
        add(w*.5f-101,w*.5f+101,h-32,h);
        return area;
    };
    float overlap=score(g.x,g.y);
    if(!overlap)return;
    float bestX=g.x,bestY=g.y,cost=0;
    auto consider=[&](float x,float y){
        x=std::clamp(x,2.f,w-g.w-2);y=std::clamp(y,2.f,h-g.h-2);
        float test=score(x,y),move=(x-g.x)*(x-g.x)+(y-g.y)*(y-g.y);
        if(test<overlap || (test==overlap && move<cost)){
            overlap=test;cost=move;bestX=x;bestY=y;
        }
    };
    for(auto const& b:cards)if(b[1]>b[0] && b[3]>b[2]){
        consider(b[1]+gap,g.y);consider(b[0]-gap-g.w,g.y);
        consider(g.x,b[3]+gap);consider(g.x,b[2]-gap-g.h);
        consider(b[1]+gap,h-g.h-32);consider(b[1]+gap,2);
    }
    float dx=bestX-g.x,dy=bestY-g.y;
    g.x=bestX;g.y=bestY;c.content.x+=dx;c.content.y+=dy;
    c.detailTop+=dy;c.meterTop+=dy;c.healthTop+=dy;c.villageTop+=dy;
}
inline void placeAboveHud(Card& c,float w,float h,bool reserve){
    if(!reserve || h<135 || w<190)return;
    auto& f=c.frame;float old=f.y;
    if(f.x<w*.5f+101 && f.x+f.w>w*.5f-101 && f.y+f.h>h-32)f.y=std::max(2.f,h-32-f.h);
    if(f.x<w*.38f && f.y<26 && f.h+60<h)f.y=26;
    float dy=f.y-old;
    c.content.y+=dy;c.detailTop+=dy;c.meterTop+=dy;c.healthTop+=dy;c.villageTop+=dy;
}
}

#pragma once
#include "Panel.h"
#include "DevicePanel.h"
#include "CurePanel.h"
#include <memory>

namespace peek {
inline bool storageGrid(std::string_view id,bool actor){
    auto key=types::key(id,actor);
    return key=="chest" || key=="trapped_chest" || key=="ender_chest" || key=="barrel" ||
        key=="shulker_box" || key=="copper_chest" || key=="hopper" || key=="dispenser" ||
        key=="dropper" || key=="chest_boat" || key=="chest_raft" || key=="chest_minecart" || key=="hopper_minecart";
}
inline bool sameStack(Slot const& a,Slot const& b){
    // Unstackable items can have different hidden attributes. Do not merge
    // maps, equipment, books or filled containers merely because the IDs match.
    return a.id==b.id && a.aux==b.aux && !a.foil && !b.foil && !a.detailed() && !b.detailed()
        && a.maxStack!=1 && b.maxStack!=1 && !nestedLimit(a.id)
        && a.id.find("filled_map")==std::string::npos && !a.id.ends_with("_book");
}
// Read-only summary of ordinary stackable items, never the contents of
// containers or distinct named/enchanted items with the same registry id.
struct StackMatches {
    uint64_t mask{};
    int count{};
    static StackMatches find(Preview const& p,int slot){
        if(slot<0 || size_t(slot)>=p.slots.size() || p.slots.size()>maxSlots)return {};
        auto const& s=p.slots[slot];
        if(!s.count || s.deferred || s.id.empty() || s.id=="containerpeek:unknown" || !sameStack(s,s))return {};
        StackMatches m;
        for(size_t i=0;i<p.slots.size();++i){
            auto const& item=p.slots[i];
            if(!item.count || item.deferred || !sameStack(s,item))continue;
            if(s.maxStack && item.maxStack && s.maxStack!=item.maxStack)continue;
            m.mask|=uint64_t{1}<<i;
            m.count+=item.count;
        }
        return std::popcount(m.mask)>1?m:StackMatches{};
    }
};
inline std::string lastSeenLabel(int elapsed,loc::Lang language){
    if(elapsed<0)return loc::text("上次查看",language);
    bool minutes=elapsed>=60;
    auto n=std::to_string(minutes?elapsed/60:elapsed);
    switch(language){
    case loc::Lang::English:return "Seen "+n+(minutes?"m ago":"s ago");
    case loc::Lang::Japanese:return n+(minutes?"分前の記録":"秒前の記録");
    case loc::Lang::Korean:return n+(minutes?"분 전 기록":"초 전 기록");
    case loc::Lang::Vietnamese:return "Đã xem "+n+(minutes?" phút trước":" giây trước");
    default:return n+(minutes?" 分钟前查看":" 秒前查看");
    }
}
// Playback timestamps use the recording timeline, including after seeking.
inline std::string recordingClock(int64_t seconds){
    if(seconds<0)return {};
    auto pair=[](int64_t n){return (n<10?"0":"")+std::to_string(n);};
    return (seconds>=3600?pair(seconds/3600)+":":"")+pair(seconds/60%60)+":"+pair(seconds%60);
}
// Stable ordering within each family preserves the user's slot order.
inline unsigned itemFamily(std::string_view id){
    auto key=types::base(id);
    auto contains=[&](auto word){return key.find(word)!=key.npos;};
    if(nestedLimit(id))return 0;
    for(auto s:{"sword","_axe","pickaxe","shovel","_hoe","bow","helmet","boots","chestplate","leggings","elytra","shield","trident","mace","shears","fishing_rod"})if(contains(s))return 1;
    for(auto s:{"bread","apple","carrot","potato","porkchop","beef","chicken","salmon","cod","potion","berries","melon","wheat","seeds","cookie","cake","stew"})if(contains(s))return 2;
    for(auto s:{"redstone","hopper","comparator","repeater","piston","lever","rail","observer","dropper","dispenser","crafter","target"})if(contains(s))return 3;
    for(auto s:{"log","wood","stone","brick","dirt","planks","sand","block","ore","glass","wool","slab","stairs","concrete"})if(contains(s))return 4;
    return 5;
}
inline int boxBadge(Slot const& s){
    if(!s.id.ends_with("shulker_box"))return -1;
    if(s.deferred)return s.outerUsage>=0 && s.outerUsage<=27?s.outerUsage:-1;
    unsigned bits=0;
    for(auto const& v:s.contents)if(v.index<27 && v.count)bits|=1u<<v.index;
    return std::popcount(bits);
}
struct Plan {
    std::array<int,maxSlots> index{},counts{};
    int mode{},used{},occupied{},size{};
    bool meter=false,signal=false,saddleChest=false,core=false,storage=false;
    void build(Preview const& p,std::string_view id,Layout const& l){
        mode=used=occupied=0;
        size=int(p.slots.size());
        saddleChest=saddleChestFor(p,id);
        core=size==1 && entityTarget(p.target) && types::base(id)=="sulfur_cube";
        storage=size>1 && !p.pendingLoot && !p.info && !p.furnace && storageGrid(id,entityTarget(p.target));
        meter=storage && l.capacity;
        signal=meter && types::base(id)!="ender_chest";
        if(storage)mode=std::clamp(l.viewMode,0,2);
        if(!storage)return;
        for(int i=0;i<size;++i){
            auto& s=p.slots[i];
            if(s.count)++occupied;
            if(!mode || !s.count)continue;
            int j=0;
            if(mode==2)while(j<used && !sameStack(s,p.slots[index[j]]))++j;
            else j=used;
            if(j==used){index[j]=i;counts[j]=0;++used;}
            counts[j]+=int(s.count);
        }
        if(mode==2){
            std::array<unsigned,maxSlots> keys{};
            std::array<unsigned,6> order{};unsigned families=0;
            for(int j=0;j<used;++j){
                auto f=itemFamily(p.slots[index[j]].id);
                if(!order[f])order[f]=++families;
                keys[j]=order[f];
                for(int k=j;k && keys[k]<keys[k-1];--k){
                    std::swap(keys[k],keys[k-1]);std::swap(index[k],index[k-1]);std::swap(counts[k],counts[k-1]);
                }
            }
        }
    }
};
struct PlanCache {
    std::weak_ptr<Preview const> source;
    int mode=-1;
    bool meter=false;
    std::string type;
    Plan value;
    Plan const& get(Preview const& p,std::string_view id,Layout const& l,std::shared_ptr<Preview const> const& stable){
        if(!stable || stable.get()!=&p || source.lock()!=stable || mode!=l.viewMode || meter!=l.capacity || type!=id){
            value.build(p,id,l);
            mode=l.viewMode;meter=l.capacity;
            if(stable.get()==&p){source=stable;type=id;}else source.reset();
        }
        return value;
    }
};
struct Capacity {
    float ratio{};
    int output=-1;
    unsigned color()const{return ratio>=.99999f?0xe75540:ratio>=.75f?0xf6b439:0x65bc53;}
};
template<class StackLimit>
inline Capacity fullness(Preview const& p,Plan const& plan,StackLimit limit){
    if(!plan.size)return {};
    double total=0;bool known=true;
    for(int i=0;i<plan.size;++i){
        auto const& s=p.slots[i];
        if(!s.count)continue;
        int n=s.maxStack?int(s.maxStack):limit(i);
        if(n<1){known=false;break;}
        total+=std::min(1.,double(s.count)/n);
    }
    auto ratio=(known?total:plan.occupied)/plan.size;
    return {float(ratio),known && plan.signal?(plan.occupied?1+int(std::floor(14*ratio+1.e-8)):0):-1};
}
// A transition owns only geometry. Item stacks, titles, hover indices and
// block pointers always come from the current preview.
struct WellShape {
    Grid grid{};
    int count{};
    bool furnace=false,packed=false;
    Cell at(int i)const{
        if(!packed)return slotCell(grid,i,furnace);
        auto const& g=grid;
        return {g.x+(g.w-g.columns*18*g.k)*.5f+(i%g.columns)*18*g.k,
                g.y+g.head+(4+(i/g.columns)*18)*g.k,18*g.k};
    }
    bool regular()const{return !furnace && grid.columns>0 && count>1 && count==grid.columns*grid.rows;}
};
struct WellFlow {
    WellShape origin{};
    float progress=1.f;
    // Screen space lower boundary of a grid opening from its top edge.
    float bottom=0;
    int rows=0;
    bool folding()const{return progress<1.f && origin.count && !rows;}
    Cell fold(int i,WellShape const& target,Grid const& shell)const{
        Cell a=origin.at(i);
        float x=shell.x+.5f*shell.w,y=shell.y+(shell.h+shell.head)*.5f;
        if(target.count){
            // Map a whole column/row to the nearest destination well.
            // A beacon's off-centre payment slot uses its actual position.
            int j=0;
            if(target.count>1 && origin.regular() && target.regular()){
                int col=((2*(i%origin.grid.columns)+1)*target.grid.columns)/(2*origin.grid.columns);
                int row=((2*(i/origin.grid.columns)+1)*target.grid.rows)/(2*origin.grid.rows);
                j=row*target.grid.columns+col;
            }else j=i*target.count/origin.count;
            auto b=target.at(j);
            x=b.x+.5f*b.size;y=b.y+.5f*b.size;
        }
        float d=a.size*(1-progress);
        return {std::lerp(a.x+a.size*.5f,x,progress)-d*.5f,
                std::lerp(a.y+a.size*.5f,y,progress)-d*.5f,d};
    }
};
struct Card {
    Grid frame{},content{};
    bool meter=false,details=false,standalone=false;
    std::optional<BlockInfo> animalAge;
    int mode=0;
    float detailTop=0,meterTop=0,villageTop=0;
    int villageRows=0,historySeconds=-1;
    bool recordingView=false,syncedInventory=false;
    int64_t recordingSeconds=-1;
    village::Info const* tracking=nullptr; // Frame-local, never part of the plan cache.
    std::optional<Grid> backdrop;
    std::optional<Health> health;
    float healthTop=0,extraHeight=0;
    float change=1.f,entryScale=1.f;
    int wellCount=0;
    bool furnaceWells=false;
    WellFlow flow{};
    WellShape wells()const{return {content,wellCount,furnaceWells,mode==1};}
    bool freshBlock=false,whole=false,core=false;
    Grid const& shell()const{return backdrop?*backdrop:frame;}
    // The target layout keeps its normal cell pitch. Only the currently
    // revealed part is drawable and interactive during growth.
    bool revealing()const{
        return backdrop && (frame.w>backdrop->w+.001f || frame.h>backdrop->h+.001f);
    }
    bool visible(Pointer point)const{
        if(!revealing())return true;
        auto const& b=*backdrop;
        float inset=3*b.k;
        return point.x>=b.x+inset && point.x<b.x+b.w-inset &&
               point.y>=b.y+inset && point.y<b.y+b.h-inset;
    }
    bool showsCell(Cell c)const{
        if(flow.rows && c.y+c.size>flow.bottom+.001f)return false;
        if(!revealing())return true;
        auto const& b=*backdrop;
        float inset=3*b.k;
        return c.x>=b.x+inset && c.x+c.size<=b.x+b.w-inset &&
               c.y>=b.y+inset && c.y+c.size<=b.y+b.h-inset;
    }
    Cell entry(int i)const{
        auto const& g=content;
        if(mode==2){
            int col=i/g.rows,row=i%g.rows;
            return {g.x+(4+col*122)*g.k,g.y+g.head+(4+row*18)*g.k,18*g.k};
        }
        return {g.x+(g.w-g.columns*18*g.k)*.5f+(i%g.columns)*18*g.k,
                g.y+g.head+(4+(i/g.columns)*18)*g.k,18*g.k};
    }
    int hit(Plan const& p,Pointer point)const{
        if(!visible(point))return -1;
        for(int i=0;i<p.used;++i){
            auto a=entry(i);
            if(point.x>=a.x && point.x<a.x+(mode==2?119*content.k:a.size) &&
               point.y>=a.y && point.y<a.y+a.size && showsCell(a))return p.index[i];
        }
        return -1;
    }
};
// Geometry and timing only. No previous slot participates in hit testing.
struct PanelMotion {
    std::array<int,3> durations{108,116,105};
    bool customized=false;
    float duration(int step)const{
        return std::max(.0001f,customized?float(durations[step])*.001f:
            (step?(mode==2?.204f:.116f):(mode==2?.172f:.108f)));
    }
    Grid from{},dest{},shown{};
    WellShape previous{},destination{};
    Grid lastEntrance{},lastEntryGrid{};
    // When opening reverses, continue at the fractional edge already shown.
    float visibleRows=0,startRows=0;
    Clock::time_point started{},seen{},switched{};
    std::optional<Target> lastBlock,otherHalf;
    Clock::time_point opened{},measured{};
    std::optional<Clock::time_point> firstRead;
    bool deferPartial(Clock::time_point now){
        if(shown.w)return false;
        if(!firstRead || now<*firstRead)firstRead=now;
        return now-*firstRead<std::chrono::milliseconds(75);
    }
    Meter deviceKind=Meter::Idle;
    bool blending=false,entering=false,crossing=false;
    float width{},height{};
    int mode=0;
    // On a new hit the client knows the block state immediately. The owner
    // supplies light, fertilization, lock and circuit readings later. Size
    // the panel before viewport fitting, without inventing any of the values.
    struct Rows {int footer{},device{};};
    std::optional<Target> awaiting;
    Clock::time_point requested{};
    Rows blockRows(Preview const& p,std::string_view id,Layout const& l,int rows,
                   bool detail,bool partial,bool live,Clock::time_point now){
        Rows result{rows};
        if(!live || !detail || p.pendingLoot || p.resident || entityTarget(p.target)){
            awaiting.reset();return result;
        }
        auto const& tools=l.tools;
        // A brief secondary line (fuel warning, moving blocks, ripe honey)
        // uses the same space when the condition clears. Never enable a
        // footer just because an option is on: require an actual reading.
        if(rows && !p.extra.lines.empty()){
            int tool=p.extra.lines.front().id;
            if(tools.on(tool) && ((tool>=14 && tool<=17) || tool==34)){
                int occupied=int(std::count_if(p.extra.lines.begin(),p.extra.lines.end(),
                    [tool](auto const& line){return line.id==tool;}));
                result.footer+=std::max(0,(tool==34?3:2)-occupied);
            }
        }
        if(!partial){
            awaiting.reset();
            if(l.machineDetails && p.machine.readout.kind==Meter::Heat)result.device=2;
            return result;
        }
        if(awaiting!=p.target || now<requested){awaiting=p.target;requested=now;}
        // A legacy host may send inventories but no optional readings. A
        // repeated local sample must not postpone this deadline.
        if(now-requested>=std::chrono::milliseconds(155))return result;
        int footer=0;
        if(p.info && p.info->plant() && l.showProgress){
            auto key=types::key(id);
            bool stem=key=="pumpkin_stem" || key=="melon_stem";
            bool top=key=="reeds" || key=="bamboo" || key=="kelp" || key=="cactus" || key=="sapling";
            bool field=stem || key=="wheat" || key=="carrots" || key=="potatoes" ||
                       key=="beetroot" || key=="torchflower_crop" || key=="pitcher_crop";
            auto i=types::lookup(key);
            if(tools.on(31))footer+=1+int(top || stem);
            if(tools.on(33))++footer;
            if(tools.on(32) && field)footer+=2;
            if(tools.on(35) && i<types::count && types::cropPlant(types::all[i]))++footer;
        }else if(l.machineDetails){
            int charts=int(tools.on(11))+2*int(tools.on(12));
            switch(p.machine.readout.kind){
            case Meter::Idle:
                if(p.machine.power.side!=Connector::None){
                    auto key=types::key(id);
                    footer=charts;
                    if((key=="observer" && tools.on(15)) ||
                       ((key=="piston" || key=="sticky_piston") && tools.on(14)))footer+=2;
                }
                break;
            case Meter::Repeat:result.device=3;footer=charts;break;
            case Meter::Compare:
                result.device=2;
                footer=int(tools.on(13))+charts;
                break;
            case Meter::Bees:
                result.device=2;
                if(l.showProgress && tools.on(34))footer=3;
                break;
            case Meter::Spawn:result.device=2;break;
            default:break;
            }
        }
        result.footer=std::max(footer,result.footer);
        return result;
    }
    static bool equal(Grid const& a,Grid const& b){
        return a.x==b.x && a.y==b.y && a.w==b.w && a.h==b.h && a.k==b.k;
    }
    bool waiting(Clock::time_point now)const{
        return mode && shown.w>0 && now>=seen && now-seen<std::chrono::milliseconds(customized?durations[2]:105);
    }
    // An in-flight inventory read is not a dismissal. Retaining a complete
    // draw for one acquisition interval is independent of cosmetic animation.
    bool canReplay(Clock::time_point now,int speed,float w,float h,int dim,bool pending)const{
        if(!shown.w || width!=w || height!=h || !lastBlock || lastBlock->dim!=dim || now<seen)return false;
        // A missed ray between narrow stems is also a sampling gap when
        // animation is disabled or frame pacing changes the speed mid-sweep.
        if(!pending)return now-seen<std::chrono::milliseconds(customized?durations[2]:speed?105:75);
        return now-seen<std::chrono::milliseconds(customized?durations[2]:155);
    }
    bool bridge(Clock::time_point now,int speed,float w,float h,int dim){
        if(!shown.w)return false;
        if(speed==mode && waiting(now) && canReplay(now,speed,w,h,dim,false))
            return true; // A miss must never extend the deadline.
        *this={};
        return false;
    }
    float zoom(Clock::time_point now)const{
        if(!entering || (customized && durations[0]==0))return 1.f;
        auto t=std::clamp(std::chrono::duration<float>(now-opened).count()/duration(0),0.f,1.f);
        return 1.f-.32f*(1.f-t)*(1.f-t)*(1.f-t);
    }
    // A client block-state sample can lack slots, lock state or circuit
    // details. Keep only the last measured outline, never the missing values.
    void reserve(Card& card,Meter kind,bool partial,Clock::time_point now){
        if(kind==Meter::Idle || !card.details || card.villageRows || card.health || card.extraHeight>0){
            deviceKind=Meter::Idle;return;
        }
        if(!partial){
            deviceKind=kind;measured=now;return;
        }
        if(deviceKind!=kind || !card.standalone || now<measured ||
           now-measured>=std::chrono::milliseconds(105)){
            deviceKind=Meter::Idle;return;
        }
        auto& f=card.frame;
        if(f.h/f.k>=dest.h/dest.k || f.w/f.k>dest.w/dest.k+.001f)return;
        // This is a non-interactive, status-only card. The header and
        // currently known readouts fit at their normal pitch in this space.
        float top=(card.detailTop-f.y)/f.k;
        f={dest.x,dest.y,dest.w,dest.h,dest.k,0,0,f.head>0?18*dest.k:0.f};
        card.content=f;
        card.detailTop=f.y+top*f.k;
    }
    void move(Card& card,int speed,float w,float h,Clock::time_point now,
              std::optional<Target> target={},std::optional<Target> mate={},
              Meter kind=Meter::Idle,bool partial=false,Card* raw=nullptr){
        firstRead.reset();card.change=card.entryScale=1.f;card.flow={};card.freshBlock=false;card.backdrop.reset();
        if(target && entityTarget(*target))target.reset();
        // A paired chest is one selection, even across its seam.
        bool next=lastBlock && target && target->dim==lastBlock->dim &&
                  target!=lastBlock && target!=otherHalf && mate!=lastBlock && (!mate || mate!=otherHalf);
        bool dimensionChange=target && lastBlock && target->dim!=lastBlock->dim;
        if(!target || !lastBlock || dimensionChange)blending=false;
        lastBlock=target;otherHalf=target?mate:std::nullopt;
        if(!speed || mode!=speed || width!=w || height!=h || dimensionChange || now<seen)
            deviceKind=Meter::Idle;
        reserve(card,kind,partial,now);
        if(raw){*raw=card;raw->tracking=nullptr;}
        auto const goal=card.frame;
        // Only an actual dismissal starts an entrance. A long render frame
        // or a late network packet does not mean the player looked away.
        bool first=!shown.w || now<seen || dimensionChange;
        if(first || !speed || mode!=speed || width!=w || height!=h){
            crossing=blending=false;from=dest=shown=goal;mode=speed;width=w;height=h;seen=started=now;
            previous={};destination=card.wells();
            visibleRows=destination.regular()?float(destination.grid.rows):0;startRows=0;
            entering=first && speed;opened=now;applyEntrance(card,now);return;
        }
        seen=now;
        if(entering && (goal.w!=dest.w || goal.h!=dest.h)){
            // A quick retarget can interrupt the very first zoom. Continue
            // from the actual pixels on screen, not the full logical size.
            entering=false;
            if(now-opened<std::chrono::duration<float>(duration(0))){
                shown=dest=lastEntrance;
                destination.grid=lastEntryGrid;
            }
        }
        if(next){
            // A new target with the same dimensions only swaps data. If the
            // current resize is still travelling there, keep its original clock.
            bool different=dest.w!=goal.w || dest.h!=goal.h;
            if(different){
                entering=false;
                blending=card.freshBlock=shown.w!=goal.w || shown.h!=goal.h;
                if(blending)switched=now;
            }
        }
        if(!equal(dest,goal)){
            // If an intermediate target never made it past the short
            // look-ahead, keep the last geometry that actually appeared.
            if(equal(shown,dest) || !equal(shown,from))previous=destination;
            crossing=next && equal(shown,dest);
            startRows=visibleRows;
            from=shown;dest=goal;started=now;
        }
        destination=card.wells();
        advance(card,now);
    }
    // Re-evaluate a pristine target layout, even over a ray miss. This never
    // touches 'seen', input, selection or a title's one-shot transition.
    void applyEntrance(Card& card,Clock::time_point now){
        if(!entering)return;
        float q=card.entryScale=zoom(now);
        if(q>=1.f){entering=false;return;}
        // Work on this frame's geometry only. The logical layout, replay
        // sample and resize destination always retain their native pitch.
        auto const& s=card.shell();
        float cx=s.x+s.w*.5f,cy=s.y+s.h*.5f;
        auto scale=[&](Grid& g){
            g.x=cx+(g.x-cx)*q;g.y=cy+(g.y-cy)*q;
            g.w*=q;g.h*=q;g.k*=q;g.head*=q;
        };
        scale(card.frame);scale(card.content);
        lastEntrance=card.frame;lastEntryGrid=card.content;
        if(card.backdrop)scale(*card.backdrop);
        for(float* y:{&card.detailTop,&card.villageTop,&card.meterTop,&card.healthTop})*y=cy+(*y-cy)*q;
        card.extraHeight*=q;
    }
    void advance(Card& card,Clock::time_point now){
        advanceResize(card,now);
        auto wells=card.wells();
        visibleRows=card.flow.rows && wells.regular()?
            std::clamp((card.flow.bottom-wells.at(0).y)/(18*card.content.k),0.f,float(card.flow.rows)):
            wells.regular()?float(wells.grid.rows):0.f;
        applyEntrance(card,now);
    }
    void advanceResize(Card& card,Clock::time_point now){
        if(customized && durations[1]==0){blending=false;shown=dest;card.change=1.f;return;}
        if(blending){
            float a=std::clamp(std::chrono::duration<float>(now-switched).count()/duration(1),0.f,1.f);
            card.change=a*a*(3.f-2.f*a);
            if(a>=1.f)blending=false;
        }
        if(equal(shown,dest))return;
        // Ignore a one-frame intermediate size while sweeping over a third
        // block. Data updates immediately. Do not delay a running resize.
        float lead=crossing?std::min(.020f,.3f*duration(1)):0.f;
        float t=(std::chrono::duration<float>(now-started).count()-lead)/(duration(1)-lead);
        if(t>=1){shown=dest;return;}
        t=std::max(t,0.f);
        float s=mode==2?t*t*(3-2*t):1-(1-t)*(1-t)*(1-t);
        auto tween=[s](float x,float y){return std::lerp(x,y,s);};
        shown=dest;
        shown.x=tween(from.x,dest.x);shown.y=tween(from.y,dest.y);
        shown.w=tween(from.w,dest.w);shown.h=tween(from.h,dest.h);shown.k=tween(from.k,dest.k);
        // Animate the shell once. Never squeeze all 54 slots into a short
        // panel and then enlarge them again. Only a genuine change of GUI
        // scale (e.g. a screen-limited layout) changes the size of a slot.
        float q=shown.k/dest.k;
        // A creature is a single composition. Keep status, food, HP and
        // equipment together instead of cropping the lower rows for a frame.
        if(card.whole)q=std::min({q,shown.w/dest.w,shown.h/dest.h});
        float left=shown.x+std::max(0.f,shown.w-q*dest.w)*.5f,top=shown.y;
        if(card.whole)top+=std::max(0.f,shown.h-q*dest.h)*.5f;
        auto transform=[&](Grid& g){
            g.x=left+q*(g.x-dest.x);g.y=top+q*(g.y-dest.y);
            g.w*=q;g.h*=q;g.k*=q;g.head*=q;
        };
        transform(card.frame);transform(card.content);card.extraHeight*=q;
        for(float* y:{&card.detailTop,&card.villageTop,&card.meterTop,&card.healthTop})*y=top+q*(*y-dest.y);
        card.backdrop=shown;
        if(card.whole || !previous.count || (from.w==dest.w && from.h==dest.h))return;
        auto goal=card.wells();
        if(!previous.packed && !goal.packed && previous.regular() && goal.regular() &&
           previous.grid.columns==goal.grid.columns &&
           previous.grid.rows!=goal.grid.rows){
            // Keep the common rows at native pitch. The visible edge advances
            // continuously, including the fraction of a row currently opening.
            auto& flow=card.flow;
            flow.rows=std::max(previous.grid.rows,goal.grid.rows);
            float pitch=18*card.content.k;
            float start=goal.at(0).y;
            float end=start+pitch*goal.grid.rows;
            float rows=std::lerp(startRows>0?startRows:float(previous.grid.rows),float(goal.grid.rows),s);
            flow.bottom=std::min(start+pitch*rows,shown.y+shown.h-4*shown.k);
            float shift=flow.bottom-end;
            for(float* y:{&card.detailTop,&card.villageTop,&card.meterTop,&card.healthTop})*y+=shift;
        }else if(previous.count!=goal.count || previous.furnace!=goal.furnace ||
                 previous.grid.columns!=goal.grid.columns){
            card.flow.origin=previous;card.flow.progress=s;
        }
    }
};
inline Card cardFor(Preview const& p,float w,float h,Layout const& l,Plan const& plan,bool showSite=true,std::optional<Health> hp={},int extraRows=0,std::optional<BlockInfo> observedAge={},int reservedDeviceRows=0,float extraWidth=0.f){
    Card card;
    if(entityTarget(p.target) && hp && hp->valid())card.health=hp;
    card.mode=plan.mode;card.meter=plan.meter;card.core=plan.core;
    card.whole=entityTarget(p.target) && (p.resident || card.health || p.localAge || observedAge || (p.info && p.info->animal()));
    card.wellCount=p.pendingLoot || plan.mode==2?0:plan.mode?plan.used:int(p.slots.size());
    card.furnaceWells=p.furnace.has_value();
    bool animal=p.info && p.info->animal();
    if(l.showProgress && !p.resident && !p.pendingLoot && entityTarget(p.target)){
        auto age=animal?p.info:p.localAge?p.localAge:observedAge;
        if(age && age->animal())card.animalAge=age;
    }
    // An animal always has one status row. For a mount it lives beneath
    // the equipment grid, independent of both the title and health bar.
    card.details=!animal && (card.animalAge.has_value() ||
        (l.machineDetails && p.machine.readout.kind!=Meter::Breed && !p.machine.summary.empty()));
    card.standalone=p.slots.empty() && !p.info;
    if(p.resident && showSite)
        card.villageRows=p.resident->rows();
    if(!extraRows && !card.health && !card.mode && !card.meter && !card.details && !card.standalone && !card.villageRows){
        card.frame=card.content=panelFor(p,w,h,l,plan.saddleChest);
        return card;
    }
    Layout base=l;base.scale=1;
    auto g=panelFor(p,4096,4096,base,plan.saddleChest);
    if(card.standalone){
        g.head=l.showHeader?18.f:0.f;
        g.w=128;g.h=g.head+2;g.rows=g.columns=0;
    }else if(card.mode){
        g.head=l.showHeader?17.f:0.f;
        if(card.mode==2){
            g.columns=std::clamp((plan.used+11)/12,1,4);
            g.rows=std::max(1,(plan.used+g.columns-1)/g.columns);
            g.w=8+122.f*g.columns;
        }else{
            g.columns=std::clamp(plan.used,1,9);
            g.rows=std::max(1,(plan.used+8)/9);
            g.w=std::max(l.showHeader?82.f:26.f,8+18.f*g.columns);
        }
        g.h=g.head+8+18*g.rows;
    }
    float fw=std::max(g.w,card.animalAge?144.f:card.details?132.f:card.meter?114.f:0.f);
    float extra=0;
    if(card.details){
        int count=card.animalAge?1:std::max(reservedDeviceRows,device::rows(p.machine,device::Flow::Unknown,l.tools.on(18)).count);
        if(!count)card.details=false;
        else extra=22.f+device::stride*(count-1);
    }
    float beforeVillage=g.h+extra;
    if(card.villageRows){
        fw=std::max(fw,p.resident->patient()?172.f:card.villageRows>1?156.f:114.f);
        extra+=22.f+device::stride*(card.villageRows-1);
        if(p.resident->transforming() || p.resident->state==village::State::Curing)extra+=7.f;
    }
    if(card.health)fw=std::max(fw,118.f);
    float footer=extraRows?std::clamp(extraRows,0,48)*12.f+8.f:0.f;
    if(extraRows)fw=std::max({fw,152.f,extraWidth});
    float fh=g.h+extra+footer+(card.meter?18.f:0.f)+(card.health?16.f:0.f);
    float k=std::min({std::clamp(l.scale,.35f,1.5f),(w-4)/fw,(h-4)/fh});
    auto place=[](float target,float size,float max){return std::clamp(std::round(target),2.f,std::max(2.f,max-size-2));};
    float x=place(w*l.x+l.dx-fw*k*l.pivotX,fw*k,w),y=place(h*l.y+l.dy-fh*k*l.pivotY,fh*k,h);
    card.frame={x,y,fw*k,fh*k,k,g.columns,g.rows,g.head*k,g.focusBottle,g.saddleChest};
    card.content={x+(fw-g.w)*k*.5f,y,g.w*k,g.h*k,k,g.columns,g.rows,g.head*k,g.focusBottle,g.saddleChest};
    // An absorbed block has a real hoverable slot in its own right gutter.
    if(card.core){card.content.x=x+(fw-g.w)*k;card.content.y=y+(fh-g.h)*k;}
    card.detailTop=y+(g.h+4.f)*k;
    card.villageTop=y+(beforeVillage+4.f)*k;
    card.meterTop=y+(g.h+extra)*k;
    card.healthTop=y+(fh-footer-16.f)*k;
    card.extraHeight=footer*k;
    return card;
}
}
#include "Localize.h"
#include "Dashboard.h"

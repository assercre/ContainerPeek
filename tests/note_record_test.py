"""Replay delayed jukebox data and a double chest first-frame detach in the client HUD."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def source():
    # Reuse the existing HUD recorder without running its build or inventory cases.
    fixture = (ROOT / "tests/inventory_test.py").read_text("utf8")
    hud = (ROOT / "src/Hud.h").read_text("utf8")
    desc = (ROOT / "src/ItemDisplay.h").read_text("utf8")
    client = (ROOT / "src/Client.h").read_text("utf8")
    code = fixture.split('code=r"""', 1)[1].split('"""', 1)[0]
    code += desc[desc.index("inline std::vector<std::string> splitLines"):desc.index("// Only local")]
    code += desc[desc.index("struct HoverText {"):]
    code += hud[hud.index("namespace peek {"):]

    # Exercise Client::paint's actual hold policy and replay draw. A test that
    # always calls Hold::remember itself would miss the lost-frame regression.
    def segment(first, after):
        start = client.index(first)
        return client[start:client.index(after, start)]

    bridge = segment("chestdiag::Callback chestCallback", "display.sample(direct,")
    bridge += segment("bool canRecall=rememberEnabled", "chestLatency.observe(direct,")
    bridge += segment("if(!pin.view && (!view || ((statusOnly || justExtra)", "if(statusOnly && liveWorld &&")
    bridge += segment("if(held.sample &&", "std::optional<Preview> noCargo;")
    support = segment("Block const* below=nullptr;", "bool measureAlt=cursor")
    draw = segment("auto features=hud.draw(", "if(measureAlt){")
    reject = segment("auto rejectInventory=", "auto view=display.view(received);")
    retired = segment("auto retired=[&]", "if(!actor && !region.getChunkAt")
    consume = segment("if(canWait && priorChestPin.active()", "if(pinNow && !pin.view)")
    return (code + HARNESS.replace("// BRIDGE", bridge).replace("// SUPPORT", support)
            .replace("// CONSUME",consume)
            .replace("// DRAW", draw).replace("// REJECT", reject).replace("// RETIRED", retired))


HARNESS = r"""
#include "LastSeen.h"
#include "ChestDiagnostics.h"
#include "ChestReturn.h"
#include "ChestAcquire.h"
#include "HsaHoldDiagnostics.h"
#include <mutex>
using namespace peek;
using namespace std::chrono_literals;
std::array<int,3> marks{};
void note(unsigned n,char const*){++marks.at(n-158);}
struct BlockPos { int x,y,z; };
struct World {
    Level level;
    int getPlayerPermissionLevel()const{return 2;}
    std::array<std::shared_ptr<int>,5> blockLife{};
    Level& getLevel(){return level;}
    Block note{"minecraft:noteblock"}, base{"金块"}, box{"minecraft:jukebox"};
    bool loaded=true,paired=true;
    bool getChunkAt(BlockPos pos)const{return pos.x<3 || loaded;}
    bool attached=true;
    bool getBlockEntity(BlockPos)const{return attached;}
    Block const& getBlock(BlockPos pos)const{
        if(pos.x>=1)return box;
        return pos.y==64?note:base;
    }
};
ChestReturn::Lifetime chestLifetime(World& r,Target t){
    if(t.x<1 || t.x>4)return {};
    auto& token=r.blockLife[t.x];if(!token)token=std::make_shared<int>(t.x);
    return token;
}
bool stillPaired(World& r,ChestReturn::Entry const& saved){
    return r.paired && r.loaded && r.attached && r.box.id==saved.id &&
        saved.left.lock()==r.blockLife[saved.sample->target.x] && saved.right.lock()==r.blockLife[saved.sample->mate->x];
}
bool chestOwnerMatches(World& r,Target t,ChestReturn::Lifetime const& owner){
    return r.attached && r.loaded && r.paired && !owner.expired() && owner.lock()==r.blockLife[t.x];
}
std::optional<Target> chestMate(World const& r,Target t){
    if(!r.loaded || !r.attached || !r.paired || t.x<1 || t.x>4 || t.y!=64 || t.z!=0)return {};
    t.x+=t.x%2?1:-1;
    return t;
}
std::optional<Target> aimAt(World const& r,Sight const& ray){
    return resolveSight(ray,[&](Target t){return chestMate(r,t);});
}
bool liveSlots(World const& r,Preview const& v,Block const& b){
    return r.attached && (b.id=="minecraft:jukebox" || (b.id=="minecraft:chest" &&
        (v.mate?v.slots.size()==54:v.slots.size()==27)));
}

int main(){
    {
        Target a{0,10,64,1},b{0,11,64,1},old{0,21,64,1};
        Preview chest{a};chest.mate=b;chest.slots.resize(54);
        Preview other{old};other.slots.resize(27);
        Sight ray{0,b,{},{},4.,true};
        auto t=Clock::time_point{}+10s;
        ChestLanding landing;
        for(int i=0;i<12;++i){
            landing.arm(i!=2,27,i==3?1:0,t);
            auto prev=other;
            if(i==4)prev.target=a;
            if(i==5)prev.mate=b;
            if(i==6)prev.pendingLoot=true;
            auto packet=landing.observe(chest,i==0?nullptr:&prev,8,7,t+(i==7?100ms:5ms));
            auto aim=ray;
            if(i==8)aim.direct=old;
            assert(packet.take(chest,aim,8+(i==9),7,27+(i==10),t+(i==11?55ms:22ms))==(i<2));
            assert(!packet.revision);
        }
        int calls=0;
        auto pair=[&](Target x){++calls;return std::optional<Target>{x==a?b:a};};
        ChestRecovery r;
        for(int i=0;i<4000;++i)assert(r.due(a,t+i*1ms,pair)==(i==220));
        assert(calls==1);
        assert(!r.due(b,t+4100ms,pair) && !r.due({},t+4200ms,pair));
        assert(!r.due(a,t+4400ms,pair) && r.due(a,t+4620ms,pair));
        assert(!r.due(b,t+4630ms,pair) && !r.due(b,t+4900ms,pair));
        assert(!r.due(old,t+7000ms,pair) && !r.due(old,t+7300ms,pair));
        chestdiag::reset();
        ChestRecovery low;
        low.begin(a,t);
        for(int i=1;i<=8;++i)assert(low.due(i%2?b:a,t+i*33ms,pair)==(i==7));
        low.begin(b,t+300ms);
        assert(!low.due(b,t+531ms,pair) && low.due(b,t+2231ms,pair));
        chestdiag::Tracker watch;
        for(int ms:{0,220,2800,2846}){
            chestdiag::Callback cb{watch,t+ms*1ms};
            cb.observe(true,ray,pair);
            cb.retried=ms==220;
            if(ms==2846)cb.drawn(chest,false);
        }
        auto& row=chestdiag::initial;
        assert(row.first.peak==2846000000ull && row.peakGap==2580000000ull && row.peakFrames==4);
        assert(row.slow==1 && row.retry==1 && row.afterRetry.peak==2626000000ull);
        chestdiag::reset();
        watch.leave();
        for(int ms:{0,33,66,99,132,165,198,231}){
            chestdiag::Callback cb{watch,t+ms*1ms};cb.observe(true,ray,pair);
            if(ms==0)cb.drawn(chest,true);
            if(ms==33 || ms==66 || ms==231)cb.result=chestdiag::Placeholder;
            if(ms>=165 && ms<=198)cb.drawn(chest,false);
        }
        assert(row.waiting.count==1 && row.waiting.peak==132000000 && row.waitBlank==1);
        assert(row.wait50==1 && row.wait120==1 && row.withPlaceholder==1);
        chestdiag::reset();
        assert(!row.waiting.count && !row.waitBlank && !row.wait50 && !row.wait120);
        struct Panel {bool displayed=true;int focused=0,previousPer=3,shownSerial=1,page=0,previousPage=0;std::array<int,10> points;};
        for(int i=0;i<4;++i){
            Panel panel;hsa::HoldDiagnostics hold;
            bool confirmed=false;
            auto event=[&](unsigned code,char const*){if(code==183)confirmed=true;};
            for(int n=0;n<=14;++n){
                if(n==12)panel.page=1;
                if(n==13)panel.page=0;
                if(n==14)panel.previousPage=-1;
                if(i==2 && n==13)++panel.shownSerial;
                bool held=n<14 && !(i==1 && n==9);
                hold.observe(t+n*100ms+(i==3 && n>=13?500ms:0ms),panel,held,held,true,n==12?4:n==13?2:0,event);
            }
            assert(confirmed==(i==0));
        }
        std::cout<<"PASS: early landing, bounded retry, wall-clock stall attribution and sustained Alt diagnostics\n";
    }
    {
        // Exercise the actual render-side discard path, including a packet
        // arriving between taking a shared snapshot and validating the block.
        World region;region.box.id="minecraft:chest";
        Hud hud;PanelMotion motion;ContainerBinding binding;ChestLatency chestLatency;
        ChestReturn recentChests;
        LiveChest liveChest;
        ChestPin priorChestPin;
        struct {Layout layout;} options;
        struct {bool view=false;} pin;
        struct {bool active()const{return true;}} stream;
        std::mutex mutex;
        bool renewStream=false,historical=false,displayed=false;
        std::optional<int> merged,display,synced,pointer;
        Target t{0,3,64,0},mate{0,4,64,0};
        Preview pair{t,false,std::vector<Slot>(54)};pair.mate=mate;
        auto source=std::make_shared<Preview const>(pair);
        auto replacement=std::make_shared<Preview const>(t,false,std::vector<Slot>(27));
        for(int trial=0;trial!=5;++trial){
            auto now=Clock::time_point{}+1s+trial*100ms;
            region.attached=trial==3;
            auto received=source,latest=trial==2?replacement:source;
            renewStream=false;merged=display=synced=pointer=1;
            motion.shown.w=150;hud.hold.sample=source;
            std::optional<Clock::time_point> readingAt=now;
            // REJECT
            if(trial==3){
                assert(received && latest && binding.source.lock()==source);
                auto view=received.get();
                // RETIRED
                region.attached=false;
                retired();
            }else assert(!received);
            assert(!hud.hold.sample && !motion.shown.w && !pointer && !merged && !display && !synced);
            assert(binding.source.expired());
            assert(trial==2?latest==replacement:!latest);
            assert(renewStream==(trial==0 || trial==3 || trial==4));
        }
        std::cout<<"PASS: first-packet reject, retry limit, racing replacement and late detach\n";
    }
    {
        World region;region.box.id="minecraft:chest";
        Hud hud;PanelMotion motion;ContainerBinding binding;ChestLatency chestLatency;
        ChestReturn recentChests;LiveChest liveChest;ChestPin priorChestPin;
        struct {Layout layout;} options;
        struct {bool view=false;} pin;
        struct {bool active()const{return true;}} stream;
        std::mutex mutex;bool renewStream=false;
        std::optional<int> merged,display,synced,pointer;
        auto now=Clock::time_point{}+2s;
        auto check=[&](std::shared_ptr<Preview const>& latest){
            auto received=latest;
            std::optional<Clock::time_point> readingAt=now;
            // REJECT
            return bool(received);
        };
        for(int i:{1,2}){
            options.layout.diagnostics=i==2;
            Preview view{{0,1,64,0},false,std::vector<Slot>(54)};view.mate=Target{0,2,64,0};
            std::shared_ptr<Preview const> latest=std::make_shared<Preview const>(view);
            renewStream=false;assert(check(latest) && check(latest));
            auto stillAlive=region.blockLife[i];region.blockLife[i]=std::make_shared<int>(i);
            assert(!check(latest) && !latest && renewStream);
            latest=std::make_shared<Preview const>(view);assert(check(latest));
            region.blockLife[i].reset();assert(!check(latest) && !latest);
            assert(marks[2]==(i==2?2:0));
        }
        std::cout<<"PASS: same coordinates, no intervening missing frame, either owner replaced or expired\n";
    }
    int frames=0,chestCycles=0,transfers=0,repeats=0;
    for(int speed:{1,2,0})for(bool header:{true,false})for(bool disc:{false,true})
    for(bool local:{true,false})for(bool air:{false,true}){
        Hud hud;
        PanelMotion motion;
        ChestLatency chestLatency;
        bool fromServer=false;
        PlanCache plans;
        Layout layout;
        layout.transition=speed;layout.showHeader=header;
        chestdiag::reset();
        chestdiag::Tracker chestTracker;
        ChestReturn recentChests;
        LiveChest liveChest;ChestPin chestPin;
        std::atomic<unsigned> generation=1;
        unsigned chestRevision=1;
        struct {bool specialNow=false,dropTarget=false;} villageWatch;
        struct {std::optional<Target> target;} special;
        bool displayed=false;
        bool liveWorld=false,safeMode=false,currentStream=true,detached=false;
        int id=22;
        struct {Layout& layout;} options{layout};
        layout.diagnostics=header;
        bool pinNow=false;
        World region;
        if(air)region.base.id="minecraft:air";
        if(!local)region.note.id="minecraft:note_block";
        auto* p=&region;
        Target a{0,0,64,0}, b{0,1,64,0};
        Preview noteSample{a}, box{b};
        noteSample.info=BlockInfo{InfoKind::Note,6,4};
        box.slots.resize(1);
        if(disc)box.slots[0]={"minecraft:music_disc_cat",1};
        MinecraftUIRenderContext ui;
        auto origin=Clock::time_point{}+1s;
        auto paint=[&](int ms,Target t,Preview const* view,bool seam=false,bool miss=false,int receipt=-1,bool press=false){
            ++frames;
            pinNow=press && !chestPin.cancelRepeated(press);
            auto priorChestPin=std::exchange(chestPin,ChestPin{});
            ui={};stamps.clear();
            auto now=origin+std::chrono::milliseconds(ms);
            Sight sight{0,t};
            sight.limit=5.;
            if(seam)sight=sightLine(0,{},Point{4.,64.5,-2.},Point{0,0,1},5.);
            if(miss)sight=sightLine(0,{},Point{5.,64.5,-2.},Point{0,0,1},5.);
            auto direct=sight.direct;
            float w=440,h=300;
            auto& held=hud.hold;
            bool statusOnly=local && (view==&noteSample || (view && view->slots.empty() && view->machine.summary=="public status"));
            bool justExtra=view && !view->extra.empty() && view->slots.empty();
            bool standalonePreview=true,historical=false;
            std::optional<Pointer> pointer,cursor;
            std::optional<BlockInfo> age;
            struct {bool view=false;} pin;
            std::optional<Clock::time_point> readingAt=receipt<0?now:origin+std::chrono::milliseconds(receipt);
            std::shared_ptr<Preview const> received;
            if(view && !statusOnly){received=std::make_shared<Preview const>(*view);view=received.get();}
            if(received)assert(liveChest.accepts(received,readingAt,
                [&](Target key){return chestLifetime(region,key);},
                [&](Target key,auto const& ref){return chestOwnerMatches(region,key,ref);}));
            // BRIDGE
            if(!view){motion={};hud.clear();return;}
            // CONSUME
            auto const* block=&region.getBlock({t.x,t.y,t.z});
            auto const& type=block->getTypeName();
            Actor* actor=nullptr;
            auto const& cardLayout=layout;
            auto const& plan=plans.get(*view,type,layout,received);
            auto card=cardFor(*view,w,h,layout,plan);
            motion.move(card,speed,w,h,now,t,view->mate,Meter::Idle,statusOnly,&held.card);
            auto grid=card.content;
            // SUPPORT
            // DRAW
        };
        auto stamped=[](std::string_view id){
            return std::any_of(stamps.begin(),stamps.end(),[&](auto const& s){return s.id==id;});
        };
        paint(0,a,&noteSample);
        paint(220,a,&noteSample);
        auto before=ui.panelBounds;
        auto samePanel=[&]{
            auto r=ui.panelBounds;
            return r.x==before.x && r.x1==before.x1 && r.y==before.y && r.y1==before.y1;
        };
        auto lines=ui.lines;
        assert(std::find(lines.begin(),lines.end(),air?"空气":"金块")!=lines.end());
        for(int ms:{228,244,260,276,292}){
            paint(ms,b,nullptr);
            if(ui.lines!=lines || ui.slots || stamped("金块@0")==air || !samePanel() ||
               motion.seen!=origin+220ms || hud.demand.slot!=DetailRead::outer){
                std::cerr<<"Lost outgoing note at +"<<ms-220<<"ms, speed="<<speed
                         <<", header="<<header<<", lines="<<ui.lines.size()<<"\n";
                return 1;
            }
        }
        paint(300,b,&box);
        assert(motion.lastBlock==b && !motion.entering && ui.slots==1 && !stamped("金块@0"));
        if(speed)assert(samePanel());
        paint(530,b,&box);
        assert(!motion.blending && !motion.entering && ui.slots==1);
        assert(stamped("minecraft:music_disc_cat")==disc);
        assert(stamped("minecraft:jukebox")==header);
        paint(550,a,&noteSample);
        assert(ui.lines==lines && !ui.slots && !stamped("minecraft:music_disc_cat"));
        paint(720,b,nullptr);
        assert(ui.lines.empty() && stamps.empty() && !hud.hold.sample && !motion.shown.w);
        // Even inside the grace period a removed block must not be replayed.
        paint(740,a,&noteSample);
        region.note.id="minecraft:air";
        paint(748,b,nullptr);
        assert(ui.lines.empty() && stamps.empty() && !hud.hold.sample);
        // The last visible sequence: grass, an empty 54-slot chest, grass,
        // then a first-frame reacquisition followed by a same-tick detach.
        region.note.id="minecraft:grass_block";region.box.id="minecraft:chest";
        chestTracker.leave();chestdiag::reset();
        Preview large{b,false,std::vector<Slot>(54)};large.mate=Target{0,2,64,0};
        Preview single{b,false,std::vector<Slot>(27)};
        {
            Target other{0,3,64,0},far{0,4,64,0};
            Preview source=large,dest{other,false,std::vector<Slot>(54)},partial{other};
            source.slots[53]={"minecraft:apple",1};
            dest.mate=far;
            if(disc)dest.slots[0]={"minecraft:carrot",2};
            partial.extra.add(11,"pending");
            for(int mode:{0,1,2})for(int cause=0;cause<6;++cause){
                ++transfers;
                int ms=30000+1000*transfers;
                layout.viewMode=mode;
                paint(ms,b,&source);paint(ms+225,b,&source);
                assert(stamped("minecraft:apple"));
                before=ui.panelBounds;
                motion.customized=air;
                motion.durations[2]=0;
                for(int dt:{5,25,60,100,115,124,125,158,175,199}){
                    paint(ms+225+dt,dt==25?far:other,dt==60?&partial:nullptr,dt==100,dt==115 || dt==175);
                    assert(!hud.hold.sample && hud.hold.transfer.first);
                    assert(stamps.empty() && samePanel());
                    assert(ui.lines.empty() || (ui.lines.size()==1 && ui.lines.front()==(dt<125?"大箱子":"大箱子 · 等待同步")));
                    assert(motion.seen==origin+std::chrono::milliseconds(ms+225));
                    assert(!ui.saved && !ui.clipped && hud.demand.slot==DetailRead::outer);
                    assert(!ui.slots);
                }
                if(cause==0){
                    paint(ms+425,other,&dest);
                    assert(!hud.hold.transfer.first && hud.hold.sample && !motion.entering);
                    assert(!stamped("minecraft:apple") && stamped("minecraft:carrot")==disc);
                    if(mode==0)assert(samePanel() && ui.slots==54);
                }else{
                    if(cause==1)region.loaded=false;
                    if(cause==2)region.attached=false;
                    if(cause==3)region.paired=false;
                    if(cause==4)region.box.id="minecraft:air";
                    paint(ms+(cause==5?425:424),other,nullptr);
                    assert(!hud.hold.sample && !hud.hold.transfer.first && !motion.shown.w);
                    assert(!ui.slots && stamps.empty() && ui.lines.empty() && !ui.panelBounds.x1);
                    region.loaded=region.attached=region.paired=true;
                    region.box.id="minecraft:chest";
                }
                motion={};hud.clear();
            }
            if(layout.diagnostics){
                assert(chestdiag::switched.withPlaceholder.load()==18);
                assert(chestdiag::switched.halves.load()==36);
                assert(chestdiag::initial.outcomes[chestdiag::Placeholder].load()+
                       chestdiag::switched.outcomes[chestdiag::Placeholder].load()==18*8);
                assert(!chestdiag::switched.withWrong.load());
                assert(chestdiag::initial.withBlank.load()>=3);
            }else assert(!chestdiag::initial.starts.load() && !chestdiag::switched.starts.load());
            layout.viewMode=0;
        }
        for(int k=0;k<24;++k){
            ++chestCycles;
            int ms=1000+1000*k;
            paint(ms,a,nullptr);
            paint(ms+15,b,&large);
            assert(hud.hold.sample && hud.hold.sample->slots.size()==54);
            paint(ms+235,b,&large);assert(ui.slots==54);
            paint(ms+460,a,nullptr);
            paint(ms+700,b,&large);assert(hud.hold.sample && hud.hold.sample->mate==large.mate);
            region.attached=false;
            paint(ms+705,b,nullptr);
            assert(!hud.hold.sample && !ui.slots && ui.lines.empty());
            region.attached=true;
            paint(ms+720,b,&single);
            assert(hud.hold.sample && hud.hold.sample->slots.size()==27 && !hud.hold.sample->mate);
            paint(ms+960,b,&single);assert(ui.slots==27);
        }
        if(speed==2 && disc && local && !air){
            liveWorld=fromServer=true;
            layout.diagnostics=true;
            Target other{0,3,64,0},far{0,4,64,0};
            Preview source=large,dest{other,false,std::vector<Slot>(54)};
            source.slots[53]={"minecraft:apple",1};
            dest.slots[0]={"minecraft:carrot",2};dest.mate=far;
            for(int mode:{0,1,2}){
                int baseline=1000000+mode*50000;
                motion={};hud.clear();recentChests.clear();
                chestTracker.leave();chestdiag::reset();layout.viewMode=mode;
                paint(baseline,b,&source);
                for(int i=0;i<100;++i){
                    int ms=baseline+330*(i+1);
                    bool left=i%2==0;
                    Target at=left?(i%4?far:other):(i%4==1?b:*source.mate);
                    auto& current=left?dest:source;
                    auto& old=left?source:dest;
                    // Keep painting one unchanged response until the switch.
                    paint(ms-2,old.target,&old,false,false,i?ms-330+77:baseline);
                    Preview status{at};status.machine.summary="public status";
                    for(int dt:{0,30,65,76}){
                        paint(ms+dt,at,dt==30?&status:nullptr);
                        assert(!hud.hold.sample && hud.hold.transfer.first);
                        assert(!stamped(left?"minecraft:apple":"minecraft:carrot"));
                        if(i){
                            assert(stamped(left?"minecraft:carrot":"minecraft:apple"));
                            assert(std::find(ui.lines.begin(),ui.lines.end(),"上次查看 · 刷新中")!=ui.lines.end());
                        }else assert(stamps.empty());
                    }
                    paint(ms+77,at,&current);
                    assert(stamped(left?"minecraft:carrot":"minecraft:apple"));
                    assert(!stamped(left?"minecraft:apple":"minecraft:carrot"));
                    ++repeats;
                }
                auto& s=chestdiag::switched;
                assert(s.starts==100 && s.first.count==100 && s.first.nanos==7700000000ull);
                assert(s.visible.count==100 && s.visible.nanos==77000000 && s.withCached==99);
                assert(s.withPlaceholder==1 && !s.withWrong && !s.withBlank);
                assert(s.waits[chestdiag::Cold]==1);
                assert(s.outcomes[chestdiag::Cached]==396);
                assert(s.firstWaiting==1 && s.firstCached==99 && !s.firstLive && !s.firstOther);
                assert(!s.cachedThenWait && !s.waitThenCached);
                // A destroy-and-replace at the same coordinates changes ownership.
                region.blockLife[4]=std::make_shared<int>(4);
                paint(baseline+33090,other,nullptr);
                assert(stamps.empty() && s.withPlaceholder==2);
                assert(s.waits[chestdiag::Changed]==1);
                // The receiver published after the HUD callback began. One
                // live frame must be enough for a return to this exact pair.
                paint(baseline+33100,other,&dest,false,false,baseline+33101);
                paint(baseline+33850,b,&source);
                paint(baseline+33900,other,nullptr);
                assert(stamped("minecraft:carrot") && !stamped("minecraft:apple"));
                // Same uninterrupted handoff may keep the verified carrot
                // through the two-tick grace; the receipt itself never moves.
                paint(baseline+33901,other,nullptr);
                assert(stamped("minecraft:carrot") && !stamped("minecraft:apple"));
                paint(baseline+34000,other,nullptr);
                assert(stamped("minecraft:carrot") && !stamped("minecraft:apple"));
                paint(baseline+34001,other,nullptr);
                assert(stamps.empty() && s.waits[chestdiag::Expired]==1 && s.cachedThenWait==1);
            }
            // Simulate a fast stream followed by a missing inventory, a
            // delayed retry, and a 30 FPS HUD. Only the shell may outlive
            // the normal budget. Losing either half still drops it at once.
            for(int cause=0;cause<5;++cause){
                int ms=1700000+cause*2000;
                motion={};hud.clear();recentChests.clear();chestTracker.leave();chestdiag::reset();
                chestPin={};liveChest={};currentStream=true;layout.viewMode=0;
                chestLatency={};chestLatency.estimate=50;
                paint(ms,b,&source);paint(ms+228,b,&source);
                int at=ms+228;
                for(int dt:{33,66,99,132,165,198,231,264,297,330}){
                    paint(at+dt,other,nullptr);
                    assert(hud.hold.transfer.first && !hud.hold.sample && !ui.slots && stamps.empty());
                    assert(motion.seen==origin+std::chrono::milliseconds(at));
                }
                if(!cause){
                    paint(at+363,other,&dest);
                    assert(!hud.hold.transfer.first && hud.hold.sample && stamped("minecraft:carrot"));
                    assert(!stamped("minecraft:apple") && !motion.entering);
                }else{
                    if(cause==1)region.paired=false;
                    if(cause==2)currentStream=false;
                    if(cause==3)region.loaded=false;
                    paint(at+(cause==4?400:363),other,nullptr);
                    assert(!hud.hold.transfer.first && !motion.shown.w && stamps.empty() && !ui.slots);
                    region.paired=region.loaded=currentStream=true;
                }
            }
            chestLatency={};
            for(int cause=0;cause<13;++cause){
                int ms=2000000+cause*2000;
                layout.diagnostics=header;layout.viewMode=0;
                motion={};hud.clear();recentChests.clear();chestTracker.leave();chestdiag::reset();
                chestPin={};liveChest={};special={};currentStream=true;marks={};
                paint(ms,b,&source);
                paint(ms+228,b,&source,false,false,ms);
                paint(ms+230,other,nullptr,false,false,-1,true);
                assert(!pinNow && chestPin.active() && stamps.empty());
                assert(marks[0]==int(header) && !marks[1]);
                paint(ms+245,other,nullptr,true);
                assert(chestPin.active() && stamps.empty());
                auto heldActor=region.blockLife[far.x];
                switch(cause){
                    case 1:paint(ms+250,far,nullptr,false,false,-1,true);break;
                    case 2:paint(ms+250,other,nullptr,false,true);break;
                    case 3:paint(ms+250,b,nullptr);break;
                    case 4:++generation;break;
                    case 5:++id;break;
                    case 6:region.blockLife[far.x]=std::make_shared<int>(4);break;
                    case 7:currentStream=false;break;
                    case 8:special.target=other;break;
                    case 9:++chestRevision;break;
                    case 10:region.blockLife[other.x]=std::make_shared<int>(3);break;
                }
                paint(ms+(cause==11?600:290),far,&dest,false,false,cause==12?ms+230:-1);
                assert(pinNow==(cause==0) && !chestPin.active());
                assert(marks[1]==int(header && !cause));
                paint(ms+637,other,&dest,false,false,ms+290);
                assert(!pinNow && !chestPin.active());
                if(cause)continue;
                // A warm return stays non-interactive until a different receipt arrives.
                paint(ms+640,b,nullptr,false,false,-1,true);
                assert(!pinNow && chestPin.active() && stamped("minecraft:apple"));
                Preview changed=source;changed.slots[53]={"minecraft:bread",1};
                paint(ms+671,b,&changed);
                assert(pinNow && !chestPin.active() && stamped("minecraft:bread") && !stamped("minecraft:apple"));
                assert(marks[0]==2*int(header) && marks[1]==2*int(header));
            }
        }
    }
    assert(repeats==600);
    std::cout<<"PASS: cold/warm deferred pins, live-only completion, repeat, seam, loss, owner, stream, lifetime and diagnostic flags\n";
    std::cout<<"PASS: "<<repeats<<" simulated 330ms switches, 77ms replies, 99/100 immediate returns per set, fresh-only diagnostics and replacement guards\n";
    assert(chestCycles==1152);
    assert(transfers==864);
    std::cout<<"PASS: "<<transfers<<" double-chest transfers, "<<transfers*8
             <<" skeletons, no outgoing items, half/seam, ray misses, timeout and removal\n";
    std::cout<<"PASS: "<<chestCycles<<" empty double chest re-aim, detach and single chest HUD cycles\n";
    std::cout<<"PASS: "<<frames<<" total HUD frames including note and jukebox, delayed empty/filled slot, "
             <<"local/owner note, support icon, transitions and expiry\n";
}
"""


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(ROOT))
    import build

    build.toolchain()
    include = next((build.BUILD / "headers").glob("json-*/json-*/single_include"))
    with tempfile.TemporaryDirectory(prefix="peek_note_record_") as tmp:
        src = Path(tmp) / "note_record.cpp"
        src.write_text(source(), encoding="utf8")
        subprocess.run(["clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/utf-8",
                        f"/I{ROOT / 'src'}", f"/I{include}", src], cwd=tmp, check=True)
        subprocess.run([src.with_suffix(".exe")], cwd=tmp, check=True)

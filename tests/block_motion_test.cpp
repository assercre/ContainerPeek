// Standalone motion regression. Simulate a client sample, delayed owner data,
// ray misses and repeated transfers under the actual HUD layout and clock.
#include "../src/Presentation.h"
#include "../src/LastSeen.h"
#include "../src/ChestHandoff.h"
#include "../src/ChestDiagnostics.h"
#include "../src/ChestReturn.h"
#include "../src/ChestAcquire.h"
#include <cassert>
#include <iostream>
#include <sstream>
using namespace peek;
using namespace std::chrono_literals;
using namespace std::string_view_literals;

namespace {
constexpr auto start=Clock::time_point{}+10s;
int checks=0;

Preview sample(std::string_view id,int variant,bool partial){
    auto key=types::key(id);
    Preview p{{0,variant,64,0}};
    int bit=variant&1;
    using namespace machines;
    if(key=="bamboo" || key=="reeds" || key=="kelp"){
        int height=key=="bamboo"?(bit?16:2):bit?3:1;
        p.info=columnStatus(id,[&](int dy){return dy<0?"dirt"sv:dy<height?id:bit?"air"sv:"water"sv;},
                            [=](int,auto){return variant%16;},[](int){return false;});
        assert(p.info && p.info->columnHeight==height);
    }else if(key=="pumpkin_stem"){
        PumpkinPatch patch;patch.choices=3;patch.fruit=bit;
        p.info=patch.status(bit?7:2,15,1);
    }else p.info=plantStatus(id,[=](auto field){return field=="hanging"?1:bit;});
    if(p.info){
        if(partial)return p;
        p.extra.add(31,"光照 11/15");
        if(p.info->columnHeight || key=="cactus" || key=="sapling")p.extra.add(31,"上方 空气");
        if(key=="pumpkin_stem" || key=="melon_stem")p.extra.add(31,"相邻空位 3/4");
        p.extra.add(33,bit?"当前不能用骨粉":"可用骨粉");
        if(types::cropPlant(types::all[types::index(id)])){
            if(key!="nether_wart" && key!="cocoa" && key!="sweet_berry_bush"){
                p.extra.add(32,"湿度 7/7");p.extra.add(32,"水源 2");
            }
            p.extra.add(35,"作物 1");
        }
        return p;
    }
    if(key=="noteblock")p.info=BlockInfo{InfoKind::Note,uint8_t(bit?24:2),uint8_t(bit?6:1)};
    else if(key=="composter")p.info=BlockInfo{InfoKind::Compost,uint8_t(bit?8:0)};
    else if(key=="cauldron")p.info=cauldron(bit?6:0,"water",bit?3:0,1,false,0);
    else if(key=="beacon"){
        p.info=beaconInfo(bit?4:0,bit?1:0,bit?10:0);
        if(!partial)p.slots.resize(1);
    }else if(key=="unpowered_repeater")p.machine=powered(repeater(variant%4,bit,partial?-1:bit),partial?-1:bit*15);
    else if(key=="unpowered_comparator"){
        p.machine=partial?comparator(bit,-1,-1,-1):comparator(bit,5,9,4);
        if(!partial)p.extra.add(13,"9 − 4 → 5");
    }else if(key=="golden_rail" || key=="activator_rail")p.machine=rail(key=="activator_rail",bit,partial?-1:11);
    else if(key=="redstone_wire")p.machine=wire(bit?15:0);
    else if(key=="mob_spawner")p.machine=spawner("pig",partial?-1:30,bit);
    else if(key=="bee_nest" || key=="beehive"){
        p.machine=hive(key=="bee_nest",bit?5:1,partial?-1:3);
        if(!partial){
            p.extra.add(34,"蜂蜜 1/5");p.extra.add(34,"巢内蜜蜂 3");
            if(bit)p.extra.add(34,"烟熏后用空瓶或剪刀");
        }
    }else if(key=="crafting_table")p.machine=workbench();
    else if(key=="bed" || key=="job_site")p.resident=village::Info{village::State::Vacant};
    else if(key=="creaking_heart")heart::send(p.extra,bit?heart::Bond{heart::State::Linked,12}:heart::Bond{heart::State::Empty});
    else if(key=="farmland"){
        p.extra.add(32,"湿度 7/7");p.extra.add(32,"水源 2");
    }else if(!expectedSlots(key) && types::all[types::index(key)].group==types::Machinery){
        auto block=key=="button"?"stone_button"sv:key=="pressure_plate"?"oak_pressure_plate"sv:key;
        p.machine=electric(block,partial?-1:bit*15,[=](auto){return bit;});
        assert(!p.machine.summary.empty());
        if(!partial && (key=="observer" || key=="piston" || key=="sticky_piston")){
            int tool=key=="observer"?15:14;
            p.extra.add(tool,"状态");
            if(bit)p.extra.add(tool,"移动方块 1");
        }
    }else{
        int n=int(expectedSlots(key));
        if(key.starts_with("double_")){n=54;p.mate=Target{0,variant,64,1};}
        if(key=="shelf")n=3;
        if(key=="chiseled_bookshelf")n=6;
        if(key.ends_with("campfire"))n=4;
        if(key=="chemistry_table")n=9;
        p.slots.resize(n?n:1);
        if(bit)p.slots.front()={"minecraft:apple",1};
        if(key=="hopper")p.machine=powered(hopper(bit,3,0),bit*15);
        if(key=="dispenser" || key=="dropper")p.machine=electric(key,bit*15,[=](auto){return bit;});
        if(key=="brewing_stand")p.machine=brew(10*bit,3,20);
        if(key=="crafter"){
            p.machine=powered(crafter(bit,0,bit),bit*15);p.extra.add(16,"暂无材料");
            if(bit)p.extra.add(16,"预计可合成 1");
        }
        if(key=="furnace" || key=="blast_furnace" || key=="smoker"){
            p.machine=furnace(10*bit,200,4,bit?200:0);
            p.furnace=furnaceState(10*bit,200,4,200);
            p.extra.add(17,"燃料可烧约 3");
            if(bit)p.extra.add(17,"燃料不足");
        }
    }
    return p;
}

struct Rig {
    Layout l;
    PanelMotion m;
    extra::Dashboard hud;
    int page=0;
    float w=470,h=260;
    Card raw;
    Card draw(std::string_view id,int variant,bool partial,int ms,bool live=true){
        auto p=sample(id,variant,partial);
        // A real slot array, even if entirely empty, is an authoritative read.
        if(!p.slots.empty())partial=false;
        auto now=start+std::chrono::milliseconds(ms);
        Plan plan;plan.build(p,id,l);
        std::optional<extra::gear::State> bond;
        if(id=="creaking_heart")bond.emplace().source=heart::read(p.extra).state;
        hud.update(p,l,now,false,page,false,false,bond);
        auto count=m.blockRows(p,id,l,hud.rows(),hud.detail,partial,live,now);
        auto card=cardFor(p,w,h,l,plan,true,{},count.footer,{},count.device);
        extra::placeAboveHud(card,w,h,l.tools.on(36));
        assert(count.footer>=hud.rows() && hud.target==p.target);
        assert(card.frame.y+card.frame.h<=h-1.99f);
        m.move(card,l.transition,w,h,now,p.target,p.mate,p.machine.readout.kind,partial,&raw);
        ++checks;
        return card;
    }
    void handoff(std::string_view from,std::string_view to){
        m={};hud.clear();
        draw(from,0,false,0);
        auto a=draw(from,0,false,230).frame;
        auto first=draw(to,1,false,240);
        auto b=raw.frame;
        assert(!first.tracking && first.entryScale==1);
        assert(PanelMotion::equal(first.shell(),l.transition?a:b));
        auto mid=draw(to,1,false,310);
        auto in=[](float a,float b,float v){return std::min(a,b)<=v && v<=std::max(a,b);};
        auto shell=mid.shell();
        assert(in(a.w,b.w,shell.w) && in(a.h,b.h,shell.h) && in(a.k,b.k,shell.k));
        if(PanelMotion::equal(a,b))assert(!first.freshBlock && !first.backdrop && !mid.backdrop);
        else if(l.transition)assert(!PanelMotion::equal(a,shell) && !PanelMotion::equal(shell,b));
        auto end=draw(to,1,false,460);
        assert(!end.backdrop && end.entryScale==1.f && PanelMotion::equal(end.frame,b));
    }
    void steady(std::string_view id,std::string_view other){
        m={};hud.clear();
        draw(id,0,true,0);
        auto base=draw(id,0,false,250);
        if(base.backdrop){std::cerr<<"Initial resize "<<id<<"\n";std::abort();}
        int ms=250;
        for(int j=1;j<=6;++j){
            auto next=j%2?other:id;
            for(int dt:{12,36,68}){
                auto now=start+std::chrono::milliseconds(ms+dt);
                assert(m.canReplay(now,l.transition,w,h,0,false));
                auto repeat=raw;m.advance(repeat,now);
                assert(PanelMotion::equal(base.frame,repeat.shell()));
                assert(m.seen==start+std::chrono::milliseconds(ms));
                ++checks;
            }
            for(bool partial:{true,false}){
                auto c=draw(next,j,partial,ms+(partial?75:125));
                if(c.entryScale!=1 || c.backdrop || c.freshBlock || c.change!=1 ||
                   !PanelMotion::equal(c.shell(),base.frame) || !PanelMotion::equal(c.content,base.content)){
                    std::cerr<<"Resize on "<<id<<" to "<<next<<" partial="<<partial<<" frame="
                             <<base.frame.w<<"x"<<base.frame.h<<" to "<<raw.frame.w<<"x"<<raw.frame.h<<"\n";
                    std::abort();
                }
            }
            ms+=125;
        }
    }
};
}

int main(){
    {
        Target a{0,10,64,0},b{0,11,64,0},c{0,12,64,0},d{0,13,64,0};
        int probes=0;
        bool loaded=true;
        auto mate=[&](Target x)->std::optional<Target>{
            ++probes;
            if(!loaded)return {};
            return x==a?b:x==b?a:x==c?d:c;
        };
        ChestRecovery sweep;
        for(int i=0;i<4000;++i)
            assert(sweep.due(i%2?b:a,start+i*1ms,mate)==(i==220));
        assert(probes==1); // no second retry after cooldown for the same pair
        assert(!sweep.due(c,start+4000ms,mate));
        assert(sweep.due(d,start+4220ms,mate));
        ChestRecovery adjacent;
        assert(!adjacent.due(b,start,mate));
        assert(!adjacent.due(c,start+210ms,mate));
        assert(!adjacent.due(c,start+220ms,mate)); // b and c touch, but are not a pair
        assert(!adjacent.due(d,start+429ms,mate));
        assert(adjacent.due(c,start+430ms,mate));
        ChestRecovery late;
        loaded=false;probes=0;
        for(int i=0;i<420;++i)
            assert(!late.due(i%2?b:a,start+i*1ms,mate));
        assert(probes==1);
        loaded=true;
        assert(late.due(b,start+420ms,mate) && probes==2);
        assert(!late.due({},start+430ms,mate));
        assert(!late.due(c,start+500ms,mate));
        assert(!late.due(d,start+720ms,mate)); // global retry cooldown
        assert(late.due(c,start+2420ms,mate));
        std::cout<<"PASS: paired chest retry across half changes, late loading, adjacent boxes and cooldown\n";
    }
    {
        Target a{0,10,64,0},b{0,11,64,0};
        auto first=std::make_shared<int>(1),second=std::make_shared<int>(2);
        auto owner=[&](Target t)->ChestReturn::Lifetime{return t==a?first:second;};
        auto current=[&](Target t,ChestReturn::Lifetime const& r){return r.lock()==owner(t).lock();};
        auto sample=std::make_shared<Preview>(a);sample->mate=b;sample->slots.resize(54);
        ChestHandoff transfer{a,b};
        auto seam=sightLine(0,{},Point{11.,64.5,-3.8},Point{0,0,1},5.);
        auto miss=sightLine(0,{},Point{13.,64.5,-3.8},Point{0,0,1},5.);
        Sight hit{0,a,{},{},4.,true},closer=hit,farther=hit;
        closer.direct=b;closer.limit-=.03;farther.limit+=.03;
        for(auto const& loss:{farther,miss}){
            ChestReturn cache;cache.begin(true,true,21,2,start);
            auto record=[&](auto t){cache.remember(sample,t,t,hit,"minecraft:chest",{},{},440,300,owner);};
            auto find=[&](Sight const& ray){
                return cache.find(ray,transfer,start+80ms,start+20ms,440,300,[](auto const&){return true;});
            };
            record(start);
            assert(find(hit) && find(seam) && find(closer) && find(hit));
            assert(!find(loss) && !find(closer) && !find(seam));
            record(start);assert(!find(hit));
            record(start+20ms);assert(find(hit));
        }
        std::cout<<"PASS: +/-3cm and unconfirmed ray loss retire the handoff once; verified seam retained\n";
        // A real seam can be the only live receipt before the player pans
        // away. A miss, an already checked ray or a further return cannot.
        for(int n=0;n<8;++n){
            ChestReturn cache;cache.begin(true,true,21,2,start);
            auto ray=seam;
            if(n==1)ray=miss;
            if(n==2)ray.seamsChecked=true;
            if(n==3)ray.dim=1;
            if(n==4)ray.limit=3.;
            if(n==5)ray.limit=bodyReach+.01;
            if(n==6)ray.direct=Target{0,10,64,-1};
            cache.remember(sample,start,start,ray,"minecraft:chest",{},{},440,300,owner);
            auto back=hit;
            back.limit=n==7?3.9:3.85; // entry is 3.8625, ray limit 5
            auto view=cache.find(back,transfer,start+570ms,start+560ms,440,300,[](auto const&){return true;});
            assert(bool(view)==(n==0));
        }
        std::cout<<"PASS: verified live seam return and seven denied rays or distances\n";
        for(int n=0;n<24;++n){
            ChestPin pin;
            ChestPin::Context context{13,9,7,2,9,true,false,{}};
            auto receipt=std::optional{start+50ms};
            auto now=start+60ms;
            auto ray=hit;
            auto p=*sample;
            pin.arm(context,hit,transfer,start,start+500ms,owner);
            assert(pin.active() && pin.valid(context,seam,start+10ms,current));
            switch(n){
                case 1:p.target=b;p.mate=a;ray=closer;break;
                case 2:ray=seam;break;
                case 3:receipt=now+1ms;break; // receive callback during this HUD pass
                case 4:context.key++;break;
                case 5:context.viewer++;break;
                case 6:context.world++;break;
                case 7:context.role--;break;
                case 8:context.revision++;break;
                case 9:context.camera=true;break;
                case 10:context.remote=false;break;
                case 11:context.special=b;break;
                case 12:p.pendingLoot=true;break;
                case 13:p.slots.resize(27);break;
                case 14:p.mate=Target{0,9,64,0};break;
                case 15:ray.dim++;break;
                case 16:ray=miss;break;
                case 17:receipt.reset();break;
                case 18:receipt=start;break;
                case 19:now=start+300ms;break;
                case 20:pin.arm(context,hit,transfer,start,now,owner);break;
                case 21:assert(pin.cancelRepeated(true));break;
                case 22:first=std::make_shared<int>(1);break;
                case 23:second=std::make_shared<int>(2);break;
            }
            assert(pin.take(context,ray,now,p,receipt,current)==(n<4));
            assert(!pin.active() && !pin.take(context,hit,now,*sample,receipt,current));
            pin.arm(context,miss,transfer,start,start+100ms,owner);assert(!pin.active());
        }
        LiveChest live;int lookups=0;
        auto partial=[&](Target t){++lookups;return t==a?owner(t):ChestReturn::Lifetime{};};
        assert(live.accepts(sample,start,partial,current) && !live.pair.available);
        for(int i=0;i<100;++i)assert(live.accepts(sample,start,partial,current));
        auto keepAlive=first;first=std::make_shared<int>(1);
        assert(!live.accepts(sample,start,partial,current) && lookups==2);
        std::cout<<"PASS: 24 deferred chest pin cases and partial owner replacement with no chunk relock\n";
        // The receiver reuses the same pointer on an unchanged confirmation.
        // Simulate a busy chunk on either side, then two newer receipts.
        for(int missing:{1,2,3}){
            LiveChest retry;
            ChestReturn cache;
            cache.begin(true,true,21,2,start);
            int busy=missing,left=0,right=0;
            auto acquire=[&](Target t)->ChestReturn::Lifetime{
                ++(t==a?left:right);
                return (busy&(t==a?1:2))?ChestReturn::Lifetime{}:owner(t);
            };
            auto accept=[&](std::optional<Clock::time_point> at){
                return retry.accepts(sample,at,acquire,current);
            };
            auto store=[&](auto at){
                cache.remember(sample,at,at,hit,"minecraft:chest",{},{},440,300,
                               [&](Target t){return retry.pair.owner(t);});
            };
            auto show=[&](auto at){
                return cache.find(hit,transfer,at,at-1ms,440,300,[](auto const&){return true;});
            };
            assert(accept(start) && !retry.pair.available);
            store(start);assert(!show(start+1ms));
            for(int i=0;i<100;++i)assert(accept(start) && accept(start-1ms) && accept({}));
            assert(left==1 && right==1);
            assert(accept(start+200ms) && !retry.pair.available);
            assert(left==1+bool(missing&1) && right==1+bool(missing&2));
            busy=0;
            assert(accept(start+200ms) && !retry.pair.available);
            assert(accept(start+400ms) && retry.pair.available);
            store(start+400ms);
            auto entry=show(start+430ms);
            assert(entry && entry->sample==sample && entry->receipt==start+400ms);
            assert(accept(start+600ms));
            assert(left==1+2*bool(missing&1) && right==1+2*bool(missing&2));
        }
        for(bool expire:{false,true}){
            LiveChest retry;
            int calls=0;
            auto acquire=[&](Target t)->ChestReturn::Lifetime{
                return ++calls<=2?partial(t):owner(t);
            };
            assert(retry.accepts(sample,start,acquire,current) && !retry.pair.available);
            auto keep=first;
            first=std::make_shared<int>(3);
            if(expire)keep.reset();
            assert(!retry.accepts(sample,start+200ms,acquire,current) && calls==2);
        }
        std::cout<<"PASS: missing chest owners retry on new receipts only, cached return and replacement guards\n";
    }
    {
        Target a{0,10,64,0},b{0,11,64,0};
        for(int cause=0;cause<21;++cause){
            ChestReturn cache;
            auto sample=std::make_shared<Preview>(a);
            sample->mate=b;sample->slots.resize(54);
            if(cause==1)sample->pendingLoot=true;
            if(cause==2)sample->slots.resize(27);
            auto first=std::make_shared<int>(1),second=std::make_shared<int>(2);
            auto owner=[&](Target t)->ChestReturn::Lifetime{return t==a?first:second;};
            Sight hit{0,a,{},{},4.,true};
            cache.begin(true,true,21,2,start);
            auto record=[&](Clock::time_point arrival,Clock::time_point now){
                cache.remember(sample,arrival,now,hit,"minecraft:chest",{},{},440,300,owner);
            };
            record(start,start);
            auto when=start+799ms;
            auto last=when-149ms;
            auto transfer=ChestHandoff{b,a};
            float width=440;
            hit.direct=b;
            switch(cause){
                case 3:first.reset();break;
                case 4:second.reset();break;
                case 5:cache.begin(false,true,21,2,when);break;
                case 6:cache.begin(true,true,22,2,when);break;
                case 7:cache.begin(true,true,21,1,when);break;
                case 8:cache.begin(true,false,21,2,when);break;
                case 9:when+=1ms;last+=1ms;break;
                case 10:last-=1ms;break;
                case 11:hit.direct.reset();break;
                case 12:hit.dim++;break;
                case 13:hit.limit=4.1;break;
                case 14:width=441;break;
                case 15:transfer.second=Target{0,12,64,0};break;
                case 16:when=start-1ms;last=when;break;
                case 17:cache.clear();cache.begin(true,true,21,2,when);record(start,when);break;
                case 18:hit.direct=forEntity(0,9);break;
                case 19:hit.limit=0;break;
            }
            auto e=cache.find(hit,transfer,when,last,width,300,[&](auto const&){return cause!=20;});
            assert((e && e->sample==sample)==(cause==0));
        }
        std::cout<<"PASS: 21 double chest return cases, receipt and handoff age limits, access, reach, identity and lifecycle\n";
    }
    {
        ChestReturn cache;
        auto token=std::make_shared<int>(1);
        auto owner=[&](Target)->ChestReturn::Lifetime{return token;};
        auto store=[&](int index,int ms){
            auto when=start+ms*1ms;
            cache.begin(true,true,21,2,when);
            Target a{0,2*index,64,0},b{0,2*index+1,64,0};
            auto sample=std::make_shared<Preview>(a);
            sample->mate=b;sample->slots.resize(54);
            sample->slots.back()={"minecraft:apple",uint8_t(index+1)};
            cache.remember(sample,when,when,Sight{0,a,{},{},4.,true},"minecraft:chest",{},{},440,300,owner);
        };
        auto returned=[&](int index,int ms){
            Target a{0,2*index,64,0},b{0,2*index+1,64,0};
            auto when=start+ms*1ms;
            auto e=cache.find(Sight{0,b,{},{},4.,true},ChestHandoff{b,a},when,when-20ms,440,300,[](auto const&){return true;});
            if(e)assert(e->sample->target==a && e->sample->slots.back().count==index+1);
            return e!=nullptr;
        };
        store(0,0);store(1,200);store(2,400);
        assert(returned(0,600));
        store(3,610);
        assert(!returned(0,620) && returned(1,620) && returned(2,620));
        assert(returned(1,999) && !returned(1,1000));
        cache.begin(true,true,21,1,start+1001ms);
        assert(!returned(2,1002) && !returned(3,1002));
        std::cout<<"PASS: three-pair sweep, exact inventory, eviction, age and permission change\n";
    }
    {
        namespace diag=chestdiag;
        diag::reset();
        diag::Tracker target;
        Target a{0,89891,64,0},b{0,89892,64,0},c{0,89893,64,0},d{0,89894,64,0};
        Preview original{a},next{d},partial{d};
        original.mate=b;original.slots.resize(54);
        original.slots[0]={"minecraft:apple",1};
        next.mate=c;next.slots.resize(54);
        partial.slots.resize(27);
        int reads=0;
        auto callback=[&](int ms,std::optional<Target> hit,Preview const* card=nullptr,bool enabled=true,bool cached=false){
            diag::Callback frame{target,start+ms*1ms};
            frame.observe(enabled,Sight{0,hit,{},{},6.,true},[&](Target key)->std::optional<Target>{
                ++reads;
                if(key==a)return b;
                if(key==b)return a;
                if(key==c)return d;
                if(key==d)return c;
                return {};
            });
            if(card)frame.drawn(*card,cached);
        };
        callback(0,a,&original,false);callback(1,{});callback(2,forEntity(0,123));
        std::ostringstream report;diag::write(report);
        assert(!reads && report.str().empty());
        callback(5,a,&original);callback(8,b,&original);
        callback(15,c);callback(18,c);callback(21,d,&original,true,true);
        callback(25,c,&partial);callback(30,c,&next,true,true);
        callback(55,d,&next);callback(70,c,&next);
        auto& s=diag::switched;
        assert(s.starts==1 && s.halves==4 && s.withBlank==1 && s.withWrong==1);
        assert(s.outcomes[diag::Blank]==2 && s.outcomes[diag::Matched]==2);
        assert(s.outcomes[diag::Cached]==1 && s.outcomes[diag::Partial]==1 && s.outcomes[diag::Wrong]==1);
        assert(s.first.count==1 && s.first.peak==40000000);
        callback(75,{});callback(80,a,&original);
        target.leave();callback(85,d,&next);
        callback(88,c,&next,false);callback(90,a,&original);
        assert(diag::initial.starts==4 && diag::initial.halves==1 && s.starts==1);
        diag::write(report);
        assert(report.str().find("HUD callbacks (not video frames)")!=std::string::npos);
        assert(report.str().find("first54=1 mean_ms=40 peak_ms=40")!=std::string::npos);
        assert(report.str().find("8989")==std::string::npos && report.str().find("apple")==std::string::npos);
        for(int ms:{10,130,144}){
            diag::Callback frame{target,start+ms*1ms};
            frame.result=diag::Placeholder;
            frame.indicator=ms>=120;
        }
        assert(diag::initial.withPlaceholder==1 && diag::initial.withIndicator==1);
        diag::reset();
        assert(diag::initial.withIndicator==0);
        std::cout<<"PASS: double chest HUD callback timing, halves, wrong replay, opt-out and aggregate privacy\n";
    }
    {
        using Step=ChestHandoff::Step;
        Target a{0,10,64,0},b{0,11,64,0},c{0,10,64,1},d{0,11,64,1};
        Preview prev{a};prev.mate=b;prev.slots.resize(54);
        Preview next{c};next.mate=d;next.slots.resize(54);
        for(int i=0;i<21;++i){
            ChestArrival early;
            auto old=prev,newBox=next;
            Sight before{0,a,{},{},4.,true},after{0,d,{},{},4.,true};
            auto when=start+49ms;
            switch(i){
                case 1:after.direct=c;when=start;break;
                case 2:when=start+50ms;break;
                case 3:when=start-1ms;break;
                case 4:after.direct=Target{0,10,64,-1};break;
                case 5:after.limit=0;break;
                case 6:before.limit=bodyReach+.01;break;
                case 7:before.direct.reset();break;
                case 8:after.dim=1;break;
                case 9:newBox.mate=a;break;
                case 10:newBox.slots.resize(27);break;
                case 11:old.pendingLoot=true;break;
                case 12:newBox.pendingLoot=true;break;
                case 13:old.mate.reset();break;
                case 14:after.direct.reset();break;
                case 15:after.limit=bodyReach+.01;break;
            }
            early.observe(newBox,old,before,8,9,27,start);
            if(i==19)std::swap(newBox.target,*newBox.mate);
            if(i==20)newBox.slots.clear();
            assert(early.take(newBox,after,8+(i==16),9+(i==17),27+(i==18),when)==(i<2));
            assert(!early.take(next,Sight{0,c,{},{},4.,true},8,9,27,start+49ms));
        }
        for(int mode=0;mode<10;++mode){
            ChestArrival early;
            Sight left{0,a,{},{},4.,true},right{0,b,{},{},4.,true},dest{0,d,{},{},4.,true};
            auto seam=sightLine(0,{},Point{11.,64.5,-3.8},Point{0,0,1},5.);
            early.observe(next,prev,mode==1?seam:left,8,9,27,start);
            assert(!early.take(next,right,8,9,27,start+5ms));
            assert(!early.take(next,left,8,9,27,start+12ms));
            assert(!early.take(next,seam,8,9,27,start+21ms));
            assert(early.revision && early.receipt==start);
            auto ray=seam;
            if(mode==2)ray.eye[0]=13.;
            if(mode==3)ray.direct=Target{0,11,64,-1};
            if(mode==4)ray.limit=3.;
            if(mode==5)ray.limit=bodyReach+.01;
            if(mode==6)ray.seamsChecked=true;
            if(mode==7)ray.dim=1;
            if(mode==8)ray.direct=forEntity(0,13);
            // Both rays can lack a direct block even when one misses the seam.
            assert(!early.take(next,ray,8,9,27,start+35ms,true));
            auto when=start+(mode==9?50ms:49ms);
            assert(early.take(next,dest,8,9,27,when)==(mode<2));
            assert(!early.take(next,dest,8,9,27,when));
        }
        std::cout<<"PASS: exact early response across original halves and positive seam, no ray-loss or deadline revival\n";
        for(int i=0;i<4;++i){
            ChestReturn cache;cache.begin(true,true,27,2,start);
            auto token=std::make_shared<int>(1);
            Sight ray{0,c,{},{},4.,true};
            auto saved=std::make_shared<Preview const>(next);
            cache.remember(saved,start,start,ray,"minecraft:chest",{},{},440,300,[&](Target)->ChestReturn::Lifetime{return token;});
            ChestHandoff pair{d,c};
            auto last=start+(i==1?600ms:400ms);
            auto show=[&](int ms){return cache.find(ray,pair,last+ms*1ms,last,440,300,[](auto const&){return true;});};
            assert(show(149) && show(150) && show(199));
            if(i==2)token.reset();
            if(i==3)last+=1ms;
            assert(bool(show(200))==(i==0 || i==1));
            if(!i)assert(show(219) && !show(220));
        }
        std::cout<<"PASS: 21 one-shot early delivery cases, four return continuity boundaries\n";
        for(int mode=0;mode<5;++mode){
            ChestReturn cache;cache.begin(true,true,27,2,start);
            auto token=std::make_shared<int>(1);
            Sight ray{0,c,{},{},4.,true};
            auto saved=std::make_shared<Preview const>(next);
            cache.remember(saved,start,start,ray,"minecraft:chest",{},{},440,300,[&](Target)->ChestReturn::Lifetime{return token;});
            auto last=start+749ms;
            auto show=[&](int ms){
                auto now=start+ms*1ms;
                cache.begin(true,true,27,2,now,c);
                return cache.find(ray,ChestHandoff{d,c},now,last,440,300,[&](auto const&){return mode!=4 || ms<800;});
            };
            if(mode!=1)assert(show(750) && show(799));
            if(mode==2)token.reset();
            if(mode==3)last+=1ms;
            if(mode==0)assert(show(800) && show(899) && !show(900));
            else assert(!show(800) && !show(801));
        }
        std::cout<<"PASS: expired receipts can only finish the same validated display, never restart it\n";
        ChestLatency response;response.observe(c,nullptr,start);
        assert(response.retry(start) && !response.retry(start+1ms) && !response.retry(start+349ms));
        assert(response.retry(start+350ms));
        response.observe(c,&next,start+460ms);
        int window=response.budget(true);
        assert(window>460 && response.budget(false)==200);
        PanelMotion motion;motion.width=800;motion.height=500;motion.seen=start;
        motion.shown.w=124;motion.lastBlock=a;
        ChestHandoff transfer;Sight sight{};sight.dim=0;sight.direct=c;
        auto sample=[&](int delay,bool valid){
            return transfer.update(&prev,motion,start+1ms*delay,800,500,sight,c,
              [&](Target){return std::pair{true,valid?std::optional<Target>{d}:std::nullopt};},window);
        };
        for(int n=0;n<1000;++n){
            assert(sample(15,true)==Step::Waiting);
            assert(sample(350,true)==Step::Waiting);
            assert(sample(355,false)==Step::Retire);
            assert(!transfer.first && !transfer.second);
            assert(sample(10,true)==Step::Waiting);
            assert(sample(window,true)==Step::Retire);
        }
        auto update=[&](int ms,std::optional<Target> hit,Target mate){
            Sight ray{};ray.dim=0;ray.direct=hit;
            return transfer.update(nullptr,motion,start+1ms*ms,800,500,ray,hit,
                [&](Target){return std::pair{true,std::optional<Target>{mate}};},window);
        };
        assert(sample(220,true)==Step::Waiting);
        assert(update(233,{},d)==Step::Waiting);
        assert(update(239,d,c)==Step::Waiting);
        assert(transfer.waitingSince==start+220ms);
        assert(update(313,{},c)==Step::Waiting);
        assert(update(314,{},c)==Step::Retire); // An empty ray must not renew itself.
        assert(sample(5,true)==Step::Waiting);
        assert(update(20,b,d)==Step::Retire); // New hit, old mate, pair was rebuilt.
        assert(sample(5,true)==Step::Waiting);
        assert(update(20,c,a)==Step::Retire); // Old hit, new mate.
        assert(sample(5,true)==Step::Waiting);
        assert(update(20,Target{1,10,64,1},Target{1,11,64,1})==Step::Retire);
        assert(sample(5,true)==Step::Waiting);
        assert(update(window-1,d,c)==Step::Waiting);
        assert(update(window,{},c)==Step::Retire);
        // After a quiet period, a single slow delivery must raise the budget
        // for the next transition even if the mean is still very low.
        auto measured=[&](int ms){
            response.observe(c,nullptr,start);
            response.observe(c,&prev,start+10ms);
            response.observe(c,&next,start+1ms*ms);
        };
        for(int n=0;n<20;n++)measured(50);
        assert(response.budget(true)==200);
        assert(response.shellBudget(true,true)==400);
        assert(response.shellBudget(true,false)==200 && response.shellBudget(false,true)==200);
        measured(510);
        assert(response.shellBudget(true,true)==response.budget(true));
        assert(response.budget(true)>=560 && response.budget(false)==200);
        window=response.budget(true);
        int delayed=0;
        for(int n=0;n<100;++n){
            assert(sample(10,true)==Step::Waiting);
            for(int i=20;i<=540;i+=10){
                if(i%30==0)assert(update(i,{},c)==Step::Waiting);
                else if(i%30==10)assert(update(i,c,d)==Step::Waiting);
                else assert(update(i,d,c)==Step::Waiting);
            }
            assert(sample(window,true)==Step::Retire);
            ++delayed;
        }
        measured(900);assert(response.budget(true)==650);
        for(int n=0;n<20;n++)measured(50);
        assert(response.budget(true)==200);
        std::cout<<"PASS: "<<delayed<<" alternating seam sweeps with delayed remote acquisition and stale replies\n";
        std::cout<<"PASS: adaptive remote handoff and 1000 detach/timeout cycles\n";
    }
    std::vector<std::string_view> blocks;
    for(auto const& spec:types::all){
        if(spec.group>=types::Cargo || (spec.id.starts_with("mob_") && spec.group==types::Status) ||
           spec.id=="last_seen")continue;
        blocks.push_back(spec.id);
    }
    for(int speed:{0,1,2})for(bool header:{true,false})for(bool tiny:{true,false}){
        Rig rig;auto& l=rig.l;
        l.transition=speed;l.showHeader=header;l.machineDetails=true;
        if(tiny){rig.w=155;rig.h=86;l.scale=1.5f;}
        for(int mask=0;mask<16;++mask){
            for(int i=0;i<4;++i){
                auto flag=extra::bit(31+i);
                if(mask&(1<<i))l.tools.flags|=flag;else l.tools.flags&=~flag;
            }
            rig.steady("minecraft:reeds","minecraft:bamboo");
            rig.steady("minecraft:bamboo_sapling","minecraft:sugar_cane");
            rig.steady("minecraft:kelp_plant","minecraft:bamboo");
        }
        l.tools.flags|=extra::bit(11)|extra::bit(12)|extra::bit(35);
        for(auto id:blocks){
            rig.steady(id,id);
            for(auto next:blocks)if(id!=next)rig.handoff(id,next);
        }
        // No owner on a vanilla connection, collapsed tools and timed-out
        // queries must all use their actual number of visible rows.
        rig.m={};
        assert(rig.draw("bamboo",1,true,0,false).extraHeight==0);
        rig.draw("bamboo",1,true,200);
        assert(rig.raw.extraHeight>0);
        rig.draw("bamboo",1,true,356);
        assert(rig.raw.extraHeight==0);
        l.tools.flags|=extra::bit(41);
        rig.draw("reeds",2,true,400);
        assert(rig.raw.extraHeight==0);
        l.tools.flags&=~extra::bit(41);
        rig.m={};
        rig.draw("reeds",1,false,0);
        auto old=rig.draw("reeds",1,false,250);
        auto next=rig.draw("chest",2,false,270);
        assert(!speed || PanelMotion::equal(next.shell(),old.frame));
        assert(next.entryScale==1.f);
        auto goal=rig.raw;
        auto end=rig.draw("chest",2,false,490);
        assert(!end.backdrop && PanelMotion::equal(end.frame,goal.frame));
        rig.m.customized=true;rig.m.durations[2]=0;
        assert(!rig.m.canReplay(start+491ms,speed,rig.w,rig.h,0,false));
    }
    std::cout<<"PASS: "<<checks<<" motion samples, "<<blocks.size()<<" block entries, all directed pairs, alternating stem heights, "
             <<"late details, ray gaps, clipping, offline clients and bounded expiry\n";
}

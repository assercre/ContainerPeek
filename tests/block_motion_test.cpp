// Standalone motion regression. Simulate a client sample, delayed owner data,
// ray misses and repeated transfers under the actual HUD layout and clock.
#include "../src/Presentation.h"
#include "../src/LastSeen.h"
#include "../src/ChestHandoff.h"
#include <cassert>
#include <iostream>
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
        using Step=ChestHandoff::Step;
        Target a{0,10,64,0},b{0,11,64,0},c{0,10,64,1},d{0,11,64,1};
        Preview prev{a};prev.mate=b;prev.slots.resize(54);
        Preview next{c};next.mate=d;next.slots.resize(54);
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

#include "../src/Presentation.h"
#include "../src/Performance.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace std::chrono_literals;

int main(){
    {
        Layout x;x.machineDetails=true;x.tools.flags|=extra::bit(10);
        Preview p{{0,10,40,0},false,std::vector<Slot>(5)};
        p.machine=machines::hopper(0,6,1);
        p.slots[0]={"minecraft:gold_ingot",4};
        extra::Dashboard d;int page=0;
        auto tick=[&](int ms,int in,int out){
            d.update(p,x,Clock::time_point{}+std::chrono::milliseconds(ms),true,page);
            assert(d.ledger.active && d.ledger.incoming==in && d.ledger.outgoing==out);
        };
        tick(0,0,0);tick(15,0,0);
        p.slots[0].count=2;p.slots[1]={"minecraft:gold_ingot",2};tick(45,0,0);
        p.slots[0]={"minecraft:apple",3};tick(95,3,2);
        std::swap(p.slots[0],p.slots[1]);tick(145,3,2);
        p.slots[1].count=1;tick(195,3,4);
        p.machine=machines::hopper(1,0,0);tick(245,3,4);
        p.target.x++;tick(295,0,0);p.slots[1].count=6;tick(990,0,0);
        // Same single item, simultaneous push and pull. Repeated render
        // passes must not multiply the inferred transfer.
        p.slots.assign(5,{});p.slots[0]={"minecraft:ladder",1};
        p.target.x++;p.machine=machines::hopper(0,2,0);tick(1000,0,0);
        p.machine=machines::hopper(0,8,0);tick(1100,1,1);
        assert(d.ledger.estimated);
        for(int ms=1101;ms<1200;++ms)tick(ms,1,1);
        p.machine=machines::hopper(0,1,0);tick(1450,1,1);
        p.machine=machines::hopper(0,8,0);tick(1500,2,2);
        p.machine=machines::hopper(0,1,0);tick(1850,2,2);
        p.machine=machines::hopper(0,8,0);p.slots[0].count=2;tick(1900,3,2);
        p.machine=machines::hopper(1,1,0);tick(1950,3,2);
        p.machine=machines::hopper(0,8,0);tick(2000,3,2);
        p.machine=machines::hopper(0,-1,0);tick(2050,3,2);
        p.machine=machines::hopper(0,8,0);tick(2100,3,2);
        p.machine=machines::hopper(0,1,0);tick(2150,3,2);
        p.machine=machines::hopper(0,8,0);tick(3000,0,0);
        assert(!d.ledger.estimated);
        x.tools.flags&=~extra::bit(10);
        d.update(p,x,Clock::time_point{}+3050ms,true,page);assert(!d.ledger.active);
        std::cout<<"PASS: hopper I/O quantity table, balanced item swap, unchanged frames, split, lock and target reset\n";
    }
    {
        using namespace extra;
        assert(handUser("minecraft:zombie") && handUser("vindicator") && handUser("zombie_pigman"));
        for(auto id:{"chicken","horse","spider","creeper","iron_golem"})assert(!handUser(id));
        std::vector<std::string> result;auto animal=gear::State{false,true,true};
        gear::append(result,{26,"需驯服"},loc::Lang::Chinese,animal);
        gear::append(result,{26,"需满血"},loc::Lang::Chinese,animal);
        gear::append(result,{29,"掉落参考 iron_ingot / poppy"},loc::Lang::Chinese,animal);
        gear::append(result,{28,"主手 golden_sword"},loc::Lang::Chinese,animal);
        assert(result.size()==1 && result.front()=="已驯服");
        gear::append(result,{26,"繁殖食物 golden_carrot / golden_apple / enchanted_golden_apple"},loc::Lang::Chinese,animal);
        assert(result.size()==4 && result[1].ends_with("金胡萝卜") && result[3].ends_with("附魔金苹果"));
        for(int i=0;i<5;++i){
            gear::append(result,{28,"主手 minecraft:golden_sword ×2"},loc::Lang(i),gear::State{true,false,true});
            assert(result.back().find('_')==std::string::npos && result.back().ends_with("×2"));
            if(i==2)assert(result.back().find("金の剣")!=std::string::npos);
        }
        std::cout<<"PASS: five-language gear names, separate food rows, tamed horses and filtered legacy text\n";
    }
    {
        using namespace extra;
        int count=0;
        for(auto const& spec:types::all){
            if(!types::animal(types::lookup(spec.id)))continue;
            auto diet=breeding::lookup(spec.id);
            bool none=spec.observationOnly || spec.id=="mule" || spec.id=="dolphin" || spec.id=="polar_bear" ||
                      spec.id=="happy_ghast" || spec.id=="tadpole" || livestock::waterMob(spec.id) ||
                      spec.id=="parrot" || spec.id=="bat" || spec.id=="allay" || spec.id.ends_with("_golem") ||
                      spec.id=="warden" || spec.id=="wandering_trader" ||
                      spec.id=="zombie_nautilus" || spec.id=="creaking" || spec.id=="slime" || spec.id.ends_with("_cube");
            assert(bool(diet)!=none);
            if(!diet)continue;
            assert(breeding::lookup("minecraft:"+std::string(spec.id))==diet);
            assert(!breeding::lookup("custom:"+std::string(spec.id)));
            ExtraData input;
            breeding::hints(input,diet,false,true);
            auto original=input;breeding::hints(input,diet,false,true);assert(input==original);
            for(int lang=0;lang<5;++lang)for(int stage=0;stage<5;++stage){
                Dashboard d;
                Layout cfg;cfg.language=loc::Lang(lang);cfg.machineDetails=true;cfg.showProgress=true;
                cfg.tools.flags|=bit(26);int page=0;
                Preview animal{forEntity(0,402)};
                animal.info=animalStage(stage==0);
                if(stage>=2)machines::breed(animal.machine,stage==4?92:0,stage==3?88:0,6000);
                if(stage==1 || stage==3)animal.extra=input;
                auto state=gear::State{false,stage>=2,true,diet};
                d.update(animal,cfg,Clock::time_point{}+20ms,false,page,false,false,state);
                auto first=d.lines;
                assert(!d.lines.empty());
                if(diet->tame && !lang){
                    assert(first.front()==(stage>=2?"已驯服":"驯服后才能繁殖"));
                    if(spec.id=="horse" || spec.id=="donkey"){
                        assert(first.size()==4 && d.rows()==4);
                        assert(first[2]=="金胡萝卜、金苹果" && first[3]=="附魔金苹果");
                    }
                }
                if(spec.id=="bee" && !lang)assert(first.size()==1 && first[0]=="繁殖食物  花");
                if(spec.id=="axolotl" && !lang)assert(first.back()=="繁殖食物  热带鱼桶");
                d.clear();animal.extra={};
                d.update(animal,cfg,Clock::time_point{}+50ms,false,page,false,false,state);
                assert(d.lines==first);
                cfg.tools.flags&=~bit(26);
                d.update(animal,cfg,Clock::time_point{}+60ms,false,page,false,false,state);
                assert(d.lines.empty());
                ++count;
            }
        }
        assert(breeding::lookup("trader_llama")==breeding::lookup("llama"));
        assert(count==(std::size(breeding::diets)+1)*25);
        std::cout<<"PASS: "<<count<<" vanilla breeding panels, fallback, save reload, tamed and wild conditions, tool toggles\n";
    }
    Layout l;
    Clock::time_point start{};start+=100s;
    Preview p{{0,1,2,3},false,std::vector<Slot>(54)};
    p.slots[0]={"minecraft:stone",32};p.slots[1]={"minecraft:stone",62};
    p.slots[2]={"minecraft:stone",5};p.slots[2].title="custom";
    assert(extra::room(p,0,64)==51*64+34);
    assert(extra::room(p,2,64)==51*64);
    assert(extra::room(p,3,64)==-1);
    extra::Dashboard d;
    int page=0;
    d.update(p,l,start,false,page);d.collect(p,false);
    assert(!d.changes && d.slots[0].count==32);
    p.slots[0].count=64;p.slots[1].count=46;p.slots[2]={};
    d.update(p,l,start+50ms,false,page);d.collect(p,false);
    assert(d.changes==7 && d.slots[0].diff==32 && d.slots[1].diff==-16 && d.slots[2].diff==-5);
    assert(d.slots[0].shown.get(start+125ms)>32 && d.slots[0].shown.get(start+125ms)<64);
    d.update(p,l,start+1s,false,page);d.collect(p,true);assert(!d.changes);
    auto steady=d.slots[0].changed;
    for(int i=0;i<10000;i++){
        d.update(p,l,start+1s+std::chrono::milliseconds(i),false,page);d.collect(p,true);
    }
    assert(d.slots[0].changed==steady && !d.changes);
    p.target.x++;p.slots[1].count=60;
    d.update(p,l,start+13s,false,page);d.collect(p,false);assert(!d.changes);
    d.clear();assert(!d.target && !d.changes);
    std::cout<<"PASS: 54 slots, storage estimate, +32 / -16, target change and 10000 cached frames\n";
    extra::Trace s;
    s.push(0,start);s.push(15,start+50ms);s.push(0,start+150ms);s.push(8,start+300ms);
    assert(s.high==100 && s.period==250 && s.count==7 && s.label(l.language).find("4.00 Hz")!=std::string::npos);
    for(int i=7;i<1000;++i)s.push(i%16,start+50ms*i);
    assert(s.count==40 && s.samples[(s.pos+39)%40]==999%16);
    s.push(-1,start+60s);assert(!s.count && s.period<0 && s.high<0);
    s.push(15,start+61s);s.push(0,start+62s);assert(s.high<0);
    extra::FramePace pace;
    pace.sample(start);for(int i=1;i<=9;++i)pace.sample(start+50ms*i);
    assert(pace.reduced);for(int i=1;i<=25;++i)pace.sample(start+450ms+i*16ms);
    assert(!pace.reduced);
    perf209::buckets[perf209::Menu].record(1000000);
    perf209::buckets[perf209::Bars].record(2400000);
    auto fields=perf209::drain();
    assert(fields.find("UI 1.00/1.00")!=std::string::npos && fields.find("HP 2.40/2.40")!=std::string::npos);
    assert(perf209::drain().empty());
    Performance perf;perf.setWatch(true);
    for(int i=0;i<=3000;++i)perf.watchSample(start+10ms*i,i%100==0?5.:.25);
    assert(perf.summary.find("31/3001")!=std::string::npos && !perf.totalFrames);
    perf.setWatch(false);assert(perf.summary.empty());
    std::cout<<"PASS: 40-bin trace, observed edges and invalidation, frame recovery, 30 s aggregation\n";
    l.tools.flags=extra::all;
    for(int i=0;i<25;++i)p.extra.add(21,"trade "+std::to_string(i));
    p.extra.signal=9;assert(p.extra.lines.size()==24);
    d.update(p,l,start,false,page);assert(d.rows()==0);
    page=12;d.update(p,l,start+100ms,true,page);assert(page==3 && d.shown()==3 && d.rows()==6);
    auto bare=Layout{};bare.x=.5f;bare.y=1.f;bare.dy=0;
    Plan plan;plan.build(p,"chest",bare);
    for(float w:{165.f,320.f,417.f,680.f,1280.f})for(float h:{100.f,180.f,356.f,768.f})for(float scale:{.35f,.8f,1.5f})
    for(int n=0;n<=8;++n){
        bare.scale=scale;
        auto a=cardFor(p,w,h,bare,plan,true,{},n);
        extra::placeAboveHud(a,w,h,true);
        auto& g=a.frame;
        assert(g.x>0 && g.y>0 && g.x+g.w<=w && g.y+g.h<=h);
        assert(a.content.y+a.content.h<=g.y+g.h-a.extraHeight+.01f);
    }
    auto card=cardFor(p,480,320,bare,plan);
    PanelMotion motion;motion.customized=true;motion.durations={0,0,0};
    motion.move(card,1,480,320,start,p.target);assert(card.entryScale==1.f);
    card=cardFor(p,480,320,bare,plan,true,{},3);
    motion.move(card,1,480,320,start+1ms,Target{0,4,5,6});
    assert(card.change==1.f && motion.shown.h==card.frame.h && !motion.waiting(start+2ms));
    assert(extra::harvest(BlockInfo{InfoKind::Plant,7,7,uint8_t(PlantStage::Crop)}));
    assert(!extra::harvest(BlockInfo{InfoKind::Plant,15,15,uint8_t(PlantStage::Segment)}));
    std::cout<<"PASS: 540 footer/viewport layouts, paging, detail hold, zero-duration transitions, harvest vs segment\n";
}

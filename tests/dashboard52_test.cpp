#include "../src/Presentation.h"
#include "../src/Performance.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace std::chrono_literals;

int main(){
    {
        Card c{};
        c.frame.x=5;c.frame.y=40;c.frame.w=100;c.frame.h=90;
        c.content=c.frame;c.detailTop=45;c.healthTop=60;
        std::array<float,4> empty{},occupied{5,190,35,190};
        extra::avoidPanels(c,640,360,{empty,empty,empty,empty,empty,empty});
        assert(c.frame.x==5 && c.frame.y==40);
        extra::avoidPanels(c,640,360,{occupied,empty,empty,empty,empty,empty});
        assert(c.frame.x>=193 || c.frame.y>=193);
        assert(c.content.x==c.frame.x && c.content.y==c.frame.y);
        assert(c.detailTop==c.frame.y+5 && c.healthTop==c.frame.y+20);
        assert(c.frame.x+100<=640 && c.frame.y+90<=360);
        std::cout<<"PASS: preview avoids reserved panels, preserves offsets and empty layout\n";
    }
    {
        Layout x;x.machineDetails=true;x.tools.flags|=extra::bit(10);
        Preview p{{0,10,224,14},false,std::vector<Slot>(27)};
        extra::Dashboard d;int page=0;
        auto tick=[&](int ms,std::string_view type,bool cached=false){
            d.update(p,x,Clock::time_point{}+std::chrono::milliseconds(ms),true,page,false,false,{},false,type);
            d.collect(p,cached);
        };
        auto baseline=[&](int stock){
            assert(!d.changes && d.slots[0].diff==0 && d.slots[0].count==p.slots[0].count);
            assert(d.production.active && !d.production.visible() && d.production.stock==stock);
            assert(d.production.seconds(.5)==-1 && d.production.elapsed()==0);
        };
        tick(0,"minecraft:chest");
        p.slots.assign(27,Slot{"minecraft:stone",64});
        for(int i=1;i<=4;++i)tick(i*500,"chest");
        assert(d.changes==0 && d.production.in==1728 && d.production.seconds(.5)==2);
        // The switch occurs inside the production sampling interval.
        p.slots.assign(5,{});p.machine=machines::hopper(0,6,1);
        tick(2010,"minecraft:hopper",true);baseline(0);
        assert(d.ledger.active && !d.ledger.incoming && !d.ledger.outgoing);
        p.slots[0]={"minecraft:diamond",50};tick(2200,"hopper");
        assert(d.production.in==50 && !d.production.out && d.ledger.incoming==50 && !d.ledger.outgoing);
        assert(d.changes==1 && d.slots[0].diff==50);
        p.slots.assign(27,{});p.machine={};
        tick(2210,"chest");baseline(0);assert(!d.ledger.active);
        p.slots[0]={"minecraft:carrot",3};tick(2400,"chest");
        p.slots[0].count=8;tick(2410,"barrel");baseline(8);
        p.slots.assign(5,{});tick(2420,"");baseline(0);
        p.slots.assign(27,{});tick(2430,"");baseline(0);
        // Merging, splitting and replacing the second half change the grid.
        // Looking at the opposite half of one intact double chest does not.
        p.mate=Target{0,11,224,14};p.slots.assign(54,Slot{"minecraft:stone",64});
        tick(2450,"chest");baseline(3456);
        std::swap(p.target,*p.mate);p.slots[0].count=60;tick(2650,"minecraft:chest");
        assert(d.production.out==4 && !d.production.in && d.slots[0].diff==-4);
        std::swap(p.target,*p.mate);p.mate=Target{0,9,224,14};
        tick(2660,"chest");baseline(3452);
        p.slots.resize(27);p.mate.reset();tick(2670,"chest");baseline(1724);
        p.slots.resize(9);tick(2680,"dropper");baseline(572);
        p.slots[0].count=56;tick(2880,"dropper");assert(d.production.out==4);
        tick(2890,"dispenser");baseline(568);
        p.slots.resize(3);tick(2900,"furnace");
        p.slots[0].count=55;tick(2910,"minecraft:lit_furnace");assert(d.slots[0].diff==-1);
        std::cout<<"PASS: inventory identity, full chest to hopper, same-size swaps and double chest rebasing\n";
    }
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
        // Short stalls rebase the cooldown without estimating a transfer.
        p.machine=machines::hopper(0,8,0);tick(3000,3,2);
        assert(d.ledger.estimated);
        p.slots[0].count=6;tick(4010,3,2);
        p.slots[0].count=5;tick(4060,3,3);
        tick(5400,0,0);
        assert(!d.ledger.estimated);
        x.tools.flags&=~extra::bit(10);
        d.update(p,x,Clock::time_point{}+5450ms,true,page);assert(!d.ledger.active);
        std::cout<<"PASS: hopper I/O quantity table, balanced item swap, unchanged frames, split, lock and target reset\n";
    }
    {
        Layout l;l.machineDetails=true;l.tools.flags=extra::bit(10)|extra::bit(12);
        Preview p{{0,20,224,9},false,std::vector<Slot>(5)};
        p.machine=machines::hopper(0,1,1);
        Preview cow{forEntity(0,20)};
        extra::Dashboard d;int page=0;
        auto sample=[&](int ms,Preview const& q,std::string_view key){
            d.update(q,l,Clock::time_point{}+ms*1ms,true,page,false,false,{},false,key);
        };
        p.slots[0]={"minecraft:iron_ingot",20};sample(0,p,"hopper");
        p.slots[0].count=30;sample(300,p,"hopper");
        sample(800,p,"hopper");sample(1300,p,"hopper");sample(1800,p,"hopper");sample(2200,p,"hopper");
        assert(d.production.seconds(.5)>0);
        p.slots[0].count=29;sample(2210,p,"hopper");
        assert(d.production.in==10 && d.production.out==1 && d.production.seconds(.5)<0);
        sample(2600,p,"hopper");assert(d.production.seconds(.5)<0);
        p.slots[0].count=28;sample(3500,p,"hopper");
        assert(d.production.in==10 && d.production.out==2 && d.production.estimated);
        assert(d.ledger.incoming==10 && d.ledger.outgoing==2 && d.ledger.estimated);
        sample(3520,cow,"cow");assert(d.interrupted && !d.production.active && !d.ledger.active);
        auto unsynced=p;unsynced.machine={};
        sample(4200,unsynced,"hopper");assert(d.interrupted && !d.ledger.active);
        p.slots[0].count=20;p.machine=machines::hopper(0,8,1);
        sample(4300,p,"minecraft:hopper");sample(4310,p,"hopper");
        assert(!d.interrupted && d.production.in==10 && d.production.out==2 && d.production.seconds(.5)<0);
        assert(d.ledger.incoming==10 && d.ledger.outgoing==2 && d.ledger.estimated && d.production.estimated);
        p.slots[0].count=21;sample(4500,p,"hopper");
        assert(d.production.in==11 && d.production.out==2 && d.production.seconds(.5)>0);
        assert(d.ledger.incoming==11 && d.ledger.outgoing==2);
        sample(4600,cow,"cow");sample(4700,p,"dispenser");
        assert(!d.interrupted && !d.production.visible() && !d.ledger.incoming && !d.ledger.outgoing);
        std::cout<<"PASS: hopper interrupted inventory and cooldown, ETA suppression on reverse flow\n";
    }
    {
        // Live sequence: 50 in, 50 out, eight natural pulls, then a render
        // stall between seven and four remaining. Both totals must end at 58.
        Layout l;l.machineDetails=true;l.tools.flags=extra::bit(10)|extra::bit(12);
        Preview p{{0,20,224,9},false,std::vector<Slot>(5)};
        p.machine=machines::hopper(0,1,1);
        extra::Dashboard d;int page=0;
        auto tick=[&](int ms,int stock,int in,int out,bool estimate=false){
            p.slots[0]=stock?Slot{"minecraft:stone",uint8_t(stock)}:Slot{};
            d.update(p,l,Clock::time_point{}+ms*1ms,true,page,false,false,{},false,"hopper");
            d.collect(p,false);
            assert(d.ledger.incoming==in && d.ledger.outgoing==out && d.ledger.estimated==estimate);
            assert(d.production.in==in && d.production.out==out && d.production.estimated==estimate);
        };
        tick(0,0,0,0);tick(200,50,50,0);tick(500,0,50,50);
        for(int i=1;i<=8;i++)tick(500+400*i,i,50+i,50);
        assert(d.production.seconds(.5)>0);
        tick(4100,7,58,51);assert(d.production.seconds(.5)<0);
        p.machine=machines::hopper(0,8,1);
        tick(5162,4,58,54,true);
        assert(d.slots[0].diff==-3 && d.production.seconds(.5)<0);
        for(int i=1;i<20;++i)tick(5162+i,4,58,54,true);
        for(int i=1;i<=4;++i)tick(5162+400*i,4-i,58,54+i,true);
        assert(d.production.summary(0,loc::Lang::Chinese).starts_with("+58  −58  (估算)"));
        assert(d.production.summary(0,loc::Lang::English).starts_with("+58  −58  (est.)"));
        tick(8200,0,0,0);
        std::cout<<"PASS: hopper stall -3, repeated frames, empty +58 -58, estimate and long-gap reset\n";
    }
    {
        Layout l;l.machineDetails=true;l.tools.flags=extra::bit(10);
        for(int gap:{649,650,651,1250,1251}){
            Preview p{{0,20,224,9},false,std::vector<Slot>(5)};
            extra::Dashboard d;int page=0;
            auto tick=[&](int ms,int count,int cooldown){
                p.machine=machines::hopper(0,cooldown,1);
                p.slots[0]={"minecraft:gold_ingot",uint8_t(count)};
                d.update(p,l,Clock::time_point{}+ms*1ms,true,page,false,false,{},false,"minecraft:hopper");
            };
            tick(0,1,1);tick(200,2,1);tick(200+gap,5,8);
            bool estimated=gap>=650 && gap<=1250;
            int moved=gap<=1250?4:0;
            assert(d.production.in==moved && d.ledger.incoming==moved);
            assert(!d.production.out && !d.ledger.outgoing && d.production.estimated==estimated && d.ledger.estimated==estimated);
        }
        std::cout<<"PASS: verified device inflow at 649, 650, 651, 1250 and 1251 ms\n";
    }
    {
        Layout l;l.machineDetails=true;l.tools.flags=extra::bit(10);
        for(int mode=0;mode<8;++mode){
            Preview p{{0,20,224,9},false,std::vector<Slot>(5)};
            p.machine=machines::hopper(0,1,1);
            extra::Dashboard d;int page=0;
            auto tick=[&](int ms,std::string_view type,bool frozen=false){
                d.update(p,l,Clock::time_point{}+ms*1ms,true,page,frozen,false,{},false,type);
            };
            p.slots[0]={"minecraft:iron_ingot",6};tick(0,mode==0?"":"hopper");
            p.machine=machines::hopper(0,8,1);
            p.slots[0]={"minecraft:gold_ingot",3};
            switch(mode){
            case 2:p.target.x++;break;
            case 3:p.target.dim++;break;
            case 4:tick(50,"hopper",true);break;
            case 5:p.slots[1]={"minecraft:stone",3};break; // Net zero.
            case 6:p.slots[0]={"minecraft:iron_ingot",6};break; // Cooldown jump only.
            case 7:p.slots[1]={"minecraft:stone",1};break; // Net -2, not +4/-6.
            }
            tick(950,mode==1?"":"hopper");tick(970,"hopper");
            int out=mode==7?2:0;
            assert(!d.production.in && !d.ledger.incoming);
            assert(d.production.out==out && d.ledger.outgoing==out);
            assert(d.production.estimated==bool(out) && d.ledger.estimated==bool(out));
        }
        std::cout<<"PASS: no gap guesses across missing types, target changes, freeze, swaps or cooldown restarts\n";
    }
    {
        struct TestHud {
            extra::Dashboard dashboard;
            void clear(){dashboard.clear();}
        } hud;
        auto& d=hud.dashboard;
        Layout l;l.machineDetails=true;l.tools.flags=extra::bit(10)|extra::bit(12);
        l.filters.setGroup(types::index("cow",true),true);
        Preview p{{0,20,224,9},false,std::vector<Slot>(5)};
        int page=0;
        auto tick=[&](int ms,Preview const& item){
            d.update(item,l,Clock::time_point{}+ms*1ms,true,page,false,false,{},false,"hopper");
        };
        p.machine=machines::hopper(0,1,1);tick(0,p);
        p.slots[0]={"minecraft:stone",50};tick(200,p);
        assert(extra::filteredBlocker(hud,forEntity(0,22),"cow",l,Clock::time_point{}+250ms,true));
        tick(800,Preview{p.target});assert(d.interrupted && !d.ledger.active);
        p.slots[0]={"minecraft:gold_ingot",45};p.machine={};tick(860,p);
        assert(d.interrupted && !d.production.active);
        p.machine=machines::hopper(0,8,1);tick(920,p);
        assert(!d.interrupted && d.ledger.incoming==50 && !d.ledger.outgoing && !d.ledger.estimated);
        assert(d.production.in==50 && !d.production.out && !d.production.estimated);
        p.slots[0].count=44;tick(1030,p);
        assert(d.production.out==1 && d.ledger.outgoing==1);
        std::cout<<"PASS: filtered hopper restores prior totals after status and grid, no guesses while occluded\n";
    }
    {
        using namespace extra;
        constexpr auto cn=loc::Lang::Chinese;
        assert(signalRow(16,"配方 oak_planks",cn)=="配方 橡木木板");
        assert(signalRow(16,"上次配方 minecraft:chest",cn)=="上次配方 箱子");
        assert(signalRow(16,"缺少 minecraft:oak_log ×3",cn)=="缺少 橡木原木 ×3");
        assert(signalRow(16,"配方 crafting_table",cn)=="配方 工作台");
        assert(signalRow(16,"缺少 iron_ingot ×2",cn)=="缺少 铁锭 ×2");
        assert(signalRow(16,"配方 iron_block",cn)=="配方 铁块");
        assert(signalRow(16,"上次配方 oak_planks",loc::Lang::English)=="Previous recipe Oak Planks");
        assert(signalRow(16,"没有匹配配方",loc::Lang::English)=="No matching recipe");
        assert(signalRow(17,"配方 oak_planks",cn)=="配方 oak_planks");
        for(int i=0;i<5;++i){
            auto language=loc::Lang(i);
            for(auto key:{"oak_planks","spruce_planks","birch_planks","jungle_planks","acacia_planks",
                          "dark_oak_planks","mangrove_planks","cherry_planks","pale_oak_planks","warped_planks",
                          "crimson_planks","bamboo_planks","oak_log","spruce_log","birch_log","jungle_log",
                          "acacia_log","dark_oak_log","mangrove_log","cherry_log","pale_oak_log","crimson_stem",
                          "warped_stem","bamboo_block","stick","bucket","torch","redstone","bread","firework_rocket"}){
                auto name=recipeItem(key,language);
                assert(name!=key && !name.empty() && name.find('_')==name.npos);
                assert(signalRow(16,std::string("缺少 ")+key+" ×12",language).ends_with(name+" ×12"));
                std::string_view id=key;
                if(id.ends_with("_log") || id.ends_with("_stem") || id=="bamboo_block"){
                    auto stripped=recipeItem(std::string("stripped_")+key,language);
                    assert(stripped!=name && !stripped.empty() && stripped.find('_')==stripped.npos);
                }
            }
            for(auto key:{"example:oak_planks","example:hopper","unlisted_item","minecraft:unknown_part"}){
                assert(signalRow(16,std::string("配方 ")+key,language).ends_with(key));
                assert(signalRow(16,std::string("缺少 ")+key+" ×5",language).ends_with(std::string(key)+" ×5"));
            }
        }
        auto& recipes=gear::names[size_t(cn)];
        recipes["planks.oak"]="旧键木板";recipes["log.birch"]="旧键原木";
        assert(signalRow(16,"配方 oak_planks",cn)=="配方 旧键木板");
        assert(signalRow(16,"缺少 birch_log ×2",cn)=="缺少 旧键原木 ×2");
        recipes["oak_planks"]="本地木板";recipes["example:oak_planks"]="第三方重名";
        assert(signalRow(16,"配方 oak_planks",cn)=="配方 本地木板");
        assert(signalRow(16,"配方 example:oak_planks",cn)=="配方 example:oak_planks");
        for(auto id:{"planks.oak","log.birch","oak_planks","example:oak_planks"})recipes.erase(id);
        std::cout<<"PASS: crafter output, previous recipe, missing materials, all wood variants, 5 languages, resource precedence and unknown IDs\n";
        assert(signalRow(11,"设备 hopper 37 223 24 · 9/15",loc::Lang::Chinese)=="设备 漏斗 37 223 24 · 9/15");
        assert(signalRow(11,"设备 dropper 33 223 26 · 11/15",loc::Lang::Chinese)=="设备 投掷器 33 223 26 · 11/15");
        assert(signalRow(11,"设备 example:hopper 1 2 3",loc::Lang::Chinese)=="设备 example:hopper 1 2 3");
        for(auto key:{"unpowered_comparator","unpowered_repeater","observer","hopper","dispenser","dropper"})
            for(int i=0;i<5;++i){
                auto row=signalRow(11,std::string("设备 ")+key+" 1 2 3 · 0/15",loc::Lang(i));
                assert(row.find(key)==std::string::npos && row.ends_with(" 1 2 3 · 0/15"));
            }
        constexpr std::string_view lapis[]={"青金石","Lapis Lazuli","ラピスラズリ","청금석","Ngọc lưu ly"};
        for(int i=0;i<5;++i){
            assert(gear::item("minecraft:lapis_lazuli",loc::Lang(i))==lapis[i]);
            assert(gear::item("lapis_lazuli",loc::Lang(i))==lapis[i]);
        }
        auto& zh=gear::names[size_t(loc::Lang::Chinese)];
        zh.emplace("lapis_lazuli","资源包名称");
        assert(gear::item("minecraft:lapis_lazuli",loc::Lang::Chinese)=="资源包名称");
        zh.erase("lapis_lazuli");
        assert(gear::item("example:lapis_lazuli",loc::Lang::Chinese)!="青金石");
        std::cout<<"PASS: lapis lazuli in five languages, resource priority and namespace isolation\n";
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
    // Pulse timing and observation coverage use separate rows.
    page=12;d.update(p,l,start+100ms,true,page);assert(page==3 && d.shown()==6 && d.rows()==10);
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

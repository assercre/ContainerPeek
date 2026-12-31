#include "../src/Presentation.h"
#include "../src/AnimalPreview.h"
#include "../src/SpawnRules.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace peek::livestock;
using namespace std::chrono_literals;
int main(){
    Layout l;
    l.showProgress=true;
    {
    Plan plan;
    int configurations=0;
    for(bool priority:{false,true})for(bool enabled:{false,true})for(bool sameMob:{false,true})
    for(bool lamium:{false,true})for(bool progress:{false,true})for(bool known:{false,true}){
        auto layout=l;
        layout.tools.overheadHealth=false;
        layout.tools.preferPreviewHealth=priority;
        layout.filters.disabled[types::lookup("mob_health")]=!enabled;
        layout.showProgress=progress;
        Preview mob{forEntity(0,78)};
        if(known)mob.health=Health{12,20};
        plan.build(mob,"zombie",layout);
        bool own=layout.tools.previewHealth(layout.filters.allows("mob_health"),sameMob && lamium);
        auto card=cardFor(mob,360,180,layout,plan,true,own?mob.health:std::nullopt,1);
        assert(bool(card.health)==(enabled && known && (!lamium || !sameMob || priority)));
        if(card.health)assert(card.health->current==12 && card.health->maximum==20);
        ++configurations;
    }
    std::cout<<"PASS: "<<configurations<<" Lamium, pin, preview priority, filters, progress and missing-health cases\n";
    }
    int species=0;
    for(auto const& item:types::all)if(item.group>=types::Friendly){
        ++species;
        auto hint=spawnHint(item.id);
        assert(!hint.empty() && hint==spawnHint(std::string("minecraft:")+std::string(item.id)));
        for(int i=0;i<5;++i){
            auto lang=loc::Lang(i);
            assert(loc::catalog().find(hint) && !loc::word(hint,lang).empty());
            assert(loc::catalog().find(item.label) && !loc::word(item.label,lang).empty());
        }
    }
    assert(species==88 && spawnHint("minecraft:player").empty());
    for(auto id:{"spider","cave_spider"})assert(types::all[types::lookup(id)].group==types::Hostile);
    for(auto id:{"hopper","dispenser","dropper","crafter"})assert(types::all[types::lookup(id)].group==types::Machinery);
    int states=0;
    for(auto const& e:types::all)if(e.group==types::Status)++states;
    assert(states==5 && !types::cropPlant(types::all[types::lookup("farmland")]));
    for(auto id:{"last_seen","job_site","mob_spawn","mob_retention","mob_health"})assert(types::all[types::lookup(id)].group==types::Status);
    for(auto id:{"trapped_chest","double_trapped_chest"})assert(types::all[types::lookup(id)].group==types::Storage);
    for(auto id:{"beehive","bee_nest","mob_spawner","farmland"})assert(types::all[types::lookup(id)].group==types::Displays);
    assert(types::all[types::lookup("pufferfish")].group==types::Neutral);
    for(bool hp:{false,true})for(bool owned:{false,true})for(bool cargo:{false,true}){
        Preview raw{forEntity(0,2)};
        if(hp)raw.health=Health{9,10};
        if(owned){raw.info=animalStage(false);machines::breed(raw.machine,0,0,0);}
        if(cargo){raw.localAge=animalStage(false);raw.slots.push_back({"minecraft:saddle",1});}
        raw.extra.add(26,"不会自然刷掉");raw.extra.mark(22,1,2,3,0xffad45);
        auto copy=withoutProgress(raw);
        assert(!copy.info && !copy.localAge && copy.machine.readout.kind==Meter::Idle);
        assert(copy.extra==raw.extra && copy.slots==raw.slots && copy.health==raw.health && copy.target==raw.target);
    }
    std::cout<<"PASS: 88 spawn hints, five languages and independent mob progress, health and equipment\n";
    assert(types::all[types::lookup("villager_v2")].group==types::Friendly);
    assert(types::all[types::lookup("zombie_villager_v2")].group==types::Hostile);
    assert(!types::animal(types::lookup("villager_v2")));
    assert(!types::animal(types::lookup("zombie_villager_v2")));
    assert(types::all[types::lookup("wolf")].group==types::Neutral);
    for(auto id:{"slime","magma_cube"}){
        assert(!speciesName(id).empty());
        assert(splitStage(.52f).primary=="小型 · 不可分裂");
        assert(splitStage(1.04f).primary=="中型 · 还能分裂 1 次");
        assert(splitStage(2.08f).primary=="大型 · 还能分裂 2 次");
    }
    for(bool instant:{true,false})for(bool saved:{true,false})for(bool disappears:{true,false}){
        auto label=persistence(saved,disappears,instant);
        assert(isPersistence(label));
        assert(label==(instant?"正在移除":saved?"不会自然刷掉":disappears?"远离后可能刷掉":"无自然刷掉规则"));
    }
    assert(speciesName("minecraft:warden")=="监守者" && speciesName("wandering_trader")=="流浪商人");
    for(bool named:{true,false}){
        auto linked=creakingFacts(Binding::Linked,named,false);
        assert(linked.primary=="已绑定树心" && (linked.reason3.find("34")!=std::string_view::npos)==!named);
        assert(creakingFacts(Binding::Independent,named,false).retention=="天亮不会消失");
        assert(creakingFacts(Binding::Unknown,named,false).retention=="消失条件待确认");
        assert(creakingFacts(Binding::Linked,named,true).primary=="正在崩解");
        auto w=wardenFacts(named,false,false,false,false,false);
        assert(w.retention.starts_with("已命名")==named);
        assert(wardenFacts(named,true,false,false,false,false).primary=="正在钻地");
        assert(wardenFacts(named,false,false,false,true,false).primary=="正在嗅探");
        assert(wardenFacts(named,false,true,false,false,false).primary=="正在钻出地面");
    }
    assert(traderFacts(false,true).primary=="商品已售罄");
    assert(traderFacts(true,false).primary=="行商时间已到");
    assert(llamaRetention(Lead::Trader,"不会自然刷掉")=="商人牵着 · 会随商人离开");
    assert(llamaRetention(Lead::Loose,"远离后可能刷掉")=="已脱绳 · 远离后可能刷掉");
    assert(llamaRetention(Lead::Other,"不会自然刷掉")=="已换牵绳 · 不跟商人离开");
    for(bool roof:{false,true}){
        auto hot=snow(1.1f,false,!roof,false,!roof);
        assert(hot.primary=="此地太热，无法生存");
        assert(hot.hint==(roof?"头顶有遮挡 · 可挡雨":"头顶无遮挡"));
        assert(hot.exposure==(roof?"没有淋雨":"正在淋雨"));
    }
    assert(snow(1.1f,true,false,false,false).primary=="高温 · 抗火保护中");
    assert(snow(1.f,false,true,true,true).exposure=="正在接触水");
    assert(duplicateSeconds(6000,1)==300 && duplicateSeconds(6000,5999)==1 && duplicateSeconds(6000,6001)==0);
    assert(iron(1,100).hint=="铁锭 × 4" && iron(100,100).primary=="无需修复");
    assert(aquatic("pufferfish",true,2).hint=="完全膨胀");
    assert(aquatic("cod",false,0).primary.starts_with("离水"));
    assert(oxidation("weathered")=="锈蚀");
    auto now=Clock::time_point{}+100s;
    auto t=forEntity(0,773);
    Arrival gate;
    assert(gate.firstSample(t,true,now,false));
    assert(!gate.firstSample(t,false,now+30ms,false));
    assert(!gate.firstSample(t,true,now+60ms,false));
    assert(!gate.firstSample({},false,now+65ms,false));
    assert(gate.firstSample(t,true,now+70ms,true));
    assert(!gate.firstSample(t,true,now+216ms,true));
    Preview p{t};p.slots.resize(16);p.slots.front()={"minecraft:saddle",1};p.slots[3]={"minecraft:stone",20};
    p.health=Health{19,20};p.localAge=animalStage(false);
    for(auto id:{"llama","trader_llama","donkey","mule"}){
        auto v=withoutCargo(p,id,{});
        assert(v.slots.size()==size_t(saddleMount(id)) && v.health==p.health);
        assert(v.slots.empty()?v.info==p.localAge:saddle(v.slots.front()));
    }
    for(auto id:{"camel","camel_husk"})assert(withoutCargo(p,id,{}).slots.size()==1);
    extra::gear::State state{false,false,true};
    assert(status(*p.localAge,p.machine,"ocelot",state).text=="先喂生鱼获得信任");
    assert(status(*p.localAge,p.machine,"turtle",state).text=="给两只海龟喂海草");
    state.facts.egg=true;
    assert(status(*p.localAge,p.machine,"turtle",state).text.starts_with("怀卵"));
    state.facts={};state.facts.remaining=11;
    assert(status(*p.localAge,p.machine,"allay",state).text.starts_with("复制冷却"));
    int frames=0;
    for(int speed:{0,1,2})for(bool head:{false,true})for(float scale:{.35f,1.f,1.5f}){
        l.scale=scale;l.transition=speed;l.showHeader=head;
        PanelMotion m;
        Plan plan;
        Preview chest{{0,1,2,3}};chest.slots.resize(27);plan.build(chest,"chest",l);
        auto initial=cardFor(chest,320,175,l,plan);
        m.move(initial,speed,320,175,now,chest.target);
        assert((initial.entryScale<1)==(speed!=0));
        now+=300ms;
        for(auto const& a:types::all)if(types::animal(types::lookup(a.id))){
            Preview v{forEntity(0,++frames)};v.health=Health{8,12};
            if(a.id=="sulfur_cube")v.slots.push_back({"minecraft:stone",1});
            if(packMount(a.id))v.slots.resize(saddleMount(a.id)?16:15);
            if(v.slots.empty())v.info=animalStage(false);else v.localAge=animalStage(false);
            plan.build(v,a.id,l);
            auto raw=cardFor(v,320,175,l,plan,true,v.health,1+frames%5);
            assert(raw.whole);
            for(int i=0;i<12;++i){
                auto c=raw;
                m.move(c,speed,320,175,now,v.target);
                assert(!c.revealing() && !c.flow.rows && c.entryScale==1);
                auto shell=c.shell();
                assert(c.frame.y>=shell.y-.01f && c.frame.y+c.frame.h<=shell.y+shell.h+.01f);
                assert(c.healthTop+16*c.frame.k+c.extraHeight<=shell.y+shell.h+.01f);
                if(!speed)assert(PanelMotion::equal(c.frame,raw.frame) && c.change==1);
                if(a.id=="sulfur_cube"){
                    auto slot=slotCell(c.content,0,false);
                    assert(slot.x+slot.size<c.frame.x+c.frame.w && slot.x>c.frame.x+c.frame.w-24*c.frame.k);
                    assert(std::abs(slot.y+slot.size-(c.frame.y+c.frame.h-4*c.frame.k))<.02f);
                }
                now+=13ms;
            }
        }
    }
    std::cout<<"PASS: "<<frames*12<<" whole mob frames, splits, no-chest, core slot, persistence, shelter, cooldown and motion switch\n";
}

"""Exercise the 3.0 menu cells, HUD alerts, local notes and pins with a synthetic game and clipboard."""
from pathlib import Path
import subprocess
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
build.toolchain()
out=build.ROOT/'.build/village30'
out.mkdir(parents=True,exist_ok=True)
src=build.ROOT/'src'
json=next((build.ROOT/'.build/headers').glob('json-*/json-*/single_include'))
settings=(src/'Settings.h').read_text('utf8')
watch=(src/'VillageWatch.h').read_text('utf8')
client=(src/'Client.h').read_text('utf8')
code=r"""
#include "Presentation.h"
#include "Sight.h"
#include "PreviewStream.h"
#include "ChestAcquire.h"
#include "ChestDiagnostics.h"
#include "MenuLayout.h"
#include "ToggleKey.h"
#include "VillagePins.h"
#include "VillageRoster.h"
#include "ExtraWire.h"
#include <cassert>
#include <iostream>
#include <set>
#include <thread>
""" + settings[settings.index("namespace peek {"):] + r"""
namespace peek::menu {
bool focused=true;
bool foregroundGame(){return focused;}
struct Page {
    Draft draft;
    AdvancedPage advanced;
    Pointer pointer;
    Geometry geo{1.f};
    struct Cache {void invalidate(){}} still;
    void requestClick(bool){}
#include "MenuVillage.inc"
};
}
struct ActorRuntimeID{uint64_t rawID;};
struct BlockPos{int x=3,y=63,z=9;};
struct Actor {
    bool alive=true;int64_t id=200;bool hidden=false;uint64_t runtime=12;
    bool isInvisible(){return hidden;}
    bool isInWorld(){return true;}
    bool isAlive(){return alive;}
    bool hasUniqueID(){return true;}
    int getDimensionId(){return 0;}
    std::string_view getTypeName()const{return "minecraft:villager_v2";}
    int getVariant()const{return 5;}
    ActorRuntimeID getRuntimeID(){return {runtime};}
    auto getOrCreateUniqueID(){struct Unique{int64_t rawID;};return Unique{id};}
    BlockPos getFeetBlockPos()const{return {};}
};
struct Level {
    Actor actor,chief{true,300,false,27};
    std::string getLevelId()const{return "world-A";}
    Actor* getRuntimeEntity(ActorRuntimeID r,bool){return r.rawID==12?&actor:r.rawID==27?&chief:nullptr;}
};
struct MinecraftUIRenderContext{};
namespace peek::village {
uint8_t jobOf(Actor& a){return uint8_t(a.getVariant());}
int clipboardReads=0;
std::string clipboardNote(){++clipboardReads;return "摊位 A";}
""" + watch[watch.index("struct Watch {"):watch.index("    static void show(")] + r"""
    static void show(MinecraftUIRenderContext&,float,float,std::array<std::string,5> const&,size_t,int,std::array<float,4>*){}
""" + watch[watch.index("    void frame("):] + r"""
using namespace peek;
struct RosterClient {
    // Exercise the same subscription when leaving a villager or an empty
    // ray for a paired chest. World probes are forbidden on the roster path.
    int region=0;
    std::optional<Target> mate;
    std::optional<Target> chestMate(int,Target){assert(mate);return mate;}
    chestdiag::Tracker tracker;
""" + client[client.index("    struct Aim {"):client.index("    wire52::Backoff localFailures")]+r"""
    Settings options;
    mutable std::shared_ptr<Preview const> latest;
    std::shared_ptr<Preview const> received;
    mutable bool remote=false,liveWorld=false;
    bool renewStream=false,testingChest=false;
    mutable Clock::time_point arrived{};
""" + client[client.index("    void publish(std::optional<Preview>"):client.index("    enum class Reset { Session,")] + r"""
    struct {std::shared_ptr<Preview const> view;} pin;
    struct {DetailRead demand{DetailRead::outer};} hud;
    uint64_t featureMask()const{return extra::bit(23);}
    bool showOtherChiefBed()const{return false;}
    std::string sample(Sight const& sight,village::ResidentKey rosterKey,Clock::time_point now){
        bool displayed=false,needsContents=false,detached=false,pinNow=false,safeMode=false;
        auto direct=sight.direct;
        int64_t id=101;
        chestdiag::Callback chestCallback{tracker,now};
""" + client[client.index("        bool fromServer=false;",client.index("bool needsContents=display.bundle;")):client.index("        if(!revisionRequest.empty())script::sendInterest")] + r"""
        if(!testingChest)assert(!received && !fromServer);
        return revisionRequest;
    }
};
int main(){
    using namespace std::chrono_literals;
    for(unsigned mode=0;mode<6;++mode){
        RosterClient c;
        c.testingChest=c.remote=c.stream.extras=true;
        c.stream.advance(true);
        Target a{0,10,64,2},b{0,11,64,2};
        Sight before{0,{}, {},{},4.,true},after{0,a,{},{},4.,true};
        if(mode==1){
            before.direct=forEntity(0,12);
            c.latest=std::make_shared<Preview const>(*before.direct);
            c.arrived=Clock::now();
        }
        assert(c.sample(before,{},Clock::now()).empty());
        c.received.reset();
        Preview box{a};box.mate=b;box.slots.resize(54);
        c.incoming.previous=box;c.incoming.revision=c.stream.revision;c.incoming.sequence=1;
        if(mode!=5)c.acceptDecoded(box);
        if(mode==2)++c.incoming.sequence;
        if(mode==3)c.earlyChest.receipt-=60ms;
        if(mode==4)after.direct=Target{0,12,64,2};
        auto t=Clock::now();
        assert(c.sample(after,{},t).empty());
        if(mode<2)assert(c.received && c.received->slots.size()==54 && c.received->target==a);
        else assert(!c.received);
        assert(!c.earlyChest.revision);
        if(mode==5){
            c.mate=b;
            assert(c.sample(after,{},t+219ms).empty());
            assert(!c.sample(after,{},t+221ms).empty());
            assert(c.sample(after,{},t+2800ms).empty());
            c.acceptDecoded(box);
            c.arrived=t+2800ms; // align receiver wall clock with simulated HUD time
            assert(c.sample(after,{},t+2801ms).empty() && c.received);
        }
    }
    std::cout<<"PASS: actual receive and render subscription, empty ray, villager, stale packet, early arrival and bounded retry\n";
    for(int mode=0;mode<11;++mode){
        RosterClient c;
        c.testingChest=c.remote=c.stream.extras=true;
        c.stream.advance(true);
        Target a{0,10,64,2},b{0,11,64,2},x{0,13,64,2},y{0,14,64,2};
        Sight before{0,a,{},{},4.,true},after{0,y,{},{},4.,true};
        Preview old{a};old.mate=b;old.slots.resize(54);
        Preview box{x};box.mate=y;box.slots.resize(54);
        if(mode==1)before.direct.reset();
        else if(mode==2){
            before.direct=forEntity(0,12);
            c.publish(Preview{*before.direct},true);
        }else c.publish(old,true);
        assert(c.sample(before,{},Clock::now()).empty());
        c.incoming.previous=box;c.incoming.revision=c.stream.revision;c.incoming.sequence=2;
        c.acceptDecoded(box);
        auto receipt=c.earlyChest.receipt;
        for(int n=0;n<12;++n){
            c.received.reset();
            assert(c.sample(before,{},Clock::now()).empty());
            assert(c.earlyChest.revision && c.earlyChest.receipt==receipt);
            assert(mode==1 ? !c.received : (c.received && c.received->target==before.direct));
        }
        if(mode>=3){
            switch(mode){
            case 3:c.earlyChest.receipt-=50ms;break;
            case 4:++c.incoming.sequence;break;
            case 5:++c.earlyChest.player;break;
            case 6:before.direct=Target{0,30,64,2};break;
            case 7:before.direct.reset();break;
            case 8:before.dim=1;break;
            case 9:c.stream.advance(true);break;
            case 10:c.incoming.previous->slots.resize(27);break;
            }
            c.sample(before,{},Clock::now());
            assert(!c.earlyChest.revision);
        }
        c.received.reset();
        c.sample(after,{},Clock::now());
        if(mode<3)assert(c.received && c.received->target==x && c.arrived==receipt);
        else assert(!c.received);
        assert(!c.earlyChest.revision);
    }
    std::cout<<"PASS: repeat HUD callbacks before double chest arrival, one-shot promotion and invalidation\n";
    for(int lang=0;lang<5;++lang){
        menu::Page ui;ui.draft.display.language=loc::Lang(lang);
        std::set<std::string> words;
        for(auto const& phrase:village::controls)assert(!phrase.get(loc::Lang(lang)).empty());
        std::string hint;
        ui.drawVillageOptions([](auto...){},0,[&](menu::Rect r,std::string label,bool,float){
            assert(r.x>=12 && r.y>=56 && r.x+r.w<=392 && r.y+r.h<=214);
            words.insert(label);
        },[&](auto,std::string text,auto...){words.insert(text);},hint);
        assert(!hint.empty() && words.size()>=12);
        for(int i=0;i<10;++i){
            auto r=ui.villageCell(i);
            auto before=ui.draft.display.village;
            ui.clickVillageOptions({r.x+2,r.y+2},0);
            if(i==8){assert(ui.draft.display.village==before);continue;}
            if(i==3){
                assert(ui.advanced.tab==menu::AdvancedPage::sightTab && ui.advanced.sightParent==menu::AdvancedPage::villageTab);
                assert(ui.draft.display.village==before);ui.advanced.tab=menu::AdvancedPage::villageTab;
            }else assert(ui.draft.display.village!=before);
        }
        auto w=ui.villageCell(10);
        ui.clickVillageOptions({w.x+7,w.y+8},0);
        assert(ui.advanced.tab==menu::AdvancedPage::colorTab && ui.advanced.colorParent==menu::AdvancedPage::villageTab);
        ui.advanced.tab=menu::AdvancedPage::villageTab;
        auto limit=ui.villageCell(7);
        for(int i=0;i<80;++i)ui.clickVillageOptions({limit.x+1,limit.y+1},-1);
        assert(ui.draft.display.village.stationLimit==0);
        nlohmann::json j;Settings::writeValues(j,ui.draft.display,164,'K',0);
        Settings other;other.apply(j);
        assert(other.layout.village==ui.draft.display.village);
        j["villageFar"]=999;j["villageStyle"]=-2;other.apply(j);
        assert(other.layout.village.stationLimit==64 && !other.layout.village.style);
    }
    std::cout<<"PASS: 9 village options, style and color links at 5 languages, click, wheel, saved settings and ranges\n";
    std::set<std::string> forms;
    for(int i=1;i<=13;++i){
        village::Info info;info.job=uint8_t(i);
        device::VillageLines list(info);
        std::string shape;
        device::paint(list.rows.lines[0].icon,0,0,1,[&](float x,float y,float w,float h,unsigned color){
            assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=10 && y+h<=10);
            shape+=std::to_string(x)+std::to_string(y)+std::to_string(w)+std::to_string(h)+std::to_string(color);
        });
        assert(!shape.empty());forms.insert(shape);
    }
    assert(forms.size()==13 && village::jobMatches(5,"lectern") && !village::jobMatches(5,"barrel"));
    assert(village::jobMatches(8,"lit_blast_furnace") && village::jobMatches(12,"water_cauldron"));
    Preview p{forEntity(0,12)};p.resident.emplace().job=5;
    auto& e=p.extra;
    village::levelRow(e,4);village::levelRow(e,5);
    assert(e.lines.size()==1 && e.lines[0].text=="交易等级 5/5 · 大师");
    e.add(25,"工作站 ΔX+17 Y0 Z0 · 17m");
    e.add(21,"emerald → book · 0");
    e.add(24,"床 认领失效");
    village::bounds(e,BlockPos{-32,55,-32},BlockPos{32,81,32});
    village::ironRows(e,8,8,2,4,false);
    assert(e.marks.size()==2 && village::validBounds(e.marks[0],e.marks[1]));
    assert(!village::validBounds(e.marks[1],e.marks[0]));
    std::string packet;assert(wire52::writeExtra(packet,e));
    wire52::Reader reader{packet};ExtraData decoded;assert(wire52::readExtra(reader,decoded) && decoded==e);
    Layout l;l.tools.flags|=extra::bit(21);
    extra::Dashboard d;int page=0;
    auto refresh=[&](){d.update(p,l,Clock::now(),false,page);};
    refresh();assert(d.lines.size()==4 && std::count(d.villageWarnings.begin(),d.villageWarnings.end(),1)==3);
    l.village.iron=l.village.bounds=true;l.village.stationLimit=17;refresh();
    assert(d.lines.size()==8 && std::count(d.villageWarnings.begin(),d.villageWarnings.end(),1)==3);
    assert(!village::farStation("工作站 ΔX+21 Y0 Z0 · 21m",0));
    assert(!village::farStation("床 ΔX+21 Y0 Z0 · 21m",16));
    assert(!village::warning({20,"售罄 0/3"}) && village::warning({20,"售罄 1/3"}));
    std::cout<<"PASS: villager icons, levels, job mismatch, warnings, distance threshold, farm guidance and wire bounds\n";
    namespace fs=std::filesystem;
    auto base=fs::path("village-fixture-"+std::to_string(Clock::now().time_since_epoch().count()));
    if(!fs::create_directory(base))return 1;
    Settings settings;settings.file=base/"config.json";
    MinecraftUIRenderContext ui;Level world;Sight sight{0,forEntity(0,12)};
    village::Watch watch;LamiumKeys conflicts;
    auto now=Clock::now();
    auto draw=[&](){
        now+=std::chrono::milliseconds(200);
        watch.frame(ui,world,sight,641,343,settings,conflicts,now,[](std::string const&){});
    };
    auto press=[&](int mods){
        watch.observe(settings.layout.pinKey,true,mods,true);
        watch.observe(settings.layout.pinKey,false,0,false);draw();
    };
    sight.direct=Target{0,4,5,6};draw();press(2);
    assert(watch.specialNow && !watch.roster.count);
    draw();assert(!watch.specialNow);
    draw();press(2);assert(watch.specialNow);
    settings.layout.focus.special=false;draw();press(2);assert(!watch.specialNow);
    settings.layout.focus.special=true;
    sight.direct=forEntity(0,12);
    draw();press(1);assert(!village::clipboardReads);
    settings.layout.village.notes=true;draw();
    menu::focused=false;press(1);assert(!village::clipboardReads);menu::focused=true;
    press(1);assert(village::clipboardReads==1 && watch.count==1 && watch.rows[0].find("摊位 A")!=std::string::npos);
    press(2);assert(watch.roster.count==1 && watch.count==1);
    {
        auto& list=village::pinned;
        Preview v{forEntity(0,12)};v.resident.emplace();
        v.resident->state=village::State::Resident;v.resident->rank=2;v.resident->population=3;
        village::bounds(v.extra,BlockPos{-32,55,-32},BlockPos{32,81,32});
        v.extra.mark(23,9,0,0,village::townMark);
        v.extra.add(22,"村庄中心 -1.5 68 3.5");
        list.observe({12,200},v);draw();
        assert(watch.rows[0].find("村庄中心 -1.5 68 3.5")!=std::string::npos);
        settings.layout.focus.town=false;draw();assert(watch.rows[0].find("村庄中心")==std::string::npos);
        settings.layout.focus.town=true;draw();
        assert(list.count==1 && list.rows[0].box && list.rows[0].loaded);
        assert(watch.rows[0].find("村庄 1 · V2")!=std::string::npos);
        auto area=list.rows[0].area;auto iron=area.iron();
        assert(area.town==9 && iron.valid() && iron.lo.x==-8 && iron.hi.x==9 && iron.lo.y==62 && iron.hi.y==75);
        area.hi.x++;assert(list.number(area)==1);area.town=10;assert(list.number(area)==2);
        auto single=[&](){now+=std::chrono::milliseconds(200);watch.frame(ui,world,sight,641,343,settings,conflicts,now,[](auto const&){},12);};
        single();assert(list.count==1);
        press(2);assert(!watch.roster.count && !list.count);
        single();assert(list.count==1 && list.rows[0].area.valid() && list.rows[0].rank==2);
        press(2);assert(watch.roster.count==1 && list.count==1);
        std::cout<<"PASS: villager detail, per-resident frame, area, distinct village numbers, single/multiple pin deduplication\n";
    }
    sight.direct.reset();draw();assert(watch.count==1 && watch.rows[0].find("3 63 9")!=std::string::npos);
    world.actor.id=201;draw();assert(watch.rows[0].find("村民未加载")!=std::string::npos);
    world.actor.id=200;
    sight.dim=1;draw();assert(!watch.roster.count && !watch.count);
    sight={0,forEntity(0,12)};draw();assert(watch.count==1);
    for(int i=0;i<4;++i){assert(watch.roster.toggle({uint64_t(1+i),i+11})==1);assert(watch.roster.count==1);}
    assert(watch.roster.toggle({1234,42})==1 && watch.roster.count==1);
    assert(watch.roster.toggle({1234,42})==-1 && watch.roster.count==0);
    assert(watch.roster.toggle({12,200})==1);
    sight.direct.reset();press(2);assert(!watch.specialNow && watch.dropTarget && watch.roster.count==1);
    auto bindRelease=[&](int key){
        watch.observe(key,true,1,true);watch.observe(key,false,0,false);draw();
    };
    settings.layout.actions.release={256+'U',256+'O',256+'L'};draw();
    bindRelease('U');assert(watch.dropTarget && watch.roster.count==1);
    bindRelease('O');assert(!watch.dropTarget && watch.roster.count==1);
    sight.direct=forEntity(0,12);bindRelease('O');assert(watch.roster.count==0);
    bindRelease('O');assert(watch.roster.count==0);
    bindRelease('L');assert(watch.dropTarget && !watch.roster.count);
    village::Notes note;note.open(settings.file,"world-B");assert(note.get(200).empty());
    note.open(settings.file,"world-A");assert(note.get(200)=="摊位 A");
    assert(!note.edit(200,"line\nline") && !note.edit(200,"§4name") && !note.edit(200,std::string(25,'a')));
    assert(!village::noteOK("\xe2\x80\xae") && village::noteOK("🛠 村民"));
    sight.direct=forEntity(0,12);press(3);assert(village::clipboardReads==1 && watch.notes.get(200).empty());
    note.open(settings.file,"world-A");assert(note.get(200).empty());
    note.open(settings.file,"");assert(note.edit(200,"临时") && note.file.empty());
    watch.reset();assert(!watch.notes.loaded && !watch.count);
    for(bool network:{false,true}){
        RosterClient c;c.remote=network;
        if(network)c.stream.advance(true);
        auto& list=village::pinned;
        auto primary=std::make_shared<Preview>(forEntity(0,27));
        primary->resident.emplace();primary->resident->state=village::State::Resident;
        primary->resident->rank=1;primary->resident->population=2;
        primary->extra.mark(23,9,0,0,village::townMark);primary->sites.bed=Target{0,30,200,19};
        c.pin.view=primary;
        sight={0,forEntity(0,12)};
        auto secondary=std::make_shared<Preview>(*primary);
        secondary->target=*sight.direct;secondary->resident->rank=2;
        secondary->sites.bed=Target{0,21,200,19};secondary->sites.job=Target{0,24,200,17};
        auto paint=[&](){
            now+=std::chrono::milliseconds(160);
            watch.frame(ui,world,sight,641,343,settings,conflicts,now,[](auto const&){},27);
            auto key=watch.rosterTarget(world,sight,27);
            auto token=c.sample(sight,key,now);
            assert(c.pin.view==primary && primary->resident->rank==1 && primary->sites.bed->x==30);
            list.observe({27,300},*primary);
            return token;
        };
        auto add=[&](){
            watch.observe(settings.layout.pinKey,true,2,true);
            watch.observe(settings.layout.pinKey,false,0,false);
        };
        assert(paint().empty() && !c.aim && list.count==1);
        c.latest=secondary;c.arrived=now;add();
        auto token=paint();
        assert(token.empty()!=network && c.aim && c.aim->rosterKey.id==200 && !c.latest);
        auto serial=c.aim->serial;
        assert(list.count==2 && !list.rows[0].rank && list.rows[1].rank==1);
        c.latest=primary;c.arrived=now;
        assert(paint().empty() && !list.rows[0].rank);
        c.latest=secondary;c.arrived=now-std::chrono::seconds(2);
        assert(paint().empty() && !list.rows[0].rank);
        c.arrived=now;
        assert(paint().empty() && list.rows[0].rank==2 && list.rows[0].village==1);
        assert(list.rows[0].sites.bed->x==21 && list.rows[0].sites.job->x==24);
        for(int i=0;i<70;++i)assert(paint().empty() && c.aim && c.aim->serial==serial);
        assert(watch.rows[0].find("村庄 1 · V2")!=std::string::npos);
        assert(watch.rows[1].find("村庄 1 · V1")!=std::string::npos);
        list.observe({12,200},*primary);assert(list.rows[0].rank==2);
        world.actor.id=201;assert(paint().empty() && !c.aim && !c.latest);
        world.actor.id=200;world.actor.hidden=true;assert(paint().empty() && !c.aim);
        world.actor.hidden=false;assert(paint().empty()!=network && c.aim && c.aim->serial!=serial);
        if(network)assert(token!=c.stream.token());
        sight.direct=forEntity(0,27);assert(paint().empty() && !c.aim);
        sight.direct=Target{0,21,200,19};assert(paint().empty() && !c.aim);
        sight.direct.reset();assert(paint().empty() && !c.aim);
        sight={1,forEntity(1,12)};assert(paint().empty() && !c.aim && !list.count);
        watch.reset();
    }
    std::cout<<"PASS: pinned chief + second roster member, local/remote, stable 11s, stale, hidden, ID reuse and unselected targets\n";
    for(auto const& file:{"preview-villagers.json","preview-villagers.json.bak"})assert(fs::remove(base/file));
#ifdef _WIN32
    // Windows can briefly enumerate a delete-pending file while another
    // read handle closes. No extra file may remain in our test directory.
    for(int retry=0;retry<200 && !fs::is_empty(base);++retry)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
#endif
    assert(fs::is_empty(base) && fs::remove(base));
    std::cout<<"PASS: local notes, opt-in, focus, text safety, deletion, world isolation, four pins, runtime reuse and dimension reset\n";
}
"""
(out/'village30.cpp').write_text(code,'utf8')
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/MD','/EHsc','/utf-8','/I'+str(src),'/I'+str(json),
                'village30.cpp','/Fe:village30.exe'],cwd=out,check=True)
subprocess.run([out/'village30.exe'],cwd=out,check=True)

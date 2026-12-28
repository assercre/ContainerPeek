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

    bridge = segment("if(!pin.view && (!view || ((statusOnly || justExtra)", "if(statusOnly && liveWorld &&")
    bridge += segment("if(held.sample &&", "std::optional<Preview> noCargo;")
    support = segment("Block const* below=nullptr;", "bool measureAlt=cursor")
    draw = segment("auto features=hud.draw(", "if(measureAlt){")
    reject = segment("auto rejectInventory=", "auto view=display.view(received);")
    retired = segment("auto retired=[&]", "if(!actor && !region.getChunkAt")
    return (code + HARNESS.replace("// BRIDGE", bridge).replace("// SUPPORT", support)
            .replace("// DRAW", draw).replace("// REJECT", reject).replace("// RETIRED", retired))


HARNESS = r"""
#include "LastSeen.h"
#include <mutex>
using namespace peek;
using namespace std::chrono_literals;
struct BlockPos { int x,y,z; };
struct World {
    Level level;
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
std::optional<Target> chestMate(World const& r,Target t){
    if(!r.loaded || !r.attached || !r.paired || t.x<1 || t.x>4)return {};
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
        // Exercise the actual render-side discard path, including a packet
        // arriving between taking a shared snapshot and validating the block.
        World region;region.box.id="minecraft:chest";
        Hud hud;PanelMotion motion;ContainerBinding binding;ChestLatency chestLatency;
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
    int frames=0,chestCycles=0,transfers=0;
    for(int speed:{1,2,0})for(bool header:{true,false})for(bool disc:{false,true})
    for(bool local:{true,false})for(bool air:{false,true}){
        Hud hud;
        PanelMotion motion;
        ChestLatency chestLatency;
        bool fromServer=false;
        PlanCache plans;
        Layout layout;
        layout.transition=speed;layout.showHeader=header;
        World region;
        if(air)region.base.id="minecraft:air";
        if(!local)region.note.id="minecraft:note_block";
        auto* p=&region;
        Target a{0,0,64,0}, b{0,1,64,0};
        Preview note{a}, box{b};
        note.info=BlockInfo{InfoKind::Note,6,4};
        box.slots.resize(1);
        if(disc)box.slots[0]={"minecraft:music_disc_cat",1};
        MinecraftUIRenderContext ui;
        auto origin=Clock::time_point{}+1s;
        auto paint=[&](int ms,Target t,Preview const* view,bool seam=false,bool miss=false){
            ++frames;
            ui={};stamps.clear();
            auto now=origin+std::chrono::milliseconds(ms);
            Sight sight{0,t};
            if(seam)sight=sightLine(0,{},Point{4.,64.5,-2.},Point{0,0,1},5.);
            if(miss)sight=sightLine(0,{},Point{5.,64.5,-2.},Point{0,0,1},5.);
            auto direct=sight.direct;
            float w=440,h=300;
            auto& held=hud.hold;
            bool statusOnly=local && view==&note;
            bool justExtra=view && !view->extra.empty() && view->slots.empty();
            bool standalonePreview=true,historical=false;
            std::optional<Pointer> pointer,cursor;
            std::optional<BlockInfo> age;
            struct {bool view=false;} pin;
            // BRIDGE
            if(!view){motion={};hud.clear();return;}
            std::shared_ptr<Preview const> received;
            if(!statusOnly){received=std::make_shared<Preview const>(*view);view=received.get();}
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
        paint(0,a,&note);
        paint(220,a,&note);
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
        paint(550,a,&note);
        assert(ui.lines==lines && !ui.slots && !stamped("minecraft:music_disc_cat"));
        paint(720,b,nullptr);
        assert(ui.lines.empty() && stamps.empty() && !hud.hold.sample && !motion.shown.w);
        // Even inside the grace period a removed block must not be replayed.
        paint(740,a,&note);
        region.note.id="minecraft:air";
        paint(748,b,nullptr);
        assert(ui.lines.empty() && stamps.empty() && !hud.hold.sample);
        // The last visible sequence: grass, an empty 54-slot chest, grass,
        // then a first-frame reacquisition followed by a same-tick detach.
        region.note.id="minecraft:grass_block";region.box.id="minecraft:chest";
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
                for(int dt:{5,25,60,100,115,158,175,199}){
                    paint(ms+225+dt,dt==25?far:other,dt==60?&partial:nullptr,dt==100,dt==115 || dt==175);
                    assert(!hud.hold.sample && hud.hold.transfer.first);
                    assert(stamps.empty() && ui.lines.empty() && samePanel());
                    assert(motion.seen==origin+std::chrono::milliseconds(ms+225));
                    assert(!ui.saved && !ui.clipped && hud.demand.slot==DetailRead::outer);
                    if(mode==0)assert(ui.joined && ui.slots==54);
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
    }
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

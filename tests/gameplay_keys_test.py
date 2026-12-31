"""Play ordered game key events against delayed and dropped OS key states.

No game, real keyboard, clipboard, user configuration or windows are accessed.
"""
from pathlib import Path
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
import build

out=root/'.build/village30/input'
out.mkdir(exist_ok=True,parents=True)
client=(root/'src/Client.h').read_text('utf8')
watch=(root/'src/VillageWatch.h').read_text('utf8')
headers=next((root/'.build/headers').glob("json-*/json-*/single_include"))
code=r"""
#include "ToggleKey.h"
#include "Panel.h"
#include <cassert>
#include <iostream>
namespace ll::event {
struct KeyInputEvent{
    int vk;bool down;bool focused=false,selected=false,cancelled=false;
    int keyCode()const{return vk;}
    bool isDown()const{return down;}
    void cancel(){cancelled=true;}
    struct Controller{bool mTextboxIsFocused,mTextboxIsSelected;};
    Controller controller()const{return {focused,selected};}
};
}
namespace ll::service {
struct Client {
    bool playing=true;
    bool isInGameInputEnabled()const{return playing;}
    bool getLocalPlayer()const{return true;}
    std::string_view getScreenName()const{return "hud_screen";}
} game;
Client* getClientInstance(){return &game;}
}
namespace peek {
namespace menu {bool foreground=true;bool foregroundGame(){return foreground;}}
namespace camera {struct Flight{bool enabled(){return false;}} flight;}
int physicalMods=0;
int heldModifiers(){return physicalMods;}
int physicalKey=0;
int GetAsyncKeyState(int k){return (physicalKey==k?0x8000:0)|(k==20?1:0);}
struct Watch {
    TogglePress pin,write,erase,releaseTarget,releasePerson,releaseAll;
""" + watch[watch.index("    bool matches("):watch.index("    void reset(")] + r"""
};
struct Bindings{
    TogglePress press,pinPress,censusPress,resetStatsPress,itemStatsPress,mobStatsPress,hsaPress,flightPress{true},linkPress{true};
    ChordModifiers gameMods;
    InspectChords toolKeys,panelKeys;
    Watch villageWatch;
    bool pinNow=false;
""" + client[client.index("    void keyEvent("):client.index("    bool releaseFlight(")] + client[client.index("    void clearShortcutInput("):client.index("    void toggleFrame(")] + r"""
    int key=20;
    void bind(int k){
        key=k;press.bind({'K',3});pinPress.bind({key,0});
        villageWatch.pin.bind({key,2});villageWatch.write.bind({key,1});villageWatch.erase.bind({key,3});
        linkPress.bind({'J',0});flightPress.bind({115,0});
    }
    void edge(int k,bool down,bool focus=false,bool selected=false){
        ll::event::KeyInputEvent event{k,down,focus,selected};
        keyEvent(event);
        if(k==36)assert(!event.cancelled); // Never consume navigation or OS commands.
    }
    void tap(int k){edge(k,true);edge(k,false);}
    int take(){
        int result=0;
        if(pinPress.take({key,0}))result|=1;
        if(villageWatch.pin.take({key,2}))result|=2;
        if(villageWatch.write.take({key,1}))result|=4;
        if(villageWatch.erase.take({key,3}))result|=8;
        if(press.take({'K',3}))result|=16;
        if(linkPress.take({'J',0}))result|=32;
        if(flightPress.take({115,0}))result|=64;
        return result;
    }
};
}
using namespace peek;
int main(){
    Bindings g;
    g.hsaPress.bind({'H',3});g.mobStatsPress.bind({'N',3});g.itemStatsPress.bind({'I',3});
    g.censusPress.bind({'M',3});
    g.tap('H');assert(!g.hsaPress.take({'H',3}));
    g.edge(17,true);g.edge(16,true);
    g.edge('H',true);g.edge('H',true);g.edge('H',false);
    assert(g.hsaPress.take({'H',3}) && !g.hsaPress.take({'H',3}) && !g.censusPress.take({'M',3}));
    g.tap('I');assert(g.itemStatsPress.take({'I',3}) && !g.mobStatsPress.take({'N',3}));
    g.tap('N');assert(g.mobStatsPress.take({'N',3}) && !g.hsaPress.take({'H',3}));
    g.tap('M');assert(g.censusPress.take({'M',3}));
    g.edge('H',true,true);g.edge('H',false);assert(!g.hsaPress.take({'H',3}));
    g.edge(16,false);g.edge(17,false);g.clearShortcutInput();
    assert((Shortcut{20,2}.name()=="Shift+Caps Lock"));
    int sequences=0;
    for(int key:{20,119,int('P')})for(int ctrl:{17,162,163})for(int shift:{16,160,161}){
        g.clearShortcutInput();g.bind(key);
        for(int spin=0;spin<8;++spin)for(int mods:{0,1,2,3}){
            // All physical keys are up by the time LL drains its event queue.
            // A render may occur between modifier-down and primary-down.
            physicalMods=physicalKey=0;
            if(mods&1)g.edge(ctrl,true);
            if(mods&2)g.edge(shift,true);
            if(spin&1)g.reconcileKeyboard();
            g.edge(key,true);g.edge(key,true);
            if(spin&2)g.reconcileKeyboard();
            if(mods&1)g.edge(ctrl,false);
            if(mods&2)g.edge(shift,false);
            g.edge(key,false);
            if(spin&4)g.reconcileKeyboard();
            assert(g.take()==(mods==0?1:mods==1?4:mods==2?2:8));
            assert(!g.take());++sequences;
        }
    }
    std::cout<<"PASS: "<<sequences<<" combinations of primary key, side, modifiers and frame delays\n";
    g.clearShortcutInput();g.bind(20);
    // An explicit LL release overrides an OS state that still reports down.
    physicalMods=2;g.edge(16,true);g.edge(16,false);g.tap(20);assert(g.take()==1);
    physicalMods=0;g.reconcileKeyboard();
    // Both sides were down. Releasing just one preserves its counterpart.
    g.edge(160,true);g.edge(161,true);g.edge(160,false);g.tap(20);assert(g.take()==2);
    g.edge(161,false);g.tap(20);assert(g.take()==1);g.reconcileKeyboard();
    // Fallback for a key held before the listener's input context was opened.
    physicalMods=1;g.tap(20);assert(g.take()==4);physicalMods=0;
    // A swallowed release must not leave a modifier or Caps Lock stuck.
    g.edge(17,true);g.edge(20,true);assert(g.take()==4);
    g.reconcileKeyboard();g.reconcileKeyboard();g.tap(20);assert(g.take()==1);
    // The physical-down high bit suppresses repeats. Caps Lock's toggle
    // bit alone does not denote a held key on the next press.
    physicalKey=20;g.edge(20,true);assert(g.take()==1);
    for(int n=0;n<120;++n){g.reconcileKeyboard();g.edge(20,true);assert(!g.take());}
    physicalKey=0;g.reconcileKeyboard();g.reconcileKeyboard();g.tap(20);assert(g.take()==1);
    std::cout<<"PASS: paired modifiers, missing releases, toggle bit, explicit up and 120 repeat frames\n";
    g.edge(17,true);g.edge(16,true);g.tap('K');assert(g.take()==16);
    g.tap('J');assert(!g.take());g.edge(16,false);g.edge(17,false);g.tap('J');assert(g.take()==32);
    g.edge(18,true);g.tap(20);g.tap(115);assert(!g.take());g.edge(18,false);
    g.tap(115);assert(g.take()==64);
    g.edge(16,true);g.edge(20,true);g.clearShortcutInput();g.bind(20);
    assert(!g.take());g.tap(20);assert(g.take()==1);
    menu::foreground=false;g.edge(17,true);g.tap(20);assert(!g.take());
    menu::foreground=true;g.tap(20);assert(g.take()==1);
    ll::service::game.playing=false;g.edge(16,true);g.tap(20);assert(!g.take());
    ll::service::game.playing=true;g.tap(20);assert(g.take()==1);
    g.edge(20,true,true,false);g.edge(20,false);g.edge(20,true,false,true);g.edge(20,false);
    assert(!g.take());
    g.edge(16,true);g.tap(20);g.bind(119);assert(!g.take());
    // Inspect shortcuts must survive a complete press/release between HUD
    // passes, whether LL reports a side-specific or normalized modifier.
    g.clearShortcutInput();g.bind(9);
    g.villageWatch.pin.bind({'I',2});g.edge(16,true);g.tap('I');g.edge(16,false);
    assert((g.villageWatch.pin.take({'I',2})));assert(!g.take());
    g.clearShortcutInput();g.panelKeys.bind(164,{0,37,39,0});
    for(int key:{37,39}){
        g.tap(key);assert(!g.panelKeys.take(false,[](int){return false;}));
        g.edge(164,true);g.tap(key);g.edge(164,false);
        assert(g.panelKeys.take(false,[](int){return false;})==(key==37?2u:4u));
        assert(!g.panelKeys.take(false,[](int){return false;}));
    }
    g.clearShortcutInput();
    g.toolKeys.bind(164,{'T','U','P','O'});
    for(unsigned i=0;i<4;++i){
        g.edge(164,true);g.tap("TUPO"[i]);g.edge(164,false);
        assert(g.toolKeys.take(false,[](int){return false;})==(1u<<i));
        assert(!g.toolKeys.take(false,[](int){return false;}));
    }
    g.edge(164,true);g.tap('R');g.tap(36);g.edge(164,false);
    assert(!g.toolKeys.take(false,[](int){return false;}));
    std::cout<<"PASS: remapped villager and four inspect chords, no stale defaults\n";
    int checks=0;
    LamiumKeys keys;
    {
        LamiumKeys host;
        const std::filesystem::path menu="modmenu-hotkey-fixture.json";
        std::ofstream(menu)<<R"({"hotkey":119})";
        host.connect({},menu);
        assert(!host.connected() && host.check({119},164).blocked && !host.check({'Y'},164).blocked);
        assert(host.check({119,2},164).message.find("ModMenuBE")!=std::string::npos);
        std::ofstream(menu)<<R"({"hotkey":118})";
        assert(host.refresh(true) && host.checkInspect(118).blocked && !host.check({119},164).blocked);
        std::ofstream(menu)<<"{";
        host.refresh(true);assert(host.checkFlight(118,164).blocked && !host.check({'Y'},164).blocked);
        std::ofstream(menu)<<R"({"hotkey":0})";
        assert(host.refresh(true) && !host.check({118},164).blocked);
        std::ofstream(menu)<<R"({"hotkey":119})";
        const std::filesystem::path lam="lamium-menu-host-fixture.json";
        std::ofstream(lam)<<"{}";
        host.connect(lam,menu);
        assert(host.connected() && host.check({119},164).blocked && host.check({'L'},164).blocked);
        host.connect(lam);
        assert(!host.check({119},164).blocked && host.check({'L'},164).blocked);
        std::cout<<"PASS: ModMenuBE only, rebind, transient writes, disabled, Lamium coexistence and detach\n";
    }
    {
        LamiumKeys host;
        auto sample=[&](std::string const& data){
            std::ofstream("lamium-info-fixture.json")<<data;
            if(!host.connected())host.connect("lamium-info-fixture.json");else host.refresh(true);
            return host.hudSpace(640,360,true);
        };
        assert(host.hudSpace(640,360,true).inset==0);
        nlohmann::json cfg=nlohmann::json::parse(R"({"information":{"hud":true,"coordinates":true,"biome":true,"facing":true,"fps":true,"targetBlock":true,"scaledCoordinates":true},"interface":{"hudRowHeight":12},"hud":{"info":{"anchor":0,"scale":65,"background":2}}})");
        auto s=sample(cfg.dump());
        assert(s.inset==47 && s.rows==2 && host.hudSpace(640,360,false).rows==1);
        assert(4+s.inset>186/4.f && 44+14*s.rows>=4+s.inset+13+4);
        assert(host.hudSpace(220,120,true).rows==2);
        cfg["hud"]["info"]["scale"]=400;
        assert(sample(cfg.dump()).inset==96 && host.hudSpace(220,120,true).inset==48);
        cfg["hud"]["info"]["anchor"]=2;assert(sample(cfg.dump()).inset==0);
        cfg["hud"]["info"]["anchor"]=0;cfg["information"]["debug"]=true;
        assert(sample(cfg.dump()).inset==0);
        cfg["information"]["debugHideHud"]=false;assert(sample(cfg.dump()).inset>0);
        cfg["information"]["hud"]=false;assert(sample(cfg.dump()).inset==0);
        assert(sample(R"({"information":{"hud":true,"coordinates":false,"biome":false,"facing":false,"fps":false}})").inset==0);
        assert(sample(R"({"information":{"target":true}})").inset==0);
        assert(sample("{").inset==0);
        std::cout<<"PASS: Lamium info HUD placement, row height, small screen cap, debug hide, invalid and inactive settings\n";
    }
    constexpr std::array<int,4> legacy{'R',33,34,36};
    {
        ActionKeys current;
        auto& a=current.detail;
        assert(current.directRoute && a[0]==36 && a[3]==35);
        auto bind=[&](int inspect){g.clearShortcutInput();g.bind(20);g.toolKeys.bind(inspect,a,true);};
        auto read=[&](int inspect){
            unsigned down=g.toolKeys.take(false,[](int){return false;});
            return keys.routeRequested(down,inspect,'K',20,'J',6,a[0],a[3],true);
        };
        bind(164);
        g.edge(164,true);g.tap('R');g.edge(164,false);assert(!read(164));
        g.edge(164,true);g.tap(36);g.edge(164,false);assert(read(164) && !read(164));
        g.tap(35);assert(read(164) && !read(164));
        g.tap(36);assert(!read(164));
        for(int mod:{16,17,18}){
            bind(164);g.edge(mod,true);g.tap(35);g.edge(mod,false);assert(!read(164));
        }
        bind(0);g.tap(35);assert(read(0));g.tap(36);assert(!read(0));
        bind(164);g.edge(35,true,true);g.edge(35,false);assert(!read(164));
        bind(164);g.tap(35);g.toolKeys.bind(164,a,false);assert(!read(164));
        bind(164);menu::foreground=false;g.tap(35);menu::foreground=true;assert(!read(164));
        bind(164);g.edge(35,true);g.edge(35,true);assert(read(164));g.edge(35,false);assert(!read(164));
        assert(!keys.routeRequested(8,164,35,20,'J',6,36,35,true));
        assert(!keys.routeRequested(1,164,36,20,'J',6,36,35,true));
        a[3]='O';bind(164);g.tap(35);assert(!read(164));g.tap('O');assert(read(164));
        std::cout<<"PASS: default Inspect+Home, standalone End, rebind, blocked modifiers, disabled Inspect, focus and conflicts\n";
    }
    auto draw=[&](bool expanded=false,int physical=0){
        auto down=g.toolKeys.take(expanded,[&](int vk){return vk==physical;});
        return (down&6u)|unsigned(keys.routeRequested(down,164,'K',20,'J',6,'R',36,false));
    };
    for(auto [inspect,reported]:std::array<std::pair<int,int>,5>{{{164,164},{164,18},{162,162},{162,17},{'V','V'}}}){
        for(int action:{int('R'),36,33,34}){
            unsigned bit=action==33?2:action==34?4:1;
            for(int step=0;step<8;++step){
                g.clearShortcutInput();g.bind(20);g.toolKeys.bind(inspect,legacy);
                unsigned seen=0;
                g.edge(reported,true);
                if(step&1)seen+=draw();
                g.edge(action,true);
                if(step&2)seen+=draw(true,action);
                g.edge(action,true);g.edge(action,false);
                if(step&4)seen+=draw(true,action);
                g.edge(reported,false);
                assert(seen+draw()==bit && !draw() && !g.take());++checks;
            }
        }
    }
    std::cout<<"PASS: "<<checks<<" quick inspect + R/Home/Page Up/Page Down ordered event sequences\n";
    {
        for(int inspect:{164,162,int('V')})assert(keys.routeRequested(8,inspect,'K',20,'J',6,'R',36,false));
        assert(!keys.routeRequested(8,36,'K',20,'J',6,'R',36,false));
        assert(!keys.routeRequested(8,164,36,20,'J',6,'R',36,false));
        assert(!keys.routeRequested(8,164,'K',36,'J',6,'R',36,false));
        assert(!keys.routeRequested(8,164,'K',20,36,6,'R',36,false));
        assert(!keys.routeRequested(8,164,'K',20,'J',36,'R',36,false));
        auto path=std::filesystem::path("lamium-keys-fixture.json");
        std::ofstream(path)<<"{}";keys.connect(path);
        assert(keys.routeRequested(8,164,'K',20,'J',6,'R',36,false));
        std::ofstream(path)<<R"({"bindings":{"zoom":[{"device":"key","code":164},{"device":"key","code":36}]}})";
        keys.refresh(true);
        assert(!keys.routeRequested(8,164,'K',20,'J',6,'R',36,false));
        assert(keys.routeRequested(1,164,'K',20,'J',6,'R',36,false));
        assert(!keys.checkInspect(164).blocked && !keys.checkInspect(162).blocked);
        assert(keys.checkInspect('L').blocked && keys.checkInspect(9).blocked);
        assert(keys.pageAllowed(33,164) && keys.pageAllowed(34,164));
        std::ofstream(path)<<R"({"bindings":{"zoom":[{"device":"key","code":164},{"device":"key","code":33}],"nightvision":[{"device":"key","code":162}]}})";
        keys.refresh(true);
        assert(!keys.checkInspect(164).blocked && keys.checkInspect(162).blocked);
        assert(!keys.pageAllowed(33,164) && keys.pageAllowed(34,164));
        assert(keys.pageAllowed(33,160) && !keys.pageAllowed(0,164) && !keys.pageAllowed(33,0));
        std::ofstream(path)<<"{}";keys.refresh(true);
        assert(keys.pageAllowed(33,164) && !keys.checkInspect(162).blocked);
        std::cout<<"PASS: host modifier, detail chord and page rebind protection restores after reload\n";
        keys.connect({});
    }
    g.clearShortcutInput();g.toolKeys.bind(164,legacy);
    g.tap(36);assert(!draw());
    g.edge(164,true);g.tap(36);g.tap('R');assert(draw(true)==1 && !draw(true));
    g.edge(36,true);assert(draw(true,36)==1);
    for(int frame=0;frame<120;++frame){g.edge(36,true);assert(!draw(true,36));}
    g.edge(36,false);assert(!draw(true,36) && !draw());
    g.edge(17,true);g.tap(36);g.edge(17,false);assert(!draw());
    for(int vk:{91,92}){physicalKey=vk;g.tap(36);assert(!draw());}
    physicalKey=0;g.edge(164,false);
    for(int wrong:{17,16,91,92}){
        g.clearShortcutInput();g.toolKeys.bind(164,legacy);
        assert(!g.toolKeys.take(true,[&](int vk){return vk==36 || vk==wrong;}));
        assert(!draw(true,36));
    }
    for(int mode=0;mode<4;++mode){
        g.clearShortcutInput();g.toolKeys.bind(164,legacy);g.edge(164,true);
        menu::foreground=mode!=2;ll::service::game.playing=mode!=3;
        g.edge(36,true,mode==0,mode==1);g.edge(36,false);
        menu::foreground=ll::service::game.playing=true;
        assert(!draw(true,36) && !draw());
    }
    g.clearShortcutInput();g.toolKeys.bind(36,legacy);g.tap(36);assert(!draw(true,36));
    g.toolKeys.bind('R',legacy);g.edge('R',true);g.tap(36);assert(draw()==1);
    g.toolKeys.bind(164,legacy);g.edge(164,true);g.tap(36);g.toolKeys.bind('V',legacy);assert(!draw());
    std::cout<<"PASS: inspect + Home respects conflicts, textbox, OS modifiers, rebind and repeated events\n";
    g.clearShortcutInput();g.bind(20);g.toolKeys.bind(164,legacy);
    g.edge(165,true);g.tap('R');g.edge(165,false);assert(!draw());
    physicalKey=165;g.edge(18,true);g.tap('R');g.edge(18,false);assert(!draw());physicalKey=0;
    // Polling and LL events must share the same edge even when polling wins.
    assert(draw(true,'R')==1);g.edge(164,true);g.edge('R',true);
    for(int k=0;k<120;++k){assert(!draw(true,'R'));g.edge('R',true);}
    g.edge('R',false);g.edge(164,false);assert(!draw(true,'R') && !draw());
    g.edge(164,true);g.tap('R');g.edge(164,false);assert(draw()==1);
    // A physically held inspection key and an omitted LL key-up.
    physicalKey=164;g.edge(33,true);assert(draw(true)==2);assert(!draw(true));
    g.tap(33);assert(draw(true)==2);physicalKey=0;
    g.edge(164,true);assert(!draw() && !draw());g.tap('R');assert(!draw());
    // Never let an old action follow a user into another input context.
    g.edge(164,true);g.tap('R');g.toolKeys.bind('V',legacy);assert(!draw());
    g.edge('V',true);g.edge('R',true,true);assert(!draw(true,'R'));
    g.toolKeys.bind(164,legacy);g.edge(164,true);g.tap(34);g.clearShortcutInput();assert(!draw(true,34));
    g.toolKeys.bind(164,legacy);menu::foreground=false;g.edge(164,true);g.tap('R');menu::foreground=true;assert(!draw());
    g.toolKeys.bind(164,legacy);ll::service::game.playing=false;g.edge(164,true);g.tap('R');ll::service::game.playing=true;assert(!draw());
    g.toolKeys.bind(0,legacy);assert(!draw(true,34));
    std::cout<<"PASS: inspection focus, modifiers, rebind, dropped release and polling/event deduplication\n";
    std::cout<<"PASS: focus, textbox, session clear, rebind, toggle, link and camera isolation\n";
}
"""
(out/'gameplay-keys.cpp').write_text(code,'utf8')
build.toolchain()
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8','/I'+str(root/'src'),
                '/I'+str(headers),'gameplay-keys.cpp','/Fe:gameplay-keys.exe'],cwd=out,check=True)
subprocess.run([out/'gameplay-keys.exe'],cwd=out,check=True)

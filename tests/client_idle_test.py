"""Replay the client HUD gate and actual renewal path outside Minecraft."""
from pathlib import Path
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import build


def source():
    client = (ROOT / 'src/Client.h').read_text('utf8')

    def part(start, stop):
        pos = client.index(start)
        return client[pos:client.index(stop, pos)]

    # Exercise the real reset paths below and verify the camera uses them.
    assert 'clear(Reset::ViewChange)' in part('void endFlight()', 'template<class Notify>')
    assert 'clear(Reset::ViewChange)' in part('if(!fly.enabled() && !standalonePreview', 'auto delta=fly.update')
    assert 'clear(Reset::ViewChange)' in part('if(viewCam.detached!=detached)', 'if(detached){')
    assert 'clear(Reset::AwaitPose)' in part('if(detached && !viewCam.pose)', 'auto sight=viewCam')
    assert 'clear();' in part('if(hudDimension &&', 'hudDimension=currentDim;return;')
    script = part('void received(std::string_view key', 'void handle(NetworkIdentifier')
    packet = part('void handle(NetworkIdentifier', 'void localTick(Level& level)')
    assert script.index('script::acknowledge') < script.index('script::slots') < script.index('!readingPreviews()')
    for route in (script, packet):
        assert route.index('!readingPreviews()') < route.index('stream.consume(') < route.index('incoming.read(')
    assert '!readingPreviews()' in part('void localTick(Level& level)', '// This event only runs')
    assert 'inactiveHud.load' in part('mouse=bus.emplaceListener<MouseInputEvent>', 'if(int vk=flightMouseVk(id);')
    frame = part('        if(playing){\n            if(inactiveHud.', '        if(textures.pending')
    return (CASE.replace('// GATE', part('    std::atomic_bool acceptPreviews=', '    void syncPreviewState()'))
            .replace('// RESET', part('    enum class Reset { Session,', '    void exitLevel()'))
            .replace('// FORGET', part('    void forgetTools()', '    bool renewStream='))
            .replace('// SHORTCUTS', part('    void clearShortcutInput()', '    void reconcileKeyboard()'))
            .replace('// HIDE', part('    void suspendHud()', '    void paint(ll::event::AfterUIRenderEvent'))
            .replace('// RELEASE', part('        if(stream.active() && !stream.paused && (aim ||', '        hud.clear();'))
            .replace('// RENEW', part('            if(stream.active() && !stream.paused && !pin.view && renewStream)',
                                     '            // An empty camera ray'))
            .replace('// FRAME', frame))


CASE = r"""
#include "PreviewStream.h"
#include <array>
#include <atomic>
#include <cassert>
#include <optional>
#include <iostream>
namespace camera {struct {bool enabled(){return false;}} flight;}
#include <mutex>
namespace camera {
    std::atomic_bool needView=false,focusTracking=false,hideSelection=false;
    std::atomic<void*> guideOwner=nullptr;
    void forget(){needView=false;}
    void stopHeartTracking(){}
    void clearSite(){}
}
struct Transition {
    struct Stub {
        void reset(){} void clear(){} void leave(){}
    } recentChests,chestTracker,mobBars,clientLiving,living,linkPress,display,synced,pointer,hud,toolKeys,panelKeys;
    struct {Stub pin,write,erase,releaseTarget,releasePerson,releaseAll;} villageWatch;
    struct {std::atomic_bool active=false;void clear(){}} spawnAreas;
    struct {bool running=true;void stop(){running=false;}} survey;
    struct {int target=0,next=0;} special;
    struct {int view=0;bool viaSpecial=false;} pin;
    int liveChest=0,chestPin=0,animalArrival=0,specialLink=0,pace=0,sampledLight=0,sampledEntity=0;
    int motion=0,villageMotion=0,heartMotion=0,merged=0,earlyChest=0,chestLanding=0,chestRecovery=0;
    int pageOwner=0,toolPage=0,hsaHold=0,selection=0;
    bool route=false,pinNow=false,renewStream=false;
    std::atomic_bool inactiveHud=false;
    std::mutex mutex;
    peek::PreviewStream stream;
    std::optional<int> aim,latest;
    void relay(int){}
    // FORGET
    // RESET
};
struct Client {
    struct {bool engaged(){return false;}} rig;
    struct Input {
        bool pending=true;
        int resets=0;
        void clear(){pending=false;++resets;}
    } gameMods,toolKeys,panelKeys,press,pinPress,censusPress,resetStatsPress,itemStatsPress,mobStatsPress,hsaPress,linkPress,flightPress;
    struct {Input pin,write,erase,releaseTarget,releasePerson,releaseAll;} villageWatch;
    bool pinNow=true;
    auto inputs(){
        return std::array{&gameMods,&toolKeys,&panelKeys,&press,&pinPress,&censusPress,&resetStatsPress,&itemStatsPress,&mobStatsPress,&hsaPress,&linkPress,&flightPress,
                          &villageWatch.pin,&villageWatch.write,&villageWatch.erase,&villageWatch.releaseTarget,&villageWatch.releasePerson,&villageWatch.releaseAll};
    }
    struct {bool view=false;} pin;
    struct {int polls=0;struct {bool enabled=true;} layout;void refresh(){++polls;}} options;
    struct {bool active=false;} census;
    struct {void leavePause(int*){}} settingsMenu;
    struct Size {int x=0,y=0;} size;
    struct {Size* mSize;} screen{&size};
    std::optional<int> aim,latest;
    int client=0,ui=0,clears=0,syncs=0,keys=0;
    peek::PreviewStream stream;
    std::string revisionRequest;
    bool renewStream=false;
    void endFlight(){}
    void toggleFrame(int,int,int,bool){++keys;}
    void syncPreviewState(){++syncs;}
    // GATE
    // SHORTCUTS
    void clear(){
        ++clears;pin={};
        // RELEASE
    }
    // HIDE
    void render(bool playing,bool saved=false){
        // FRAME
        // RENEW
    }
};
int main(){
    for(bool linked:{false,true}){
        Transition t;
        t.stream.advance(true);
        t.pin={42,linked};
        if(linked)t.special.target=t.specialLink=42;
        t.selection=7;
        using Reset=Transition::Reset;
        for(auto mode:{Reset::ViewChange,Reset::AwaitPose,Reset::AwaitPose,Reset::ViewChange}){
            camera::needView=true;
            t.aim=t.latest=99;t.chestPin=99;t.pinNow=true;
            t.clear(mode);
            assert(t.pin.view==42 && t.pin.viaSpecial==linked);
            assert(t.special.target==(linked?42:0) && t.specialLink==t.special.target);
            assert(t.selection==7 && t.survey.running);
            assert(!t.pinNow && !t.chestPin && !t.aim && !t.latest && t.renewStream);
            assert(camera::needView==(mode==Reset::AwaitPose));
        }
        t.clear();
        assert(!t.pin.view && !t.special.target && !t.specialLink && !t.selection && !t.survey.running);
    }
    {
        Client off;off.options.layout.enabled=false;off.census.active=true;
        off.render(true);assert(!off.census.active && !off.censusPress.pending);
    }
    for(bool linked:{true,false})for(bool pinned:{true,false}){
        Client test;
        test.acceptPreviews=true;
        if(linked)test.stream.advance(true);
        auto before=test.stream.revision;
        test.pin.view=pinned;
        if(!pinned)test.aim=7;
        test.latest=1;
        for(int i=0;i<14400;++i){
            test.render(false);
            assert(!test.readingPreviews());
        }
        assert(test.acceptPreviews && !test.latest && !test.aim);
        assert(!test.pinNow);
        for(auto input:test.inputs())assert(!input->pending && input->resets==1);
        assert(test.keys==14400 && !test.syncs && !test.options.polls && test.clears==1);
        assert(test.stream.revision==before && test.renewStream==linked);
        test.render(true,false);
        assert(test.readingPreviews() && test.syncs==1 && !test.options.polls && !test.renewStream);
        assert(test.stream.revision==before+linked);
        test.render(true);
        assert(test.stream.revision==before+linked && test.options.polls==1);
        for(auto input:test.inputs()){assert(input->resets==1);input->pending=true;}
        test.pinNow=true;
        test.acceptPreviews=false;
        test.suspendHud();test.render(true);
        assert(!test.readingPreviews() && !test.pinNow);
        for(auto input:test.inputs())assert(!input->pending && input->resets==2);
    }
    std::cout<<"PASS: freecam pin and special lock lifetime, 57600 hidden HUD passes, one shortcut reset per suspension, no repeated cleanup, settings polls or feature sync, "
                "one negotiated resume revision with and without a pinned view, local resume and disabled preview\n";
}
"""


if __name__ == '__main__':
    out = build.BUILD / 'local21/menuAB/client-idle'
    out.mkdir(exist_ok=True, parents=True)
    code = out / 'idle.cpp'
    code.write_text(source(), encoding='utf8')
    build.toolchain()
    os.environ['TMP'] = os.environ['TEMP'] = str(out)
    for cmd in (['clang-cl.exe', '/nologo', '/std:c++20', '/MD', '/EHsc', '/utf-8',
                 f'/I{ROOT / "src"}', 'idle.cpp'], [str(out / 'idle.exe')]):
        subprocess.run(cmd, cwd=out, check=True, creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS)

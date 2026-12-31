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

    script = part('void received(std::string_view key', 'void handle(NetworkIdentifier')
    packet = part('void handle(NetworkIdentifier', 'void localTick(Level& level)')
    assert script.index('script::acknowledge') < script.index('script::slots') < script.index('!readingPreviews()')
    for route in (script, packet):
        assert route.index('!readingPreviews()') < route.index('stream.consume(') < route.index('incoming.read(')
    assert '!readingPreviews()' in part('void localTick(Level& level)', '// This event only runs')
    assert 'inactiveHud.load' in part('mouse=bus.emplaceListener<MouseInputEvent>', 'if(int vk=flightMouseVk(id);')
    frame = part('        if(playing){\n            if(inactiveHud.', '        if(textures.pending')
    return (CASE.replace('// GATE', part('    std::atomic_bool acceptPreviews=', '    void syncPreviewState()'))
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
    std::cout<<"PASS: 57600 hidden HUD passes, one shortcut reset per suspension, no repeated cleanup, settings polls or feature sync, "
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

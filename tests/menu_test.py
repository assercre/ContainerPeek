"""Windows smoke test of the real menu state and JSON I/O using synthetic input.
Run from the project root after a client build. No game or live config required.
"""
from pathlib import Path
import sys
import os
import subprocess
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build
b=Path('.build')
headers=next((b/'headers').glob("json-*/json-*/single_include"))
settings=Path('src/Settings.h').read_text(encoding="utf8")
menu=Path('src/LamiumMenu.h').read_text(encoding="utf8")
client=Path('src/Client.h').read_text(encoding="utf8")
page=r"""
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <cassert>
#include <iostream>
#include <mutex>
#include <functional>
#include "HudLayout.h"
#include "ToggleKey.h"
int mask=0;
int heldModifiers(){return mask;}
enum {VK_MENU=0x12,VK_SHIFT=0x10,VK_F6=0x75,VK_LBUTTON=1};
bool held=false;
int GetAsyncKeyState(int k) {return k==VK_LBUTTON && held?0x8000:0;}
struct MouseAction { enum {ActionLeft=1,ActionMove=0,ActionMoveRelative=7,ActionWheel=4,DataDown=1,DataUp=0}; };
struct Font {};
struct RectangleArea {float x,x1,y,y1;};
struct HashedString {const char* s;};
namespace mce {struct Color {Color(unsigned){} Color(float,float,float,float){}};}
namespace ui {enum class TextAlignment {Center,Left};}
struct TextMeasureData {float scale,b;bool c,d,e;ui::TextAlignment a;};
struct CaretMeasureData {int a;bool b;};
struct IClientInstance {
    float mInvGuiScale=.5f;
    std::string name="pause_screen";
    IClientInstance* getGuiData(){return this;}
    std::string getScreenName(){return name;}
};
struct MinecraftUIRenderContext {
    IClientInstance mClient;
    std::vector<std::string> text;
    int rects=0,panels=0;
    std::vector<std::string> glyphs;
    void fillRectangle(RectangleArea r,mce::Color,float){assert(r.x1>r.x && r.y1>r.y);++rects;}
    void flushImages(mce::Color,float,HashedString){}
    void flushText(float,std::optional<float>){}
    void drawDebugText(RectangleArea,std::string s,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){text.push_back(s);}
    void drawText(Font&,RectangleArea,std::string s,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){text.push_back(s);}
};
namespace peek {
struct Vanilla {
    MinecraftUIRenderContext& ui;
    Vanilla(MinecraftUIRenderContext& ui,float):ui(ui){}
    bool panel(Grid const&){++ui.panels;return true;}
    bool glyph(std::string_view id,float,float,float,float){ui.glyphs.emplace_back(id);return true;}
    bool slots(Grid const&,int,bool){return true;}
    bool gauges(Grid const&,Furnace){return true;}
};
}
namespace glm {struct vec2{float x,y;};}
namespace ll::event {
struct ListenerPtr { explicit operator bool() const {return true;} };
struct AfterUIRenderEvent {
    MinecraftUIRenderContext ctx;
    glm::vec2 mSize{638,333},mPointerLocationPrevious{100,50};
    bool mIsExiting=false,mIsTerminating=false;
    bool stopped=false;
    void cancel(){stopped=true;}
    auto& screenView(){return *this;}
    auto& uiRenderContext(){return ctx;}
};
using UIRenderEvent=AfterUIRenderEvent;
using BeforeUIRenderEvent=AfterUIRenderEvent;
struct MouseInputEvent {
    int id,data,px,py;
    bool stopped=false;
    int actionButtonId() const{return id;}
    int buttonData()const{return data;}
    int x()const{return px;}
    int y()const{return py;}
    int dx()const{return px;}
    int dy()const{return py;}
    void cancel(){stopped=true;}
};
struct KeyInputEvent {
    bool stopped=false;
    int code=27;
    int keyCode()const{return code;}
    bool isDown()const{return true;}
    void cancel(){stopped=true;}
};
}
"""
page+=settings[settings.index("namespace peek {"):]
body=menu[menu.index("namespace peek::menu"):menu.index("inline std::atomic<Integration*>")]
body=body.replace("inline std::optional<WindowPointer> windowPointer", "inline std::optional<WindowPointer> simulatedCursor;\ninline std::optional<WindowPointer> windowPointer")
body=body.replace("#else\n    return {};\n#endif","#else\n    return simulatedCursor;\n#endif")
page+=body.replace('class Integration {','struct Integration {')
page+=r"""
inline std::atomic<Integration*> active=nullptr;
struct MenuText {
    static inline int result=0,attempts=0;
    static int hook(bool){++attempts;return result;}
};
"""
page+=menu[menu.index("inline void Integration::connect("):menu.index("inline void Integration::stop()")]
page+=r"""
struct Registry {
    bool present=false,enabled=false;
    static Registry& getInstance(){static Registry r;return r;}
    Registry* getMod(std::string_view name){assert(name=="Lamium");return present?this:nullptr;}
    bool isEnabled() const {return enabled;}
    std::filesystem::path getConfigDir()const{return "fixture-lamium-config";}
};
struct HostTest {
    void connectIcons(bool) {}
    Integration& settingsMenu;
    LamiumKeys lamiumKeys;
    KeyCheck currentCheck;
    int lastInspect=2;
    Clock::time_point noticeUntil{};
"""
page+=client[client.index("    void syncHost("):client.index("    void keyEvent(")]
page+=r"""
};
}
int main(int argc,char** argv){
    using namespace peek::menu;
    using peek::Clock;
    Integration test;
    auto path=std::filesystem::path("menu-fixture.json");
    std::string original=R"({"enabled":true,"inspectKey":164,"x":0.4,"opaqueCustom":42})";
    std::ofstream(path)<<original;
    test.reader.file=path;
    test.note=[](unsigned,char const*){};
    test.geo=*place(641,343,14,12,14);
    test.invScale=.5f; test.until=Clock::now()+std::chrono::seconds(3);
    auto hit=[&](Rect r,bool caught=true){
        ll::event::MouseInputEvent e{1,1,int((r.x+.5f*r.w)/test.invScale),int((r.y+.5f*r.h)/test.invScale)};
        test.mouse(e); assert(caught==e.stopped);test.process();
    };
    auto click=[&](Action a,int d=1){
        buttons([&](Button b){ if(b.action==a && b.step==d)hit(test.geo.map(b.box)); });
    };
    hit({1,1,1,1},false); assert(!test.opened);
    hit(test.geo.entry);assert(test.opened && test.draft.display.x==.4f);
    click(Header);click(Key);click(Cancel);assert(!test.opened);
    std::string raw;std::getline(std::ifstream(path),raw);assert(original==raw);
    hit(test.geo.entry);click(Header);click(Key);click(Size);
    test.pointer={test.geo.left+240,test.geo.top+42};
    ll::event::MouseInputEvent wheel{4,1,0,0};
    test.mouse(wheel);test.process();assert(wheel.stopped);
    click(Save);assert(!test.opened && !test.failed);
    auto result=nlohmann::json::parse(std::ifstream(path));
    assert(result["opaqueCustom"]==42 && result["showHeader"]==false && result["inspectKey"]==162 && result["scale"]==.73 && result["x"]==.41);
    {
        peek::Settings game;
        game.file=path;
        game.refresh();
        assert(test.refreshSaved(game) && game.layout.enabled);
        game.next=Clock::now()+std::chrono::hours(1);
        hit(test.geo.entry);click(Enabled);click(Cancel);
        assert(!test.refreshSaved(game) && game.layout.enabled);
        hit(test.geo.entry);click(Enabled);click(Save);
        assert(test.refreshSaved(game) && !game.layout.enabled && !test.refreshSaved(game));
        game.next=Clock::now()+std::chrono::hours(1);
        hit(test.geo.entry);click(Enabled);click(Save);
        assert(test.refreshSaved(game) && game.layout.enabled);
        std::cout<<"PASS: immediate disable and re-enable on save, no change after cancel\n";
    }
    hit(test.geo.entry);assert(!test.draft.display.showHeader);
    ll::event::KeyInputEvent esc{};test.keyboard(esc);test.process();assert(!test.opened && esc.stopped);
    ll::event::KeyInputEvent f6{false,0x75},other{false,'W'};
    test.keyboard(other);test.process();assert(!other.stopped && !test.opened);
    test.keyboard(f6);test.process();assert(!f6.stopped && !test.opened);
    hit(test.geo.entry);assert(test.opened);
    test.keyboard(f6);test.process();assert(!f6.stopped && test.opened);
    click(Cancel);assert(!test.opened);
    test.until={};hit(test.geo.entry,false);
    f6.stopped=false;test.keyboard(f6);test.process();assert(!test.opened && !f6.stopped);
    auto idle=editorPanel("HUD 布局",{230,78,181,14},641,343);
    assert(idle && editorPanel("点击选择，拖动移动",{230,89,181,14},641,343));
    assert(!editorPanel("HUD 布局",{12,78,98,14},641,343));
    test.enterEditor(*idle,641,343);
    test.until=Clock::now()+std::chrono::seconds(3);
    assert(test.inEditor && !test.opened);
    auto& l=test.draft.display;
    auto& editor=test.editor;
    auto send=[&](float x,float y,int state) {
        ll::event::MouseInputEvent e{1,state,int(x*2),int(y*2)};
        test.mouse(e); return e.stopped;
    };
    auto tag=editor.parts(l).tag;
    assert(!overlaps(tag,*idle));
    assert(!send(340,150,1) && !editor.moving());
    assert(!send(30,15,1) && !editor.moving());
    auto first=editor.panel(l);
    assert(send(tag.x+15,tag.y+6,1) && editor.moving());
    assert(!send(tag.x+15+88,tag.y+6+53,0) && !editor.moving() && !test.failed);
    auto moved=editor.panel(l);
    assert(std::abs(moved.x-first.x-88)<.1f && std::abs(moved.y-first.y-53)<.1f);
    auto changed=nlohmann::json::parse(std::ifstream(path));
    assert(changed["inspectKey"]==162 && changed["opaqueCustom"]==42 && !changed["showHeader"]);
    assert(changed["offsetX"]==0 && changed["offsetY"]==0);
    test.pointer={moved.x+2,moved.y+5};
    wheel.stopped=false; test.mouse(wheel);
    assert(wheel.stopped && test.draft.label(Size)=="78%");
    auto handle=editor.parts(l).handle;
    assert(send(handle.x+4,handle.y+4,1) && editor.grab==HudLayout::Resize);
    send(handle.x+34,handle.y+12,0);
    assert(l.scale>.78f);
    auto scale=l.scale;
    auto before=editor.panel(l);
    assert(send(before.x+8,before.y+8,1));
    editor.follow(l,{110,100},false);
    test.keyboard(esc);
    assert(!editor.moving() && l.scale==scale && editor.panel(l).x==before.x);
    ll::event::KeyInputEvent right{false,0x27};
    test.keyboard(right); assert(right.stopped && editor.panel(l).x==before.x+1);
    auto kind=editor.parts(l).kind;
    assert(send(kind.x+3,kind.y+4,1) && editor.sample==1);
    assert(editor.panel(l).rows==6);
    auto sampleButtons=editor.parts(l);
    assert(send(sampleButtons.next.x+5,sampleButtons.next.y+5,1) && editor.current().oven);
    assert(send(sampleButtons.next.x+5,sampleButtons.next.y+5,1) && editor.current().slots==6);
    assert(editor.panel(l).rows==2 && editor.panel(l).columns==3);
    ll::event::KeyInputEvent downPage{false,0x22},upPage{false,0x21};
    test.keyboard(downPage);assert(downPage.stopped && editor.current().slots==1);
    test.keyboard(upPage);assert(upPage.stopped && editor.current().slots==6);
    assert(send(sampleButtons.prev.x+4,sampleButtons.prev.y+4,1) && editor.current().oven);
    test.pointer={sampleButtons.kind.x+4,sampleButtons.kind.y+4};
    wheel.stopped=false;test.mouse(wheel);
    assert(wheel.stopped && editor.sample==1 && l.scale==scale && !editor.dirty);
    test.trackSamplePointer({test.pointer,false});
    test.trackSamplePointer({test.pointer,true});
    test.trackSamplePointer({test.pointer,true});
    assert(editor.sample==2);
    assert(send(test.pointer.x,test.pointer.y,1) && editor.sample==2);
    test.trackSamplePointer({test.pointer,false});
    auto done=editor.parts(l).done;
    assert(send(done.x+3,done.y+4,1) && !editor.selected);
    assert(!editor.key(l,VK_F6,false) && !editor.selected);
    test.keyboard(f6);assert(!f6.stopped && !editor.selected && !test.opened);
    test.until={};test.enterEditor(*idle,641,343);
    assert(!editor.selected && l.scale==scale && editor.panel(l).x==before.x+1);
    assert(!send(tag.x+8,tag.y+4,1));
    test.inEditor=false;
    test.until=Clock::now()+std::chrono::seconds(8);
    using namespace peek;
    auto lam=std::filesystem::path("lamium-keys-fixture.json");
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[{"device":"key","code":78}],"zoom":[{"device":"mouse","code":4}],"row.toggle":[{"device":"key","code":162},{"device":"key","code":81}],"openworldmap":[],"settings":[]}})";
    test.conflicts.connect(lam);
    auto check=[&](int vk,int mods=0){return test.conflicts.check({vk,mods},164);};
    assert(check('N').blocked && check('N').message.find("夜视")!=std::string::npos);
    assert(check('L').blocked && check(114).blocked && check('F').blocked);
    assert(!check('R').blocked && !check('R').message.empty());
    assert(!check('C').blocked && !check('M').blocked && !check('K').blocked);
    assert(!check('Q').blocked && !check('Q').message.empty() && check('Q',1).blocked);
    assert(check('N',1).blocked && !check('Q',2).blocked);
    assert(test.conflicts.check({'V',0},86).blocked);
    hit(test.geo.entry);assert(test.opened);
    click(Bind);assert(test.listening);
    auto keypress=[&](int k){ll::event::KeyInputEvent e{false,k};test.keyboard(e);assert(e.stopped);};
    keypress('N');assert(test.listening && !test.rejected.empty() && test.binding.key=='K');
    keypress(27);assert(!test.listening && test.opened && test.binding.key=='K');
    click(Bind);mask=1;keypress(17);keypress('K');mask=0;
    assert(!test.listening && test.binding.name()=="Ctrl+K");
    click(Save);assert(!test.opened);
    hit(test.geo.entry);assert(test.binding.name()=="Ctrl+K");
    click(Unbind);assert(test.binding.key==0);
    click(Bind);keypress('K');assert(test.binding.name()=="K");
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[{"device":"key","code":75}]}})";
    click(Save);assert(test.opened && test.listening && check('K').blocked);
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[]}})";
    keypress('K');click(Save);assert(!test.opened && !check('K').blocked);
    std::ofstream(lam)<<"{";
    test.conflicts.refresh(true);assert(check('K').blocked);
    std::ofstream(lam)<<"{}";test.conflicts.refresh(true);assert(!check('K').blocked && check('C').blocked);
    TogglePress gate;
    gate.bind({'K',0});
    gate.observe('K',true,0,false);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,false);
    gate.observe('K',true,1,true);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,true);
    gate.observe('K',true,0,true);assert(gate.take({'K',0}));
    gate.observe('K',true,0,true);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,true);
    gate.observe('K',true,0,true);assert(gate.take({'K',0}));
    gate.bind({0,0});gate.observe('K',true,0,true);assert(!gate.take({0,0}));
    assert(saveEnabled(path,{'K',0},false));
    auto saved=nlohmann::json::parse(std::ifstream(path));
    assert(!saved["enabled"] && saved["opaqueCustom"]==42 && saved["scale"].get<float>()==scale);
    assert(saveEnabled(path,{'K',0},true));
    assert(!saveEnabled(path,{'L',0},false));
    // Pause view at the supplied screenshot's 4x GUI scale. Draw the
    // production settings and editor against a recording UI context.
    ll::event::AfterUIRenderEvent ev;
    auto& ctx=ev.ctx;
    auto renderPause=[&]{
        ctx.text.clear();ctx.rects=ctx.panels=0;ctx.glyphs.clear();ev.stopped=false;
        if(test.standalone)test.beforePause(ev,"pause_screen");
        // A closing dialog must not leave a half-painted layer for the
        // game to draw over. The entry belongs to the after pass only.
        if(!ev.stopped) assert(ctx.text.empty() && !ctx.rects && !ctx.panels && ctx.glyphs.empty());
        test.pause(ev,"pause_screen");
        assert(ev.stopped==(test.opened && test.standalone));
    };
    auto contains=[&](std::string_view word){
        for(auto const& s:ctx.text) if(s.find(word)!=std::string::npos)return true;
        return false;
    };
    test.selectHost(lam);
    renderPause();assert(!test.standalone && ctx.text.empty() && test.until==Clock::time_point{});
    assert(!showPauseEntry(true,"pause_screen","pause_screen",false));
    assert(!showPauseEntry(false,"hud_screen","pause_screen",false));
    assert(!showPauseEntry(false,"pause_screen","settings_screen",false));
    assert(!showPauseEntry(false,"pause_screen","pause_screen",true));
    assert(showPauseEntry(false,"pause.pause_screen","pause_screen",false));
    assert(!placePause(0,0) && !placePause(1,127));
    test.selectHost({});
    assert(test.standalone && !test.conflicts.connected() && !check('C').blocked);
    ctx.mClient.mInvGuiScale=.25f;
    for(float w:{256.f,320.f,426.f,512.f,638.f,853.f,960.f,1280.f})
        for(float h:{144.f,180.f,240.f,333.f,480.f,720.f}) {
            ev.mSize={w,h};renderPause();
            auto g=test.geo;
            assert(ctx.rects>=4 && ctx.text.size()==1 && ctx.text.front()=="容器预览");
            assert(g.entry.x>w*.65f && g.entry.y>h*.77f && g.entry.x+g.entry.w<=w && g.entry.y+g.entry.h<=h);
            assert(g.left>=0 && g.top>=0 && g.left+404*g.scale<=w && g.top+226*g.scale<=h);
            ll::event::MouseInputEvent entry{1,1,int(4*(g.entry.x+g.entry.w/2)),int(4*(g.entry.y+g.entry.h/2))};
            test.mouse(entry);renderPause();
            assert(entry.stopped && test.opened && contains("调整布局") && ev.stopped);
            assert(ctx.glyphs.size()==3 && ctx.glyphs[0]=="textures/ui/settings_glyph_color_2x");
            assert(!contains("Lamium") && !contains("F6") && !contains("ContainerPeek"));
            auto rect=g.map(arrangeButton);
            simulatedCursor=WindowPointer{{rect.x+rect.w*.5f,rect.y+rect.h*.5f},false};
            renderPause();assert(!test.inEditor);
            simulatedCursor->left=true;renderPause();
            assert(test.inEditor && test.editor.selected && contains("完成"));
            simulatedCursor->left=false;renderPause();
            test.keyboard(esc);renderPause();assert(test.opened && !test.inEditor);
            ll::event::MouseInputEvent staleClick{1,1,0,0};
            test.mouse(staleClick);assert(staleClick.stopped && test.inEditor);
            renderPause();assert(contains("完成"));
            test.keyboard(esc);renderPause();assert(test.opened && !test.inEditor);
            simulatedCursor.reset();
            test.keyboard(esc);renderPause();assert(!test.opened);
        }
    ev.mSize={638,333}; renderPause();
    auto box=test.geo.entry;
    assert(box.x*4>2145 && box.y*4>1054 && box.x*4+box.w*4<=2552 && (box.y+box.h)*4<=1332);
    auto clickPause=[&](Rect r,bool consume=true){
        ll::event::MouseInputEvent e{1,1,int(4*(r.x+r.w*.5f)),int(4*(r.y+r.h*.5f))};
        test.mouse(e);assert(e.stopped==consume);renderPause();
    };
    auto control=[&](Action a){
        Rect target{};
        buttons([&](Button b){if(b.action==a && b.step>0) target=test.geo.map(b.box);});
        assert(target.w>0);clickPause(target);
    };
    clickPause({200,100,10,10},false);
    f6.stopped=false;test.keyboard(f6);renderPause();assert(!f6.stopped && !test.opened);
    clickPause(box);assert(test.opened);
    auto moveCursor=[&](float x,float y) {
        ll::event::MouseInputEvent e{0,0,int(x*4),int(y*4)};
        test.mouse(e);assert(e.stopped);
        renderPause();
        assert(test.pointer.x==e.px*.25f && test.pointer.y==e.py*.25f);
    };
    auto checkMouseCapture=[&]() {
        for(int b:{0,1,2,3,4,5,6,7}) for(int data:{1,0}) {
            ll::event::MouseInputEvent e{b,data,4,4};
            test.mouse(e);assert(e.stopped);
        }
    };
    checkMouseCapture();
    moveCursor(50,120);
    ll::event::MouseInputEvent relative{7,0,-12,20};
    test.mouse(relative);renderPause();
    assert(relative.stopped && test.pointer.x==47 && test.pointer.y==125);
    auto baseline=nlohmann::json::parse(std::ifstream(path));
    clickPause({2,2,10,10});assert(test.opened);
    control(Bind);keypress('C');renderPause();
    assert(!test.listening && test.binding.key=='C' && !contains("Lamium"));
    clickPause(test.geo.map(arrangeButton));
    assert(test.inEditor && editor.selected && contains("完成") && !contains("F6") && contains("自动保存"));
    clickPause({0,0,1,1});assert(editor.selected);
    auto tag2=editor.parts(l).tag;
    auto start2=editor.panel(l);
    clickPause(tag2);assert(editor.moving());
    moveCursor(tag2.x+tag2.w*.5f-65,tag2.y+tag2.h*.5f-25);
    ll::event::MouseInputEvent release{1,0,int(test.pointer.x*4),int(test.pointer.y*4)};
    test.mouse(release);renderPause();
    assert(release.stopped && !editor.moving() && std::abs(editor.panel(l).x-start2.x)>20);
    auto movedLayout=nlohmann::json::parse(std::ifstream(path));
    assert(contains("已保存") && movedLayout["x"]!=baseline["x"]);
    assert(movedLayout["toggleKey"]==baseline["toggleKey"] && movedLayout["opaqueCustom"]==42);
    clickPause(editor.parts(l).done);assert(!test.inEditor && test.opened);
    control(Cancel);assert(!test.opened && nlohmann::json::parse(std::ifstream(path))==movedLayout);
    clickPause(box);assert(test.binding.key=='K');
    assert(std::abs(l.x-movedLayout["x"].get<float>())<.0001f);
    clickPause(test.geo.map(arrangeButton));
    moveCursor(editor.parts(l).tag.x+4,editor.parts(l).tag.y+4);
    wheel.stopped=false;test.mouse(wheel);renderPause();
    assert(wheel.stopped && l.scale>scale);
    test.keyboard(esc);renderPause();assert(!test.inEditor && test.opened);
    assert(nlohmann::json::parse(std::ifstream(path))["scale"]>baseline["scale"]);
    held=true;control(Save);
    assert(test.opened && test.closeOnRelease && contains("保存并完成") && contains("返回") && ev.stopped);
    renderPause();assert(test.opened && ev.stopped && ctx.mClient.name=="pause_screen");
    ll::event::MouseInputEvent up{1,0,100,100},outsideMove{0,0,32,10};
    held=false; test.mouse(up);renderPause();assert(up.stopped);
    auto stayedPaused=[&] {
        for(int i=0;i<12;i++){
            assert(!ev.stopped && !test.opened && !test.modal() && !test.closeOnRelease);
            assert(ctx.text.size()==1 && ctx.text.front()=="容器预览" && !ctx.panels);
            assert(ctx.mClient.name=="pause_screen" && ctx.glyphs.empty());
            renderPause();
        }
        test.mouse(outsideMove);
        assert(!outsideMove.stopped);
    };
    stayedPaused();
    auto updated=nlohmann::json::parse(std::ifstream(path));
    assert(!test.opened && updated["scale"]>baseline["scale"] && updated["opaqueCustom"]==42);
    // No game button events after opening. Simulate Windows down, motion,
    // release, completion, closing the dialog and reloading the configuration.
    clickPause(box);
    auto physical=[&](Pointer point,bool down) {
        simulatedCursor=WindowPointer{point,down}; renderPause();
    };
    auto tapPhysical=[&](Rect rect) {
        Pointer mid{rect.x+rect.w/2,rect.y+rect.h/2};
        physical(mid,false);physical(mid,true);physical(mid,false);
    };
    tapPhysical(test.geo.map(arrangeButton));
    assert(test.inEditor && editor.selected);
    auto oldPos=editor.panel(l);
    Pointer origin{oldPos.x+10,oldPos.y+10};
    Pointer finish{origin.x+42,origin.y+14};
    physical(origin,true);assert(editor.moving());
    ll::event::MouseInputEvent latePress{1,1,0,0};
    test.mouse(latePress);assert(latePress.stopped && editor.moving());
    physical(finish,true);assert(editor.moving());
    assert(nlohmann::json::parse(std::ifstream(path))==updated);
    physical(finish,false);assert(!editor.moving() && contains("已保存"));
    auto newPos=editor.panel(l);
    assert(std::abs(newPos.x-oldPos.x-42)<1.1f && std::abs(newPos.y-oldPos.y-14)<1.1f);
    auto dragged=nlohmann::json::parse(std::ifstream(path));
    assert(dragged["x"]!=updated["x"] && dragged["y"]!=updated["y"] && dragged["opaqueCustom"]==42);
    tapPhysical(editor.parts(l).done);assert(!test.inEditor && test.opened);
    test.keyboard(esc);renderPause();assert(!test.opened);
    simulatedCursor.reset();clickPause(box);clickPause(test.geo.map(arrangeButton));
    assert(test.inEditor && std::abs(editor.panel(l).x-newPos.x)<1.1f);
    auto handle2=editor.parts(l).handle;
    physical({handle2.x+3,handle2.y+3},false);physical({handle2.x+3,handle2.y+3},true);
    assert(editor.grab==HudLayout::Resize);
    physical({handle2.x+24,handle2.y+16},false);
    assert(nlohmann::json::parse(std::ifstream(path))["scale"]>dragged["scale"]);
    test.keyboard(esc);renderPause();test.keyboard(esc);renderPause();assert(!test.opened);
    simulatedCursor.reset();
    std::cout<<"PASS: OS-only drag, late event, release autosave, Done, reload and resize; unsaved shortcut not committed\n";
    clickPause(box);
    test.until=Clock::now()-std::chrono::seconds(1);
    renderPause();assert(test.opened && ev.stopped && contains("调整布局"));
    Rect saveButton{};
    buttons([&](Button b){if(b.action==Save)saveButton=test.geo.map(b.box);});
    tapPhysical(saveButton);assert(!test.opened && !ev.stopped);
    simulatedCursor.reset();
    stayedPaused();
    clickPause(box);test.reader.file="nonexistent-folder/missing-config.json";
    control(Save);assert(test.opened && test.failed && !test.closeOnRelease);
    test.reader.file=path;control(Cancel);
    assert(!test.opened && !ev.stopped && ctx.text.size()==1);
    std::cout<<"PASS: Save and finish, wait for release, OS-only save, same pause menu for 12 frames, no stale dialog, failed write and return\n";
    clickPause(box);
    auto valueBox=[&](Action a) {return test.geo.map(numberBox(a));};
    auto typeNumber=[&](Action a,std::string s) {
        tapPhysical(valueBox(a));assert(test.number.field==a && !test.number.down);
        for(auto c:s) keypress(c=='-'?0xbd:c);
        renderPause();
        assert(!contains("|") && contains(s+(Draft::percentValue(a)?"%":"")));
        keypress(13);renderPause();assert(!test.number.active() && test.opened);
    };
    typeNumber(Size,"85");typeNumber(Opacity,"41");
    typeNumber(Horizontal,"0");typeNumber(Vertical,"100");typeNumber(OffsetX,"-237");
    typeNumber(OffsetY,"9999");
    assert(l.scale==.85f && l.opacity==.41f && l.x==0 && l.y==1 && l.dx==-237 && l.dy==4096);
    tapPhysical(valueBox(OffsetY));keypress(0x6d);keypress(0x67);keypress(13);
    assert(l.dy==-7);
    tapPhysical(valueBox(Vertical));keypress('3');keypress(27);renderPause();
    assert(l.y==1 && test.opened && !test.number.active());
    auto value=valueBox(Size);
    Pointer startDrag{value.x+20,value.y+8},midDrag{value.x+40,value.y+8};
    physical(startDrag,true);physical(midDrag,true);assert(test.number.dragging && l.scale==.95f);
    physical(midDrag,false);assert(!test.number.active());
    wheel.stopped=false;test.mouse(wheel);renderPause();assert(wheel.stopped && l.scale==.96f);
    mask=2;test.mouse(wheel);renderPause();assert(l.scale==1.06f);
    physical(startDrag,true);physical(midDrag,true);assert(l.scale==1.50f);
    keypress(27);physical(midDrag,false);mask=0;
    assert(!test.number.active() && test.opened && l.scale==1.06f);
    tapPhysical(valueBox(OffsetY));keypress('3');keypress('4');
    tapPhysical(saveButton);assert(!test.opened && !ev.stopped);
    auto edited=nlohmann::json::parse(std::ifstream(path));
    assert(edited["scale"]==1.06 && edited["offsetX"]==-237 && edited["offsetY"]==34 &&
        edited["opacity"]==.41 && edited["x"]==0 && edited["y"]==1);
    simulatedCursor.reset();stayedPaused();
    std::cout<<"PASS: six numeric fields, typed and keypad negatives, mouse drag, wheel, Shift, clamp, cancel, save while typing\n";
    clickPause(box);control(Bind);
    ctx.mClient.name="settings_screen";renderPause();
    assert(ctx.text.empty() && !test.opened && !test.listening && !test.inEditor);
    clickPause(box,false);
    ctx.mClient.name="pause_screen";renderPause();clickPause(box);control(Bind);
    test.selectHost(lam);renderPause();
    assert(ctx.text.empty() && !test.opened && !test.listening && test.conflicts.connected() && check('C').blocked);
    clickPause(box,false);
    Font font;Frame scene{&ctx,641,343,{1,1},false};
    auto renderLinked=[&]{
        ctx.text.clear();ctx.glyphs.clear();
        test.paint(ctx,*place(641,343,14,12,14),&font,std::nullopt,scene);
    };
    renderLinked();assert(ctx.text.size()==1 && ctx.text.front()=="容器预览" && ctx.glyphs.empty());
    f6.stopped=false;test.keyboard(f6);renderLinked();
    assert(!test.opened && !f6.stopped && !contains("F6"));
    hit(test.geo.entry);renderLinked();
    assert(test.opened && !contains("调整布局") && contains("开关键") && !contains("F6"));
    checkMouseCapture();
    test.keyboard(esc);renderLinked();
    assert(!test.opened);
    auto pick=[&](Action a) {
        Rect target{};
        buttons([&](Button b){if(b.action==a && b.step>0) target=test.geo.map(b.box);});
        assert(target.w>0);return peek::Pointer{target.x+target.w*.5f,target.y+target.h*.5f};
    };
    for(float layoutScale:{.45f,.6f,.8f,1.f}) for(float inv:{.25f,.5f,1.f}) {
        ctx.mClient.mInvGuiScale=inv;
        Frame scaled{&ctx,641*layoutScale,343*layoutScale,{1,1},false};
        auto layout=*place(scaled.w,scaled.h,layoutScale*14,layoutScale*12,layoutScale*14);
        auto draw=[&]{
            ctx.text.clear();
            test.paint(ctx,layout,&font,std::nullopt,scaled);
        };
        auto physicalClick=[&](Action action,bool omitEvent){
            auto at=pick(action);
            simulatedCursor=WindowPointer{at,false};draw();
            simulatedCursor->left=true;
            ll::event::MouseInputEvent btn{1,1,0,0};
            if(omitEvent){
                draw();draw();
                if(test.opened) {test.mouse(btn);assert(btn.stopped);}
            } else {test.mouse(btn);assert(btn.stopped);draw();}
            draw();
            simulatedCursor->left=false;draw();
            simulatedCursor.reset();
        };
        draw();hit(test.geo.entry);draw();
        assert(test.opened);
        auto prev=test.draft.display.showHeader;
        physicalClick(Header,true);assert(test.draft.display.showHeader!=prev);
        physicalClick(Header,false);assert(test.draft.display.showHeader==prev);
        auto opacity=test.draft.display.opacity;
        physicalClick(Opacity,true);
        assert(std::abs(test.draft.display.opacity-std::min(1.f,opacity+.05f))<.001f);
        physicalClick(Header,true);
        physicalClick(Save,true);
        assert(!test.opened && !test.failed);
        auto file=nlohmann::json::parse(std::ifstream(path));
        assert(file["showHeader"]!=prev && file["opaqueCustom"]==42);
        hit(test.geo.entry);draw();
        assert(test.opened && test.draft.display.showHeader!=prev);
        physicalClick(Header,false);physicalClick(Cancel,false);assert(!test.opened);
        assert(nlohmann::json::parse(std::ifstream(path))==file);
    }
    ctx.mClient.mInvGuiScale=.25f;
    std::cout<<"PASS: Lamium missed press, delayed press, stale coordinates, save, reload and cancel at 12 scale combinations\n";
    ctx.text.clear();test.paint(ctx,{},&font,idle,scene);
    assert(test.inEditor && !test.editor.selected && contains("容器预览") && !contains("F6"));
    test.keyboard(f6);assert(!f6.stopped && !test.editor.selected);
    test.selectHost({});renderLinked();assert(!test.opened && ctx.text.empty());
    HostTest host{test};auto& registry=Registry::getInstance();
    auto verifyHost=[&](bool standalone,bool connected) {
        host.syncHost();renderPause();
        assert(test.standalone==standalone && bool(active.load())!=standalone);
        assert(host.lamiumKeys.connected()==connected && host.lastInspect==-1);
        assert(contains("容器预览")==standalone);
        assert(host.lamiumKeys.check({'C',0},164).blocked==connected);
        renderLinked();assert(contains("容器预览")!=standalone && !contains("F6"));
    };
    verifyHost(true,false);
    registry.present=true;
    verifyHost(true,false);assert(MenuText::attempts==0);
    registry.enabled=true;MenuText::result=1;
    verifyHost(true,true);
    MenuText::result=0;verifyHost(false,true);
    registry.enabled=false;verifyHost(true,false);
    registry.enabled=true;verifyHost(false,true);
    assert(MenuText::attempts==2);
    std::cout<<"PASS: absent, disabled, unavailable integration, enabled, disabled again, re-enabled\n";
    std::cout<<"PASS: modal render, toggle assets, absolute and relative cursor, buttons, wheel, trailing release, restored input\n";
    std::cout<<"PASS: 48 pause sizes, visual mode, top view, 4x clicks, drag, cancel/save, switching hosts\n";
    std::cout<<"PASS: layout entry with missing mouse event and stale event coordinates at all 48 sizes\n";
    if(argc>1) {
        test.conflicts.connect(argv[1]);
        for(int vk:{'K','L','C','H','N','P','U','G','V','F','M'}) {
            auto status=check(vk);std::cout<<char(vk)<<" "<<(status.blocked?"blocked ":"ok ")<<status.message<<"\n";
        }
    }
    std::cout<<"PASS: shortcut capture, conflicts, overrides, layers, recheck, activation and persistence\n";
    std::cout<<"PASS: HUD editor recognition, scaled drag/release, automatic save and reload, wheel, resize, nudge, sample, Esc and pass-through\n";
    std::cout<<"PASS: no F6 label or automatic action, scaled clicks, cancel, wheel, save, reload, unknown key preservation, Escape, timeout\n";
}
"""
(b/"menu-fixture.cpp").write_text(page,encoding="utf8")
build.toolchain()
subprocess.run(["clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8",f"/I{headers.resolve()}", "/I"+str(Path('src').resolve()),"menu-fixture.cpp","/Fe:menu-fixture.exe"],cwd=b,check=True)
live=os.environ.get("PEEK_CHECK_LAMIUM")
subprocess.run([str((b/"menu-fixture.exe").resolve())]+([live] if live else []),cwd=b,check=True)

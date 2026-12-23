#pragma once
#include "Settings.h"
#include "StatueIcons.h"
#include "HudLayout.h"
#include "ToggleKey.h"
#include "Vanilla.h"
#include <Windows.h>
#include <ll/api/event/input/KeyInputEvent.h>
#include <ll/api/event/input/MouseInputEvent.h>
#include <ll/api/memory/Hook.h>
#include <ll/api/mod/ModManagerRegistry.h>
#include <mc/deps/input/MouseAction.h>
#include <mc/client/gui/Font.h>
#include <mc/deps/core/string/HashedString.h>

namespace peek::menu {
using Notice=std::function<void(unsigned,char const*)>;

// Keep only a frame's layout. No screen, item, or Lamium object is retained.
struct Frame {
    MinecraftUIRenderContext* context{};
    float w{},h{};
    Pointer cursor{};
    bool drawn{};
};
inline thread_local Frame frame;
// MouseDevice can keep the previous position while our dialog consumes move
// events. Map the visible OS cursor into the rendered viewport, never warp it.
struct WindowPointer { Pointer pos; bool left; };
inline std::optional<WindowPointer> windowPointer(float w,float h) {
#ifdef LL_PLAT_C
    HWND window=GetForegroundWindow();
    DWORD pid=0;
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId()) return {};
    CURSORINFO info{sizeof(CURSORINFO)};
    RECT area{};
    if(!GetCursorInfo(&info) || !(info.flags&CURSOR_SHOWING) || !GetClientRect(window,&area) ||
       area.right<=0 || area.bottom<=0 || w<=0 || h<=0) return {};
    POINT p=info.ptScreenPos;
    if(!ScreenToClient(window,&p) || !PtInRect(&area,p)) return {};
    return WindowPointer{{w*float(p.x)/area.right,h*float(p.y)/area.bottom},(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0};
#else
    return {};
#endif
}
class Integration {
    std::mutex mutex;
    Geometry geo;
    Pointer pointer{};
    Clock::time_point until{};
    float invScale=0;
    bool opened=false,failed=false;
    bool standalone=false;
    bool closeOnRelease=false;
    bool drewPause=false;
    unsigned consumedButtons=0;
    std::optional<Pointer> dialogCursor;
    float viewportW=0,viewportH=0;
    bool leftWasDown=true;
    bool polledPress=false;
    Clock::time_point layoutSavedUntil{};
    bool inEditor=false;
    HudLayout editor;
    Draft draft;
    NumberInput number;
    Shortcut binding;
    LamiumKeys conflicts;
    bool listening=false;
    std::string rejected;
    Settings reader;
    std::atomic_bool changedOnDisk=false;
    Notice note;
    std::vector<Button> pending;
    ll::event::ListenerPtr view,click,key;
    bool hooked=false;
    void dismiss() {
        until={}; pending.clear(); opened=inEditor=listening=failed=false;
        editor={}; number={}; rejected.clear(); invScale=0;
        dialogCursor.reset(); consumedButtons=0; leftWasDown=true; polledPress=false;
        layoutSavedUntil={}; closeOnRelease=false;
    }
    bool modal() const {return opened || (!pending.empty() && pending.front().action==Open);}
    void selectHost(std::filesystem::path const& bindings) {
        dismiss();
        standalone=bindings.empty();
        conflicts.connect(bindings);
    }
    bool save(bool layoutOnly=false) {
        auto const& path=reader.file;
        std::error_code ec;
        if(std::filesystem::file_size(path,ec)>8192 || ec) return false;
        std::ifstream in(path);
        auto j=nlohmann::json::parse(in,nullptr,false,true);
        in.close();
        if (!j.is_object()) return false;
        auto const& l=draft.display;
        auto round=[](float x){return std::round(double(x)*100000)/100000;};
        if (!layoutOnly) {
            j["enabled"]=l.enabled; j["showHeader"]=l.showHeader; j["inspectKey"]=draft.key;
            j["opacity"]=round(l.opacity);
            j["toggleKey"]=binding.key;
            j["toggleModifiers"]=binding.mods;
        }
        j["scale"]=round(l.scale);
        j["x"]=round(l.x); j["y"]=round(l.y);
        j["pivotX"]=round(l.pivotX); j["pivotY"]=round(l.pivotY);
        j["offsetX"]=round(l.dx); j["offsetY"]=round(l.dy);
        auto data=j.dump(4)+"\n";
        if (data.size()>8192) return false;
        auto temp=path; temp+=".peek.tmp";
        std::ofstream out(temp,std::ios::trunc|std::ios::binary);
        out<<data; out.close();
        if (!out) return false;
        std::filesystem::rename(temp,path,ec);
        if(!ec)changedOnDisk.store(true);
        return !ec;
    }
    void enterEditor(Rect panel,float width,float height) {
        if (!inEditor || Clock::now()>=until || width!=editor.w || height!=editor.h) {
            number={};
            editor={};
            dialogCursor.reset(); consumedButtons=0;
            listening=opened=failed=false;
            pending.clear();
            reader.next={}; reader.last={}; reader.refresh();
            draft={reader.layout,reader.inspectKey};
            inEditor=true;
        }
        editor.w=width; editor.h=height; editor.instructions=panel;
    }
    void commitLayout() {
        if(!editor.dirty) return;
        failed=!save(true);
        editor.dirty=failed;
        if(failed) note(31,"HUD layout write failed");
        else {
            layoutSavedUntil=Clock::now()+std::chrono::milliseconds(1800);
            note(29,"HUD layout saved to ContainerPeek");
            if(standalone) note(50,"pause layout saved");
        }
    }
    void beginArrange() {
        if(!standalone || !opened || inEditor) return;
        listening=false; rejected.clear();
        editor={}; editor.selected=true;
        editor.w=viewportW; editor.h=viewportH;
        layoutSavedUntil={}; failed=false;
        inEditor=true;
        note(46,"pause layout requested");
    }
    void finishArrange() {
        commitLayout();
        if(failed) {editor.selected=true;return;}
        inEditor=false;
        note(52,"pause layout finished");
    }
    // Use the same hit areas and transitions for the game events and for
    // missed presses/releases recovered from the visible window cursor.
    void dialogLeft(Pointer p,bool down) {
        if(!down) {
            if(number.down) {
                number.release(draft,geo.local(p).x,(heldModifiers()&2)!=0);
                return;
            }
            if(inEditor && editor.moving()) {
                editor.release(draft.display,p,(GetAsyncKeyState(VK_MENU)&0x8000)!=0);
                commitLayout();
            }
            return;
        }
        if(inEditor) {
            if(editor.moving()) return;
            bool handled=editor.press(draft.display,p);
            if(!editor.selected) {
                if(handled) finishArrange();
                else editor.selected=true;
            } else {
                if(editor.moving()) note(51,"pause layout drag started");
                commitLayout();
            }
            return;
        }
        number.finish(draft);
        for(int i=Size;i<=OffsetY;i++) {
            auto a=Action(i);
            if(!geo.map(numberBox(a)).hit(p)) continue;
            listening=failed=false;rejected.clear();layoutSavedUntil={};
            number.begin(draft,a,geo.local(p).x);
            note(86,"numeric settings input focused");
            return;
        }
        if(standalone && geo.map(arrangeButton).hit(p)) {
            beginArrange();
            return;
        }
        if(pending.size()<64)
            buttons([&](Button b){
                if(!geo.map(b.box).hit(p)) return;
                pending.push_back(b);
                if(!standalone) note(61,"Lamium settings control pressed");
            });
    }
    void trackDialogPointer(WindowPointer os) {
        dialogCursor=pointer=os.pos;
        if(os.left!=leftWasDown || (!os.left && ((inEditor && editor.moving()) || number.down))) {
            leftWasDown=os.left;
            polledPress=os.left;
            if(os.left) consumedButtons|=2u;
            else consumedButtons&=~2u;
            dialogLeft(os.pos,os.left);
        }
    }
    // Lamium can consume mouse events before this listener. Recover only a
    // new press over the sample selector, leaving other HUD components alone.
    void trackSamplePointer(WindowPointer os) {
        if(!os.left) {leftWasDown=false;polledPress=false;return;}
        if(leftWasDown) return;
        leftWasDown=true;
        if(!editor.selected || editor.moving()) return;
        auto p=editor.parts(draft.display);
        if(!p.prev.hit(os.pos) && !p.next.hit(os.pos) && !p.kind.hit(os.pos)) return;
        polledPress=editor.press(draft.display,os.pos);
    }
    void process() {
        for(auto b:pending) {
            if (b.action==Open && !opened) {
                reader.next={}; reader.last={}; reader.refresh();
                draft={reader.layout,reader.inspectKey};
                binding={reader.toggleKey,reader.toggleModifiers};
                conflicts.refresh(true);
                opened=true; listening=failed=false; rejected.clear();
                layoutSavedUntil={};
                leftWasDown=true; polledPress=false;
                if(standalone) note(40,"pause settings opened");
                else note(23,"Lamium container settings opened");
            } else if (opened) {
                rejected.clear();
                listening=b.action==Bind;
                if (b.action==Unbind) binding={0,0};
                else if (b.action==Cancel) opened=false;
                else if (b.action==Save) {
                    conflicts.refresh(true);
                    if (conflicts.check(binding,draft.key).blocked) { listening=true;continue; }
                    failed=!save();
                    if(failed && !standalone) note(62,"Lamium settings write failed");
                    if (!failed) {
                        if(standalone) {
                            // Keep capture until the click has ended; otherwise
                            // a held button could activate the pause menu.
                            closeOnRelease=true;
                            layoutSavedUntil={};
                            note(41,"pause settings saved");
                            break;
                        } else {
                            opened=false;
                            note(24,"ContainerPeek settings saved from Lamium");
                        }
                    }
                } else {
                    if(b.action==Reset) binding=Shortcut{};
                    draft.change(b.action,b.step);
                }
            }
        }
        pending.clear();
    }
    void mouse(ll::event::MouseInputEvent& e) {
        auto id=e.actionButtonId();
        std::lock_guard hold(mutex);
        if (Clock::now()>=until || invScale<=0) return;
        Pointer p{e.x()*invScale,e.y()*invScale};
        bool move=id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative;
        bool wheel=id==MouseAction::ActionWheel;
        unsigned bit=id>=1 && id<=6 && !wheel ? 1u<<id : 0u;
        bool release=bit && e.buttonData()==MouseAction::DataUp;
        bool consumedUp=release && (consumedButtons&bit);
        if(release) consumedButtons&=~bit;
        if(closeOnRelease) {
            if(id==MouseAction::ActionLeft && release) leftWasDown=polledPress=false;
            e.cancel();
            return;
        }
        if(modal()) {
            // Capture the coordinates before cancelling delivery to the game.
            e.cancel();
            if(id==MouseAction::ActionMoveRelative) {
                p={pointer.x+e.dx()*invScale,pointer.y+e.dy()*invScale};
            }
            if(opened && !move) {
                if(auto os=windowPointer(viewportW,viewportH)) {
                    p=os->pos;
                    if(wheel) dialogCursor=pointer=p;
                }
                if(id==MouseAction::ActionLeft) {
                    if(!release && polledPress) return;
                    leftWasDown=!release;
                    polledPress=false;
                }
            }
            if(!wheel) dialogCursor=pointer=p;
            if(!release) consumedButtons|=bit;
            if(move && number.down && id==MouseAction::ActionMove)
                number.follow(draft,geo.local(p).x,(heldModifiers()&2)!=0);
            if(move || !opened) return;
            if(id==MouseAction::ActionLeft) {
                dialogLeft(p,!release);
                return;
            }
        } else {
            if(consumedUp) { e.cancel();return; }
            if(move) return;
            if(!release) consumedButtons&=~bit;
        }
        if(inEditor) {
            if(!standalone && id==MouseAction::ActionLeft) {
                if(!release && polledPress) {e.cancel();return;}
                leftWasDown=!release;
                polledPress=false;
                if(auto os=windowPointer(viewportW,viewportH)) p=os->pos;
            }
            auto& l=draft.display;
            if(id==MouseAction::ActionLeft && !e.buttonData()) {
                if(editor.moving()) {
                    editor.release(l,p,(GetAsyncKeyState(VK_MENU)&0x8000)!=0);
                    commitLayout();
                }
                return;
            }
            bool handled=false;
            if(id==MouseAction::ActionLeft && e.buttonData()==MouseAction::DataDown) {
                handled=editor.press(l,p);
            }
            if(id==MouseAction::ActionWheel && e.buttonData())
                handled=editor.wheel(l,pointer,e.buttonData()>0?1:-1);
            if(handled || standalone) {
                e.cancel();
                if(!standalone) note(28,"HUD layout preview selected");
                commitLayout();
            }
            return;
        }
        if (!e.buttonData()) return;
        if (!opened) {
            if (id!=MouseAction::ActionLeft || !geo.entry.hit(p)) return;
            consumedButtons|=bit;dialogCursor=p;
            pending.push_back({{},Open,1});
        } else if (id==MouseAction::ActionWheel && pending.size()<64 && !number.down) {
            for (int i=3;i<11;++i) if (row(i).hit(geo.local(pointer))) {
                number.finish(draft);
                Action a=Action(i+1);
                int sign=e.buttonData()>0?1:-1;
                if(Draft::numeric(a)) {
                    listening=false;rejected.clear();layoutSavedUntil={};
                    draft.setValue(a,draft.value(a)+sign*((heldModifiers()&2)?10:1));
                    note(87,"settings value changed by wheel");
                } else pending.push_back({{},a,sign});
            }
        }
        e.cancel();
    }
    void keyboard(ll::event::KeyInputEvent& e) {
        if (!e.isDown() || e.keyCode()==0x7a) return;
        std::lock_guard hold(mutex);
        if (Clock::now()>=until || (e.keyCode()==VK_F6 && !listening)) return;
        if(closeOnRelease) {e.cancel();return;}
        if(inEditor) {
            bool handled=editor.key(draft.display,e.keyCode(),(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0);
            if(handled || standalone) {
                e.cancel();
                if(standalone && !editor.selected) {
                    if(e.keyCode()==0x1b) inEditor=false;
                    else finishArrange();
                } else {
                    if(!standalone) note(28,"HUD layout preview selected");
                    commitLayout();
                }
            }
            return;
        }
        if (!opened) return;
        if(number.active()) {
            e.cancel();
            if(e.keyCode()==13) note(88,"settings value confirmed from keyboard");
            number.key(draft,e.keyCode(),(heldModifiers()&2)!=0);
            return;
        }
        if(listening) {
            e.cancel();
            int vk=e.keyCode();
            if(vk==27) { listening=false;rejected.clear();return; }
            if(modBit(vk))return;
            Shortcut candidate=vk==8?Shortcut{0,0}:Shortcut{vk,heldModifiers()};
            conflicts.refresh(true);
            auto check=conflicts.check(candidate,draft.key);
            if(check.blocked) {
                rejected=candidate.name()+" · "+check.message+"，请换键";
                note(33,"conflicting shortcut rejected");
            } else {
                binding=candidate;
                rejected.clear();
                listening=false;
                note(34,"toggle shortcut captured");
            }
            return;
        }
        if (e.keyCode()==0x1b) pending.push_back({{},Cancel,1});
        e.cancel();
    }
public:
    // Both standalone and Lamium dialogs save through this integration.
    // A successful save must take effect before the next gameplay frame.
    bool refreshSaved(Settings& settings) {
        if(!changedOnDisk.load() || !changedOnDisk.exchange(false))return false;
        settings.next={};
        settings.last={};
        settings.refresh();
        return true;
    }
    void start(std::filesystem::path const& path,Notice log);
    void connect(std::filesystem::path const& bindings);
    void pause(ll::event::AfterUIRenderEvent& ev,std::string_view name);
    bool drawPause(ll::event::UIRenderEvent& ev,std::string_view name,bool dialogOnly=false);
    void beforePause(ll::event::BeforeUIRenderEvent& ev,std::string_view name) {
        if(!pauseScreen(name)) return;
        drewPause=false;
        {
            std::lock_guard hold(mutex);
            if(!modal()) return;
        }
        if(!drawPause(ev,name,true)) return;
        std::lock_guard hold(mutex);
        if(!opened) return;
        drewPause=true;
        ev.cancel();
        note(45,"pause dialog owns input and rendering");
    }
    void leavePause(IClientInstance* client=nullptr) {
        if(standalone && until!=Clock::time_point{}) {
            if(client && !client->getScreenName().starts_with("hud")) return;
            std::lock_guard hold(mutex);
            dismiss();
        }
    }
    void stop();
    template <typename Fill, typename Label, typename ButtonDraw>
    void drawEditor(MinecraftUIRenderContext& ui,Fill rect,Label label,ButtonDraw button) {
        auto& l=draft.display;
        editor.follow(l,pointer,(GetAsyncKeyState(VK_MENU)&0x8000)!=0);
        auto g=editor.panel(l);
        auto p=editor.parts(l);
        bool active=editor.selected;
        bool hover=p.tag.hit(pointer) || editor.bodyHit(p,pointer);
        auto border=[&](Rect b,unsigned c,float a) {
            rect({b.x,b.y,b.w,1},c,a);
            rect({b.x,b.y+b.h-1,b.w,1},c,a);
            rect({b.x,b.y+1,1,b.h-2},c,a);
            rect({b.x+b.w-1,b.y+1,1,b.h-2},c,a);
        };
        auto const& example=editor.current();
        if(editor.sample) note(55,"HUD sample switched");
        if(active || !overlaps(p.box,editor.instructions)) {
            Vanilla skin(ui,active?l.opacity:.45f);
            if(!skin.panel(g)) rect(p.box,0xc6c6c6,.85f);
            bool oven=example.oven;
            if(!skin.slots(g,example.slots,oven)) {
                for(int i=0;i<example.slots;++i) {
                    auto c=slotCell(g,i,oven);
                    rect({c.x,c.y,c.size,c.size},0x373737);
                    rect({c.x+g.k,c.y+g.k,c.size-g.k,c.size-g.k},0xf5f5f5);
                    rect({c.x+g.k,c.y+g.k,c.size-2*g.k,c.size-2*g.k},0x8b8b8b);
                }
            }
            if(oven && !skin.gauges(g,Furnace{10,13}))
                drawGauges(g,Furnace{10,13},[&](float x,float y,float w,float h,unsigned ink){rect({x,y,w,h},ink);});
            if(l.showHeader) {
                float pad=example.slots==1?31:10;
                label({g.x+5*g.k,g.y,g.w-pad*g.k,g.head>0?g.head:g.h},
                      example.title,0x353535u,false,std::min(g.k,(g.w-pad*g.k)/60.f));
            }
        }
        border({g.x-1,g.y-1,g.w+2,g.h+2},standalone?0xffffffu:active?0xffe396u:0x75ecc8u,active||hover?1.f:.65f);
        if(active) {
            rect(p.handle,standalone?0x212121:0x132723);
            rect({p.handle.x+1,p.handle.y+1,8,8},p.handle.hit(pointer)?0xffffff:standalone?0xc6c6c6:0xffdc80);
            button(p.prev,"<");
            button(p.kind,example.title,false,std::min(.92f,p.kind.w/64.f));
            button(p.next,">");
            button(p.reset,"重置");
            button(p.done,"完成",true);
            if (!editor.moving() && editor.h>=180) {
                float side=p.box.y+p.box.h/2<editor.h/2?editor.h-21:4;
                Rect tips{(editor.w-std::min(editor.w-6,230.f))/2,side,std::min(editor.w-6,230.f),16};
                if(!overlaps(tips,p.box) && !overlaps(tips,p.tag) && !overlaps(tips,editor.instructions)) {
                    rect(tips,standalone?0x171717:0x0b181c,.94f);
                    label(tips,standalone?"点 < > 换示例   滚轮缩放   自动保存":
                        "点 < > 或 PgUp / PgDn 换示例   滚轮缩放",0xe8f9f3u,true,.87f);
                }
            }
        }
        if(standalone) {
            rect(p.tag,0x242424);
            std::string state=failed?"保存失败":!editor.moving() && Clock::now()<layoutSavedUntil?"已保存":"容器预览";
            label(p.tag,state+"  "+draft.label(Size),failed?0xffae92u:0xffffffu,true,std::min(.88f,p.tag.w/90.f));
            return;
        }
        rect(p.tag,hover||active?0x12694f:0x0b4e3f);
        border(p.tag,failed?0xff9870:0x92e9c7,1.f);
        std::string name=failed?"保存失败":active?"容器预览  "+draft.label(Size):
            l.enabled?"容器预览  选示例":"容器预览   已关闭";
        label(p.tag,std::move(name),0xffffffu,true,std::min(.95f,p.tag.w/(active?90.f:104.f)));
    }
    void paint(MinecraftUIRenderContext& ui,Geometry const& geometry,Font* font,std::optional<Rect> idle,Frame const& scene,
               bool dialogOnly=false) {
        std::lock_guard hold(mutex);
        if(standalone!=(font==nullptr)) return;
        auto now=Clock::now();
        if (idle) enterEditor(*idle,scene.w,scene.h);
        // A slow settings write must not expire a still foreground pause dialog.
        // Leaving the pause view is handled by leavePause(), independently.
        else if ((!standalone && inEditor) || (now>=until && !(standalone && modal()))) dismiss();
        geo=geometry;
        viewportW=scene.w; viewportH=scene.h;
        invScale=ui.mClient.getGuiData()->mInvGuiScale;
        until=now+std::chrono::milliseconds(220);
        if(!idle) process();
        if(!opened) dialogCursor.reset();
        pointer=dialogCursor.value_or(scene.cursor);
        if(closeOnRelease) {
            if(auto os=windowPointer(scene.w,scene.h)) leftWasDown=os->left;
            else if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000)) leftWasDown=false;
            if(!leftWasDown) {
                // The existing Bedrock pause screen stays on the stack.
                // Drop only our dialog. Do not synthesize Escape, pop a
                // scene or draw another layer under the original menu.
                opened=closeOnRelease=polledPress=false;
                dialogCursor.reset();
                pending.clear();
                note(82,"save and finish returned to pause menu");
            }
        } else if(opened) {
            if(auto os=windowPointer(scene.w,scene.h)) {
                trackDialogPointer(*os);
                // Apply a recovered click this frame, including Save/Cancel.
                if(!pending.empty()) process();
                if(!opened) dialogCursor.reset();
            } else {leftWasDown=true;polledPress=false;}
        }
        // Save and Finish, Back or Escape. Let vanilla draw its pause
        // menu before drawing the entry once in the after-render phase.
        if(dialogOnly && !opened) {
            until=Clock::now()+std::chrono::milliseconds(220);
            note(74,"pause dialog returned to native menu");
            return;
        }
        if(!standalone && inEditor) {
            if(auto os=windowPointer(scene.w,scene.h)) {
                pointer=os->pos;
                trackSamplePointer(*os);
            }
        }
        if(standalone && inEditor) {
            if(editor.w!=scene.w || editor.h!=scene.h) editor.grab=HudLayout::None;
            editor.w=scene.w; editor.h=scene.h;
        }
        if(opened && number.down) {
            number.follow(draft,geo.local(pointer).x,(heldModifiers()&2)!=0);
            if(number.dragging) note(89,"settings value dragged");
        }
        auto k=inEditor?1.f:geo.scale;
        auto rect=[&](Rect r,unsigned color,float alpha=1.f){
            ui.fillRectangle({r.x,r.x+r.w,r.y,r.y+r.h},mce::Color(color),alpha);
            ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
        };
        auto label=[&](Rect r,std::string s,unsigned ink=0xf0f3f6u,bool center=true,float size=1.f) {
            auto align=center?ui::TextAlignment::Center:ui::TextAlignment::Left;
            TextMeasureData style{size*k,0.f,false,false,true,align};
            CaretMeasureData caret{-1,false};
            float y=r.y+(r.h-9*size*k)*.5f;
            RectangleArea area{r.x,r.x+r.w,y,y+14*size*k};
            if(font) ui.drawText(*font,area,std::move(s),mce::Color(ink),size*k,align,style,caret);
            else ui.drawDebugText(area,std::move(s),mce::Color(ink),1.f,align,style,caret);
        };
        Vanilla skin(ui,1.f);
        auto button=[&](Rect r,std::string name,bool accent=false,float size=1.f) {
            bool hover=r.hit(pointer);
            if(standalone) {
                // Thin focus outline and a deeper bottom edge like the newer Bedrock controls.
                float u=opened?k:r.h/23.f;
                bool pressed=hover && (consumedButtons&2u);
                float depth=pressed?0.f:2*u;
                if(hover) rect({r.x-u,r.y-u,r.w+2*u,r.h+2*u},0xffffff);
                rect(r,0x111214);
                rect({r.x+u,r.y+u,r.w-2*u,r.h-2*u},accent?0x1d4d13:0x8c8f93);
                float top=r.y+(pressed?2*u:u);
                rect({r.x+u,top,r.w-2*u,r.y+r.h-top-u-depth},
                     accent?(hover?0x52a535:0x3c8527):(hover?0xe8eaec:0xd0d1d4));
                rect({r.x+u,top,r.w-2*u,u},accent?0x73c65a:0xf9fafa);
                r.y+=pressed?u:-u;
                label(r,std::move(name),accent?0xffffffu:0x1e2024u,true,size);
                return;
            }
            rect(r,hover?0xc7f3d5:accent?0x62c79a:0x596575);
            rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},hover?0x345c50:accent?0x1b493c:0x242d38);
            label(r,std::move(name),hover?0xffffffu:accent?0xaaf4ceu:0xe9eff3u,true,r.h<14*k?.87f:size);
        };
        if(standalone && opened) rect({0,0,scene.w,scene.h},0x0a0b0e,inEditor?.49f:.72f);
        if (inEditor) {
            drawEditor(ui,rect,label,button);
            ui.flushText(0,std::nullopt);
            if(standalone) note(42,"pause layout preview drawn");
            else note(27,"Lamium HUD layout preview drawn");
            return;
        }
        auto r=geo.entry;
        if(standalone) {
            if(!opened) {
                button(r,"容器预览",false,r.h/(23.f*k));
                ui.flushText(0,std::nullopt);
                note(39,"pause settings button drawn");
                return;
            }
        } else {
            rect(r,0xb1efd5);
            rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},r.hit(pointer)?0x197c51:0x0e553a);
            label(r,"容器预览");
            ui.flushText(0,std::nullopt);
            note(22,"Lamium container settings button drawn");
            if(!opened) return;
            rect({0,0,scene.w,scene.h},0x000000,.62f);
        }
        auto map=[&](Rect r){ return geo.map(r); };
        if(standalone) {
            rect(map({0,2,404,226}),0x000000,.40f);
            rect(map({0,0,404,226}),0x111214);
            rect(map({1,1,402,224}),0x2b2c30);
            rect(map({1,1,402,27}),0x8b8d90);
            rect(map({1,1,402,25}),0xe6e8eb);
            rect(map({1,1,402,1}),0xffffff);
            auto icon=map({12,5,17,17});
            skin.glyph("textures/ui/settings_glyph_color_2x",icon.x,icon.y,icon.w,icon.h);
            label(map({12,4,380,20}),"容器预览",0x1e2024u,true,1.15f);
            for(int i=0;i<12;++i) {
                auto rr=i==11?Rect{12,142,185,17}:row(i);
                auto strip=map({rr.x-4,rr.y-1,193,19});
                rect(strip,strip.hit(pointer)?0x494c51:0x36383d);
                if(i>=3 && i<11) rect(map({rr.x+104,rr.y,63,17}),0x242529);
            }
            rect(map({1,188,402,37}),0x383a3f);
            rect(map({1,188,402,1}),0x505359);
            button(map(arrangeButton),"调整布局");
        } else {
            rect(map({0,0,404,226}),0x566372);
            rect(map({1,1,402,224}),0x141a22);
            rect(map({1,1,402,26}),0x212c35);
            label(map({12,4,200,20}),"容器预览",0xaaf4ceu,false,1.15f);
            label(map({289,4,104,20}),"ContainerPeek  1.1.1",0xb9c6cdu);
        }
        if(!standalone) rect(map({201,37,1,121}),0x39434f);
        rect(map({12,187,380,1}),standalone?0x18191b:0x39434f);
        unsigned ink=standalone?0xf3f4f5u:0xd0dce3u;
        static constexpr char const* names[]={"显示预览","图标和名称","按住查看","格子大小","不透明度",
            "水平位置","垂直位置","左右微调","上下微调","水平对齐","垂直对齐"};
        for(int i=0;i<11;++i) {
            auto r=row(i);
            label(map({r.x,r.y,83,17}),names[i],ink,false);
            if(i>=3) {
                auto action=Action(i+1);
                auto value=map(numberBox(action));
                bool numeric=Draft::numeric(action);
                bool focus=numeric && number.field==action;
                bool hover=numeric && value.hit(pointer);
                if(numeric) {
                    if(focus || hover || !standalone)
                        rect(value,standalone?(focus?0x203b21u:0x35373bu):(focus?0x184436u:0x1c2a34u));
                    float span=(draft.value(action)-Draft::lower(action))/float(Draft::upper(action)-Draft::lower(action));
                    if(span>0) rect({value.x+k,value.y+value.h-2*k,(value.w-2*k)*span,k},
                        focus || hover?0xa2e175u:standalone?0x638859u:0x487464u);
                }
                auto caption=draft.label(action);
                if(focus && !number.dragging) caption=number.text+(Draft::percentValue(action) && !number.text.empty()?"%":"");
                label(value,std::move(caption),focus?0xc4f598u:standalone?ink:0xe4f6f0u);
            }
        }
        conflicts.refresh();
        auto status=conflicts.check(binding,draft.key);
        label(map({12,142,60,17}),"开关键",ink,false);
        buttons([&](Button b){
            if(standalone && (b.action==Enabled || b.action==Header)) {
                auto box=map(b.box);
                bool checked=b.action==Enabled?draft.display.enabled:draft.display.showHeader;
                bool hover=box.hit(pointer);
                auto state=checked?(hover?"textures/ui/toggle_on_hover":"textures/ui/toggle_on"):
                                   (hover?"textures/ui/toggle_off_hover":"textures/ui/toggle_off");
                auto t=map({b.box.x+65,b.box.y+1,31,15});
                if(!skin.glyph(state,t.x,t.y,t.w,t.h)) {
                    rect(t,checked?0x3c8527:0x191a1d);
                    rect({t.x+(checked?17:1)*k,t.y+k,13*k,13*k},0xe6e8eb);
                }
                label(map({b.box.x+19,b.box.y,41,17}),draft.label(b.action),checked?0xa2e175u:0xd0d1d4u);
                return;
            }
            if (b.action==Bind) {
                auto r=map(b.box);
                auto text=listening?std::string("请按新键"):binding.name();
                float factor=std::min(1.f,80.f/(6.5f*text.size()));
                if(standalone) { button(r,std::move(text),false,factor);return; }
                bool bad=status.blocked || !rejected.empty();
                rect(r,bad?0xd37060:r.hit(pointer)?0xa6f6cb:0x58997e);
                rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},bad?0x50282c:0x163d34);
                label(r,text,0xfffffeu,true,factor);
                return;
            }
            if (b.action==Unbind) {button(map(b.box),"清除");return;}
            std::string caption=b.action==Reset?"恢复默认":b.action==Cancel?(standalone?"返回":"取消"):
                b.action==Save?(standalone?"保存并完成":"保存"):
                b.action<=Key?draft.label(b.action):b.step<0?"-":"+";
            button(map(b.box),caption,b.action==Save);
        });
        std::string hint;
        if(!rejected.empty()) hint=rejected;
        else if(status.blocked) hint=status.message+" · 请重新绑定或清除";
        else if(listening) hint="按单键或组合键   Ctrl / Shift / Alt   退格清除   Esc 取消录入";
        else if(!binding.key) hint="开关键已清除 · 点击未绑定可录入新键";
        else if(!status.message.empty()) hint=status.message;
        else hint="拖动数字或滚轮调整 · Shift 加速 · 点击数字直接输入";
        if(number.active()) {
            auto a=number.field;
            auto unit=Draft::percentValue(a)?"%":"";
            hint=number.dragging?"左右拖动 · Shift 加速 · 松开确定 · Esc 撤销":
                "范围 "+std::to_string(Draft::lower(a))+unit+" 至 "+std::to_string(Draft::upper(a))+unit+
                " · Enter 确认 · Esc 撤销";
        }
        if(failed) hint="写入失败，请检查配置";
        else if(standalone && closeOnRelease) hint="已保存，松开鼠标返回暂停菜单";
        else if(standalone && !listening && !status.blocked && Clock::now()<layoutSavedUntil)
            hint="布局已自动保存，点击「保存并完成」返回暂停菜单";
        bool warning=!rejected.empty() || status.blocked || failed;
        label(map({12,165,380,18}),hint,standalone?(warning?0xffae92u:0xc6c8ccu):(warning?0xff9d88u:0xa0d7c3u),false,.89f);
        ui.flushText(0,std::nullopt);
        if(standalone) note(43,"pause settings panel drawn");
        else note(26,"Lamium container settings panel drawn");
    }
};
inline std::atomic<Integration*> active=nullptr;

// Lamium builds a native dialog, draws its own settings, then cancels the
// vanilla render event. Observe the game's text batch at the end of that draw.
// Never edit the batch, patch Lamium or touch any of its files.
LL_TYPE_INSTANCE_HOOK(MenuText,ll::memory::HookPriority::Normal,MinecraftUIRenderContext,
    &MinecraftUIRenderContext::$flushText,void,float delta,std::optional<float> obfuscate) {
    statues::beforeCounts(*this);
    auto self=active.load();
    std::optional<Geometry> result;
    std::optional<Rect> idle;
    Font* titleFont=nullptr;
    if (self && frame.context==this && !frame.drawn && frame.h>0) {
        auto const& batch=mTextToDraw.get();
        size_t cap=std::min<size_t>(batch.size(),32);
        for(size_t j=0;j<cap;++j) {
            auto const& item=batch[j];
            RectangleArea const& a=item.mArea;
            auto height=a._y1-a._y0;
            if (a._x1-a._x0<15.f || a._x0>frame.w*.5f || a._y0>frame.h*.5f) continue;
            std::variant<std::string,std::string_view> const& text=item.mText;
            if (text.valueless_by_exception()) continue;
            auto line=std::visit([](auto const& str)->std::string_view{return str;},text);
            if (line=="Lamium") result=place(frame.w,frame.h,a._x0,a._y0,height);
            else idle=editorPanel(line,{a._x0,a._y0,a._x1-a._x0,height},frame.w,frame.h);
            if (result || idle) { titleFont=&item.mFont; frame.drawn=true; break; }
        }
    }
    origin(delta,obfuscate);
    if(titleFont && active.load()==self) {
        try { self->paint(*this,result.value_or(Geometry{}),titleFont,idle,frame); } catch (...) { /* Keep gameplay UI available. */ }
    }
};
inline void Integration::start(std::filesystem::path const& path,Notice log) {
    using namespace ll::event;
    reader.file=path; note=std::move(log);
    auto& bus=EventBus::getInstance();
    view=bus.emplaceListener<BeforeUIRenderEvent>([this](BeforeUIRenderEvent& ev){
        statues::beforeView(ev);
        if(standalone) {
            beforePause(ev,ev.screenView().getScreenName());
            return;
        }
        if(!active.load()) return;
        auto& screen=ev.screenView();
        auto& ctx=ev.uiRenderContext();
        glm::vec2 size=screen.mSize, pointer=screen.mPointerLocationPrevious;
        frame={&ctx,size.x,size.y,{pointer.x,pointer.y},false};
    },EventPriority::High);
    click=bus.emplaceListener<MouseInputEvent>([this](auto& e){mouse(e);},EventPriority::Highest);
    key=bus.emplaceListener<KeyInputEvent>([this](auto& e){keyboard(e);},EventPriority::High);
    if (!view || !click || !key) {stop(); note(25,"settings input unavailable");}
}
inline void Integration::connect(std::filesystem::path const& bindings) {
    if(!view || !click || !key) return;
    active.store(nullptr);
    if(!bindings.empty() && !hooked) {
        hooked=MenuText::hook(true)==0;
        if(!hooked) note(25,"Lamium menu integration unavailable");
    }
    std::lock_guard hold(mutex);
    selectHost(hooked?bindings:std::filesystem::path{});
    if(standalone) note(38,"standalone pause settings ready");
    else {
        active.store(this);
        note(21,"Lamium menu support ready");
    }
}
inline void Integration::pause(ll::event::AfterUIRenderEvent& ev,std::string_view name) {
    if(!standalone || drewPause) return;
    drawPause(ev,name);
}
inline bool Integration::drawPause(ll::event::UIRenderEvent& ev,std::string_view name,bool dialogOnly) {
    auto& screen=ev.screenView();
    auto& ui=ev.uiRenderContext();
    glm::vec2 size=screen.mSize, cursor=screen.mPointerLocationPrevious;
    auto geometry=placePause(size.x,size.y);
    if(!geometry || !showPauseEntry(!standalone,name,ui.mClient.getScreenName(),
            screen.mIsExiting || screen.mIsTerminating)) {
        leavePause();
        return false;
    }
    try { paint(ui,*geometry,nullptr,std::nullopt,{&ui,size.x,size.y,{cursor.x,cursor.y},false},dialogOnly); }
    catch(...) { leavePause(); note(44,"pause settings drawing failed"); return false; }
    return true;
}
inline void Integration::stop() {
    active.store(nullptr);
    for(auto ptr:{&view,&click,&key}) if(*ptr) {
        ll::event::EventBus::getInstance().removeListener(*ptr);
        ptr->reset();
    }
    if(hooked) { MenuText::unhook(true); hooked=false; }
    std::lock_guard hold(mutex);
    dismiss(); standalone=false;
}
} // namespace peek::menu

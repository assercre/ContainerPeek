#pragma once
#include "Settings.h"
#include "PerfSections.h"
#include "StatueIcons.h"
#include "HudLayout.h"
#include "SettingHelp.h"
#include "ColorPicker.h"
#include "ToggleKey.h"
#include "PresetFiles.h"
#include "Vanilla.h"
#include "MenuBatch.h"
#include <Windows.h>
#include "LamiumCancel.h"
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
inline bool foregroundGame(){
#ifdef LL_PLAT_C
    HWND window=GetForegroundWindow();
    DWORD pid=0;
    return window && GetWindowThreadProcessId(window,&pid) && pid==GetCurrentProcessId() && !IsIconic(window);
#else
    return true;
#endif
}
class Integration {
    std::mutex mutex;
    bool outOfFocus=false;
    // Input events and polled pointer recovery may share a frame. Emit at
    // most one UI event, from the render thread with its live client only.
    bool pendingClick=false;
    Clock::time_point lastClick{};
    void requestClick(bool continuous=false){
        if(outOfFocus || pendingClick)return;
        auto now=Clock::now();
        if(continuous && now-lastClick<std::chrono::milliseconds(110))return;
        pendingClick=true;
    }
    void flushClick(MinecraftUIRenderContext& ui,bool interactive){
        if(!pendingClick)return;
        pendingClick=false;
        if(!interactive || outOfFocus)return;
        lastClick=Clock::now();
        ui.mClient.playUI("random.click",.6f,1.f);
    }
    void dragNumber(float x){
        if(!number.down)return;
        auto old=draft.value(number.field);
        number.follow(draft,x,(heldModifiers()&2)!=0);
        if(old!=draft.value(number.field))requestClick(true);
    }
    std::atomic_bool drawingDialog=false;
    struct PaintScope{
        std::atomic_bool* flag;
        PaintScope(std::atomic_bool& f,bool owned):flag(owned?&f:nullptr){if(flag)flag->store(true,std::memory_order_release);}
        ~PaintScope(){if(flag)flag->store(false,std::memory_order_release);}
    };
    // The native window can stop rendering altogether while minimized.
    // Quarantine unfinished gestures, but retain the user's unsaved draft.
    void releaseGestures(){
        cancelPress.stop();
        advanced.pendingSlot=-1;
        still.invalidate();
        pendingClick=false;
        if(number.down)number.finish(draft);
        editor.grab=HudLayout::None;
        dialogCursor.reset();help={};consumedButtons=flightHeld=sideReleases=0;
        closingPress=polledPress=false;leftWasDown=true;
    }
    Geometry geo;
    // One dialog's immutable draw list. Keep no pointers to a UI, font,
    // texture, screen or player. Even on a cache hit the current pass draws
    // every layer and polls input; only layout and text preparation are reused.
    struct DialogPaint {
        struct Fill { Rect box; unsigned color; float alpha; mce::Color ink{color}; };
        struct Text { Rect box; unsigned ink; float size; bool center; std::string value; };
        struct SwitchGroup {
            std::string_view path;
            std::array<Rect,4> boxes{};
            int count=0;
            bool checked=false;
        };
        struct Layer { size_t fills,lines; bool controls; };
        std::vector<Fill> fills;
        std::vector<Text> lines;
        std::vector<Layer> layers;
        std::array<SwitchGroup,4> toggles{};
        size_t count=0;
        void addSwitch(Rect box,std::string_view path,bool checked){
            size_t i=0;
            while(i<count && toggles[i].path!=path)++i;
            if(i==count){
                if(count==toggles.size())return;
                toggles[count++]={path,{},0,checked};
            }
            auto& group=toggles[i];
            if(group.count<int(group.boxes.size()))group.boxes[group.count++]=box;
        }
        Rect gear{};
        bool controls=false,tipVisible=false;
        std::array<float,9> geometry{};
        // During a rebuild intersect the half-planes that determined each
        // hover result. Motion inside the resulting cell preserves all hits,
        // including child controls, without another pass over the widgets.
        float minX=-1.e8f,minY=-1.e8f,maxX=1.e8f,maxY=1.e8f;
        bool retains(Pointer p)const{return p.x>=minX && p.y>=minY && p.x<maxX && p.y<maxY;}
        bool hot(Rect r,Pointer p){
            if(p.y<r.y){maxY=std::min(maxY,r.y);return false;}
            if(p.y>=r.y+r.h){minY=std::max(minY,r.y+r.h);return false;}
            if(p.x<r.x){maxX=std::min(maxX,r.x);return false;}
            if(p.x>=r.x+r.w){minX=std::max(minX,r.x+r.w);return false;}
            minX=std::max(minX,r.x);minY=std::max(minY,r.y);
            maxX=std::min(maxX,r.x+r.w);maxY=std::min(maxY,r.y+r.h);
            return true;
        }
        std::array<int,7> keys{};
        Clock::time_point expires{};
        void invalidate(){expires={};}
        void clear(){
            invalidate();
            fills.clear();lines.clear();layers.clear();count=0;controls=false;
            minX=minY=-1.e8f;maxX=maxY=1.e8f;
        }
    } still;
    // Most menu labels keep their place. Reuse their translations and widths,
    // never the control geometry, input state, or any game rendering objects.
    struct CachedLabel {
        std::string key,value;
        loc::Lang language{};
        float width{};
    };
    std::array<CachedLabel,80> labels{};
    Pointer pointer{};
    Clock::time_point until{};
    float invScale=0;
    bool opened=false,failed=false;
    bool standalone=false;
    bool closeOnRelease=false;
    bool drewPause=false;
    unsigned consumedButtons=0;
    // Side buttons can be delivered by the game, the OS, or both. Keep
    // pending releases separate so dismissing the dialog cannot leak one.
    unsigned flightHeld=0,sideReleases=0;
    std::optional<Pointer> dialogCursor;
    float viewportW=0,viewportH=0;
    bool leftWasDown=true;
    bool polledPress=false;
    // A polled press can close Lamium's dialog before the game dispatches
    // that very same down. Keep capture across the change of input layer.
    bool closingPress=false;
    LamiumCancel cancelPress;
    bool cancelVisible()const{
        return !standalone && opened && !outOfFocus && !closeOnRelease && !inEditor &&
               !overlayOpen() && !advanced.active && !advanced.dialogPending && !objects.active &&
               !listening && !number.down && pending.empty();
    }
    Rect cancelButton()const{
        Rect r{};
        buttons([&](Button b){if(b.action==Cancel)r=geo.map(b.box);});
        return r;
    }
    Clock::time_point layoutSavedUntil{};
    bool inEditor=false;
    HudLayout editor;
    Draft draft;
    ObjectPage objects;
    AdvancedPage advanced;
    NumberInput number;
    HoverHelp help;
    bool choosingLanguage=false,confirmingExit=false;
    int exitIndex=0;
    nlohmann::json savedValues;
    nlohmann::json values() const{
        nlohmann::json j;
        Settings::writeValues(j,draft.display,draft.key,binding.key,binding.mods);
        j["language"]=std::string(loc::codes[size_t(draft.display.language)]);
        return j;
    }
    // Compare exactly the values that Save would write. Ignore transient UI
    // state (page, search, selection) and normalize floats like the writer.
    bool unsaved() const {return values()!=savedValues;}
    void exitChoice(int choice){
        if(!confirmingExit || closeOnRelease)return;
        if(choice==1){
            if(standalone)closeOnRelease=true;
            else {
                opened=confirmingExit=false;
                note(139,"Lamium settings discarded draft");
            }
            return;
        }
        confirmingExit=false;
        if(choice==0)pending.push_back({{},Save,1});
    }
    ColorPicker picker;
    int langIndex=0;
    Shortcut binding;
    LamiumKeys conflicts;
    bool listening=false;
    std::string rejected;
    Settings reader;
    PresetFiles files;
    std::atomic_bool changedOnDisk=false;
    Notice note;
    std::vector<Button> pending;
    ll::event::ListenerPtr view,click,key;
    bool hooked=false;
    void dismiss() {
        cancelPress.stop();
        closingPress=false;
        if(advanced.dialogPending)files.cancel();
        still.invalidate();
        pendingClick=false;
        if(pauseOwner.load()==this)pauseOwner.store(nullptr);
        outOfFocus=false;
        until={}; pending.clear(); objects={}; advanced={}; opened=inEditor=listening=failed=false;
        editor={}; number={}; rejected.clear(); invScale=0;
        dialogCursor.reset(); consumedButtons=0; leftWasDown=true; polledPress=false;
        layoutSavedUntil={}; closeOnRelease=false; help={};picker={};choosingLanguage=confirmingExit=false;
    }
    bool overlayOpen() const {return picker.active || confirmingExit || choosingLanguage;}
    bool watchesHostKeys() const {
        if(!opened || outOfFocus || inEditor || overlayOpen() || objects.active || advanced.dialogPending)return false;
        return !advanced.active || advanced.tab==0 || advanced.tab==AdvancedPage::flightTab ||
               advanced.tab==AdvancedPage::effectsTab;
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
        if(std::filesystem::file_size(path,ec)>16384 || ec) return false;
        std::ifstream in(path);
        auto j=nlohmann::json::parse(in,nullptr,false,true);
        in.close();
        if (!j.is_object()) return false;
        Settings::writeValues(j,draft.display,draft.key,binding.key,binding.mods,layoutOnly);
        // Keep the UI language local. Legacy presets, including exported files,
        // do not change it and the HUD editor still saves only its position.
        if(!layoutOnly)j["language"]=std::string(loc::codes[size_t(draft.display.language)]);
        auto data=j.dump(4)+"\n";
        if (data.size()>16384) return false;
        auto temp=path; temp+=".peek.tmp";
        std::ofstream out(temp,std::ios::trunc|std::ios::binary);
        out<<data; out.close();
        if (!out) return false;
        std::filesystem::rename(temp,path,ec);
        if(!ec){
            if(layoutOnly){
                if(opened)Settings::writeValues(savedValues,draft.display,draft.key,binding.key,binding.mods,true);
            }else{
                reader.layout.language=draft.display.language;
                savedValues=values();
            }
            changedOnDisk.store(true);
        }
        return !ec;
    }
    static std::string pasteSearch(){
#ifdef LL_PLAT_C
        // Read only an explicit Ctrl+V in the search field. Do not retain a
        // clipboard handle or copy any text into logs, exports or settings.
        if(!OpenClipboard(nullptr))return {};
        std::string text;
        if(auto data=GetClipboardData(CF_UNICODETEXT)){
            size_t n=std::min<size_t>(96,GlobalSize(data)/sizeof(wchar_t));
            if(auto s=static_cast<wchar_t const*>(GlobalLock(data))){
                size_t len=0;
                while(len<n && s[len] && s[len]!=L'\r' && s[len]!=L'\n')++len;
                char utf8[384]{};
                int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,int(len),utf8,sizeof(utf8),nullptr,nullptr);
                GlobalUnlock(data);
                if(size>0)text.assign(utf8,size_t(size));
            }
        }
        CloseClipboard();
        return text;
#endif
        return {};
    }
    bool usesFlight()const{
        auto mode=draft.display.cameraMode;
        return mode==1 || (!mode && standalone && !conflicts.connected());
    }
    KeyCheck flightStatus(int k)const{
        if(!k)return {};
        if(flightKeyReserved(k))return {true,"请避开移动键"};
        if(k==binding.key)return {true,"与显示开关键冲突"};
        if(k==draft.display.pinKey)return {true,"与固定预览冲突"};
        if(k==draft.display.villageKey)return {true,"与村民连线键冲突"};
        return conflicts.checkFlight(k,draft.key);
    }
    KeyCheck linkStatus(int k)const{
        if(!k)return {};
        if(k==binding.key)return {true,"与显示开关键冲突"};
        if(k==draft.display.pinKey)return {true,"与固定预览冲突"};
        if(k==draft.display.flightKey)return {true,"与内置开关键冲突"};
        return conflicts.checkFlight(k,draft.key);
    }
    bool flightCapture()const{
        return opened && !closeOnRelease && !inEditor && !overlayOpen() &&
            advanced.active && ((advanced.tab==AdvancedPage::flightTab && advanced.listenFlight) ||
                                (advanced.tab==AdvancedPage::effectsTab && advanced.listenLink));
    }
    static unsigned sideState(){
        return ((GetAsyncKeyState(5)&0x8000)?1u<<5:0u) | ((GetAsyncKeyState(6)&0x8000)?1u<<6:0u);
    }
    void recordFlight(int key){
        still.invalidate();
        bool link=advanced.listenLink;
        if(heldModifiers()){advanced.message=link?"连线开关请使用单键":"内置开关请使用单键";return;}
        conflicts.refresh(true);
        auto check=link?linkStatus(key):flightStatus(key);
        if(check.blocked){advanced.message=check.message+"，请换键";return;}
        if(link)draft.display.villageKey=key;
        else draft.display.flightKey=key;
        advanced.listenLink=advanced.listenFlight=false;
        advanced.message.clear();
    }
    void pollFlight(){
        if(!flightCapture())return;
        auto state=sideState(),fresh=state&~flightHeld;
        flightHeld=state;
        if(!fresh)return;
        sideReleases|=fresh;
        recordFlight((fresh&(1u<<5))?5:6);
    }
    KeyCheck pinStatus(int pin) const {
        if(pin && pin==draft.display.villageKey)return {true,"与村民连线键冲突"};
        if(pin && usesFlight() && pin==draft.display.flightKey)return {true,"与内置开关键冲突"};
        if(pin && pin==binding.key)return {true,"与显示开关键冲突"};
        return conflicts.check({pin,0},draft.key);
    }
    void profileApplied(){
        objects={};rejected.clear();failed=false;
        advanced.message="已载入草稿，返回后保存生效";
    }
    void useSlot(int index,bool save){
        auto& a=advanced;
        a.resetSlots();
        if(!a.slotsReady){a.message="无法读取设置卡";return;}
        if(!save && !files.filled(index)){a.message="此卡尚未保存";return;}
        if(save){
            if(!files.save(index,draft,binding)){a.message="设置卡保存失败";return;}
            a.message="已保存到设置卡";
        }else{
            if(!files.load(index,draft,binding)){a.message="无法读取设置卡";return;}
            profileApplied();
        }
        a.selectedSlot=index;
    }
    // Wait out the system double-click interval before changing the draft.
    // A second press on the same filled card only opens confirmation.
    void settleSlot(Clock::time_point now){
        auto& a=advanced;
        if(a.pendingSlot<0 || now<a.slotDue)return;
        if(a.active && a.tab==AdvancedPage::filesTab && a.overwrite<0 && !a.dialogPending){
            still.invalidate();
            useSlot(a.pendingSlot,false);
        }else a.pendingSlot=-1;
    }
    void startFileDialog(bool started){
        advanced.resetSlots();
        advanced.dialogPending=started;
        if(!started)advanced.message="无法打开系统窗口";
        else releaseGestures();
    }
    void pollFileDialog(){
        if(!advanced.dialogPending)return;
        using Result=PresetFiles::Result;
        auto result=files.poll(draft,binding);
        if(result==Result::None)return;
        advanced.dialogPending=false;
        releaseGestures();
        switch(result){
        case Result::Imported:advanced.selectedSlot=-1;profileApplied();break;
        case Result::Exported:advanced.message="设置已导出";break;
        case Result::Renamed:advanced.message="名称已更新";break;
        case Result::Cancelled:advanced.message="已取消";break;
        default:advanced.message="操作失败，请检查文件或名称";break;
        }
    }
    template<class Fill,class Label,class ButtonDraw,class RawLabel>
    void drawAdvanced(Fill rect,Label label,ButtonDraw button,RawLabel raw){
        using Page=AdvancedPage;
        auto map=[&](Rect r){return geo.map(r);};
        auto& a=advanced;
        auto const& l=draft.display;
        auto ink=standalone?0xf1f3f5u:0xe1edf3u;
        auto soft=standalone?0xc4c9cfu:0xa8bbc9u;
        auto card=[&](Rect r){
            rect(map(r),still.hot(map(r),pointer)?0x4d5c66u:standalone?0x393c41u:0x212c35u);
        };
        auto toggle=[&](Rect r,std::string name,bool on,glyph::Icon symbol){
            card(r);
            optionGlyph(symbol,map({r.x+5,r.y,8,r.h}),on?0xb2e6c6:0xa0adb8,rect);
            label(map({r.x+18,r.y,r.w-56,r.h}),name,ink,false,.94f,13);
            float switchY=r.y+std::floor((r.h-14)*.5f);
            rect(map({r.x+r.w-35,switchY,29,14}),on?(standalone?0x487d31:0x237456):0x16191f);
            rect(map({r.x+r.w-(on?20:34),switchY+1,13,12}),on?0xf0ffe6:0x9299a2);
        };
        rect(map({0,0,404,247}),standalone?0x111214:0x566372);
        rect(map({1,1,402,245}),standalone?0x2b2c30:0x141a22);
        rect(map({1,1,402,26}),standalone?0xe6e8eb:0x212c35);
        label(map({12,4,130,19}),"进阶设置",standalone?0x1e2024u:0xaaf4ceu,false,1.12f);
        label(map({112,4,174,19}),"返回主面板后保存生效",standalone?0x41454bu:soft,true,.92f);
        button(map(Page::toolsButton),"功能扩展",a.tab==Page::toolsTab,.96f);
        auto numeric=[&](Action field,char const* name){
            auto r=Page::number(field,conflicts.connected());
            optionGlyph(Page::numericIcon(field),map({r.x-100,r.y,7,r.h}),0xb1cedd,rect);
            label(map({r.x-89,r.y,67,r.h}),name,ink,false,.93f,11);
            button(map({r.x-19,r.y,18,r.h}),"-");
            button(map({r.x+r.w+1,r.y,18,r.h}),"+");
            bool focus=number.field==field;
            rect(map(r),focus?0x215443:still.hot(map(r),pointer)?0x39474f:0x1b2229);
            float span=(draft.value(field)-Draft::lower(field))/float(Draft::upper(field)-Draft::lower(field));
            if(span>0)rect(map({r.x,r.y+r.h-2,span*r.w,2}),focus?0xa2e175:0x659882);
            auto value=focus && !number.dragging?number.text+(Draft::percentValue(field) && !number.text.empty()?"%":""):draft.label(field);
            label(map(r),value,ink);
        };
        constexpr char const* sections[]={"显示与按键","","预设与文件","灵魂出窍","连线与动画"};
        for(int i:Page::mainTabs)button(map(Page::section(i)),sections[i],i==a.tab ||
            (i==Page::flightTab && a.tab==Page::hudTab) || (i==Page::effectsTab && a.tab==Page::colorTab),.94f);
        std::string hint;
        auto adjustment=[&](int i){
            auto r=Page::tweak(i);
            constexpr char const* keys[]={"血条距离","血条上限","血条大小","提醒阈值"};
            constexpr glyph::Icon icons[]={glyph::Ruler,glyph::People,glyph::OverheadBar,glyph::Warn};
            card(r);
            optionGlyph(icons[i],map({r.x+5,r.y,8,r.h}),0xb2e6c6,rect);
            label(map({r.x+18,r.y,78,r.h}),keys[i],ink,false,.92f);
            button(map({r.x+99,r.y,20,r.h}),"-");
            button(map({r.x+167,r.y,20,r.h}),"+");
            int value=Page::parameter(draft.display.tools,i);
            label(map({r.x+119,r.y,48,r.h}),std::to_string(value)+(i>1?"%":""),0xc3f4b5);
        };
        if(a.tab==Page::barsTab){
            auto const& t=l.tools;
            toggle(Page::barsSwitch,"生物头顶血条",t.on(55),glyph::OverheadBar);
            toggle(Page::avoidSwitch,"血条防重叠",t.barAvoid,glyph::Boxes);
            constexpr char const* modes[]={"头顶优先","仅头顶","两处显示"};
            for(int i=0;i<3;++i)button(map(Page::displayMode(i)),modes[i],t.barMode==i,.93f);
            for(int i=0;i<3;++i)adjustment(i);
            // Show the draft, never query entities while the player is in settings.
            rect(map({205,114,187,83}),standalone?0x353b41:0x202c35);
            label(map({211,117,175,14}),"预览示例",soft,true,.85f);
            bool overhead=t.on(55);
            auto sample=[&](float x,float y,float scale){
                rect(map({x-16*scale,y,32*scale,5*scale}),0x241b20);
                rect(map({x-15*scale,y+scale,30*scale,3*scale}),0x583940);
                rect(map({x-15*scale,y+scale,24*scale,3*scale}),0xbe2835);
                rect(map({x-15*scale,y+scale,24*scale,scale}),0xff7161);
            };
            if(overhead)sample(298,135,t.barScale/100.f*1.35f);
            optionGlyph(glyph::People,map({288,151,20,20}),0xffcf86,rect);
            if((!overhead || t.barMode==2) && l.filters.allows("mob_health")){
                rect(map({242,174,112,18}),0x121a20);
                optionGlyph(glyph::Heart,map({246,174,8,18}),0xff7161,rect);
                sample(279,180,1.2f);
                label(map({302,174,49,18}),"16 / 20",ink,true,.83f);
            }
            hint=!overhead?"开启头顶血条后应用以上设置":t.barMode==0?"头顶不可见时按原设置显示框内血量":
                 t.barMode==1?"开启时仅在头顶显示血条":"框内血量还需开启生物血条";
        }else if(a.tab==Page::toolsTab){
            auto const& t=l.tools;
            button(map(Page::prev),"<");button(map(Page::next),">");
            auto title=a.query.empty()?std::to_string(a.page+1)+"/8  "+Page::groups[a.page]:
                       std::to_string(a.resultPage+1)+"/"+std::to_string(a.pages())+"  "+std::to_string(a.matches)+"  匹配结果";
            button(map(Page::groupButton),a.choosingGroup?"选择分类":title+"  v",a.choosingGroup,.89f);
            auto field=Page::searchBox;
            rect(map(field),a.typing?0x265747:0x161e26);
            rect(map({field.x,field.y+17,field.w,2}),a.typing?0x98e6b2:0x65747c);
            optionGlyph(glyph::Sight,map({field.x+4,field.y,8,field.h}),0xb2e6c6,rect);
            Rect queryBox=map({field.x+15,field.y,field.w-18,field.h});
            if(a.query.empty())label(queryBox,a.typing?"拼音 / Ctrl+V":"搜索扩展  Ctrl+F",soft,false,.88f);
            else{
                auto text=a.query;
                while(loc::width(text)>110 && text.size()>1){
                    size_t n=1;
                    while(n<text.size() && (uint8_t(text[n])&0xc0)==0x80)++n;
                    text.erase(0,n);
                }
                raw(queryBox,text,ink,false,.91f);
            }
            button(map(Page::searchClear),"x");
            if(a.choosingGroup){
                for(int i=0;i<8;++i)button(map(Page::groupItem(i)),Page::groups[i],i==a.page,.95f);
                hint="点击分类直接前往";
            }else if(!a.onGroup(7)){
                a.visible([&](int i,Rect r){toggle(r,Page::functions[i],t.on(Page::toolIds[i]),glyph::tools[i]);});
                if(a.onGroup(0)){
                    adjustment(3);
                    rect(map({12,163,380,41}),standalone?0x353b41:0x202c35);
                    label(map({19,164,189,17}),"预览示例",soft,false,.9f);
                    bool show=l.capacity;
                    bool active=show && t.on(7);
                    label(map({156,164,226,17}),!show?"请开启容量与信号条":!active?"快满提醒未开启":
                          "提醒阈值  "+std::to_string(t.fullPercent)+"%",active?0xffda85:soft,true,.89f);
                    rect(map({20,185,304,11}),0x131c24);
                    rect(map({21,186,302*.85f,9}),!show?0x50606a:active && t.fullPercent<=85?0xffa435:0x67b879);
                    if(active)rect(map({20+302*t.fullPercent/100.f,183,2,15}),0xffdf86);
                    label(map({328,181,54,18}),"85%",ink,true,.9f);
                }
                if(a.onGroup(3))button(map(Page::barsShortcut),"血条详细设置",false,.92f);
                if(!a.query.empty() && !a.matches)label(map({14,122,374,24}),"未找到匹配的扩展",soft);
                hint=(a.typing || !a.query.empty())?"可输入拼音或英文，Ctrl+V 粘贴中文，Esc 清空":
                     a.page==2?"按住详情键再按 R 追踪路线":"点击页名切换分类，滚轮翻页";
            }else{
                static constexpr char const* groups[]={"容器位置","装置位置","植物位置","生物位置"};
                for(int i=0;i<4;++i)button(map(Page::toolCategory(i)),groups[i],a.category==i,.9f);
                static constexpr char const* fields[]={"X","入场缩放","Y","变形","格子大小","过渡保留"};
                for(int i=0;i<6;++i){
                    auto r=Page::adjust(i);
                    auto v=i%2?t.times[i/2]:t.places[a.category][i/2];
                    card(r);
                    optionGlyph(glyph::tuning[i],map({r.x+4,r.y,7,r.h}),0xb1cedd,rect);
                    label(map({r.x+14,r.y,69,r.h}),fields[i],ink,false,.9f);
                    button(map({r.x+83,r.y,18,20}),"-");button(map({r.x+165,r.y,22,20}),"+");
                    label(map({r.x+101,r.y,64,20}),std::to_string(v)+(i%2?" ms":"%"),0xc3f4b5);
                }
                hint="滚轮调数值，点击左右两侧减加";
            }
        }else if(a.tab==0){
            constexpr char const* modes[]={"原版格子","隐藏空格","物品统计"};
            for(int i=0;i<3;++i)button(map(Page::mode(i)),modes[i],l.viewMode==i,.95f);
            toggle(Page::toggle(0),"容量与信号条",l.capacity,glyph::Chart);
            toggle(Page::toggle(1),"装置详情",l.machineDetails,glyph::Wrench);
            toggle(Page::toggle(2),"性能监视",l.diagnostics,glyph::Pulse);
            button(map(Page::barsEntry),"血条详细设置",false,.95f);
            optionGlyph(glyph::Pin,map({15,145,7,20}),0xb1cedd,rect);
            label(map({26,145,73,20}),"固定预览",ink,false,.95f,12);
            button(map(Page::pin),a.listenPin?"请按单键":Shortcut{l.pinKey,0}.name(),a.listenPin,.93f);
            button(map(Page::unbind),"x");
            label(map({212,145,178,20}),"再按一次取消固定",soft,false,.91f);
            auto check=pinStatus(l.pinKey);
            std::string info=a.listenPin?"退格清除 · Esc 取消录入":check.message.empty()?"点击键名改绑，点击 x 清除":check.message;
            if(!a.message.empty())info=a.message;
            label(map({14,182,375,18}),info,a.listenPin || check.blocked?0xffcf86u:soft,false,.9f);
            hint=l.viewMode==0?"保留原始格子顺序":l.viewMode==1?"收起空格，仅显示有物品的格子":"按物品汇总数量";
        } else if(a.tab==1){
            toggle(Page::row(0),"镜头独立布局",l.cameraSeparate,glyph::Layout);
            toggle(Page::row(5),"镜头提示",l.cameraLabel,glyph::Camera);
            toggle(Page::row(6),"方块描边",l.outlineEnabled,glyph::Box);
            toggle(Page::row(7),"仅已开启的预览对象",l.outlineOnlyKnown,glyph::Eye);
            constexpr char const* names[]={"水平位置","垂直位置","格子大小","距离（格）","线宽","不透明度"};
            int i=0;
            for(auto field:Page::fields)numeric(field,names[i++]);
            label(map({209,157,170,20}),"描边颜色",ink,false,.94f);
            for(int j=0;j<int(std::size(Page::paints));++j){
                auto r=Page::paint(j);
                bool chosen=l.outlineColor==Page::paints[j];
                rect(map(r),chosen?0xb6ff8du:still.hot(map(r),pointer)?0xffffffu:0x16191fu);
                rect(map({r.x+2,r.y+2,r.w-4,r.h-4}),Page::paints[j]);
                if(chosen)rect(map({r.x,r.y+r.h+1,r.w,2}),0xa2e175);
            }
            hint=number.active()?"拖动或滚轮调整 · 回车确认 · Esc 撤销":l.cameraSeparate?
                "自由摄像机独立位置与缩放 · 距离 1–64 格":"位置与缩放跟随主布局 · 距离 1–64 格";
        }else if(a.tab==Page::colorTab){
            constexpr char const* names[]={"村民框","村长框","床头框","村长床头框","工作方块框","嘎枝框","树心框与连线"};
            static_assert(std::size(names)==Preferences::linkCount);
            for(int row=0;row<Preferences::linkCount;++row){
                auto bounds=Page::colorRow(row);
                card(bounds);
                static_assert(std::size(glyph::links)==Preferences::linkCount);
                optionGlyph(glyph::links[row],map({16,bounds.y,7,bounds.h}),0xb1cedd,rect);
                label(map({27,bounds.y,92,bounds.h}),names[row],ink,false,.91f,12);
                rect(map({120,bounds.y+3,15,13}),l.linkColor(row));
                for(int j=0;j<int(std::size(Page::links));++j){
                    auto r=Page::swatch(row,j);
                    bool selected=l.linkColor(row)==Page::links[j];
                    rect(map(r),selected?0xf7fff7u:still.hot(map(r),pointer)?0xbad0e4u:0x15191fu);
                    rect(map({r.x+2,r.y+2,r.w-4,r.h-4}),Page::links[j]);
                    if(selected)rect(map({r.x+4,r.y+r.h,r.w-8,2}),0xa2e175);
                }
            }
            button(map(Page::resetColors),"恢复默认");
            hint="连线跟随床头、工作方块或树心";
        }else if(a.tab==Page::effectsTab){
            toggle(Page::tracking,"村民连线",l.villageLine,glyph::Link);
            label(map({210,61,78,20}),"连线粗细",ink,false,.94f);
            for(int j=0;j<linkWidthCount;++j)button(map(Page::stroke(j)),std::to_string(j+1),j+firstLinkWidth==storedLinkWidth(l.villageWidth));
            button(map(Page::colorPage),"颜色设置");
            for(int j=0;j<Preferences::linkCount;++j)rect(map({210.f+j*27,90,24,18}),l.linkColor(j));
            toggle(Page::heartLink,"嘎枝与嘎枝之心连线",l.creakingLine,glyph::Link);
            rect(map({210,117,187,20}),0x1a2028);
            // Keep the sample visible even when the whole dialog is downscaled.
            auto stroke=linkWeight(l.villageWidth).line;
            auto sampleLine=[&](float x,float length,unsigned tint){
                auto line=map({x,127.f-stroke*.5f,length,stroke});
                if(line.h<1.f){line.y=std::floor(line.y+line.h*.5f);line.h=1.f;}
                rect(line,tint);
            };
            if(l.villageLine)
                for(int j=0;j<5;++j)sampleLine(210.f+j*27,24,l.linkColor(j));
            if(l.creakingLine){
                sampleLine(351,35,l.heartColor);
                rect(map({347,122,10,10}),l.creakingColor);
                rect(map({380,122,10,10}),l.heartColor);
            }
            toggle(Page::animations,"启用动画",l.transition!=0,glyph::Play);
            if(l.transition){
                for(int i=1;i<=2;++i)button(map(Page::transition(i)),i==1?"快速":"柔和",l.transition==i,.96f);
            }else label(map({210,148,180,22}),"直接显示，不播放动画",soft,false,.92f);
            optionGlyph(glyph::Key,map({15,185,7,20}),0xb1cedd,rect);
            label(map({26,185,106,20}),"连线开关键",ink,false,.95f,12);
            button(map(Page::linkKey),a.listenLink?"按键或侧键":Shortcut{l.villageKey,0}.name(),a.listenLink,.93f);
            button(map(Page::linkClear),"清除");
            auto check=linkStatus(l.villageKey);
            hint=!a.message.empty()?a.message:a.listenLink?"按键盘或鼠标侧键 · 退格清除 · Esc 取消":
                check.blocked?check.message:"只开关连线，不影响固定和坐标";
        }else if(a.tab==Page::flightTab){
            constexpr char const* names[]={"自动（优先 Lamium）","内置摄像机","仅 Lamium"};
            bool builtIn=usesFlight();
            bool linked=conflicts.connected();
            auto state=builtIn?"将使用内置摄像机":linked?"将使用 Lamium 的自由摄像机":"未启用 Lamium，摄像机暂不可用";
            label(map({12,54,380,15}),state,standalone && !builtIn?0xffcf86u:soft,false,.86f);
            for(int i=0;i<3;++i)button(map(Page::source(i)),names[i],l.cameraMode==i,.94f);
            optionGlyph(glyph::Key,map({15,105,7,20}),0xb1cedd,rect);
            label(map({26,105,74,20}),"内置开关键",ink,false,.94f,12);
            button(map(Page::flightBind),a.listenFlight?"按键或侧键":Shortcut{l.flightKey,0}.name(),a.listenFlight,.93f);
            button(map(Page::flightClear),"x");
            if(linked){
                label(map({209,105,79,20}),"Lamium 开关键",ink,false,.93f);
                auto field=map(Page::lamiumKey);
                rect(field,builtIn?0x19252e:0x195346);
                label(field,conflicts.cameraName(),builtIn?soft:0xb7ffdb,true,.94f);
            }
            if(!linked)numeric(FlightSpeed,"飞行速度");
            auto check=builtIn?flightStatus(l.flightKey):KeyCheck{};
            std::string info=a.listenFlight?"按键盘或鼠标侧键 · 退格清除 · Esc 取消":
                check.blocked || !check.message.empty()?check.message:
                !l.flightKey?"还没给内置摄像机设按键":"支持键盘和鼠标侧键 · 点击 x 清除";
            if(!builtIn && !a.listenFlight)info=linked?"在 Lamium 中改键，这里会自动更新":"未启用 Lamium，摄像机暂不可用";
            if(!a.message.empty())info=a.message;
            label(map({14,130,378,16}),info,a.listenFlight || check.blocked || !a.message.empty()?0xffcf86u:soft,false,.9f);
            rect(map({12,151,380,51}),standalone?0x383b40:0x212c35);
            float guideWidth=linked?178.f:364.f;
            label(map({20,152,guideWidth,16}),"内置操作 · WASD 移动，鼠标转向",0xb7edc2,false,.92f);
            label(map({20,168,guideWidth,16}),"空格上升 · Shift 下降 · Ctrl 加速",ink,false,.92f);
            label(map({20,184,guideWidth,16}),"速度范围 1–40 格每秒",soft,false,.89f);
            if(linked)numeric(FlightSpeed,"内置速度");
            hint=number.active()?"拖动或滚轮调整 · 回车确认 · Esc 撤销":
                builtIn?"再按一次开关键回到人物视角":"Lamium 的按键和速度在它自己的设置里改";
        }else{
            bool busy=a.dialogPending;
            if(a.overwrite>=0){
                // Owning this paint pass keeps cached labels and hot areas
                // behind the modal from showing through its background.
                int index=a.overwrite;
                rect(map({85,76,236,123}),0x101418);
                rect(map({83,74,236,123}),standalone?0x93979a:0x526775);
                rect(map({84,75,234,121}),standalone?0x2b2c30:0x17212b);
                rect(map({84,75,234,27}),standalone?0x3a3d42:0x25333f);
                label(map({91,78,220,21}),a.deleting?"是否删除这张设置卡？":"是否覆盖这张设置卡？",0xffdb92,true,1.04f);
                auto nameBox=map({102,106,200,20});
                auto name=files.name(index);
                if(name.empty())label(nameBox,Page::slotNames[index],ink,true,1.f);
                else raw(nameBox,std::to_string(index+1)+"  "+name,ink,true,1.f);
                label(map({93,129,216,17}),a.deleting?"仅删除这张卡，当前设置保持不变":"将用当前设置替换原有内容",soft,true,.92f);
                button(map(Page::cancelReplace),"取消",false);
                button(map(Page::confirmReplace),a.deleting?"确认删除":"确认覆盖",!a.deleting);
                return;
            }
            label(map({14,58,375,21}),busy?"请在系统窗口中完成操作":
                  "单击空卡保存，单击已存卡载入，双击确认覆盖",soft,false,.94f);
            for(int i=0;i<4;++i){
                auto r=Page::slot(i),edit=Page::pencil(i);
                bool filled=a.slotsReady && files.filled(i);
                bool selected=(a.pendingSlot>=0?a.pendingSlot:a.selectedSlot)==i;
                bool editable=filled && !busy;
                bool hot=editable && still.hot(map(edit),pointer);
                if(busy)rect(map(r),standalone?0x383b40:0x212c35);
                else card(r);
                if(selected)rect(map({r.x,r.y,2,r.h}),0xa2e175);
                optionGlyph(filled?glyph::Disk:glyph::Plus,map({r.x+7,r.y,9,r.h}),filled?0xc0f5ab:0xa0adb8,rect);
                auto text=map({r.x+22,r.y+3,101,16});
                auto name=filled?files.name(i):std::string{};
                if(name.empty())label(text,Page::slotNames[i],ink,false,.99f);
                else{
                    // Custom names are user text. Never translate or interpret
                    // them as hover-help keys. Truncate at a UTF-8 boundary.
                    if(loc::width(name)>99){
                        while(!name.empty() && loc::width(name)>79){
                            size_t n=name.size()-1;
                            while(n && (uint8_t(name[n])&0xc0)==0x80)--n;
                            name.resize(n);
                        }
                        name+="...";
                    }
                    raw(text,name,ink,false,.99f);
                }
                std::string state=!a.slotsReady?"无法读取设置卡":!filled?"未保存":"已保存";
                if(filled)state+=" · "+std::to_string(files.enabledCount(i))+"/53";
                label(map({r.x+22,r.y+21,101,15}),state,filled?0xbde6ac:soft,false,.89f);
                if(filled){
                    auto trash=Page::trash(i);
                    rect(map(trash),editable && still.hot(map(trash),pointer)?0x784241:standalone?0x2a2d31:0x15212d);
                    optionGlyph(glyph::Trash,map({trash.x+8,trash.y,9,trash.h}),editable?0xffafa6:0x72818e,rect);
                    rect(map(edit),hot?0x446e62:standalone?0x2a2d31:0x15212d);
                    optionGlyph(glyph::Pencil,map({edit.x+8,edit.y,10,edit.h}),editable?0xe1f3fb:0x72818e,rect);
                }
            }
            button(map(Page::exportFile),"导出");
            button(map(Page::importFile),"导入");
            hint=busy?"请在系统窗口中完成操作":
                !a.message.empty()?a.message:l.tools.on(44)?"按 1–4 载入，点铅笔改名":"点已保存的卡片载入，点铅笔改名";
        }
        if(a.tab==Page::flightTab || a.tab==Page::hudTab){
            button(map(Page::cameraHUD),"镜头显示",a.tab==Page::hudTab);
            label(map({110,217,191,20}),hint,soft,false,.86f);
        }else if(a.tab==Page::colorTab)label(map({109,217,191,20}),hint,soft,true,.86f);
        else label(map({14,217,285,20}),hint,soft,false,.9f);
        button(map(Page::back),(a.tab==Page::hudTab || a.tab==Page::colorTab || a.tab==Page::barsTab)?"返回上一级":"返回设置",true);
    }
    void advancedClick(Pointer p){
        using Page=AdvancedPage;
        auto press=[&](Rect r){
            if(!r.hit(p))return false;
            requestClick();
            return true;
        };
        auto& a=advanced;
        auto& l=draft.display;
        if(a.dialogPending)return;
        if(a.tab==Page::filesTab && a.overwrite>=0){
            if(press(Page::confirmReplace)){
                if(!a.deleting)useSlot(a.overwrite,true);
                else{
                    int i=a.overwrite;
                    a.resetSlots();
                    if(files.eraseSlot(i)){
                        if(a.selectedSlot==i)a.selectedSlot=-1;
                        a.message="设置卡已删除";
                    }else a.message="删除失败，请重新打开设置卡";
                }
            }
            else if(press(Page::cancelReplace))a.resetSlots();
            return;
        }
        if(a.tab==Page::filesTab && a.pendingSlot>=0){
            int first=a.pendingSlot;
            if(Page::slot(first).hit(p) && !Page::pencil(first).hit(p) && !Page::trash(first).hit(p) && Clock::now()<a.slotDue){
                requestClick();a.resetSlots();a.overwrite=first;
                return;
            }
            // An explicit navigation or export immediately after a single
            // click uses the loaded slot. A different card starts afresh.
            bool card=false;
            for(int i=0;i<4;++i)card|=Page::slot(i).hit(p);
            if(card && Clock::now()<a.slotDue)a.pendingSlot=-1;
            else settleSlot(a.slotDue);
        }
        a.listenLink=a.listenPin=a.listenFlight=false;a.message.clear();
        if(press(Page::back)){a.backOne();return;}
        if(a.tab==Page::flightTab && press(Page::cameraHUD)){a.tab=Page::hudTab;return;}
        if(press(Page::toolsButton)){a.resetSlots();a.endSearch();a.tab=Page::toolsTab;return;}
        if((a.tab==0 && press(Page::barsEntry)) || (a.onGroup(3) && press(Page::barsShortcut))){
            a.barsParent=a.tab;a.typing=false;a.tab=Page::barsTab;return;
        }
        if(int i=a.tweakAt(p);i>=0){
            auto r=Page::tweak(i);
            if(p.x>=r.x+167 || (p.x>=r.x+99 && p.x<r.x+119)){
                requestClick(true);
                a.nudge(l.tools,i,(p.x>=r.x+167?1:-1)*((heldModifiers()&2)?5:1));
            }
            return;
        }
        for(int i:Page::mainTabs)if(press(Page::section(i))){
            a.resetSlots();a.endSearch();a.tab=i;
            if(i==Page::filesTab){
                a.selectedSlot=-1;
                a.slotsReady=files.open(reader.file);
                if(!a.slotsReady)a.message="无法读取设置卡";
            }
            return;
        }
        switch(a.tab){
        case Page::barsTab:
            if(press(Page::barsSwitch))l.tools.flip(55);
            if(press(Page::avoidSwitch))l.tools.barAvoid=!l.tools.barAvoid;
            for(int i=0;i<3;++i)if(press(Page::displayMode(i)))l.tools.barMode=i;
            break;
        case Page::toolsTab:{
            a.typing=false;
            if(press(Page::groupButton)){a.choosingGroup=!a.choosingGroup;return;}
            if(press(Page::searchBox)){a.typing=true;a.choosingGroup=false;return;}
            if(press(Page::searchClear)){a.endSearch();return;}
            if(press(Page::prev)){a.choosingGroup=false;a.turn(-1);return;}
            if(press(Page::next)){a.choosingGroup=false;a.turn(1);return;}
            if(a.choosingGroup){
                for(int i=0;i<8;++i)if(press(Page::groupItem(i))){a.endSearch();a.page=i;return;}
            }else if(!a.onGroup(7)){
                a.visible([&](int i,Rect r){if(press(r))l.tools.flip(Page::toolIds[i]);});
            }else{
                for(int i=0;i<4;++i)if(press(Page::toolCategory(i)))a.category=i;
                for(int i=0;i<6;++i){
                    auto r=Page::adjust(i);
                    if(press(r))a.tune(l.tools,i,p.x<r.x+130?-1:1);
                }
            }
            break;
        }
        case 0:
            for(int i=0;i<3;++i)if(press(Page::mode(i)))l.viewMode=i;
            if(press(Page::toggle(0)))l.capacity=!l.capacity;
            if(press(Page::toggle(1)))l.machineDetails=!l.machineDetails;
            if(press(Page::toggle(2)))l.diagnostics=!l.diagnostics;
            if(press(Page::pin))a.listenPin=true;
            if(press(Page::unbind))l.pinKey=0;
            break;
        case Page::colorTab:
            if(press(Page::resetColors)){
                Preferences defaults;
                for(int row=0;row<Preferences::linkCount;++row)l.linkColor(row)=defaults.linkColor(row);
            }
            for(int row=0;row<Preferences::linkCount;++row)for(int i=0;i<int(std::size(Page::links));++i)
                if(press(Page::swatch(row,i)))l.linkColor(row)=Page::links[i];
            break;
        case Page::effectsTab:
            if(press(Page::linkKey)){a.listenLink=true;flightHeld=sideState();}
            if(press(Page::linkClear))l.villageKey=0;
            if(press(Page::tracking))l.villageLine=!l.villageLine;
            if(press(Page::heartLink))l.creakingLine=!l.creakingLine;
            for(int i=0;i<linkWidthCount;++i)if(press(Page::stroke(i)))l.villageWidth=i+firstLinkWidth;
            if(press(Page::colorPage)){a.tab=Page::colorTab;return;}
            if(press(Page::animations))l.toggleAnimation();
            if(l.transition)for(int i=1;i<=2;++i)if(press(Page::transition(i)))l.transition=l.lastTransition=i;
            break;
        case Page::flightTab:
        case 1:{
            auto field=Page::numericAt(p,a.tab,conflicts.connected());
            if(field!=Nothing){
                auto r=Page::number(field,conflicts.connected());
                requestClick();
                if(r.hit(p))number.begin(draft,field,p.x);
                else draft.change(field,p.x<r.x?-1:1);
                return;
            }
            if(a.tab==Page::flightTab){
                for(int i=0;i<3;++i)if(press(Page::source(i)))l.cameraMode=i;
                if(press(Page::flightBind)){a.listenFlight=true;flightHeld=sideState();}
                if(press(Page::flightClear))l.flightKey=0;
                return;
            }
            if(press(Page::row(0)))l.cameraSeparate=!l.cameraSeparate;
            if(press(Page::row(5)))l.cameraLabel=!l.cameraLabel;
            if(press(Page::row(6)))l.outlineEnabled=!l.outlineEnabled;
            if(press(Page::row(7)))l.outlineOnlyKnown=!l.outlineOnlyKnown;
            for(int i=0;i<int(std::size(Page::paints));++i)if(press(Page::paint(i)))l.outlineColor=Page::paints[i];
            break;
        }
        case Page::filesTab:
            for(int i=0;i<4;++i){
                if(!Page::slot(i).hit(p))continue;
                requestClick();
                if(!a.slotsReady){a.message="无法读取设置卡";return;}
                bool filled=files.filled(i);
                if(filled && Page::trash(i).hit(p)){
                    a.resetSlots();a.overwrite=i;a.deleting=true;return;
                }
                if(filled && Page::pencil(i).hit(p)){
                    startFileDialog(files.beginRename(i,l.language));
                    return;
                }
                if(!filled)useSlot(i,true);
                else{
                    a.pendingSlot=i;
                    a.slotDue=Clock::now()+std::chrono::milliseconds(GetDoubleClickTime());
                }
                return;
            }
            if(press(Page::exportFile))startFileDialog(files.beginExport(draft,binding));
            else if(press(Page::importFile))startFileDialog(files.beginImport());
            break;
        }
    }
    void enterEditor(Rect panel,float width,float height) {
        if (!inEditor || Clock::now()>=until || width!=editor.w || height!=editor.h) {
            number={};
            editor={};
            dialogCursor.reset(); consumedButtons=0;
            listening=opened=failed=false; objects={}; advanced={};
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
        still.invalidate();
        if(!down && overlayOpen())return;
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
        help={};
        if(picker.active){if(picker.click(geo.local(p),draft.display))requestClick();return;}
        if(confirmingExit){
            for(int i=0;i<3;++i)if(geo.map(exitRow(i)).hit(p)){requestClick();exitChoice(i);break;}
            return;
        }
        if(choosingLanguage){
            for(size_t i=0;i<loc::native.size();++i)
                if(geo.map(langRow(i)).hit(p)){requestClick();draft.display.language=loc::Lang(i);}
            choosingLanguage=false;
            return;
        }
        if(inEditor) {
            if(editor.moving()) return;
            bool handled=editor.press(draft.display,p);
            if(handled)requestClick();
            if(!editor.selected) {
                if(handled) finishArrange();
                else editor.selected=true;
            } else {
                if(editor.moving()) note(51,"pause layout drag started");
                commitLayout();
            }
            return;
        }
        if(advanced.active){
            number.finish(draft);advancedClick(geo.local(p));return;
        }
        if(objects.active){
            number.finish(draft);
            auto point=geo.local(p);
            if(!objects.search.hit(point))objects.searching=false;
            if(objects.range.hit(point)){requestClick();number.begin(draft,Distance,point.x);}
            else if(objects.minus.hit(point) || objects.plus.hit(point)){requestClick();draft.change(Distance,objects.plus.hit(point)?1:-1);}
            else {
                objects.each([&](size_t i,Rect r){
                    if(objects.paintBox(r).hit(point))picker.start(draft.display,i);
                });
                if(picker.active || objects.click(point,draft.display))requestClick();
            }
            return;
        }
        number.finish(draft);
        if(geo.map(ColorPicker::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();picker.start(draft.display);return;
        }
        if(geo.map(langButton).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();choosingLanguage=true;
            langIndex=int(draft.display.language);
            return;
        }
        if(geo.map(AdvancedPage::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();advanced.active=true;return;
        }
        if(geo.map(ObjectPage::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();objects.open(draft.display);return;
        }
        for(int i=Size;i<=OffsetY;i++) {
            auto a=Action(i);
            if(!geo.map(numberBox(a)).hit(p)) continue;
            requestClick();
            listening=failed=false;rejected.clear();layoutSavedUntil={};
            number.begin(draft,a,geo.local(p).x);
            note(86,"numeric settings input focused");
            return;
        }
        if(standalone && geo.map(arrangeButton).hit(p)) {
            requestClick();
            beginArrange();
            return;
        }
        if(pending.size()<64)
            buttons([&](Button b){
                if(!geo.map(b.box).hit(p)) return;
                requestClick();
                pending.push_back(b);
                if(!standalone) note(61,"Lamium settings control pressed");
            });
    }
    void trackDialogPointer(WindowPointer os) {
        dialogCursor=pointer=os.pos;
        if(cancelVisible() && !leftWasDown && cancelPress.take(cancelButton(),viewportW,viewportH)){
            auto r=cancelButton();
            leftWasDown=polledPress=os.left;
            if(os.left)consumedButtons|=2u;
            dialogLeft({r.x+r.w*.5f,r.y+r.h*.5f},true);
            return;
        }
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
        if(polledPress)requestClick();
    }
    void process() {
        if(!pending.empty())still.invalidate();
        for(auto b:pending) {
            if (b.action==Open && !opened) {
                requestClick();
                reader.next={}; reader.last={}; reader.refresh();
                draft={reader.layout,reader.inspectKey};
                binding={reader.toggleKey,reader.toggleModifiers};
                conflicts.refresh(true);
                help={};picker={};choosingLanguage=confirmingExit=false;
                savedValues=values();
                objects={}; advanced={}; opened=true; listening=failed=false; rejected.clear();
                layoutSavedUntil={};
                leftWasDown=true; polledPress=false;
                if(standalone) note(40,"pause settings opened");
                else note(23,"Lamium container settings opened");
            } else if (opened) {
                rejected.clear();
                listening=b.action==Bind;
                if (b.action==Unbind) binding={0,0};
                else if (b.action==Cancel){
                    if(!unsaved()){
                        opened=false;
                        if(!standalone)note(136,"Lamium settings closed by Cancel");
                    }
                    else {confirmingExit=true;exitIndex=0;help={};}
                    break;
                }
                else if (b.action==Save) {
                    conflicts.refresh(true);
                    if (conflicts.check(binding,draft.key).blocked) { listening=true;continue; }
                    if(draft.display.pinKey && draft.display.pinKey==binding.key){
                        advanced={};advanced.active=true;advanced.message="固定键与开关键冲突，请更改或清除";
                        continue;
                    }
                    int link=draft.display.villageKey;
                    if(link && (link==binding.key || link==draft.key || link==draft.display.pinKey ||
                                link==draft.display.flightKey || !validFlightKey(link))){
                        advanced={};advanced.active=true;advanced.tab=AdvancedPage::effectsTab;
                        advanced.message=linkStatus(link).message;
                        continue;
                    }
                    if(usesFlight()){
                        auto fk=draft.display.flightKey;
                        if(fk && (fk==binding.key || fk==draft.display.pinKey || fk==draft.key || !validFlightKey(fk))){
                            advanced={};advanced.active=true;advanced.tab=AdvancedPage::flightTab;
                            advanced.message=flightStatus(fk).message;
                            continue;
                        }
                    }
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
    // Let the native pause screen see real idle pointer motion. Consuming
    // every move can leave its inactivity timer running after focus returns.
    // No synthetic events. Never forward a button, drag or captured input.
    bool idlePauseMove() const {
        if(!standalone || !opened || inEditor || outOfFocus || closeOnRelease ||
           pauseOwner.load()!=this || !pending.empty() || overlayOpen() ||
           leftWasDown || polledPress || consumedButtons || flightHeld || sideReleases ||
           number.active() || number.down || editor.moving() || objects.searching || advanced.typing ||
           listening || advanced.capturing() || heldModifiers())return false;
        return !((GetAsyncKeyState(VK_LBUTTON)|GetAsyncKeyState(VK_RBUTTON)|
                  GetAsyncKeyState(VK_MBUTTON))&0x8000) && !sideState() && foregroundGame();
    }
    void mouse(ll::event::MouseInputEvent& e) {
        auto id=e.actionButtonId();
        // During a UI submission use the OS position polled at the next
        // frame. Never stall a high-rate mouse behind GPU or font work.
        if((id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative) &&
           drawingDialog.load(std::memory_order_acquire)){e.cancel();return;}
        std::lock_guard hold(mutex);
        if(!standalone && opened && id==MouseAction::ActionLeft && !foregroundGame()){
            releaseGestures();pending.clear();outOfFocus=true;e.cancel();return;
        }
        if(outOfFocus && modal()){e.cancel();return;}
        if(advanced.dialogPending){e.cancel();return;}
        if(id!=MouseAction::ActionMove && id!=MouseAction::ActionMoveRelative)still.invalidate();
        static_assert(flightMouseVk(MouseAction::ActionX1)==5 && flightMouseVk(MouseAction::ActionX2)==6 &&
                      !flightMouseVk(MouseAction::ActionWheel));
        if(int vk=flightMouseVk(id)){
            unsigned bit=1u<<vk;
            bool release=e.buttonData()==MouseAction::DataUp;
            if(release){
                flightHeld&=~bit;
                if(sideReleases&bit){sideReleases&=~bit;e.cancel();return;}
            }else sideReleases&=~bit;
            if(Clock::now()>=until || !modal())return;
            e.cancel();
            if(!release){
                sideReleases|=bit;
                if(e.buttonData()==MouseAction::DataDown && flightCapture() && !(flightHeld&bit)){
                    flightHeld|=bit;
                    recordFlight(vk);
                }
            }
            return;
        }
        auto now=Clock::now();
        bool lateCancel=now>=until && cancelVisible() && now<until+std::chrono::milliseconds(500) &&
                        id==MouseAction::ActionLeft && e.buttonData()==MouseAction::DataDown;
        bool lateRelease=now>=until && !standalone && (opened || closingPress) && (consumedButtons&2u) &&
                         id==MouseAction::ActionLeft && e.buttonData()==MouseAction::DataUp;
        if ((now>=until && !lateCancel && !lateRelease) || invScale<=0) return;
        Pointer p{e.x()*invScale,e.y()*invScale};
        bool move=id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative;
        bool wheel=id==MouseAction::ActionWheel;
        unsigned bit=id>=1 && id<=6 && !wheel ? 1u<<id : 0u;
        bool release=bit && e.buttonData()==MouseAction::DataUp;
        bool consumedUp=release && (consumedButtons&bit);
        if(release) consumedButtons&=~bit;
        if(!standalone && !opened && !inEditor && id==MouseAction::ActionLeft){
            if(release){
                closingPress=leftWasDown=polledPress=false;
            }else if(closingPress){
                // Do not let a second delivery of the dismissing press land
                // on the newly exposed host, even if the cursor moved back.
                consumedButtons|=bit;e.cancel();
                note(137,"Lamium settings ignored trailing down after close");
                return;
            }
        }
        if(closeOnRelease) {
            if(id==MouseAction::ActionLeft && release) leftWasDown=polledPress=false;
            e.cancel();
            return;
        }
        if(modal()) {
            // Keep hover coordinates in sync even when native idle motion
            // is allowed. All relative motion stays local to the dialog.
            if(id!=MouseAction::ActionMove || e.buttonData()!=MouseAction::DataUp || !idlePauseMove())e.cancel();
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
                    if(!release){
                        if(cancelVisible() && cancelPress.take(cancelButton(),viewportW,viewportH)){
                            auto r=cancelButton();p={r.x+r.w*.5f,r.y+r.h*.5f};
                        }
                        cancelPress.clear();
                        if(lateCancel && !cancelButton().hit(p))return;
                    }
                    leftWasDown=!release;
                    polledPress=false;
                }
            }
            if(!wheel) dialogCursor=pointer=p;
            if(!release) consumedButtons|=bit;
            if(move && !overlayOpen() && number.down && id==MouseAction::ActionMove)
                dragNumber(geo.local(p).x);
            if(move || !opened || (overlayOpen() && wheel)) return;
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
            if(handled)requestClick(id==MouseAction::ActionWheel);
            if(handled || standalone) {
                e.cancel();
                if(!standalone) note(28,"HUD layout preview selected");
                commitLayout();
            }
            return;
        }
        if (!e.buttonData()) return;
        if (!opened) {
            if(id!=MouseAction::ActionLeft)return;
            if(!standalone){
                if(!foregroundGame())return;
                // The game cursor can still point at the launch button from
                // before we opened the dialog. Resolve both directions using
                // the same window coordinates as the visible menu controls.
                if(auto os=windowPointer(viewportW,viewportH)){
                    if(geo.entry.hit(p) && !geo.entry.hit(os->pos))
                        note(138,"Lamium settings rejected stale entry coordinates");
                    p=os->pos;
                }
            }
            if(!geo.entry.hit(p))return;
            consumedButtons|=bit;dialogCursor=p;
            pending.push_back({{},Open,1});
        } else if (id==MouseAction::ActionWheel && pending.size()<64 && !number.down) {
            if(advanced.active){
                if(advanced.tab==AdvancedPage::toolsTab){
                    requestClick(true);
                    int delta=e.buttonData()>0?1:-1;
                    auto at=geo.local(pointer);
                    if(int i=advanced.tweakAt(at);i>=0){
                        advanced.nudge(draft.display.tools,i,delta*((heldModifiers()&2)?5:1));e.cancel();return;
                    }
                    if(advanced.choosingGroup){e.cancel();return;}
                    if(advanced.onGroup(7))for(int i=0;i<6;i++)if(AdvancedPage::adjust(i).hit(at)){
                        advanced.tune(draft.display.tools,i,delta*((heldModifiers()&2)?5:1));e.cancel();return;
                    }
                    advanced.turn(-delta);
                }else if(advanced.tab==AdvancedPage::barsTab){
                    if(int i=advanced.tweakAt(geo.local(pointer));i>=0){
                        requestClick(true);
                        advanced.nudge(draft.display.tools,i,(e.buttonData()>0?1:-1)*((heldModifiers()&2)?5:1));
                    }
                }else if(advanced.tab==1 || advanced.tab==AdvancedPage::flightTab){
                    auto field=AdvancedPage::numericAt(geo.local(pointer),advanced.tab,conflicts.connected());
                    if(field!=Nothing){
                        requestClick(true);
                        number.finish(draft);
                        draft.change(field,(e.buttonData()>0?1:-1)*((heldModifiers()&2)?10:1));
                    }
                }
                e.cancel();return;
            }
            if(objects.active){
                number.finish(draft);
                auto point=geo.local(pointer);
                requestClick(true);
                int sign=e.buttonData()>0?1:-1;
                if(objects.range.hit(point) || objects.minus.hit(point) || objects.plus.hit(point))
                    draft.change(Distance,sign*((heldModifiers()&2)?10:1));
                else objects.scroll(-sign,draft.display);
                e.cancel();return;
            }
            for (int i=3;i<11;++i) if (row(i).hit(geo.local(pointer))) {
                number.finish(draft);
                Action a=Action(i+1);
                requestClick(true);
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
        if(outOfFocus && modal()){e.cancel();return;}
        if(advanced.dialogPending){e.cancel();return;}
        still.invalidate();
        if (Clock::now()>=until || (e.keyCode()==VK_F6 && !listening && !advanced.capturing())) return;
        if(closeOnRelease) {e.cancel();return;}
        if(inEditor) {
            bool handled=editor.key(draft.display,e.keyCode(),(GetAsyncKeyState(VK_SHIFT)&0x8000)!=0);
            if(handled)requestClick(true);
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
        int pressed=e.keyCode();
        if(pressed==27 || pressed==13 || (confirmingExit && pressed==32))requestClick();
        if(picker.active){
            e.cancel();
            int vk=e.keyCode();
            if(picker.typing && vk=='V' && (heldModifiers()&1))picker.paste(pasteSearch());
            else picker.key(vk,draft.display);
            return;
        }
        if(confirmingExit){
            e.cancel();
            auto key=e.keyCode();
            if(key==27)exitChoice(2);
            else if(key==13 || key==32)exitChoice(exitIndex);
            else if(key==38 || key==37 || (key==9 && (heldModifiers()&2)))exitIndex=(exitIndex+2)%3;
            else if(key==40 || key==39 || key==9)exitIndex=(exitIndex+1)%3;
            return;
        }
        if(choosingLanguage){
            e.cancel();
            auto key=e.keyCode();
            int n=int(loc::native.size());
            if(key==27)choosingLanguage=false;
            if(key==38 || key==40)langIndex=(langIndex+n+(key==38?-1:1))%n;
            if(key==13){draft.display.language=loc::Lang(langIndex);choosingLanguage=false;}
            return;
        }
        if(objects.active && !number.active()){
            e.cancel();
            if(objects.searching && (heldModifiers()&1) && e.keyCode()=='V')objects.insert(pasteSearch(),draft.display);
            else objects.key(e.keyCode(),draft.display);
            return;
        }
        if(number.active()) {
            e.cancel();
            if(e.keyCode()==13) note(88,"settings value confirmed from keyboard");
            number.key(draft,e.keyCode(),(heldModifiers()&2)!=0);
            return;
        }
        if(advanced.active){
            e.cancel();
            auto vk=e.keyCode();
            if(advanced.tab==AdvancedPage::filesTab){
                if(advanced.overwrite>=0){
                    if(vk==27)advanced.resetSlots();
                    return;
                }
                if(vk==27 && advanced.pendingSlot>=0){advanced.resetSlots();return;}
                if(vk==13 && advanced.pendingSlot>=0)settleSlot(advanced.slotDue);
                int index=vk>='1' && vk<='4'?vk-'1':vk>=0x61 && vk<=0x64?vk-0x61:-1;
                if(index>=0 && !heldModifiers() && draft.display.tools.on(44)){
                    requestClick(true);
                    useSlot(index,false);
                    return;
                }
            }
            if(advanced.tab==AdvancedPage::toolsTab){
                if(vk=='F' && (heldModifiers()&1)){advanced.typing=true;advanced.choosingGroup=false;return;}
                if(advanced.typing && vk=='V' && (heldModifiers()&1)){advanced.search(pasteSearch(),draft.display.language);return;}
                if(vk==33 || vk==34){
                    requestClick(true);advanced.choosingGroup=false;advanced.turn(vk==33?-1:1);return;
                }
                if(advanced.editSearch(vk,draft.display.language))return;
            }
            if(!advanced.capturing()){
                if(vk==27 || vk==13)advanced.backOne();
                return;
            }
            if(vk==27){advanced.listenPin=advanced.listenFlight=advanced.listenLink=false;advanced.message.clear();return;}
            if(modBit(vk))return;
            auto candidate=vk==8?0:vk;
            if(advanced.listenFlight || advanced.listenLink){recordFlight(candidate);return;}
            if(heldModifiers()){advanced.message="固定预览请使用单键";return;}
            conflicts.refresh(true);
            auto check=pinStatus(candidate);
            if(check.blocked){advanced.message=check.message+"，请换键";return;}
            draft.display.pinKey=candidate;
            advanced.listenPin=false;advanced.message.clear();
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
            if(candidate.key && candidate.key==draft.display.villageKey)check={true,"与村民连线键冲突"};
            if(candidate.key && candidate.key==draft.display.pinKey)check={true,"与固定预览冲突"};
            if(candidate.key && usesFlight() && candidate.key==draft.display.flightKey)check={true,"与内置开关键冲突"};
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
    static inline std::atomic<Integration*> pauseOwner=nullptr;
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
            if(!modal()){outOfFocus=false;pauseOwner.store(nullptr);return;}
        }
        if(!drawPause(ev,name,true)) return;
        std::lock_guard hold(mutex);
        if(!opened){pauseOwner.store(nullptr);return;}
        drewPause=true;
        pauseOwner.store(this);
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
    template <typename Fill, typename Label, typename ButtonDraw,typename Flush>
    void drawEditor(MinecraftUIRenderContext& ui,Fill rect,Label label,ButtonDraw button,Flush flush) {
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
            flush();
            Vanilla skin(ui,active?l.opacity:.45f);
            auto tint=example.tint(l);
            skin.theme(nullptr,tint,0);
            if(!skin.panel(g))rect(p.box,tint?mix(0xc6c6c6,tint,25):0xc6c6c6,.85f);
            bool oven=example.oven;
            if(example.info.kind!=InfoKind{}) {
                flush();
                float k=g.k,base=g.y+g.head,top=base+(g.head?2:4)*k;
                auto fill=[&](float x,float y,float w,float h,unsigned color){
                    ui.fillRectangle({x,x+w,y,y+h},mce::Color(color),active?l.opacity:.45f);
                };
                drawInset(fill,g.x+4*k,top,g.w-8*k,g.y+g.h-4*k-top,k,tint);
                bool showHeart=example.info.animal() && l.showProgress;
                ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
                if(showHeart){
                    drawReady(skin,fill,g.x+8*k,base+7*k,k);
                    label({g.x+22*k,base+7*k,g.w-30*k,10*k},"可繁殖",0x173c25,false,k*.89f);
                }else if(example.info.animal()){
                    label({g.x+8*k,base+7*k,g.w-16*k,10*k},"进度已关",0x404040,false,k*.89f);
                }
                if(example.info.beacon())drawBeaconIcons(g,example.info,skin);
                if(!example.info.animal())drawInfo(g,example.info,example.info.potion()?"迅捷药水":example.info.note()?"橡木木板":infoName(example.info),
                    [&](float x,float y,float w,float h,unsigned color){
                        ui.fillRectangle({x,x+w,y,y+h},mce::Color(color),1.f);
                    },
                    [&](float x,float y,float w,float h,std::string const& name,unsigned ink){
                        label({x,y,w,h},name,ink,false,g.k*.89f);
                    });
                ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
                if(example.info.note()){
                    auto c=supportCell(g);
                    if(!skin.glyph("textures/blocks/planks_oak",c.x,c.y,c.size,c.size))
                        supportFallback(g,{},[&](float x,float y,float w,float h,unsigned color){rect({x,y,w,h},color);});
                }
            }
            if(example.slots)flush();
#ifdef LL_PLAT_C
            if(example.slots && !skin.slots(g,example.slots,oven,true)) {
#else
            if(example.slots && !skin.slots(g,example.slots,oven)) {
#endif
                for(int i=0;i<example.slots;++i) {
                    auto c=slotCell(g,i,oven);
                    rect({c.x,c.y,c.size,c.size},0x373737);
                    rect({c.x+g.k,c.y+g.k,c.size-g.k,c.size-g.k},0xf5f5f5);
                    rect({c.x+g.k,c.y+g.k,c.size-2*g.k,c.size-2*g.k},0x8b8b8b);
                }
            }
            if(oven)flush();
            if(oven && !skin.gauges(g,Furnace{10,13}))
                drawGauges(g,Furnace{10,13},[&](float x,float y,float w,float h,unsigned ink){rect({x,y,w,h},ink);});
            if(l.showHeader) {
                float pad=example.slots==1 && !example.info.beacon()?31:10;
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
        perf209::Timer menuTimer{perf209::Menu,opened && draft.display.tools.on(51)};
        auto now=Clock::now();
        bool interactive=foregroundGame();
        if(!interactive){
            if(!outOfFocus){releaseGestures();pending.clear();}
            outOfFocus=true;
            // Windows may keep presenting frames under Start/Alt+Tab.
            // Leave the existing dialog visible but never poll background input.
            if(!opened)return;
        }else{
            if(outOfFocus || (opened && now>until+std::chrono::milliseconds(500))){
                releaseGestures();
                if(opened)until=now+std::chrono::milliseconds(220);
            }
            outOfFocus=false;
        }
        PaintScope busy(drawingDialog,opened && !inEditor);
        if (idle && interactive) enterEditor(*idle,scene.w,scene.h);
        // A slow settings write must not expire a still foreground pause dialog.
        // Leaving the pause view is handled by leavePause(), independently.
        else if (interactive && ((!standalone && inEditor) || (now>=until && !opened && !(standalone && modal())))) dismiss();
        geo=geometry;
        viewportW=scene.w; viewportH=scene.h;
        invScale=ui.mClient.getGuiData()->mInvGuiScale;
        until=now+std::chrono::milliseconds(220);
        if(interactive && advanced.dialogPending){
            pollFileDialog();
            // Let the file or name window own the pointer until it closes.
            if(advanced.dialogPending)interactive=false;
        }
        if(interactive && advanced.pendingSlot>=0)settleSlot(now);
        if(interactive && !idle && !pending.empty()){cancelPress.clear();process();}
        if(!opened) dialogCursor.reset();
        pointer=interactive?dialogCursor.value_or(scene.cursor):Pointer{-100000.f,-100000.f};
        if(closingPress){
            auto os=windowPointer(scene.w,scene.h);
            if(!interactive || !(os?os->left:bool(GetAsyncKeyState(VK_LBUTTON)&0x8000)))
                closingPress=leftWasDown=polledPress=false;
        }
        if(interactive && closeOnRelease) {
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
        } else if(interactive && opened) {
            if(auto os=windowPointer(scene.w,scene.h)) {
                pollFlight();
                trackDialogPointer(*os);
                // Apply a recovered click this frame, including Save/Cancel.
                if(!pending.empty()) process();
                if(!standalone && !opened && os->left && polledPress)closingPress=true;
                if(!opened) dialogCursor.reset();
            } else {
                if(flightCapture())flightHeld=sideState();
                leftWasDown=true;polledPress=false;
            }
        }
        if(!standalone){
            if(interactive && cancelVisible() && !leftWasDown)cancelPress.arm(cancelButton(),scene.w,scene.h);
            else cancelPress.stop();
        }
        flushClick(ui,interactive);
        // Save and Finish, Back or Escape. Let vanilla draw its pause
        // menu before drawing the entry once in the after-render phase.
        if(dialogOnly && !opened) {
            until=Clock::now()+std::chrono::milliseconds(220);
            note(74,"pause dialog returned to native menu");
            return;
        }
        if(interactive && !standalone && inEditor) {
            if(auto os=windowPointer(scene.w,scene.h)) {
                pointer=os->pos;
                trackSamplePointer(*os);
            }
        }
        if(standalone && inEditor) {
            if(editor.w!=scene.w || editor.h!=scene.h) editor.grab=HudLayout::None;
            editor.w=scene.w; editor.h=scene.h;
        }
        if(interactive && opened && !overlayOpen() && number.down) {
            dragNumber(geo.local(pointer).x);
            if(number.dragging) note(89,"settings value dragged");
        }
        if(!opened || inEditor){help={};picker={};choosingLanguage=confirmingExit=false;}
        if(!opened && !inEditor)reader.refresh();
        auto lang=opened || inEditor?draft.display.language:reader.layout.language;
        auto k=inEditor?1.f:geo.scale;
        Vanilla skin(ui,1.f);
        bool solid=false;
        auto flushRects=[&]{
            if(!solid)return;
            ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
            solid=false;
        };
        auto fill=[&](Rect r,unsigned color,float alpha=1.f){
            ui.fillRectangle({r.x,r.x+r.w,r.y,r.y+r.h},mce::Color(color),alpha);
            solid=true;
        };
        auto drawLine=[&](Rect r,unsigned ink,float size,bool center,auto value){
            auto align=center?ui::TextAlignment::Center:ui::TextAlignment::Left;
            TextMeasureData style{size,0.f,false,false,true,align};
            CaretMeasureData caret{-1,false};
            RectangleArea area{r.x,r.x+r.w,r.y,r.y+r.h};
            // A submitted layer keeps all its labels alive through flushText.
            // Temporary entry/editor labels and debug-font text stay owned.
            if(font){
                if constexpr(requires{ui.drawText(*font,area,std::move(value),mce::Color(ink),size,align,style,caret);})
                    ui.drawText(*font,area,std::move(value),mce::Color(ink),size,align,style,caret);
                else ui.drawText(*font,area,std::string(std::move(value)),mce::Color(ink),size,align,style,caret);
            }else ui.drawDebugText(area,std::string(std::move(value)),mce::Color(ink),1.f,align,style,caret);
        };
        // Texture resources are borrowed anew for this pass. Only identical
        // switch textures share one batch; glyphs never overlap each other.
        auto controls=[&]{
            auto g=still.gear;
            if(!skin.glyph("textures/ui/settings_glyph_color_2x",g.x,g.y,g.w,g.h)){
                optionGlyph(glyph::Wrench,g,0x373b40,fill);
                flushRects();
            }
            for(size_t i=0;i<still.count;++i){
                auto const& [path,boxes,n,checked]=still.toggles[i];
#ifdef LL_PLAT_C
                if(skin.glyphs(path,boxes,n))continue;
#else
                bool loaded=true;
                for(int j=0;j<n;++j){auto r=boxes[j];loaded&=skin.glyph(path,r.x,r.y,r.w,r.h);}
                if(loaded)continue;
#endif
                for(int j=0;j<n;++j){
                    auto t=boxes[j];
                    fill(t,checked?0x3c8527:0x191a1d);
                    fill({t.x+(checked?17:1)*k,t.y+k,13*k,13*k},0xe6e8eb);
                }
                flushRects();
            }
        };
        size_t f=0,t=0;
        auto submit=[&](DialogPaint::Layer layer){
            auto count=layer.fills-f;
            bool batched=count>=MenuBatch::minimum && MenuBatch::draw(ui,still.fills.data()+f,count);
            if(batched)f=layer.fills;
            else{
                for(;f<layer.fills;++f){auto& r=still.fills[f];fill(r.box,r.color,r.alpha);}
                flushRects();
            }
            if(count>=MenuBatch::minimum && note){
                if(batched)note(134,"settings: UI mesh submitted");
                else note(135,"settings: rectangle fallback");
            }
            if(layer.controls)controls();
            if(t==layer.lines)return;
            for(;t<layer.lines;++t){auto& l=still.lines[t];drawLine(l.box,l.ink,l.size,l.center,std::string_view(l.value));}
            ui.flushText(0,std::nullopt);
        };
        bool dialog=opened && !inEditor;
        auto e=geo.entry;
        std::array<float,9> key{scene.w,scene.h,geo.left,geo.top,k,e.x,e.y,e.w,e.h};
        std::array<int,7> keys{draft.key,binding.key,binding.mods,draft.display.pinKey,draft.display.villageKey,draft.display.flightKey,int(lang)};
        bool stable=dialog && !number.down && !closeOnRelease && !advanced.capturing() && !listening;
        // No host file polling on unrelated pages, under modal overlays or
        // while unfocused. Capture and save still force their own fresh check.
        if(stable && watchesHostKeys() && conflicts.connected() && conflicts.refresh())still.invalidate();
        if(stable && now<still.expires && still.geometry==key && still.keys==keys && still.retains(pointer) &&
           (!help.tip || now-help.since<std::chrono::milliseconds(260) || still.tipVisible)){
            for(auto layer:still.layers)submit(layer);
            return;
        }
        still.clear();
        still.geometry=key;still.keys=keys;
        auto rect=[&](Rect r,unsigned color,float alpha=1.f){
            if(dialog)still.fills.push_back({r,color,alpha});
            else fill(r,color,alpha);
        };
        auto flushLayer=[&]{
            if(!dialog){flushRects();ui.flushText(0,std::nullopt);return;}
            still.layers.push_back({still.fills.size(),still.lines.size(),still.controls});
            still.controls=false;
            submit(still.layers.back());
        };
        auto complete=[&]{
            if(!stable)return;
            still.expires=Clock::time_point::max();
            if(layoutSavedUntil>now)still.expires=std::min(still.expires,layoutSavedUntil);
            still.tipVisible=help.tip && now-help.since>=std::chrono::milliseconds(260);
        };
        // Only the topmost layer receives pointer feedback. Input and layout
        // keep their real coordinates, even for the OS polling fallback.
        const Pointer outside{-100000.f,-100000.f};
        Pointer hoverAt=overlayOpen()?outside:pointer;
        auto hotAt=[&](Rect r){return hoverAt.x!=outside.x && still.hot(r,hoverAt);};
        loc::Phrase const* hoveredHelp=nullptr;
        Rect helpArea{};
        bool showHelp=interactive && opened && !inEditor && !objects.active && !picker.active && !choosingLanguage && !confirmingExit && !listening && !advanced.capturing() &&
                      !number.active() && !closeOnRelease && !(consumedButtons&2u);
        auto offer=[&](Rect area,loc::Phrase const* tip){
            if(showHelp && tip && hotAt(area)){hoveredHelp=tip;helpArea=area;}
        };
        size_t labelIndex=0;
        auto paintLine=[&](Rect r,std::string s,unsigned ink,bool center,float size,float measured=-1.f) {
            if(s.empty() || r.w<=0 || k<=0)return;
            if(measured<0)measured=loc::width(s);
            size=std::min(size,r.w/(k*std::max(1.f,measured+1)));
            size*=k;
            Rect area{r.x,r.y+(r.h-9*size)*.5f,r.w,14*size};
            if(dialog)still.lines.push_back({area,ink,size,center,std::move(s)});
            else drawLine(area,ink,size,center,std::move(s));
        };
        auto label=[&](Rect r,std::string_view s,unsigned ink=0xf0f3f6u,bool center=true,float size=1.f,float leading=0.f) {
            Rect hit{r.x-leading*k,r.y,r.w+leading*k,r.h};
            if(showHelp && !hoveredHelp && hotAt(hit)){
                auto t=tipFor(s,advanced.active && advanced.tab==1);
                offer(hit,t);
                if(t && !center && !standalone)ink=0xb4f6d3;
            }
            if(labelIndex>=labels.size() || s.size()>256){
                paintLine(r,loc::text(s,lang),ink,center,size);
                return;
            }
            auto& slot=labels[labelIndex++];
            if(slot.language!=lang || s!=slot.key){
                slot.key=s;
                slot.language=lang;
                slot.value=loc::text(s,lang);
                slot.width=loc::width(slot.value);
            }
            paintLine(r,slot.value,ink,center,size,slot.width);
        };
        auto finishHelp=[&]{
            flushLayer();
            if(!help.update(hoveredHelp,helpArea,now))return;
            auto tip=fitHelp(hoveredHelp->get(lang),helpArea,scene.w,scene.h,k);
            auto b=tip.box;
            rect({b.x+k,b.y+2*k,b.w,b.h},0x08090a,.42f);
            rect(b,standalone?0x94d86a:0x72c7a1);
            rect({b.x+k,b.y+k,b.w-2*k,b.h-2*k},0x151e27);
            for(size_t i=0;i<tip.count;++i)
                paintLine({b.x+7*k,b.y+(5.f+13.f*i)*k,b.w-14*k,13*k},
                          std::string(tip.lines[i]),0xf3f7fb,false,tip.scale/k);
            flushLayer();
        };
        auto button=[&](Rect r,std::string_view name,bool accent=false,float size=1.f) {
            bool hover=hotAt(r);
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
                label(r,name,accent?0xffffffu:0x1e2024u,true,size);
                return;
            }
            rect(r,hover?0xc7f3d5:accent?0x62c79a:0x596575);
            rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},hover?0x345c50:accent?0x1b493c:0x242d38);
            label(r,name,hover?0xffffffu:accent?0xaaf4ceu:0xe9eff3u,true,r.h<14*k?.87f:size);
        };
        if(standalone && opened) rect({0,0,scene.w,scene.h},0x0a0b0e,inEditor?.49f:.72f);
        if (inEditor) {
            drawEditor(ui,rect,label,button,flushRects);
            flushLayer();
            if(standalone) note(42,"pause layout preview drawn");
            else note(27,"Lamium HUD layout preview drawn");
            return;
        }
        auto r=geo.entry;
        if(standalone) {
            if(!opened) {
                button(r,"容器预览",false,r.h/(23.f*k));
                // Preserve the native caption and its hitbox on narrow views.
                auto unit=r.h/23.f;
                if(r.w>=(loc::width(loc::word("容器预览",lang))+28)*unit)
                    optionGlyph(glyph::Box,{r.x+4*unit,r.y,8*unit,r.h},0x30353a,rect);
                flushLayer();
                note(39,"pause settings button drawn");
                return;
            }
        } else {
            rect(r,0xb1efd5);
            rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},!opened && hotAt(r)?0x197c51:0x0e553a);
            label(r,"容器预览");
            flushLayer();
            note(22,"Lamium container settings button drawn");
            if(!opened) return;
            rect({0,0,scene.w,scene.h},0x000000,.62f);
        }
        auto map=[&](Rect r){ return geo.map(r); };
        auto drawColors=[&](){
            hoverAt=pointer;
            auto const& l=draft.display;
            auto one=picker.index<types::count;
            rect({0,0,scene.w,scene.h},0x040609,.72f);
            rect(map({61,30,282,187}),standalone?0xb0b3ba:0x71cfa9);
            rect(map({62,31,280,185}),standalone?0x292d31:0x161f29);
            label(map({76,35,252,18}),"预览背景颜色",0xffe3a0,true,1.07f);
            auto hue=picker.automatic || !picker.valid()?picker.fallback(l):picker.color();
            rect(map({76,56,252,25}),0x15171a);
            rect(map({77,57,250,23}),mix(0xc6c6c6,hue,26));
            label(map({82,58,240,21}),one?std::string(types::all[picker.index].label):"默认底色",0x21252a);
            for(int i=0;i<int(std::size(ColorPicker::palette));++i){
                auto a=map(ColorPicker::chip(i));
                bool selected=!picker.automatic && picker.valid() && picker.color()==ColorPicker::palette[i];
                rect(a,hotAt(a)?0xffffff:selected?0x91f9bc:0x0d1216);
                rect({a.x+2*k,a.y+2*k,a.w-4*k,a.h-4*k},ColorPicker::palette[i]);
                if(selected)rect({a.x+6*k,a.y+a.h,a.w-12*k,1.5f*k},0x91f9bc);
            }
            button(map(ColorPicker::inherit),one?"跟随默认底色":"跟随对象颜色",picker.automatic,.88f);
            auto f=map(ColorPicker::field);
            rect(f,picker.typing?0x315c53:0x171e23);
            rect({f.x,f.y+f.h-2*k,f.w,2*k},!picker.valid()?0xf3a15c:picker.typing?0x8deaab:0x6e8290);
            paintLine(f,picker.automatic?"#"+ColorPicker::hex(hue):"#"+picker.code,
                      picker.automatic?0xadbcc9:0xffffff,true,.98f);
            label(map({75,163,254,17}),picker.valid()?"点色块或输入六位色号，应用后记得保存":"请输入六位色号，如 FF8822",
                  picker.valid()?0xb9cfde:0xffc186,true,.85f);
            button(map(ColorPicker::back),"取消",false);
            button(map(ColorPicker::apply),"应用颜色",picker.valid());
            flushLayer();
        };
        if(advanced.active){
            if(showHelp)toolHelp(advanced,hotAt,map,offer);
            drawAdvanced(rect,label,button,paintLine);
            finishHelp();complete();
            return;
        }
        if(objects.active){
            auto const& l=draft.display;
            rect(map({0,0,404,247}),standalone?0x111214:0x566372);
            rect(map({1,1,402,245}),standalone?0x2b2c30:0x141a22);
            rect(map({1,1,402,26}),standalone?0xe6e8eb:0x212c35);
            label(map({12,4,130,19}),"预览对象",standalone?0x1e2024u:0xaaf4ceu,false,1.12f);
            auto secondaryInk=standalone?0x41454bu:0xb9c6cdu;
            label(map({134,4,110,19}),"自由摄像机距离",secondaryInk,false,.96f);
            button(map(objects.minus),"-");
            button(map(objects.plus),"+");
            bool focus=number.field==Distance;
            auto range=map(objects.range);
            rect(range,focus?0x1b493c:0x242d38);
            rect({range.x,range.y+range.h-2*k,range.w*draft.value(Distance)/maxViewDistance,2*k},0x79cd94);
            label(range,focus && !number.dragging?number.text:draft.label(Distance),focus?0xb5ffbf:0xffffff);
            label(map({345,4,51,19}),"1–64 格",secondaryInk,true,.88f);
            for(int i=0;i<types::Count;++i){
                auto t=objects.tab(i);
                bool selected=!objects.filtered() && i==objects.group;
                rect(map(t),hotAt(map(t))?0x50606a:selected?(standalone?0x386b2b:0x1e5346):standalone?0x383b40:0x212c35);
                static_assert(std::size(glyph::category)==types::Count);
                optionGlyph(glyph::category[i],map({t.x+4,t.y,7,t.h}),selected?0xc7f8d4:0xb0c2d3,rect);
                label(map({t.x+15,t.y,51,t.h}),std::string(types::groups[i]),selected?0xffffff:0xcdd4dc,false,.91f);
                auto f=map(objects.fold(i));
                if(hotAt(f))rect(f,0x647987);
                label(f,l.collapsed[i]?"+":"-",l.collapsed[i]?0xffda8a:0xcdd4dc);
            }
            if(objects.nested()){
                bool plate=objects.familyIndex==types::plateIndex;
                button(map(objects.up),"返回列表",false,.93f);
                label(map({194,30,65,19}),plate?"压力板":"按钮",0xffffff,true,1.f);
                label(map({261,30,131,19}),plate?"检测周期（游戏刻）":"按下时长（游戏刻）",0xc5dae7,true,.88f);
                int enabled=0,total=0;
                objects.eachMaterial([&](size_t v,Rect b){
                    auto const& part=controls::variants[v];
                    bool on=l.filters.materialEnabled(v);
                    ++total;enabled+=on;
                    rect(map(b),hotAt(map(b))?0x52616b:standalone?0x383b40:0x212c35);
                    optionGlyph(plate?glyph::Plate:glyph::Button,map({b.x+2,b.y,7,b.h}),objects.materialInks[v],rect);
                    paintLine(map({b.x+11,b.y,81,b.h}),std::string(part.name.get(lang)),on?0xffffff:0xb5bbc4,false,.91f);
                    label(map({b.x+92,b.y,16,b.h}),std::to_string(part.ticks),0xa3ddff,true,.87f);
                    rect(map({b.x+109,b.y+2,28,12}),on?(standalone?0x457e26:0x237456):0x14171a);
                    rect(map({b.x+(on?124:110),b.y+3,12,10}),on?0xf0ffe6:0x9299a2);
                });
                button(map(objects.on),"本类全开",false,.92f);
                button(map(objects.off),"本类全关",false,.92f);
                label(map({247,217,58,20}),std::to_string(enabled)+"/"+std::to_string(total),0xcdd4dc,true,.89f);
                button(map(objects.back),"返回列表",true);
                finishHelp();complete();
                return;
            }
            auto field=objects.search;
            rect(map(field),objects.searching?0x245241:0x191d23);
            rect(map({field.x,field.y+16,field.w,2}),objects.searching?0x98e6b2:0x65747c);
            auto query=objects.query;
            if(query.size()>20){
                size_t first=query.size()-17;
                while(first<query.size() && (uint8_t(query[first])&0xc0)==0x80)++first;
                query="..."+query.substr(first);
            }
            if(query.empty())query=objects.searching?"输入 ID 或 Ctrl+V":"搜索中文名 / 英文 ID";
            if(objects.query.empty())query=loc::text(query,lang);
            paintLine(map({field.x+4,field.y,field.w-8,field.h}),query,objects.query.empty()?0xaec2ca:0xffffff,false,.89f);
            button(map(objects.clear),"x",false,.85f);
            button(map(objects.starred),"收藏",objects.stars,1.05f);
            button(map(objects.previous),"<");button(map(objects.next),">");
            label(map({338,31,38,18}),std::to_string(objects.page+1)+"/"+std::to_string(objects.pages()),0xcdd4dc,true,.85f);
            if(objects.total==0){
                auto tip=objects.filtered()?(objects.stars && objects.query.empty()?"点击对象左侧的星号收藏":"未找到匹配对象"):
                         "分类已折叠，点击左侧加号展开";
                label(map({104,115,288,21}),tip,0xd1dce2u);
            }
            objects.each([&](size_t i,Rect b){
                bool enabled=!l.filters.disabled[i];
                bool hover=hotAt(map(b));
                rect(map(b),hover?0x52616b:standalone?0x383b40:0x212c35);
                auto star=map(objects.star(b));
                bool onStar=hotAt(star),saved=l.favorites[i];
                if(onStar)rect(star,saved?0x70501d:0x344959);
                auto starInk=saved?0xffcf56u:onStar?0xffecadu:0xa8b6c0u;
                objects.drawStar(star,saved,[&](Rect r){
                    rect(r,starInk);
                });
                label(map(objects.objectName(b)),std::string(types::all[i].label),enabled?0xffffff:0xb5bbc4,false,.92f);
                auto hot=map(objects.paintBox(b));
                auto chip=map(objects.swatch(b));
                auto const& entry=types::all[i];
                auto hue=l.previewColor(i,autoTint(entry.id,entry.group>=types::Cargo));
                rect(chip,hotAt(hot)?0xffffff:l.backgrounds[i]?0x9cf8c7:0x14171a);
                rect({chip.x+k,chip.y+k,chip.w-2*k,chip.h-2*k},hue);
                // The colour chip doubles as a key, without reducing name width.
                auto light=3*((hue>>16)&255)+6*((hue>>8)&255)+(hue&255);
                optionGlyph(objects.icons[i],{chip.x+2*k,chip.y,7*k,chip.h},light>1390?0x20292d:0xfff9e4,rect);
                if(types::family(i)){
                    // Right-facing chevron. Only child rows have a switch.
                    for(int n=0;n<5;++n){
                        float x=b.x+120+n;
                        rect(map({x,b.y+6+n,2,2}),enabled?0xbaf1c6:0xb5bbc4);
                        if(n<4)rect(map({x,b.y+14-n,2,2}),enabled?0xbaf1c6:0xb5bbc4);
                    }
                    return;
                }
                rect(map({b.x+109,b.y+5,28,13}),enabled?(standalone?0x457e26:0x237456):0x14171a);
                rect(map({b.x+(enabled?124:110),b.y+6,12,11}),enabled?0xf0ffe6:0x9299a2);
            });
            if(!objects.filtered() && objects.group==types::Cargo && objects.total>0 && objects.total<=6){
                label(map({107,141,282,18}),"其他实体物品说明",0xd9e4ed,false,.93f);
                label(map({107,160,282,18}),"坐骑开关说明",0xb8c9d5,false,.93f);
            }
            button(map(objects.on),objects.filtered()?"结果全开":"本类全开",false,.92f);
            button(map(objects.off),objects.filtered()?"结果全关":"本类全关",false,.92f);
            bool crop=objects.group==types::Crops || objects.group==types::Plants || objects.group>=types::Friendly;
            std::string footer;
            if(!l.enabled)footer="总开关已关";
            else if(!objects.filtered() && crop && !l.showProgress)footer="进度已关";
            else if(!objects.filtered() && objects.group==types::Machinery && !l.machineDetails)footer="详情已关";
            label(map({247,217,58,20}),footer.empty()?std::to_string(objects.total)+" 项":footer,footer.empty()?0xcdd4dc:0xffce88,true,.89f);
            button(map(objects.back),"返回设置",true);
            finishHelp();
            if(picker.active)drawColors();
            complete();return;
        }
        if(standalone) {
            rect(map({0,2,404,247}),0x000000,.40f);
            rect(map({0,0,404,247}),0x111214);
            rect(map({1,1,402,245}),0x2b2c30);
            rect(map({1,1,402,27}),0x8b8d90);
            rect(map({1,1,402,25}),0xe6e8eb);
            rect(map({1,1,402,1}),0xffffff);
            still.gear=map({12,5,17,17});
            still.controls=true;
            label(map({33,4,74,20}),"容器预览",0x1e2024u,true,1.15f);
            for(int i=0;i<12;++i) {
                auto rr=i==11?Rect{12,142,185,17}:row(i);
                auto strip=map({rr.x-4,rr.y-1,193,19});
                rect(strip,hotAt(strip)?0x494c51:0x36383d);
                if(i>=3 && i<11) rect(map({rr.x+104,rr.y,63,17}),0x242529);
            }
            for(float x:{8.f,203.f}) {
                auto strip=map({x,162,193,19});
                rect(strip,hotAt(strip)?0x494c51:0x36383d);
            }
            rect(map({1,209,402,37}),0x383a3f);
            rect(map({1,209,402,1}),0x505359);
            button(map(arrangeButton),"调整布局");
        } else {
            rect(map({0,0,404,247}),0x566372);
            rect(map({1,1,402,245}),0x141a22);
            rect(map({1,1,402,26}),0x212c35);
            label(map({12,4,94,20}),"容器预览",0xaaf4ceu,false,1.15f);
        }
        auto languageName="Language  "+std::string(loc::native[size_t(lang)]);
        button(map(langButton),languageName,false,.92f);
        offer(map(langButton),tipFor("语言"));
        button(map(AdvancedPage::entry),"进阶设置");
        button(map(ObjectPage::entry),"预览对象");
        if(!standalone) rect(map({201,37,1,143}),0x39434f);
        rect(map({12,208,380,1}),standalone?0x18191b:0x39434f);
        unsigned ink=standalone?0xf3f4f5u:0xd0dce3u;
        static constexpr char const* names[]={"显示预览","图标和名称","按住查看","格子大小","不透明度",
            "水平位置","垂直位置","左右微调","上下微调","水平对齐","垂直对齐"};
        for(int i=0;i<11;++i) {
            auto r=row(i);
            optionGlyph(glyph::mainRows[i],map({r.x+1,r.y,8,17}),0xb8cddb,rect);
            label(map({r.x+13,r.y,70,17}),names[i],ink,false,1,13);
            if(i>=3) {
                auto action=Action(i+1);
                auto value=map(numberBox(action));
                bool numeric=Draft::numeric(action);
                bool focus=numeric && number.field==action;
                bool hover=numeric && hotAt(value);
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
        auto status=conflicts.check(binding,draft.key);
        optionGlyph(glyph::Key,map({13,142,8,17}),0xb8cddb,rect);
        optionGlyph(glyph::Chart,map({13,163,8,17}),0xb8cddb,rect);
        label(map({25,142,47,17}),"开关键",ink,false,1,13);
        label(map({25,163,73,17}),"进度查询",ink,false,1,13);
        button(map(ColorPicker::entry),"界面配色",false,.91f);
        offer(map(ColorPicker::entry),tipFor("界面配色"));
        buttons([&](Button b){
            if(standalone && (b.action==Enabled || b.action==Header || b.action==Progress || b.action==Colors)) {
                auto box=map(b.box);
                bool checked=b.action==Enabled?draft.display.enabled:b.action==Progress?draft.display.showProgress:
                    b.action==Colors?draft.display.adaptiveColors:draft.display.showHeader;
                bool hover=hotAt(box);
                auto state=checked?(hover?"textures/ui/toggle_on_hover":"textures/ui/toggle_on"):
                                   (hover?"textures/ui/toggle_off_hover":"textures/ui/toggle_off");
                auto t=map({b.box.x+65,b.box.y+1,31,15});
                still.addSwitch(t,state,checked);
                label(map({b.box.x+19,b.box.y,41,17}),draft.label(b.action),checked?0xa2e175u:0xd0d1d4u);
                return;
            }
            if (b.action==Bind) {
                auto r=map(b.box);
                auto text=listening?std::string("请按新键"):binding.name();
                float factor=std::min(1.f,80.f/(6.5f*text.size()));
                if(standalone) { button(r,std::move(text),false,factor);return; }
                bool bad=status.blocked || !rejected.empty();
                rect(r,bad?0xd37060:hotAt(r)?0xa6f6cb:0x58997e);
                rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},bad?0x50282c:0x163d34);
                label(r,text,0xfffffeu,true,factor);
                return;
            }
            if (b.action==Unbind) {button(map(b.box),"清除");return;}
            std::string caption=b.action==Reset?"恢复默认":b.action==Cancel?(standalone?"返回":"取消"):
                b.action==Save?(standalone?"保存并完成":"保存"):
                (b.action<=Key || b.action==Progress || b.action==Colors)?draft.label(b.action):b.step<0?"-":"+";
            button(map(b.box),caption,b.action==Save);
        });
        std::string hint;
        if(!rejected.empty()) hint=rejected;
        else if(status.blocked) hint=status.message+" · 请重新绑定或清除";
        else if(listening) hint="按单键或组合键   Ctrl / Shift / Alt   退格清除   Esc 取消录入";
        else if(auto pin=pinStatus(draft.display.pinKey);pin.blocked)hint="固定预览 · "+pin.message+" · 请在进阶设置中改绑";
        else if(auto line=linkStatus(draft.display.villageKey);line.blocked)hint=loc::text("连线开关键",draft.display.language)+" · "+line.message+" · 请在进阶设置中改绑";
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
        else if(standalone && closeOnRelease && !confirmingExit) hint="已保存，松开鼠标返回暂停菜单";
        else if(standalone && !listening && !status.blocked && Clock::now()<layoutSavedUntil)
            hint="布局已自动保存，点击「保存并完成」返回暂停菜单";
        bool warning=!rejected.empty() || status.blocked || failed;
        label(map({12,186,380,18}),hint,standalone?(warning?0xffae92u:0xc6c8ccu):(warning?0xff9d88u:0xa0d7c3u),false,.89f);
        finishHelp();
        hoverAt=pointer;
        if(picker.active)drawColors();
        else if(confirmingExit) {
            rect({0,0,scene.w,scene.h},0x040609,.68f);
            rect(map({80,57,244,133}),standalone?0xb0b3ba:0x71cfa9);
            rect(map({81,58,242,131}),standalone?0x292d31:0x161f29);
            label(map({92,64,220,17}),"更改还没保存",0xffdf90,true,1.13f);
            label(map({92,82,220,15}),"退出前要保存吗？",0xe6eff7,true,.93f);
            constexpr char const* choices[]={"保存并退出","不保存退出","继续修改"};
            for(int i=0;i<3;++i){
                auto rr=map(exitRow(i));
                if(exitIndex==i)rect({rr.x-4*k,rr.y+2*k,2*k,rr.h-4*k},0xb1ef94);
                button(rr,choices[i],i==0,.97f);
            }
            flushLayer();
        }else if(choosingLanguage) {
            rect({0,0,scene.w,scene.h},0x040609,.62f);
            rect(map(langMenu),standalone?0xb0b3ba:0x71cfa9);
            rect(map({114,44,176,159}),standalone?0x292d31:0x161f29);
            label(map({122,47,138,20}),"Language",0xffffff,false,1.05f);
            button(map({263,47,19,18}),"x");
            for(size_t i=0;i<loc::native.size();++i){
                auto rr=map(langRow(i));
                if(int(i)==langIndex)rect({rr.x-3*k,rr.y,2*k,rr.h},0xb1ef94);
                button(rr,std::string(loc::native[i]),lang==loc::Lang(i));
            }
            flushLayer();
        }
        complete();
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
    if(frame.context!=this || frame.drawn || frame.h<=0) {
        origin(delta,obfuscate);
        return;
    }
    auto self=active.load();
    std::optional<Geometry> result;
    std::optional<Rect> idle;
    Font* titleFont=nullptr;
    if (self) {
        auto const& batch=mTextToDraw.get();
        size_t cap=std::min<size_t>(batch.size(),32);
        for(size_t j=0;j<cap;++j) {
            auto const& item=batch[j];
            RectangleArea const& a=item.mArea;
            Rect area{a._x0,a._y0,a._x1-a._x0,a._y1-a._y0};
            if(!lamiumLabelArea(area,frame.w,frame.h))continue;
            std::variant<std::string,std::string_view> const& text=item.mText;
            if (text.valueless_by_exception()) continue;
            auto line=std::visit([](auto const& str)->std::string_view{return str;},text);
            if (line=="Lamium") result=place(frame.w,frame.h,area.x,area.y,area.h);
            else idle=editorPanel(line,area,frame.w,frame.h);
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
        auto& screen=ev.screenView();
        if(!active.load() || screen.mIsExiting || screen.mIsTerminating || !scanLamiumTitle(screen.getScreenName())) {
            frame={};
            return;
        }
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
    if(!hooked && !bindings.empty())conflicts.connect(bindings);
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
    if(!standalone || !pauseScreen(name) || screen.mIsExiting || screen.mIsTerminating){
        leavePause();
        return false;
    }
    auto& ui=ev.uiRenderContext();
    glm::vec2 size=screen.mSize, cursor=screen.mPointerLocationPrevious;
    auto geometry=placePause(size.x,size.y);
    if(!geometry || !showPauseEntry(false,name,ui.mClient.getScreenName(),false)) {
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
    dismiss();files.stop(); standalone=false;
}
} // namespace peek::menu

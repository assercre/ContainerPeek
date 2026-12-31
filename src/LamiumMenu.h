#pragma once
#include "Settings.h"
#include "PerfSections.h"
#include "StatueIcons.h"
#include "HudLayout.h"
#include "SettingHelp.h"
#include "ColorPicker.h"
#include "ToggleKey.h"
#include "VillagePins.h"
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
    ChordModifiers menuModifiers;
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
        timing::hit(timing::Control);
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
    struct ColumnDrag {int page,col;float x;};
    std::optional<ColumnDrag> columnDrag;
    void releaseGestures(){
        columnDrag.reset();opacityDrag=false;
        cadence={};lastSampledPaint={};
        menuModifiers.clear();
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
        std::array<float,10> geometry{};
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
        std::array<int,8> keys{};
        Clock::time_point expires{};
        void invalidate(){expires={};}
        void clear(){
            invalidate();
            fills.clear();lines.clear();layers.clear();count=0;controls=false;
            minX=minY=-1.e8f;maxX=maxY=1.e8f;
        }
    } still;
    timing::ForegroundCadence cadence;
    Clock::time_point nextHostPoll{},lastSampledPaint{};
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
    enum class PausePass { Native, Overlay, Done };
    PausePass pausePass=PausePass::Native;
    perf209::Timer::Clock::duration prepareTime{};
    timing::Return returning;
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
    // Bedrock serializes the entire options registry during unrelated changes.
    // Never override its power saving mode, even temporarily. Idle clicks
    // are captured by the foreground pointer listener and replayed once.
    void dismiss() {
        cadence={};lastSampledPaint={};
        nav.save();nav.changes.clear();nav.query.clear();nav.hits.clear();nav.diff.clear();nav.marked=-1;ruleReturnTab=-1;
        returning={};
        menuModifiers.clear();
        cancelPress.stop();
        closingPress=false;
        if(advanced.dialogPending)files.cancel();
        still.invalidate();
        pendingClick=false;
        if(pauseOwner.load()==this)pauseOwner.store(nullptr);
        outOfFocus=false;
        until={}; pending.clear(); objects={}; advanced={}; opened=inEditor=listening=failed=false;
        editor={}; beforeArrange.reset();columnDrag.reset();opacityDrag=false;number={}; rejected.clear(); invScale=0;
        dialogCursor.reset(); consumedButtons=0; leftWasDown=true; polledPress=false;
        layoutSavedUntil={}; closeOnRelease=false; help={};picker={};choosingLanguage=confirmingExit=false;
    }
    bool overlayOpen() const {return picker.active || confirmingExit || choosingLanguage;}
    bool watchesHostKeys() const {
        if(!opened || outOfFocus || inEditor || overlayOpen() || objects.active || advanced.dialogPending)return false;
        return !advanced.active || advanced.tab==0 || advanced.tab==AdvancedPage::flightTab ||
               advanced.tab==AdvancedPage::effectsTab || advanced.tab==AdvancedPage::keyTab;
    }
    bool modal() const {return opened || (!pending.empty() && pending.front().action==Open);}
    void selectHost(std::filesystem::path const& bindings,std::filesystem::path const& modMenuConfig={}) {
        dismiss();
        standalone=bindings.empty();
        conflicts.connect(bindings,modMenuConfig);
    }
    bool save(bool layoutOnly=false) try{
        timing::Timer measure{timing::SaveSettings};
        auto const& path=reader.file;
        std::string previous;
        if(!configBackup::read(path,previous))return false;
        auto j=nlohmann::json::parse(previous,nullptr,false,true);
        if (!j.is_object()) return false;
        auto write=[&](auto& data){
            auto const& l=draft.display;
            if(layoutOnly && editor.target==1){
                data["mobPanelX"]=l.census.x;data["mobPanelY"]=l.census.y;
            }else if(layoutOnly && editor.target==3){
                data["surveyPanelX"]=l.surveyPanel.x;data["surveyPanelY"]=l.surveyPanel.y;
            }else if(layoutOnly && editor.target==4){
                data["lockBarX"]=l.lockBar.x;data["lockBarY"]=l.lockBar.y;
            }else if(layoutOnly && editor.target==2){
                data["cameraHintX"]=l.cameraHintX;data["cameraHintY"]=l.cameraHintY;
            }else Settings::writeValues(data,l,draft.key,binding.key,binding.mods,layoutOnly);
        };
        write(j);
        // Keep the UI language local. Legacy presets, including exported files,
        // do not change it and the HUD editor still saves only its position.
        if(!layoutOnly)j["language"]=std::string(loc::codes[size_t(draft.display.language)]);
        if(!configBackup::replace(path,configBackup::encode(j),previous))return false;
        if(!layoutOnly)nav.save();
        if(layoutOnly){
            if(opened)write(savedValues);
        }else{
            reader.layout.language=draft.display.language;
            savedValues=values();
        }
        changedOnDisk.store(true);
        return true;
    }catch(...){return false;}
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
        if(k==draft.display.villageKey)return {true,"与连接键冲突"};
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
            advanced.active && ((advanced.tab==AdvancedPage::keyTab && (advanced.listenFlight || advanced.listenLink)) ||
                                (advanced.tab==AdvancedPage::flightTab && advanced.listenFlight) ||
                                (advanced.tab==AdvancedPage::effectsTab && advanced.listenLink));
    }
    static unsigned sideState(){
        return ((GetAsyncKeyState(5)&0x8000)?1u<<5:0u) | ((GetAsyncKeyState(6)&0x8000)?1u<<6:0u);
    }
    void recordFlight(int key,int mods=heldModifiers()){
        still.invalidate();
        if(advanced.recording>=0){changeShortcut(advanced.recording,key,mods);return;}
        bool link=advanced.listenLink;
        if(mods){advanced.message=link?"连线开关请使用单键":"内置开关请使用单键";return;}
        conflicts.refresh(true);
        auto check=link?linkStatus(key):flightStatus(key);
        if(check.blocked){advanced.message=check.message+"，请换键";return;}
        if(int j=duplicateKey(link?3:4,{key});j>=0){advanced.message=collisionText(j);return;}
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
        if(pin && pin==draft.display.villageKey)return {true,"与连接键冲突"};
        if(pin && usesFlight() && pin==draft.display.flightKey)return {true,"与内置开关键冲突"};
        if(pin && pin==binding.key)return {true,"与显示开关键冲突"};
        return conflicts.check({pin,0},draft.key);
    }
    void profileApplied(){
        advanced.history.clear();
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
            DraftEdit edit(*this);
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
        DraftEdit edit(*this);
        auto result=files.poll(draft,binding);
        if(result==Result::None)return;
        advanced.dialogPending=false;
        releaseGestures();
        switch(result){
        case Result::Imported:advanced.selectedSlot=-1;profileApplied();break;
        case Result::Exported:advanced.message="设置已导出";break;
        case Result::Renamed:advanced.message="名称已更新";break;
        case Result::Cancelled:advanced.message="已取消";break;
        case Result::ImportRead:advanced.message="导入失败，请选择可读取的 JSON 文件";break;
        case Result::ImportSize:advanced.message="导入失败，文件不能超过 16 KiB";break;
        case Result::ImportSyntax:advanced.message="导入失败，JSON 格式有误";break;
        case Result::ImportDuplicate:advanced.message="导入失败，存在重复字段";break;
        case Result::ImportVersion:advanced.message="导入失败，设置格式或版本不支持";break;
        case Result::ImportFields:advanced.message="导入失败，字段缺失或不受支持";break;
        case Result::ImportType:advanced.message="导入失败，字段类型错误";break;
        case Result::ImportValue:advanced.message="导入失败，设置值或按键无效";break;
        default:advanced.message="操作失败，请检查文件或名称";break;
        }
    }
    Clock::time_point menuRefresh=Clock::time_point::max();
    void requestMenuRefresh(int ms){
        menuRefresh=std::min(menuRefresh,Clock::now()+std::chrono::milliseconds(std::clamp(ms,16,60000)));
    }
#include "MenuDiagnostics.inc"
#include "MenuKeys.inc"
#include "MenuCensus.inc"
#include "MenuDrops.inc"
#include "MenuNavigator.inc"
#include "MenuHome.inc"
#include "MenuVillage.inc"
#include "MenuSight.inc"
#include "Menu30.inc"
    // A rule label is a one-shot shortcut. Do not reparent the destination:
    // the rules page itself may already have been opened from that page.
    int ruleReturnTab=-1,ruleSavedGroup=0;
    struct RuleJump {
        int tab;
        char const* title;
        char const* reason=nullptr;
        Rect mark{};
        int group=-1;
        char const* object=nullptr;
    };
    static Rect ruleNameBox(int row){return {12,AdvancedPage::ruleCell(row,0).y,140,14};}
    static RuleJump ruleJump(OverlayKind kind,Layout const& l){
        using K=OverlayKind;
        using P=AdvancedPage;
        if(!l.enabled)return {-1,"容器预览","请先开启容器预览"};
        auto focus=[&](int i,char const* why=nullptr)->RuleJump{return {P::focusTab,"框选与锁定",why,P::focusCell(i)};};
        auto village=[&](int i,char const* why=nullptr)->RuleJump{return {P::villageTab,"边框设置",why,P::villageCell(i)};};
        auto tool=[&](int page,int i)->RuleJump{
            return {P::toolsTab,P::groups[page],l.tools.on(P::toolIds[i])?nullptr:P::functions[i],{},page};
        };
        switch(kind){
        case K::Health:
            if(l.tools.overheadHealth && !l.tools.barGroups)
                return {P::barStyleTab,"分类与外观","未选中任何生物类别",P::barChoice(0)};
            return {P::barsTab,"血条详细设置",l.tools.overheadHealth?nullptr:"请先开启生物头顶血条",P::barsSwitch};
        case K::Spawn:case K::Structure:
            if(!l.focus.showHsa())
                return {P::hsaTab,"结构生成点 HSA","请开启 HSA 并选择建筑",P::focusCell(l.focus.hsa?4:0)};
            return {P::hsaTab,"结构生成点 HSA",kind==K::Structure && !l.focus.hsaBounds?"请先开启结构边界":nullptr,
                P::focusCell(kind==K::Structure?1:0)};
        case K::Survey:
            return {P::areaTab,"范围统计",!l.focus.areaBox?"请开启统计边界":nullptr,P::focusCell(l.focus.areaBox?0:2)};
        case K::Village:return village(5,l.village.bounds?nullptr:"请先开启村庄边界");
        case K::Iron:return village(6,l.village.iron?nullptr:"请先开启刷铁机范围");
        case K::Villager:
            return village(2,l.village.residentBox?nullptr:"村民位置描边");
        case K::Bed:case K::BedLink:case K::Job:case K::JobLink:{
            if(!l.villageLine)return {P::effectsTab,"连线与动画","请先开启村民连线",P::tracking};
            bool bed=kind==K::Bed || kind==K::BedLink;
            if(!l.filters.allows(bed?"bed":"job_site"))
                return {-1,"预览对象",bed?"需开启床的预览和连线":"工作站描边",{},-1,bed?"bed":"job_site"};
            if(bed)return village(0,l.village.bedLink?nullptr:"需开启床的预览和连线");
            return village(1,l.village.jobLink?nullptr:"请先开启工作站连线");
        }
        case K::Creaking:case K::Heart:case K::HeartLink:
            if(kind==K::Creaking && l.creakingLine && !l.village.residentBox)return village(2,"嘎枝描边");
            return {P::effectsTab,"连线与动画",l.creakingLine?nullptr:"请先开启树心连线",P::heartLink};
        case K::Centre:return tool(3,19);
        case K::Dust:return focus(2,l.focus.special?nullptr:"特殊锁定");
        case K::Harvest:
            if(!l.focus.special)return focus(2,"特殊锁定");
            if(!l.focus.harvest)return focus(6,"标出成熟作物");
            return tool(4,35);
        case K::Hopper:case K::Flow:
            if(!l.machineDetails)return {P::toolsTab,P::groups[0],"需要开启装置详情",P::option(7,0),0};
            if(!l.focus.flow)return focus(4,"漏斗物品流向");
            return tool(1,16);
        default:return focus(l.focus.aim?1:0);
        }
    }
    void openRuleJump(OverlayKind kind){
        auto& a=advanced;
        auto dest=ruleJump(kind,draft.display);
        a.endSearch();a.resetSlots();still.invalidate();
        if(dest.tab<0){
            // Keep the exact rule page selected when re-entering Advanced.
            a.active=false;
            if(dest.object){
                objects={};objects.open(draft.display);objects.insert(dest.object,draft.display);
            }
            return;
        }
        ruleSavedGroup=a.page;
        ruleReturnTab=a.tab=dest.tab;
        if(dest.group>=0)a.page=dest.group;
        if(dest.mark.w>0){
            nav.build();
            for(int i=0;i<int(nav.items.size());++i){
                auto const& item=nav.items[i];
                if(item.tab==dest.tab && item.target.x==dest.mark.x && item.target.y==dest.mark.y && item.target.w){
                    nav.marked=i;break;
                }
            }
        }
    }
    void backFromRuleJump(){
        auto& a=advanced;
        if(a.tab!=ruleReturnTab){if(!returnHome())a.backOne();return;}
        ruleReturnTab=-1;
        a.endSearch();a.resetSlots();a.page=ruleSavedGroup;
        a.tab=AdvancedPage::rulesTab;nav.marked=-1;still.invalidate();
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
        auto toggle=[&](Rect r,std::string name,bool on,glyph::Icon symbol,unsigned tint=0xb2e6c6){
            card(r);
            optionGlyph(symbol,map({r.x+5,r.y,8,r.h}),on?tint:0xa0adb8,rect);
            label(map({r.x+18,r.y,r.w-56,r.h}),name,ink,false,.94f,13);
            float switchY=r.y+std::floor((r.h-14)*.5f);
            rect(map({r.x+r.w-35,switchY,29,14}),on?(standalone?0x487d31:0x237456):0x16191f);
            rect(map({r.x+r.w-(on?20:34),switchY+1,13,12}),on?0xf0ffe6:0x9299a2);
        };
        rect(map({0,0,404,247}),standalone?0x111214:0x566372);
        rect(map({1,1,402,245}),standalone?0x2b2c30:0x141a22);
        rect(map({1,1,402,26}),standalone?0xe6e8eb:0x212c35);
        if(homePage>=0){
            // The modern dialog already has a category. Never draw the compact
            // panel's global tab strip over a page opened from that category.
            bool tools=a.tab==Page::toolsTab;
            if(tools)button(map(Page::favoritesButton),"收藏",a.favoritesOnly,.94f);
            if(a.tab==Page::effectsTab){
                rect(map(homeBack),still.hot(map(homeBack),pointer)?0x49565f:0x363b41);
                rect(map({12,15,10,2}),0xe6ffd7);
                for(int j=1;j<=4;++j){
                    rect(map({12.f+j,15.f-j,2,2}),0xe6ffd7);
                    rect(map({12.f+j,15.f+j,2,2}),0xe6ffd7);
                }
                label(map({34,4,230,19}),"连线与动画",standalone?0x313438u:0xaaf4ceu,false,1.04f);
            }else{
            label(map({tools?78.f:12.f,4,310,19}),a.tab==Page::rulesTab || a.tab==Page::tuneTab ||
                (a.tab==Page::colorTab && a.colorParent==Page::effectsTab)?"连线与动画":
                (a.tab==Page::villageTab || a.tab==Page::sightTab)?"高级内容":homeTitles[homePage],standalone?0x313438u:0xaaf4ceu,false,.96f);
            label(map({12,30,a.tab==Page::rulesTab?138.f:380.f,21}),detailTitle(a.tab),ink,false,1.12f);
            }
        }else{
            if(a.tab==Page::toolsTab)button(map(Page::favoritesButton),"收藏",a.favoritesOnly,.94f);
            else button(map(Navigator::entry),"全局搜索",a.tab==Page::navigatorTab,.9f);
            button(map(Page::appearanceEntry),"外观",a.tab==Page::appearanceTab || a.tab==Page::guideTab,.94f);
            button(map(Page::villageEntry),"边框设置",a.tab==Page::villageTab || a.tab==Page::rulesTab || a.tab==Page::sightTab,.92f);
            button(map(Page::diagnosticsEntry),"诊断与帮助",a.tab==Page::diagnosticsTab,.92f);
            button(map(Page::toolsButton),"功能扩展",a.tab==Page::toolsTab,.96f);
        }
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
        if(homePage<0)for(int i:Page::mainTabs)button(map(Page::section(i)),sections[i],i==a.tab ||
            (i==0 && (a.tab==Page::keyTab || a.tab==Page::focusTab || a.tab==Page::areaTab || a.tab==Page::hsaTab)) || (i==Page::flightTab && (a.tab==Page::hudTab || a.tab==Page::playbackTab)) || (i==Page::effectsTab && (a.tab==Page::colorTab || a.tab==Page::tuneTab)),.94f);
        std::string hint;
        auto adjustment=[&](int i){
            auto r=Page::tweak(i);
            constexpr char const* keys[]={"血条距离","血条上限","血条大小","提醒阈值","血条透明度"};
            constexpr glyph::Icon icons[]={glyph::Ruler,glyph::People,glyph::OverheadBar,glyph::Warn,glyph::Eye};
            card(r);
            optionGlyph(icons[i],map({r.x+5,r.y,8,r.h}),0xb2e6c6,rect);
            label(map({r.x+18,r.y,78,r.h}),keys[i],ink,false,.92f);
            button(map({r.x+99,r.y,20,r.h}),"-");
            button(map({r.x+167,r.y,20,r.h}),"+");
            int value=Page::parameter(draft.display.tools,i);
            label(map({r.x+119,r.y,48,r.h}),std::to_string(value)+(i>1?"%":""),0xc3f4b5);
        };
        if(a.tab==Page::navigatorTab)drawNav(rect,label,button,raw,hint);
        else if(a.tab==Page::appearanceTab || a.tab==Page::guideTab)
            drawPersonalization(rect,label,button,raw,hint);
        else if(a.tab==Page::diagnosticsTab)drawDiagnostics(rect,label,button,raw,hint);
        else if(a.tab==Page::sightTab)drawSightOptions(rect,label,button,raw,hint);
        else if(a.tab==Page::playbackTab){
            toggle(Page::focusCell(0),"录制容器与生物信息",l.playbackRecord,glyph::Boxes);
            toggle(Page::focusCell(1),"回放时显示预览",l.playbackPreview,glyph::Eye);
            rect(map({12,90,380,98}),standalone?0x353b41:0x202c35);
            label(map({20,97,362,19}),"Playback",ink,false,1.f);
            label(map({20,118,362,19}),"录制时先对准容器，等物品出现",soft,false,.93f);
            label(map({20,139,362,19}),"回放显示时间轴上最近一次记录的库存",soft,false,.93f);
            label(map({20,160,362,19}),"旧录像缺少记录时无法补回物品",soft,false,.93f);
            hint="需要启用 Playback 和容器预览";
        }
        else if(a.tab==Page::censusTab || a.tab==Page::speciesTab)drawCensus(rect,label,button,toggle,hint);
        else if(a.tab==Page::dropTab)drawDrops(rect,label,button,raw,hint);
        else if(a.tab==Page::areaTab){
            toggle(Page::focusCell(0),"容器库存",l.focus.areaItems,glyph::Boxes);
            toggle(Page::focusCell(1),"生物名称与数量",l.focus.areaMobs,glyph::People);
            toggle(Page::focusCell(2),"显示统计边界",l.focus.areaBox,glyph::Box);
            toggle(Page::focusCell(3),"地面掉落物",l.focus.areaDrops,glyph::Box);
            if(!a.categorized){
                button(map(Page::focusCell(4)),"生物检测");
                button(map(Page::focusCell(5)),"选择生物");
            }else{
                for(int i=0;i<3;++i)button(map(Page::surveyMode(i)),i==2?"两点框选":i?"5×5":"9×9",
                    i==2?l.focus.areaCorners:!l.focus.areaCorners && l.focus.areaSmall==bool(i),.88f);
                toggle(Page::focusCell(5),"联动生物检测",l.focus.areaLinked,glyph::People);
                button(map(Page::dropEntry),loc::text("掉落物筛选",l.language)+"  ·  "+
                    (l.dropFilter.all && !l.dropFilter.count()?loc::text("全部",l.language):
                     loc::text(l.dropFilter.all?"排除":"已选",l.language)+" "+std::to_string(l.dropFilter.count())),false,.94f);
                label(map(Page::focusCell(6)),"统计速率单位",ink,false,.95f);
                label(map({12,156,187,16}),"用下方统计键选区",soft,false,.9f);
                for(int i=0;i<3;++i)button(map(Page::rateMode(i)),i==0?"每秒":i==1?"每分钟":"每小时",l.focus.dropUnit==i,.91f);
            }
            if(!a.categorized){
                label(map({15,133,370,20}),"净增仅计算已开启的物品来源",soft,false,.94f);
                label(map({15,159,180,21}),"统计范围（五层）",ink,false,.94f);
                for(int i=0;i<2;++i)button(map(Page::farmSize(i)),i?"5×5":"9×9",l.focus.areaSmall==bool(i),.96f);
                raw(map({15,185,370,20}),loc::text("自动翻页",l.language)+"    "+shortcutAt(1).name()+" + "+shortcutAt(7).name()+" / "+shortcutAt(8).name(),soft,false,.94f);
            }
            hint=still.hot(map(Page::dropEntry),pointer)?"仅筛选地面掉落物，保留容器库存":
                l.focus.areaCorners?"用同一统计键选两角 · 最大 9×5×9":"对空按统计键以脚下为中心，再按结束";
        }
        else if(a.tab==Page::hsaTab){
            constexpr char const* names[]={"显示 HSA 生成点","显示结构边界","显示坐标列表","缩小到 3×3 区块",
                "女巫小屋","掠夺者前哨站","海底神殿","下界要塞","未识别结构","高亮西北角"};
            constexpr glyph::Icon icons[]={glyph::Sight,glyph::Box,glyph::List,glyph::Map,glyph::Brewing,
                glyph::House,glyph::Drop,glyph::Fire,glyph::Pin,glyph::Frame};
            constexpr char const* tips[]={"只读取附近已加载区块中的生成点","显示生成区域在各区块内的边界","准星优先，按住详情键查看列表","关闭时显示周围 5×5 区块",
                "女巫","掠夺者","守卫者","烈焰人、凋灵骷髅等","世界登记了点位，但未能确定建筑","淡黄色竖线标出生成格的西北角"};
            hint=l.focus.hsa && !l.focus.showHsa()?"请至少选择一类结构":"生成点不保证当前条件下会刷怪";
            for(int i=0;i<10;++i){
                auto cell=Page::focusCell(i);
                unsigned tint=i>=4 && i<=8?FocusOptions::hsaColors[(i-3)%5]:i==9?0xfff492:0xb2e6c6;
                toggle(cell,names[i],l.focus.*FocusOptions::fields[FocusOptions::hsaStart+i],icons[i],tint);
                if(map(cell).hit(pointer))hint=tips[i];
            }
            if(!a.categorized)raw(map({15,184,377,20}),loc::text("查看点位",l.language)+"  "+shortcutAt(1).name()+
                "      "+loc::text("翻页",l.language)+"  "+shortcutAt(1).name()+" + "+shortcutAt(7).name()+" / "+shortcutAt(8).name(),soft,false,.93f);
        }
        else if(a.tab==Page::rulesTab){
            constexpr auto& rows=Page::ruleNames;
            static_assert(std::size(rows)==OverlayRules::count);
            constexpr char const* heads[]={"指向时显示","锁定时显示","允许透视"};
            constexpr char const* groups[]={"基础与生物","村民与连线","范围与设备"};
            hint="全选只影响本页这一列";
            button(map(Page::conflictEntry),"撤销本次修改",a.ruleUndo.has_value(),.88f);
            button(map(Page::ruleReset),"重置透视",false,.9f);
            if(still.hot(map(Page::ruleReset),pointer))hint="恢复本页默认透视";
            auto lever=[&](Rect r,Page::Column state,bool master=false){
                bool all=state==Page::Column::On,partial=state==Page::Column::Partial;
                bool hover=still.hot(map(r),pointer);
                rect(map(r),hover?0x4d5c66u:master?(standalone?0x414850u:0x2e404bu):standalone?0x393c41u:0x212c35u);
                float x=r.x+26,y=r.y+1;
                rect(map({x,y,26,12}),partial?0x806333:all?(standalone?0x487d31:0x237456):0x16191f);
                rect(map({x+(partial?7.5f:all?14.f:1.f),y+1,11,10}),partial?0xffdb8f:all?0xf0ffe6:0x9299a2);
                if(partial)rect(map({x+10,y+5,6,2}),0x654d23);
            };
            rect(map({12,58,140,14}),standalone?0x414850u:0x2e404bu);
            label(map({16,58,130,14}),"全选",ink,false,.94f);
            for(int col=0;col<3;++col){
                auto state=a.columnState(l,col);
                label(map(Page::ruleHeader(col)),heads[col],ink,true,.92f);
                lever(Page::ruleMaster(col),state,true);
                if(still.hot(map(Page::ruleMaster(col)),pointer))hint=state==Page::Column::Partial?
                    "部分已开，左关右开":"左关右开，仅本页此列";
                for(int row=0;row<Page::ruleCount(a.rulesPage);++row){
                    int i=Page::ruleStart(a.rulesPage)+row;
                    auto k=OverlayKind(i);
                    auto r=Page::ruleCell(row,col);
                    if(!col){
                        auto box=ruleNameBox(row);
                        auto dest=ruleJump(k,l);
                        card(box);
                        label(map({16,r.y,117,r.h}),rows[i],ink,false,.88f);
                        raw(map({134,r.y,15,r.h}),">",dest.reason?0xffca73:0xabf1d4,true,.94f);
                        if(still.hot(map(box),pointer)){
                            auto reason=dest.reason;
                            if(!reason && !l.overlays.shown(k,1,l.focus))reason="锁定时隐藏";
                            if(!reason && k!=OverlayKind::Survey && !l.overlays.shown(k,0,l.focus))reason="未锁定时隐藏";
                            hint=reason?loc::text(reason,l.language)+"  >  ":"";
                            hint+=loc::text(dest.title,l.language);
                        }
                    }
                    if(still.hot(map(r),pointer)){
                        auto dest=ruleJump(k,l);
                        if(dest.reason)hint=dest.reason;
                        else if(col==2)hint="透视只影响标记，不改变选取和读取";
                        else if(!l.overlays.shown(k,col,l.focus))hint=col?"锁定时隐藏":"未锁定时隐藏";
                    }
                    if(k==OverlayKind::Dust && !col && still.hot(map(ruleNameBox(row)),pointer) && l.focus.special)
                        hint="特殊锁定红石粉，查看分段和中继延迟";
                    if(k==OverlayKind::Survey && !col){
                        label(map(r),"-",soft);
                        if(map(r).hit(pointer))hint="开始统计后显示范围";
                        continue;
                    }
                    lever(r,l.overlays.shown(k,col,l.focus)?Page::Column::On:Page::Column::Off);
                }
            }
            for(int i=0;i<3;++i)button(map(Page::rulePage(i)),groups[i],i==a.rulesPage,.86f);
        }
        else if(a.tab==Page::focusTab){
            constexpr char const* titles[]={"对准时框选","锁定时框选","特殊锁定","隐藏原版方块框","漏斗物品流向","固定村庄信息","标出成熟作物","只看同种作物"};
            constexpr glyph::Icon icons[]={glyph::Eye,glyph::Box,glyph::Pin,glyph::Boxes,glyph::Wrench,glyph::People,glyph::Box,glyph::Eye};
            for(int i=0;i<8;++i)toggle(Page::focusCell(i),titles[i],l.focus.*FocusOptions::fields[i],icons[i]);
            toggle(Page::focusCell(8),"特殊锁定同步固定预览",l.focus.linkPreview,glyph::Pin);
            for(int i=0;i<2;++i)button(map(Page::farmSize(i)),i?"作物 5×5":"作物 9×9",l.tools.farmRange==i,.96f);
            if(!a.categorized)button(map(Page::focusRules),"显示与透视",false,.95f);

            hint=loc::text("固定预览",l.language)+"  "+shortcutAt(2).name()+
                "       "+loc::text("特殊锁定",l.language)+"  "+shortcutAt(9).name();
            if(!a.categorized && map(Page::focusRules).hit(pointer))hint="透视只影响标记，不改变选取和读取";
            constexpr char const* tips[]={"对准时显示目标框和连线","固定预览和特殊锁定共用此开关","沿用固定村民的按键，可在统一按键设置修改",
                "仅隐藏可预览方块的原版选框","特殊锁定漏斗后沿出口追踪路线","固定村民后显示人数和村庄中心",
                "特殊锁定作物或耕地后标出成熟作物","对准耕地时统计范围内所有作物"};
            for(int i=0;i<8;++i)if(map(Page::focusCell(i)).hit(pointer))hint=tips[i];
        }
        else if(a.tab==Page::keyTab)drawShortcuts(rect,label,button,hint);
        else if(a.tab==Page::villageTab)drawVillageOptions(rect,label,button,raw,hint);
        else if(a.tab==Page::barsTab){
            auto const& t=l.tools;
            toggle(Page::barsSwitch,"生物头顶血条",t.on(55),glyph::OverheadBar);
            toggle(Page::avoidSwitch,"血条防重叠",t.barAvoid,glyph::Boxes);
            toggle(Page::injuredSwitch,"仅显示受伤生物",t.barInjuredOnly,glyph::Heart);
            constexpr char const* modes[]={"头顶优先","仅头顶","两处显示"};
            for(int i=0;i<3;++i)button(map(Page::displayMode(i)),modes[i],t.barMode==i,.93f);
            for(int i=0;i<3;++i)adjustment(i);
            // Show the draft, never query entities while the player is in settings.
            rect(map({205,114,187,73}),standalone?0x353b41:0x202c35);
            label(map({211,115,175,14}),"预览示例",soft,true,.85f);
            bool overhead=t.on(55) && t.barGroups;
            auto sample=[&](float x,float y,float scale,int hue){
                rect(map({x-16*scale,y,32*scale,5*scale}),0x241b20);
                rect(map({x-15*scale,y+scale,30*scale,3*scale}),0x583940);
                rect(map({x-15*scale,y+scale,24*scale,3*scale}),t.barColors[hue]);
                rect(map({x-15*scale,y+scale,24*scale,scale}),t.barShine[hue]);
            };
            if(overhead)sample(298,131,t.barScale/100.f*1.35f,t.tint(.8f));
            optionGlyph(glyph::People,map({290,147,16,16}),0xffcf86,rect);
            if(t.previewHealth(l.filters.allows("mob_health"),false,overhead)){
                rect(map({242,166,112,18}),0x121a20);
                optionGlyph(glyph::Heart,map({246,166,8,18}),0xff7161,rect);
                sample(279,172,1.2f,0);
                label(map({302,166,49,18}),"16 / 20",ink,true,.83f);
            }
            button(map(Page::barStyleEntry),"分类与外观",false,.85f);
            hint=!t.barGroups?"未选中任何生物类别":!overhead?"开启头顶血条后应用以上设置":t.barMode==0?"头顶不可见时按原设置显示框内血量":
                 t.barMode==1?"开启时仅在头顶显示血条":"框内血量还需开启生物血条";
        }else if(a.tab==Page::barStyleTab){
            constexpr glyph::Icon icons[]={glyph::Skull,glyph::Paw,glyph::People,glyph::Crown,
                glyph::Number,glyph::Tag,glyph::Pulse,glyph::OverheadBar};
            auto const& t=l.tools;
            for(int i=0;i<8;++i)toggle(Page::barChoice(i),Page::barTitles[i],
                ((i<4?t.barGroups:t.barFeatures)&(1<<(i%4)))!=0,icons[i]);
            adjustment(4);
            if(homePage<0)toggle(Page::priorityEntry,"优先显示血量",t.preferPreviewHealth,glyph::Heart);
            label(map(Page::barChoice(9)),"血条颜色",ink,true,.92f);
            for(int i=0;i<6;++i){
                auto r=Page::barPaint(i);
                button(map(r),i==5?"随血量":"",i==t.barTint,.86f);
                if(i<5){
                    rect(map({r.x+8,r.y+6,44,10}),0x241b20);
                    rect(map({r.x+9,r.y+7,42,8}),t.barColors[i]);
                    rect(map({r.x+9,r.y+7,42,2}),t.barShine[i]);
                }
            }
            hint=t.barGroups?"特殊生物包括末影龙、凋灵、监守者和远古守卫者":"未选中任何生物类别";
        }else if(a.tab==Page::mobInfoTab){
            constexpr glyph::Icon icons[]={glyph::Swap,glyph::Paw,glyph::Chart,glyph::Wrench,
                glyph::Hourglass,glyph::Gone,glyph::Armor,glyph::Heart};
            if(!a.categorized)button(map(Page::barChoice(7)),"血条详细设置",false,.92f);
            for(int i=0;i<7;++i)toggle(Page::barChoice(i),Page::mobTitles[i],
                i==6?l.tools.on(28):i==5?l.filters.allows("mob_retention",true):
                (l.tools.mobInfo&(1<<i))!=0,icons[i]);
            rect(map({12,165,380,47}),standalone?0x353b41:0x202c35);
            label(map({20,168,364,18}),"这些选项也适用于关闭头顶血条时的预览框",ink,false,.9f);
            label(map({20,188,364,18}),"仅显示已同步的数据，未同步时不推算冷却时间",soft,false,.9f);
            hint="仅显示已同步的数据，未同步时不推算冷却时间";
        }else if(a.tab==Page::toolsTab){
            auto const& t=l.tools;
            button(map(Page::prev),"<");button(map(Page::next),">");
            auto title=a.query.empty()?std::to_string(a.page+1)+"/"+std::to_string(a.groupCount())+"  "+loc::text(Page::groups[a.page],l.language):
                       std::to_string(a.resultPage+1)+"/"+std::to_string(a.pages())+"  "+std::to_string(a.matches)+"  匹配结果";
            button(map(Page::groupButton),a.choosingGroup?"选择分类":title+"  v",a.choosingGroup,.89f);
            auto field=Page::searchBox;
            rect(map(field),a.typing?0x265747:0x161e26);
            rect(map({field.x,field.y+17,field.w,2}),a.typing?0x98e6b2:0x65747c);
            optionGlyph(glyph::Sight,map({field.x+4,field.y,8,field.h}),0xb2e6c6,rect);
            Rect queryBox=map({field.x+15,field.y,field.w-18,field.h});
            if(a.favoritesOnly)label(queryBox,"我的收藏",0xffda83,false,.93f);
            else if(a.query.empty())label(queryBox,a.typing?"拼音 / Ctrl+V":"搜索扩展  Ctrl+F",soft,false,.88f);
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
                for(int i=0;i<a.groupCount();++i)button(map(Page::groupItem(i)),Page::groups[i],i==a.page,.95f);
                hint=a.categorized?"点击分类直接前往":"点击分类直接前往，或按 Ctrl+1–0";
            }else if(a.onGroup(8) || a.onGroup(9)){
                bool area=a.page==8;
                button(map(Page::shortcut(0)),area?"范围统计":"灵魂出窍",false,.96f);
                button(map(Page::shortcut(1)),area?"结构生成点 HSA":"Playback",false,.96f);
                button(map(Page::shortcut(2)),area?"框选与锁定":"镜头显示",false,.96f);
                if(area)button(map(Page::shortcut(3)),"显示与透视",false,.96f);
                else label(map(Page::shortcut(3)),loc::text("内置开关键",l.language)+"  "+keyCaption(4),ink,true,.94f);
                label(map({15,157,372,20}),area?"用统计键选中心，上下各两格":"录制时先对准容器，等物品出现",ink,false,.94f);
                hint=area?"范围统计按方块计算，HSA 按区块计算":"需要启用 Playback 和容器预览";
            }else{
                std::string_view contextual;
                a.visible([&](int i,Rect r){
                    int id=Page::toolIds[i];bool on=Page::toolOn(l,id),starred=l.appearance.favorite(id);
                    auto star=map(Page::starBox(r)),reset=map(Page::resetBox(r));
                    bool canReset=Page::canReset(l,id);
                    bool overStar=still.hot(star,pointer),overReset=canReset && still.hot(reset,pointer);
                    auto dependency=Page::dependency(id,l);
                    card(r);
                    objects.drawStar(star,starred,[&](Rect b){rect(b,starred?0xffcc51:overStar?0xffedbb:0x9cabb6);});
                    optionGlyph(glyph::tools[i],map({r.x+19,r.y,8,r.h}),on?0xb2e6c6:0xa0adb8,rect);
                    label(map({r.x+31,r.y,r.w-(canReset?88:71),r.h}),Page::functions[i],on && !dependency.empty()?0xffce8b:ink,false,.91f);
                    if(canReset)optionGlyph(glyph::Refresh,map({r.x+r.w-51,r.y,8,r.h}),overReset?0xffdf89:0x9eb6bf,rect);
                    float y=r.y+std::floor((r.h-14)*.5f);
                    rect(map({r.x+r.w-35,y,29,14}),on?(standalone?0x487d31:0x237456):0x16191f);
                    rect(map({r.x+r.w-(on?20:34),y+1,13,12}),on?0xf0ffe6:0x9299a2);
                    if(overStar)contextual=starred?"取消收藏":"加入收藏";
                    else if(overReset)contextual="恢复此项";
                    else if(still.hot(map(r),pointer))contextual=dependency;
                });
                if(a.onGroup(0))adjustment(3);
                if(!a.categorized && a.onGroup(3)){
                    button(map(Page::barsShortcut),"边框设置",false,.92f);
                }
                if(!a.categorized && a.onGroup(5))button(map(Page::mobInfoShortcut),"布局与动画微调",false,.92f);
                if(!a.categorized && a.onGroup(6))button(map(Page::mobInfoShortcut),"诊断与帮助",false,.92f);
                if(!a.categorized && a.onGroup(7)){
                    button(map(Page::barsShortcut),"血条详细设置",false,.92f);
                    button(map(Page::mobInfoShortcut),"生物信息",false,.92f);
                }
                if(!a.query.empty() && !a.matches)label(map({14,122,374,24}),a.favoritesOnly?"点扩展左侧的星标即可收藏":"未找到匹配的扩展",soft);
                hint=(a.typing || !a.query.empty())?"可输入拼音或英文，Ctrl+V 粘贴中文，Esc 清空":
                     a.page==1?loc::text("追踪漏斗",l.language)+"  "+keyCaption(5):"点击页名切换分类，滚轮翻页";
                if(a.favoritesOnly)hint="点扩展左侧的星标即可收藏";
                if(!contextual.empty())hint=contextual;
            }
        }else if(a.tab==Page::tuneTab){
                auto const& t=l.tools;
                label(map({12,59,380,20}),"布局与动画微调",ink,true,.96f);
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
                hint=!t.on(42)?"请先开启分类布局":!l.transition?"请先开启动画":!t.on(43)?"请先开启自定动画时间":"滚轮调数值，点击左右两侧减加";
        }else if(a.tab==0){
            constexpr char const* modes[]={"原版格子","隐藏空格","物品统计"};
            for(int i=0;i<3;++i)button(map(Page::mode(i)),modes[i],l.viewMode==i,.95f);
            toggle(Page::toggle(0),"容量与信号条",l.capacity,glyph::Chart);
            toggle(Page::toggle(1),"装置详情",l.machineDetails,glyph::Wrench);
            toggle(Page::toggle(2),"性能监视",l.diagnostics,glyph::Pulse);
            button(map(Page::barsEntry),"血条详细设置",false,.95f);
            button(map(Page::mobInfoEntry),"生物信息",false,.95f);
            optionGlyph(glyph::Pin,map({15,174,7,20}),0xb1cedd,rect);
            label(map({26,174,73,20}),"固定预览",ink,false,.95f,12);
            button(map(Page::pin),a.listenPin?"请按单键":Shortcut{l.pinKey,0}.name(),a.listenPin,.93f);
            button(map(Page::unbind),"x");
            label(map(Page::keysEntry),loc::text("详情键",l.language)+"  "+keyCaption(1),ink,true,.94f);
            auto check=pinStatus(l.pinKey);
            std::string info=a.listenPin?"退格清除 · Esc 取消录入":check.message.empty()?"点击键名改绑，点击 x 清除":check.message;
            if(!a.message.empty())info=a.message;
            button(map(Page::focusEntry),"框选与锁定",false,.95f);
            button(map(Page::areaEntry),"范围统计",false,.95f);
            button(map(Page::hsaEntry),"结构生成点 HSA",l.focus.showHsa(),.95f);
            button(map(Page::homeRules),"显示与透视",false,.93f);
            button(map(Page::homeCensus),"生物检测",false,.83f);
            hint=l.viewMode==0?"保留原始格子顺序":l.viewMode==1?"收起空格，仅显示有物品的格子":"按物品汇总数量";
            if(still.hot(map(Page::areaEntry),pointer))hint="用统计键选中心，上下各两格";
            if(still.hot(map(Page::hsaEntry),pointer))hint="只读取附近已加载区块中的生成点";
            if(a.listenPin || check.blocked || !a.message.empty() || still.hot(map(Page::pin),pointer))hint=info;
            else if(l.pinKey==9)hint="Tab 可能与玩家列表或叠加层冲突";
        } else if(a.tab==1){
            if(!a.categorized)toggle(Page::row(0),"镜头独立布局",l.cameraSeparate,glyph::Layout);
            else label(map(Page::row(0)),loc::text("内置开关键",l.language)+"  "+keyCaption(4),ink,false,.95f);
            toggle(Page::row(5),"镜头提示",l.cameraLabel,glyph::Camera);
            toggle(Page::row(6),"方块描边",l.outlineEnabled,glyph::Box);
            toggle(Page::row(7),"仅已开启的预览对象",l.outlineOnlyKnown,glyph::Eye);
            constexpr char const* names[]={"水平位置","垂直位置","格子大小","距离（格）","线宽","不透明度"};
            int i=0;
            for(auto field:Page::fields){
                if(!a.categorized || i>=3)numeric(field,names[i]);
                ++i;
            }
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
            auto const& groups=Preferences::frameGroups;
            for(int i=0;i<int(std::size(groups));++i)button(map(Page::colorGroupTab(i)),groups[i].label,i==a.colorGroup,.82f);
            for(int index=Preferences::frameGroups[a.colorGroup].begin;index<Preferences::frameGroups[a.colorGroup].end;++index){
                int row=index-Preferences::frameGroups[a.colorGroup].begin;
                auto bounds=Page::colorRow(row);
                card(bounds);
                static_assert(std::size(glyph::links)==Preferences::linkCount);
                optionGlyph(glyph::links[row],map({16,bounds.y,7,bounds.h}),0xb1cedd,rect);
                label(map({27,bounds.y,92,bounds.h}),Preferences::frameLabels[index],ink,false,.91f,12);
                rect(map({120,bounds.y+3,15,12}),l.frameColor(index));
                for(int j=0;j<int(std::size(Page::links));++j){
                    auto r=Page::swatch(row,j);
                    bool selected=l.frameColor(index)==Page::links[j];
                    rect(map(r),selected?0xf7fff7u:still.hot(map(r),pointer)?0xbad0e4u:0x15191fu);
                    rect(map({r.x+2,r.y+2,r.w-4,r.h-4}),Page::links[j]);
                    if(selected)rect(map({r.x+4,r.y+r.h,r.w-8,2}),0xa2e175);
                }
            }
            if(a.colorGroup==4 || a.colorGroup==5){
                label(map({12,196,380,18}),"点作物名称输入色号，点右侧色块快速选色。",soft,true,.87f);
            }
            button(map(Page::resetColors),"重置本组");
            hint=a.colorGroup==4 || a.colorGroup==5?"默认跟随成熟作物通用色":a.colorGroup==2?"小麦等可在作物页单独调色":"点左侧名称自定义色号";
        }else if(a.tab==Page::effectsTab && a.categorized){
            auto colors=Page::fxColors;
            card(colors);
            label(map({colors.x+5,colors.y,69,colors.h}),"颜色设置",ink,false,.92f);
            for(int i=0;i<Preferences::linkCount;++i){
                auto x=colors.x+76+14*i;
                rect(map({x,colors.y+4,13,14}),0x11191f);
                rect(map({x+1,colors.y+5,11,12}),l.linkColor(i));
            }
            raw(map({colors.x+175,colors.y,11,colors.h}),">",0xb5e7db,true,.94f);
            card(Page::fxRules);
            optionGlyph(glyph::Sight,map({211,31,8,22}),0xb8cddb,rect);
            label(map({225,31,148,22}),"边框显示与透视",ink,false,.96f);
            raw(map({376,31,14,22}),">",0xb5e7db,true,.94f);
            rect(map({12,56,380,1}),0x51606c);
            toggle(Page::tracking,"村民连线",l.villageLine,glyph::Link);
            toggle(Page::fxHeart,"嘎枝与嘎枝之心连线",l.creakingLine,glyph::Link);
            auto style=l.village.style;
            int width=storedLinkWidth(l.villageWidth);
            auto sample=Page::fxSample;
            rect(map(sample),still.hot(map(sample),pointer)?0x374951:0x18212a);
            auto line=[&](float x,unsigned tint){
                float t=linkWeight(width).line;
                if(style==1){for(int i=0;i<5;++i)rect(map({x+13*i,96-t/2,9,t}),tint);}
                else if(style==2){for(float dy:{-1.f,1.f})rect(map({x,96+dy*(1+t*.5f)-t*.5f,61,t}),tint);}
                else rect(map({x,96-t/2,61,t}),tint);
            };
            for(int i=0;i<2;++i){
                float x=211.f+92*i;
                rect(map({x,92,8,8}),l.linkColor(i?5:0));
                line(x+10,l.linkColor(i?6:2));
                rect(map({x+73,92,8,8}),l.linkColor(i?6:4));
            }
            for(int i=0;i<3;++i)button(map(Page::fxStyle(i)),std::string(village::controls[10+i].get(l.language)),style==i,.92f);
            label(map({205,111,52,20}),"连线粗细",ink,true,.88f);
            for(int i=0;i<linkWidthCount;++i){
                auto r=Page::fxStroke(i);
                button(map(r),"",width==i+1);
                auto tint=standalone && width!=i+1?0x253d45u:0xdffff0u;
                raw(map({r.x+1,r.y,12,r.h}),std::to_string(i+1),tint,true,.86f);
                rect(map({r.x+14,r.y+10.f-(i+1)*.5f,15,1.f+i}),tint);
            }
            toggle(Page::fxAnimation,"启用动画",l.transition!=0,glyph::Play);
            for(int i=0;i<2;++i)button(map(Page::fxMotion(i)),i?"柔和":"快速",l.transition==i+1,.96f);
            toggle(Page::fxCustom,"自定动画时间",l.tools.on(43),glyph::Play);
            button(map(Page::fxLayout),"布局与动画微调",false,.92f);
            constexpr char const* times[]={"入场缩放","变形","过渡保留"};
            for(int i=0;i<3;++i){
                auto r=Page::fxTime(i);card(r);
                label(map({r.x+3,r.y,49,r.h}),times[i],ink,false,.82f);
                label(map({r.x+52,r.y,68,r.h}),std::to_string(l.tools.times[i])+" ms",l.tools.on(43) && l.transition?0xbbefcb:soft,true,.92f);
                float maxTime=i==2?240.f:500.f;
                rect(map({r.x+2,r.y+20,120,1}),0x18212a);
                if(l.tools.times[i])rect(map({r.x+2,r.y+20,120*l.tools.times[i]/maxTime,1}),0x80deba);
            }
            hint="点击色块调色，滚轮调整线宽和时长";
            if(!a.message.empty())hint=a.message;
        }else if(a.tab==Page::effectsTab){
            toggle(Page::tracking,"村民连线",l.villageLine,glyph::Link);
            if(!a.categorized)button(map(Page::sightEntry),"边框与连线外观",false,.94f);

            button(map(Page::tuneEntry),"布局与动画微调",false,.94f);
            if(!a.categorized)button(map(Page::colorPage),"颜色设置");
            else label(map(Page::colorPage),"颜色设置",soft,false,.94f);
            for(int j=0;j<Preferences::linkCount;++j)rect(map({210.f+j*27,90,24,18}),l.linkColor(j));
            toggle(Page::heartLink,"嘎枝与嘎枝之心连线",l.creakingLine,glyph::Link);
            rect(map({210,117,187,20}),0x1a2028);
            // Mirror the selected line style in both samples, even at small UI scales.
            auto stroke=linkWeight(l.villageWidth).line;
            auto sampleLine=[&](float x,float length,unsigned tint){
                auto line=map({x,127.f-stroke*.5f,length,stroke});
                if(line.h<1.f){line.y=std::floor(line.y+line.h*.5f);line.h=1.f;}
                if(l.village.style==1 && line.w>=6.f){
                    auto span=line.w/8.f;
                    for(int k=0;k<3;++k)rect({line.x+3*k*span,line.y,span*2,line.h},tint);
                }else if(l.village.style==2){
                    auto half=std::max(1.f,line.h*.65f);
                    auto center=line.y+line.h*.5f;
                    rect({line.x,center-half-1,line.w,half},tint);
                    rect({line.x,center+1,line.w,half},tint);
                }else rect(line,tint);
            };
            if(l.villageLine)
                for(int j=0;j<5;++j)sampleLine(210.f+j*27,24,l.linkColor(j));
            if(l.creakingLine){
                auto sampleBox=[&](float x,unsigned tint){
                    rect(map({x,122,10,10}),tint);
                    rect(map({x+2,124,6,6}),0x1a2028);
                };
                sampleLine(357,23,l.heartColor);
                if(l.village.residentBox)sampleBox(347,l.creakingColor);
                sampleBox(380,l.heartColor);
            }
            toggle(Page::animations,"启用动画",l.transition!=0,glyph::Play);
            if(l.transition){
                for(int i=1;i<=2;++i)button(map(Page::transition(i)),i==1?"快速":"柔和",l.transition==i,.96f);
            }else label(map({210,148,180,22}),"直接显示，不播放动画",soft,false,.92f);
            if(!a.categorized)optionGlyph(glyph::Key,map({15,185,7,20}),0xb1cedd,rect);
            if(!a.categorized)label(map({26,185,69,20}),"连线开关键",ink,false,.93f,12);
            if(homePage<0)button(map(Page::linkKey),a.listenLink?"按键或侧键":Shortcut{l.villageKey,0}.name(),a.listenLink,.93f);
            if(homePage<0)button(map(Page::linkClear),"清除");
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
            if(!a.categorized)optionGlyph(glyph::Key,map({15,105,7,20}),0xb1cedd,rect);
            if(!a.categorized)label(map({26,105,74,20}),"内置开关键",ink,false,.94f,12);
            if(homePage<0)button(map(Page::flightBind),a.listenFlight?"按键或侧键":Shortcut{l.flightKey,0}.name(),a.listenFlight,.93f);
            if(homePage<0)button(map(Page::flightClear),"x");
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
            if(homePage>=0 && builtIn && !a.listenFlight && !check.blocked && l.flightKey)info="点击键名改绑，退格清除";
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
                if(!a.deleting){drawChanges(rect,label,button,raw);return;}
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
            int summary=-1;
            for(int i=0;i<4;++i){
                auto r=Page::slot(i),edit=Page::pencil(i);
                if(!busy && a.slotsReady && files.filled(i) && still.hot(map(r),pointer))summary=i;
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
            hint=summary>=0?files.summary(summary):busy?"请在系统窗口中完成操作":
                !a.message.empty()?a.message:l.tools.on(44)?"按 1–4 载入，点铅笔改名":"点已保存的卡片载入，点铅笔改名";
        }
        if(a.categorized && a.tab!=Page::keyTab)showLocalKeys(rect,label,hint);
        if(nav.marked>=0 && nav.items[nav.marked].tab==a.tab){
            auto mark=nav.items[nav.marked].target;
            if(mark.w>0)rect(map({mark.x-2,mark.y,2,mark.h}),0xffd36e);
        }
        if(a.tab==Page::flightTab || a.tab==Page::hudTab){
            button(map(Page::cameraHUD),"镜头显示",a.tab==Page::hudTab);
            if(!a.categorized && a.tab==Page::flightTab)button(map(Page::playbackEntry),"Playback",false,.93f);
            label(map({a.tab==Page::flightTab?205.f:110.f,217,a.tab==Page::flightTab?96.f:191.f,20}),hint,soft,false,.86f);
        }else if(a.tab==Page::toolsTab){
            if(a.query.empty() && !a.choosingGroup && a.page<8)button(map(Page::resetCategory),"恢复本类",false,.88f);
            button(map(Page::undoButton),"撤销",!a.history.empty(),.88f);
            label(map({135,217,167,20}),a.message.empty()?hint:a.message,soft,false,.84f);
        }else if(a.tab==Page::rulesTab){
            label(map({154,4,238,19}),hint,standalone?0x313438u:soft,true,.86f);
        }
        else if(a.tab==Page::keyTab || a.tab==Page::tuneTab){
            button(map(Page::conflictEntry),a.tab==Page::keyTab?"恢复跟随固定键":"撤销",false,.92f);
            label(map({156,217,145,20}),hint,soft,false,.84f);
        }else if(a.tab==Page::colorTab)label(map({109,217,191,20}),hint,soft,true,.86f);
        else label(map({14,217,285,20}),hint,soft,false,.9f);
        button(map(Page::back),(homePage>=0 || a.tab==Page::censusTab || a.tab==Page::speciesTab || a.tab==ruleReturnTab || a.tab==Page::navigatorTab || a.tab==Page::tuneTab || a.tab==Page::playbackTab || a.tab==Page::sightTab || (a.tab==Page::flightTab && a.flightParent>=0) || a.tab==Page::rulesTab || a.tab==Page::hsaTab || a.tab==Page::areaTab || a.tab==Page::focusTab || a.tab==Page::keyTab || a.tab==Page::guideTab || a.tab==Page::hudTab || a.tab==Page::colorTab || a.tab==Page::barStyleTab || a.isMobPage())?"返回上一级":"返回设置",true);
    }
    void editLinkTime(int i,int delta){
        auto& l=draft.display;
        if(!l.transition)l.toggleAnimation();
        if(!l.tools.on(43))l.tools.flip(43);
        advanced.tune(l.tools,i*2+1,delta);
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
        if(a.categorized && a.tab==Page::effectsTab){
            if(press(homeBack)){backFromRuleJump();return;}
            if(press(Page::fxReset)){resetHomePage(3);still.invalidate();return;}
            if(press(Page::fxUndo)){undoDraft();still.invalidate();return;}
            if(press(Page::fxRules)){a.rulesParent=Page::effectsTab;a.rulesPage=0;a.tab=Page::rulesTab;ruleReturnTab=-1;return;}
            if(press(Page::fxColors) || press(Page::fxSample)){a.colorParent=Page::effectsTab;a.tab=Page::colorTab;return;}
        }
        if(a.categorized && a.tab==Page::areaTab && press(Page::dropEntry)){
            dropList.open(l);a.tab=Page::dropTab;still.invalidate();return;
        }
        if(homePage>=0 && p.y<55 && !(a.tab==Page::hsaTab && Page::hsaBinding.hit(p)) &&
           !(a.tab==Page::toolsTab && Page::favoritesButton.hit(p)))return;
        if(a.tab==Page::filesTab && a.overwrite>=0){
            if(!a.deleting && diffPages()>1){
                if(press(Navigator::diffPrev)){turnDiff(-1);return;}
                if(press(Navigator::diffNext)){turnDiff(1);return;}
            }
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
                requestClick();a.resetSlots();a.overwrite=first;prepareDiff(first);
                return;
            }
            // An explicit navigation or export immediately after a single
            // click uses the loaded slot. A different card starts afresh.
            bool card=false;
            for(int i=0;i<4;++i)card|=Page::slot(i).hit(p);
            if(card && Clock::now()<a.slotDue)a.pendingSlot=-1;
            else settleSlot(a.slotDue);
        }
        a.recording=-1;a.listenLink=a.listenPin=a.listenFlight=false;a.message.clear();
        localKeys([&](int i,Rect box){if(press(box))listenForKey(i);});
        if(a.recording>=0)return;
        recordNav(p);
        if(a.tab!=ruleReturnTab || p.y<55)ruleReturnTab=-1;
        if(a.tab!=Page::rulesTab)a.ruleUndo.reset();
        if(homePage<0 && a.tab!=Page::toolsTab && press(Navigator::entry)){openNav();return;}
        if(press(Page::back)){if(a.tab==Page::navigatorTab){if(!returnHome())a.tab=nav.from;}else backFromRuleJump();return;}
        if(a.tab==Page::flightTab && press(Page::cameraHUD)){a.tab=Page::hudTab;return;}
        if(press(Page::appearanceEntry)){a.resetSlots();a.endSearch();a.tab=Page::appearanceTab;return;}
        if(press(Page::diagnosticsEntry)){a.resetSlots();a.endSearch();a.tab=Page::diagnosticsTab;return;}
        if(press(Page::villageEntry)){a.resetSlots();a.endSearch();a.tab=Page::villageTab;return;}
        if(press(Page::toolsButton)){a.resetSlots();a.endSearch();a.tab=Page::toolsTab;return;}
        if((a.tab==0 && press(Page::barsEntry)) || (!a.categorized && a.onGroup(7) && press(Page::barsShortcut))){
            a.mobParent=a.tab;a.typing=false;a.tab=Page::barsTab;return;
        }
        if((a.tab==0 && press(Page::mobInfoEntry)) || (!a.categorized && a.onGroup(7) && press(Page::mobInfoShortcut))){
            a.mobParent=a.tab;a.typing=false;a.tab=Page::mobInfoTab;return;
        }
        if(int i=a.tweakAt(p);i>=0){
            auto r=Page::tweak(i);
            if(p.x>=r.x+167 || (p.x>=r.x+99 && p.x<r.x+119)){
                requestClick(true);
                if(a.tab==Page::toolsTab)a.remember(l,MenuAppearance::star(7));
                a.nudge(l.tools,i,(p.x>=r.x+167?1:-1)*((heldModifiers()&2)?5:1));
            }
            return;
        }
        if(homePage<0)for(int i:Page::mainTabs)if(press(Page::section(i))){
            a.resetSlots();a.endSearch();a.tab=i;a.flightParent=-1;
            if(i==Page::filesTab){
                a.selectedSlot=-1;
                a.slotsReady=files.open(reader.file);
                if(!a.slotsReady)a.message="无法读取设置卡";
            }
            return;
        }
        switch(a.tab){
        case Page::navigatorTab:navClick(p);return;
        case Page::appearanceTab:case Page::guideTab:clickPersonalization(p,0);return;
        case Page::diagnosticsTab:clickDiagnostics(p,0);return;
        case Page::sightTab:clickSightOptions(p);return;
        case Page::playbackTab:
            if(press(Page::focusCell(0)))l.playbackRecord=!l.playbackRecord;
            if(press(Page::focusCell(1)))l.playbackPreview=!l.playbackPreview;
            return;
        case Page::tuneTab:
            if(press(Page::conflictEntry)){a.undo(l);return;}
            for(int i=0;i<4;++i)if(press(Page::toolCategory(i)))a.category=i;
            for(int i=0;i<6;++i){
                auto r=Page::adjust(i);
                if(press(r)){a.remember(l,0,true);a.tune(l.tools,i,p.x<r.x+130?-1:1);}
            }
            return;
        case Page::dropTab:clickDrops(p);return;
        case Page::censusTab:case Page::speciesTab:clickCensus(p,0);return;
        case Page::areaTab:
            if(press(Page::focusCell(0)))l.focus.areaItems=!l.focus.areaItems;
            if(press(Page::focusCell(1)))l.focus.areaMobs=!l.focus.areaMobs;
            if(press(Page::focusCell(2)))l.focus.areaBox=!l.focus.areaBox;
            if(press(Page::focusCell(3)))l.focus.areaDrops=!l.focus.areaDrops;
            if(a.categorized){
                for(int i=0;i<3;++i){
                    if(press(Page::surveyMode(i))){
                        l.focus.areaCorners=i==2;
                        if(i<2)l.focus.areaSmall=i==1;
                        else l.focus.areaBox=true;
                    }
                    if(press(Page::rateMode(i)))l.focus.dropUnit=i;
                }
                if(press(Page::focusCell(5)))l.focus.areaLinked=!l.focus.areaLinked;
                still.invalidate();return;
            }
            if(!a.categorized && press(Page::focusCell(4)))a.tab=Page::censusTab;
            if(!a.categorized && press(Page::focusCell(5)))a.tab=Page::speciesTab;
            for(int i=0;i<2;++i)if(press(Page::farmSize(i)))l.focus.areaSmall=bool(i);
            still.invalidate();return;
        case Page::hsaTab:
            for(int i=0;i<10;++i)if(press(Page::focusCell(i))){
                auto& value=l.focus.*FocusOptions::fields[FocusOptions::hsaStart+i];
                value=!value;still.invalidate();return;
            }
            return;
        case Page::rulesTab:{
            for(int row=0;row<Page::ruleCount(a.rulesPage);++row)if(press(ruleNameBox(row))){
                openRuleJump(OverlayKind(Page::ruleStart(a.rulesPage)+row));return;
            }
            auto& rules=l.overlays;
            auto before=[&]{a.ruleUndo=Page::RuleUndo{rules,l.focus.aim,l.focus.locked};};
            if(press(Page::conflictEntry)){
                if(a.ruleUndo){
                    rules=a.ruleUndo->rules;l.focus.aim=a.ruleUndo->aim;l.focus.locked=a.ruleUndo->locked;
                    a.ruleUndo.reset();
                }
                still.invalidate();return;
            }
            if(press(Page::ruleReset)){
                before();
                for(int j=0;j<Page::ruleCount(a.rulesPage);++j){
                    auto k=OverlayKind(Page::ruleStart(a.rulesPage)+j);rules.set(k,2,OverlayRules{}.get(k,2));
                }
                still.invalidate();return;
            }
            for(int i=0;i<3;++i)if(press(Page::rulePage(i))){
                a.rulesPage=i;still.invalidate();return;
            }
            for(int col=0;col<3;++col){
                if(press(Page::ruleMaster(col))){
                    before();
                    auto state=a.columnState(l,col);
                    auto r=Page::ruleMaster(col);
                    bool value=state==Page::Column::Partial?p.x>=r.x+r.w*.5f:state!=Page::Column::On;
                    a.setColumn(l,col,value);
                    columnDrag=ColumnDrag{a.rulesPage,col,p.x};
                    still.invalidate();return;
                }
                for(int row=0;row<Page::ruleCount(a.rulesPage);++row)if(press(Page::ruleCell(row,col))){
                    auto k=OverlayKind(Page::ruleStart(a.rulesPage)+row);
                    if(Page::editable(k,col)){before();rules.toggle(k,col,l.focus);}
                    still.invalidate();return;
                }
            }
            return;
        }
        case Page::focusTab:
            if(!a.categorized && press(Page::focusRules)){a.rulesParent=Page::focusTab;a.rulesPage=0;a.tab=Page::rulesTab;return;}

            for(int i=0;i<8;++i)if(press(Page::focusCell(i))){
                auto& value=l.focus.*FocusOptions::fields[i];value=!value;
                if(i<2 && value && !(l.overlays.masks[i]&~OverlayRules::independent))
                    l.overlays.masks[i]|=OverlayRules::all&~OverlayRules::independent;
                still.invalidate();return;
            }
            for(int i=0;i<2;++i)if(press(Page::farmSize(i)))l.tools.farmRange=i;
            if(press(Page::focusCell(8))){l.focus.linkPreview=!l.focus.linkPreview;still.invalidate();}
            return;
        case Page::keyTab:
            if(press(Page::followKeys)){
                if(int j=duplicateKey(-1,Shortcut{0},true);j>=0){a.message=collisionText(j);return;}
                l.actions.villagers=ActionKeys{}.villagers;
                a.message="特殊锁定与备注重新跟随固定键";return;
            }
            for(int i=0;i<keyCount;++i){
                if(press(Page::keyClear(i))){changeShortcut(i,0,0);return;}
                if(press(Page::keyBind(i))){
                    listenForKey(i);return;
                }
            }
            return;
        case Page::villageTab:clickVillageOptions(p,0);return;
        case Page::barsTab:
            if(press(Page::barsSwitch))l.tools.flip(55);
            if(press(Page::avoidSwitch))l.tools.barAvoid=!l.tools.barAvoid;
            if(press(Page::injuredSwitch))l.tools.barInjuredOnly=!l.tools.barInjuredOnly;
            if(press(Page::barStyleEntry))a.tab=Page::barStyleTab;
            for(int i=0;i<3;++i)if(press(Page::displayMode(i)))l.tools.barMode=i;
            break;
        case Page::barStyleTab:
            for(int i=0;i<8;++i)if(press(Page::barChoice(i)))
                (i<4?l.tools.barGroups:l.tools.barFeatures)^=1<<(i%4);
            if(homePage<0 && press(Page::priorityEntry))l.tools.flip(54);
            for(int i=0;i<6;++i)if(press(Page::barPaint(i)))l.tools.barTint=i;
            break;
        case Page::mobInfoTab:
            for(int i=0;i<5;++i)if(press(Page::barChoice(i)))l.tools.mobInfo^=1<<i;
            if(press(Page::barChoice(5)))l.filters.disabled.flip(types::lookup("mob_retention"));
            if(press(Page::barChoice(6)))l.tools.flip(28);
            if(!a.categorized && press(Page::barChoice(7)))a.tab=Page::barsTab;
            break;
        case Page::toolsTab:{
            a.typing=false;
            if(press(Page::favoritesButton)){
                if(a.favoritesOnly)a.endSearch();else a.favorites(l.appearance);
                return;
            }
            if(a.query.empty() && !a.choosingGroup && a.page<8 && press(Page::resetCategory)){a.restoreCategory(l);return;}
            if(press(Page::undoButton)){a.undo(l);return;}
            if(press(Page::groupButton)){a.choosingGroup=!a.choosingGroup;return;}
            if(press(Page::searchBox)){a.beginSearch();return;}
            if(press(Page::searchClear)){a.endSearch();return;}
            if(press(Page::prev)){a.choosingGroup=false;a.turn(-1);return;}
            if(press(Page::next)){a.choosingGroup=false;a.turn(1);return;}
            if(a.choosingGroup){
                for(int i=0;i<a.groupCount();++i)if(press(Page::groupItem(i))){a.endSearch();a.page=i;return;}
            }else if(a.onGroup(8)){
                if(press(Page::shortcut(0))){a.areaParent=Page::toolsTab;a.tab=Page::areaTab;}
                if(press(Page::shortcut(1))){a.hsaParent=Page::toolsTab;a.tab=Page::hsaTab;}
                if(press(Page::shortcut(2))){a.focusParent=Page::toolsTab;a.tab=Page::focusTab;}
                if(press(Page::shortcut(3))){a.rulesParent=Page::toolsTab;a.rulesPage=0;a.tab=Page::rulesTab;}
            }else if(a.onGroup(9)){
                if(press(Page::shortcut(0))){a.flightParent=Page::toolsTab;a.tab=Page::flightTab;}
                if(press(Page::shortcut(1))){a.playbackParent=Page::toolsTab;a.tab=Page::playbackTab;}
                if(press(Page::shortcut(2))){a.flightParent=Page::toolsTab;a.tab=Page::hudTab;}

            }else{
                if(!a.categorized && a.onGroup(3) && press(Page::barsShortcut)){a.tab=Page::villageTab;return;}
                if(!a.categorized && a.onGroup(5) && press(Page::mobInfoShortcut)){a.tuneParent=Page::toolsTab;a.tab=Page::tuneTab;return;}
                if(!a.categorized && a.onGroup(6) && press(Page::mobInfoShortcut)){a.tab=Page::diagnosticsTab;return;}
                bool update=false;
                a.visible([&](int i,Rect r){
                    if(!press(r))return;
                    int id=Page::toolIds[i];
                    bool restore=Page::resetBox(r).hit(p) && Page::canReset(l,id);
                    a.remember(l,Page::starBox(r).hit(p)?0:MenuAppearance::star(id),false,restore && id==55);
                    if(Page::starBox(r).hit(p)){
                        l.appearance.starred^=MenuAppearance::star(id);
                        update=a.favoritesOnly;
                    }else if(restore){
                        Page::resetTool(l,id);
                        a.message="已恢复此项，可撤销";
                    }else{
                        Page::flipTool(l,id);
                        if(Page::toolOn(l,id))a.message=Page::dependency(id,l);
                    }
                });
                if(update)a.favorites(l.appearance,a.resultPage);
            }
            break;
        }
        case 0:
            for(int i=0;i<3;++i)if(press(Page::mode(i)))l.viewMode=i;
            if(press(Page::toggle(0)))l.capacity=!l.capacity;
            if(press(Page::toggle(1)))l.machineDetails=!l.machineDetails;
            if(press(Page::toggle(2)))l.diagnostics=!l.diagnostics;
            if(press(Page::hsaEntry)){a.hsaParent=0;a.tab=Page::hsaTab;return;}
            if(press(Page::areaEntry)){a.areaParent=0;a.tab=Page::areaTab;return;}
            if(press(Page::homeRules)){a.rulesParent=0;a.rulesPage=0;a.tab=Page::rulesTab;return;}
            if(press(Page::homeCensus)){a.areaParent=0;a.tab=Page::censusTab;return;}
            if(press(Page::focusEntry)){a.focusParent=0;a.tab=Page::focusTab;return;}

            if(press(Page::pin))a.listenPin=true;
            if(press(Page::unbind))l.pinKey=0;
            break;
        case Page::colorTab:
            for(int i=0;i<int(std::size(Preferences::frameGroups));++i)if(press(Page::colorGroupTab(i))){a.colorGroup=i;return;}
            if(press(Page::resetColors)){
                auto group=Preferences::frameGroups[a.colorGroup];
                for(int i=group.begin;i<group.end;++i)l.setFrame(i,0,true);
                return;
            }
            for(int index=Preferences::frameGroups[a.colorGroup].begin;index<Preferences::frameGroups[a.colorGroup].end;++index){
                int row=index-Preferences::frameGroups[a.colorGroup].begin;
                if(press(Page::colorRow(row))){picker.startFrame(l,index);return;}
                for(int i=0;i<int(std::size(Page::links));++i)
                    if(press(Page::swatch(row,i))){l.setFrame(index,Page::links[i]);return;}
            }
            break;
        case Page::effectsTab:
            if(a.categorized){
                if(press(Page::tracking))l.villageLine=!l.villageLine;
                if(press(Page::fxHeart))l.creakingLine=!l.creakingLine;
                if(press(Page::fxAnimation))l.toggleAnimation();
                if(press(Page::fxCustom))l.tools.flip(43);
                if(press(Page::fxLayout)){a.tuneParent=Page::effectsTab;a.tab=Page::tuneTab;return;}
                for(int i=0;i<2;++i)if(press(Page::fxMotion(i)))l.transition=l.lastTransition=i+1;
                for(int i=0;i<linkWidthCount;++i)if(press(Page::fxStroke(i)))l.villageWidth=i+1;
                for(int i=0;i<3;++i){
                    if(press(Page::fxStyle(i)))l.village.style=i;
                    auto r=Page::fxTime(i);
                    if(press(r))editLinkTime(i,p.x<r.x+r.w*.5f?-1:1);
                }
                still.invalidate();return;
            }
            if(homePage<0 && press(Page::linkKey)){a.listenLink=true;flightHeld=sideState();}
            if(homePage<0 && press(Page::linkClear))l.villageKey=0;
            if(press(Page::tracking))l.villageLine=!l.villageLine;
            if(press(Page::heartLink))l.creakingLine=!l.creakingLine;
            if(!a.categorized && press(Page::sightEntry)){a.sightParent=Page::effectsTab;a.tab=Page::sightTab;return;}
            if(press(Page::tuneEntry)){a.tuneParent=Page::effectsTab;a.tab=Page::tuneTab;return;}
            if(!a.categorized && press(Page::colorPage)){a.colorParent=Page::effectsTab;a.tab=Page::colorTab;return;}
            if(press(Page::animations))l.toggleAnimation();
            if(l.transition)for(int i=1;i<=2;++i)if(press(Page::transition(i)))l.transition=l.lastTransition=i;
            break;
        case Page::flightTab:
            if(!a.categorized && press(Page::playbackEntry)){a.playbackParent=Page::flightTab;a.tab=Page::playbackTab;return;}
            [[fallthrough]];
        case 1:{
            auto field=Page::numericAt(p,a.tab,conflicts.connected());
            if(a.categorized && field>=CamX && field<=CamSize)return;
            if(field!=Nothing){
                auto r=Page::number(field,conflicts.connected());
                requestClick();
                if(r.hit(p))number.begin(draft,field,p.x);
                else draft.change(field,p.x<r.x?-1:1);
                return;
            }
            if(a.tab==Page::flightTab){
                for(int i=0;i<3;++i)if(press(Page::source(i)))l.cameraMode=i;
                if(homePage<0 && press(Page::flightBind)){a.listenFlight=true;flightHeld=sideState();}
                if(homePage<0 && press(Page::flightClear))l.flightKey=0;
                return;
            }
            if(!a.categorized && press(Page::row(0)))l.cameraSeparate=!l.cameraSeparate;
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
        if(opened && beforeArrange){editor.dirty=false;return;}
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
        if(!opened || inEditor) return;
        listening=false; rejected.clear();
        editor={}; editor.selected=true;
        editor.camera=beforeArrange.has_value() && placement==Placement::Camera;
        editor.target=!beforeArrange?0:placement==Placement::Census?1:placement==Placement::Survey?3:placement==Placement::Lock?4:0;
        editor.w=viewportW; editor.h=viewportH;
        layoutSavedUntil={}; failed=false;
        inEditor=true;
        note(46,"pause layout requested");
    }
    void finishArrange() {
        commitLayout();
        if(failed) {editor.selected=true;return;}
        if(beforeArrange){
            auto& old=beforeArrange->draft.display;
            if(HudLayout::placement(old)!=HudLayout::placement(draft.display) ||
               HudLayout::cameraPlacement(old)!=HudLayout::cameraPlacement(draft.display) ||
               old.cameraHintX!=draft.display.cameraHintX || old.cameraHintY!=draft.display.cameraHintY ||
               old.surveyPanel!=draft.display.surveyPanel || old.lockBar!=draft.display.lockBar ||
               old.census.x!=draft.display.census.x || old.census.y!=draft.display.census.y)nav.push(*beforeArrange);
            beforeArrange.reset();
        }
        inEditor=false;
        note(52,"pause layout finished");
    }
    // Use the same hit areas and transitions for the game events and for
    // missed presses/releases recovered from the visible window cursor.
    void dragColumn(Pointer p){
        if(!columnDrag)return;
        auto& a=advanced;
        auto [page,col,start]=*columnDrag;
        if(!a.active || a.tab!=AdvancedPage::rulesTab || a.rulesPage!=page || !a.ruleUndo || overlayOpen()){
            columnDrag.reset();return;
        }
        float x=geo.local(p).x;
        if(std::abs(x-start)<2)return;
        auto r=AdvancedPage::ruleMaster(col);
        bool right=x>=r.x+r.w*.5f;
        auto& l=draft.display;
        if((a.columnState(l,col)==AdvancedPage::Column::On)==right)return;
        // Re-evaluate from the same snapshot so crossing the handle twice
        // does not change an inherited focus mask or create more undo steps.
        l.overlays=a.ruleUndo->rules;l.focus.aim=a.ruleUndo->aim;l.focus.locked=a.ruleUndo->locked;
        a.setColumn(l,col,right);
        still.invalidate();
    }
    void dialogLeft(Pointer p,bool down) {
        timing::hit(down?timing::Down:timing::Up);
        if(!down && opacityDrag)moveOpacity(geo.local(p).x);
        opacityDrag=false;
        if(!down && columnDrag)dragColumn(p);
        columnDrag.reset();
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
        DraftEdit edit(*this);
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
        if(homePage>=0 && (advanced.active || objects.active)){
            auto here=geo.local(p);
            if(detailStay.hit(here) || detailExit.hit(here)){
                if(advanced.active && (advanced.dialogPending || advanced.overwrite>=0 || advanced.recording>=0 ||
                   advanced.listenLink || advanced.listenPin || advanced.listenFlight))return;
                if(advanced.active && advanced.pendingSlot>=0)settleSlot(advanced.slotDue);
                number.finish(draft);requestClick();
                pending.push_back({{},Save,detailExit.hit(here)?1:0});
                return;
            }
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
        if(homePage>=0){homeClick(geo.local(p));return;}
#ifdef PEEK_LEGACY_INPUT_FIXTURE
#include "menu_old_click_fixture.inc"
#endif
    }
    bool recoverDialogTap(bool requirePair=false){
        Pointer actual{};
        if(standalone && !leftWasDown && !advanced.dialogPending &&
           cancelPress.take({0,0,viewportW,viewportH},viewportW,viewportH,&actual,true,cadence.slow,requirePair)){
            still.invalidate();
            dialogLeft(actual,true);
            dialogLeft(actual,false);
            timing::hit(timing::Recovery);
            note(152,"pause dialog recovered short click");
            return true;
        }
        return false;
    }
    void trackDialogPointer(WindowPointer os) {
        dialogCursor=pointer=os.pos;
        if(!os.left && recoverDialogTap())return;
        if(cancelVisible() && !leftWasDown && cancelPress.take(cancelButton(),viewportW,viewportH)){
            timing::hit(timing::Recovery);
            auto r=cancelButton();
            leftWasDown=polledPress=os.left;
            if(os.left)consumedButtons|=2u;
            dialogLeft({r.x+r.w*.5f,r.y+r.h*.5f},true);
            return;
        }
        if(os.left && opacityDrag)moveOpacity(geo.local(os.pos).x);
        if(os.left && columnDrag)dragColumn(os.pos);
        if(os.left!=leftWasDown || (!os.left && ((inEditor && editor.moving()) || number.down || opacityDrag || columnDrag))) {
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
        if(!os.left){
            if(editor.moving()){
                editor.release(draft.display,os.pos,(GetAsyncKeyState(VK_MENU)&0x8000)!=0);
                commitLayout();
            }
            leftWasDown=false;polledPress=false;return;
        }
        if(leftWasDown || editor.moving())return;
        leftWasDown=true;
        auto& l=draft.display;
        auto p=editor.parts(l);
        if(!p.tag.hit(os.pos) && editor.hitPanel(l,os.pos)<0 &&
           !(editor.selected && (p.done.hit(os.pos) || p.reset.hit(os.pos) ||
             (!editor.target && (p.prev.hit(os.pos) || p.next.hit(os.pos) || p.kind.hit(os.pos) || p.handle.hit(os.pos))))))return;
        polledPress=editor.press(l,os.pos);
        if(polledPress){requestClick();commitLayout();}
    }
    void process() {
        if(!pending.empty())still.invalidate();
        for(auto b:pending) {
            if (b.action==Open && !opened) {
                menuModifiers.clear();
                requestClick();
                reader.next={}; reader.last={}; reader.refresh();
                draft={reader.layout,reader.inspectKey};
                binding={reader.toggleKey,reader.toggleModifiers};
                conflicts.refresh(true);
                help={};picker={};choosingLanguage=confirmingExit=false;
                nav.changes.clear();nav.marked=-1;
                savedValues=values();homeStatus.reset();savedHere=false;opacityDrag=false;
#ifdef PEEK_LEGACY_INPUT_FIXTURE
                if(homePage>=0)
#endif
                homePage=0;
                homeTarget=-1;beforeArrange.reset();
                objects={}; advanced={}; opened=true; listening=failed=false; rejected.clear();
                layoutSavedUntil={};
                leftWasDown=true; polledPress=false;
                timing::hit(timing::Entry);
                if(standalone) note(40,"pause settings opened");
                else note(23,"Lamium container settings opened");
            } else if (opened) {
                DraftEdit edit(*this);
                rejected.clear();
                listening=b.action==Bind;
                if (b.action==Unbind) binding={0,0};
                else if (b.action==Cancel){
                    timing::Timer measure{timing::CancelSettings};
                    if(!unsaved()){
                        opened=false;
                        if(!standalone)note(136,"Lamium settings closed by Cancel");
                    }
                    else {confirmingExit=true;exitIndex=0;help={};}
                    break;
                }
                else if (b.action==Save) {
                    conflicts.refresh(true);
                    if (conflicts.check(binding,draft.key).blocked) { if(homePage>=0){homeOpen(AdvancedPage::keyTab);advanced.message=conflicts.check(binding,draft.key).message;}else listening=true;continue; }
                    if(draft.display.pinKey && draft.display.pinKey==binding.key){
                        if(homePage>=0)homeOpen(AdvancedPage::keyTab);else{advanced={};advanced.active=true;}
                        advanced.message="固定键与开关键冲突，请更改或清除";
                        continue;
                    }
                    int link=draft.display.villageKey;
                    if(link && (link==binding.key || link==draft.key || link==draft.display.pinKey ||
                                link==draft.display.flightKey || !validFlightKey(link))){
                        if(homePage>=0)homeOpen(AdvancedPage::keyTab);else{advanced={};advanced.active=true;advanced.tab=AdvancedPage::effectsTab;}
                        advanced.message=linkStatus(link).message;
                        continue;
                    }
                    if(usesFlight()){
                        auto fk=draft.display.flightKey;
                        if(fk && (fk==binding.key || fk==draft.display.pinKey || fk==draft.key || !validFlightKey(fk))){
                            if(homePage>=0)homeOpen(AdvancedPage::keyTab);else{advanced={};advanced.active=true;advanced.tab=AdvancedPage::flightTab;}
                            advanced.message=flightStatus(fk).message;
                            continue;
                        }
                    }
                    failed=!save();
                    if(!failed && b.step==0){
                        savedHere=true;homeStatus.reset();help={};
                        still.invalidate();
                        continue;
                    }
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
                    if(b.action==Key){
                        auto old=draft.key;
                        // The small selector must still be able to reach Off
                        // if Lamium already uses one of its hold keys.
                        for(int tries=0;tries<4;++tries){
                            draft.change(Key,b.step<0?-1:1);
                            if(!draft.key || !conflicts.checkInspect(draft.key).blocked)break;
                        }
                        if(int j=duplicateKey(1,{draft.key});j>=0){draft.key=old;rejected=collisionText(j);}
                        else rejected.clear();
                    }else draft.change(b.action,b.step);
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
        // No menu owner on the gameplay HUD or in native settings. In
        // particular, leave unrelated mouse moves out of the cache logic.
        if(until==Clock::time_point{} && !opened && !sideReleases && !inEditor)return;
        if(id==MouseAction::ActionLeft && modal() && !foregroundGame()){
            if(!outOfFocus)timing::hit(timing::FocusLost);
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
            // Some setups report only relative movement after an idle
            // pause. Let a real unmodified move wake the native screen,
            // but never forward clicks, drags, editor or Lamium input.
            bool wake=move && (id==MouseAction::ActionMove || cadence.slow) &&
                      e.buttonData()==MouseAction::DataUp && idlePauseMove();
            if(!wake)e.cancel();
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
                        if(standalone && cancelPress.duplicateTap() && !(GetAsyncKeyState(VK_LBUTTON)&0x8000))return;
                        if(standalone)cancelPress.take({0,0,viewportW,viewportH},viewportW,viewportH,&p);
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
            if(move && opacityDrag)moveOpacity(geo.local(p).x);
            if(move && columnDrag)dragColumn(p);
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
            if(!standalone && !opened && id==MouseAction::ActionLeft) {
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
            if(handled || opened) {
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
            if(standalone){
                // The first click that wakes a throttled native pause screen
                // can arrive with the previous pointer location.
                if(!foregroundGame())return;
                if(!cancelPress.take(geo.entry,viewportW,viewportH,&p)){
                    if(auto os=windowPointer(viewportW,viewportH))p=os->pos;
                }
            }
            if(!geo.entry.hit(p))return;
            cancelPress.clear();
            consumedButtons|=bit;dialogCursor=p;
            pending.push_back({{},Open,1});
        } else if (id==MouseAction::ActionWheel && pending.size()<64 && !number.down) {
            DraftEdit edit(*this);
            if(advanced.active){
                if(advanced.tab==AdvancedPage::navigatorTab){nav.turn(e.buttonData()>0?-1:1);e.cancel();return;}
                if(advanced.tab==AdvancedPage::filesTab && advanced.overwrite>=0 && !advanced.deleting){
                    turnDiff(e.buttonData()>0?-1:1);e.cancel();return;
                }
                if(advanced.categorized && advanced.tab==AdvancedPage::effectsTab){
                    auto at=geo.local(pointer);int step=e.buttonData()>0?1:-1;
                    auto& l=draft.display;
                    if(Rect{205,111,187,20}.hit(at))l.villageWidth=storedLinkWidth(l.villageWidth+step);
                    for(int i=0;i<3;++i)if(AdvancedPage::fxTime(i).hit(at))editLinkTime(i,step);
                    still.invalidate();e.cancel();return;
                }
                if(advanced.tab==AdvancedPage::toolsTab || advanced.tab==AdvancedPage::tuneTab){
                    requestClick(true);
                    int delta=e.buttonData()>0?1:-1;
                    auto at=geo.local(pointer);
                    if(int i=advanced.tweakAt(at);i>=0){
                        advanced.remember(draft.display,MenuAppearance::star(7));
                        advanced.nudge(draft.display.tools,i,delta*((heldModifiers()&2)?5:1));e.cancel();return;
                    }
                    if(advanced.choosingGroup){e.cancel();return;}
                    if(advanced.tab==AdvancedPage::tuneTab)for(int i=0;i<6;i++)if(AdvancedPage::adjust(i).hit(at)){
                        advanced.remember(draft.display,0,true);
                        advanced.tune(draft.display.tools,i,delta*((heldModifiers()&2)?5:1));e.cancel();return;
                    }
                    if(advanced.tab==AdvancedPage::toolsTab)advanced.turn(-delta);
                }else if(advanced.tab==AdvancedPage::dropTab){
                    dropList.turn(e.buttonData()>0?-1:1);still.invalidate();
                }else if(advanced.tab==AdvancedPage::censusTab || advanced.tab==AdvancedPage::speciesTab){
                    clickCensus(geo.local(pointer),e.buttonData()>0?1:-1);
                }else if(advanced.tab==AdvancedPage::appearanceTab){
                    clickPersonalization(geo.local(pointer),e.buttonData()>0?1:-1);
                }else if(advanced.tab==AdvancedPage::villageTab){
                    clickVillageOptions(geo.local(pointer),e.buttonData()>0?1:-1);
                }else if(advanced.tab==AdvancedPage::diagnosticsTab){
                    clickDiagnostics(geo.local(pointer),e.buttonData()>0?1:-1);
                }else if(advanced.tab==AdvancedPage::barsTab || advanced.tab==AdvancedPage::barStyleTab){
                    if(int i=advanced.tweakAt(geo.local(pointer));i>=0){
                        requestClick(true);
                        advanced.nudge(draft.display.tools,i,(e.buttonData()>0?1:-1)*((heldModifiers()&2)?5:1));
                    }
                }else if(advanced.tab==1 || advanced.tab==AdvancedPage::flightTab){
                    auto field=AdvancedPage::numericAt(geo.local(pointer),advanced.tab,conflicts.connected());
                    if(advanced.categorized && field>=CamX && field<=CamSize)field=Nothing;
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
            if(homePage>=0){
                number.finish(draft);homeClick(geo.local(pointer),e.buttonData()>0?1:-1);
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
    void cancelCapture(){
        if(advanced.active){
            advanced.recording=-1;advanced.listenPin=advanced.listenFlight=advanced.listenLink=false;
            advanced.message.clear();
        }else{
            listening=false;rejected.clear();
        }
        still.invalidate();
    }
    void keyboard(ll::event::KeyInputEvent& e) {
        int code=e.keyCode();
        bool modifier=modBit(code)!=0;
        if(code==0x7a)return; // F11 belongs to Bedrock, even during key capture.
        if(!e.isDown() && !modifier)return;
        std::lock_guard hold(mutex);
        if(!e.isDown()){
            // Observe release even while a dialog is closing. The game still
            // receives the release for bindings held before opening our menu.
            if(menuModifiers.active())menuModifiers.observe(code,false);
            return;
        }
        if(outOfFocus && modal()){
            // Focus may return between paint and keyboard dispatch. Only a
            // fresh, unmodified Escape can cancel an existing key prompt.
            // Keep all other input quarantined until the next active paint.
            if(code==27 && opened && !inEditor && !closeOnRelease && !advanced.dialogPending &&
               !overlayOpen() && !objects.active && !number.active() && pending.empty() &&
               (advanced.active?advanced.capturing():listening) && Clock::now()<until &&
               foregroundGame() && !heldModifiers())cancelCapture();
            e.cancel();return;
        }
        if(advanced.dialogPending){e.cancel();return;}
        if(!opened && !inEditor){
            // The entry click has already been captured. Do not let a
            // follow-up keystroke reach the host search before our first paint.
            if(modal() && Clock::now()<until)e.cancel();
            return;
        }
        if(!foregroundGame()){
            menuModifiers.clear();e.cancel();return;
        }
        // A delayed Escape on the visible Lamium home page is the same
        // Cancel as a delayed click. Coalesce repeats before the next frame
        // and leave the normal unsaved-changes check to process().
        auto now=Clock::now();
        if(code==27 && now<until+std::chrono::milliseconds(500)){
            if(!pending.empty() && pending.back().action==Cancel){e.cancel();return;}
            if(now>=until && cancelVisible() && !leftWasDown && !number.active() && !menuModifiers.snapshot(heldModifiers())){
                pending.push_back({{},Cancel,1});e.cancel();return;
            }
        }
        // Never extend the deadline for a save, binding, paste or card load.
        int digit=code>='1' && code<='9'?code-'1':code>=0x61 && code<=0x69?code-0x61:(code=='0'||code==0x60)?9:-1;
        if(now>=until && (now>=until+std::chrono::milliseconds(500) || !opened || inEditor ||
           !advanced.active || advanced.tab!=AdvancedPage::toolsTab || number.active() || overlayOpen() ||
           (!modifier && digit<0)))return;
        if(code==VK_F6 && !listening && !advanced.capturing())return;
        if(closeOnRelease) {e.cancel();return;}
        if(modifier){
            if(advanced.active && advanced.recording==1){
                changeShortcut(1,code,0);e.cancel();return;
            }
            menuModifiers.observe(code,true);
            if(opened || standalone)e.cancel();
            return;
        }
        int mods=menuModifiers.snapshot(heldModifiers());
        if(now>=until && mods!=1)return;
        still.invalidate();
        if(inEditor) {
            bool handled=editor.key(draft.display,e.keyCode(),(mods&2)!=0);
            if(handled)requestClick(true);
            if(handled || opened) {
                e.cancel();
                if(opened && !editor.selected) {
                    if(e.keyCode()==0x1b){if(beforeArrange){draft=beforeArrange->draft;beforeArrange.reset();}inEditor=false;}
                    else finishArrange();
                } else {
                    if(!standalone) note(28,"HUD layout preview selected");
                    commitLayout();
                }
            }
            return;
        }
        if (!opened) return;
        DraftEdit edit(*this);
        int pressed=e.keyCode();
        if(pressed==27 || pressed==13 || (confirmingExit && pressed==32))requestClick();
        if(picker.active){
            e.cancel();
            int vk=e.keyCode();
            if(picker.typing && vk=='V' && (mods&1))picker.paste(pasteSearch());
            else picker.key(vk,draft.display);
            return;
        }
        if(confirmingExit){
            e.cancel();
            auto key=e.keyCode();
            if(key==27)exitChoice(2);
            else if(key==13 || key==32)exitChoice(exitIndex);
            else if(key==38 || key==37 || (key==9 && (mods&2)))exitIndex=(exitIndex+2)%3;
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
            if(objects.searching && (mods&1) && e.keyCode()=='V')objects.insert(pasteSearch(),draft.display);
            else objects.key(e.keyCode(),draft.display);
            return;
        }
        if(number.active()) {
            e.cancel();
            if(e.keyCode()==13) note(88,"settings value confirmed from keyboard");
            number.key(draft,e.keyCode(),(mods&2)!=0);
            return;
        }
        if(advanced.active){
            e.cancel();
            auto vk=e.keyCode();
            if(advanced.tab==AdvancedPage::filesTab){
                if(advanced.overwrite>=0){
                    if(!advanced.deleting && (vk==33 || vk==34))turnDiff(vk==33?-1:1);
                    if(vk==27)advanced.resetSlots();
                    return;
                }
                if(vk==27 && advanced.pendingSlot>=0){advanced.resetSlots();return;}
                if(vk==13 && advanced.pendingSlot>=0)settleSlot(advanced.slotDue);
                int index=digit>=0 && digit<4?digit:-1;
                if(index>=0 && !mods && draft.display.tools.on(44)){
                    requestClick(true);
                    useSlot(index,false);
                    return;
                }
            }
            if(!advanced.capturing() && advanced.tab!=AdvancedPage::toolsTab){
                if(mods==1 && vk=='F'){openNav();return;}
                if(mods==1 && vk=='Z' && advanced.pendingSlot<0){undoDraft();return;}
                if(advanced.tab==AdvancedPage::dropTab){dropKey(vk,mods);return;}
                if(advanced.tab==AdvancedPage::navigatorTab){navKey(vk,mods);return;}
            }
            if(advanced.tab==AdvancedPage::toolsTab && !advanced.capturing()){
                if(vk=='F' && (mods&1)){advanced.beginSearch();return;}
                if(digit>=0 && digit<advanced.groupCount() && mods==1){
                    advanced.endSearch();advanced.page=digit;advanced.message.clear();return;
                }
                if(vk=='Z' && (mods&1) && !advanced.typing){advanced.undo(draft.display);return;}
                if(advanced.typing && vk=='V' && (mods&1)){advanced.search(pasteSearch(),draft.display.language);return;}
                if(vk==33 || vk==34){
                    requestClick(true);advanced.choosingGroup=false;advanced.turn(vk==33?-1:1);return;
                }
                if(advanced.editSearch(vk,draft.display.language))return;
            }
            if(!advanced.capturing()){
                if(vk==27 || vk==13)backFromRuleJump();
                return;
            }
            if(vk==27){cancelCapture();return;}
            if(modBit(vk))return;
            auto candidate=vk==8?0:vk;
            if(advanced.recording>=0){changeShortcut(advanced.recording,candidate,mods);return;}
            if(advanced.listenFlight || advanced.listenLink){recordFlight(candidate,mods);return;}
            if(mods){advanced.message="固定预览请使用单键";return;}
            conflicts.refresh(true);
            auto check=pinStatus(candidate);
            if(check.blocked){advanced.message=check.message+"，请换键";return;}
            if(int j=duplicateKey(2,{candidate});j>=0){advanced.message=collisionText(j);return;}
            draft.display.pinKey=candidate;
            advanced.listenPin=false;advanced.message.clear();
            return;
        }
        if(listening) {
            e.cancel();
            int vk=e.keyCode();
            if(vk==27){cancelCapture();return;}
            if(modBit(vk))return;
            Shortcut candidate=vk==8?Shortcut{0,0}:Shortcut{vk,mods};
            conflicts.refresh(true);
            auto check=conflicts.check(candidate,draft.key);
            if(candidate.key && candidate.key==draft.display.villageKey)check={true,"与连接键冲突"};
            if(candidate.key && candidate.key==draft.display.pinKey)check={true,"与固定预览冲突"};
            if(candidate.key && usesFlight() && candidate.key==draft.display.flightKey)check={true,"与内置开关键冲突"};
            if(!check.blocked)if(int j=duplicateKey(0,candidate);j>=0)check={true,collisionText(j)};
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
        if(homePage>=0 && mods==1 && code=='F')homeOpen(AdvancedPage::navigatorTab);
        else if(homePage>=0 && mods==1 && code=='Z')undoDraft();
        else if(homePage>0 && code==27)homeBackOne();
        else if (e.keyCode()==0x1b) pending.push_back({{},Cancel,1});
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
    void connect(std::filesystem::path const& bindings,std::filesystem::path const& modMenuConfig);
    void pause(ll::event::AfterUIRenderEvent& ev,std::string_view name);
    bool drawPause(ll::event::UIRenderEvent& ev,std::string_view name,bool dialogOnly=false);
    void beforePause(ll::event::BeforeUIRenderEvent& ev,std::string_view name) {
        if(!pauseScreen(name)) return;
        if(ev.screenView().mIsExiting || ev.screenView().mIsTerminating){
            pausePass=PausePass::Done;leavePause();return;
        }
        pausePass=PausePass::Native;
        {
            std::lock_guard hold(mutex);
            if(returning.closed!=timing::Time::time_point{})returning.next(timing::Time::now());
            if(!modal()){
                pauseOwner.store(nullptr);
                Pointer at{};
                glm::vec2 viewSize=ev.screenView().mSize;
                if(standalone && !outOfFocus && viewportW>0 && viewportH>0 && viewportW==viewSize.x &&
                   viewportH==viewSize.y && foregroundGame() &&
                   cancelPress.take(geo.entry,viewportW,viewportH,&at,true)){
                    // Recover only the exact hit on this entry. Native controls
                    // keep their own click handling, even in eco mode.
                    dialogCursor=at;
                    pending.push_back({{},Open,1});
                    timing::hit(timing::Recovery);
                    note(153,"pause entry recovered short click");
                }else return;
            }
        }
        if(!drawPause(ev,name,true)) return;
        std::lock_guard hold(mutex);
        if(!opened){pauseOwner.store(nullptr);return;}
        pauseOwner.store(this);
        // Keep the normal pause render running behind the opaque dialog. It
        // owns the lifecycle of native UI work queued since the last frame.
        // Only the HUD editor needs an unobstructed view of the world.
        if(inEditor){
            pausePass=PausePass::Done;
            ev.cancel();
        }else pausePass=PausePass::Overlay;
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
        auto g=editor.panel(l,0);
        auto chest=HudLayout::bounds(g);
        auto p=editor.parts(l);
        bool active=editor.selected;
        int hovered=editor.hitPanel(l,pointer);
        auto border=[&](Rect b,unsigned c,float a) {
            rect({b.x,b.y,b.w,1},c,a);
            rect({b.x,b.y+b.h-1,b.w,1},c,a);
            rect({b.x,b.y+1,1,b.h-2},c,a);
            rect({b.x+b.w-1,b.y+1,1,b.h-2},c,a);
        };
        constexpr char const* targets[]={"容器预览","生物检测","镜头提示","范围统计","特殊锁定提示条"};
        auto const& example=editor.current();
        if(editor.sample) note(55,"HUD sample switched");
        if(active || !overlaps(chest,editor.instructions)) {
            flush();
            Vanilla skin(ui,active?l.opacity:.45f);
            auto tint=example.tint(l);
            skin.theme(nullptr,tint,0);
            if(!skin.panel(g))rect(chest,tint?mix(0xc6c6c6,tint,25):0xc6c6c6,.85f);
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
        auto panel=[&](Rect r,panelStyle::Style style,float alpha=1.f){
            panelStyle::paint(r.x,r.y,r.w,r.h,style,[&](float x,float y,float w,float h,unsigned rgb){
                rect({x,y,w,h},rgb,alpha);
            });
        };
        auto outline=[&](Rect r,int i){
            bool focus=active && editor.target==i;
            border({r.x-1,r.y-1,r.w+2,r.h+2},focus?0xffe396u:hovered==i?0xffffffu:0x302f2cu,
                   focus || hovered==i?1.f:.68f);
        };
        outline(chest,0);
        auto census=HudLayout::bounds(editor.panel(l,1));
        auto hint=HudLayout::bounds(editor.panel(l,2));
        if(overlaps(chest,census))flush();
        if(active || !overlaps(census,editor.instructions)){
            panel(census,panelStyle::mobs);
            auto row=[&](int i,std::string const& text,unsigned ink){
                label({census.x+5,census.y+2+13*i,census.w-10,13},text,ink,false,.92f);
            };
            auto side=std::to_string(l.census.radius*2+1);
            row(0,loc::text("生物检测",l.language)+"  ·  "+loc::text(l.census.mode==CensusOptions::corners?"两点框选":"站位中心",l.language),panelStyle::ink);
            row(1,side+" × "+std::to_string(l.census.vertical*2+1)+" × "+side,panelStyle::muted);
            float span=census.w-8;
            auto cell=[&](int i,float x,float width,std::string const& text,unsigned color){
                label({census.x+4+span*x,census.y+2+13*i,span*width,13},text,color,true,.92f);
            };
            cell(2,0,.49f,loc::text("累计来过",l.language)+"  5",panelStyle::ochre);
            cell(2,.51f,.49f,loc::text("当前在场",l.language)+"  2",panelStyle::green);
            auto field=[&](int i,int j,std::string const& text){
                auto v=CensusOptions::column;
                cell(i,v[j],v[j+1]-v[j],text,CensusOptions::ink[j]);
            };
            for(int j=0;j<4;++j)field(3,j,l.census.heading(j,l.language));
            for(int i:{4,5}){
                field(i,0,i==4?"3":"2");
                field(i,1,loc::text(i==4?"僵尸":"骷髅",l.language));
                field(i,2,l.census.unit==0?(i==4?"0.05":"0.03"):l.census.unit==1?(i==4?"3":"2"):(i==4?"180":"120"));
                field(i,3,"1");
            }
        }
        outline(census,1);
        if(overlaps(hint,chest) || overlaps(hint,census))flush();
        if(active || !overlaps(hint,editor.instructions)){
            panel(hint,panelStyle::distance);
            label(hint,draft.label(Distance)+".0 m",panelStyle::ink,true,.8f);
        }
        outline(hint,2);
        auto table=HudLayout::bounds(editor.panel(l,3)),lock=HudLayout::bounds(editor.panel(l,4));
        auto sample=[&](Rect r,int index){
            if(!active && overlaps(r,editor.instructions))return;
            flush();
            bool under=active && editor.target!=index && overlaps(p.box,r);
            panel(r,index==3?panelStyle::area:panelStyle::lock,under?.32f:1.f);
            auto line=[&](int i,std::string text,unsigned ink){
                if(3+13*i+10<=r.h)label({r.x+4,r.y+3+13*i,r.w-8,12},text,ink,false,.87f);
            };
            if(index==3){
                line(0,loc::text("范围统计",l.language)+"   9×5×9",panelStyle::green);
                if(!under){
                    line(1,loc::text("库存",l.language)+"  64     "+loc::text("掉落物",l.language)+"  2",panelStyle::ochre);
                    auto value=[&](int i,float left,float len,std::string const& text,unsigned color){
                        if(13*i+13<=r.h)label({r.x+4+r.w*left,r.y+3+13*i,r.w*len-5,12},text,color,false,.85f);
                    };
                    for(int i=2;i<6;++i){
                        value(i,0,.40f,loc::text(i==2?"名称":i==3?"箱子":i==4?"小麦":"骨头",l.language),i==2?panelStyle::muted:panelStyle::ink);
                        value(i,.4f,.28f,i==2?loc::text("库存",l.language):i==3?"24":i==4?"40":"0",panelStyle::ochre);
                        value(i,.68f,.32f,i==2?loc::text("掉落物",l.language):i==5?"2":"0",panelStyle::green);
                    }
                }
            }else line(0,loc::text("特殊锁定提示条",l.language)+"  ·  "+shortcutAt(9).name(),panelStyle::ink);
            outline(r,index);
        };
        sample(table,3);sample(lock,4);
        if(active && editor.target<3)outline(p.box,editor.target);
        flush();
        if(active && !editor.target){
            rect(p.handle,standalone?0x212121:0x132723);
            rect({p.handle.x+1,p.handle.y+1,8,8},p.handle.hit(pointer)?0xffffff:standalone?0xc6c6c6:0xffdc80);
        }
        Rect bar{p.tag.x,p.tag.y,(active?p.done.x+p.done.w:p.tag.x+p.tag.w)-p.tag.x,p.tag.h};
        if(overlaps(bar,chest) || overlaps(bar,census) || overlaps(bar,hint))flush();
        if(active){
            if(!editor.target){
                button(p.prev,"<");
                button(p.kind,example.title,false,std::min(.92f,p.kind.w/64.f));
                button(p.next,">");
            }
            button(p.reset,"重置");
            button(p.done,"完成",true);
            if(!editor.moving() && editor.h>=180){
                float width=std::min(editor.w-6,254.f);
                for(float y:{editor.h-21,4.f}){
                    Rect tips{(editor.w-width)/2,y,width,16};
                    if(overlaps(tips,bar) || overlaps(tips,chest) || overlaps(tips,census) ||
                       overlaps(tips,hint) || overlaps(tips,table) || overlaps(tips,lock) || overlaps(tips,editor.instructions))continue;
                    rect(tips,standalone?0x171717:0x0b181c,.94f);
                    label(tips,beforeArrange?"拖动任一面板 · Tab 选重叠项 · 滚轮缩放预览":
                        "点 < > 换示例   滚轮缩放   自动保存",0xe8f9f3u,true,.87f);
                    break;
                }
            }
        }
        rect(p.tag,standalone?0x242424:p.tag.hit(pointer)||active?0x12694f:0x0b4e3f);
        if(!standalone)border(p.tag,failed?0xff9870:0x92e9c7,1.f);
        bool saved=!beforeArrange && !editor.moving() && Clock::now()<layoutSavedUntil;
        auto title=editor.camera && !editor.target?"自由镜头预览":targets[editor.target];
        auto name=loc::text(failed?"保存失败":saved?"已保存":title,l.language);
        if(!editor.target)name+="  "+draft.label(editor.camera && l.cameraSeparate?CamSize:Size);
        label(p.tag,std::move(name),failed?0xffae92u:0xffffffu,true,std::min(.88f,p.tag.w/90.f));
    }
    void paint(MinecraftUIRenderContext& ui,Geometry const& geometry,Font* font,std::optional<Rect> idle,Frame const& scene,
               bool dialogOnly=false) {
        std::lock_guard hold(mutex);
        if(standalone!=(font==nullptr)) return;
        perf209::Timer menuTimer{perf209::Menu,opened && draft.display.tools.on(51)};
        auto now=Clock::now();
        if(standalone && !dialogOnly && returning.closed!=timing::Time::time_point{})returning.after(now);
        if(standalone && !dialogOnly && pausePass==PausePass::Overlay){
            // Input, layout, and timing were prepared in Before. Never poll a
            // second time or retain a game render context across callbacks.
            if(!opened || inEditor)return;
            PaintScope busy(drawingDialog,true);
            if(menuTimer.enabled)menuTimer.start-=prepareTime;
            paintScene(ui,font,scene,now,!outOfFocus && !advanced.dialogPending);
            note(45,"pause dialog overlay submitted after native render");
            return;
        }
        bool interactive=foregroundGame();
        if(!interactive){
            if(!outOfFocus){
                if(modal())timing::hit(timing::FocusLost);
                releaseGestures();pending.clear();
            }
            outOfFocus=true;lastSampledPaint={};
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
        if(interactive && menuModifiers.active())menuModifiers.reconcile(heldModifiers());
        PaintScope busy(drawingDialog,opened && !inEditor);
        if (idle && interactive && !(opened && inEditor)) enterEditor(*idle,scene.w,scene.h);
        // A slow settings write must not expire a still foreground pause dialog.
        // Leaving the pause view is handled by leavePause(), independently.
        else if (interactive && ((!standalone && !opened && inEditor) || (now>=until && !opened && !(standalone && modal())))) dismiss();
        geo=geometry;
        viewportW=scene.w; viewportH=scene.h;
        invScale=ui.mClient.getGuiData()->mInvGuiScale;
        until=now+std::chrono::milliseconds(220);
        if(interactive && advanced.dialogPending){
            pollFileDialog();
            // Let the file or name window own the pointer until it closes.
            if(advanced.dialogPending)interactive=false;
        }
        if(interactive && opened && !inEditor){
            bool slow=cadence.slow;
            bool restored=cadence.frame(now);
            if(!slow && cadence.slow && note){
                note(154,"settings: repeated 90-140 ms foreground callbacks after normal rendering");
#ifdef LL_PLAT_C
                note(155,ui.mClient.isClientUpdateAndRenderThrottlingEnabled()?
                     "settings: client update/render throttling enabled during slow callbacks":
                     "settings: client update/render throttling disabled during slow callbacks");
#endif
            }else if(restored && note)
                note(156,"settings: slow foreground cadence ended");
        }else {cadence={};lastSampledPaint={};}
        if(interactive && advanced.pendingSlot>=0)settleSlot(now);
        if(interactive && !idle && !pending.empty()){cancelPress.clear();process();}
        if(opened && !inEditor)fitDialog(geo,scene.w,scene.h,draft.display.appearance.scale,
            homePage>=0 && (advanced.active || objects.active)?269.f:247.f);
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
                // A missing cursor snapshot is not a press. Keep the
                // listener armed across a real down until the matching up.
                // No inferred taps while outside the window or in the editor.
                if(standalone && !inEditor && !number.down && !advanced.dialogPending){
                    bool held=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
                    if(!held && recoverDialogTap(true)){
                        if(!pending.empty())process();
                        if(!opened)dialogCursor.reset();
                    }
                    leftWasDown=held && (leftWasDown || !cancelPress.waitingForRelease());
                    if(!held)consumedButtons&=~2u;
                }else leftWasDown=true;
                polledPress=false;
            }
        }
        if(standalone){
            if(opened && interactive && !leftWasDown && !closeOnRelease && !advanced.dialogPending)
                cancelPress.arm({0,0,scene.w,scene.h},scene.w,scene.h,true);
            else if(!opened && interactive && !dialogOnly && !inEditor)
                cancelPress.arm(geo.entry,scene.w,scene.h,true);
            // Disarm while held, but keep the same foreground listener ready
            // for release. Installing a new hook after every click leaves a
            // blind spot between the closing frame and the native pause UI.
            else if(interactive && !advanced.dialogPending)cancelPress.clear();
            else cancelPress.stop();
        }else{
            if(interactive && cancelVisible() && !leftWasDown)cancelPress.arm(cancelButton(),scene.w,scene.h);
            else cancelPress.stop();
        }
        flushClick(ui,interactive);
        // Save and Finish, Back or Escape. Let vanilla draw its pause
        // menu before drawing the entry once in the after-render phase.
        if(dialogOnly && !opened) {
            until=Clock::now()+std::chrono::milliseconds(220);
            note(74,"pause dialog returned to native menu");
            returning.finish(now,timing::Time::now());
            return;
        }
        if(interactive && !standalone && !opened && inEditor) {
            if(auto os=windowPointer(scene.w,scene.h)) {
                pointer=os->pos;
                trackSamplePointer(*os);
            }
        }
        if(opened && inEditor) {
            if(editor.w!=scene.w || editor.h!=scene.h) editor.grab=HudLayout::None;
            editor.w=scene.w; editor.h=scene.h;
        }
        if(interactive && opened && !overlayOpen() && number.down) {
            dragNumber(geo.local(pointer).x);
            if(number.dragging) note(89,"settings value dragged");
        }
        if(!opened || inEditor){help={};picker={};choosingLanguage=confirmingExit=false;}
        if(!opened && !inEditor)reader.refresh();
        if(dialogOnly && opened && !inEditor){
            // Count both halves as one UI sample, excluding native drawing.
            prepareTime=menuTimer.enabled?perf209::Timer::Clock::now()-menuTimer.start:perf209::Timer::Clock::duration{};
            menuTimer.enabled=false;
            return;
        }
        paintScene(ui,font,scene,now,interactive);
    }
    void paintScene(MinecraftUIRenderContext& ui,Font* font,Frame const& scene,Clock::time_point now,bool interactive){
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
        std::array<float,10> key{scene.w,scene.h,geo.left,geo.top,k,e.x,e.y,e.w,e.h,invScale};
        // Waiting for a key changes the prompt, not the rest of the layout.
        // Mouse polling and key events still run before frame reuse.
        int capture=((advanced.recording+1)<<4) | int(listening) | (int(advanced.listenPin)<<1) | (int(advanced.listenFlight)<<2) | (int(advanced.listenLink)<<3);
        std::array<int,8> keys{draft.key,binding.key,binding.mods,draft.display.pinKey,draft.display.villageKey,draft.display.flightKey,int(lang),capture};
        bool stable=dialog && !number.down && !closeOnRelease;
        // No host file polling on unrelated pages, under modal overlays or
        // while unfocused. Capture and save still force their own fresh check.
        bool reuse=stable && now<still.expires && still.geometry==key && still.keys==keys && still.retains(pointer) &&
            (!help.tip || now-help.since<std::chrono::milliseconds(260) || still.tipVisible);
        // Interactive changes and save always recheck bindings. Avoid repeated
        // filesystem/stat work during an idle fullscreen presentation.
        if(stable && !capture && watchesHostKeys() && (!reuse || now>=nextHostPoll)){
            if(conflicts.refresh()){still.invalidate();reuse=false;}
            nextHostPoll=now+std::chrono::milliseconds(reuse?3000:500);
        }
        std::optional<timing::Timer> paintWatch;
        if(dialog && interactive && draft.display.tools.on(51)){
            if(lastSampledPaint!=Clock::time_point{} && now-lastSampledPaint<std::chrono::seconds(2))
                timing::measure(timing::PaintInterval,lastSampledPaint,now);
            lastSampledPaint=now;
            paintWatch.emplace(reuse?timing::CachedPaint:timing::RebuildPaint);
        }else lastSampledPaint={};
        if(reuse){
            for(auto layer:still.layers)submit(layer);
            return;
        }
        still.clear();menuRefresh=Clock::time_point::max();
        still.geometry=key;still.keys=keys;
        auto rect=[&](Rect r,unsigned color,float alpha=1.f){
            if(dialog){
                if(r.w>32*k && !picker.active)color=draft.display.appearance.menuInk(color);
                still.fills.push_back({r,color,alpha});
            }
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
            still.expires=menuRefresh;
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
            // Keep short CJK labels (including the home footer) at native
            // bitmap scale when they fit. Fractional downsampling drops strokes.
            bool snapPage=advanced.active
                ? (advanced.tab==AdvancedPage::dropTab || advanced.tab==AdvancedPage::speciesTab || advanced.tab==AdvancedPage::censusTab ||
                   advanced.tab==AdvancedPage::keyTab || advanced.tab==AdvancedPage::hsaTab)
                : homePage>=0;
            bool snapCjk=dialog && standalone && snapPage && lang==loc::Lang::Chinese && invScale>0 &&
                std::any_of(s.begin(),s.end(),[](unsigned char c){return c>=0xe4 && c<=0xe9;});
            if(snapCjk){
                float pixels=std::max(2.f,std::round(size/invScale));
                float exact=pixels*invScale;
                if(exact>size && exact*(measured+1)<=r.w && exact*10<=r.h)size=exact;
            }
            Rect area{r.x,r.y+(r.h-9*size)*.5f,r.w,14*size};
            if(dialog && (draft.display.appearance.crisp || snapCjk) && invScale>0){
                auto alignPixel=[&](float x){return std::round(x/invScale)*invScale;};
                area.y=alignPixel(area.y);
                if(center){
                    auto mid=area.x+.5f*area.w;
                    area.x+=alignPixel(mid)-mid;
                }else area.x=alignPixel(area.x);
            }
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
        if((standalone || inEditor) && opened) rect({0,0,scene.w,scene.h},0x0a0b0e,inEditor?.49f:1.f);
        if (inEditor) {
            drawEditor(ui,rect,label,button,flushLayer);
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
            label(map({76,35,252,18}),picker.frame>=0?"边框与标记颜色":"预览背景颜色",0xffe3a0,true,1.07f);
            auto hue=picker.automatic || !picker.valid()?picker.fallback(l):picker.color();
            rect(map({76,56,252,25}),0x15171a);
            rect(map({77,57,250,23}),mix(0xc6c6c6,hue,26));
            label(map({82,58,240,21}),picker.frame>=0?std::string(Preferences::frameLabels[picker.frame]):one?std::string(types::all[picker.index].label):"默认底色",0x21252a);
            for(int i=0;i<int(std::size(ColorPicker::palette));++i){
                auto a=map(ColorPicker::chip(i));
                bool selected=!picker.automatic && picker.valid() && picker.color()==ColorPicker::palette[i];
                rect(a,hotAt(a)?0xffffff:selected?0x91f9bc:0x0d1216);
                rect({a.x+2*k,a.y+2*k,a.w-4*k,a.h-4*k},ColorPicker::palette[i]);
                if(selected)rect({a.x+6*k,a.y+a.h,a.w-12*k,1.5f*k},0x91f9bc);
            }
            button(map(ColorPicker::inherit),picker.frame>=Preferences::WheatFrame && picker.frame<Preferences::ReceiverFrame?"跟随作物通用色":picker.frame>=0?"恢复默认":one?"跟随默认底色":"跟随对象颜色",picker.automatic,.88f);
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
        auto detailFooter=[&]{
            if(homePage<0)return;
            rect(map({0,240,404,29}),standalone?0x111214:0x566372);
            rect(map({1,241,402,27}),standalone?0x383a3f:0x141a22);
            bool links=advanced.active && advanced.tab==AdvancedPage::effectsTab;
            if(links){
                button(map(AdvancedPage::fxReset),"恢复本页默认",false,.9f);
                button(map(AdvancedPage::fxUndo),"撤销",false,.9f);
            }
            Rect status=map(links?Rect{161,243,84,19}:Rect{12,243,200,19});
            if(failed)label(status,"保存失败",0xff9988,false,.91f);
            else if(homeModified())label(status,"已修改",0xffdb85,false,.91f);
            else if(savedHere)label(status,"已保存",0x9ee6b0,false,.91f);
            button(map(detailStay),"保存",false,.94f);
            button(map(detailExit),"保存并退出",true,.94f);
            if(showHelp && hotAt(map(detailStay)))offer(map(detailStay),tipFor("@stay"));
        };
        if(advanced.active){
            if(showHelp){
                toolHelp(advanced,hotAt,map,offer,homePage<0);
                localKeys([&](int i,Rect r){
                    if(hotAt(map(r)))offer(map(r),tipFor(i==7 || i==8?"@pageKey":i==15?"@censusKey":i==16?"@resetStats":i==17?"@itemStats":i==18?"@mobStats":i==19?"@hsaKey":i==9?"@lockKey":"@localKey"));
                });
            }
            drawAdvanced(rect,label,button,paintLine);
            detailFooter();
            finishHelp();
            if(picker.active)drawColors();
            complete();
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
                detailFooter();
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
            detailFooter();
            finishHelp();
            if(picker.active)drawColors();
            complete();return;
        }
        if(homePage>=0)drawHome(rect,label,button,offer);
#ifdef PEEK_LEGACY_INPUT_FIXTURE
#include "menu_old_draw_fixture.inc"
#endif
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
            if(frame.context)frame={};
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
inline void Integration::connect(std::filesystem::path const& bindings,std::filesystem::path const& modMenuConfig) {
    if(!view || !click || !key) return;
    active.store(nullptr);
    if(!bindings.empty() && !hooked) {
        hooked=MenuText::hook(true)==0;
        if(!hooked) note(25,"Lamium menu integration unavailable");
    }
    std::lock_guard hold(mutex);
    selectHost(hooked?bindings:std::filesystem::path{},modMenuConfig);
    if(!hooked && !bindings.empty())conflicts.connect(bindings,modMenuConfig);
    if(standalone) note(38,"standalone pause settings ready");
    else {
        active.store(this);
        note(21,"Lamium menu support ready");
    }
}
inline void Integration::pause(ll::event::AfterUIRenderEvent& ev,std::string_view name) {
    if(!standalone || pausePass==PausePass::Done) return;
    drawPause(ev,name);
    pausePass=PausePass::Done;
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

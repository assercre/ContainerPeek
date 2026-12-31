#pragma once
#include "ScriptChannel.h"
#include "ClientStartup.h"
#include "ExtraWire.h"
#include "PulseSample.h"
#include "ChestDiagnostics.h"
#include "ReadContainer.h"
#include "Settings.h"
#include "Hud.h"
#include "InspectInput.h"
#include "LamiumMenu.h"
#include "ModMenuHost.h"
#include <mc/deps/input/HIDController.h>
#include <mc/client/game/ClientInstance.h>
#include <ll/api/service/TargetedBedrock.h>
#include "StatueIcons.h"
#include "InventoryHover.h"
#include "Flight.h"
#include "CameraGuide.h"
#include "RouteMarks.h"
#include "VillageWatch.h"
#include "VillageBounds.h"
#include "CreakingLink.h"
#include "MobBars.h"
#include "ReadMobDetails.h"
#include "ClientHistory.h"
#include "ClientChestReturn.h"
#include "ChestAcquire.h"
#include "AnimalPreview.h"
#include "ReadMobFacts.h"
#include "SpawnRules.h"
#include "WaterClock.h"
#include "HeadWater.h"
#include "Performance.h"
#include "SpecialFocus.h"
#include "AreaPanel.h"
#include <mc/world/item/registry/ItemRegistry.h>
#include <mc/world/item/registry/ItemRegistryRef.h>
#include "MobCensus.h"
#include "HsaPanel.h"
#include "HsaHoldDiagnostics.h"
#include "PlaybackClient.h"

namespace peek {
class Client final : public net::IPacketHandler, public script::Sink {
    ClientStartup startup;
    script::ConnectionWith<camera::Capture,camera::WorldSelection,camera::BodySelection,camera::BodyCursor,camera::SpectatorHand,
        camera::FlightInput,camera::HoldPerspective,camera::LookOnly> messages;
    std::atomic_bool cameraOffered=false,rangeOffered=false;
    bool detached=false;
    work::Relay traffic;
    work::Display display,synced;
    bool syncedProgress=true;
    LastSeen history,openedMovie;
    movie::PlaybackClient playback;
    movie::Track replayScreens;
    uint64_t filmGeneration=0;
    bool inMovie=false;
    std::optional<Target> submittedTarget;
    int64_t submittedTick=-1;
    void recordVisible(Preview const& v,std::string_view type,std::optional<Health> hp={}){
        if(!playback.writing.load() || !options.layout.playbackRecord || !options.layout.enabled ||
           diag30::safe.load())return;
        auto s=playback.state();
        if(!movie::recording(s))return;
        if(submittedTick==s.currentTick && submittedTarget==v.target)return;
        submittedTick=s.currentTick;submittedTarget=v.target;
        playback.data.submit(s,v,type,hp);
    }
    ContainerBinding binding;
    mutable std::atomic_bool liveWorld=false;
    void relay(std::optional<camera::Pose> const& pose){
        if(!cameraOffered.load())return;
        if(!pose){
            if(traffic.stop())script::sendView("off");
            return;
        }
        auto now=Clock::now();
        if(!traffic.due(*pose,now))return;
        auto wire=rangeOffered.load()?camera::serializeRange(*pose,int(options.layout.freeCameraDistance)):camera::serialize(*pose);
        if(wire.empty())return;
        script::sendView(std::move(wire));
        traffic.mark(*pose,now);
        note(99,"free camera relay active");
    }
    Clock::time_point nextAck{};
    bool scriptSession=false,scriptLive=false,scriptVillage=false;
    mutable bool remote=false;
    std::filesystem::path status;
    mutable std::atomic<uint64_t> logged=0,more=0,villageNotes=0,movieNotes=0;
    void note(unsigned stage, char const* text) const {
        auto bit=uint64_t{1}<<(stage%64);
        auto& flags=stage<64?logged:stage<128?more:stage<192?villageNotes:movieNotes;
        if ((flags.load(std::memory_order_relaxed)&bit) ||
            (flags.fetch_or(bit,std::memory_order_relaxed)&bit) || status.empty()) return;
        std::ofstream out(status, stage==0 ? std::ios::trunc : std::ios::app);
        if (out) out<<text<<'\n';
    }
    struct Aim {
        Sight sight;
        int64_t actor;
        Clock::time_point time;
        bool camera,progress,machines;
        float distance;
        types::Filter filters;
        uint64_t serial=0;
        DetailRead details{DetailRead::outer};
        std::shared_ptr<Preview const> capture,completed;
        uint64_t features=0;
        bool otherChiefBed=false;
        village::ResidentKey rosterKey{};
    };
    mutable std::mutex mutex;
    std::optional<Aim> aim;
    uint64_t nextAim=0;
    PreviewStream stream;
    mutable std::atomic_bool streamOffered=false;
    mutable wire52::Receiver incoming;
    mutable ChestArrival earlyChest;
    ChestLanding chestLanding;
    ChestRecovery chestRecovery;
    wire52::Backoff localFailures,extraFailures;
    mutable std::atomic_uint generation{};
    unsigned tickGeneration=0;
    std::optional<int> hudDimension;
    extra::FramePace pace;
    Clock::time_point sampledLight{},sampledEntity{};
    float luminance=.5f;
    std::optional<Target> living;
    std::optional<Preview> clientLiving;
    bool route=false;
    InspectChords toolKeys,panelKeys;
    int pageOwner=-1; // automatic, preview, survey, HSA
    int toolPage=0;
    bool showOtherChiefBed() const{
        auto const& l=options.layout;
        return l.tools.showChiefBed && l.villageLine && l.village.bedLink && l.filters.allows("bed");
    }
    uint64_t featureMask() const{
        if(diag30::safe.load())return 0;
        auto const& l=options.layout;
        auto bits=l.tools.flags;
        // Only request this optional village data. The text switch remains
        // independent in Dashboard; no additional flag is sent on the wire.
        if(showOtherChiefBed())bits|=extra::bit(22);
        if(l.village.summary())bits|=extra::bit(23);
        if(l.enabled && l.focus.town && (l.pinKey || (l.focus.special && l.actions.resident(0,l.pinKey))))bits|=extra::bit(22);
        // Reuse any requested resident details. A pin alone never needs
        // the aggregate bed/workstation scan. Keep chief-bed opt-in separate.
        constexpr auto townFields=extra::bit(20)|extra::bit(22)|extra::bit(23)|extra::bit(24)|extra::bit(25);
        if(l.enabled && (l.pinKey || (l.focus.special && l.actions.resident(0,l.pinKey))) && !(bits&townFields))bits|=extra::bit(22);
        // Auxiliary mob data uses the existing living-entity channel, even
        // if equipment/food tips themselves are switched off in the HUD.
        if(l.showProgress || l.creakingLine || l.filters.allows("creaking_heart") || l.filters.allows("mob_retention",true))bits|=extra::bit(26);
        if(!route)bits&=~extra::bit(19);
        if(!l.machineDetails)bits&=~(extra::bit(20)-extra::bit(8));
        if(!l.showProgress)bits&=~(extra::bit(36)-extra::bit(30));
        return bits;
    }
    void forgetTools(){
        route=false;toolKeys.clear();panelKeys.clear();pageOwner=-1;toolPage=0;
        hsaHold={};
        if(spawnAreas.active.load(std::memory_order_relaxed))spawnAreas.clear();
        // An inventory or pause screen suspends the HUD, but keeps its special lock.
        // Keep the same request serial so a validated lock can resume off crosshair.
        if(!inactiveHud.load(std::memory_order_relaxed)){special={};selection={};survey.stop();}
        else special.next={};
        camera::focusTracking=false;camera::hideSelection=false;
        clientLiving.reset();living.reset();pace={};sampledLight=sampledEntity={};
    }
    bool renewStream=false;
    // Do not hold the HUD lock while dispatching network events.
    void updateInterest(bool enabled){
        if(!streamOffered.load() && acceptPreviews.load()==enabled)return;
        std::string request;
        {
            std::lock_guard lock(mutex);
            if(streamOffered.exchange(false) || (stream.active() && stream.paused==enabled)){
                request=stream.advance(enabled);
                renewStream=false;latest.reset();
            }
        }
        if(!request.empty())script::sendInterest(std::move(request));
    }
    mutable std::shared_ptr<Preview const> latest;
    mutable Clock::time_point arrived{};
    Hud hud,inventoryHud;
    bool standalonePreview=true;
    InspectInput pointer;
    Settings options;
    menu::Integration settingsMenu;
    ll::event::ListenerPtr filmTick,tick,render,inventoryStart,overlayEnd,leave,mouse,hotkey;
    TogglePress press,pinPress,flightPress{true},linkPress{true};
    ChordModifiers gameMods;
    camera::FlightRig rig;
    PlanCache plans;
    PanelMotion motion;
    ChestLatency chestLatency;
    chestdiag::Tracker chestTracker;
    ChestReturn recentChests;
    LiveChest liveChest;
    ChestPin chestPin;
    livestock::Arrival animalArrival;
    // Snow exposure queries can touch several chunk/biome maps. Reuse their
    // immutable results at high refresh rates, never a pointer into a world.
    struct SnowSample {
        std::optional<Target> target;
        uint64_t tick{};
        livestock::Facts value{};
    } snowSample;
    struct DetailSample {
        Target target{};
        uint64_t tick{};
        unsigned world{};
        int flags=-1;
        bool tame=false;
        livestock::Details value{};
    } detailSample;
    livestock::Facts readFacts(Target t,Actor const& actor,std::string_view species,ExtraData const& data,bool tame){
        if(species!="snow_golem")return livestock::observe(actor,species,data,tame);
        auto tick=actor.getLevel().getCurrentTick().tickID;
        if(snowSample.target!=t || snowSample.tick!=tick)
            snowSample={t,tick,livestock::observe(actor,species,data,tame)};
        return snowSample.value;
    }
    village::WaterClock waterClock;
    camera::VillageMotion villageMotion,heartMotion;
    village::Watch villageWatch;
    camera::SpecialFocus special;
    camera::SurveySelection selection;
    camera::SpecialFocusLink specialLink;
    area::Panel survey;
    area::Census census;
    TogglePress censusPress,resetStatsPress,itemStatsPress,mobStatsPress,hsaPress;
    hsa::Panel spawnAreas;
    hsa::HoldDiagnostics hsaHold;
    Performance stats;
    AltTimings altTimings;
    std::filesystem::file_time_type guideVersion{};
    bool guideReady=false,syncedMachines=true;
    struct Frozen {
        std::shared_ptr<Preview const> view;
        std::string type;
        std::optional<BlockInfo> age;
        bool historical=false;
        uint64_t tracked=0,observed=UINT64_MAX;
        Clock::time_point captured{};
        // Movement never invalidates the pinned inventory, its icons or the layout plan.
        std::optional<village::Info> live;
        bool viaSpecial=false;
        void follow(Level& level){
            if(!tracked || !view || !view->resident)return;
            auto tick=level.getCurrentTick().tickID;
            if(observed==tick)return;
            observed=tick;
            auto updated=live?*live:*view->resident;
            auto* a=level.getRuntimeEntity(ActorRuntimeID{tracked},false);
            if(a && a->getRuntimeID().rawID==tracked && a->isInWorld() && a->isAlive() &&
               int(a->getDimensionId())==view->target.dim && village::villager(types::base(a->getTypeName()))){
                if(updated.site()){updated.runtime=tracked;updated.state=village::State::Linked;}
                updated.job=village::jobOf(*a);
                village::position(updated,a->getFeetBlockPos());
            }else{
                updated.state=village::State::LastKnown;
                updated.runtime=0;updated.job=village::unknown;
            }
            live=updated;
        }
    } pin;
    bool pinNow=false;
    struct MachineMerge {
        std::weak_ptr<Preview const> source;
        std::shared_ptr<Preview const> output;
        Clock::time_point retry{};
    } merged;
    LamiumKeys lamiumKeys;
    std::atomic_bool hostChanged=false;
    using Registry=ll::mod::ModManagerRegistry;
    std::optional<Registry::CallbackId> onEnableMod,onDisableMod;
    Shortcut lastBinding{0,0};
    int lastInspect=-1,activeInspect=0;
    KeyCheck currentCheck;
    std::string notice;
    Clock::time_point noticeUntil{};
    void connectIcons(bool linked) {
        releaseFlight();flightPress.clear();
        standalonePreview=!linked;
        camera::listen.store(linked);
        camera::forget();
        display.reset();synced.reset();
        hud.clear();
        inventoryHud.clear();
        if(!inventoryTip::connect(!linked)) note(75,"standalone inventory tooltip unavailable");
        else if(!linked) note(76,"standalone inventory tooltip ready");
        if(!statues::connect(linked)) note(63,"Lamium statue route unavailable");
    }
    void syncHost() {
        auto mod=Registry::getInstance().getMod("Lamium");
        std::filesystem::path bindings;
        if(mod && mod->isEnabled()) bindings=mod->getConfigDir()/"settings.json";
        connectIcons(!bindings.empty());
        std::filesystem::path modMenuConfig;
        if(auto menu=Registry::getInstance().getMod("ModMenuBE");menu && menu->isEnabled())
            modMenuConfig=menu->getConfigDir()/"config.json";
#ifdef LL_PLAT_C
        else if(!menu)
            modMenuConfig=preloadedModMenuConfig();
#endif
        settingsMenu.connect(bindings,modMenuConfig);
        lamiumKeys.connect(bindings,modMenuConfig);
        currentCheck={}; lastInspect=-1;activeInspect=0; noticeUntil={};
    }
    void keyEvent(ll::event::KeyInputEvent& e) {
        auto vk=e.keyCode();
        bool modifier=modBit(vk)!=0;
        bool switchCam=!flightMouseKey(vk) && flightPress.matches(vk);
        if(!modifier && !toolKeys.listens(vk) && !panelKeys.listens(vk) && !press.matches(vk) && !pinPress.matches(vk) && !censusPress.matches(vk) && !resetStatsPress.matches(vk) && !itemStatsPress.matches(vk) && !hsaPress.matches(vk) && !mobStatsPress.matches(vk) && !villageWatch.matches(vk) && !linkPress.matches(vk) && !switchCam)return;
        auto held=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
        if(!e.isDown()){
            toolKeys.observe(vk,false,false,held);panelKeys.observe(vk,false,false,held);
            if(modifier){gameMods.observe(vk,false);return;}
            // Releases always reach Bedrock, even for keys held before takeoff.
            press.observe(vk,false,0,false);pinPress.observe(vk,false,0,false);censusPress.observe(vk,false,0,false);resetStatsPress.observe(vk,false,0,false);
            itemStatsPress.observe(vk,false,0,false);mobStatsPress.observe(vk,false,0,false);hsaPress.observe(vk,false,0,false);
            villageWatch.observe(vk,false,0,false);
            flightPress.observe(vk,false,0,false);linkPress.observe(vk,false,0,false);return;
        }
        auto c=ll::service::getClientInstance();
        bool game=c && !e.controller().mTextboxIsFocused && !e.controller().mTextboxIsSelected
                  && c->isInGameInputEnabled() && c->getLocalPlayer() && gameplayTop(c->getScreenName())
                  && menu::foregroundGame();
        panelKeys.observe(vk,true,game,held);
        toolKeys.observe(vk,true,game,held,toolKeys.routeKey(vk)?gameMods.snapshot(heldModifiers()):0);
        if(!game)gameMods.clear();
        if(modifier){
            if(game)gameMods.observe(vk,true);
            return;
        }
        // Capture modifiers once for all binds before the queued release can
        // arrive. Only the main-key event can enqueue a gameplay command.
        auto mods=gameMods.snapshot(heldModifiers());
        if(switchCam && game && !(mods&4) && (!mods || camera::flight.enabled())){
            flightPress.observe(vk,true,0,true);
            e.cancel();return;
        }
        if(!flightMouseKey(vk) && linkPress.matches(vk))linkPress.observe(vk,true,mods,game);
        if(press.matches(vk))press.observe(vk,true,mods,game);
        if(pinPress.matches(vk))pinPress.observe(vk,true,mods,game);
        if(itemStatsPress.matches(vk))itemStatsPress.observe(vk,true,mods,game);
        if(hsaPress.matches(vk))hsaPress.observe(vk,true,mods,game);
        if(mobStatsPress.matches(vk))mobStatsPress.observe(vk,true,mods,game);
        if(resetStatsPress.matches(vk))resetStatsPress.observe(vk,true,mods,game);
        if(censusPress.matches(vk))censusPress.observe(vk,true,mods,game);
        if(villageWatch.matches(vk))villageWatch.observe(vk,true,mods,game);
    }
    bool releaseFlight(bool worldGone=false){
        bool had=camera::flight.stop();
        if(!rig.engaged())return had;
        auto c=ll::service::getClientInstance();
        rig.release(c?&*c:nullptr,worldGone);
        return true;
    }
    void endFlight(){
        if(releaseFlight()){
            camera::forget();detached=false;
            clear(Reset::ViewChange);
            note(115,"built-in camera released");
        }
    }
    template<class Notify>
    void flightFrame(IClientInstance& client,LocalPlayer& player,Clock::time_point now,bool keyScan,Notify notify){
        auto const& l=options.layout;
        Shortcut key{l.flightKey,0};
        bool offered=camera::chooseInternal(l.cameraMode,!standalonePreview);
        bool allowed=offered && validFlightKey(key.key) &&
                     key.key!=l.pinKey && key.key!=options.toggleKey && key.key!=options.inspectKey;
        if(allowed && (keyScan || key.key!=checkedFlight)){
            checkedFlight=key.key;
            flightBlocked=lamiumKeys.checkFlight(key.key,options.inspectKey).blocked;
        }
        if(!allowed || flightBlocked){
            if(checkedFlight<0 && !rig.engaged() && !camera::flight.enabled())return;
            flightPress.clear();endFlight();
            if(!allowed)checkedFlight=-1;
            return;
        }
        bool binding= !flightPress.matches(key.key);
        flightPress.bind(key);
        auto& fly=camera::flight;
        bool side=flightMouseKey(key.key);
        auto held=[](int k){return k && (GetAsyncKeyState(k)&0x8000)!=0;};
        if(side){
            // Some mice report XBUTTON only to Windows. Feeding both sources
            // through the same edge latch avoids switching twice on one press.
            DWORD pid=0;
            GetWindowThreadProcessId(GetForegroundWindow(),&pid);
            if(pid!=GetCurrentProcessId()){flightPress.clear();endFlight();return;}
            flightPress.observe(key.key,held(key.key),0,!binding && (!heldModifiers() || fly.enabled()));
        }
        bool requested=flightPress.take(key);
        if(!requested && !fly.enabled() && !rig.pending())return;
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid!=GetCurrentProcessId()){endFlight();return;}
        if(requested && rig.engaged()){
            endFlight();notify("已回到人物视角");return;
        }
        if(!fly.enabled() && !standalonePreview && camera::lamiumActive(player)){
            endFlight();
            if(requested)notify("请先关闭 Lamium 自由摄像机");
            return;
        }
        const int dim=int(player.getDimensionId());
        auto failed=[&]{
            endFlight();notify("镜头暂时无法开启，请切到第一人称再试");
            note(116,"native camera unavailable, player view restored");
        };
        try{
            if(requested && !rig.start(client,player,now)){failed();return;}
            if(rig.pending()){
                auto result=rig.acquire(client,player,now);
                if(result==camera::FlightRig::Status::Wait)return;
                camera::Pose start{dim,camera::bodyEye(player),camera::point(player.getViewVector())};
                if(result!=camera::FlightRig::Status::Ready || !fly.begin(&client,start,now)){failed();return;}
                clear(Reset::ViewChange);camera::forget();
                notify("内置镜头已开启");
                note(114,"native camera attached");
            }
            auto delta=fly.update(&client,dim,l.flightSpeed,activeInspect && held(activeInspect),now);
            if(!delta || !rig.move(client,player,*delta))endFlight();
        }catch(...){failed();}
    }
    bool flightBlocked=false;
    int checkedFlight=-1,checkedLink=-1;
    bool linkBlocked=false;
    void clearShortcutInput(){
        gameMods.clear();toolKeys.clear();panelKeys.clear();censusPress.clear();resetStatsPress.clear();itemStatsPress.clear();mobStatsPress.clear();hsaPress.clear();press.clear();pinPress.clear();linkPress.clear();
        villageWatch.pin.clear();villageWatch.write.clear();villageWatch.erase.clear();
        villageWatch.releaseTarget.clear();villageWatch.releasePerson.clear();villageWatch.releaseAll.clear();
        pinNow=false;
    }
    void reconcileKeyboard(){
        if(gameMods.active())gameMods.reconcile(heldModifiers());
        auto held=[](int key){return (GetAsyncKeyState(key)&0x8000)!=0;};
        for(auto gate:{&press,&linkPress,&flightPress,&pinPress,&censusPress,&resetStatsPress,&itemStatsPress,&mobStatsPress,&hsaPress,&villageWatch.pin,&villageWatch.write,&villageWatch.erase,
                       &villageWatch.releaseTarget,&villageWatch.releasePerson,&villageWatch.releaseAll})
            if(int key=gate->pressedKey();key && !flightMouseKey(key))gate->reconcile(key,held(key));
    }
    void toggleFrame(MinecraftUIRenderContext& ui,float w,float h,bool playable) {
        if(!playable || !menu::foregroundGame()){
            chestPin={};
            clearShortcutInput();flightPress.clear();endFlight();return;
        }
        reconcileKeyboard();
        auto now=Clock::now();
        Shortcut chosen{options.toggleKey,options.toggleModifiers};
        press.bind(chosen);
        Shortcut fixed{options.layout.pinKey,0};
        pinPress.bind(fixed);
        itemStatsPress.bind(Shortcut::unpack(options.layout.itemStatsKey));
        mobStatsPress.bind(Shortcut::unpack(options.layout.mobStatsKey));
        hsaPress.bind(Shortcut::unpack(options.layout.hsaKey));
        resetStatsPress.bind(Shortcut::unpack(options.layout.resetStatsKey));
        censusPress.bind(Shortcut::unpack(options.layout.census.key));
        pinNow=pinPress.take(fixed) && options.layout.enabled;
        if(chestPin.cancelRepeated(pinNow))pinNow=false;
        bool request=press.take(chosen);
        Shortcut link{options.layout.villageKey,0};
        bool linkRequest=linkPress.take(link);
        auto notify=[&](std::string text){notice=loc::text(text,options.layout.language);noticeUntil=now+std::chrono::milliseconds(2100);};
        bool keyScan=lamiumKeys.refresh(request || linkRequest) || chosen!=lastBinding || options.inspectKey!=lastInspect;
        if(keyScan) {
            activeInspect=lamiumKeys.checkInspect(options.inspectKey).blocked?0:options.inspectKey;
            auto check=lamiumKeys.check(chosen,options.inspectKey);
            if(check.blocked && (!currentCheck.blocked || check.message!=currentCheck.message || chosen!=lastBinding))
                notify("预览开关键暂停 · "+check.message);
            else if(!check.blocked && currentCheck.blocked && chosen==lastBinding)
                notify("容器预览 · 快捷键已恢复");
            lastBinding=chosen;lastInspect=options.inspectKey;currentCheck=std::move(check);
        }
        if(options.layout.enabled)
            toolKeys.bind(activeInspect,options.layout.actions.detail,options.layout.actions.directRoute);
        else toolKeys.clear();
        if(options.layout.enabled && activeInspect && (selection.target || options.layout.focus.showHsa()))
            panelKeys.bind(activeInspect,{0,37,39,0});
        else panelKeys.clear();
        // Keep Lamium and existing bindings in control if a profile changes while playing.
        if(keyScan || checkedLink!=link.key){
            checkedLink=link.key;
            linkBlocked=lamiumKeys.checkFlight(link.key,options.inspectKey).blocked;
        }
        bool listen=options.layout.enabled && link.key && !linkBlocked && link.key!=fixed.key &&
                    link.key!=chosen.key && link.key!=options.layout.flightKey;
        linkPress.bind(listen?link:Shortcut{0,0});
        if(linkRequest && !request && linkPress.matches(link.key)){
            bool next=!options.layout.villageLine;
            if(saveVillageLine(options.file,link,next)){
                options.layout.villageLine=next;
                options.next={};
                if(!next){camera::clearSite();villageMotion={};}
                notify(next?"村民连线已开启":"村民连线已关闭");
            }else notify("容器预览 · 设置已变动或保存失败");
        }
        if(auto player=ui.mClient.getLocalPlayer())flightFrame(ui.mClient,*player,now,keyScan,notify);
        if(pinNow){
            if(lamiumKeys.modMenuUses(fixed.key)){pinNow=false;notify("冲突 · ModMenuBE 模组列表");}
            else if(pin.view){pin={};pinNow=false;notify("已取消固定");}
            else if(fixed.key==chosen.key || lamiumKeys.check(fixed,options.inspectKey).blocked){
                pinNow=false;notify("固定预览键冲突，请在设置里改绑");
            }
        }
        if(request) {
            if(currentCheck.blocked) {notify("预览开关键暂停 · "+currentCheck.message);note(35,"Lamium hotkey conflict suppressed");}
            else {
                bool next=!options.layout.enabled;
                if(saveEnabled(options.file,chosen,next)) {
                    options.layout.enabled=next;
                    options.next={};
                    notify(next?"容器预览已开启":"容器预览已关闭");
                    if(next)note(36,"preview enabled by shortcut");
                    else note(37,"preview disabled by shortcut");
                } else notify("容器预览 · 设置已变动或保存失败");
            }
        }
        if(now>=noticeUntil || w<50 || h<60)return;
        float width=std::min(w-8,std::max(106.f,20+loc::width(notice)*.90f));
        float x=(w-width)*.5f,y=std::max(2.f,h-64);
        ui.fillRectangle({x,x+width,y,y+16},mce::Color(0x14201du),.88f);
        ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
        auto align=ui::TextAlignment::Center;
        TextMeasureData style{std::min(.90f,(width-6)/std::max(1.f,loc::width(notice))),0.f,false,false,true,align};
        CaretMeasureData caret{-1,false};
        ui.drawDebugText({x,x+width,y+3,y+15},std::string(notice),mce::Color(0xffffffu),1.f,align,style,caret);
        ui.flushText(0,std::nullopt);
    }
    bool channel=false;
    bool sawHud=false, sawPreview=false;
    Vanilla::Warmup textures;
    std::atomic_bool restartTextures=true;
    std::atomic_bool acceptPreviews=false;
    // Hidden gameplay is temporary. Keep the user's setting, negotiated
    // capabilities and local history, but skip reads for the discarded aim.
    std::atomic_bool inactiveHud=false;
    bool readingPreviews() const {
        return acceptPreviews.load() && !inactiveHud.load(std::memory_order_relaxed);
    }
    void syncPreviewState(){
        bool enabled=options.layout.enabled;
        textures.setEnabled(enabled);
        if(enabled){
            auto f=featureMask();
            std::lock_guard guard(mutex);
            if(stream.extras && stream.features!=f){stream.features=f;streamOffered=true;}
        }
        updateInterest(enabled);
        if(acceptPreviews.load()==enabled)return;
        acceptPreviews.store(enabled);
        if(!enabled){
            history.reset();
            clear();
            inventoryTip::reset();
            inventoryHud.clear();
        }
    }
    void publish(std::optional<Preview> data, bool isRemote=false) const {
        if(isRemote && data)liveWorld=true;
        remote=isRemote;
        if (!data) { latest.reset(); return; }
        if (!latest || *latest!=*data) latest=std::make_shared<Preview const>(std::move(*data));
        arrived=Clock::now();
    }
    // Called with the receiver mutex held. A completed, current sequence
    // can precede the first HUD observation of its new double chest.
    void acceptDecoded(std::optional<Preview> view) const {
        if(incoming.resync)streamOffered=true;
        if(!view)return;
        earlyChest={};
        if(aim && matches(*view,aim->sight))publish(std::move(view),true);
        else if(remote && (!aim || (!aim->camera && !aim->capture && !aim->rosterKey.id))){
            auto at=Clock::now();
            if(aim && latest && latest->mate)
                earlyChest.observe(*view,*latest,aim->sight,incoming.revision,incoming.sequence,aim->actor,at);
            else earlyChest=chestLanding.observe(*view,latest.get(),incoming.revision,incoming.sequence,at);
        }
    }
    // A new viewpoint invalidates ray-dependent work, not an accepted lock.
    // AwaitPose must also leave capture armed so the renderer can supply a frame.
    enum class Reset { Session, ViewChange, AwaitPose };
    void clear(Reset reason=Reset::Session) {
        liveChest={};chestPin={};
        recentChests.clear();
        chestTracker.leave();
        mobBars.reset();
        animalArrival={};
        if(reason==Reset::Session){
            forgetTools();
            pin={};specialLink={};
        }else if(reason==Reset::ViewChange){
            clientLiving.reset();living.reset();pace={};sampledLight=sampledEntity={};
            special.next={};
        }
        camera::stopHeartTracking();
        camera::clearSite();motion={};villageMotion={};heartMotion={};
        villageWatch.pin.clear();villageWatch.write.clear();villageWatch.erase.clear();
        villageWatch.releaseTarget.clear();villageWatch.releasePerson.clear();villageWatch.releaseAll.clear();
        linkPress.clear();merged={};pinNow=false;
        if(reason!=Reset::AwaitPose && camera::needView.load(std::memory_order_relaxed))camera::forget();
        if(camera::guideOwner.load(std::memory_order_relaxed))camera::guideOwner=nullptr;
        display.reset();synced.reset();
        relay({});
        pointer.reset();
        std::lock_guard lock(mutex);
        earlyChest={};chestLanding={};chestRecovery={};
        // A suspended receiver skips deltas even if the last view was pinned
        // or had no aim. Resume on a fresh revision, not a partial inventory.
        if(stream.active() && !stream.paused && (aim || inactiveHud.load(std::memory_order_relaxed)))renewStream=true;
        aim.reset();
        latest={};
        hud.clear();
    }
    void exitLevel() {
        submittedTick=-1;submittedTarget.reset();playback.forgetLegacy();
        openedMovie.reset();replayScreens.clear();inMovie=false;
        playback.replay=false;playback.writing=false;
        {std::lock_guard guard(playback.data.lock);playback.data.queued={};}
        liveChest={};chestPin={};
        recentChests.clear();
        chestTracker.leave();
        gameMods.clear();
        hudDimension.reset();
        special={};selection={};specialLink={};villageWatch.reset();survey.stop(true);census={};censusPress.clear();resetStatsPress.clear();itemStatsPress.clear();mobStatsPress.clear();hsaPress.clear();
        spawnAreas.clear(true);
        animalArrival={};waterClock={};snowSample={};
        forgetTools();
        ++generation;
        extra::clearSignalCaches();extra::clearNatureCaches();
        stats={};chestLatency={};perf209::drain();
        if(options.layout.tools.on(50)){plans={};altTimings={};hud.dashboard={};}
        camera::clearSite();motion={};villageMotion={};heartMotion={};
        more.fetch_and((uint64_t{1}<<(120-64))-1,std::memory_order_relaxed);
        releaseFlight(true);flightPress.clear();checkedFlight=-1;
        binding={};
        history.reset();liveWorld=false;
        hud.resetPack();inventoryHud.resetPack();
        acceptPreviews.store(false);
        restartTextures.store(true);
        camera::forget();
        display.reset();synced.reset();
        cameraOffered=false; rangeOffered=false; traffic.stop(); detached=false;
        inventoryTip::reset();
        inventoryHud.clear();
        press.clear();pinPress.clear();linkPress.clear();pin={};merged={};guideReady=false;pinNow=false;
        pointer.reset();
        std::lock_guard lock(mutex);
        aim.reset();
        latest.reset();
        stream={};incoming={};earlyChest={};chestLanding={};chestRecovery={};streamOffered=false;renewStream=false;
        scriptSession=scriptLive=scriptVillage=false;
        remote=false;
        nextAck={};
        hud.clear();
    }
    void received(std::string_view key,std::string_view value) override {
        if(key==script::interest && (value=="?s" || value=="?s2" || value.starts_with("H "))){
            if(value=="?s" || value=="?s2" || readingPreviews())spawnAreas.receive(value);
            return;
        }
        if(key==script::interest && (value=="?a" || value=="?a2" || value.starts_with("A "))){
            if(value=="?a" || value=="?a2" || readingPreviews() || (survey.running.load() && !playback.replay.load()))survey.receive(value);
            return;
        }
        if(key==script::interest && (value=="?" || value=="?h" || value=="?x" || value=="?w" || value=="?p")){
            {std::lock_guard lock(mutex);stream.vitals|=value!="?";stream.pulses|=value=="?p";
             stream.wide|=value=="?w" || stream.pulses;stream.extras|=value=="?x" || stream.wide;}
            streamOffered=true;
            return;
        }
        if(key==script::offer && (value=="1" || value=="2")){
            rangeOffered=value=="2";
            cameraOffered=true;
            note(98,"server supports camera relay");
            return;
        }
        if (key==script::hello && (value==script::version || value=="6" || value=="5" || value=="4" || value=="3" || value=="2" || value=="1")) {
            {
                std::lock_guard lock(mutex);
                auto now=Clock::now();
                if (now<nextAck) return;
                scriptSession=true;scriptVillage=value==script::version;scriptLive=scriptVillage || value=="6" || value=="5";
                nextAck=now+std::chrono::seconds(1);
            }
            note(1,"script greeting received");
            script::acknowledge(value);
            note(2,"script channel acknowledged");
        } else if (key==script::slots) {
            if(!readingPreviews())return;
            std::lock_guard lock(mutex);
            if (!scriptSession || !readingPreviews() || !stream.consume(value))return;
            if(stream.extras && stream.active()){
                auto v=incoming.read(value,true,stream.revision,stream.wide,stream.pulses);
                acceptDecoded(std::move(v));
                return;
            }
            if (auto view=fromText(value,scriptLive,scriptVillage,stream.active(),stream.vitals)) {
                if(stream.active() && (!aim || !matches(*view,aim->sight)))return;
                publish(std::move(view),true);
                note(3,"remote preview decoded via script channel");
            } else note(4,"invalid preview ignored");
        }
    }
    void handle(NetworkIdentifier const&, NetEventCallback&, net::PacketSide side, net::Packet const& packet) const override {
        if (side!=net::PacketSide::Client || !readingPreviews()) return;
        std::string_view data;
        bool villageCap=packet.getRuntimeId()==VillagePacket::id;
        bool transport=packet.getRuntimeId()==TransportPacket::id;
        bool realtime=villageCap || transport || packet.getRuntimeId()==LivePacket::id;
        if(villageCap)data=static_cast<VillagePacket const&>(packet).data;
        else if(transport)data=static_cast<TransportPacket const&>(packet).data;
        else if(realtime)data=static_cast<LivePacket const&>(packet).data;
        else if (packet.getRuntimeId()==InfoPacket::id) data=static_cast<InfoPacket const&>(packet).data;
        else if (packet.getRuntimeId()==StoragePacket::id) {
            data=static_cast<StoragePacket const&>(packet).data;
            note(60,"storage protocol received");
        } else if (packet.getRuntimeId()==DetailsPacket::id) data=static_cast<DetailsPacket const&>(packet).data;
        else if (packet.getRuntimeId()==SnapshotPacket::id) data=static_cast<SnapshotPacket const&>(packet).data;
        else return;
        bool withHealth=false;
        uint32_t revision;
        {
            std::lock_guard lock(mutex);
            if(!readingPreviews() || !stream.consume(data))return;
            if(stream.extras && stream.active()){
                auto v=incoming.read(data,false,stream.revision,stream.wide,stream.pulses);
                acceptDecoded(std::move(v));
                return;
            }
            revision=stream.revision;withHealth=stream.vitals;
        }
        if (auto view=decode(data,realtime,villageCap,revision!=0,withHealth)) {
            std::lock_guard lock(mutex);
            if(!readingPreviews() || stream.revision!=revision ||
               (revision && (!aim || !matches(*view,aim->sight))))return;
            publish(std::move(view),true);
            note(5,"remote preview decoded via LeviLamina");
        }
    }
    void localTick(Level& level) {
        if(playback.replay.load())return;
        if(survey.running.load(std::memory_order_relaxed)){
            try{survey.local(level);}catch(...){note(104,"area sample unavailable");}
        }
        if(!readingPreviews())return;
        liveWorld.store(true,std::memory_order_relaxed);
        try{spawnAreas.local(level);}catch(...){note(175,"structure survey unavailable");}
        // This event only runs for the integrated server. The HUD passes a
        // value copy of the actual crosshair target. No server object escapes.
        std::optional<Aim> a;
        {
            std::lock_guard lock(mutex);
            if(!aim || aim->completed)return;
            a=aim;
        }
        if (!a || Clock::now()-a->time>std::chrono::milliseconds(250)) return;
        auto player=level.getPlayer(ActorUniqueID{a->actor});
        if (!player) {
            level.forEachPlayer([&](Player& candidate) {
                if (candidate.mIsHostingPlayer) player=&candidate;
                return player==nullptr;
            });
        }
        if (!player || !player->isAlive() || !player->isInWorld() || int(player->getDimensionId())!=a->sight.dim) return;
        auto& region=player->getDimensionBlockSource();
        auto checked=a->sight;
        if(a->camera){
            thread_local work::Ray localRay;
            camera::Pose pose{checked.dim,checked.eye,checked.direction};
            checked=localRay.trace(camera::life.load(),level.getCurrentTick().tickID,Clock::now(),pose,
                [&]{return camera::pick(*player,pose,a->distance);},int(a->distance));
            note(101,"integrated server traced free camera");
        }
        auto target=aimAt(region,checked);
        if (!target) return;
        if(a->rosterKey.id){
            if(*target!=forEntity(checked.dim,a->rosterKey.runtime))return;
            auto* selected=level.getRuntimeEntity(ActorRuntimeID{a->rosterKey.runtime},false);
            if(village::Watch::identity(selected,checked.dim)!=a->rosterKey || selected->isInvisible())return;
        }
        if(!a->camera && entityTarget(*target)) {
            auto hit=player->traceRay(float(bodyReach),true,true);
            if(playerSight(*player,hit,bodyReach).direct!=target) return;
        } else if(!a->camera) {
            auto head=player->getHeadPos();
            float x=head.x-target->x-.5f,y=head.y-target->y-.5f,z=head.z-target->z-.5f;
            if (x*x+y*y+z*z>49.f) return;
        }
        // Read large, slow-changing inventories less often, but keep hoppers,
        // circuits, moving entities and the very first sample on the fast path.
        if(extra::enabled(a->features,45) && !entityTarget(*target)){
            auto const& kind=region.getBlock(BlockPos{target->x,target->y,target->z}).getTypeName();
            auto key=types::key(kind);
            if(key=="chest" || key=="trapped_chest" || key=="copper_chest" || key=="shulker_box" ||
               key=="barrel" || key=="ender_chest" || key=="chiseled_bookshelf" || key=="jukebox"){
                std::lock_guard guard(mutex);
                if(!a->capture && !remote && latest && latest->target==*target && !a->details.missing(*latest) && Clock::now()-arrived<std::chrono::milliseconds(95))return;
            }
        }
        if(a->filters.needsTargetCheck()){
            if(entityTarget(*target)){
                auto entity=level.getRuntimeEntity(ActorRuntimeID{runtimeId(*target)},false);
                if(!entity || !a->filters.allows(types::actorDisplayId(*entity),true))return;
            }else{
                auto const& block=region.getBlock(BlockPos{target->x,target->y,target->z});
                if(!a->filters.allows(block.getTypeName(),false,chestMate(region,*target).has_value()))return;
            }
        }
        if(a->capture && *target!=a->capture->target)return;
        std::optional<Preview> result;
        if(auto current=generation.load();current!=tickGeneration){
            tickGeneration=current;localFailures={};extraFailures={};localPulses={};
        }
        if(extra::enabled(a->features,52) && localFailures.skip(*target,Clock::now()))return;
        perf209::Timer worldRead{entityTarget(*target)?perf209::Village:perf209::Inventory,extra::enabled(a->features,51)};
        try{result=inspect(*player,*target,true,a->machines,true,a->details);}
        catch(...){localFailures.failed(*target,Clock::now());return;}
        if(a->capture){
            if(result && DetailRead::completePin(*result,*a->capture)){
                auto full=std::make_shared<Preview const>(std::move(*result));
                std::lock_guard lock(mutex);
                if(aim && aim->capture==a->capture)aim->completed=std::move(full);
            }
            return;
        }
        if(entityTarget(*target)){
            auto animal=level.getRuntimeEntity(ActorRuntimeID{runtimeId(*target)},false);
            if(animal && int(animal->getDimensionId())==target->dim && animal->getRuntimeID().rawID==runtimeId(*target)){
                if(a->progress && (!result || !result->resident))if(auto age=animalData(*animal,true)){
                    if(!result){
                        result=Preview{*target,false,{}};
                        result->info=age;
                    } else result->localAge=age;
                    if(!age->level && !result->pendingLoot){
                        addBreedInfo(*animal,result->machine);
                        auto const& r=result->machine.readout;
                        if(r.kind!=Meter::Breed)note(126,"adult: no eligible breed reading");
                        else if(!r.values[0] && !r.values[1])note(127,"adult: breeding ready");
                        else note(119,"adult: active breeding timer");
                    }
                }
                attachHealth(result,*animal,*target);
            }
        }
        if(!extra::enabled(a->features,52) || !extraFailures.skip(*target,Clock::now())){
            try{extra::enrich(*player,*target,result,a->features,a->otherChiefBed);}
            catch(...){
                ++diag30::faults;
                extraFailures.failed(*target,Clock::now());
                // Match the server: keep the base preview, discard incomplete optional rows and marks.
                if(result)result->extra={};
            }
        }
        std::lock_guard lock(mutex);
        if (!aim || aim->serial!=a->serial || aim->capture || aim->actor!=a->actor || aim->camera!=a->camera) return;
        if (result && matches(*result,aim->sight)){
            if(extra::PulseSample::eligible(*result,a->features))
                localPulses.sample(*result,a->features,level.getCurrentTick().tickID,Clock::now());
            publish(std::move(result));
        }
        else if (!result && aim->sight.direct==*target) publish({});
    }
    extra::PulseSample localPulses;
    camera::MobBars mobBars;
    camera::SightCache overlayCache;
    void renderMovie(ll::event::AfterUIRenderEvent& ev,PlaybackState const& s){
        auto& l=options.layout;
        if(!l.enabled || !l.playbackPreview || diag30::safe.load() || !movie::visible(s))return;
        note(s.cameraMode==PLAYBACK_CAMERA_FIRST_PERSON?192:193,
            s.cameraMode==PLAYBACK_CAMERA_FIRST_PERSON?"Playback follow HUD active":"Playback editor HUD active");
        auto& screen=ev.screenView();
        auto& ui=ev.uiRenderContext();
        auto& client=ui.mClient;
        auto p=client.getLocalPlayer();
        if(!p || !p->isInWorld() || !gameplayTop(client.getScreenName()))return;
        note(194,"Playback client HUD ready");
        if(restartTextures.exchange(false))textures={};
        auto now=Clock::now();
        if(textures.pending)textures.poll(ui,now);
        camera::needView=true;
        camera::Rendered shot;
        {std::lock_guard guard(camera::frameMutex);shot=camera::frame;}
        if(shot.owner!=&client || shot.internal || shot.when>now || now-shot.when>std::chrono::milliseconds(250))return;
        auto const& size=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
        float w=size.x>32?size.x:screen.mSize->x,h=size.y>32?size.y:screen.mSize->y;
        if(w<=32 || h<=32)return;
        camera::Pose pose{int(p->getDimensionId()),shot.eye,shot.forward};
        if(!camera::valid(pose))return;
        camera::previewDistance.store(int(l.freeCameraDistance),std::memory_order_relaxed);
        // Playback keeps the followed actor separate from the local observer.
        // Ignore only the actor whose eyes we are looking through.
        auto followed=s.cameraMode==PLAYBACK_CAMERA_FIRST_PERSON ?
            uint64_t(s.followedActorRuntimeId?s.followedActorRuntimeId:s.recordedPlayerRuntimeId):0;
        note(195,"Playback view captured");
        auto ray=camera::worldPick(*p,pose,shot.when,followed);
        if(!ray.direct)return;
        auto t=*ray.direct;
        auto& level=p->getLevel();
        auto& region=p->getDimensionBlockSource();
        Actor* actor=nullptr;
        Block const* block=nullptr;
        std::string_view type;
        if(entityTarget(t)){
            actor=level.getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false);
            if(!actor || !actor->hasRuntimeID() || actor->getRuntimeID().rawID!=runtimeId(t) || actor->isPlayer())return;
            type=types::actorDisplayId(*actor);
        }else{
            BlockPos pos{t.x,t.y,t.z};
            if(!region.getChunkAt(pos))return;
            block=&region.getBlock(pos);type=block->getTypeName();
            if(!expectedSlots(types::key(type)) || types::base(type)=="ender_chest")return;
        }
        if(!l.filters.allows(type,actor!=nullptr,block && chestMate(region,t).has_value()))return;
        note(196,"Playback target acquired");
        auto sample=playback.data.read(t,type,s.currentTick);
        if(sample.value)note(197,"Playback channel sample matched");
        auto opened=replayScreens.lookup(t,type,s.currentTick);
        if(opened.value && (!sample.value || opened.tick>sample.tick))sample=std::move(opened);
        if(block && !sample.value){
            sample=playback.legacy(t,type,s);
            if(sample.value)note(191,"Playback archive inventory recovered");
        }
        if(!sample.value || (block && !historyMatches(region,*sample.value,sample.type))){
            if(block){
                static constexpr loc::Phrase missing{"","录像未记录库存","No recorded inventory","録画に中身の記録なし","녹화된 내용 없음","Không có dữ liệu vật phẩm"};
                Hud::badge(ui,std::string(missing.get(l.language)),w,h,true);
            }
            return;
        }
        // Match the replay camera, never the live body. No server request,
        // deferred world read, hover interaction or real-time progress clock.
        auto const& v=*sample.value;
        // A recorded inventory must remain identifiable even for headerless live layouts.
        std::optional<Layout> playbackLayout;
        if(!l.showHeader)playbackLayout.emplace(l).showHeader=true;
        auto const& shown=playbackLayout?*playbackLayout:l;
        auto const& plan=plans.get(v,type,shown,sample.value);
        int page=0;
        hud.dashboard.update(v,shown,now,false,page,true,false,{},false,type);
        auto card=cardFor(v,w,h,shown,plan,true,v.health,hud.dashboard.rows(),v.localAge);
        card.recordingView=true;card.recordingSeconds=sample.tick/20;
        card.historySeconds=int(std::clamp<int64_t>((s.currentTick-sample.tick)/20,0,INT32_MAX));
        hud.draw(ui,v,shown,w,h,card.content,{},level,block,actor,standalonePreview,&sample.value,nullptr,
                 v.localAge,true,&card,&plan,false,true);
        note(187,"Playback recorded preview drawn");
    }
    void suspendHud(){
        if(inactiveHud.load(std::memory_order_relaxed) && !rig.engaged() && !camera::flight.enabled())return;
        clearShortcutInput();
        inactiveHud=true;
        endFlight();flightPress.clear();clear();
    }
    void paint(ll::event::AfterUIRenderEvent& ev) {
        if(hostChanged.exchange(false)) syncHost();
        if(playback.api.load() || inMovie){
            auto s=playback.state();
            bool loaded=(s.flags&PLAYBACK_STATE_REPLAY_ACTIVE)!=0;
            playback.replay=loaded;
            if(inMovie!=loaded || (loaded && filmGeneration!=s.seekGeneration)){
                inMovie=loaded;filmGeneration=s.seekGeneration;
                openedMovie.reset();replayScreens.clear();history.reset();playback.forgetLegacy();
                suspendHud();camera::forget();hud.clear();hud.dashboard={};plans={};
                note(188,"Playback timeline changed");
            }
            if(loaded){
                auto name=ev.screenView().getScreenName();
                if(name=="hud_screen" || name=="hud" || name=="hud.hud_screen"){
                    try{renderMovie(ev,s);}catch(...){hud.clear();note(189,"Playback preview unavailable");}
                }
                return;
            }
        }
        statues::beginOverlay(ev);
        auto icons=statues::takeStages();
        if(icons&1) note(64,"inventory overlay observed");
        if(icons&2) note(65,"hovered shulker inventory read");
        if(icons&4) note(66,"statue present in stored shulker slots");
        if(icons&8) note(67,"shulker tooltip marker observed");
        if(icons&16) note(68,"shulker grid positioned");
        if(icons&32) note(69,"statue drawing failed");
        if(icons&64) note(70,"statue icon drawn from raw shulker slot");
        if(icons&128) note(71,"tooltip quantity batch observed");
        if(icons&256) note(72,"shulker quantity positions matched");
        if(icons&512) note(73,"shulker grid drawn at end of overlay");
        auto& screen=ev.screenView();
        auto name=screen.getScreenName();
        if(survey.running.load(std::memory_order_relaxed) && !playback.replay.load() &&
           (menu::pauseScreen(name) || name=="inventory_screen" || name=="chat_screen" ||
            name=="settings_screen" || name=="options_screen" || name=="container_screen" ||
            name=="chest_screen" || name=="crafting_screen" || inactiveHud.load(std::memory_order_relaxed)))
            survey.maintain(Clock::now());
        if(menu::pauseScreen(name)) {
            // The closing native screen can still be composited over an
            // already live HUD. Never resuspend input on those trailing frames.
            if(screen.mIsExiting || screen.mIsTerminating){settingsMenu.leavePause();return;}
            suspendHud();
            settingsMenu.pause(ev,name);
            return;
        }
        if (name!="hud_screen" && name!="hud" && name!="hud.hud_screen") {
            if(screen.mIsExiting || screen.mIsTerminating)return;
            if (name=="inventory_screen" || name=="chat_screen" || name=="start_screen" ||
                name=="settings_screen" || name=="options_screen") {
                suspendHud();
                settingsMenu.leavePause();
            }
            return;
        }
        camera::SiteFrame siteFrame;
        camera::CreakingFrame heartFrame{&heartMotion};
        bool saved=settingsMenu.refreshSaved(options);
        auto& ui=ev.uiRenderContext();
        auto& client=ui.mClient;
        if(restartTextures.load() && restartTextures.exchange(false)) textures={};
        if(!gameplayTop(client.getScreenName())) {
            suspendHud();
            return;
        }
        auto p=client.getLocalPlayer();
        bool playing=p && p->isInWorld() && p->isAlive() && client.isInGameInputEnabled();
        if(playing && !client.getGuiData()->isHudElementVisible(HudElement::Crosshair)){suspendHud();return;}
        if(playing){
            if(inactiveHud.load(std::memory_order_relaxed)){
                inactiveHud=false;
                // A menu save has already been applied. Postpone only the
                // periodic disk check until after the first playable frame.
                saved=true;
            }
            settingsMenu.leavePause(&client);
            // Native settings transitions can leave a HUD pass on top even
            // after input has moved away. Poll only during real gameplay.
            if(!saved)options.refresh();
        }
        toggleFrame(ui,screen.mSize->x,screen.mSize->y,playing);
        if(!playing){suspendHud();return;}
        // Process K before scheduling any resources, even on the retry frame.
        syncPreviewState();
        if (!options.layout.enabled){
            if(census.active)census={};
            censusPress.clear();resetStatsPress.clear();itemStatsPress.clear();mobStatsPress.clear();hsaPress.clear();return;
        }
        if(textures.pending && textures.poll(ui,Clock::now())) {
            note(90,"preview textures requested on HUD");
            if(textures.pending&3u) note(91,"preview panel or cells still loading");
            else note(92,"preview panel and cells ready");
            if(!textures.pending) note(93,"preview and furnace textures ready");
        }
        if (!sawHud) {
            ll::mod::NativeMod::current()->getLogger().info("HUD ready");
            sawHud=true;
        }
        // Any exit that does not validate a waiting card cancels this intent.
        auto priorChestPin=std::exchange(chestPin,ChestPin{});
        stats.setWatch(options.layout.tools.on(51));
        bool profile=options.layout.diagnostics || stats.watch;
        camera::MobBars::Cards cards{};
        auto hudSpace=lamiumKeys.hudSpace(screen.mSize->x,screen.mSize->y,profile);
        Performance::Timing timing{profile?&stats:nullptr,profile?Clock::now():Clock::time_point{}};
        if(profile){
            bool detail=stats.watch && !stats.sections.empty() &&
                (std::chrono::duration_cast<std::chrono::seconds>(Clock::now().time_since_epoch()).count()/2)%2;
            Hud::badge(ui,detail?stats.sections:stats.watch && !stats.summary.empty()?stats.summary:stats.caption,
                       screen.mSize->x,screen.mSize->y,false,hudSpace.inset,&cards.diagnostics);
        }
        if(!guideReady || guideVersion!=options.last){
            camera::configureGuide(options.layout);
            guideReady=true;guideVersion=options.last;
        }
        if(!hudDimension){
            // Take a names-only snapshot on world entry. Never keep game
            // objects or enumerate a registry from a keyboard callback.
            drops::Ids ids;
            if(auto registry=p->getLevel().mItemRegistry.get().mWeakRegistry.lock()){
                auto collect=[&](auto const& entries){
                    for(auto const& pair:entries){
                        auto id=drops::bare(pair.first.getString());
                        if(validId(id) && id!="air")ids.emplace(id);
                    }
                };
                collect(registry->mNameToItemMap.get());
                collect(registry->mTileItemNameToItemMap.get());
            }
            drops::catalog.publish(std::move(ids));
        }
        int currentDim=int(p->getDimensionId());
        if(hudDimension && *hudDimension!=currentDim){
            // Drop snapshots, animation endpoints, mark batches and optional
            // surveys before polling the first hit in the new dimension.
            clear();chestLatency={};binding={};plans={};waterClock={};snowSample={};
            history.reset();villageWatch.reset();hud.dashboard={};++generation;
            extra::clearSignalCaches();extra::clearNatureCaches();
            hudDimension=currentDim;return;
        }
        hudDimension=currentDim;
        auto const& hit=p->getLevel().getHitResult();
        if(camera::previewDistance.load(std::memory_order_relaxed)!=int(options.layout.freeCameraDistance)){
            camera::previewDistance.store(int(options.layout.freeCameraDistance),std::memory_order_relaxed);
            clear(Reset::ViewChange);
        }
        auto viewCam=camera::current(client,*p);
        if(viewCam.detached!=detached){
            detached=viewCam.detached;
            clear(Reset::ViewChange);
            note(detached?96:97,detached?"detached camera detected":"body targeting restored");
        }
        if(detached){
            if(!camera::needView.load(std::memory_order_relaxed))camera::needView=true;
            if(!camera::guiding(client))camera::guideOwner=&client;
            auto const& sz=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            float width=sz.x>32?sz.x:screen.mSize->x, height=sz.y>32?sz.y:screen.mSize->y;
            if(width>32 && height>32){
                if(camera::cursor(ui,width,height))note(104,"camera pack crosshair drawn");
                else note(105,"camera fallback crosshair drawn");
            }
            if(camera::outlined.exchange(false))note(106,"white camera block outline submitted");
        }
        if(detached && !viewCam.pose){clear(Reset::AwaitPose);note(103,"waiting for rendered camera");return;}
        auto sight=viewCam.selected ? *viewCam.selected :
            viewCam.pose ? camera::worldPick(*p,*viewCam.pose,viewCam.when) : playerSight(*p,hit,bodyReach);
        if(viewCam.pose && sight.direct){
            note(100,"camera hit selected");
            if(options.layout.cameraLabel)Hud::badge(ui,distanceLabel(sight.limit),screen.mSize->x,screen.mSize->y,true,0,nullptr,&options.layout);
        }
        auto now=Clock::now();
        auto heldKey=[](int k){return k && (GetAsyncKeyState(k)&0x8000)!=0;};
        bool expanded=heldKey(activeInspect);
        auto down=toolKeys.take(expanded,heldKey);
        if(!options.layout.tools.on(19))route=false;
        if((down&2) && !lamiumKeys.pageAllowed(options.layout.actions.detail[1],activeInspect))down&=~2u;
        if((down&4) && !lamiumKeys.pageAllowed(options.layout.actions.detail[2],activeInspect))down&=~4u;
        auto notifyTool=[&](std::string line){
            notice=std::move(line);noticeUntil=now+std::chrono::milliseconds(1350);
        };
        auto const& hudSize=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
        float hudW=hudSize.x>32?hudSize.x:screen.mSize->x,hudH=hudSize.y>32?hudSize.y:screen.mSize->y;
        if(!diag30::safe.load())villageWatch.frame(ui,p->getLevel(),sight,hudW,hudH,
                                                 options,lamiumKeys,now,notifyTool,0,special.target.has_value(),hudSpace.rows,
                                                 camera::point(p->getPosition()));
        // Leave a gap between the raised roster and the next card.
        int leftRows=int(villageWatch.count)+hudSpace.rows+int(hudSpace.rows && villageWatch.count);
        auto const& focus=options.layout.focus;
        bool safeMode=diag30::safe.load();
        auto censusKey=Shortcut::unpack(options.layout.census.key);
        bool wantCensus=censusPress.take(censusKey);
        auto resetKey=Shortcut::unpack(options.layout.resetStatsKey);
        if(resetStatsPress.take(resetKey) && !safeMode && options.layout.enabled &&
           ((census.active && !census.selecting) || survey.running.load())){
            if(auto check=lamiumKeys.check(resetKey,options.inspectKey);check.blocked)notifyTool(check.message);
            else{
                census.zero(now);survey.resetStats();
                notifyTool(loc::text("统计已归零，保留选区",options.layout.language));
            }
        }
        bool linkArea=focus.areaLinked && !safeMode;
        if(census.linked && (!linkArea || !selection.target))census={};
        if(safeMode || !options.layout.enabled || (!censusKey.key && !census.linked)){
            if(census.active)census={};
        }else{
            if(census.active && census.dim!=sight.dim)census={};
            auto hitBlock=sight.direct && sight.direct->dim==sight.dim && !entityTarget(*sight.direct);
            auto corner=hitBlock?area::Census::Cell{sight.direct->x,sight.direct->y,sight.direct->z}:census.first;
            if(census.selecting)census.corner(corner);
            if(wantCensus){
                using Step=area::Census::Step;
                auto step=census.step(options.layout.census.mode,hitBlock);
                if(step==Step::Stop)census={};
                else if(auto check=lamiumKeys.check(censusKey,options.inspectKey);check.blocked)notifyTool(check.message);
                else if(step==Step::NeedBlock)notifyTool(loc::text("请对准第一个方块",options.layout.language));
                else if(step==Step::Mark)census.mark(sight.dim,corner,options.layout.census,now);
                else{
                    auto at=p->getFeetBlockPos();
                    census.begin(sight.dim,at.x,at.y,at.z,options.layout.census,now);
                }
            }
            if(census.active)census.draw(ui,*p,options.layout,hudW,hudH,now);
        }
        camera::OverlaySight overlays(overlayCache,options.layout.overlays,now,generation.load(),sight.dim,
            [p](Vec3 eye,Vec3 end,bool block){
                auto& source=p->getDimensionBlockSource();
                BlockPos dest{int(std::floor(end.x)),int(std::floor(end.y)),int(std::floor(end.z))};
                if(!source.getChunkAt(dest))return false;
                static const std::function<bool(BlockSource const&,Block const&,bool)> accept=
                    [](BlockSource const&,Block const& b,bool){return camera::blocksMarkerSight(b.getTypeName());};
                float len=std::hypot(end.x-eye.x,end.y-eye.y,end.z-eye.z);
                auto hit=source.clip(eye,end,false,ShapeType::CollisionForCamera,int(len*2)+4,
                                     false,false,p,accept,false);
                if(hit.mType!=HitResultType::Tile)return true;
                BlockPos const& at=hit.mBlock;
                return block && at.x==dest.x && at.y==dest.y && at.z==dest.z;
            });
        overlays.locked=true; // special locks and pinned villagers
        bool censusFrame=census.active && !census.linked;
        if(censusFrame && camera::OverlaySight::enabled(OverlayKind::Survey)){
            auto c=camera::focusCanvas(ui,sight,hudW,hudH,client.getGuiData()->mInvGuiScale);
            camera::VillageBatch batch(ui);
            if(batch.usable())c.batch=&batch;
            c.lightFrames=true;
            auto a=census.lo,b=census.hi;
            camera::OverlaySight::bounds(OverlayKind::Survey,c.mesh,c.eye,
                {a.x-c.eye.x,a.y-c.eye.y,a.z-c.eye.z},{b.x-c.eye.x+1,b.y-c.eye.y+1,b.z-c.eye.z+1},
                linkWeight(options.layout.villageWidth).frame,512.f);
            c.submit(options.layout.frameColor(census.selecting?Preferences::SelectionFrame:Preferences::CensusFrame),c.mesh.count);
            if(!census.selecting && !census.boxed){
                float x=census.x-c.eye.x,y=census.y-c.eye.y,z=census.z-c.eye.z;
                camera::OverlaySight::bounds(OverlayKind::Survey,c.mesh,c.eye,
                    {x,y+.02f,z},{x+1,y+.07f,z+1},linkWeight(options.layout.villageWidth).frame,512.f);
                c.submit(options.layout.frameColor(Preferences::CenterFrame),c.mesh.count);
            }
            c.flush();
        }
        if(census.selecting)Hud::badge(ui,censusKey.name()+"  "+loc::text("选择第二点",options.layout.language)+
            "  "+census.dimensions(),hudW,hudH);
        camera::hideSelection.store(!safeMode && focus.hideNative,std::memory_order_relaxed);
        auto statKey=[&](TogglePress& press,int binding){
            auto key=Shortcut::unpack(binding);
            if(!press.take(key) || safeMode)return false;
            if(auto check=lamiumKeys.check(key,options.inspectKey);check.blocked){notifyTool(check.message);return false;}
            return true;
        };
        if(statKey(hsaPress,options.layout.hsaKey)){
            auto next=options.layout.focus;
            next.hsa=!next.hsa;
            if(next.hsa && !next.showHsa())notifyTool(loc::text("请至少选择一类结构",options.layout.language));
            else if(saveHsaSwitch(options.file,options.layout.hsaKey,next.hsa)){
                options.layout.focus.hsa=next.hsa;
                options.next={};
                notifyTool(loc::text("结构生成点 HSA",options.layout.language)+"  "+loc::text(next.hsa?"开启":"关闭",options.layout.language));
            }else notifyTool(loc::text("容器预览 · 设置已变动或保存失败",options.layout.language));
        }
        bool itemsNow=statKey(itemStatsPress,options.layout.itemStatsKey);
        bool mobsNow=statKey(mobStatsPress,options.layout.mobStatsKey);
        bool allowSpecial=focus.special && options.layout.actions.resident(0,options.layout.pinKey);
        if(safeMode){special={};selection={};}
        else{
            auto& world=p->getLevel();
            auto& source=p->getDimensionBlockSource();
            if(!allowSpecial || villageWatch.dropTarget)special={};
            else if(villageWatch.specialNow)special.toggle(sight,world,source,options.layout,notifyTool);
            if(special.target)special.draw(ui,sight,hudW,hudH,client.getGuiData()->mInvGuiScale,world,source,options.layout,now);

            selection.validate(sight,source,options.layout);
            bool started=false;
            if(itemsNow || mobsNow){
                auto at=p->getFeetBlockPos();
                started=selection.press(itemsNow?1:2,sight,source,options.layout,{sight.dim,at.x,at.y,at.z},notifyTool);
            }
            if(selection.firstCorner || selection.target){
                bool pending=selection.firstCorner.has_value();
                auto box=selection.volume(options.layout);
                if(pending){
                    auto a=*selection.firstCorner;
                    auto b=sight.direct && !entityTarget(*sight.direct) && sight.direct->dim==sight.dim?*sight.direct:a;
                    box={0,b,0,selection.shown,a};
                }
                auto lo=box.low(),hi=box.high();
                bool ok=box.validShape();
                if((pending || (focus.areaBox && focus.locked)) && camera::OverlaySight::enabled(OverlayKind::Survey)){
                    auto c=camera::focusCanvas(ui,sight,hudW,hudH,client.getGuiData()->mInvGuiScale);
                    camera::OverlaySight::bounds(OverlayKind::Survey,c.mesh,c.eye,
                        {lo.x-c.eye.x,lo.y-c.eye.y,lo.z-c.eye.z},{hi.x+1-c.eye.x,hi.y+1-c.eye.y,hi.z+1-c.eye.z},
                        linkWeight(options.layout.villageWidth).frame,512.f);
                    c.submit(options.layout.frameColor(!pending?Preferences::AreaFrame:
                        ok?Preferences::SelectionFrame:Preferences::InvalidFrame),c.mesh.count);c.flush();
                }
                if(pending){
                    auto key=Shortcut::unpack(selection.shown==1?options.layout.itemStatsKey:options.layout.mobStatsKey);
                    Hud::badge(ui,key.name()+"  "+loc::text(ok?"选择第二点":"超出 9×5×9，请重选第二点",options.layout.language)+"  "+box.size(),hudW,hudH);
                }else if(linkArea && (started || census.linked)){
                    census.followArea(lo.dim,{lo.x,lo.y,lo.z},{hi.x,hi.y,hi.z},options.layout.census,now);
                }
            }
            if(!selection.target && census.linked)census={};
        }
        bool syncPreview=!safeMode && options.layout.enabled && focus.special && focus.linkPreview;
        if(!syncPreview || !specialLink.active(sight.dim,special,villageWatch.roster)){
            if(pin.viaSpecial)pin={};
            specialLink={};
        }
        if(pinNow || (!pin.view && !specialLink.pending(sight,special,now)))specialLink={};
        if(syncPreview && !pinNow && sight.direct && (villageWatch.addedResident ||
           (villageWatch.specialNow && special.covers(*sight.direct)))){
            priorChestPin={};
            // A manual pin remains independent. Only replace an earlier linked card.
            if(pin.viaSpecial)pin={};
            if(!pin.view)specialLink.request(*sight.direct,villageWatch.addedResident,now);
        }
        camera::focusTracking.store(!safeMode && (censusFrame || selection.firstCorner || selection.target || focus.aim || focus.showHsa() || (focus.locked && (pin.view || special.target || villageWatch.roster.count))),std::memory_order_relaxed);
        auto rosterKey=pin.view && !diag30::safe.load() && villageWatch.roster.count &&
                       pin.view->target.dim==sight.dim?
            villageWatch.rosterTarget(p->getLevel(),sight,pin.tracked):village::ResidentKey{};
        relay(pin.view && !rosterKey.id?std::nullopt:viewCam.pose);
        camera::VillageFrames villageFrames;
        if(!safeMode && focus.locked && options.layout.enabled && (villageWatch.roster.count || pin.tracked)){
            auto const& size=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            villageFrames.pins(ui,sight,size.x>32?size.x:screen.mSize->x,size.y>32?size.y:screen.mSize->y,
                               client.getGuiData()->mInvGuiScale,p->getLevel(),options.layout);
        }
        if(options.layout.tools.on(19) && options.layout.machineDetails &&
           lamiumKeys.routeRequested(down,options.inspectKey,options.toggleKey,options.layout.pinKey,
                                     options.layout.villageKey,options.layout.flightKey,options.layout.actions.detail[0],
                                     options.layout.actions.detail[3],options.layout.actions.directRoute)){
            route=!route;
            notifyTool(loc::text("追踪漏斗路线",options.layout.language)+(route?"  ON":"  OFF"));
        }
        pace.sample(now);
        auto id=p->getOrCreateUniqueID().rawID;
        std::shared_ptr<Preview const> received;
        auto& region=p->getDimensionBlockSource();
        overlays.locked=pin.view || special.target || villageWatch.roster.count;
        // Scroll one panel at a time. A temporary selection lasts only
        // while inspecting. Never consume arrow keys owned by another bind.
        bool canSurvey=selection.target && area::nearby(*p,*selection.target) &&
            (!selection.opposite || area::nearby(*p,*selection.opposite));
        bool canHsa=!safeMode && focus.showHsa() && focus.hsaInfo && spawnAreas.displayed && !spawnAreas.points.empty();
        auto arrows=panelKeys.take(expanded,heldKey)&6u;
        auto available=[&](int key){
            return !toolKeys.listens(key) && !press.matches(key) && !pinPress.matches(key) && !censusPress.matches(key) && !resetStatsPress.matches(key) && !itemStatsPress.matches(key) && !hsaPress.matches(key) && !mobStatsPress.matches(key) &&
                !linkPress.matches(key) && !villageWatch.matches(key) && !flightPress.matches(key) &&
                lamiumKeys.pageAllowed(key,activeInspect);
        };
        if(arrows && (!menu::foregroundGame() || !available(arrows&2?37:39)))arrows=0;
        if(!expanded || (pageOwner==1 && !canSurvey) || (pageOwner==2 && !canHsa))pageOwner=-1;
        if(expanded && arrows && (canSurvey || canHsa)){
            int owner=pageOwner>=0?pageOwner:canSurvey?1:(canHsa && !special.target)?2:0;
            do {owner=(owner+(arrows&2?2:1))%3;}
            while((owner==1 && !canSurvey) || (owner==2 && !canHsa));
            pageOwner=owner;
            notifyTool(loc::text(owner==1?"范围统计":owner==2?"结构生成点 HSA":"容器预览",options.layout.language)+"  ← / →");
        }
        // A special lock title has priority in the normal view. On demand
        // HSA borrows its space without stopping or repaging the survey.
        bool inspectHsa=canHsa && pageOwner==2;
        int hsaRow=(special.target || selection.target) && !inspectHsa?-1:leftRows;
        bool pagerClaimed=false;
        if(!safeMode && focus.showHsa()){
            auto const& sz=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            // The complete chord can arrive between two frames. Only a validated
            // paging edge can expand the list for that frame after key-up.
            unsigned hsaDown=(pageOwner<0 || inspectHsa)?down&6:0u;
            bool hsaDetail=(expanded && (pageOwner<0 || inspectHsa)) || hsaDown!=0;
            bool hsaList=spawnAreas.frame(ui,*p,sight,options.layout,sz.x>32?sz.x:screen.mSize->x,sz.y>32?sz.y:screen.mSize->y,
                             client.getGuiData()->mInvGuiScale,now,hsaRow,hsaDetail,hsaDown,&cards.hsa);
            if(options.layout.diagnostics && activeInspect==164 && (expanded || hsaHold.pages) && menu::foregroundGame())
                hsaHold.observe(now,spawnAreas,expanded,hsaList,cards.hsa[1]>cards.hsa[0],hsaDown,
                                [this](unsigned n,char const* message){note(n,message);});
            else if(hsaHold.pages)hsaHold={};
            if(hsaList || inspectHsa){
                pagerClaimed=true;
                if(hsaList && options.layout.diagnostics && hsaDown){
                    if(down&2)note(176,"HSA previous page drawn");
                    else note(177,"HSA next page drawn");
                    if(spawnAreas.page==0)note(178,"HSA first page drawn");
                    if((spawnAreas.page+1)*spawnAreas.previousPer>=int(spawnAreas.points.size()))note(179,"HSA last page drawn");
                }
                down&=~6u;
            }
        }else{
            hsaHold={};
            if(spawnAreas.active.load(std::memory_order_relaxed))spawnAreas.disable();
        }
        auto drawLock=[&]{
            if(!special.target && !selection.target){survey.stop(false,true);return;}
            auto const& sz=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            float w=sz.x>32?sz.x:screen.mSize->x,h=sz.y>32?sz.y:screen.mSize->y;
            bool borrow=inspectHsa && cards.hsa[1]>cards.hsa[0];
            if(!borrow){
                auto const& l=options.layout;
                auto release=l.actions.resident(3,l.pinKey);
                auto cancel=Shortcut::unpack(release?release:l.actions.resident(0,l.pinKey));
                constexpr loc::Phrase stop{"","解除","Release","解除","해제","Gỡ"};
                std::array<std::string,5> label{};
                if(special.target){
                    label[0]=special.labels[0]+"  ·  "+cancel.name()+" "+
                        (release?std::string(stop.get(l.language)):loc::text("再指向解除",l.language));
                }else{
                    label[0]=loc::text("范围统计",l.language)+"  "+selection.volume(l).size();
                    for(int bit:{1,2})if(selection.shown&bit){
                        auto key=Shortcut::unpack(bit==1?l.itemStatsKey:l.mobStatsKey);
                        if(key.key)label[0]+="  ·  "+loc::text(bit==1?"物品统计":"范围生物统计",l.language)+" "+key.name();
                    }
                }
                if(!canSurvey && selection.target){
                    constexpr loc::Phrase range{"","统计暂停 · 请靠近至 16 格内","Survey paused · move within 16 blocks",
                        "集計停止 · 16 ブロック以内に移動","통계 일시 정지 · 16블록 이내로 이동","Tạm dừng · đến gần trong 16 khối"};
                    label[0]+="  ·  "+std::string(range.get(l.language));
                }
                if(expanded && (canSurvey || canHsa))label[0]+="  ← / →";
                village::Watch::show(ui,w,h,label,1,leftRows,&cards.lockTitle,&l.lockBar);
            }
            if(selection.target){
                bool active=pageOwner<0 || pageOwner==1;
                bool multiple=survey.frame(ui,*p,*selection.target,selection.type,options.layout,w,borrow?0.f:h,now,
                    leftRows,active?down:0,&cards.survey,active,selection.opposite,selection.shown);
                if((multiple && active) || pageOwner==1){pagerClaimed=true;down&=~6u;}
            }else survey.stop(false,true);
        };
        // Use the bounds actually drawn this frame. Never survey twice to predict table height.
        bool avoidPanels=options.layout.tools.overheadHealth && options.layout.tools.barAvoid;
        // Consume before any early exit. A skipped card leaves no reservation
        // next frame. Do not recompute the card from the bars it may hide.
        cards.preview=hud.takeSurface();
        cards.roster=villageWatch.card;
        if(hudSpace.inset>0)cards.info={hudSpace.left,hudSpace.left+96.f,0.f,hudSpace.inset};
        if(avoidPanels)drawLock();
        if(!diag30::safe.load() && options.layout.tools.overheadHealth){
            perf209::Timer barsTimer{perf209::Bars,stats.watch};
            auto const& sz=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            if(pin.view && entityTarget(pin.view->target))overlays.pinned[0]=runtimeId(pin.view->target);
            if(special.target && entityTarget(*special.target))overlays.pinned[1]=runtimeId(*special.target);
            for(size_t i=0;i<villageWatch.roster.count;++i)
                overlays.pinned[2+i]=villageWatch.roster.entries[i].runtime;
            mobBars.draw(ui,*p,sight,sz.x>32?sz.x:screen.mSize->x,sz.y>32?sz.y:screen.mSize->y,
                         client.getGuiData()->mInvGuiScale,now,generation.load(std::memory_order_relaxed),
                         options.layout.tools,options.layout.language,cards);
        }else if(camera::barTracking.load(std::memory_order_relaxed))mobBars.reset();
        if(!avoidPanels)drawLock();
        if(down&2)--toolPage;
        if(down&4)++toolPage;
        auto direct=sight.direct;
        if(direct && (entityTarget(*direct) || sight.limit<=0 || pin.view)) direct.reset();
        if(direct && options.layout.filters.needsTargetCheck()){
            auto const& block=region.getBlock(BlockPos{direct->x,direct->y,direct->z});
            if(!options.layout.filters.allows(block.getTypeName(),false,chestMate(region,*direct).has_value())){
                recentChests.clear();
                chestTracker.leave();
                std::lock_guard guard(mutex);
                earlyChest={};chestLanding={};chestRecovery={};
                if(aim && stream.active())renewStream=true;
                aim.reset();latest.reset();display.reset();synced.reset();
                motion={};hud.clear();pointer.reset();return;
            }
        }
        chestdiag::Callback chestCallback{chestTracker,now};
        chestCallback.observe(options.layout.diagnostics && !pin.view && !pinNow,sight,
                              [&](Target hit){return chestMate(region,hit);});
        display.sample(direct,direct?p->getLevel().getCurrentTick().tickID:0,now,
            [&](Target t){return displayedItems(region,t);});
        bool displayed=display.base.has_value();
        bool needsContents=display.bundle;
        bool fromServer=false;
        bool currentStream=false;
        unsigned chestRevision=0;
        std::shared_ptr<Preview const> rosterSample;
        std::optional<Clock::time_point> readingAt;
        std::string revisionRequest;
        {
            std::lock_guard lock(mutex);
            // Keep the pinned card immutable. Only the actual aimed roster
            // member may use the ordinary, server-validated preview stream.
            if((rosterKey.id || (aim && aim->rosterKey.id)) && (!aim || aim->rosterKey!=rosterKey) &&
               !(aim && aim->capture && aim->capture==pin.view)){
                aim.reset();latest.reset();
                if(stream.active() && !stream.paused){
                    if(rosterKey.id){revisionRequest=stream.advance(true);renewStream=false;}
                    else renewStream=true;
                }
            }
            bool bodyStream=!pin.view && !pinNow && !rosterKey.id && !detached && !safeMode &&
                            remote && stream.active() && !stream.paused && !streamOffered.load();
            chestLanding.arm(bodyStream,id,sight.dim,now);
            if(earlyChest.revision){
                if(bodyStream && !renewStream && incoming.revision==stream.revision && incoming.previous){
                    auto at=earlyChest.receipt;
                    bool sameAim=aim ? aim->actor==id && !aim->camera && !aim->capture && !aim->rosterKey.id &&
                                       aim->sight.dim==sight.dim && aim->sight.direct==sight.direct
                                     : !sight.direct && sight.seamsChecked;
                    if(earlyChest.take(*incoming.previous,sight,stream.revision,incoming.sequence,id,Clock::now(),sameAim)){
                        latest=std::make_shared<Preview const>(*incoming.previous);
                        arrived=at;chestCallback.early=true;
                    }
                }else earlyChest={};
            }
            // Retire a visible snapshot once, not for every voxel crossed by an empty ray.
            // Both halves and the seam of a paired chest share the same revision.
            if(!pin.view && latest && !matches(*latest,sight) && (stream.active() || !remote)){
                if(stream.active())renewStream=true;
                latest.reset();
            }
            if(stream.active() && !stream.paused && !pin.view && renewStream){
                revisionRequest=stream.advance(true);
                renewStream=false;latest.reset();
            }
            // An empty camera ray already checked double-chest seams. The
            // integrated world has nothing to recheck until the next hit.
            if(pin.view && aim && aim->capture==pin.view){
                // One bounded owning-thread read for a newly pinned partial inventory.
                if(aim->completed){pin.view=aim->completed;aim.reset();}
                else if(now-aim->time>std::chrono::milliseconds(250))aim.reset();
            }else if((pin.view && !rosterKey.id) || (displayed && !needsContents) || (sight.seamsChecked && !sight.direct)) aim.reset();
            else {
                if(!aim || aim->capture || aim->sight.dim!=sight.dim || aim->sight.direct!=sight.direct)++nextAim;
                aim=Aim{sight,id,now,detached,options.layout.showProgress,options.layout.machineDetails,options.layout.freeCameraDistance,options.layout.filters,nextAim};
                aim->rosterKey=rosterKey;
                aim->features=featureMask();
                aim->otherChiefBed=showOtherChiefBed();
                if (latest && now-arrived<std::chrono::milliseconds(1250) && matches(*latest,sight)){
                    if(rosterKey.id){
                        if((!remote || stream.active()) && latest->target==*sight.direct)
                            rosterSample=latest;
                    }else{
                        received=latest;readingAt=arrived;
                        if(!remote)aim->details=hud.demand;
                    }
                }
                fromServer=!rosterKey.id && remote;
                currentStream=stream.active() && !stream.paused && !streamOffered.load();
                chestRevision=stream.revision;
            }
        }
        bool missing=fromServer && currentStream && !received &&
                     !detached && !safeMode && !pin.view && !pinNow && !displayed &&
                     sight.limit>0 && sight.limit<=bodyReach;
        // Include the subscription frame in the timeout, even at low FPS.
        if(!revisionRequest.empty())chestRecovery.begin(missing?direct:std::nullopt,now);
        else if(chestRecovery.due(missing?direct:std::nullopt,now,[&](Target t){return chestMate(region,t);})){
            std::lock_guard lock(mutex);
            // A packet may have landed while checking the two blocks.
            if(remote && aim && aim->actor==id && aim->sight.direct==direct &&
               !latest && !renewStream && !streamOffered.load() && stream.extras &&
               stream.revision==chestRevision && !stream.paused){
                revisionRequest=stream.advance(true);
                chestCallback.retried=true;
            }
        }
        if(rosterSample)village::pinned.observe(rosterKey,*rosterSample);
        if(!revisionRequest.empty())script::sendInterest(std::move(revisionRequest));
        // Never discard a newer packet while rejecting an earlier snapshot.
        // The first invalid pair might not yet have a binding at all.
        auto rejectInventory=[&](std::shared_ptr<Preview const> const& sample){
            liveChest={};priorChestPin={};
            recentChests.clear();
            if(sample){
                std::lock_guard lock(mutex);
                if(latest==sample){
                    if(stream.active() && (binding.source.lock()==sample ||
                       ((sample->mate || sample->slots.size()==27) && chestLatency.retry(now))))renewStream=true;
                    latest.reset();
                }
            }
            binding={};merged={};synced.reset();display.reset();
            motion={};pointer.reset();hud.clear();
        };
        // A break can happen inside the same tick as the first preview.
        // Recheck the live block and both halves on each inventory frame.
        if(received && !entityTarget(received->target) && !received->slots.empty() && !pin.view){
            auto t=received->target;
            BlockPos pos{t.x,t.y,t.z};
            bool valid=false;
            if(region.getChunkAt(pos)){
                auto const& block=region.getBlock(pos);
                valid=binding.accepts(received,block.getTypeName(),received->mate,liveSlots(region,*received,block));
                if(valid){
                    valid=liveChest.accepts(received,readingAt,
                        [&](Target where){return chestLifetime(region,where);},
                        [&](Target where,auto const& owner){return chestOwnerMatches(region,where,owner);});
                    if(!valid && options.layout.diagnostics)note(160,"double chest owner changed, stale inventory rejected");
                }
            }
            if(!valid){
                rejectInventory(received);
                received.reset();
            }
        }
        auto view=display.view(received);
        auto const& layout=options.layout;
        // A filtered mob can block the ray before there is any preview to
        // render. Validate its identity before the no-view cleanup below.
        if(!pin.view && sight.direct && entityTarget(*sight.direct) &&
           (hud.dashboard.verifiedDevice || hud.dashboard.interrupted) && layout.filters.needsTargetCheck()){
            auto t=*sight.direct;
            auto* a=detached?p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false):hit.getEntity();
            if(a && a->getRuntimeID().rawID==runtimeId(t) &&
               extra::filteredBlocker(hud,t,types::actorDisplayId(*a),layout,now,expanded)){
                motion={};pointer.reset();return;
            }
        }
        if(syncedProgress!=layout.showProgress || syncedMachines!=layout.machineDetails){
            synced.reset();merged={};syncedProgress=layout.showProgress;syncedMachines=layout.machineDetails;
        }
        bool justExtra=view && !view->info && !view->resident && view->slots.empty() && view->machine.summary.empty() && !view->extra.empty();
        auto key=(!view || justExtra)?direct:std::nullopt;
        synced.sample(key,key?p->getLevel().getCurrentTick().tickID:0,now,
            [&](Target t){
                auto local=syncedBlock(region,t,layout.showProgress,layout.machineDetails);
                if(!liveWorld)try{extra::localNature(*p,t,local,featureMask());}catch(...){}
                return local;
            });
        std::optional<Preview> layered;
        std::optional<Clock::time_point> layeredReadingAt;
        if(justExtra && synced.base && view->target==synced.base->target){
            layered=synced.base;
            extra::mergeOwnerSignal(*layered,*view);
            if(view==received.get())layeredReadingAt=readingAt;
            view=&*layered;
        }
        if(!view && synced.base){
            view=&*synced.base;
            note(107,"client block status drawn without server snapshot");
        }
        std::optional<BlockInfo> age;
        std::optional<Preview> shortCard,unified;
        bool needGear=false;
        std::optional<Health> hp;
        bool sameMob=sight.direct && entityTarget(*sight.direct) && (!pin.view || sight.direct==pin.view->target);
        // Keep the preview as a fallback if a bar is clipped or unavailable.
        auto targetForHealth=pin.view?std::optional{pin.view->target}:sight.direct;
        bool above=layout.tools.overheadHealth && targetForHealth && entityTarget(*targetForHealth) &&
                   mobBars.shown(runtimeId(*targetForHealth));
        bool ownBar=layout.tools.previewHealth(layout.filters.allows("mob_health"),
                                              sameMob && lamiumKeys.showsHealth(sight.limit),above);
        if(!pin.view && (!view || (layout.showProgress && !view->resident)) && sight.direct && entityTarget(*sight.direct)){
            auto t=*sight.direct;
            auto a=detached?p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false):hit.getEntity();
            if(a && a->getRuntimeID().rawID==runtimeId(t)){
                if(ownBar && !view)hp=mobHealth(*a);
                bool convertible=village::canConvert(types::base(a->getTypeName()));
                // A health/equipment-only snapshot must not mask a visible
                // conversion. Never replace a timer reported by the owner.
                if(!view || (convertible && layout.showProgress && view->slots.empty() &&
                             !view->info && !view->resident && !view->pendingLoot)){
                    if(auto r=convertible?mobChange(*a,false):village::describe(*a,nullptr)){
                        if(view)shortCard=*view;
                        else shortCard=Preview{t,false,{}};
                        shortCard->resident=r;
                        view=&*shortCard;
                    }else if(convertible)waterClock.cancel(t);
                }
                if(layout.showProgress && (!view || !view->resident))
                    age=view && view->localAge?view->localAge:animalData(*a,false);
                auto species=types::base(a->getTypeName());
                needGear=livestock::packMount(species) && a->getStatusFlag(ActorFlags::Chested) &&
                    (!view || view->slots.empty()) && (!view || !view->pendingLoot);
                if(species=="sulfur_cube" && !liveWorld && (!view || view->slots.empty())){
                    auto const& carried=a->getCarriedItem();
                    if(!carried.isNull() && carried.mItem && carried.mCount){
                        if(view)shortCard=*view;else shortCard=Preview{t};
                        shortCard->slots.push_back(worldSlot(p->getLevel(),carried,false));
                        shortCard->info.reset();shortCard->localAge=age;view=&*shortCard;
                    }
                }
                if(!view && !layout.showProgress && !liveWorld && !hp && layout.filters.allows("mob_spawn") &&
                   !livestock::spawnHint(species).empty()){
                    shortCard.emplace(Preview{t});view=&*shortCard;
                }
                if(!view && age){
                    shortCard=Preview{t,false,{}};
                    shortCard->info=age;
                    view=&*shortCard;
                }
            }
        }
        if(!view && hp){
            shortCard=Preview{*sight.direct,false,{}};
            shortCard->health=hp;view=&*shortCard;
        }
        // localTick has already received this aim. Let its first complete
        // sample size the card, including equipment, food, timers and health.
        bool ownerStage=received && (received->localAge || (received->info && received->info->animal()));
        bool partialAnimal=(needGear || (age && !ownerStage)) && !pin.view && !pinNow;
        auto arrival=(age || needGear) && !pin.view?sight.direct:std::nullopt;
        if(animalArrival.firstSample(arrival,partialAnimal && liveWorld,now,fromServer)){
            pointer.reset();hud.suspend();return;
        }
        // Keep a health-only or older-host snapshot on the same geometry as
        // the complete animal card, even if the owner timer hasn't arrived.
        if(view && age && !view->info && !view->resident && !view->pendingLoot && view->slots.empty()){
            unified=*view;unified->info=age;view=&*unified;
        }
        if((!liveWorld || (partialAnimal && !received)) && !pin.view && sight.direct && entityTarget(*sight.direct)){
            if(living!=sight.direct || now>=sampledEntity){
                living=sight.direct;sampledEntity=now+std::chrono::milliseconds(250);
                clientLiving.reset();
                try{extra::localNature(*p,*living,clientLiving,featureMask());}catch(...){clientLiving.reset();}
            }
            if(clientLiving){
                if(view && view->target==clientLiving->target){
                    // A local equipment/effect sample must not replace the owner's
                    // trade list, village information or route marks.
                    if(!clientLiving->extra.lines.empty()){
                        layered=*view;
                        if(layered->extra.supplement(clientLiving->extra))view=&*layered;
                    }
                }else if(!view)view=&*clientLiving;
            }
        }
        bool historical=false;
        Clock::time_point captured{};
        if(!history.entries.empty()){
            if(liveWorld || !rememberEnabled(layout))history.reset();
            else if(!pin.view && (!view || (view->slots.empty() && !view->info && !view->resident))){
                // On a history miss, view may still borrow received. Keep its owner alive.
                if(auto cached=history.recall(sight,now,[&](Preview const& v,std::string_view id){return historyMatches(region,v,id);},&captured)){
                    received=std::move(cached);historical=true;view=received.get();note(112,"last seen preview");
                }
            }
        }
        if(pin.view && pin.view->target.dim!=sight.dim)pin={};
        if(pin.view){
            pin.follow(p->getLevel());
            received=pin.view;view=received.get();age=pin.age;historical=pin.historical;captured=pin.captured;
            displayed=false;
        }else if(view && view==received.get() && (fromServer || historical) && direct && layout.machineDetails &&
                 !view->info && !view->pendingLoot && view->machine.summary.empty()){
            bool fresh=merged.source.lock()!=received;
            if(fresh || now>=merged.retry){
                auto machine=syncedMachine(region,view->target,view->extra.signal);
                if(fresh || (merged.output?merged.output->machine!=machine:!machine.summary.empty())){
                    merged.source=received;merged.output.reset();
                    if(!machine.summary.empty()){
                        auto enriched=std::make_shared<Preview>(*view);
                        enriched->machine=std::move(machine);
                        merged.output=std::move(enriched);
                    }
                }
                merged.retry=now+std::chrono::milliseconds(100);
            }
            if(merged.output){received=merged.output;view=received.get();}
        }
        auto const& size=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
        float w=size.x>32 ? size.x : screen.mSize->x;
        float h=size.y>32 ? size.y : screen.mSize->y;
        if (w<32 || h<32) { pointer.reset(); return; }
        bool reduced=layout.tools.on(47) && pace.reduced;
        int speed=reduced?0:layout.transition;
        motion.customized=layout.tools.on(43) && layout.tools.times!=extra::Tools{}.times;
        motion.durations=layout.tools.times;
        bool statusOnly=synced.base && view==&*synced.base;
        auto& held=hud.hold;
        bool canRecall=rememberEnabled(layout) && !detached && !pin.view && !historical &&
                       !safeMode && (direct || (!sight.direct && !sight.seamsChecked)) && liveWorld &&
                       (!fromServer || currentStream) &&
                       ((view && !pinNow && view->mate && view==received.get()) ||
                       // A block-only status read carries no inventory. It should not evict
                       // all validated receipts while the server's first slot packet is queued.
                       ((!view || ((statusOnly || (justExtra && !fromServer)) && view->slots.empty() &&
                         !view->pendingLoot && !view->info && !view->resident)) &&
                         (held.transfer.first || (held.sample && held.sample->mate))));
        bool canWait=(pinNow || priorChestPin.active()) && !pin.view && !historical && !safeMode &&
                     !villageWatch.specialNow && !villageWatch.dropTarget && liveWorld && (!fromServer || currentStream);
        int chestRole=canRecall || canWait?int(p->getPlayerPermissionLevel()):0;
        recentChests.begin(canRecall,fromServer,id,chestRole,now,direct);
        auto chestContext=[&]{
            return ChestPin::Context{id,generation.load(),chestRevision,chestRole,layout.pinKey,fromServer,detached,special.target};
        };
        auto ownerCurrent=[&](Target where,auto const& owner){return chestOwnerMatches(region,where,owner);};
        chestLatency.observe(direct,received && !received->slots.empty()?received.get():nullptr,now);
        if(!pin.view && (!view || ((statusOnly || justExtra) && view->slots.empty() &&
           !view->info && !view->resident && !view->pendingLoot))){
            auto hitChest=direct;
            if(!sight.direct && !sight.seamsChecked && (held.transfer.first || (held.sample && held.sample->mate)))
                hitChest=aimAt(region,sight);
            auto step=held.transfer.update(held.sample.get(),motion,now,w,h,sight,hitChest,[&](Target hit){
                BlockPos at{hit.x,hit.y,hit.z};
                if(!region.getChunkAt(at))return std::pair{true,std::optional<Target>{}};
                auto key=types::key(region.getBlock(at).getTypeName());
                bool chest=key=="chest" || key=="trapped_chest" || key=="copper_chest";
                return std::pair{chest,chest?chestMate(region,hit):std::optional<Target>{}};
            },chestLatency.shellBudget(fromServer,currentStream && !detached && !safeMode && !historical && liveWorld));
            if(step==ChestHandoff::Step::Waiting){
                held.sample.reset();
                pointer.reset();hud.suspend();
                if(canWait){
                    if(pinNow){
                        auto deadline=motion.seen+std::chrono::milliseconds(chestLatency.budget(fromServer));
                        chestPin.arm(chestContext(),sight,held.transfer,now,deadline,
                                     [&](Target where){return chestLifetime(region,where);});
                        if(layout.diagnostics && chestPin.active())note(158,"double chest pin queued during handoff");
                        pinNow=false;
                    }else if(priorChestPin.valid(chestContext(),sight,now,ownerCurrent) &&
                             priorChestPin.pair.same(*held.transfer.first,*held.transfer.second)){
                        chestPin=std::move(priorChestPin);
                    }
                }
                if(auto prev=recentChests.find(sight,held.transfer,now,motion.seen,w,h,
                    [&](auto const& prior){return stillPaired(region,prior);})){
                    // Draw only the destination's last authorized response. Do not
                    // bind it, refresh the handoff deadline, collect changes or
                    // expose an interactive slot until the new response arrives.
                    auto const& box=*prev->sample;
                    BlockPos at{box.target.x,box.target.y,box.target.z};
                    auto const& block=region.getBlock(at);
                    auto const& raw=prev->card;
                    hud.draw(ui,box,layout,w,h,raw.content,{},p->getLevel(),&block,nullptr,
                             standalonePreview,&prev->sample,nullptr,{},false,&raw,&prev->plan,false,true,true);
                    chestCallback.drawn(box,true);
                    return;
                }
                auto card=held.card;
                motion.advance(card,now);
                chestCallback.indicator=now-held.transfer.waitingSince>=std::chrono::milliseconds(120);
                hud.pendingChest(ui,card,chestCallback.indicator);
                chestCallback.result=chestdiag::Placeholder;
                chestCallback.miss=recentChests.miss;
                return;
            }
            if(step==ChestHandoff::Step::Retire){
                recentChests.clear();
                motion={};pointer.reset();hud.clear();
            }
        }else held.transfer={};
        if(statusOnly && liveWorld && direct && !pin.view && !motion.shown.w &&
           view->slots.empty() && !view->info && expectsGrid(types::key(region.getBlock(
              BlockPos{direct->x,direct->y,direct->z}).getTypeName())) && motion.deferPartial(now)){
            // Wait at most one owning-world tick plus scheduling margin
            // instead of opening a tiny public status card first.
            pointer.reset();hud.suspend();return;
        }
        if(held.sample && !pin.view && (!view || (statusOnly && view->slots.empty())) &&
           (direct || !sight.direct)){
            // Retain only the outgoing render, never its selection or its
            // tooltip. Acquisition and validation of the next target run above.
            bool pending=false,gap=!view,replayTarget=true;
            if(direct && region.getChunkAt({direct->x,direct->y,direct->z})){
                BlockPos at{direct->x,direct->y,direct->z};
                auto key=types::key(region.getBlock(at).getTypeName());
                replayTarget=held.canReplayAt(*direct,key);
                pending=expectsGrid(key) || (!view && (types::lookup(key)!=types::count ||
                         region.getBlockEntity(at) || *direct==held.sample->target || direct==held.sample->mate));
                gap=!pending && !view;
            }
            if(replayTarget && (pending || gap) && held.covers(view,statusOnly,pending) &&
               motion.canReplay(now,speed,w,h,sight.dim,pending)){
                auto t=held.sample->target;
                BlockPos pos{t.x,t.y,t.z};
                if(region.getChunkAt(pos)){
                    auto const& old=region.getBlock(pos);
                    // Even a same-type replacement at the same coordinates must not
                    // inherit the outgoing inventory while the ray crosses a gap.
                    bool retainedPair=!held.sample->mate || (liveChest.source.lock()==held.sample &&
                        liveChest.pair.available && liveChest.pair.retained(ownerCurrent));
                    if(retainedPair && old.getTypeName()==held.type && (held.sample->slots.empty() || liveSlots(region,*held.sample,old))){
                        pointer.reset();hud.suspend();
                        auto card=held.card;
                        motion.advance(card,now);
                        auto heldLayout=layout;heldLayout.opacity=held.opacity;
                        // Replay the instrument while the jukebox inventory is in
                        // flight. Reacquire its support, never retain a block pointer.
                        Block const* support=nullptr;
                        if(held.sample->info && held.sample->info->note()){
                            BlockPos under{t.x,t.y-1,t.z};
                            if(region.getChunkAt(under))support=&region.getBlock(under);
                        }
                        hud.draw(ui,*held.sample,heldLayout,w,h,card.content,{},p->getLevel(),&old,nullptr,
                                 standalonePreview,&held.sample,support,{},false,&card,&plans.value,false,true);
                        chestCallback.drawn(*held.sample,true);
                        return;
                    }
                }
            }
        }
        std::optional<Preview> noCargo;
        if(view && entityTarget(view->target)){
            if(!view->slots.empty() || view->pendingLoot){
                auto uid=runtimeId(view->target);
                auto* a=p->getLevel().getRuntimeEntity(ActorRuntimeID{uid},false);
                if(a && a->getRuntimeID().rawID==uid &&
                   ((livestock::camel(a->getTypeName()) && view->slots.size()>1) ||
                    (livestock::packMount(a->getTypeName()) && !a->getStatusFlag(ActorFlags::Chested) &&
                     !(view->slots.size()==1 && livestock::saddleMount(a->getTypeName()) && livestock::saddle(view->slots[0]))))){
                    noCargo=livestock::withoutCargo(*view,a->getTypeName(),age);
                    view=&*noCargo;
                }
            }
            if(!ownBar)hp.reset();
            else if(view->health)hp=view->health;
            else if(!hp){
                auto* current=p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(view->target)},false);
                if(current && current->getRuntimeID().rawID==runtimeId(view->target))hp=mobHealth(*current);
            }
            // A health-bar provider must not change which other details survive.
            if(!layout.showProgress && (!visibleStatus(*view,layout) || view->localAge ||
                                        view->machine.readout.kind==Meter::Breed)){
                shortCard=livestock::withoutProgress(*view);
                view=&*shortCard;age.reset();
            }
        }
        // A stale immersion flag can survive underneath a water-filled roof.
        // Validate both received and locally estimated waiting phases here,
        // before pinning and before the clock starts. A real conversion persists.
        if(!pin.view && view && view->resident && village::soaking(view->resident->state) &&
           sight.direct==view->target && entityTarget(view->target)){
            auto t=view->target;
            auto* mob=detached?p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false):hit.getEntity();
            if(mob && mob->getRuntimeID().rawID==runtimeId(t) &&
               village::sourceMatches(view->resident->state,types::base(mob->getTypeName())) &&
               !village::wetHead(*mob,region)){
                waterClock.cancel(t);
                if(!shortCard || view!=&*shortCard)shortCard=*view;
                shortCard->resident.reset();
                view=&*shortCard;
            }
        }
        if(view && view->resident && view->info && !visibleStatus(*view,layout)){
            // Turning off progress does not disable a composter/cauldron's job link.
            if(!shortCard || view!=&*shortCard)shortCard=*view;
            shortCard->info.reset();view=&*shortCard;
        }
        if(!view || !visibleStatus(*view,layout) || (!hp && view->slots.empty() && !view->info && !view->resident &&
           view->extra.empty() && (!layout.machineDetails || view->machine.summary.empty()) &&
           !(entityTarget(view->target) && (layout.filters.allows("mob_spawn") || layout.filters.allows("mob_retention"))))){
            // A passing mob can intercept the ray one tick before its first
            // snapshot. Preserve only the totals, with the original deadline.
            if(!pin.view && sight.direct && entityTarget(*sight.direct) &&
               (hud.dashboard.verifiedDevice || hud.dashboard.interrupted)){
                auto id=runtimeId(*sight.direct);
                auto* a=detached?p->getLevel().getRuntimeEntity(ActorRuntimeID{id},false):hit.getEntity();
                if(a && a->getRuntimeID().rawID==id &&
                   extra::filteredBlocker(hud,*sight.direct,types::actorDisplayId(*a),layout,now,expanded,true)){
                    motion={};pointer.reset();return;
                }
            }
            motion={};pointer.reset();hud.clear();return;
        }
        if(view->info && view->info->animal())note(view->info->color?108:109,view->info->color?"animal timer":"animal stage");
        if(view->info && view->info->plant())note(110,"crop stage");
        auto t=view->target;
        auto actor=entityTarget(t)?((detached || pin.view)?p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false):hit.getEntity()):nullptr;
        if(entityTarget(t) && (!actor || actor->getRuntimeID().rawID!=runtimeId(t))) {pin={};pointer.reset();hud.clear();return;}
        auto retired=[&]{
            // A machine overlay can own an enriched copy. Only invalidate
            // the original sample whose binding we checked above.
            if(!pin.view && !historical && !displayed && !view->slots.empty())
                rejectInventory(binding.source.lock());
            else {motion={};pointer.reset();hud.clear();}
            pin={};
        };
        if(!actor && !region.getChunkAt(BlockPos{t.x,t.y,t.z})){retired();return;}
        auto block=actor?nullptr:&region.getBlock(BlockPos{t.x,t.y,t.z});
        auto type=actor?types::actorDisplayId(*actor):std::string_view(block->getTypeName());
        if(block && !view->slots.empty() && (pin.view || displayed || statusOnly || view->mate || view->slots.size()==27)
           && !liveSlots(region,*view,*block)){retired();return;}
        if((pin.view && pin.type!=type) || !layout.filters.allows(type,actor!=nullptr,view->mate.has_value())){
            pin={};
            pointer.reset();hud.clear();return;
        }
        // A special pin goes through the same target, filter and slot checks.
        // Skip transient server placeholders and the other chest during a switch.
        bool linkCapture=!pinNow && !pin.view && specialLink.matches(t,view->mate) &&
            specialLink.pending(sight,special,now) && !historical && !displayed &&
            (!fromServer || currentStream) &&
            (!storageGrid(type,actor!=nullptr) || !view->slots.empty() || view->pendingLoot) &&
            (!view->mate || (view==received.get() && liveChest.source.lock()==received && liveChest.pair.available));
        if(linkCapture)pinNow=true;
        // Only a new owner response that survived liveSlots and filters may
        // complete a deferred pin. Never pin a cached, merged or partial view.
        if(canWait && priorChestPin.active() && view==received.get() && !displayed && !statusOnly &&
           liveChest.source.lock()==received && liveChest.pair.available &&
           priorChestPin.take(chestContext(),sight,now,*view,readingAt,ownerCurrent)){
            pinNow=true;
            if(layout.diagnostics)note(159,"double chest pin resolved from fresh inventory");
        }
        if(pinNow && !pin.view){
            if(view!=received.get())received=std::make_shared<Preview const>(*view);
            uint64_t trackingId=view->resident?view->resident->runtime:0;
            if(actor && view->resident && view->resident->state==village::State::Resident)trackingId=runtimeId(t);
            pin={received,std::string(type),age,historical,trackingId};
            pin.captured=captured;pin.viaSpecial=linkCapture;view=received.get();
            if(!linkCapture)specialLink={};else specialLink.until={};
            if(!fromServer && !historical && DetailRead{}.missing(*view)){
                std::lock_guard lock(mutex);
                if(aim && matches(*view,aim->sight)){
                    aim->details.slot=DetailRead::all;
                    aim->capture=pin.view;
                }
            }
        }
        // The common path can use the saved layout directly (including all per-type colors).
        std::optional<Layout> adjusted;
        if(detached && layout.cameraSeparate){
            adjusted.emplace(layout).useCameraPlacement();
        }
        auto adjust=[&]() -> Layout& {return adjusted?*adjusted:adjusted.emplace(layout);};
        // The locked field already draws ripe crop outlines and totals.
        // Suppress its additional ready check only on this HUD card.
        if(special.radius && special.covers(t))adjust().tools.flags&=~extra::bit(30);
        if(!layout.showHeader && (historical || pin.view)){
            if(!adjusted)adjusted.emplace(layout);
            adjusted->showHeader=true;
        }
        bool storage=storageGrid(type,actor!=nullptr) && view->slots.size()>1 && !view->pendingLoot;
        if(layout.tools.on(42) && !(detached && layout.cameraSeparate)){
            int group=actor?3:view->info && view->info->plant()?2:!view->machine.summary.empty() || view->furnace?1:0;
            auto const& xyz=layout.tools.places[group];auto& l=adjust();
            l.x=xyz[0]*.01f;l.y=xyz[1]*.01f;l.scale=xyz[2]*.01f;
            l.pivotX=l.x;l.pivotY=l.y;l.dx=l.dy=0;
        }
        if(layout.tools.on(40)){
            if(now>=sampledLight){
                sampledLight=now+std::chrono::milliseconds(220);
                auto eye=p->getHeadPos();
                auto light=region.getBrightnessPair(BlockPos{int(std::floor(eye.x)),int(std::floor(eye.y)),int(std::floor(eye.z))});
                int sky=int(light.sky->mValue)-int(region.getDimension().mSkyDarken->mValue);
                luminance=std::clamp(float(std::max(sky,int(light.block->mValue)))/15.f,0.f,1.f);
            }
            adjust().opacity=std::clamp(layout.opacity*(.86f+.19f*luminance),.1f,1.f);
        }
        if(reduced)adjust().transition=0;
        if(layout.tools.on(41) && !expanded){
            auto& l=adjust();l.machineDetails=false;l.capacity=false;l.showHeader=true;
            if(storage)l.viewMode=1;
        }
        if(storage && layout.tools.on(6) && !expanded && std::none_of(view->slots.begin(),view->slots.end(),[](auto const& s){return s.count;})){
            auto& l=adjust();l.viewMode=1;l.capacity=false;l.showHeader=true;
        }
        if(diag30::safe.load()){
            auto& l=adjust();l.tools.flags=0;l.tools.overheadHealth=false;l.transition=0;l.villageLine=false;l.creakingLine=false;
        }
        auto const& cardLayout=adjusted?*adjusted:layout;
        auto const& plan=plans.get(*view,type,cardLayout,received);
        bool showSite=!view->resident || !view->resident->site() ||
            village::bed(types::base(type)) || layout.filters.allows("job_site");
        bool rosterFrame=actor && villageFrames.managed(runtimeId(t));
        bool fixedFrame=pin.view || rosterFrame || special.covers(t);
        overlays.locked=fixedFrame;
        bool showFrame=!safeMode && !historical && focus.visible(fixedFrame) &&
                       (pin.view || sight.direct==t || (view->mate && sight.direct==view->mate));
        auto tracked=pin.view && pin.live?&*pin.live:nullptr;
        std::optional<village::Info> water;
        std::optional<Target> drawnBed;
        if(actor && !pin.view && !historical && (types::base(type)=="zombie" || types::base(type)=="husk")){
            water=waterClock.sample(t,p->getLevel().getCurrentTick().tickID,view->resident);
            if(water)tracked=&*water;
        }
        if(view->resident){
            auto const& resident=tracked?*tracked:*view->resident;
            auto name=types::base(type);
            bool same=view->resident->site()?(!actor && (village::bed(name) || village::work(name))):
                bool(actor && (resident.transforming()?village::sourceMatches(resident.state,name):
                               resident.patient()?village::zombie(name):village::villager(name)));
            if(!same || (!showSite && view->slots.empty() && !view->info && view->machine.summary.empty())){
                pin={};pointer.reset();hud.clear();return;
            }
            if(!diag30::safe.load() && !historical && (pin.view || sight.direct==t) && t.dim==sight.dim &&
               resident.state==village::State::Resident && actor){
                if(villageWatch.roster.count)
                    village::pinned.observe(village::Watch::identity(actor,t.dim),*view);
                if(showFrame && (!pin.view || pin.viaSpecial || rosterFrame))villageFrames.draw(ui,sight,w,h,client.getGuiData()->mInvGuiScale,village::areaOf(view->extra),cardLayout);
            }
            if(showFrame && layout.villageLine && showSite && (pin.tracked || sight.direct==t)){
                if(!actor && (resident.state==village::State::Linked || resident.state==village::State::LastKnown ||
                              resident.state==village::State::Unloaded))
                    siteFrame.show(client,t,resident.runtime,cardLayout,{},village::bed(name),resident.rank);
                else if(actor && resident.state==village::State::Resident)
                    siteFrame.show(client,t,runtimeId(t),cardLayout,view->sites,false,resident.rank);
                if(siteFrame.selected){
                    // Reuse the actual crosshair entity on this HUD frame.
                    // A runtime lookup is needed only for the block -> villager direction.
                    auto marker=siteFrame.current;
                    if(villageFrames.managed(marker.runtime))marker.outline=false;
                    auto* subject=actor;
                    if(!subject && marker.runtime)
                        subject=p->getLevel().getRuntimeEntity(ActorRuntimeID{marker.runtime},false);
                    camera::Rendered shot;
                    {std::lock_guard lock(camera::frameMutex);shot=camera::frame;}
                    auto canvas=camera::VillageCanvas::create(ui,sight,w,h,client.getGuiData()->mInvGuiScale,shot);
                    canvas.lightFrames=reduced;
                    perf209::Timer linksTimer{perf209::Links,stats.watch};
                    camera::villageLine(canvas,marker,region,subject,&villageMotion,&drawnBed);
                    if(canvas.marks){
                        if(layout.diagnostics)diag30::linkSubmitted(marker.width,marker.style,canvas.marks,canvas.batched,canvas.solidBatch);
                        if(canvas.solidBatch)note(161,"village HUD: solid mesh submitted");
                        else if(canvas.batched)note(131,"village HUD: batched mesh submitted");
                        else note(132,"village HUD: rectangle fallback submitted");
                        if(marker.width==1)note(133,"village HUD: fine stroke submitted");
                    }
                    if(canvas.marks&1)note(120,"village HUD: resident outline submitted");
                    if(canvas.marks&2)note(121,"village HUD: site marker submitted");
                    if(marker.sites.bed && actor)note(122,"village: confirmed bed claim");
                    if(marker.sites.job && actor)note(123,"village: confirmed job claim");
                    if(!actor && subject)note(124,"village: loaded site owner");
                }else if(resident.site())note(125,"village: no confirmed owner for site");
            }
        }
        std::optional<extra::gear::State> animalState;
        bool heartBlock=!actor && types::base(type)=="creaking_heart";
        bool treeMob=actor && types::base(type)=="creaking";
        bool linkActive=showFrame && cardLayout.creakingLine;
        bool customFrame=rosterFrame || (actor && village::villager(types::base(type)) && !layout.village.residentBox) ||
            (siteFrame.selected && (!actor || siteFrame.current.outline)) ||
            ((treeMob || (heartBlock && heart::read(view->extra).runtime)) && linkActive) || special.covers(t) ||
            (route && !view->extra.marks.empty() && types::base(type)=="hopper");
        if(showFrame && !customFrame && !(detached && !actor && !pin.view && layout.outlineEnabled)){
            auto c=camera::focusCanvas(ui,sight,w,h,client.getGuiData()->mInvGuiScale);
            camera::VillageBatch batch(ui);
            if(batch.usable())c.batch=&batch;
            camera::targetBox(c,t,view->mate,actor,cardLayout,pin.view?cardLayout.frameColor(Preferences::PinFrame):cardLayout.outlineColor);
            c.flush();
        }
        if(heartBlock && !historical){
            auto binding=heart::read(view->extra);
            auto& state=animalState.emplace();
            state.source=binding.state;
            if(cardLayout.filters.allows("mob_spawn")){
                state.facts.spawn=livestock::spawnHint("creaking");
                state.facts.spawn2="树心两端需同向的苍白橡木原木";
            }
            if(binding.runtime){
                auto* linked=p->getLevel().getRuntimeEntity(ActorRuntimeID{binding.runtime},false);
                if(heart::matches(linked,t.dim,binding.runtime)){
                    auto const& pos=linked->getPosition();
                    state.position={int(std::floor(pos.x)),int(std::floor(pos.y)),int(std::floor(pos.z))};
                    if(linkActive && cardLayout.filters.allows("creaking",true)){
                        perf209::Timer linksTimer{perf209::Links,stats.watch};
                        heartFrame.draw(ui,sight,w,h,client.getGuiData()->mInvGuiScale,region,t,*linked,view->extra,cardLayout,reduced);
                    }
                }else state.source=heart::State::Missing;
            }
        }else if(treeMob){
            if(linkActive){
                perf209::Timer linksTimer{perf209::Links,stats.watch};
                heartFrame.draw(ui,sight,w,h,client.getGuiData()->mInvGuiScale,region,t,*actor,view->extra,cardLayout,reduced);
            }
        }else if(!historical && !view->extra.marks.empty() && (!layout.tools.on(41) || expanded || route)){
            bool chiefBed=drawnBed && siteFrame.selected && siteFrame.current.chief;
            auto routeMask=camera::visibleRouteMask(camera::villageRouteMask(featureMask(),chiefBed),layout.tools.on(41),expanded);
            if(!showFrame)routeMask&=(route && !fixedFrame)?extra::bit(19):0;
            if(special.target && special.radius)routeMask&=~extra::bit(35);
            if(!special.route.marks.empty())routeMask&=~extra::bit(19);
            if(!special.circuit.nodes.empty())routeMask&=~extra::bit(11);
            if(view->resident && !showOtherChiefBed())routeMask&=~extra::bit(22);
            if(chiefBed)note(130,"village HUD: chief pillow has priority over village centre");
            if(routeMask & (extra::bit(19)|extra::bit(22)|extra::bit(11)|extra::bit(35)))
                camera::routeMarks(ui,sight,w,h,client.getGuiData()->mInvGuiScale,*view,routeMask,cardLayout,region,
                                   drawnBed,reduced);
        }
        if(actor){
            auto diet=(cardLayout.showProgress || cardLayout.tools.on(26)) && !view->pendingLoot?
                      extra::breeding::lookup(type):nullptr;
            bool observed=cardLayout.showProgress && !view->resident && !view->pendingLoot &&
                          (age || view->localAge || (view->info && view->info->animal()));
            bool keep=cardLayout.filters.allows("mob_retention",true) && actor->hasType(ActorType::Mob) &&
                      !actor->isPlayer() && types::base(type)!="armor_stand";
            bool spawn=cardLayout.filters.allows("mob_spawn") && !view->pendingLoot &&
                       actor->hasType(ActorType::Mob) && !actor->isPlayer();
            auto detailFlags=cardLayout.tools.mobInfo;
            auto mobId=types::base(type);
            bool details=detailFlags && !view->pendingLoot && !historical && !pin.view &&
                !village::villager(mobId) && mobId!="armor_stand" && !actor->isPlayer() &&
                actor->hasType(ActorType::Mob) && (detailFlags!=extra::Tools::Cooldowns ||
                    mobId=="allay" || mobId=="camel" || mobId=="camel_husk" || mobId=="nautilus" || mobId=="zombie_nautilus");
            if(diet || observed || keep || spawn || details || !view->extra.lines.empty()){
                bool tame=actor->isTame() || actor->getStatusFlag(ActorFlags::Tamed);
                // A confirmed tame-only breeding timer also covers the single
                // frame before the client receives the owning entity flags.
                if(diet && diet->tame && view->machine.readout.kind==Meter::Breed)tame=true;
                auto id=types::base(type);
                bool special=keep && livestock::specialRetention(id);
                bool allay=id=="allay" && (detailFlags&extra::Tools::Cooldowns);
                auto facts=(observed || special || allay)?readFacts(t,*actor,id,view->extra,tame):livestock::Facts{};
                if(!allay && id=="allay"){
                    facts.remaining=-1;
                    if(facts.primary=="可以复制")facts.primary="跳舞中";
                }
                if(!observed)facts.primary=facts.hint=facts.exposure={};
                if(spawn){
                    facts.spawn=livestock::spawnHint(id);
                    if(treeMob)facts.spawn2="树心两端需同向的苍白橡木原木";
                }
                if(!keep){
                    facts.retention=facts.reason2=facts.reason3={};
                    if(facts.hint=="时间到或售罄后准备离开" || facts.hint=="已命名 · 天亮保留")facts.hint={};
                }
                animalState=extra::gear::State{extra::handUser(type),tame,actor->getHealth()>=actor->getMaxHealth(),diet,facts};
                if(details){
                    auto tick=actor->getLevel().getCurrentTick().tickID;
                    auto gen=generation.load(std::memory_order_relaxed);
                    auto& sample=detailSample;
                    if(sample.target!=t || sample.tick!=tick || sample.world!=gen || sample.flags!=detailFlags || sample.tame!=tame)
                        sample={t,tick,gen,detailFlags,tame,livestock::readDetails(*actor,*p,id,detailFlags,tame)};
                    animalState->details=sample.value;
                    if(allay && !observed)animalState->details.duplicate=facts.remaining;
                    // A species-specific primary row already contains the tame/sit state.
                    if(observed && (id=="parrot" || id=="zombie_nautilus") && sample.value.taming!="由你驯服")
                        animalState->details.taming={};
                }
                if(observed && types::base(type)=="sulfur_cube" && !view->slots.empty() && view->slots.front().count)
                    animalState->facts.primary="体内方块";
                if(keep){
                    auto& label=animalState->facts.retention;
                    if(label.empty())label="是否会刷掉未同步";
                    for(auto const& line:view->extra.lines)if(line.id==26 && livestock::isPersistence(line.text)){
                        if(special && line.text!="正在移除")break;
                        if(line.text=="正在移除")animalState->facts.reason2=animalState->facts.reason3={};
                        // Store a static label, never a string_view into an expiring packet.
                        label=line.text=="正在移除"?"正在移除":line.text=="不会自然刷掉"?"不会自然刷掉":
                              line.text=="远离后可能刷掉"?"远离后可能刷掉":"无自然刷掉规则";
                        break;
                    }
                }
            }
        }
        bool localOnly=!liveWorld.load(std::memory_order_relaxed) && !fromServer && !historical && !pin.view;
        auto measuredAt=view==received.get()?readingAt:(layered && view==&*layered?layeredReadingAt:std::nullopt);
        hud.dashboard.update(*view,cardLayout,now,expanded,toolPage,historical || bool(pin.view),false,animalState,localOnly,type,measuredAt);
        hud.dashboard.pagingActive=!pagerClaimed;
        if(actor && !hp && !view->resident && !view->info && !age && !view->pendingLoot && view->slots.empty() &&
           hud.dashboard.lines.empty() && view->machine.summary.empty()){
            motion={};pointer.reset();hud.clear();return;
        }
        if(hud.dashboard.detail && !hud.dashboard.lines.empty()){
            if(int(hud.dashboard.lines.size())>hud.dashboard.pageSize){
                auto base=cardFor(*view,w,h,cardLayout,plan,showSite,hp,1,age);
                hud.dashboard.fitDetails(w,h,cardLayout,base,toolPage);
            }else{
                auto fit=std::max(152.f,(w-6.f)/std::max(.35f,cardLayout.scale));
                hud.dashboard.footerWidth=std::min(hud.dashboard.footerWidth,fit);
            }
        }
        auto rows=motion.blockRows(*view,type,cardLayout,hud.dashboard.rows(),hud.dashboard.detail,
                                   statusOnly,liveWorld.load(std::memory_order_relaxed) && !pin.view && !historical,now);
        auto card=cardFor(*view,w,h,cardLayout,plan,showSite,hp,rows.footer,age,rows.device,hud.dashboard.footerWidth);
        extra::placeAboveHud(card,w,h,layout.tools.on(36));
        if(layout.tools.on(36))extra::avoidPanels(card,w,h,{cards.roster,cards.info,cards.diagnostics,
                                                           cards.lockTitle,cards.survey,cards.hsa});
        hud.pinLabel=pin.view?(pin.viaSpecial?Shortcut::unpack(layout.actions.resident(0,layout.pinKey)):Shortcut{layout.pinKey,0}).name():std::string{};
        card.tracking=tracked;
        card.syncedInventory=measuredAt.has_value() && !historical && !pin.view && !view->slots.empty() && !view->pendingLoot;
        if(historical)card.historySeconds=std::max(0,int(std::chrono::duration_cast<std::chrono::seconds>(now-captured).count()));
        motion.move(card,speed,w,h,now,t,view->mate,view->machine.readout.kind,statusOnly,&hud.hold.card);
        auto grid=card.content;
        std::optional<Pointer> gridFocus;
        if(plan.mode && plan.used){
            auto start=card.entry(plan.used/2);
            gridFocus=Pointer{start.x+start.size*.5f,start.y+start.size*.5f};
        }
        auto cursor=pointer.frame(view->pendingLoot || (view->slots.empty() && !(view->info && view->info->potion()))?0:activeInspect,grid,w,h,client.getGuiData()->mInvGuiScale,gridFocus);
        if (cursor) note(8,"inspection key held");
        if (view->mate && !sight.direct) note(9,"paired chest seam drawn");
        if (view->furnace) note(10,"furnace layout drawn");
        if(!historical && !pin.view && !statusOnly && sight.direct &&
           (*sight.direct==t || sight.direct==view->mate))recordVisible(*view,type,hp);
        Block const* below=nullptr;
        if(view->info && view->info->note()) {
            if(!block || (block->getTypeName()!="minecraft:noteblock" && block->getTypeName()!="minecraft:note_block"
                && block->getTypeName()!="noteblock" && block->getTypeName()!="note_block")) {
                pointer.reset();hud.clear();return;
            }
            BlockPos pos{t.x,t.y-1,t.z};
            if(region.getChunkAt(pos)) below=&region.getBlock(pos);
        }
        bool measureAlt=cursor && !altTimings.complete() && (view->slots.size()==27 || view->slots.size()==54);
        auto drawStart=measureAlt?Clock::now():Clock::time_point{};
        auto features=hud.draw(ui,*view,cardLayout,w,h,grid,cursor,p->getLevel(),block,actor,standalonePreview,view==received.get()?&received:nullptr,below,age,historical,&card,&plan,bool(pin.view));
        chestCallback.drawn(*view,historical);
        if(block && !historical && !pin.view && !card.tracking && !view->resident && !age && !view->pendingLoot){
            held.opacity=cardLayout.opacity;
            held.remember(*view,received,type);
            if(view->mate && view==received.get() && readingAt)
                // The packet may arrive between HUD start and taking the mutex.
                // Cache this completed frame even if the aim changes on the next one.
                recentChests.remember(received,*readingAt,std::max(now,*readingAt),sight,type,held.card,plan,w,h,
                                      [&](Target where){return liveChest.pair.owner(where);});
        }else held.sample.reset();
        if(measureAlt){
            bool hasGrid=(features&(2u|512u))!=0;
            if(altTimings.record(hasGrid,drawStart,Clock::now())){
                auto line=(hasGrid?altTimings.nested:altTimings.base).summary(hasGrid);
                note(hasGrid?118:117,line.c_str());
            }
        }else if(!altTimings.complete())altTimings.interrupt();
        if(detached)note(102,"free camera preview drawn");
        if(!(features&256)) note(94,"preview panel fallback drawn");
        if(!view->info && !view->pendingLoot && !(features&32)) note(95,"preview cell fallback drawn");
        if(standalonePreview && (features&2)) note(77,"standalone nested grid drawn without summary");
        if(actor) note(56,"entity preview drawn");
        if(block && block->getTypeName().ends_with("chiseled_bookshelf")) note(57,"bookshelf preview drawn");
        if(block && block->getTypeName().ends_with("jukebox")) note(58,"jukebox preview drawn");
        if(features&512) note(59,"bundle contents drawn");
        if (features&1) note(11,"item hover text drawn");
        if (features&2) note(12,"shulker contents drawn");
        if (features&4) note(13,"durability drawn");
        if (features&8) note(14,"Lamium grid marker received");
        if (features&16) note(16,"preview icon drawn with pickup disabled");
        if (features&32) note(17,"vanilla UI cells drawn");
        if (features&64) note(18,"container item and title drawn");
        if (features&128) note(19,"vanilla furnace indicators drawn");
        if (features&256) note(20,"vanilla UI panel drawn");
        if(displayed && view->slots.size()==3) {
            note(53,"shelf preview drawn");
            if(features&1) note(54,"shelf item hover drawn");
        } else if(displayed) {
            if(containerItemId(block->getTypeName())=="minecraft:glow_frame") note(48,"glow item frame drawn");
            else note(47,"item frame drawn");
            if(features&1) note(49,"item frame hover drawn");
        }
        else if (fromServer && received) note(6,"remote preview drawn");
        else note(7,"local preview drawn");
        if (!sawPreview) {
            ll::mod::NativeMod::current()->getLogger().info("First preview drawn");
            sawPreview=true;
        }
    }
public:
    bool load() {
        startup.begin(ll::mod::NativeMod::current()->getDataDir());
        options.file=ll::mod::NativeMod::current()->getConfigDir()/"config.json";
        auto base=options.file.parent_path().parent_path().parent_path().parent_path();
        drops::catalog.label=&extra::gear::item;
        extra::gear::load(base/"data"/"resource_packs"/"vanilla"/"texts");
        startup.mark("loaded, waiting for enable");
        return true;
    }
    bool enable() {
        using namespace ll::event;
        startup.mark("enable, registering packets");
        auto& bus=EventBus::getInstance();
        channel=registerChannel(this);
        if (!channel) {startup.mark("packet registration failed",true);return false;}
        startup.mark("diagnostics");
        auto dir=ll::mod::NativeMod::current()->getDataDir();
        std::error_code ec;
        std::filesystem::create_directories(dir,ec);
        status=ec ? std::filesystem::path{} : dir/"status.log";
        diag30::begin(ec ? std::filesystem::path{} : dir);
        logged=0;more=0;villageNotes=0;movieNotes=0;altTimings={};
        note(0,"ContainerPeek 3.0.1 client");
        if(diag30::safe.load())note(141,"safe mode active");
        startup.mark("key listener");
        hotkey=bus.emplaceListener<KeyInputEvent>([this](auto& e){if(!playback.replay.load())keyEvent(e);},EventPriority::Low);
        startup.mark("message and camera hooks");
        messages.open(*this);
        startup.mark("input, tick and render listeners");
        mouse=bus.emplaceListener<MouseInputEvent>([this](auto& e){
            if(playback.replay.load())return;
            auto id=e.actionButtonId();
            // The suspended HUD has already reset its inspection cursor.
            // Let pointer motion pass without its lock. Button releases still
            // reach the hotkey state machines below.
            if((id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative) &&
               inactiveHud.load(std::memory_order_relaxed))return;
            if(int vk=flightMouseVk(id);vk && linkPress.matches(vk)){
                auto c=ll::service::getClientInstance();
                bool game=c && c->getLocalPlayer() && c->isInGameInputEnabled() && gameplayTop(c->getScreenName());
                auto mods=heldModifiers();
                linkPress.observe(vk,e.buttonData()!=MouseAction::DataUp,mods,game);
                if(game && !mods){e.cancel();return;}
            }
            if(int vk=flightMouseVk(id);vk && flightPress.matches(vk)){
                bool down=e.buttonData()!=MouseAction::DataUp;
                auto c=ll::service::getClientInstance();
                bool game=c && c->getLocalPlayer() && c->isInGameInputEnabled() && gameplayTop(c->getScreenName());
                flightPress.observe(vk,down,0,game && (!heldModifiers() || camera::flight.enabled()));
                if(game){e.cancel();return;}
            }
            if(pointer.feed(e,[]{
                auto c=ll::service::getClientInstance();
                return c && c->isInGameInputEnabled() && gameplayTop(c->getScreenName());
            })){note(15,"inspection cursor moved");return;}
            if(!camera::flight.enabled() || id==MouseAction::ActionMove || id==MouseAction::ActionMoveRelative)return;
            auto c=ll::service::getClientInstance();
            if(!c || !camera::flight.active(&*c) || !c->isInGameInputEnabled() || !gameplayTop(c->getScreenName()))return;
            // Keep native look input. Suppress presses that could interact from the body.
            if(e.buttonData()!=MouseAction::DataUp)e.cancel();
        });
        filmTick=bus.emplaceListener<ClientLevelTickEvent>([this](auto& ev){
            try{
                playback.update([this](unsigned n,char const* msg){note(n,msg);});
                if(playback.replay.load() && !diag30::safe.load())playback.sampleLegacy(ev.level());
            }
            catch(...){note(190,"Playback sync unavailable");}
        });
        tick=bus.emplaceListener<ServerLevelTickEvent>([this](auto& e){localTick(e.level());});
        render=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){paint(e);});
        inventoryStart=bus.emplaceListener<BeforeUIRenderEvent>([this](auto& e){
            if(settingsMenu.refreshSaved(options))syncPreviewState();
            bool keep=!liveWorld && rememberEnabled(options.layout);
            bool film=playback.replay.load();
            if(keep || film || playback.writing.load()){
                try{
                    auto& seen=film?openedMovie:history;
                    auto observe=[&](Preview const& v,std::string_view id){
                        if(!film){
                            // A blank grid on GUI open can still be loading.
                            if(std::any_of(v.slots.begin(),v.slots.end(),[](auto const& slot){return slot.count;}))
                                recordVisible(v,id);
                            return;
                        }
                        auto state=playback.state();
                        if(!options.layout.playbackPreview || !movie::visible(state) ||
                           state.seekGeneration!=filmGeneration || !movie::supported(id,v))return;
                        // An all-empty open UI can be the initial loading pass.
                        if(std::none_of(v.slots.begin(),v.slots.end(),[](auto const& slot){return slot.count;}))return;
                        note(198,"Playback open inventory captured");
                        replayScreens.assign(replayScreens.choose(v),
                            {std::make_shared<Preview const>(movie::snapshot(v)),std::string(id),state.currentTick});
                    };
                    if(captureVisible(seen,e,options.layout,observe,keep && !film))note(111,"open container observed locally");
                }catch(...){history.reset();openedMovie.reset();note(113,"open container unavailable");}
            }
            if(film)return;
            try {inventoryTip::begin(e,options);}
            catch(...) {inventoryTip::reset();note(78,"standalone hover read failed");}
        });
        // Lamium uses Lowest. Register just after it for boxes with only single items.
        overlayEnd=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){
            if(playback.replay.load())return;
            statues::finish(e);
            if(!standalonePreview) return;
            try {
                inventoryHud.setLanguage(options.layout.language);
                inventoryHud.setAdaptive(options.layout.adaptiveColors);
                auto result=inventoryTip::finish(e,inventoryHud);
                if(result&2) note(79,"standalone shulker hover grid drawn");
                if(result&1024) note(80,"native inventory summary replaced");
            } catch(...) {inventoryTip::reset();inventoryHud.clear();note(81,"standalone tooltip drawing failed");}
        },
            static_cast<EventPriority>(int(EventPriority::Lowest)+1));
        leave=bus.emplaceListener<ClientExitLevelEvent>([this](auto&){exitLevel();});
        if (!tick || !render || !inventoryStart || !overlayEnd || !leave || !mouse || !hotkey) {
            startup.mark("listener registration failed",true);disable();return false;
        }
        startup.mark("settings listeners");
        settingsMenu.start(options.file,[this](unsigned n,char const* msg){note(n,msg);});
        auto change=[this](std::string_view name){if(name=="Lamium" || name=="ModMenuBE") hostChanged=true;};
        auto& registry=Registry::getInstance();
        onEnableMod=registry.executeOnModEnable(change);
        onDisableMod=registry.executeOnModDisable([this,change](std::string_view name){
            if(name=="playback")playback.close();
            change(name);
        });
        startup.mark("inventory and host integration");
        syncHost();
        ll::mod::NativeMod::current()->getLogger().info("ContainerPeek client enabled | local + server");
        startup.mark("enabled",true);
        return true;
    }
    bool disable() {
        auto& registry=Registry::getInstance();
        if(onEnableMod) registry.eraseOnModCallback(*onEnableMod);
        if(onDisableMod) registry.eraseOnModCallback(*onDisableMod);
        onEnableMod.reset(); onDisableMod.reset();
        inventoryTip::stop();
        statues::stop();
        releaseFlight();flightPress.clear();
        settingsMenu.stop();
        camera::listen=false;
        camera::forget();
        messages.close();
        auto& bus=ll::event::EventBus::getInstance();
        pointer.reset();
        for (auto ptr : {&filmTick,&hotkey,&mouse,&overlayEnd,&inventoryStart,&render,&tick,&leave}) if (*ptr) {bus.removeListener(*ptr); ptr->reset();}
        playback.close();
        if (channel) { unregisterChannel(); channel=false; }
        exitLevel();
        diag30::end();
        return true;
    }
};
} // namespace peek

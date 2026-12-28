#pragma once
#include "ScriptChannel.h"
#include "ExtraWire.h"
#include "ReadContainer.h"
#include "Settings.h"
#include "Hud.h"
#include "InspectInput.h"
#include "LamiumMenu.h"
#include "PauseDialogLayer.h"
#include <mc/deps/input/HIDController.h>
#include <mc/client/game/ClientInstance.h>
#include <ll/api/service/TargetedBedrock.h>
#include "StatueIcons.h"
#include "InventoryHover.h"
#include "Flight.h"
#include "CameraGuide.h"
#include "RouteMarks.h"
#include "CreakingLink.h"
#include "MobBars.h"
#include "ClientHistory.h"
#include "AnimalPreview.h"
#include "ReadMobFacts.h"
#include "SpawnRules.h"
#include "WaterClock.h"
#include "HeadWater.h"
#include "Performance.h"

namespace peek {
class Client final : public net::IPacketHandler, public script::Sink {
    script::Connection messages;
    std::optional<ll::memory::HookRegistrar<camera::Capture,camera::WorldSelection,camera::BodySelection,camera::BodyCursor,camera::SpectatorHand,
        camera::FlightInput,camera::HoldPerspective,camera::LookOnly,menu::PauseDialogLayer>> capture;
    std::atomic_bool cameraOffered=false,rangeOffered=false;
    bool detached=false;
    work::Relay traffic;
    work::Display display,synced;
    bool syncedProgress=true;
    LastSeen history;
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
    mutable std::atomic<uint64_t> logged=0,more=0,villageNotes=0;
    void note(unsigned stage, char const* text) const {
        auto bit=uint64_t{1}<<(stage%64);
        auto& flags=stage<64?logged:stage<128?more:villageNotes;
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
    };
    mutable std::mutex mutex;
    std::optional<Aim> aim;
    uint64_t nextAim=0;
    PreviewStream stream;
    mutable std::atomic_bool streamOffered=false;
    mutable wire52::Receiver incoming;
    wire52::Backoff localFailures,extraFailures;
    mutable std::atomic_uint generation{};
    unsigned tickGeneration=0;
    extra::FramePace pace;
    Clock::time_point sampledLight{},sampledEntity{};
    float luminance=.5f;
    std::optional<Target> living;
    std::optional<Preview> clientLiving;
    bool route=false;
    unsigned keys=0;
    int toolPage=0;
    bool showOtherChiefBed() const{
        auto const& l=options.layout;
        return l.tools.showChiefBed && l.villageLine && l.filters.allows("bed");
    }
    uint64_t featureMask() const{
        auto const& l=options.layout;
        auto bits=l.tools.flags;
        // Only request this optional village data. The text switch remains
        // independent in Dashboard; no additional flag is sent on the wire.
        if(showOtherChiefBed())bits|=extra::bit(22);
        // Auxiliary mob data uses the existing living-entity channel, even
        // if equipment/food tips themselves are switched off in the HUD.
        if(l.showProgress || l.creakingLine || l.filters.allows("creaking_heart") || l.filters.allows("mob_retention",true))bits|=extra::bit(26);
        if(!route)bits&=~extra::bit(19);
        if(!l.machineDetails)bits&=~(extra::bit(20)-extra::bit(8));
        if(!l.showProgress)bits&=~(extra::bit(36)-extra::bit(30));
        return bits;
    }
    void forgetTools(){
        route=false;keys=0;toolPage=0;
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
    ll::event::ListenerPtr tick,render,inventoryStart,overlayEnd,leave,mouse,hotkey;
    TogglePress press,pinPress,flightPress{true},linkPress{true};
    camera::FlightRig rig;
    PlanCache plans;
    PanelMotion motion;
    ChestLatency chestLatency;
    livestock::Arrival animalArrival;
    // Snow exposure queries can touch several chunk/biome maps. Reuse their
    // immutable results at high refresh rates, never a pointer into a world.
    struct SnowSample {
        std::optional<Target> target;
        uint64_t tick{};
        livestock::Facts value{};
    } snowSample;
    livestock::Facts readFacts(Target t,Actor const& actor,std::string_view species,ExtraData const& data,bool tame){
        if(species!="snow_golem")return livestock::observe(actor,species,data,tame);
        auto tick=actor.getLevel().getCurrentTick().tickID;
        if(snowSample.target!=t || snowSample.tick!=tick)
            snowSample={t,tick,livestock::observe(actor,species,data,tame)};
        return snowSample.value;
    }
    village::WaterClock waterClock;
    camera::VillageMotion villageMotion;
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
    int lastInspect=-1;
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
        settingsMenu.connect(bindings);
        lamiumKeys.connect(bindings);
        currentCheck={}; lastInspect=-1; noticeUntil={};
    }
    void keyEvent(ll::event::KeyInputEvent& e) {
        auto vk=e.keyCode();
        bool switchCam=!flightMouseKey(vk) && flightPress.matches(vk);
        if(!press.matches(vk) && !pinPress.matches(vk) && !linkPress.matches(vk) && !switchCam)return;
        if(!e.isDown()){
            // Releases always reach Bedrock, even for keys held before takeoff.
            press.observe(vk,false,0,false);pinPress.observe(vk,false,0,false);
            flightPress.observe(vk,false,0,false);linkPress.observe(vk,false,0,false);return;
        }
        auto c=ll::service::getClientInstance();
        bool game=c && !e.controller().mTextboxIsFocused && !e.controller().mTextboxIsSelected
                  && c->isInGameInputEnabled() && c->getLocalPlayer() && gameplayTop(c->getScreenName());
        auto mods=heldModifiers();
        if(switchCam && game && !(mods&4) && (!mods || camera::flight.enabled())){
            flightPress.observe(vk,true,0,true);
            e.cancel();return;
        }
        if(!flightMouseKey(vk) && linkPress.matches(vk))linkPress.observe(vk,true,mods,game);
        if(press.matches(vk))press.observe(vk,true,mods,game);
        if(pinPress.matches(vk))pinPress.observe(vk,true,mods,game);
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
            clear();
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
                clear();camera::forget();
                notify("内置镜头已开启");
                note(114,"native camera attached");
            }
            auto delta=fly.update(&client,dim,l.flightSpeed,held(options.inspectKey),now);
            if(!delta || !rig.move(client,player,*delta))endFlight();
        }catch(...){failed();}
    }
    bool flightBlocked=false;
    int checkedFlight=-1,checkedLink=-1;
    bool linkBlocked=false;
    void toggleFrame(MinecraftUIRenderContext& ui,float w,float h,bool playable) {
        auto now=Clock::now();
        Shortcut chosen{options.toggleKey,options.toggleModifiers};
        press.bind(chosen);
        Shortcut fixed{options.layout.pinKey,0};
        pinPress.bind(fixed);
        pinNow=pinPress.take(fixed) && playable && options.layout.enabled;
        bool request=press.take(chosen) && playable;
        if(!playable){linkPress.clear();flightPress.clear();endFlight();return;}
        Shortcut link{options.layout.villageKey,0};
        bool linkRequest=linkPress.take(link);
        auto notify=[&](std::string text){notice=loc::text(text,options.layout.language);noticeUntil=now+std::chrono::milliseconds(2100);};
        bool keyScan=lamiumKeys.refresh(request || linkRequest) || chosen!=lastBinding || options.inspectKey!=lastInspect;
        if(keyScan) {
            auto check=lamiumKeys.check(chosen,options.inspectKey);
            if(check.blocked && (!currentCheck.blocked || check.message!=currentCheck.message || chosen!=lastBinding))
                notify("预览开关键暂停 · "+check.message);
            else if(!check.blocked && currentCheck.blocked && chosen==lastBinding)
                notify("容器预览 · 快捷键已恢复");
            lastBinding=chosen;lastInspect=options.inspectKey;currentCheck=std::move(check);
        }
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
            if(pin.view){pin={};pinNow=false;notify("已取消固定");}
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
    void clear(bool keepCamera=false) {
        mobBars.reset();
        animalArrival={};
        if(!keepCamera)forgetTools();
        camera::stopHeartTracking();
        camera::clearSite();motion={};villageMotion={};
        linkPress.clear();pin={};merged={};pinNow=false;
        if(!keepCamera && camera::needView.load(std::memory_order_relaxed))camera::forget();
        if(camera::guideOwner.load(std::memory_order_relaxed))camera::guideOwner=nullptr;
        display.reset();synced.reset();
        relay({});
        pointer.reset();
        std::lock_guard lock(mutex);
        // A suspended receiver skips deltas even if the last view was pinned
        // or had no aim. Resume on a fresh revision, not a partial inventory.
        if(stream.active() && !stream.paused && (aim || inactiveHud.load(std::memory_order_relaxed)))renewStream=true;
        aim.reset();
        latest={};
        hud.clear();
    }
    void exitLevel() {
        animalArrival={};waterClock={};snowSample={};
        forgetTools();
        ++generation;
        extra::clearSignalCaches();extra::clearNatureCaches();
        stats={};chestLatency={};perf209::drain();
        if(options.layout.tools.on(50)){plans={};altTimings={};hud.dashboard={};}
        camera::clearSite();motion={};villageMotion={};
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
        stream={};incoming={};streamOffered=false;renewStream=false;
        scriptSession=scriptLive=scriptVillage=false;
        remote=false;
        nextAck={};
        hud.clear();
    }
    void received(std::string_view key,std::string_view value) override {
        if(key==script::interest && (value=="?" || value=="?h" || value=="?x" || value=="?w")){
            {std::lock_guard lock(mutex);stream.vitals|=value!="?";stream.wide|=value=="?w";stream.extras|=value=="?x" || stream.wide;}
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
                auto v=incoming.read(value,true,stream.revision,stream.wide);
                if(incoming.resync)streamOffered=true;
                if(v && aim && matches(*v,aim->sight))publish(std::move(v),true);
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
                auto v=incoming.read(data,false,stream.revision,stream.wide);
                if(incoming.resync)streamOffered=true;
                if(v && aim && matches(*v,aim->sight))publish(std::move(v),true);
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
        if(!readingPreviews())return;
        liveWorld.store(true,std::memory_order_relaxed);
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
            tickGeneration=current;localFailures={};extraFailures={};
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
            catch(...){extraFailures.failed(*target,Clock::now());}
        }
        std::lock_guard lock(mutex);
        if (!aim || aim->serial!=a->serial || aim->capture || aim->actor!=a->actor || aim->camera!=a->camera) return;
        if (result && matches(*result,aim->sight)) publish(std::move(result));
        else if (!result && aim->sight.direct==*target) publish({});
    }
    camera::MobBars mobBars;
    void suspendHud(){
        if(inactiveHud.load(std::memory_order_relaxed) && !rig.engaged() && !camera::flight.enabled())return;
        inactiveHud=true;
        endFlight();flightPress.clear();clear();
    }
    void paint(ll::event::AfterUIRenderEvent& ev) {
        if(hostChanged.exchange(false)) syncHost();
        statues::beginOverlay(ev);
        auto icons=statues::stages.exchange(0);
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
        if(menu::pauseScreen(name)) {
            suspendHud();
            settingsMenu.pause(ev,name);
            return;
        }
        if (name!="hud_screen" && name!="hud" && name!="hud.hud_screen") {
            if (name=="inventory_screen" || name=="chat_screen" || name=="start_screen" ||
                name=="settings_screen" || name=="options_screen") {
                suspendHud();
                settingsMenu.leavePause();
            }
            return;
        }
        camera::SiteFrame siteFrame;
        camera::CreakingFrame heartFrame;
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
        if(playing){
            if(inactiveHud.load(std::memory_order_relaxed))inactiveHud=false;
            settingsMenu.leavePause(&client);
            // Native settings transitions can leave a HUD pass on top even
            // after input has moved away. Poll only during real gameplay.
            if(!saved)options.refresh();
        }
        toggleFrame(ui,screen.mSize->x,screen.mSize->y,playing);
        if(!playing){suspendHud();return;}
        // Process K before scheduling any resources, even on the retry frame.
        syncPreviewState();
        if (!options.layout.enabled) return;
        if (!client.getGuiData()->isHudElementVisible(HudElement::Crosshair)) {
            clear();
            return;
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
        stats.setWatch(options.layout.tools.on(51));
        bool profile=options.layout.diagnostics || stats.watch;
        Performance::Timing timing{profile?&stats:nullptr,profile?Clock::now():Clock::time_point{}};
        if(profile){
            bool detail=stats.watch && !stats.sections.empty() &&
                (std::chrono::duration_cast<std::chrono::seconds>(Clock::now().time_since_epoch()).count()/2)%2;
            Hud::badge(ui,detail?stats.sections:stats.watch && !stats.summary.empty()?stats.summary:stats.caption,
                       screen.mSize->x,screen.mSize->y);
        }
        if(!guideReady || guideVersion!=options.last){
            camera::configureGuide(options.layout);
            guideReady=true;guideVersion=options.last;
        }
        auto const& hit=p->getLevel().getHitResult();
        if(camera::previewDistance.load(std::memory_order_relaxed)!=int(options.layout.freeCameraDistance)){
            camera::previewDistance.store(int(options.layout.freeCameraDistance),std::memory_order_relaxed);
            clear();
        }
        auto viewCam=camera::current(client,*p);
        if(viewCam.detached!=detached){
            detached=viewCam.detached;
            clear();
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
        if(detached && !viewCam.pose){clear(true);note(103,"waiting for rendered camera");return;}
        relay(pin.view?std::nullopt:viewCam.pose);
        auto sight=viewCam.selected ? *viewCam.selected :
            viewCam.pose ? camera::worldPick(*p,*viewCam.pose,viewCam.when) : playerSight(*p,hit,bodyReach);
        if(viewCam.pose && sight.direct){
            note(100,"camera hit selected");
            if(options.layout.cameraLabel)Hud::badge(ui,distanceLabel(sight.limit),screen.mSize->x,screen.mSize->y,true);
        }
        auto now=Clock::now();
        auto heldKey=[](int k){return k && (GetAsyncKeyState(k)&0x8000)!=0;};
        bool expanded=heldKey(options.inspectKey);
        auto chords=expanded?unsigned(heldKey('R')+2*heldKey(VK_PRIOR)+4*heldKey(VK_NEXT)):0u;
        auto down=chords&~keys;keys=chords;
        if(!options.layout.tools.on(19))route=false;
        if(down&2)--toolPage;
        if(down&4)++toolPage;
        auto notifyTool=[&](std::string line){
            notice=std::move(line);noticeUntil=now+std::chrono::milliseconds(1350);
        };
        if((down&1) && options.layout.tools.on(19) && options.layout.machineDetails){
            route=!route;
            notifyTool(loc::text("追踪漏斗路线",options.layout.language)+(route?"  ON":"  OFF"));
        }
        pace.sample(now);
        auto id=p->getOrCreateUniqueID().rawID;
        std::shared_ptr<Preview const> received;
        auto& region=p->getDimensionBlockSource();
        if(options.layout.tools.overheadHealth){
            perf209::Timer barsTimer{perf209::Bars,stats.watch};
            auto const& sz=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
            mobBars.draw(ui,*p,sight,sz.x>32?sz.x:screen.mSize->x,sz.y>32?sz.y:screen.mSize->y,
                         client.getGuiData()->mInvGuiScale,now,generation.load(std::memory_order_relaxed),
                         options.layout.tools);
        }else if(camera::barTracking.load(std::memory_order_relaxed))mobBars.reset();
        auto direct=sight.direct;
        if(direct && (entityTarget(*direct) || sight.limit<=0 || pin.view)) direct.reset();
        if(direct && options.layout.filters.needsTargetCheck()){
            auto const& block=region.getBlock(BlockPos{direct->x,direct->y,direct->z});
            if(!options.layout.filters.allows(block.getTypeName(),false,chestMate(region,*direct).has_value())){
                std::lock_guard guard(mutex);
                if(aim && stream.active())renewStream=true;
                aim.reset();latest.reset();display.reset();synced.reset();
                motion={};hud.clear();pointer.reset();return;
            }
        }
        display.sample(direct,direct?p->getLevel().getCurrentTick().tickID:0,now,
            [&](Target t){return displayedItems(region,t);});
        bool displayed=display.base.has_value();
        bool needsContents=display.bundle;
        bool fromServer=false;
        std::string revisionRequest;
        {
            std::lock_guard lock(mutex);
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
            }else if(pin.view || (displayed && !needsContents) || (sight.seamsChecked && !sight.direct)) aim.reset();
            else {
                if(!aim || aim->capture || aim->sight.dim!=sight.dim || aim->sight.direct!=sight.direct)++nextAim;
                aim=Aim{sight,id,now,detached,options.layout.showProgress,options.layout.machineDetails,options.layout.freeCameraDistance,options.layout.filters,nextAim};
                aim->features=featureMask();
                aim->otherChiefBed=showOtherChiefBed();
                if (latest && now-arrived<std::chrono::milliseconds(1250) && matches(*latest,sight)){
                    received=latest;
                    if(!remote)aim->details=hud.demand;
                }
                fromServer=remote;
            }
        }
        if(!revisionRequest.empty())script::sendInterest(std::move(revisionRequest));
        // Never discard a newer packet while rejecting an earlier snapshot.
        // The first invalid pair might not yet have a binding at all.
        auto rejectInventory=[&](std::shared_ptr<Preview const> const& sample){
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
            }
            if(!valid){
                rejectInventory(received);
                received.reset();
            }
        }
        auto view=display.view(received);
        auto const& layout=options.layout;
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
        if(justExtra && synced.base && view->target==synced.base->target){
            layered=synced.base;layered->extra=view->extra;
            machines::mergeSignal(layered->machine,layered->extra.signal);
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
        chestLatency.observe(direct,received.get(),now);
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
            },chestLatency.budget(fromServer));
            if(step==ChestHandoff::Step::Waiting){
                held.sample.reset();
                pointer.reset();hud.suspend();
                auto card=held.card;
                motion.advance(card,now);
                hud.pendingChest(ui,card);
                return;
            }
            if(step==ChestHandoff::Step::Retire){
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
            bool pending=false,gap=!view;
            if(direct && region.getChunkAt({direct->x,direct->y,direct->z})){
                BlockPos at{direct->x,direct->y,direct->z};
                auto key=types::key(region.getBlock(at).getTypeName());
                pending=expectsGrid(key) || (!view && (types::lookup(key)!=types::count ||
                         region.getBlockEntity(at) || *direct==held.sample->target || direct==held.sample->mate));
                gap=!pending && !view;
            }
            if((pending || gap) && held.covers(view,statusOnly,pending) &&
               motion.canReplay(now,speed,w,h,sight.dim,pending)){
                auto t=held.sample->target;
                BlockPos pos{t.x,t.y,t.z};
                if(region.getChunkAt(pos)){
                    auto const& old=region.getBlock(pos);
                    if(old.getTypeName()==held.type && (held.sample->slots.empty() || liveSlots(region,*held.sample,old))){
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
        if(pinNow && !pin.view){
            if(view!=received.get())received=std::make_shared<Preview const>(*view);
            uint64_t trackingId=view->resident?view->resident->runtime:0;
            if(actor && view->resident && view->resident->state==village::State::Resident)trackingId=runtimeId(t);
            pin={received,std::string(type),age,historical,trackingId};
            pin.captured=captured;view=received.get();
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
            auto& l=adjusted.emplace(layout);
            l.x=layout.cameraX;l.y=layout.cameraY;l.scale=layout.cameraScale;
            l.pivotX=l.pivotY=.5f;l.dx=l.dy=0;
        }
        if(!layout.showHeader && (historical || pin.view)){
            if(!adjusted)adjusted.emplace(layout);
            adjusted->showHeader=true;
        }
        auto adjust=[&]() -> Layout& {return adjusted?*adjusted:adjusted.emplace(layout);};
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
        auto const& cardLayout=adjusted?*adjusted:layout;
        auto const& plan=plans.get(*view,type,cardLayout,received);
        bool showSite=!view->resident || !view->resident->site() ||
            village::bed(types::base(type)) || layout.filters.allows("job_site");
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
            if(layout.villageLine && showSite && !historical && (pin.tracked || sight.direct==t)){
                if(!actor && (resident.state==village::State::Linked || resident.state==village::State::LastKnown ||
                              resident.state==village::State::Unloaded))
                    siteFrame.show(client,t,resident.runtime,cardLayout,{},village::bed(name),resident.rank);
                else if(actor && resident.state==village::State::Resident)
                    siteFrame.show(client,t,runtimeId(t),cardLayout,view->sites,false,resident.rank);
                if(siteFrame.selected){
                    // Reuse the actual crosshair entity on this HUD frame.
                    // A runtime lookup is needed only for the block -> villager direction.
                    auto const& marker=siteFrame.current;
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
                        if(canvas.batched)note(131,"village HUD: batched mesh submitted");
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
        bool linkActive=!historical && layout.creakingLine && (pin.view || sight.direct==t);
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
                    if(linkActive)
                        heartFrame.draw(ui,sight,w,h,client.getGuiData()->mInvGuiScale,region,t,*linked,view->extra,layout);
                }else state.source=heart::State::Missing;
            }
        }else if(treeMob){
            if(linkActive)heartFrame.draw(ui,sight,w,h,client.getGuiData()->mInvGuiScale,region,t,*actor,view->extra,layout);
        }else if(!historical && !view->extra.marks.empty() && (!layout.tools.on(41) || expanded)){
            bool chiefBed=drawnBed && siteFrame.selected && siteFrame.current.chief;
            auto routeMask=camera::villageRouteMask(featureMask(),chiefBed);
            if(chiefBed)note(130,"village HUD: chief pillow has priority over village centre");
            if(routeMask & (extra::bit(19)|extra::bit(22)))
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
            if(diet || observed || keep || spawn || !view->extra.lines.empty()){
                bool tame=actor->isTame() || actor->getStatusFlag(ActorFlags::Tamed);
                // A confirmed tame-only breeding timer also covers the single
                // frame before the client receives the owning entity flags.
                if(diet && diet->tame && view->machine.readout.kind==Meter::Breed)tame=true;
                auto id=types::base(type);
                bool special=keep && livestock::specialRetention(id);
                auto facts=(observed || special)?readFacts(t,*actor,id,view->extra,tame):livestock::Facts{};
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
        hud.dashboard.update(*view,cardLayout,now,expanded,toolPage,historical || bool(pin.view),false,animalState,localOnly);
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
        card.tracking=tracked;
        if(historical)card.historySeconds=std::max(0,int(std::chrono::duration_cast<std::chrono::seconds>(now-captured).count()));
        motion.move(card,speed,w,h,now,t,view->mate,view->machine.readout.kind,statusOnly,&hud.hold.card);
        auto grid=card.content;
        std::optional<Pointer> focus;
        if(plan.mode && plan.used){
            auto start=card.entry(plan.used/2);
            focus=Pointer{start.x+start.size*.5f,start.y+start.size*.5f};
        }
        auto cursor=pointer.frame(view->pendingLoot || (view->slots.empty() && !(view->info && view->info->potion()))?0:options.inspectKey,grid,w,h,client.getGuiData()->mInvGuiScale,focus);
        if (cursor) note(8,"inspection key held");
        if (view->mate && !sight.direct) note(9,"paired chest seam drawn");
        if (view->furnace) note(10,"furnace layout drawn");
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
        if(block && !historical && !pin.view && !card.tracking && !view->resident && !age && !view->pendingLoot){
            held.opacity=cardLayout.opacity;
            held.remember(*view,received,type);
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
        options.file=ll::mod::NativeMod::current()->getConfigDir()/"config.json";
        auto base=options.file.parent_path().parent_path().parent_path().parent_path();
        extra::gear::load(base/"data"/"resource_packs"/"vanilla"/"texts");
        return true;
    }
    bool enable() {
        using namespace ll::event;
        auto& bus=EventBus::getInstance();
        channel=registerChannel(this);
        if (!channel) return false;
        auto dir=ll::mod::NativeMod::current()->getDataDir();
        std::error_code ec;
        std::filesystem::create_directories(dir,ec);
        status=ec ? std::filesystem::path{} : dir/"status.log";
        logged=0;more=0;villageNotes=0;altTimings={};
        note(0,"ContainerPeek 2.1.0 client");
        hotkey=bus.emplaceListener<KeyInputEvent>([this](auto& e){keyEvent(e);},EventPriority::Low);
        messages.open(*this);
        capture.emplace();
        mouse=bus.emplaceListener<MouseInputEvent>([this](auto& e){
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
        tick=bus.emplaceListener<ServerLevelTickEvent>([this](auto& e){localTick(e.level());});
        render=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){paint(e);});
        inventoryStart=bus.emplaceListener<BeforeUIRenderEvent>([this](auto& e){
            if(settingsMenu.refreshSaved(options))syncPreviewState();
            if(!liveWorld && rememberEnabled(options.layout)){
                try {if(captureVisible(history,e,options.layout))note(111,"open container observed locally");}
                catch(...){history.reset();note(113,"open container unavailable");}
            }
            try {inventoryTip::begin(e,options);}
            catch(...) {inventoryTip::reset();note(78,"standalone hover read failed");}
        });
        // Lamium uses Lowest. Register just after it for boxes with only single items.
        overlayEnd=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){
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
        if (!tick || !render || !inventoryStart || !overlayEnd || !leave || !mouse || !hotkey) { disable(); return false; }
        settingsMenu.start(options.file,[this](unsigned n,char const* msg){note(n,msg);});
        auto change=[this](std::string_view name){if(name=="Lamium") hostChanged=true;};
        auto& registry=Registry::getInstance();
        onEnableMod=registry.executeOnModEnable(change);
        onDisableMod=registry.executeOnModDisable(change);
        syncHost();
        ll::mod::NativeMod::current()->getLogger().info("ContainerPeek client enabled | local + server");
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
        capture.reset();
        messages.close();
        auto& bus=ll::event::EventBus::getInstance();
        pointer.reset();
        for (auto ptr : {&hotkey,&mouse,&overlayEnd,&inventoryStart,&render,&tick,&leave}) if (*ptr) {bus.removeListener(*ptr); ptr->reset();}
        if (channel) { unregisterChannel(); channel=false; }
        exitLevel();
        return true;
    }
};
} // namespace peek

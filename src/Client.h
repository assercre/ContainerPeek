#pragma once
#include "ScriptChannel.h"
#include "ReadContainer.h"
#include "Settings.h"
#include "Hud.h"
#include "InspectInput.h"
#include "LamiumMenu.h"
#include <mc/deps/input/HIDController.h>
#include <mc/client/game/ClientInstance.h>
#include <ll/api/service/TargetedBedrock.h>
#include "StatueIcons.h"
#include "InventoryHover.h"
#include "CameraGuide.h"

namespace peek {
class Client final : public net::IPacketHandler, public script::Sink {
    script::Connection messages;
    std::optional<ll::memory::HookRegistrar<camera::Capture,camera::WorldSelection,camera::BodySelection,camera::BodyCursor>> capture;
    std::atomic_bool cameraOffered=false;
    bool detached=false;
    work::Relay traffic;
    work::Display display;
    void relay(std::optional<camera::Pose> const& pose){
        if(!cameraOffered.load())return;
        if(!pose){
            if(traffic.stop())script::sendView("off");
            return;
        }
        auto now=Clock::now();
        if(!traffic.due(*pose,now))return;
        auto wire=camera::serialize(*pose);
        if(wire.empty())return;
        script::sendView(std::move(wire));
        traffic.mark(*pose,now);
        note(99,"free camera relay active");
    }
    Clock::time_point nextAck{};
    bool scriptSession=false;
    mutable bool remote=false;
    std::filesystem::path status;
    mutable std::atomic<uint64_t> logged=0,more=0;
    void note(unsigned stage, char const* text) const {
        auto bit=uint64_t{1}<<(stage%64);
        auto& flags=stage<64?logged:more;
        if ((flags.load(std::memory_order_relaxed)&bit) ||
            (flags.fetch_or(bit,std::memory_order_relaxed)&bit) || status.empty()) return;
        std::ofstream out(status, stage==0 ? std::ios::trunc : std::ios::app);
        if (out) out<<text<<'\n';
    }
    struct Aim {
        Sight sight;
        int64_t actor;
        Clock::time_point time;
        bool camera;
    };
    mutable std::mutex mutex;
    std::optional<Aim> aim;
    mutable std::shared_ptr<Preview const> latest;
    mutable Clock::time_point arrived{};
    Hud hud,inventoryHud;
    bool standalonePreview=true;
    InspectInput pointer;
    Settings options;
    menu::Integration settingsMenu;
    ll::event::ListenerPtr tick,render,inventoryStart,overlayEnd,leave,mouse,hotkey;
    TogglePress press;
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
        standalonePreview=!linked;
        camera::listen.store(linked);
        camera::forget();
        display.reset();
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
        if(!press.matches(vk))return;
        if(!e.isDown()) {press.observe(vk,false,0,false);return;}
        auto c=ll::service::getClientInstance();
        bool game=c && !e.controller().mTextboxIsFocused && !e.controller().mTextboxIsSelected
                  && c->isInGameInputEnabled() && c->getLocalPlayer() && gameplayTop(c->getScreenName());
        press.observe(vk,true,heldModifiers(),game);
    }
    void toggleFrame(MinecraftUIRenderContext& ui,float w,float h,bool playable) {
        auto now=Clock::now();
        Shortcut chosen{options.toggleKey,options.toggleModifiers};
        press.bind(chosen);
        bool request=press.take(chosen) && playable;
        if(!playable)return;
        auto notify=[&](std::string text){notice=std::move(text);noticeUntil=now+std::chrono::milliseconds(2100);};
        if(lamiumKeys.refresh(request) || chosen!=lastBinding || options.inspectKey!=lastInspect) {
            auto check=lamiumKeys.check(chosen,options.inspectKey);
            if(check.blocked && (!currentCheck.blocked || check.message!=currentCheck.message || chosen!=lastBinding))
                notify("预览开关键暂停 · "+check.message);
            else if(!check.blocked && currentCheck.blocked && chosen==lastBinding)
                notify("容器预览 · 快捷键已恢复");
            lastBinding=chosen;lastInspect=options.inspectKey;currentCheck=std::move(check);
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
        float width=std::min(w-8,std::max(106.f,20+float(notice.size())*3.65f));
        float x=(w-width)*.5f,y=std::max(2.f,h-64);
        ui.fillRectangle({x,x+width,y,y+16},mce::Color(0x14201du),.88f);
        ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},1.f,HashedString{"ui_fillColor"});
        auto align=ui::TextAlignment::Center;
        TextMeasureData style{.90f,0.f,false,false,true,align};
        CaretMeasureData caret{-1,false};
        ui.drawDebugText({x,x+width,y+3,y+15},std::string(notice),mce::Color(0xffffffu),1.f,align,style,caret);
        ui.flushText(0,std::nullopt);
    }
    bool channel=false;
    bool sawHud=false, sawPreview=false;
    Vanilla::Warmup textures;
    std::atomic_bool restartTextures=true;
    std::atomic_bool acceptPreviews=false;
    void syncPreviewState(){
        bool enabled=options.layout.enabled;
        textures.setEnabled(enabled);
        if(acceptPreviews.load()==enabled)return;
        acceptPreviews.store(enabled);
        if(!enabled){
            clear();
            inventoryTip::reset();
            inventoryHud.clear();
        }
    }
    void publish(std::optional<Preview> data, bool isRemote=false) const {
        remote=isRemote;
        if (!data) { latest.reset(); return; }
        if (!latest || *latest!=*data) latest=std::make_shared<Preview const>(std::move(*data));
        arrived=Clock::now();
    }
    void clear(bool keepCamera=false) {
        if(!keepCamera && camera::needView.load(std::memory_order_relaxed))camera::forget();
        if(camera::guideOwner.load(std::memory_order_relaxed))camera::guideOwner=nullptr;
        display.reset();
        relay({});
        pointer.reset();
        std::lock_guard lock(mutex);
        aim.reset();
        latest={};
        hud.clear();
    }
    void exitLevel() {
        acceptPreviews.store(false);
        restartTextures.store(true);
        camera::forget();
        display.reset();
        cameraOffered=false; traffic.stop(); detached=false;
        inventoryTip::reset();
        inventoryHud.clear();
        press.clear();
        pointer.reset();
        std::lock_guard lock(mutex);
        aim.reset();
        latest.reset();
        scriptSession=false;
        remote=false;
        nextAck={};
        hud.clear();
    }
    void received(std::string_view key,std::string_view value) override {
        if(key==script::offer && value=="1"){
            cameraOffered=true;
            note(98,"server supports camera relay");
            return;
        }
        if (key==script::hello && (value==script::version || value=="2" || value=="1")) {
            {
                std::lock_guard lock(mutex);
                auto now=Clock::now();
                if (now<nextAck) return;
                scriptSession=true;
                nextAck=now+std::chrono::seconds(1);
            }
            note(1,"script greeting received");
            script::acknowledge(value);
            note(2,"script channel acknowledged");
        } else if (key==script::slots) {
            std::lock_guard lock(mutex);
            if (!scriptSession || !acceptPreviews.load()) return;
            if (auto view=fromText(value)) {
                publish(std::move(view),true);
                note(3,"remote preview decoded via script channel");
            } else note(4,"invalid preview ignored");
        }
    }
    void handle(NetworkIdentifier const&, NetEventCallback&, net::PacketSide side, net::Packet const& packet) const override {
        if (side!=net::PacketSide::Client || !acceptPreviews.load()) return;
        std::string_view data;
        if (packet.getRuntimeId()==StoragePacket::id) {
            data=static_cast<StoragePacket const&>(packet).data;
            note(60,"storage protocol received");
        } else if (packet.getRuntimeId()==DetailsPacket::id) data=static_cast<DetailsPacket const&>(packet).data;
        else if (packet.getRuntimeId()==SnapshotPacket::id) data=static_cast<SnapshotPacket const&>(packet).data;
        else return;
        if (auto view=decode(data)) {
            std::lock_guard lock(mutex);
            if(!acceptPreviews.load())return;
            publish(std::move(view),true);
            note(5,"remote preview decoded via LeviLamina");
        }
    }
    void localTick(Level& level) {
        if(!acceptPreviews.load())return;
        // This event only runs for the integrated server. The HUD passes a
        // value copy of the actual crosshair target. No server object escapes.
        std::optional<Aim> a;
        {
            std::lock_guard lock(mutex);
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
            checked=camera::pick(*player,{checked.dim,checked.eye,checked.direction},cameraReach);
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
        auto result=inspect(*player,*target);
        std::lock_guard lock(mutex);
        if (!aim || aim->actor!=a->actor || aim->camera!=a->camera) return;
        if (result && matches(*result,aim->sight)) publish(std::move(result));
        else if (!result && aim->sight.direct==*target) publish({});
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
            clear();
            settingsMenu.pause(ev,name);
            return;
        }
        if (name!="hud_screen" && name!="hud" && name!="hud.hud_screen") {
            if (name=="inventory_screen" || name=="chat_screen" || name=="start_screen" ||
                name=="settings_screen" || name=="options_screen") {
                clear();
                settingsMenu.leavePause();
            }
            return;
        }
        if(!settingsMenu.refreshSaved(options)) options.refresh();
        auto& ui=ev.uiRenderContext();
        auto& client=ui.mClient;
        if(restartTextures.load() && restartTextures.exchange(false)) textures={};
        if(!gameplayTop(client.getScreenName())) {
            clear();
            return;
        }
        auto p=client.getLocalPlayer();
        bool playing=p && p->isInWorld() && p->isAlive() && client.isInGameInputEnabled();
        if(playing) settingsMenu.leavePause(&client);
        toggleFrame(ui,screen.mSize->x,screen.mSize->y,playing);
        // Process K before scheduling any resources, even on the retry frame.
        syncPreviewState();
        if (!options.layout.enabled) return;
        if (!playing || !client.getGuiData()->isHudElementVisible(HudElement::Crosshair)) {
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
        auto const& hit=p->getLevel().getHitResult();
        auto viewCam=camera::current(client,*p);
        if(viewCam.detached!=detached){
            detached=viewCam.detached;
            clear();
            note(detached?96:97,detached?"Lamium free camera detected":"body targeting restored");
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
        relay(viewCam.pose);
        auto sight=viewCam.selected ? *viewCam.selected :
            viewCam.pose ? camera::pick(*p,*viewCam.pose,cameraReach) : playerSight(*p,hit,bodyReach);
        if(viewCam.pose && sight.direct)note(100,"camera hit selected");
        auto now=Clock::now();
        auto id=p->getOrCreateUniqueID().rawID;
        std::shared_ptr<Preview const> received;
        auto& region=p->getDimensionBlockSource();
        auto direct=sight.direct;
        if(direct && (entityTarget(*direct) || sight.limit<=0)) direct.reset();
        display.sample(direct,direct?p->getLevel().getCurrentTick().tickID:0,now,
            [&](Target t){return displayedItems(region,t);});
        bool displayed=display.base.has_value();
        bool needsContents=display.bundle;
        bool fromServer=false;
        {
            std::lock_guard lock(mutex);
            // An empty camera ray already checked double-chest seams. The
            // integrated world has nothing to recheck until the next hit.
            if((displayed && !needsContents) || (sight.seamsChecked && !sight.direct)) aim.reset();
            else {
                aim=Aim{sight,id,now,detached};
                if (latest && now-arrived<std::chrono::milliseconds(1250) && matches(*latest,sight)) received=latest;
                fromServer=remote;
            }
        }
        auto view=display.view(received);
        if (!view) { pointer.reset(); hud.clear(); return; }
        auto const& size=client.getGuiData()->mScreenSizeData->clientUIScreenSize.get();
        float w=size.x>32 ? size.x : screen.mSize->x;
        float h=size.y>32 ? size.y : screen.mSize->y;
        if (w<32 || h<32) { pointer.reset(); return; }
        auto grid=panelFor(*view,w,h,options.layout);
        auto cursor=pointer.frame(view->pendingLoot?0:options.inspectKey,grid,w,h,client.getGuiData()->mInvGuiScale);
        if (cursor) note(8,"inspection key held");
        if (view->mate && !sight.direct) note(9,"paired chest seam drawn");
        if (view->furnace) note(10,"furnace layout drawn");
        auto t=view->target;
        auto actor=entityTarget(t)?(detached?p->getLevel().getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false):hit.getEntity()):nullptr;
        if(entityTarget(t) && (!actor || actor->getRuntimeID().rawID!=runtimeId(t))) {pointer.reset();hud.clear();return;}
        auto block=actor?nullptr:&region.getBlock(BlockPos{t.x,t.y,t.z});
        auto features=hud.draw(ui,*view,options.layout,w,h,grid,cursor,p->getLevel(),block,actor,standalonePreview,displayed?nullptr:&received);
        if(detached)note(102,"free camera preview drawn");
        if(!(features&256)) note(94,"preview panel fallback drawn");
        if(!view->pendingLoot && !(features&32)) note(95,"preview cell fallback drawn");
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
        else if (fromServer) note(6,"remote preview drawn");
        else note(7,"local preview drawn");
        if (!sawPreview) {
            ll::mod::NativeMod::current()->getLogger().info("First preview drawn");
            sawPreview=true;
        }
    }
public:
    bool load() {
        options.file=ll::mod::NativeMod::current()->getConfigDir()/"config.json";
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
        logged=0;more=0;
        note(0,"ContainerPeek 1.1.1 client");
        hotkey=bus.emplaceListener<KeyInputEvent>([this](auto& e){keyEvent(e);},EventPriority::Low);
        messages.open(*this);
        capture.emplace();
        mouse=bus.emplaceListener<MouseInputEvent>([this](auto& e){
            if(pointer.feed(e,[]{
                auto c=ll::service::getClientInstance();
                return c && c->isInGameInputEnabled() && gameplayTop(c->getScreenName());
            })) note(15,"inspection cursor moved");
        });
        tick=bus.emplaceListener<ServerLevelTickEvent>([this](auto& e){localTick(e.level());});
        render=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){paint(e);});
        inventoryStart=bus.emplaceListener<BeforeUIRenderEvent>([this](auto& e){
            if(settingsMenu.refreshSaved(options))syncPreviewState();
            try {inventoryTip::begin(e,options);}
            catch(...) {inventoryTip::reset();note(78,"standalone hover read failed");}
        });
        // Lamium uses Lowest. Register just after it for boxes with only single items.
        overlayEnd=bus.emplaceListener<AfterUIRenderEvent>([this](auto& e){
            statues::finish(e);
            if(!standalonePreview) return;
            try {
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

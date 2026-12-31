#pragma once
#include "ScriptChannel.h"
#include "ServerPerf.h"
#include <ll/api/event/player/PlayerDisconnectEvent.h>
#include "CameraPick.h"
#include "Settings.h"
#include "ExtraWire.h"
#include "PulseSample.h"
#include "AreaRead.h"
#include "HsaRead.h"
#include <ll/api/event/player/PlayerJoinEvent.h>

namespace peek {
class Server : public script::Sink {
    script::Connection messages;
    static constexpr auto registerId=net::makePacketRuntimeId("levilamina:register");
    Settings options;
    std::unordered_map<int64_t,Recent> sent;
    wire52::ShareHints shareHints;
    ll::event::ListenerPtr tick,join,leave;
    struct Pending {
        unsigned after,attempts;
        bool confirmed=false,enhanced=false,extended=false,info=false,realtime=false,transport=false,villageCap=false;
        bool offered=false,streamOffered=false;
        PreviewStream stream;
        camera::Lease view;
        area::Lease survey;
        hsa::Lease spawnAreas;
        wire52::Sender output;
        wire52::Poll cadence;
        extra::PulseSample pulses;
        wire52::Backoff failures,extraFailures;
        bool fast=false;
        wire52::ChestRefresh chestRefresh;
    };
    std::unordered_map<int64_t,Pending> waiting;
    bool channel=false;
    unsigned counter=0;
    bool faultReported=false;
    void fault() noexcept {
        if(faultReported)return;
        faultReported=true;
        try{
            ll::mod::NativeMod::current()->getLogger().warn("ContainerPeek isolated a failed preview sample");
        }catch(...){}
    }
    struct NestScope {
        int saved=NestedBudget::levels;
        explicit NestScope(bool deep){NestedBudget::levels=deep?3:1;}
        ~NestScope(){NestedBudget::levels=saved;}
    };
    static wire52::PublicKind shareable(BlockSource& region,Target t){
        using K=wire52::PublicKind;
        using T=BlockActorType;
        if(entityTarget(t))return K::None;
        BlockPos pos{t.x,t.y,t.z};
        if(!region.getChunkAt(pos))return K::None;
        auto kind=wire52::publicKind(region.getBlock(pos).getTypeName());
        if(kind==K::None)return kind;
        auto block=liveActor(region,pos);
        if(!block || pendingLoot(*block))return K::None;
        auto type=block->getType();
        switch(kind){
        case K::Chest:
            if(type==T::Chest){
                auto const& chest=static_cast<ChestBlockActor const&>(*block);
                if(!chest.mLargeChestPaired)return kind;
                auto mate=livePartner(region,chest);
                if(mate && !pendingLoot(*mate))return kind;
            }
            break;
        case K::Barrel:if(type==T::BarrelBlock)return kind;break;
        case K::Box:if(type==T::ShulkerBox)return kind;break;
        case K::Hopper:if(type==T::Hopper)return kind;break;
        case K::Dropper:if(type==T::Dropper)return kind;break;
        case K::Dispenser:if(type==T::Dispenser)return kind;break;
        case K::Crafter:if(type==T::Crafter)return kind;break;
        case K::Furnace:
            if(type==T::Furnace || type==T::Smoker || type==T::BlastFurnace)return kind;
            break;
        default:break;
        }
        return K::None;
    }
    std::filesystem::path diagnostics;
    serverperf::StageLog stageLog;
    serverperf::Breakdown boxTimes;
    unsigned stages=0;
    void note(unsigned stage, char const* message) {
        auto bit=1u<<stage;
        if (stages & bit) return;
        stages|=bit;
        stageLog.push(counter,message);
    }
    // Accept poses only after negotiating with this exact connection. Server
    // ticks independently check permissions, dimensions, reach and the first hit.
    void subscription(Player& player,std::string_view request) override {
        auto id=player.getOrCreateUniqueID().rawID;
        auto it=waiting.find(id);
        if(it==waiting.end() || !it->second.streamOffered)return;
        if(request.starts_with("A")){it->second.survey.update(request,Clock::now());return;}
        if(request.starts_with("H ")){it->second.spawnAreas.update(request,Clock::now());return;}
        auto& state=it->second;
        if(!state.stream.apply(request))return;
        if(state.stream.paused){state.view={};state.spawnAreas.expiry={};}
        state.output={};state.cadence={};state.pulses={};
        auto prior=sent.find(id);
        auto now=Clock::now();
        // Wake only this subscription for one update. The normal player,
        // permission, ray, pair and stream checks still run on the world tick.
        state.fast=prior!=sent.end() && !diag30::safe.load() && !state.view.active(now) &&
                   state.chestRefresh.schedule(state.stream,&prior->second,now,options.interval,options.layout.tools.flags);
        if(state.fast)note(31,"fresh aim scheduled after double chest");
        if(prior!=sent.end())sent.erase(prior);
    }
    void cameraView(Player& player,std::string_view wire) override {
        auto it=waiting.find(player.getOrCreateUniqueID().rawID);
        if(it==waiting.end() || !it->second.offered || it->second.stream.paused)return;
        if(it->second.view.update(wire,Clock::now(),it->second.realtime) && wire!="off")note(27,"camera pose received");
    }
    void connected(Player& player,bool enhanced,bool extended,bool info,bool realtime,bool transport,bool villageCap) override {
        auto it=waiting.find(player.getOrCreateUniqueID().rawID);
        if (it==waiting.end() || !it->second.attempts || it->second.confirmed) return;
        it->second.confirmed=true;
        it->second.enhanced=enhanced;
        it->second.extended=extended;
        it->second.info=info;
        it->second.realtime=realtime;
        it->second.transport=transport;
        it->second.villageCap=villageCap;
        note(18,"client confirmed script channel");
    }
    bool scriptReady(Player& player,int64_t id) {
        auto& state=waiting.try_emplace(id,Pending{counter+12,0}).first->second;
        if (state.confirmed) return true;
        if (counter>=state.after && state.attempts<7) {
            ++state.attempts;
            state.after=counter+60;
            script::send(player,script::hello,std::to_string(8-state.attempts));
            note(16,"script greeting sent");
        }
        return false;
    }
    void update(Level& level) {
        options.refresh();
        if (!options.layout.enabled) { note(1,"preview disabled in config"); sent.clear(); return; }
        bool regular=(++counter % unsigned(options.interval))==0;
        // The standard cadence remains the ceiling for custom server intervals.
        // At two ticks, fast devices and one-shot chest switches may run earlier.
        if(!regular && (options.interval!=2 || std::none_of(waiting.begin(),waiting.end(),
            [](auto& entry){return entry.second.fast;})))return;
        note(2,"server tick active");
        auto now=Clock::now();
        std::erase_if(sent,[&](auto const& row){return now-row.second.arrived>std::chrono::seconds(2);});
        wire52::TickCache cache{shareHints,now};
        area::TickStock stock;
        hsa::TickSamples spawnSamples;
        level.forEachPlayer([&](Player& player) {
            int64_t id{};
            std::optional<Target> target;
            try {
            if (player.isSimulated()) return true;
            id=player.getOrCreateUniqueID().rawID;
            auto current=waiting.find(id);
            if(!regular && (current==waiting.end() || !current->second.fast))return true;
            if(current!=waiting.end())current->second.fast=false;
            note(3,"player present");
            if (!player.isAlive() || !player.isPlayerInitialized()) return true;
            note(4,"player initialized");
            bool realtime=net::Packet::canSendTo(LivePacket::id,player);
            bool info=realtime || net::Packet::canSendTo(InfoPacket::id,player);
            bool extended=info || net::Packet::canSendTo(StoragePacket::id,player);
            bool enhanced=extended || net::Packet::canSendTo(DetailsPacket::id,player);
            bool ready=enhanced || net::Packet::canSendTo(SnapshotPacket::id,player);
            if (enhanced) note(21,"client recognizes containerpeek:details");
            if (ready) note(5,"client recognizes containerpeek:preview");
            else if (net::Packet::canSendTo(registerId,player))
                note(6,"client has LeviLamina but preview channel missing");
            else note(7,"waiting for LeviLamina client registration");
            bool op=player.isOperator() || player.getPlayerPermissionLevel()==PlayerPermissionLevel::Operator;
            if (options.operatorsOnly && !op) {
                note(8,"preview denied: not an operator");
                return true;
            }
            if(op)note(9,"operator role confirmed by player permission");
            note(10,"permission accepted");
            if (!ready && !scriptReady(player,id)) return true;
            if (!ready) {
                enhanced=waiting.at(id).enhanced;
                extended=waiting.at(id).extended;
                info=waiting.at(id).info;
                realtime=waiting.at(id).realtime;
            }
            if(extended) note(25,"client supports storage previews");
            auto& state=waiting.try_emplace(id,Pending{counter+12,0}).first->second;
            if(extended && !state.offered){
                state.realtime=realtime;
                state.offered=true;
                script::send(player,script::offer,realtime?"2":"1");
                note(26,"camera relay offered");
            }
            bool villageCap=realtime && (ready?net::Packet::canSendTo(VillagePacket::id,player):state.villageCap);
            if(villageCap && !state.streamOffered){
                state.streamOffered=true;
                script::send(player,script::interest,"?");
                script::send(player,script::interest,"?h");
                script::send(player,script::interest,"?x");
                script::send(player,script::interest,"?w");
                script::send(player,script::interest,"?p");
                script::send(player,script::interest,"?a");
                script::send(player,script::interest,"?a2");
                script::send(player,script::interest,"?s");
                script::send(player,script::interest,"?s2");
            }
            if(state.stream.paused || (state.stream.active() && !villageCap))return true;
            if(villageCap && !diag30::safe.load()){
                try{spawnSamples.send(player,state.spawnAreas,now,waiting.size()>1);}catch(...){fault();}
            }
            auto& region=player.getDimensionBlockSource();
            bool detached=extended && state.view.active(now);
            if(detached) {
                auto const& pose=*state.view.pose;
                if(!camera::inWorld(pose,int(player.getDimensionId()))) {
                    sent.erase(id);
                    note(28,"camera world mismatch");
                    return true;
                }
                auto selected=camera::pick(player,pose,std::min(options.cameraRange,float(state.view.reach)));
                target=selected.direct;
            } else {
                auto hit=player.traceRay(options.range,true,true);
                target=aimAt(region,playerSight(player,hit,options.range));
            }
            uint64_t features=!diag30::safe.load() && state.stream.extras?(options.layout.tools.flags&state.stream.features):0;
            bool shared=extra::enabled(features,49) && waiting.size()>1;
            if(villageCap && !diag30::safe.load())state.survey.tick(player,target,now,shared?&stock:nullptr);
            if (!target) { sent.erase(id); return true; }
            if(entityTarget(*target) && !extended) {sent.erase(id);return true;}
            note(11,"visible target found");
            using Phases=serverperf::Breakdown;
            bool timing=extra::enabled(features,51);
            perf209::Timer mobTimer{perf209::Village,timing && entityTarget(*target)};
            Phases::Sample boxTimer{timing && !entityTarget(*target)?&boxTimes:nullptr,counter};
            if(extra::enabled(features,52) && state.failures.skip(*target,now))return true;
            bool adaptive=extra::enabled(features,45);
            bool fullDue=state.stream.extras && state.output.due(now);
            auto kind=(adaptive || shared)?shareable(region,*target):wire52::PublicKind::None;
            if(adaptive && !fullDue){
                auto prev=sent.find(id);
                bool recent=prev!=sent.end() && prev->second.visible(*target,now) &&
                            !prev->second.value->pendingLoot && now-prev->second.arrived<std::chrono::milliseconds(550);
                if(state.cadence.defer(*target,kind,now,recent))return true;
            }
            bool deep=extra::enabled(features,4);
            unsigned profile=unsigned(info)|(unsigned(realtime)<<1)|(unsigned(villageCap)<<2)|(unsigned(deep)<<3);
            boxTimer.step(Phases::Read);
            auto p=cache.get(*target,shared?kind:wire52::PublicKind::None,profile,[&]{
                NestScope nesting(deep);
                return inspect(player,*target,info,realtime,villageCap);
            });
            if(p && p->resident && p->resident->transforming() && !state.stream.vitals)p.reset();
            if(realtime && entityTarget(*target) && (state.stream.vitals || !p || !p->resident)){
                auto uid=runtimeId(*target);
                auto animal=level.getRuntimeEntity(ActorRuntimeID{uid},false);
                if(animal && animal->getRuntimeID().rawID==uid && int(animal->getDimensionId())==target->dim){
                    if(!p || !p->resident)if(auto age=animalData(*animal,true)){
                        if(!p){p=Preview{*target,false,{}};p->info=age;}
                        else if(!p->pendingLoot)p->localAge=age;
                        if(!age->level && !p->pendingLoot)addBreedInfo(*animal,p->machine);
                    }
                    if(state.stream.vitals)attachHealth(p,*animal,*target);
                }
            }
            boxTimer.step(Phases::Extra);
            if(features && (!p || !p->pendingLoot) &&
               !(extra::enabled(features,52) && state.extraFailures.skip(*target,now))){
                try{extra::enrich(player,*target,p,features,true,state.stream.wide);}
                catch(...){
                    ++diag30::faults;
                    // A bad optional reader should not interrupt an otherwise
                    // valid inventory, including subsequent reads while waiting.
                    state.extraFailures.failed(*target,now);
                    fault();
                    if(p)p->extra={};
                }
            }
            boxTimer.step(Phases::Compare);
            if (!p) { sent.erase(id); return true; }
            // Only observe the selected, already authorized signal. Preserve
            // custom server cadence and old peer formats. A cumulative stamp
            // survives two packets landing between consecutive HUD renders.
            if(state.stream.pulses && options.interval<=2 && extra::PulseSample::eligible(*p,features)){
                state.pulses.sample(*p,features,counter,now);
                state.fast=true;
            }
            if(adaptive){
                auto m=p->machine.readout.kind;
                state.fast=entityTarget(*target) || m==Meter::Transfer || m==Meter::Dust ||
                           m==Meter::Repeat || m==Meter::Compare || m==Meter::Rail ||
                           m==Meter::Craft || p->extra.signal>=0;
            }
            if(detached) note(op?30:29,op?"operator camera preview ready":"member camera preview ready");
            note(12,"container read");
            if(entityTarget(*target)) note(22,"entity preview ready");
            bool transport=p->machine.readout.kind==Meter::Cart || p->machine.readout.kind==Meter::Rail;
            if(transport && (!realtime || !(ready?net::Packet::canSendTo(TransportPacket::id,player):state.transport))){
                if(p->slots.empty()){sent.erase(id);return true;}
                p->machine={};
                transport=false;
            }
            auto& previous=sent[id];
            if (fullDue || previous.needsUpdate(*p,now) ||
                (!detached && state.stream.active() && state.stream.extras && kind==wire52::PublicKind::Chest &&
                 wire52::ChestRefresh::confirm(state.output,previous,now,features,options.interval))) {
                boxTimer.step(Phases::Encode);
                // Diagnostics should not scan a stable inventory on every tick.
                constexpr unsigned bundleNotes=(1u<<23)|(1u<<24);
                if((stages&bundleNotes)!=bundleNotes)
                    for(auto const& s:p->slots) if(isBundle(s.id)) {
                        if(!s.contents.empty()) note(23,"bundle contents resolved");
                        else note(24,"bundle without visible contents");
                    }
                auto bytes=state.stream.extras?
                    state.output.write(*p,previous.value?&*previous.value:nullptr,now,features,state.stream.wide,state.stream.pulses):
                    encode(*p,enhanced,extended,realtime,villageCap,state.stream.active(),state.stream.vitals);
                // A modded machine may use a non-standard number of slots.
                // Preserve a valid inventory even when its extra fields do not fit.
                if(bytes.empty() && !state.stream.extras && realtime && !p->slots.empty())bytes=encode(*p,enhanced,extended);
                if (bytes.empty()) return true;
                boxTimer.step(Phases::Send);
                if (ready) {
                    if(state.stream.active() || (villageCap && (uint8_t(bytes[17])&128u))){
                        if(state.stream.active())bytes.insert(0,state.stream.token());
                        VillagePacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else if(transport){
                        TransportPacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else if(realtime && (uint8_t(bytes[16])&0xc0)){
                        LivePacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else if (p->info && info) {
                        InfoPacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else if (extended) {
                        StoragePacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else if (enhanced) {
                        DetailsPacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    } else {
                        SnapshotPacket packet;
                        packet.data=std::move(bytes);
                        packet.sendTo(player);
                    }
                    note(13,"preview submitted to LeviLamina");
                } else {
                    auto body=toText(bytes);
                    if(state.stream.active())body.insert(0,state.stream.token());
                    script::send(player,script::slots,body);
                    note(20,"preview submitted via script channel");
                }
                boxTimer.step(Phases::Commit);
                sent[id]={std::move(p),now};
            }
            }catch(...){
                // Contain C++ exceptions to this player and target. Never let
                // a broken add-on container cancel other players' updates.
                fault();
                sent.erase(id);
                if(auto it=waiting.find(id);it!=waiting.end()){
                    it->second.fast=false;
                    if(target)it->second.failures.failed(*target,now);
                }
            }
            return true;
        });
    }
public:
    bool load() {
        options.file=ll::mod::NativeMod::current()->getConfigDir()/"config.json";
        return true;
    }
    bool enable() {
        auto dir=ll::mod::NativeMod::current()->getDataDir();
        std::error_code ec;
        std::filesystem::create_directories(dir,ec);
        diagnostics=ec ? std::filesystem::path{} : dir/"status.log";
        diag30::begin(ec ? std::filesystem::path{} : dir);
        stages=0;boxTimes={};stageLog.start(diagnostics);
        counter=0;faultReported=false;
        note(0,"ContainerPeek 3.0.1 server");
        if(diag30::safe.load())note(30,"safe mode active");
        channel=registerChannel(nullptr);
        if (!channel) { note(14,"registration failed"); stageLog.stop();diag30::end();return false; }
        options.refresh();
        note(15, options.operatorsOnly ? "channel registered, operators only" : "channel registered, all compatible players");
        messages.open(*this);
        leave=ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerDisconnectEvent>(
            [this](auto& e){
                auto id=e.self().getOrCreateUniqueID().rawID;
                waiting.erase(id);
                sent.erase(id);
                if(waiting.size()<2)shareHints={};
            });
        join=ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerJoinEvent>(
            [this](auto& e){
                auto& player=e.self();
                if (!player.isSimulated()) {
                    auto id=player.getOrCreateUniqueID().rawID;
                    sent.erase(id);
                    waiting[id]={counter+12,0};
                    note(19,"join observed");
                }
            });
        tick=ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerLevelTickEvent>(
            [this](auto& e){try{update(e.level());}catch(...){fault();}});
        if (!tick || !join || !leave) { disable(); return false; }
        ll::mod::NativeMod::current()->getLogger().info(std::string("ContainerPeek server enabled | ")+
            (options.operatorsOnly?"operators only":"all compatible players"));
        return true;
    }
    bool disable() {
        messages.close();
        if (leave) { ll::event::EventBus::getInstance().removeListener(leave); leave.reset(); }
        if (tick) { ll::event::EventBus::getInstance().removeListener(tick); tick.reset(); }
        if (join) { ll::event::EventBus::getInstance().removeListener(join); join.reset(); }
        if (channel) { unregisterChannel(); channel=false; }
        sent.clear();
        waiting.clear();
        shareHints={};
        extra::clearSignalCaches();extra::clearNatureCaches();
        stageLog.stop();
        diag30::end();
        if(!diagnostics.empty() && boxTimes.total)try{
            std::ofstream report(diagnostics.parent_path()/"ContainerPeek-diagnostics.txt",std::ios::app);
            boxTimes.write(report);
        }catch(...){}
        return true;
    }
};
} // namespace peek

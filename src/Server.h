#pragma once
#include "ScriptChannel.h"
#include <ll/api/event/player/PlayerDisconnectEvent.h>
#include "CameraPick.h"
#include "Settings.h"
#include <ll/api/event/player/PlayerJoinEvent.h>

namespace peek {
class Server : public script::Sink {
    script::Connection messages;
    static constexpr auto registerId=net::makePacketRuntimeId("levilamina:register");
    Settings options;
    std::unordered_map<int64_t,Recent> sent;
    ll::event::ListenerPtr tick,join,leave;
    struct Pending {
        unsigned after,attempts;
        bool confirmed=false,enhanced=false,extended=false;
        bool offered=false;
        camera::Lease view;
    };
    std::unordered_map<int64_t,Pending> waiting;
    bool channel=false;
    unsigned counter=0;
    std::filesystem::path diagnostics;
    // One short entry per stage per server run. No player identifiers, items
    // or coordinates. Flush independently of the loader's buffered log.
    unsigned stages=0;
    void note(unsigned stage, char const* message) {
        auto bit=1u<<stage;
        if (stages & bit) return;
        stages|=bit;
        if (diagnostics.empty()) return;
        std::ofstream file(diagnostics, stage==0 ? std::ios::trunc : std::ios::app);
        if (file) file << counter << " " << message << '\n';
    }
    // Accept poses only after negotiating with this exact connection. Server
    // ticks independently check permissions, dimensions, reach and the first hit.
    void cameraView(Player& player,std::string_view wire) override {
        auto it=waiting.find(player.getOrCreateUniqueID().rawID);
        if(it==waiting.end() || !it->second.offered)return;
        if(it->second.view.update(wire,Clock::now()) && wire!="off")note(27,"camera pose received");
    }
    void connected(Player& player,bool enhanced,bool extended) override {
        auto it=waiting.find(player.getOrCreateUniqueID().rawID);
        if (it==waiting.end() || !it->second.attempts || it->second.confirmed) return;
        it->second.confirmed=true;
        it->second.enhanced=enhanced;
        it->second.extended=extended;
        note(18,"client confirmed script channel");
    }
    bool scriptReady(Player& player,int64_t id) {
        auto& state=waiting.try_emplace(id,Pending{counter+12,0}).first->second;
        if (state.confirmed) return true;
        if (counter>=state.after && state.attempts<3) {
            ++state.attempts;
            state.after=counter+60;
            script::send(player,script::hello,state.attempts==1?script::version:state.attempts==2?"2":"1");
            note(16,"script greeting sent");
        }
        return false;
    }
    void update(Level& level) {
        options.refresh();
        if (!options.layout.enabled) { note(1,"preview disabled in config"); sent.clear(); return; }
        if (++counter % unsigned(options.interval)) return;
        note(2,"server tick active");
        auto now=Clock::now();
        std::erase_if(sent,[&](auto const& row){return now-row.second.arrived>std::chrono::seconds(2);});
        level.forEachPlayer([&](Player& player) {
            if (player.isSimulated()) return true;
            note(3,"player present");
            if (!player.isAlive() || !player.isPlayerInitialized()) return true;
            note(4,"player initialized");
            bool extended=net::Packet::canSendTo(StoragePacket::id,player);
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
            auto id=player.getOrCreateUniqueID().rawID;
            if (!ready && !scriptReady(player,id)) return true;
            if (!ready) {
                enhanced=waiting.at(id).enhanced;
                extended=waiting.at(id).extended;
            }
            if(extended) note(25,"client supports storage previews");
            auto& state=waiting.try_emplace(id,Pending{counter+12,0}).first->second;
            if(extended && !state.offered){
                state.offered=true;
                script::send(player,script::offer,"1");
                note(26,"camera relay offered");
            }
            auto& region=player.getDimensionBlockSource();
            std::optional<Target> target;
            bool detached=extended && state.view.active(now);
            if(detached) {
                auto const& pose=*state.view.pose;
                if(!camera::inWorld(pose,int(player.getDimensionId()))) {
                    sent.erase(id);
                    note(28,"camera world mismatch");
                    return true;
                }
                auto selected=camera::pick(player,pose,options.cameraRange);
                target=selected.direct;
            } else {
                auto hit=player.traceRay(options.range,true,true);
                target=aimAt(region,playerSight(player,hit,options.range));
            }
            if (!target) { sent.erase(id); return true; }
            if(entityTarget(*target) && !extended) {sent.erase(id);return true;}
            note(11,"visible target found");
            auto p=inspect(player,*target);
            if (!p) { sent.erase(id); return true; }
            if(detached) note(op?30:29,op?"operator camera preview ready":"member camera preview ready");
            note(12,"container read");
            if(entityTarget(*target)) note(22,"entity preview ready");
            auto& previous=sent[id];
            if (previous.needsUpdate(*p,now)) {
                // Diagnostics should not scan a stable inventory on every tick.
                constexpr unsigned bundleNotes=(1u<<23)|(1u<<24);
                if((stages&bundleNotes)!=bundleNotes)
                    for(auto const& s:p->slots) if(isBundle(s.id)) {
                        if(!s.contents.empty()) note(23,"bundle contents resolved");
                        else note(24,"bundle without visible contents");
                    }
                auto bytes=encode(*p,enhanced,extended);
                if (bytes.empty()) return true;
                if (ready) {
                    if (extended) {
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
                    script::send(player,script::slots,toText(bytes));
                    note(20,"preview submitted via script channel");
                }
                sent[id]={std::move(p),now};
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
        stages=0;
        counter=0;
        note(0,"ContainerPeek 1.1.1 server");
        channel=registerChannel(nullptr);
        if (!channel) { note(14,"registration failed"); return false; }
        options.refresh();
        note(15, options.operatorsOnly ? "channel registered, operators only" : "channel registered, all compatible players");
        messages.open(*this);
        leave=ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerDisconnectEvent>(
            [this](auto& e){
                auto id=e.self().getOrCreateUniqueID().rawID;
                waiting.erase(id);
                sent.erase(id);
            });
        join=ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerJoinEvent>(
            [this](auto& e){
                auto& player=e.self();
                if (!player.isSimulated()) {
                    waiting[player.getOrCreateUniqueID().rawID]={counter+12,0};
                    note(19,"join observed");
                }
            });
        tick=ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerLevelTickEvent>(
            [this](auto& e){update(e.level());});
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
        return true;
    }
};
} // namespace peek

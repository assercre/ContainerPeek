#pragma once
#include "Sdk.h"
#include <ll/api/service/TargetedBedrock.h>
#include <mc/network/MinecraftPackets.h>
#include <mc/network/MinecraftPacketIds.h>
#include <mc/network/PacketSender.h>
#include "Preview.h"
#include "PreviewStream.h"
// LL for Bedrock 1.21.132 uses the negotiated ScriptMessagePacket transport only.
#include <atomic>
#include <ll/api/memory/Hook.h>
#include <mc/network/packet/ScriptMessagePacket.h>
#ifdef LL_PLAT_C
#include <mc/client/network/ClientNetworkHandler.h>
#else
#include <mc/network/ServerNetworkHandler.h>
#include <mc/server/ServerPlayer.h>
#endif

namespace peek::script {
inline constexpr char hello[]="containerpeek:hello";
inline constexpr char ready[]="containerpeek:ready";
inline constexpr char slots[]="containerpeek:slots";
inline constexpr char version[]="7";
inline constexpr char offer[]="containerpeek:camera_offer";
inline constexpr char interest[]="containerpeek:interest";
inline constexpr char view[]="containerpeek:camera_view";

struct Sink {
#ifdef LL_PLAT_C
    virtual void received(std::string_view id,std::string_view data)=0;
#else
    virtual void connected(Player& player,bool enhanced,bool extended,bool info,bool realtime,bool transport,bool villageCap)=0;
    virtual void cameraView(Player&,std::string_view)=0;
    virtual void subscription(Player&,std::string_view)=0;
#endif
};
inline std::atomic<Sink*> sink=nullptr;

#ifdef LL_PLAT_C
LL_TYPE_INSTANCE_HOOK(
    MessageHook, HookPriority::Normal, ClientNetworkHandler, &ClientNetworkHandler::$handle, void,
    NetworkIdentifier const& source, ScriptMessagePacket const& packet
) {
    auto target=sink.load();
    auto const& id=packet.mMessageId.get();
    if (target && (id==hello || id==slots || id==offer || id==interest)) {
        target->received(id,packet.mMessageValue.get());
        return;
    }
    origin(source,packet);
}
inline void send(std::string const& name,std::string data){
    auto owner=ll::service::getClientInstance();
    if(!owner)return;
    auto packet=MinecraftPackets::createPacket(MinecraftPacketIds::ScriptMessagePacket);
    if(!packet)return;
    auto& out=static_cast<ScriptMessagePacket&>(*packet);
    out.mMessageId.get()=name;
    out.mMessageValue.get()=std::move(data);
    owner->getPacketSender().sendToServer(out);
}
inline void sendInterest(std::string data){send(interest,std::move(data));}
inline void sendView(std::string data){send(view,std::move(data));}
inline void acknowledge(std::string_view protocol){send(ready,std::string(protocol));}
#else
LL_TYPE_INSTANCE_HOOK(
    MessageHook, HookPriority::Normal, ServerNetworkHandler, &ServerNetworkHandler::$handle, void,
    NetworkIdentifier const& source, ScriptMessagePacket const& packet
) {
    auto target=sink.load();
    if(target && packet.mMessageId.get()==interest) {
        auto const& data=packet.mMessageValue.get();
        if(data.size()!=PreviewStream::size && data.size()!=PreviewStream::featureSize)return;
        auto player=thisFor<NetEventCallback>()->_getServerPlayer(source,packet.mSenderSubId);
        if(player && !player->isSimulated() && player->isPlayerInitialized())target->subscription(*player,data);
        return;
    }
    if(target && packet.mMessageId.get()==view) {
        auto const& data=packet.mMessageValue.get();
        if(data.size()!=56 && data.size()!=58 && data!="off")return;
        auto player=thisFor<NetEventCallback>()->_getServerPlayer(source,packet.mSenderSubId);
        if(player && !player->isSimulated() && player->isPlayerInitialized())target->cameraView(*player,data);
        return;
    }
    if (target && packet.mMessageId.get()==ready) {
        bool villageCap=packet.mMessageValue.get()==version;
        bool transport=villageCap || packet.mMessageValue.get()=="6";
        bool realtime=transport || packet.mMessageValue.get()=="5";
        bool info=realtime || packet.mMessageValue.get()=="4";
        bool extended=info || packet.mMessageValue.get()=="3";
        bool enhanced=extended || packet.mMessageValue.get()=="2";
        if (!enhanced && packet.mMessageValue.get()!="1") return;
        auto player=thisFor<NetEventCallback>()->_getServerPlayer(source,packet.mSenderSubId);
        if (player && !player->isSimulated() && player->isPlayerInitialized()) target->connected(*player,enhanced,extended,info,realtime,transport,villageCap);
        return;
    }
    origin(source,packet);
}
inline void send(Player const& player,std::string const& key,std::string const& value) {
    auto packet=MinecraftPackets::createPacket(MinecraftPacketIds::ScriptMessagePacket);
    if(!packet)return;
    auto& out=static_cast<ScriptMessagePacket&>(*packet);
    out.mMessageId.get()=key;
    out.mMessageValue.get()=value;
    player.sendNetworkPacket(out);
}
#endif
struct Connection {
    std::optional<ll::memory::HookRegistrar<MessageHook>> hooks;
    void open(Sink& receiver) { hooks.emplace(); sink.store(&receiver); }
    void close() { sink.store(nullptr); hooks.reset(); }
};
} // namespace peek::script

#pragma once
#include "Channel.h"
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
inline void sendInterest(std::string data) {
    ScriptMessagePacket{ScriptMessagePacketPayload{interest,std::move(data)}}.sendToServer();
}
inline void sendView(std::string data) {
    ScriptMessagePacket{ScriptMessagePacketPayload{view,std::move(data)}}.sendToServer();
}
inline void acknowledge(std::string_view protocol) {
    ScriptMessagePacket{ScriptMessagePacketPayload{ready,std::string(protocol)}}.sendToServer();
}
#else
LL_TYPE_INSTANCE_HOOK(
    MessageHook, HookPriority::Normal, ServerNetworkHandler, &ServerNetworkHandler::$handle, void,
    NetworkIdentifier const& source, ScriptMessagePacket const& packet
) {
    auto target=sink.load();
    if(target && packet.mMessageId.get()==interest) {
        auto const& data=packet.mMessageValue.get();
        if(data.size()!=PreviewStream::size && data.size()!=PreviewStream::featureSize &&
           !(data.starts_with("A") && data.size()<=80) &&
           !(data.starts_with("H ") && data.size()<=20))return;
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
    ScriptMessagePacket{ScriptMessagePacketPayload{key,value}}.sendTo(player);
}
#endif
template<class... ExtraHooks>
struct ConnectionWith {
    std::optional<ll::memory::HookRegistrar<MessageHook,ExtraHooks...>> hooks;
    void open(Sink& receiver) { hooks.emplace(); sink.store(&receiver); }
    void close() { sink.store(nullptr); hooks.reset(); }
};
using Connection=ConnectionWith<>;
} // namespace peek::script

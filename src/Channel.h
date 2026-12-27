#pragma once
#include "Sdk.h"
#include "Preview.h"
#include "PreviewStream.h"

namespace peek {
namespace net=ll::network;
template<unsigned Version>
class PacketFor final : public net::Packet {
public:
    static constexpr std::string_view name=Version==7?"containerpeek:village":Version==6?"containerpeek:transport":Version==1?"containerpeek:preview":Version==2?"containerpeek:details":Version==3?"containerpeek:storage":Version==4?"containerpeek:block_info":"containerpeek:live_status";
    static constexpr auto id=net::makePacketRuntimeId(name,Version);
    std::string data;
    std::string_view getName() const override { return name; }
    net::PacketRuntimeId getRuntimeId() const override { return id; }
    void write(BinaryStream& out) const override {
        out.writeString(data,"preview","ContainerPeek");
    }
    Bedrock::Result<void> read(ReadOnlyBinaryStream& in) override {
        return in.getString(data,maxWire+(Version==7?PreviewStream::size:0));
    }
};
using SnapshotPacket=PacketFor<1>;
using DetailsPacket=PacketFor<2>;
using StoragePacket=PacketFor<3>;
using InfoPacket=PacketFor<4>;
using LivePacket=PacketFor<5>;
using TransportPacket=PacketFor<6>;
using VillagePacket=PacketFor<7>;
template<class P>
inline bool registerOne(net::IPacketHandler* receiver) {
    auto& reg=net::PacketRegistrar::getInstance();
    auto side=net::PacketSide::Client;
    auto id=P::id;
    auto name=P::name;
    if (!reg.registerPacket(name,id,[](){return std::make_unique<P>();},side,true)) return false;
    if (receiver && !reg.registerHandler(name,id,*receiver,side)) {
        reg.unregisterPacket(id);
        return false;
    }
    return true;
}
template<class P> inline void unregisterOne() {
    auto& reg=net::PacketRegistrar::getInstance();
#ifdef LL_PLAT_C
    reg.unregisterHandler(P::id,net::PacketSide::Client);
#endif
    reg.unregisterPacket(P::id);
}
inline bool registerChannel(net::IPacketHandler* receiver) {
    if (!registerOne<SnapshotPacket>(receiver)) return false;
    if (registerOne<DetailsPacket>(receiver)) {
        if (registerOne<StoragePacket>(receiver)) {
            if(registerOne<InfoPacket>(receiver)){
                if(registerOne<LivePacket>(receiver)){
                    if(registerOne<TransportPacket>(receiver)){
                        if(registerOne<VillagePacket>(receiver))return true;
                        unregisterOne<TransportPacket>();
                    }
                    unregisterOne<LivePacket>();
                }
                unregisterOne<InfoPacket>();
            }
            unregisterOne<StoragePacket>();
        }
        unregisterOne<DetailsPacket>();
    }
    unregisterOne<SnapshotPacket>();
    return false;
}
inline void unregisterChannel() {
    unregisterOne<VillagePacket>();
    unregisterOne<TransportPacket>();
    unregisterOne<LivePacket>();
    unregisterOne<InfoPacket>();
    unregisterOne<StoragePacket>();
    unregisterOne<DetailsPacket>();
    unregisterOne<SnapshotPacket>();
}
} // namespace peek

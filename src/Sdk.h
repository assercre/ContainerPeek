#pragma once
#define LL_MEMORY_OPERATORS
#include <ll/api/memory/MemoryOperators.h>
#include <mc/entity/components/ActorUniqueIDComponent.h>
#include <mc/world/effect/MobEffect.h>
#include <mc/util/HudElement.h>
#include <mc/deps/core/resource/ResourceFileSystem.h>
#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/event/EventBus.h>
#include <ll/api/event/world/LevelTickEvent.h>
#include <mc/deps/core/utility/BinaryStream.h>
#include <mc/world/actor/player/Player.h>
#include <mc/world/Container.h>
#include <mc/world/item/ItemStack.h>
#include <mc/world/level/BlockSource.h>
#include <mc/world/level/block/actor/ChestBlockActor.h>
#include <mc/world/phys/HitResult.h>
#include <mc/legacy/ActorUniqueID.h>
#include <mc/nbt/CompoundTag.h>
#include <mc/world/item/ItemInstance.h>
#include <nlohmann/json.hpp>
#include <fstream>
#ifdef LL_PLAT_C
#include <ll/api/event/render/UIRenderEvent.h>
#include <ll/api/event/client/ClientExitLevelEvent.h>
#include <mc/client/player/LocalPlayer.h>
#include <mc/client/game/IClientInstance.h>
#include <mc/client/gui/GuiData.h>
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/client/renderer/actor/ItemRenderer.h>
#include <mc/client/gui/TextMeasureData.h>
#include <mc/client/gui/CaretMeasureData.h>
#include <mc/deps/input/RectangleArea.h>
#include <mc/deps/core/math/Color.h>
#endif

#include <mc/deps/minecraft_renderer/resources/UIActorOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIThumbnailMeshOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIMeshOffscreenCaptureDescription.h>
#include <mc/deps/minecraft_renderer/resources/UIStructureVolumeOffscreenCaptureDescription.h>
using OffscreenCaptureDescription=std::variant<std::monostate,UIActorOffscreenCaptureDescription,UIThumbnailMeshOffscreenCaptureDescription,UIMeshOffscreenCaptureDescription,UIStructureVolumeOffscreenCaptureDescription>;
namespace peek {
// This generation of LL exposes explicit SDK construction/destruction thunks.
struct LegacyRenderContext final {
    alignas(BaseActorRenderContext) std::byte data[sizeof(BaseActorRenderContext)];
    BaseActorRenderContext& get() {return *std::launder(reinterpret_cast<BaseActorRenderContext*>(data));}
    LegacyRenderContext(ScreenContext& screen,IClientInstance& client,IMinecraftGame& game){
        reinterpret_cast<BaseActorRenderContext*>(data)->$ctor(screen,client,game);
    }
    LegacyRenderContext(LegacyRenderContext const&)=delete;
    LegacyRenderContext& operator=(LegacyRenderContext const&)=delete;
    ~LegacyRenderContext(){get().$dtor();}
};
}

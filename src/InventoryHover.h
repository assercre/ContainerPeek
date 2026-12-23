#pragma once
#include "Panel.h"

namespace peek::inventoryTip {
// Keep the slot address, never a live screen or item. Two adjacent slots
// can report enter(B) before leave(A).
struct Hover {
    uintptr_t view=0;
    std::string group;
    int index=-1;
    void enter(uintptr_t v,std::string const& name,int i) {
        if(name.empty() || name.size()>256 || i<0) { *this={};return; }
        view=v;group=name;index=i;
    }
    void leave(uintptr_t v,std::string const& name,int i) {
        if(v==view && i==index && name==group) *this={};
    }
    bool matches(uintptr_t v) const {return v && v==view && index>=0 && !group.empty();}
};
inline bool previewable(std::string_view id) {
    // Bundles have their own interactive vanilla panel and scroll selection.
    return id=="minecraft:shulker_box" || id.ends_with("_shulker_box");
}
}

#ifdef LL_PLAT_C
#include "ReadContainer.h"
#include "Hud.h"
#include "Settings.h"
#include <mc/client/gui/screens/controllers/CraftingScreenController.h>
#include <mc/client/gui/controls/renderers/HoverTextRenderer.h>
#include <ll/api/memory/Hook.h>

namespace peek::inventoryTip {
inline std::atomic_bool active=false;
inline bool installed=false;
inline thread_local Hover hover;
struct Frame {
    uintptr_t view{};
    std::optional<Slot> slot;
    Pointer cursor{};
    bool replaced=false;
};
inline thread_local Frame frame;

inline uintptr_t identity(ContainerScreenController const& c) {
    return reinterpret_cast<uintptr_t>(&c);
}
LL_TYPE_INSTANCE_HOOK(ContainerEnter,ll::memory::HookPriority::Normal,ContainerScreenController,
    &ContainerScreenController::$_onContainerSlotHovered,::ui::ViewRequest,std::string const& group,int index) {
    if(active.load(std::memory_order_relaxed)) hover.enter(identity(*this),group,index);
    return origin(group,index);
}
LL_TYPE_INSTANCE_HOOK(InventoryEnter,ll::memory::HookPriority::Normal,CraftingScreenController,
    &CraftingScreenController::$_onContainerSlotHovered,::ui::ViewRequest,std::string const& group,int index) {
    if(active.load(std::memory_order_relaxed)) hover.enter(identity(*this),group,index);
    return origin(group,index);
}
LL_TYPE_INSTANCE_HOOK(ContainerLeave,ll::memory::HookPriority::Normal,ContainerScreenController,
    &ContainerScreenController::$_onContainerSlotUnhovered,::ui::ViewRequest,std::string const& group,int index) {
    hover.leave(identity(*this),group,index);
    return origin(group,index);
}
LL_TYPE_INSTANCE_HOOK(ScreenLeave,ll::memory::HookPriority::Normal,ContainerScreenController,
    &ContainerScreenController::$onLeave,void) {
    if(hover.view==identity(*this)) hover={};
    if(frame.view==identity(*this)) frame={};
    origin();
}
// Only replace the native tooltip for the slot read on this very frame.
// With Lamium, a different item, or no usable data, leave the game untouched.
LL_TYPE_INSTANCE_HOOK(Tooltip,ll::memory::HookPriority::Normal,HoverTextRenderer,
    &HoverTextRenderer::$render,void,MinecraftUIRenderContext& ui,IClientInstance& client,UIControl& owner,int pass) {
    if(active.load(std::memory_order_relaxed) && frame.slot && (!mContent->empty() || !mFormattedContent->empty())) {
        frame.replaced=true;
        if(std::isfinite(mCursorPosition->x) && std::isfinite(mCursorPosition->y) &&
           (mCursorPosition->x>0 || mCursorPosition->y>0))
            frame.cursor={mCursorPosition->x,mCursorPosition->y};
        return;
    }
    origin(ui,client,owner,pass);
}
inline void reset() {frame={};hover={};}
inline void begin(ll::event::BeforeUIRenderEvent& e,Settings& settings) {
    frame={};
    if(!active.load(std::memory_order_relaxed)) return;
    auto& screen=e.screenView();
    auto controller=screen.mController.get();
    if(!controller || !controller->_isContainerScreen() || screen.mIsExiting || screen.mIsTerminating) return;
    auto& client=e.uiRenderContext().mClient;
    glm::vec2 size=screen.mSize;
    if(size.x<32 || size.y<32 || !client.getLocalPlayer()) return;
    settings.refresh();
    if(!settings.layout.enabled) return;
    auto& c=static_cast<ContainerScreenController&>(*controller);
    if(c.mSplitDraggingToPlace || c.mHoverTextSuppressedUntilPointerMoves) return;
    auto id=identity(c);
    auto const& native=c.mHoveredSlotData.get();
    bool tracked=hover.matches(id);
    if(!tracked && !c.mShowHoverText) return;
    auto const& group=tracked?hover.group:native.mCollectionName.get();
    int index=tracked?hover.index:int(native.mCollectionIndex);
    if(group.empty() || index<0) return;
    auto const& item=c._getVisualItemStack(group,index);
    if(!item.mItem || !item.mCount || item.isNull() || !previewable(item.getTypeName())) return;
    auto value=displaySlot(item);
    if(!previewable(value.id)) return;
    // If the item list exists but cannot be decoded, keep the game's summary.
    if(value.contents.empty() && item.mUserData) {
        bool nonempty=false;
        forItems(*item.mUserData,"Items",1,[&](CompoundTag const&){nonempty=true;});
        if(nonempty) return;
    }
    glm::vec2 p=screen.mPointerLocationPrevious;
    frame.cursor={p.x,p.y};
    frame.view=id;
    frame.slot=std::move(value);
}
inline unsigned finish(ll::event::AfterUIRenderEvent& e,Hud& cache) {
    if(!frame.slot || !active.load(std::memory_order_relaxed)) return 0;
    auto current=std::exchange(frame,Frame{});
    auto& screen=e.screenView();
    auto controller=screen.mController.get();
    if(!controller || !controller->_isContainerScreen() ||
       current.view!=identity(static_cast<ContainerScreenController&>(*controller))) return 0;
    auto& ui=e.uiRenderContext();
    auto* player=ui.mClient.getLocalPlayer();
    if(!player) return 0;
    glm::vec2 size=screen.mSize;
    auto flags=cache.inventory(ui,*current.slot,player->getLevel(),size.x,size.y,current.cursor);
    return flags | (current.replaced?1024u:0u);
}
struct Entry {int(*attach)(bool);bool(*detach)(bool);};
inline Entry hooks[]={
    {ContainerEnter::hook,ContainerEnter::unhook},{InventoryEnter::hook,InventoryEnter::unhook},
    {ContainerLeave::hook,ContainerLeave::unhook},{ScreenLeave::hook,ScreenLeave::unhook},
    {Tooltip::hook,Tooltip::unhook}
};
inline void stop() {
    active.store(false);
    reset();
    if(!installed) return;
    for(auto i=std::size(hooks);i>0;--i) hooks[i-1].detach(true);
    installed=false;
}
inline bool connect(bool standalone) {
    if(!standalone) {stop();return true;}
    if(!installed) {
        size_t i=0;
        for(;i<std::size(hooks);i++) if(hooks[i].attach(true)!=0) break;
        if(i!=std::size(hooks)) {
            while(i) hooks[--i].detach(true);
            return false;
        }
        installed=true;
    }
    active.store(true);
    return true;
}
}
#endif

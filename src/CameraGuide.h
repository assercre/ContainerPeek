#pragma once
#include "FreeCamera.h"
#include "Vanilla.h"
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/client/gui/controls/renderers/HudCursorRenderer.h>
#include "WhiteOutline.h"
#include "VillageLine.h"

namespace peek::camera {
// The hotbar and camera are drawn in different passes. Hide the body pick
// only while our own detached HUD is active. Never mutate the level hit result.
inline std::atomic_bool outlined=false;
// Reuse the frame lock to publish a snapshot of settings. A render pass
// never references the live editor or a partially updated bitset.
inline Layout guideLayout{};
inline void configureGuide(Layout const& l) {
    std::lock_guard lock(frameMutex);
    guideLayout=l;
}
inline bool allowGuide(Layout const& l,BlockSource& region,Target t,std::string_view id){
    if(!l.shouldOutline(id) || l.outlineAlpha<=0)return false;
    if(!l.outlineOnlyKnown || !l.filters.needsTargetCheck())return true;
    bool chest=id.ends_with("chest") && !id.ends_with("ender_chest");
    return l.filters.allows(id,false,chest && chestMate(region,t).has_value());
}
inline thread_local bool submitting=false;
inline bool guiding(IClientInstance const& client){
    return guideOwner.load(std::memory_order_relaxed)==&client;
}
LL_TYPE_INSTANCE_HOOK(
    BodySelection,ll::memory::HookPriority::Normal,LevelRendererPlayer,
    &LevelRendererPlayer::_renderOutlineSelection,void,
    BaseActorRenderContext& context,Block const& block,BlockSource& region,BlockPos const& pos
){
    if(!submitting && markedBed(context.mClientInstance,pos))return;
    if(submitting || !guiding(context.mClientInstance)) origin(context,block,region,pos);
}
LL_TYPE_INSTANCE_HOOK(
    BodyCursor,ll::memory::HookPriority::Normal,HudCursorRenderer,
    &HudCursorRenderer::$render,void,
    MinecraftUIRenderContext& ui,IClientInstance& client,UIControl& control,int pass
){
    // Inverting the destination twice would make a crosshair disappear.
    if(!guiding(client))origin(ui,client,control,pass);
}
// The body may be looking at air, in which case the game never schedules
// renderHitSelect. Draw in the normal 3D world pass even in that case.
LL_TYPE_INSTANCE_HOOK(
    WorldSelection,ll::memory::HookPriority::Normal,LevelRendererPlayer,
    &LevelRendererPlayer::$renderEntityEffects,void,BaseActorRenderContext& context
){
    origin(context);
    IClientInstance& client=context.mClientInstance;
    if(!guiding(client) || context.mIsRenderingOnMap)return;
    auto* player=client.getLocalPlayer();
    if(!player || !player->isInWorld() || !player->isAlive() || !client.isInGameInputEnabled())return;
    auto view=current(client,*player);
    if(!view.pose || view.selected)return;
    auto ray=worldPick(*player,*view.pose,view.when);
    Layout style;
    {
        std::lock_guard lock(frameMutex);
        if(frame.owner!=&client || frame.when!=view.when || frame.selected)return;
        frame.selected=ray;
        if(!guideLayout.outlineEnabled || !ray.direct || entityTarget(*ray.direct))return;
        style=guideLayout;
    }
    auto& region=player->getDimensionBlockSource();
    // The camera traversal has already resolved the chest seam.
    auto target=ray.direct;
    BlockPos pos{target->x,target->y,target->z};
    if(!region.getChunkAt(pos) || markedBed(client,pos))return;
    auto const& block=region.getBlock(pos);
    if(block.isAir() || !allowGuide(style,region,*target,block.getTypeName()))return;
    auto const& cameraEye=view.pose->eye;
    Vec3 eye{float(cameraEye[0]),float(cameraEye[1]),float(cameraEye[2])};
    if(whiteOutline(context,region,pos,block,style,eye)){
        outlined=true;
        return;
    }
    // Keep the vanilla outline if the pack has no selection material.
    struct Scope {
        Scope(){submitting=true;}
        ~Scope(){submitting=false;}
    } scope;
    _renderOutlineSelection(context,block,region,pos);
}
inline bool cursor(MinecraftUIRenderContext& ui,float width,float height) {
    float x=width*.5f,y=height*.5f;
    if(Vanilla(ui,1.f).reticle(x,y))return true;
    // A short fallback while resource packs load. No missing-texture square.
    auto plus=[&](float arm,float half,float v,float alpha){
        auto box=[&](float l,float r,float t,float b){
            ui.fillRectangle(RectangleArea{x+l,x+r,y+t,y+b},mce::Color{v,v,v,1.f},alpha);
        };
        box(-arm,arm,-half,half);
        box(-half,half,-arm,-half);
        box(-half,half,half,arm);
    };
    plus(5.5f,1.f,0,.75f);
    plus(5.f,.5f,1.f,1.f);
    ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
    return false;
}
} // namespace peek::camera

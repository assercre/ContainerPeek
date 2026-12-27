#pragma once
#include "FreeCamera.h"
#include "Vanilla.h"
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/client/gui/controls/renderers/HudCursorRenderer.h>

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

#pragma once
#if defined(LL_PLAT_C) && __has_include(<mc/deps/core/renderer/RenderMaterialInfo.h>)
#include <mc/client/renderer/BaseActorRenderContext.h>
#include <mc/deps/renderer/Camera.h>
#include <mc/deps/core/renderer/RenderMaterialInfo.h>
#include "WhiteOutline.h"
#endif

namespace peek::menu {
// Submit one cached layer in paint order. The texture and font passes remain
// separate. In particular a translucent modal must cover the previous text.
struct MenuBatch {
    static constexpr size_t minimum=12,maximum=4096;
    static bool draw(MinecraftUIRenderContext& ui,auto const* fills,size_t count){
#if defined(PEEK_MENU_BATCH_TEST) || (defined(LL_PLAT_C) && __has_include(<mc/deps/core/renderer/RenderMaterialInfo.h>))
        // Tiny popovers and unusual, oversized layers use the vanilla path.
        // No renderer object survives this callback or a resource-pack change.
        if(count<minimum || count>maximum)return false;
        ScreenContext& screen=ui.mScreenContext;
        auto& camera=screen.camera;
        if(camera.projectionMatrixStack->stack->empty())return false;
        auto const& p=*camera.projectionMatrixStack->top()._m;
        if(!(std::abs(p[2][3])<.001f && std::abs(p[3][3]-1.f)<.001f))return false;
        mce::MaterialPtr material(mce::RenderMaterialGroup::common(),HashedString{"ui_fill_gradient"});
        auto const& info=material.mRenderMaterialInfoPtr.get();
        if(!info || !info->mPtr.get())return false;
        Tessellator mesh(screen.tessellator.mBufferResourceService);
        mesh.begin({},mce::PrimitiveMode::QuadList,int(4*count),false);
        // Same winding, orthographic coordinates and Position + Color format
        // as the village HUD. Preserve subpixel glyph edges and alpha exactly.
        for(size_t i=0;i<count;++i){
            auto const& f=fills[i];auto const& b=f.box;
            auto put=[&](float x,float y){
                mesh.color(f.ink.r,f.ink.g,f.ink.b,f.alpha);
                mesh.vertex(x,y,0.f);
            };
            put(b.x,b.y);put(b.x,b.y+b.h);
            put(b.x+b.w,b.y+b.h);put(b.x+b.w,b.y);
        }
        peek::camera::WhiteInk neutral(screen.currentShaderColor);
        MeshHelpers::renderMeshImmediately(screen,mesh,material,OffscreenCaptureDescription{});
        return true;
#else
        return false;
#endif
    }
};
} // namespace peek::menu

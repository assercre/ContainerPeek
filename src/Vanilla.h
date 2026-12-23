#pragma once
#include "Panel.h"
#include "Sdk.h"
#include <mc/deps/core/file/PathView.h>
#include <mc/deps/core/resource/ResourceLocation.h>
#include <mc/deps/core/string/HashedString.h>
#include <mc/deps/minecraft_renderer/renderer/BedrockTextureData.h>
#include <mc/deps/minecraft_renderer/renderer/TexturePtr.h>
#include <mc/deps/minecraft_renderer/renderer/TextureLoadState.h>
#include <mc/deps/minecraft_renderer/resources/ClientTexture.h>
#include <glm/vec2.hpp>

namespace peek {
// Borrow game UI resources only for the current render pass. Resource-pack
// reloads can invalidate pointers, so no texture survives the frame.
class Vanilla {
    using Texture=std::shared_ptr<BedrockTextureData const>;
    MinecraftUIRenderContext& ui;
    float alpha;
    static constexpr std::array<std::string_view,6> paths{
        "textures/ui/dialog_background_opaque","textures/ui/cell_image",
        "textures/ui/flame_empty_image","textures/ui/flame_full_image",
        "textures/ui/arrow_inactive","textures/ui/arrow_active"
    };
    Texture load(std::string_view name) {
        auto ptr=ui.getTexture(ResourceLocation(Core::PathView(name)),false);
        Texture tex=ptr.mClientTexture;
        // A request can yield a placeholder even with mIsMissingTexture=No.
        // Load state is a bitmask; metadata alone is not the pixel data.
        if (!tex || tex->mIsMissingTexture!=IsMissingTexture::No) return {};
        auto state=static_cast<unsigned>(tex->mTextureLoadState);
        if (!(state & unsigned(TextureLoadState::LoadedBit)) ||
             (state & unsigned(TextureLoadState::PendingBit))) return {};
        auto const& desc=tex->mTextureDescription.get();
        auto const& handle=tex->mClientTexture.get().mResourcePointerBlock;
        if(!desc.mWidth || !desc.mHeight || !handle) return {};
        auto const& fallback=mce::TexturePtr::mDefaultTextureData();
        if(tex.get()==&fallback || handle==fallback.mClientTexture.get().mResourcePointerBlock) return {};
        return tex;
    }
    void image(Texture const& t,float x,float y,float width,float height,
               float u=0,float v=0,float du=1,float dv=1) {
        if (width<=0 || height<=0) return;
        ui.drawImage(t->mClientTexture.get(),{x,y},{width,height},{u,v},{du,dv},false);
    }
    void flush() {
        ui.flushImages(mce::Color{1.f,1.f,1.f,1.f},alpha,HashedString{"ui_textured_and_glcolor"});
    }
    void nine(Texture const& tex,float x,float y,float w,float h,float b,float edge) {
        float X[]{x,x+b,x+w-b,x+w},Y[]{y,y+b,y+h-b,y+h},uv[]{0,edge,1-edge,1};
        for(int j=0;j<3;++j) for(int i=0;i<3;++i)
            image(tex,X[i],Y[j],X[i+1]-X[i],Y[j+1]-Y[j],uv[i],uv[j],uv[i+1]-uv[i],uv[j+1]-uv[j]);
    }
public:
    Vanilla(MinecraftUIRenderContext& context,float opacity):ui(context),alpha(opacity) {}
    // Start non-forced requests on the first gameplay HUD, before receiving
    // a target or server reply. Never draw a warmup quad or retain a texture.
    struct Warmup {
        unsigned pending=0, attempts=0;
        Clock::time_point next{};
        bool active=false;
        void setEnabled(bool enabled) {
            if(enabled==active)return;
            active=enabled;
            pending=enabled ? (1u<<paths.size())-1 : 0;
            attempts=0;
            next={};
        }
        bool poll(MinecraftUIRenderContext& context,Clock::time_point now) {
            if(!active || !pending || attempts>=8 || now<next) return false;
            ++attempts;
            next=now+std::chrono::milliseconds(125);
            Vanilla skin(context,1.f);
            for(size_t i=0;i<paths.size();i++)
                if((pending&(1u<<i)) && skin.load(paths[i])) pending&=~(1u<<i);
            return true;
        }
    };
    bool glyph(std::string_view path,float x,float y,float w,float h) {
        auto tex=load(path);
        if(!tex) return false;
        image(tex,x,y,w,h);
        flush();
        return true;
    }
    // Sample the same 15x15 glyph on the 256-unit GUI atlas even with HD packs.
    bool reticle(float cx,float cy) {
        auto tex=load("textures/gui/icons");
        if(!tex) return false;
        constexpr float size=15.f, uv=size/256.f;
        image(tex,cx-size*.5f,cy-size*.5f,size,size,0,0,uv,uv);
        ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_crosshair"});
        return true;
    }
    bool panel(Grid const& g) {
        auto bg=load(paths[0]);
        if(!bg) return false;
        nine(bg,g.x,g.y,g.w,g.h,4*g.k,.25f);
        flush();
        return true;
    }
    bool slots(Grid const& g,int count,bool oven) {
        auto cell=load(paths[1]);
        if (!cell) return false;
        for(int i=0;i<count;++i) {
            auto c=slotCell(g,i,oven);
            nine(cell,c.x,c.y,c.size,c.size,g.k,.2f);
        }
        flush();
        return true;
    }
    bool gauges(Grid const& g,Furnace state) {
        auto base=load(paths[2]),hot=load(paths[3]);
        auto off=load(paths[4]),on=load(paths[5]);
        if (!base || !hot || !off || !on) return false;
        float k=g.k,x=g.x,y=g.y+g.head;
        float f=std::min(1.f,float(state.fire)/flameHeight),a=std::min(1.f,float(state.cook)/arrowWidth);
        // Bedrock binds one texture per image batch. A later arrow must
        // never become the texture of the flame quad.
        image(base,x+6*k,y+25*k,14*k,14*k);
        flush();
        if (f>0) {
            image(hot,x+6*k,y+(39-14*f)*k,14*k,14*f*k,0,1-f,1,f);
            flush();
        }
        image(off,x+29*k,y+24*k,22*k,15*k);
        flush();
        if (a>0) {
            image(on,x+29*k,y+24*k,22*a*k,15*k,0,0,a,1);
            flush();
        }
        return true;
    }
};
} // namespace peek

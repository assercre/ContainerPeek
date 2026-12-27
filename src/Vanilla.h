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
    Style const* style=nullptr;
    unsigned tint=0,slotTint=0;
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
        if(!desc.mWidth || !desc.mHeight) return {};
        auto const& fallback=mce::TexturePtr::mDefaultTextureData();
        if(tex.get()==&fallback) return {};
        // On older LL versions ClientResourcePointer is opaque. Use the
        // documented load bits, texture size and placeholder identity there.
        auto available=[](auto const& t,auto const& missing){
            if constexpr(requires { t.mResourcePointerBlock; }){
                auto const& ptr=t.mResourcePointerBlock;
                return ptr && ptr!=missing.mResourcePointerBlock;
            }else return true;
        };
        if(!available(tex->mClientTexture.get(),fallback.mClientTexture.get()))return {};
        return tex;
    }
    void image(Texture const& t,float x,float y,float width,float height,
               float u=0,float v=0,float du=1,float dv=1) {
        if (width<=0 || height<=0) return;
        ui.drawImage(t->mClientTexture.get(),{x,y},{width,height},{u,v},{du,dv},false);
    }
    void flush(unsigned rgb=0xffffff) {
        ui.flushImages(mce::Color{((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f},alpha,HashedString{"ui_textured_and_glcolor"});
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
    template<class Box,size_t N>
    bool glyphs(std::string_view path,std::array<Box,N> const& boxes,int count){
        auto tex=load(path);
        if(!tex)return false;
        for(int i=0;i<count;++i){
            auto const& r=boxes[i];
            image(tex,r.x,r.y,r.w,r.h);
        }
        flush();
        return true;
    }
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
    // The panel is tinted independently. Leave resource-pack cells at
    // their source color except for the pre-existing shulker dye treatment.
    void theme(Style const* appearance,unsigned color,unsigned cellColor) {
        style=appearance;tint=color;slotTint=cellColor;
    }
    void theme(Style const* appearance,unsigned color) {theme(appearance,color,color);}
    bool panel(Grid const& g) {
        Texture bg;
        if(style && !style->panel.empty()) bg=load(style->panel);
        if(!bg)bg=load(paths[0]);
        if(!bg) return false;
        nine(bg,g.x,g.y,g.w,g.h,4*g.k,.25f);
        flush(tint?mix(0xffffff,tint,37):0xffffff);
        return true;
    }
    bool slots(Grid const& g,int count,bool oven,bool joined=false) {
        Texture cell;
        if(style && !style->cell.empty())cell=load(style->cell);
        bool standard=!cell || style->cell==paths[1];
        if(!cell && (!style || style->cell!=paths[1]))cell=load(paths[1]);
        if (!cell) return false;
        // The standard cell has a flat center and a one-unit bevel. Sample
        // these in strips for both regular and nested storage grids. Retain
        // the full nine-slice for custom cell art and non-grid layouts.
        if(joined && standard && !oven && g.columns>1 && g.rows>0 &&
           count==g.columns*g.rows && count>=4){
            auto first=slotCell(g,0,false);
            float x=first.x,y=first.y,k=g.k,w=first.size*g.columns,h=first.size*g.rows;
            image(cell,x,y,w,h,.2f,.2f,.6f,.6f);
            for(int col=0;col<g.columns;++col){
                float at=x+col*first.size;
                image(cell,at,y,k,h,0,.2f,.2f,.6f);
                image(cell,at+17*k,y,k,h,.8f,.2f,.2f,.6f);
            }
            for(int row=0;row<g.rows;++row){
                float at=y+row*first.size;
                image(cell,x,at,w,k,.2f,0,.6f,.2f);
                image(cell,x,at+17*k,w,k,.2f,.8f,.6f,.2f);
            }
        }else for(int i=0;i<count;++i) {
            auto c=slotCell(g,i,oven);
            nine(cell,c.x,c.y,c.size,c.size,g.k,.2f);
        }
        flush(slotTint?mix(0xffffff,slotTint,13):0xffffff);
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

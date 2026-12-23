"""Exercise the production texture loader and draw methods with delayed resources."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

src = (build.ROOT/'src/Vanilla.h').read_text(encoding='utf8')
guide = (build.ROOT/'src/CameraGuide.h').read_text(encoding='utf8')
test = r"""
#include "Panel.h"
#include <cassert>
#include <iostream>
#include <memory>
#include <map>
namespace Core { using PathView=std::string_view; }
struct ResourceLocation { std::string_view path; };
struct HashedString { std::string_view name; };
struct Vec { float x,y; };
enum class TextureLoadState : unsigned char {
    UnloadedBit=0, PendingBit=1, LoadedBit=2, PendingMetadata=4, LoadedMetadata=8
};
enum class IsMissingTexture {Yes,No};
struct Handle {
    std::shared_ptr<int> mResourcePointerBlock=std::make_shared<int>(1);
    Handle const& get()const{return *this;}
};
struct Size {
    unsigned mWidth=16,mHeight=16;
    Size const& get()const{return *this;}
};
struct BedrockTextureData {
    Handle mClientTexture;
    TextureLoadState mTextureLoadState=TextureLoadState::PendingBit;
    Size mTextureDescription;
    IsMissingTexture mIsMissingTexture=IsMissingTexture::No;
};
namespace mce {
struct Color {float r,g,b,a;};
struct TexturePtr {
    std::shared_ptr<BedrockTextureData const> mClientTexture;
    static BedrockTextureData const& mDefaultTextureData(){
        static BedrockTextureData f{{std::make_shared<int>(-1)},TextureLoadState::LoadedBit};
        return f;
    }
};
}
struct RectangleArea {float x0,x1,y0,y1;};
struct MinecraftUIRenderContext {
    Vec pos{},span{},uv0{},uv1{};
    std::string_view material;
    std::vector<RectangleArea> fills;
    void fillRectangle(RectangleArea r,mce::Color,float){fills.push_back(r);}
    std::map<std::string,std::shared_ptr<BedrockTextureData>> resources;
    unsigned requests=0,drawn=0,batches=0;
    int last=0;
    mce::TexturePtr getTexture(ResourceLocation loc,bool force){
        ++requests;
        assert(!force);
        auto [it,added]=resources.try_emplace(std::string(loc.path));
        if(added)it->second=std::make_shared<BedrockTextureData>();
        return {it->second};
    }
    void drawImage(Handle const& h,Vec at,Vec size,Vec uv,Vec step,bool){
        pos=at;span=size;uv0=uv;uv1=step;
        assert(size.x>0 && size.y>0 && h.mResourcePointerBlock);
        last=*h.mResourcePointerBlock;
        assert(last>0);
        ++drawn;
    }
    void flushImages(mce::Color,float,HashedString mat){material=mat.name;++batches;}
};
""" + src[src.index('namespace peek {'):] + r"""
namespace peek::camera {
""" + guide[guide.index('inline bool cursor('):] + r"""
int main(){
    using namespace peek;
    using namespace std::chrono_literals;
    MinecraftUIRenderContext ui;
    Vanilla::Warmup warm;
    Vanilla skin(ui,1.f);
    auto now=Clock::time_point{};
    auto g=arrange(27,640,480,{});
    assert(warm.poll(ui,now) && warm.pending==63 && ui.requests==6);
    assert(!warm.poll(ui,now+124ms) && !ui.drawn && !ui.batches);
    assert(ui.resources.size()==6);
    for(auto& [k,t]:ui.resources) t->mTextureLoadState=TextureLoadState(10);
    auto& p=ui.resources.at("textures/ui/dialog_background_opaque");
    auto& c=ui.resources.at("textures/ui/cell_image");
    c->mTextureLoadState=TextureLoadState::LoadedMetadata;
    assert(warm.poll(ui,now+125ms) && warm.pending==2 && ui.requests==12);
    c->mTextureLoadState=TextureLoadState::LoadedBit;
    assert(warm.poll(ui,now+250ms) && !warm.pending && ui.requests==13);
    assert(!warm.poll(ui,now+1s) && ui.requests==13 && !ui.drawn);
    auto saved=p;
    p.reset();
    assert(!skin.panel(g));
    p=saved;
    for(unsigned state : {0u,1u,3u,4u,8u,9u,11u}){
        p->mTextureLoadState=TextureLoadState(state);
        assert(!skin.panel(g));
    }
    p->mTextureLoadState=TextureLoadState::LoadedBit;
    p->mIsMissingTexture=IsMissingTexture::Yes;
    assert(!skin.panel(g));
    p->mIsMissingTexture=IsMissingTexture::No;
    p->mTextureDescription.mHeight=0;
    assert(!skin.panel(g));
    p->mTextureDescription={};
    p->mClientTexture.mResourcePointerBlock.reset();
    assert(!skin.panel(g));
    p->mClientTexture=mce::TexturePtr::mDefaultTextureData().mClientTexture;
    assert(!skin.panel(g) && !ui.drawn && !ui.batches);
    p->mClientTexture={};
    assert(skin.panel(g) && ui.drawn==9 && ui.batches==1 && ui.last==1);
    assert(skin.slots(g,27,false) && ui.drawn==9*28 && ui.batches==2);
    // Reloading assets must discard stale handles even after warmup stops.
    p=std::make_shared<BedrockTextureData>();
    c->mTextureLoadState=TextureLoadState::PendingBit;
    auto& arrow=ui.resources.at("textures/ui/arrow_active");
    arrow->mTextureLoadState=TextureLoadState::UnloadedBit;
    assert(!skin.panel(g) && !skin.slots(g,27,false) && !skin.gauges(g,{10,10}));
    assert(ui.drawn==9*28 && ui.batches==2);
    p->mTextureLoadState=TextureLoadState(10);
    p->mClientTexture.mResourcePointerBlock=std::make_shared<int>(2);
    assert(skin.panel(g) && ui.last==2);
    warm={};
    auto before=ui.requests;
    for(int i=0;i<8;++i)assert(warm.poll(ui,now+i*125ms));
    assert(!warm.poll(ui,now+2s) && ui.requests==before+6+7*2);
    c->mTextureLoadState=arrow->mTextureLoadState=TextureLoadState::LoadedBit;
    assert(skin.slots(g,27,false) && skin.gauges(g,{10,10}));
    assert(ui.batches==8);
    MinecraftUIRenderContext hud;
    assert(!camera::cursor(hud,640,480) && hud.fills.size()==6 && !hud.drawn);
    auto& pack=hud.resources.at("textures/gui/icons");
    pack->mTextureLoadState=TextureLoadState::LoadedBit;
    for(float x:{320.f,639.f,852.5f,2560.f})
      for(float y:{240.f,360.f,477.5f,1440.f})
       for(unsigned res:{256u,512u,1024u}){
        pack->mTextureDescription={res,res};
        auto n=hud.drawn;
        assert(camera::cursor(hud,x,y) && hud.drawn==n+1);
        assert(hud.pos.x+hud.span.x*.5f==x*.5f && hud.pos.y+hud.span.y*.5f==y*.5f);
        assert(hud.uv0.x==0 && hud.uv0.y==0 && hud.uv1.x==15.f/256 && hud.uv1.y==hud.uv1.x);
        assert(hud.material=="ui_crosshair");
       }
    pack->mIsMissingTexture=IsMissingTexture::Yes;
    assert(!camera::cursor(hud,640,480) && hud.drawn==48 && hud.fills.size()==12);
    std::cout<<"PASS: centered camera crosshair, 48 layout/pack cases, fallback and resource reload\n";
    std::cout<<"PASS: first HUD, 6 deferred textures, no placeholder draws, 27 cells, furnace, reload, bounded retries and late recovery\n";
}
"""
(build.BUILD/'texture-fixture.cpp').write_text(test,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8',
          '/I'+str(build.ROOT/'src'),'texture-fixture.cpp','/Fe:texture-fixture.exe')
build.run(build.BUILD/'texture-fixture.exe')

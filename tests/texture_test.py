"""Exercise the production texture loader and draw methods with delayed resources."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

src = (build.ROOT/'src/Vanilla.h').read_text(encoding='utf8')
guide = (build.ROOT/'src/CameraGuide.h').read_text(encoding='utf8')
client = (build.ROOT/'src/Client.h').read_text(encoding='utf8')
sync = client[client.index('    void syncPreviewState()'):client.index('    void publish(')]
frame = client[client.index("        if(playing && !client.getGuiData()->isHudElementVisible"):client.index("        if(playing){\n            if(inactiveHud.")] + client[client.index('        toggleFrame(ui,'):client.index('        if (!sawHud)')]
test = r"""
#include <atomic>
#include <mutex>
#include "PreviewStream.h"
#include "Diagnostics30.h"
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
namespace peek {
namespace script { std::vector<std::string> commands;void sendInterest(std::string s){commands.push_back(s);} }
namespace inventoryTip { int resets=0; void reset(){++resets;} }
struct FrameTest {
    struct {Layout layout;} options;
    struct {bool active=false;} census;
    struct {void clear(){}} censusPress,resetStatsPress,itemStatsPress,mobStatsPress,hsaPress;
    FrameTest(){options.layout.enabled=false;}
    bool route=false;
""" + client[client.index('    bool showOtherChiefBed() const'):client.index('    void forgetTools()')] + r"""
    struct {void clear(){}} inventoryHud;
    struct {int count=0;void reset(){++count;}} history;
    struct {float x=640,y=480;} dimensions;
    struct {decltype(dimensions)* mSize;} screen{&dimensions};
    enum class HudElement { Crosshair };
    struct Gui {
        bool visible=true;
        Gui* getGuiData(){return this;}
        bool isHudElementVisible(HudElement){return visible;}
    } client;
    Vanilla::Warmup textures;
    std::atomic_bool acceptPreviews=false;
    int clears=0;
    bool key=false;
    void toggleFrame(MinecraftUIRenderContext&,float,float,bool playing) {
        if(key && playing)options.layout.enabled=!options.layout.enabled;
        key=false;
    }
    void note(int,const char*){}
    std::mutex mutex;
    std::optional<int> latest;
    std::atomic_bool streamOffered=false;
    PreviewStream stream;bool renewStream=false;
""" + client[client.index('    void updateInterest(bool enabled)'):client.index('    mutable std::shared_ptr<Preview const> latest;')] + r"""
    void clear(){++clears;}
    void suspendHud(){clear();}
""" + sync + r"""
    void paint(MinecraftUIRenderContext& ui,bool playing=true){
""" + frame + r"""
    }
};
}
int main(){
    using namespace peek;
    using namespace std::chrono_literals;
    MinecraftUIRenderContext ui;
    {
        FrameTest opt;
        auto& l=opt.options.layout;
        l.tools.flags &= ~extra::bit(22);
        l.focus.town=false;
        l.villageLine=true;
        assert(!opt.showOtherChiefBed() && !(opt.featureMask() & extra::bit(22)));
        l.tools.showChiefBed=true;
        assert(opt.showOtherChiefBed() && (opt.featureMask() & extra::bit(22)));
        diag30::safe=true;assert(opt.featureMask()==0);diag30::safe=false;
        assert(!(l.tools.flags & extra::bit(22)));
        l.villageLine=false;
        assert(!opt.showOtherChiefBed() && !(opt.featureMask() & extra::bit(22)));
        l.enabled=true;l.tools.showChiefBed=false;
        assert(!(opt.featureMask() & (extra::bit(23)|extra::bit(22))));
        l.focus.town=true;
        assert((opt.featureMask() & extra::bit(22)) && !(opt.featureMask() & extra::bit(23)));
        l.focus.town=false;
        l.tools.flags=0;
        assert(!opt.showOtherChiefBed() && (opt.featureMask() & extra::bit(22)) && !(opt.featureMask() & extra::bit(23)));
        l.village.bounds=true;assert(opt.featureMask() & extra::bit(23));
        FrameTest remote;
        remote.syncPreviewState();assert(script::commands.empty());
        remote.streamOffered=true;remote.syncPreviewState();
        PreviewStream server;assert(server.apply(script::commands.at(0)) && server.paused);
        for(int i=0;i<2000;++i)remote.syncPreviewState();
        assert(script::commands.size()==1);
        remote.options.layout.enabled=true;remote.syncPreviewState();
        assert(server.apply(script::commands.at(1)) && !server.paused);
        remote.options.layout.enabled=false;remote.syncPreviewState();
        assert(server.apply(script::commands.at(2)) && server.paused);
        assert(inventoryTip::resets==1 && remote.clears==1 && remote.history.count==1);
        inventoryTip::resets=0;
        remote.stream.extras=true;remote.streamOffered=true;
        remote.options.layout.enabled=true;remote.syncPreviewState();
        assert(server.apply(script::commands.back()) && server.extras && !(server.features&extra::bit(19)));
        remote.route=true;remote.syncPreviewState();
        assert(server.apply(script::commands.back()) && (server.features&extra::bit(19)));
        auto old=script::commands.size();
        for(int i=0;i<1000;++i)remote.syncPreviewState();
        assert(script::commands.size()==old);
        remote.options.layout.machineDetails=false;remote.syncPreviewState();
        assert(server.apply(script::commands.back()) && !(server.features&extra::bit(19)));
        std::cout<<"PASS: negotiated feature mask, route toggle, disabled machines and stable subscription\n";
    }
    Vanilla::Warmup warm;
    Vanilla skin(ui,1.f);
    auto now=Clock::time_point{};
    auto g=arrange(27,640,480,{});
    // Run the client's actual frame sequence with a hotkey press exactly
    // when a retry is due. A subsequent enable must still be reachable.
    {
        FrameTest f;
        MinecraftUIRenderContext ctx;
        f.paint(ctx);
        assert(ctx.requests==0 && !f.acceptPreviews);
        f.key=true;
        f.paint(ctx);
        assert(ctx.requests==6 && f.acceptPreviews);
        f.textures.next={};
        f.census.active=true;
        f.key=true;
        f.paint(ctx);
        for(int i=0;i<1440;i++)f.paint(ctx);
        assert(ctx.requests==6 && !f.acceptPreviews && !f.textures.pending);
        assert(!f.census.active && f.clears==1 && inventoryTip::resets==1 && f.history.count==1);
        f.textures={};
        f.paint(ctx);
        assert(ctx.requests==6 && !f.acceptPreviews);
        f.options.layout.enabled=true;
        f.syncPreviewState();
        f.paint(ctx,false);
        f.client.visible=false;
        f.paint(ctx);
        assert(ctx.requests==6);
        f.client.visible=true;
        f.paint(ctx);
        assert(ctx.requests==12 && f.acceptPreviews);
        std::cout<<"PASS: shortcut wins over a due retry, cleanup once, no warmup on hidden HUD, resume on enable\n";
    }
    // Disabled on startup and during a retry. Polling a stopped task must
    // not touch the texture manager, even after all deadlines have passed.
    {
        MinecraftUIRenderContext disabled;
        Vanilla::Warmup job;
        for(int i=0;i<1440;++i){
            job.setEnabled(false);
            assert(!job.poll(disabled,now+i*7ms));
        }
        assert(!disabled.requests && !job.pending && !job.attempts);
        job.setEnabled(true);
        assert(job.poll(disabled,now+11s) && disabled.requests==6);
        job.setEnabled(false);
        assert(!job.poll(disabled,now+11s+125ms) && !job.pending && !job.attempts);
        for(int i=0;i<1440;++i)assert(!job.poll(disabled,now+12s+i*7ms));
        assert(disabled.requests==6 && !disabled.drawn && !disabled.batches);
        job={};
        assert(!job.poll(disabled,now+25s) && disabled.requests==6);
        job.setEnabled(true);
        assert(job.poll(disabled,now+26s) && disabled.requests==12);
        job.setEnabled(true);
        assert(!job.poll(disabled,now+26s+1ms) && job.attempts==1);
        for(auto& [k,t]:disabled.resources)t->mTextureLoadState=TextureLoadState::LoadedBit;
        assert(job.poll(disabled,now+26s+125ms) && !job.pending && disabled.requests==18);
        for(int i=0;i<1440;++i){job.setEnabled(true);assert(!job.poll(disabled,now+27s+i*7ms));}
        assert(disabled.requests==18);
        std::cout<<"PASS: zero texture requests across 1440 disabled frames, cancelled retry, world re-entry and re-enable\n";
    }
    warm.setEnabled(true);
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
    {
        MinecraftUIRenderContext preview;
        Vanilla batch(preview,.85f);
        auto& plain=preview.resources["textures/ui/cell_image"];
        plain=std::make_shared<BedrockTextureData>();
        plain->mTextureLoadState=TextureLoadState::LoadedBit;
        for(float scale:{.45f,.75f,1.f,1.45f})for(int count:{27,54}){
            Layout l;l.scale=scale;
            auto box=arrange(count,720,460,l).body();
            int n=preview.drawn;
            assert(batch.slots(box,count,false,true));
            assert(preview.drawn-n==(count==27?25:31));
            auto bottom=slotCell(box,count-1,false);
            assert(std::abs(preview.pos.y+preview.span.y-bottom.y-bottom.size)<.001f);
            assert(std::abs(preview.pos.x+preview.span.x-bottom.x-bottom.size)<.001f);
        }
        auto n=preview.drawn;
        plain->mTextureLoadState=TextureLoadState::PendingBit;
        assert(!batch.slots(g,27,false,true) && preview.drawn==n);
        plain->mTextureLoadState=TextureLoadState::LoadedBit;
        Style custom;custom.cell="textures/ui/special_cell";
        preview.resources[custom.cell]=plain;
        batch.theme(&custom,0x6273af);
        assert(batch.slots(g,27,false,true) && preview.drawn==n+243);
        std::cout<<"PASS: Alt nested grids 243 -> 25 and 486 -> 31 image submissions, geometry, custom art, reload\n";
    }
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
    warm.setEnabled(true);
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
    {
        MinecraftUIRenderContext ctx;
        Vanilla icons(ctx,1.f);
        auto g=infoPanel(beaconInfo(4,3,10),640,320,Layout{});
        drawBeaconIcons(g,beaconInfo(0,0,0),icons);
        assert(!ctx.requests);
        for(int id:{1,3,5,8,10,11}){
            auto sprite=beaconSprite(id);
            auto n=ctx.drawn;
            drawBeaconIcons(g,beaconInfo(4,id,0),icons);
            assert(ctx.drawn==n);
            auto alt=ctx.resources.at(std::string(sprite.alternate));
            alt->mTextureLoadState=TextureLoadState::LoadedBit;
            drawBeaconIcons(g,beaconInfo(4,id,0),icons);
            assert(ctx.drawn==n+1);
            auto tex=ctx.resources.at(std::string(sprite.hud));
            tex->mTextureLoadState=TextureLoadState::LoadedBit;
            alt->mIsMissingTexture=IsMissingTexture::Yes;
            drawBeaconIcons(g,beaconInfo(4,id,id),icons);
            assert(ctx.drawn==n+2);
        }
        auto n=ctx.drawn;
        drawBeaconIcons(g,beaconInfo(4,3,10),icons);
        assert(ctx.drawn==n+2);
        std::cout<<"PASS: six native effect sprites, delayed loads, alternate pack paths, level II and regeneration\n";
    }
    std::cout<<"PASS: centered camera crosshair, 48 layout/pack cases, fallback and resource reload\n";
    std::cout<<"PASS: first HUD, 6 deferred textures, no placeholder draws, 27 cells, furnace, reload, bounded retries and late recovery\n";
}
"""
(build.BUILD/'texture-fixture.cpp').write_text(test,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8',
          '/I'+str(build.ROOT/'src'),'texture-fixture.cpp','/Fe:texture-fixture.exe')
build.run(build.BUILD/'texture-fixture.exe')

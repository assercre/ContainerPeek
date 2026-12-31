// Exercise the HUD route renderer, including clipping and scale, without live SDK objects.
#define PEEK_SIGNALS_TEST
#include "../src/CameraRay.h"
#include <cassert>
#include <iostream>
#include <map>
struct Vec3 {float x{},y{},z{};};
struct RectangleArea {float left,right,top,bottom;};
struct HashedString{std::string text;};
namespace mce{
struct Color{
    unsigned rgb=0;
    Color(unsigned value):rgb(value){}
    Color(float,float,float,float){}
};
}
struct MinecraftUIRenderContext {
    int mClient{};
    std::map<unsigned,int> count;
    std::vector<RectangleArea> ink;
    int flushes=0,fringe=0;
    void fillRectangle(RectangleArea b,mce::Color c,float alpha){
        assert(alpha>0.f && alpha<=1.f && b.left>=0 && b.left<b.right && b.right<=960);
        assert(b.top>=0 && b.top<b.bottom && b.bottom<=540);
        if(alpha<1.f)++fringe;else {++count[c.rgb];ink.push_back(b);}
    }
    void flushImages(mce::Color,float,HashedString name){
        assert(name.text=="ui_fillColor");++flushes;
    }
};
namespace peek::camera{
Vec3 vector3(Point p){return {float(p[0]),float(p[1]),float(p[2])};}
struct Rendered{
    int const* owner{};
    Clock::time_point when{};
    Point eye{},forward{},right{},up{};
    float zoom{},alpha=1.f;
};
}
#include "../src/VillageCanvas.h"
#include "../src/RouteMarks.h"
int main(){
    using namespace peek;
    using namespace peek::camera;
    for(bool hold:{false,true})for(bool expanded:{false,true})for(bool enabled:{false,true}){
        auto mask=extra::bit(11)|(enabled?extra::bit(19):0);
        auto visible=visibleRouteMask(mask,hold,expanded);
        assert(extra::enabled(visible,19)==enabled);
        assert(extra::enabled(visible,11)==(!hold || expanded));
    }
    assert(!consecutive({18,0,0,0},{18,1,1,0}));
    assert(!consecutive({19,0,0,0},{19,1,1,0}));
    assert(!consecutive({19,0,0,0},{19,0,1,0}));
    assert(!consecutive({18,0,0,0},{19,0,0,1}));
    assert(!consecutive({19,0,0,0},{19,0,0,9}));
    assert(consecutive({19,0,0,0},{19,0,-1,0}));
    auto ray=sightLine(0,{}, {0,1.7,0},{0,0,-1},6.);

    {
        MinecraftUIRenderContext ui{};
        auto canvas=VillageCanvas::create(ui,ray,960,540,.25f,{});
        HarvestOverlay caps(canvas);
        for(int i=0;i<81;++i)caps.plant({0,-.42f,-float(2+i)},0x7cff68);
        assert(caps.count==81);caps.draw();
        // All 81 tips project to one point. Keep only the nearest pointer.
        assert(ui.count[0x7cff68]==3 && ui.count[0x10231e]==3 && !ui.fringe);
        assert(ui.ink.size()==6 && caps.caps[0].depth==2.f);
        for(int i=0;i<3;++i){
            auto edge=ui.ink[i],fill=ui.ink[3+i];
            assert(edge.left<fill.left && edge.right>fill.right && edge.bottom>fill.bottom);
            if(!i)assert(edge.top<fill.top);
            else{
                auto prev=ui.ink[2+i];
                assert(prev.left<fill.left && prev.right>fill.right && prev.bottom==fill.top);
            }
        }
        for(float pixel:{.25f,.375f,.5f,.75f,1.f}){
            auto view=VillageCanvas::create(ui,ray,960,540,pixel,{});
            HarvestOverlay sizes(view);
            sizes.plant({0,-.42f,-2},0x7cff68);
            sizes.plant({0,-.42f,-22},0x7cff68);
            sizes.plant({0,-.42f,1},0x7cff68);
            assert(sizes.count==2);
            auto width=[&](auto& a){return (a.right-a.left+2*a.pad)/pixel;};
            assert(width(sizes.caps[0])>width(sizes.caps[1]));
            assert(width(sizes.caps[0])<=36 && width(sizes.caps[1])>=7);
        }
        HarvestOverlay field(canvas);
        for(int x=-4;x<=4;++x)for(int z=6;z<=14;++z)field.plant({float(x),-1.f,-float(z)},0x884422);
        assert(field.count==81);field.draw();assert(ui.count[0x884422]%3==0);
        int visible=ui.count[0x884422]/3;
        assert(visible>8 && visible<=81 && ui.count[0xf3ffef]==3*visible);
        SightCache cache{};OverlayRules off;off.masks={};
        OverlaySight sight(cache,off,Clock::now(),1,0,[](Vec3,Vec3,bool){return false;});
        HarvestOverlay hidden(canvas);hidden.plant({0,0,-5},0x7cff68);assert(!hidden.count);
    }
    ExtraData e;
    e.mark(19,-1,1,-6,0x59e4fc);e.mark(19,0,1,-6,0xff903b);e.mark(19,0,0,-6,0x7fff86);
    e.mark(18,-2,0,-7,0xffb03c);e.mark(18,-1,1,-7,0xffb03c);e.mark(18,0,1,-7,0xf45949);
    e.mark(22,2,2,-8,0xffb638);
    for(float scale:{.125f,.25f,.5f,1.f}){
        for(unsigned i=0;i<8;++i){
            auto mask=(i&1?extra::bit(18):0)|(i&2?extra::bit(19):0)|(i&4?extra::bit(22):0);
            MinecraftUIRenderContext ui{};
            auto canvas=VillageCanvas::create(ui,ray,960,540,scale,{});
            paintRoute(canvas,e,mask,2);
            if(i&4){
                // The center has a box only. Compare its entire draw count with an isolated box.
                MinecraftUIRenderContext only{};
                auto reference=VillageCanvas::create(only,ray,960,540,scale,{});
                auto pt=Vec3{2.5f,2.5f-reference.eye.y,-7.5f};
                reference.mesh.box({pt.x-.52f,pt.y-.52f,pt.z-.52f},{pt.x+.52f,pt.y+.52f,pt.z+.52f},linkWeight(2).frame);
                reference.submit(0xffb638);
                assert(only.count.at(0xffb638)==ui.count.at(0xffb638));
                if(!(i&2))assert(only.fringe==ui.fringe && ui.fringe>0);
            }
            assert(ui.flushes==((i&6)?1:0) && !canvas.mesh.count);
            for(auto const& m:e.marks)assert(ui.count.contains(m.rgb)==(m.id!=18 && extra::enabled(mask,m.id)));
        }
    }
    {
        Preferences l;
        l.setFrame(Preferences::WheatFrame,0x112233);
        l.setFrame(Preferences::RipeFrame,0x102030);
        l.setFrame(Preferences::PoweredFrame,0x224466);
        l.setFrame(Preferences::BlockedFrame,0xabcd01);
        l.setFrame(Preferences::ReceiverFrame,0x333366);
        l.setFrame(Preferences::PrimaryFlow,0xff5147);
        ExtraData marks;
        marks.mark(35,-2,1,-6,0x7cff68);marks.mark(35,-1,1,-6,0x7cff68);
        marks.mark(19,0,1,-6,0x59e4fc);marks.mark(19,1,1,-6,0xff903b);
        marks.mark(19,2,1,-6,0x7fff86);marks.mark(19,3,1,-6,0xff5147);
        CropFrameMap frames{Preferences::WheatFrame,Preferences::CarrotFrame};
        MinecraftUIRenderContext ui{};
        auto canvas=VillageCanvas::create(ui,ray,960,540,.25f,{});
        paintRoute(canvas,marks,extra::all,2,&l,false,&frames);
        for(auto c:{0x112233,0x102030,0x224466,0xabcd01,0x333366,0xff5147})assert(ui.count[c]>0);
    }
    e={};for(int i=0;i<31;++i)e.mark(19,i-15,0,-7,0x59e4fc);
    MinecraftUIRenderContext ui{};
    auto canvas=VillageCanvas::create(ui,ray,960,540,.25f,{});
    paintRoute(canvas,e,extra::all,2);
    assert(ui.flushes==1 && ui.count[0x59e4fc]>0 && ui.count[0x59e4fc]<1400);
    std::cout<<"signals52: 32 route render combinations OK, 31 hoppers submitted "<<ui.count[0x59e4fc]<<" solid rectangles + "<<ui.fringe<<" antialiasing edges\n";
}

#pragma once
#include "Localize.h"
#include "RedstoneGuide.h"
#include "VillageCanvas.h"

namespace peek::camera {
struct WireOverlay {
    static unsigned reserve(wire::Guide const& g){
        // At most four strips and one arrow per link, four strips per symbol.
        return 12u*unsigned(6*g.edges.size()+4*g.nodes.size());
    }
    struct Badge {float x,y,w;unsigned tint;std::string text;};
    std::array<Badge,12> badges;
    unsigned used=0;

    void draw(VillageCanvas& c,wire::Guide const& g,Layout const& l){
        constexpr auto k=OverlayKind::Dust;
        if(!OverlaySight::enabled(k) || g.nodes.empty())return;
        unsigned active=l.frameColor(Preferences::DustFrame,0xff5147);
        constexpr unsigned idle=0xadc1ce,amber=0xffcc61,teal=0x66efda,purple=0xcb9aff;
        auto weight=linkWeight(l.villageWidth);
        auto& mesh=c.mesh;
        auto point=[&](int index){
            auto& n=g.nodes[index];
            return Vec3{n.at.x-c.eye.x+.5f,n.at.y-c.eye.y+(n.part.device()?.20f:.105f),n.at.z-c.eye.z+.5f};
        };
        // Project labels only after the same range and obstruction checks
        // as the device. Keep the crosshair and earlier labels unobstructed.
        auto label=[&](Vec3 p,std::string text,unsigned color){
            if(used==badges.size())return;
            float z=mesh.dot(p,mesh.forward);
            if(!(z>.08f) || z>24.f)return;
            float width=std::ceil(loc::width(text)*.8f)+6.f;
            float x=std::round(c.w*.5f+c.focal*mesh.dot(p,mesh.right)/z-width*.5f);
            float y=std::round(c.h*.5f-c.focal*mesh.dot(p,mesh.up)/z-18.f);
            if(!(x>=2 && y>=4 && x+width<c.w-2 && y+14<c.h-18))return;
            if(x<c.w*.5f+6 && x+width>c.w*.5f-6 && y<c.h*.5f+6 && y+14>c.h*.5f-6)return;
            for(unsigned i=0;i<used;++i){
                auto& b=badges[i];
                if(x<b.x+b.w+3 && x+width+3>b.x && std::abs(b.y-y)<16)return;
            }
            badges[used++]={x,y,width,color,std::move(text)};
        };
        auto mix=[](Vec3 a,Vec3 b,float f){return OverlaySight::lerp(a,b,f);};
        std::array<bool,wire::Guide::limit> visible{};
        for(int i=0;i<int(g.nodes.size());++i){
            auto p=point(i);
            visible[i]=OverlaySight::point(k,c.eye,p,true,true);
        }
        for(auto& edge:g.edges){
            if(!visible[edge.a] || !visible[edge.b])continue;
            auto a=point(edge.a),b=point(edge.b);
            if(!OverlaySight::inRange(a,true) || !OverlaySight::inRange(b,true))continue;
            if(edge.arrow<0)std::swap(a,b);
            auto color=edge.fade?amber:edge.live?active:idle;
            float width=std::max(1.5f,weight.line);
            auto part=[&](Vec3 from,Vec3 to,bool arrow){
                if(edge.live || edge.fade){
                    if(arrow){
                        auto tip=mix(from,to,.66f);
                        mesh.segment(from,tip,width,true);
                        mesh.segment(tip,to,width);
                    }else mesh.segment(from,to,width);
                }else{
                    // A gap separates cold wire from a live, solid run.
                    mesh.segment(from,mix(from,to,.32f),width);
                    mesh.segment(mix(from,to,.55f),to,width,arrow);
                }
            };
            if(std::abs(a.y-b.y)>.5f){
                Vec3 middle=mix(a,b,.5f),low=middle,high=middle;
                low.y=a.y;high.y=b.y;
                part(a,low,false);mesh.segment(low,high,width,edge.arrow!=0);part(high,b,false);
            }else part(a,b,edge.arrow!=0);
            c.submit(color);
            if(edge.fade)label(b,"0",amber);
        }
        for(int i=0;i<int(g.nodes.size());++i){
            auto& n=g.nodes[i];
            if(!visible[i] || (!n.part.device() && n.degree<3 && i!=0))continue;
            auto p=point(i);
            bool repeat=n.part.kind==wire::Repeat;
            unsigned color=repeat?amber:n.part.device()?purple:teal;
            float r=n.part.device()?.34f:.15f;
            Vec3 corners[]={{p.x-r,p.y,p.z-r},{p.x+r,p.y,p.z-r},{p.x+r,p.y,p.z+r},{p.x-r,p.y,p.z+r}};
            for(int j=0;j<4;++j)mesh.segment(corners[j],corners[(j+1)%4],weight.frame);
            c.submit(color,mesh.count);
            if(repeat){
                auto delay=n.part.setting;
                label(p,delay>=0 && delay<4?"+"+std::to_string(delay+1)+loc::text("红石刻",l.language):"?",color);
            }else if(n.part.kind==wire::Compare)
                label(p,loc::text(n.part.setting==1?"减法":"比较器",l.language),color);
        }
        for(auto& run:g.spans)if(run.length>=3 && visible[run.middle])
            label(point(run.middle),std::to_string(run.length)+loc::text("格",l.language),0xeaf5ff);
        c.flush();
        if(!used)return;
        auto& ui=c.ui;
        float opacity=OverlaySight::opacity(false);
        for(unsigned i=0;i<used;++i){
            auto& b=badges[i];
            ui.fillRectangle({b.x,b.x+b.w,b.y,b.y+13},mce::Color(0x15212cu),.91f*opacity);
            ui.fillRectangle({b.x,b.x+b.w,b.y+12,b.y+13},mce::Color(b.tint),opacity);
        }
        ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
        auto align=ui::TextAlignment::Left;
        CaretMeasureData caret{-1,false};
        TextMeasureData style{.8f,0.f,false,false,true,align};
        for(unsigned i=0;i<used;++i){
            auto& b=badges[i];
            ui.drawDebugText({b.x+3,b.x+b.w-1,b.y+2,b.y+13},std::string(b.text),mce::Color(b.tint),opacity,align,style,caret);
        }
        ui.flushText(0,std::nullopt);
    }
};
} // namespace peek::camera

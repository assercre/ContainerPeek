#pragma once
#include "VillageCanvas.h"

namespace peek::camera {
// A three-step pixel pointer per ripe plant. Its tip stays on the crop,
// even when a close-up would project a block across most of the screen.
struct HarvestOverlay {
    static constexpr unsigned verticesPerPlant=2*3*4; // outline + fill, 3 rectangles each
    struct Cap { float left,right,top,bottom,depth,step,pad; unsigned color; };
    VillageCanvas& c;
    std::array<Cap,81> caps;
    unsigned count=0;

    explicit HarvestOverlay(VillageCanvas& canvas):c(canvas){}

    void plant(Vec3 center,unsigned color){
        if(count==caps.size() || !OverlaySight::enabled(OverlayKind::Harvest))return;
        auto p=center;
        p.y+=.42f;
        auto& m=c.mesh;
        float z=m.dot(p,m.forward);
        if(!(z>.055f) || !VillageStroke::finite(p))return;
        float scale=c.focal/z,px=c.pixel;
        float x=c.w*.5f+m.dot(p,m.right)*scale,y=c.h*.5f-m.dot(p,m.up)*scale;
        float size=std::clamp(c.h/(1080.f*px),.8f,2.f);
        // Keep the ink, the outline and each step on whole screen pixels.
        float step=px*std::round(std::clamp(.042f*scale/px,1.5f*size,3.f*size));
        float pad=px*std::round(.5f*step/px);
        float left=px*std::round((x-2.5f*step)/px),bottom=px*std::round(y/px);
        float right=left+5*step,top=bottom-3*step;
        if(!(left>=pad && right+pad<=c.w && top>=pad && bottom+pad<=c.h))return;
        if(!OverlaySight::point(OverlayKind::Harvest,c.eye,p,true,true))return;
        caps[count++]={left,right,top,bottom,z,step,pad,color};
    }

    // A flat boundary needs just four edges. Preserve the range limit and
    // occlusion check on each side, including when the camera is inside.
    void boundary(Vec3 center,int radius,unsigned color,float thickness){
        auto kind=OverlayKind::Harvest;
        if(!OverlaySight::enabled(kind))return;
        float r=radius+.5f,y=center.y+.035f;
        float l=center.x-r,b=center.z-r,h=center.x+r,f=center.z+r;
        if(!OverlaySight::inRange({std::clamp(0.f,l,h),y,std::clamp(0.f,b,f)},false))return;
        Vec3 corners[]={{l,y,b},{h,y,b},{h,y,f},{l,y,f}};
        for(int i=0;i<4;++i){
            auto a=corners[i],d=corners[(i+1)%4];
            if(OverlaySight::through(kind) || OverlaySight::current->sample(c.eye,OverlaySight::middle(a,d),false,true))
                c.mesh.segment(a,d,std::min(thickness,1.6f));
        }
        for(unsigned i=0;i+3<c.mesh.count;i+=4)
            c.quad(c.mesh.vertices.data()+i,color,true,VillageCanvas::siteMark,OverlaySight::opacity(false)*.62f);
        c.mesh.count=0;
    }

    void draw(){
        if(!count)return;
        // An edge-on row may project many plants onto the same pixels.
        // Keep the closest cap there, without changing the survey or totals.
        std::sort(caps.begin(),caps.begin()+count,[](Cap const& a,Cap const& b){return a.depth<b.depth;});
        unsigned visible=0;
        float gap=c.pixel;
        for(unsigned i=0;i<count;++i){
            auto& a=caps[i];
            auto overlaps=[&](Cap const& b){
                float space=gap+a.pad+b.pad;
                return a.left<b.right+space && b.left<a.right+space && a.top<b.bottom+space && b.top<a.bottom+space;
            };
            if(std::none_of(caps.begin(),caps.begin()+visible,overlaps))caps[visible++]=a;
        }
        // Separate passes keep the solid-color renderer from switching
        // back and forth between the keyline and fill on every plant.
        for(bool edge:{true,false})for(unsigned i=0;i<visible;++i){
            auto& a=caps[i];
            float pad=edge?a.pad:0.f;
            unsigned rgb=a.color;
            if(edge){
                unsigned light=3*(rgb>>16)+6*((rgb>>8)&255)+(rgb&255);
                rgb=light<1000?0xf3ffef:0x10231e;
            }
            float alpha=OverlaySight::opacity(false);
            float t=a.top-pad;
            for(int row=0;row<3;++row){
                float inset=row*a.step-pad;
                float l=a.left+inset,r=a.right-inset,b=a.top+(row+1)*a.step+pad;
#if defined(LL_PLAT_C) || defined(PEEK_VILLAGE_BATCH_TEST)
                if(c.batch)c.batch->rectangle(l,r,t,b,rgb,alpha);
                else
#endif
                    c.ui.fillRectangle(RectangleArea{l,r,t,b},mce::Color(rgb),alpha);
                t=b;
            }
            c.marks|=VillageCanvas::siteMark;
        }
    }
};
} // namespace peek::camera

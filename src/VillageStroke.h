#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace peek::camera {
// Screen-facing ribbons for the village overlay. Clip in front of
// the eye before computing widths, including when one endpoint is behind it.
struct VillageStroke {
    Vec3 right,up,forward;
    float unit;
    std::array<Vec3,96> vertices{};
    unsigned count=0;
    static float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    static bool finite(Vec3 a){return std::isfinite(dot(a,a));}
    void segment(Vec3 a,Vec3 b,float pixels,bool arrow=false,float reveal=1.f,int style=0){
        if(!finite(a) || !finite(b) || !(unit>0 && unit<.1f) || count+12>vertices.size())return;
        float z0=dot(a,forward),z1=dot(b,forward);
        constexpr float nearPlane=.055f;
        if(z0<nearPlane && z1<nearPlane)return;
        if(z0<nearPlane || z1<nearPlane){
            float t=(nearPlane-z0)/(z1-z0);
            Vec3 cut{a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.z+t*(b.z-a.z)};
            if(z0<nearPlane){a=cut;z0=nearPlane;}
            else {b=cut;z1=nearPlane;arrow=false;}
        }
        // Interpolate in screen space so a long depth difference does not
        // make the arrow appear to jump straight to the far endpoint.
        if(reveal<1.f){
            if(!(reveal>0.f))return;
            float f=reveal*z0/((1.f-reveal)*z1+reveal*z0);
            b=Vec3{a.x+f*(b.x-a.x),a.y+f*(b.y-a.y),a.z+f*(b.z-a.z)};
            z1=z0+f*(z1-z0);
        }
        float dx=dot(b,right)*z0-dot(a,right)*z1,dy=dot(b,up)*z0-dot(a,up)*z1;
        float len=std::sqrt(dx*dx+dy*dy);
        if(!std::isfinite(len) || len<=1.e-7f)return;
        float distance=len/(unit*z0*z1);
        dx/=len;dy/=len;
        auto put=[&](Vec3 p,float z,float along,float side){
            float x=unit*z*(dx*along-dy*side),y=unit*z*(dy*along+dx*side);
            vertices[count++]={p.x+right.x*x+up.x*y,p.y+right.y*x+up.y*y,p.z+right.z*x+up.z*y};
        };
        float r=.5f*pixels;
        auto strip=[&](float start,float end,float offset,float half){
            // Along/side are in physical screen pixels at either depth.
            put(a,z0,start,offset-half);put(a,z0,start,offset+half);
            put(b,z1,end-distance,offset+half);put(b,z1,end-distance,offset-half);
        };
        if(style==1 && distance>=20.f && count+44<=vertices.size()){
            int n=int(std::clamp(distance/(10.f+pixels),2.f,9.f));
            float step=distance/(float(n)-.35f);
            for(int i=0;i<n;++i)strip(i*step-r,(i+.65f)*step+r,0,r);
        }else if(style==2 && distance>12.f && count+16<=vertices.size()){
            float half=std::max(.5f,r*.65f);
            strip(-r,distance+r,-half-.8f,half);
            strip(-r,distance+r,half+.8f,half);
        }else{
            put(a,z0,-r,-r);put(a,z0,-r,r);put(b,z1,r,r);put(b,z1,r,-r);
        }
        if(arrow && distance>=18){
            float tail=std::min(distance*.42f,8.f+pixels*2.f);
            for(float side:{-1.f,1.f}){
                put(b,z1,r,0);put(b,z1,-tail,side*tail*.62f);
                put(b,z1,-tail,side*(tail*.62f-pixels));put(b,z1,-pixels,0);
            }
        }
    }
    void box(Vec3 lo,Vec3 hi,float width,float limit=32.f){
        if(!finite(lo) || !finite(hi) || hi.x<=lo.x || hi.y<=lo.y || hi.z<=lo.z ||
           hi.x-lo.x>limit || hi.y-lo.y>limit || hi.z-lo.z>limit)return;
        auto point=[&](int i){return Vec3{(i&1)?hi.x:lo.x,(i&2)?hi.y:lo.y,(i&4)?hi.z:lo.z};};
        for(int i=0;i<8;++i)for(int axis=1;axis<=4;axis<<=1)
            if(!(i&axis))segment(point(i),point(i|axis),width);
    }
};
} // namespace peek::camera

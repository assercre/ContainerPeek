#pragma once
#include "DevicePanel.h"
#include "Localize.h"

namespace peek::device {
// Per-HUD animation. A new target that is already curing is a snapshot,
// not a start event. Never infer completion from a missing/zero timer.
struct CureMotion {
    Target key{};
    Clock::time_point seen{},started{};
    bool present=false,began=false;
    int duration=0,initialSeconds=0;
    float sample(Target target,village::State state,Clock::time_point now,int mode,bool frozen,int seconds=0){
        using S=village::State;
        bool curing=state==S::Curing;
        if(!present || target!=key || now<seen || now-seen>std::chrono::milliseconds(850)){
            key=target;present=true;began=curing;duration=0;initialSeconds=0;
        }
        seen=now;
        if(!mode || frozen || !curing)duration=0;
        if(!curing || seconds>initialSeconds)initialSeconds=0;
        if(!curing)return 1.f;
        if(!began){
            began=true;started=now;
            // Bedrock chooses a variable curing time. A late first sight
            // provides only a countdown; never pretend it is the full span.
            if(!frozen)initialSeconds=seconds;
            if(mode && !frozen)duration=mode==2?680:440;
        }
        if(!duration)return 1.f;
        float t=std::chrono::duration<float,std::milli>(now-started).count()/duration;
        if(t>=1.f){duration=0;return 1.f;}
        return std::max(0.f,t);
    }
};
inline std::optional<float> changeProgress(village::Info const& v,int cureSeconds){
    int total=v.transforming()?village::duration(v.state):
              v.state==village::State::Curing?cureSeconds:0;
    if(!v.seconds || total<v.seconds)return {};
    return 1.f-float(v.seconds)/total;
}
template<class Fill>
inline void changeTrack(village::State state,float x,float y,float w,float k,float ratio,Fill&& fill){
    using S=village::State;
    unsigned accent=state==S::Curing?0x4ba960u:village::waterPhase(state)?0x319cdbu:
                    state==S::Freezing?0x8ddef8u:0xe59430u;
    fill(x,y,w,5*k,0x343e49);
    fill(x+k,y+k,w-2*k,3*k,0x58616a);
    if(ratio>0)fill(x+k,y+k,(w-2*k)*ratio,3*k,accent);
}
template<class Fill>
inline void tickBox(float x,float y,float k,bool checked,Fill const& fill){
    fill(x,y,10*k,10*k,checked?0x134e31:0x52565d);
    fill(x+k,y+k,8*k,8*k,checked?0x269648:0xbbbec0);
    fill(x+k,y+k,8*k,k,checked?0x7fd57b:0x8b9094);
    if(!checked)return;
    for(int n=0;n<7;++n){
        int j=6-std::abs(n-2);
        fill(x+(1+n)*k,y+j*k,2*k,2*k,0xf3ffe2);
    }
}
// Compact face built from solid pixel runs. No texture allocation or actor
// renderer is needed. The gold glint is confined to the result column.
template<class Fill>
inline void outcome(float cx,float cy,float k,float phase,Fill const& fill){
    float pulse=phase<1.f?4.f*phase*(1.f-phase):0.f;
    float q=k*(1.50f+.17f*pulse);
    auto r=[&](float x,float y,float w,float h,unsigned col){
        fill(cx+(x-6)*q,cy+(y-6.5f)*q,w*q,h*q,col);
    };
    r(1,0,10,12,0x402b21);r(2,1,8,10,0xbb855e);
    r(2,1,8,1,0xe4b488);r(2,2,1,7,0xd6a375);
    r(9,2,1,9,0x965939);r(3,10,6,1,0x8a5135);
    r(2,4,8,2,0x483123);r(2,4,7,1,0x633d29);
    r(2,6,3,2,0xfff4d7);r(7,6,3,2,0xfff4d7);
    r(4,6,1,2,0x186740);r(7,6,1,2,0x186740);
    r(4,8,4,5,0x613923);r(5,7,2,5,0xc28556);r(5,7,2,1,0xe7b281);
    r(5,11,2,1,0x995630);
    if(pulse>0.f){
        for(int sign:{-1,1}){
            float x=cx+sign*(11+5*phase)*k;
            float y=cy+(sign*4-6*phase)*k;
            float arm=(1+1.6f*pulse)*k;
            fill(x-arm,y-.6f*k,2*arm,1.2f*k,0xffc43d);
            fill(x-.6f*k,y-arm,1.2f*k,2*arm,0xffbe26);
            fill(x-.65f*k,y-.65f*k,1.3f*k,1.3f*k,0xfffadc);
        }
    }
}
template<class Fill,class Label>
inline void drawCure(VillageLines const& lines,village::State state,float x,float y,float width,float k,float phase,
                     std::string const& caption,std::string const& job,Fill const& fill,Label const& label){
    using S=village::State;
    auto sep=x+width-48*k;
    auto cx=sep+21*k;
    fill(sep,y-k,k,42*k,0x868e85);
    fill(sep+k,y-k,k,42*k,0xd8ded0);
    auto center=[&](std::string const& text,float top,float estimated){
        float scale=std::min(.86f,38.f/std::max(1.f,estimated));
        float span=estimated*scale*k;
        label(cx-span*.5f,top,span,scale*k,text,0x213c2f);
    };
    center(caption,y-k,loc::width(caption));
    outcome(cx,y+20*k,k,phase,fill);
    center(job,y+32*k,loc::width(job));
    for(int i=0;i<3;++i){
        float top=y+stride*i*k;
        if(i)fill(x+8*k,top-3*k,sep-x-11*k,k,0x939598);
        paint(lines.rows.lines[i].icon,x+8*k,top,k,fill);
        bool done=i<2 && (state==S::Curing || (!i && state==S::NeedsApple));
        if(i<2)tickBox(sep-14*k,top,k,done,fill);
        label(x+22*k,top,sep-x-(i<2?39:25)*k,k,lines.words[i],
              done?0x16552d:i==2 && state==S::Curing?0x124869:0x21313b);
    }
}
} // namespace peek::device

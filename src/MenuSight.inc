// Local preview controls never change game state or the saved lock rules.
bool exampleLocked=true,exampleWall=false;
static constexpr Rect sightAdjust(int i){return {12,56.f+26*i,203,22};}
static constexpr Rect sightStyle(int i){return {12.f+68*i,160,67,22};}
static constexpr Rect sightWidth(int i){return {12.f+51*i,186,50,22};}
static constexpr Rect sightExample(int i){return {220.f+87*i,186,85,22};}
template<class Fill,class Label,class ButtonDraw,class RawLabel>
void drawSightOptions(Fill rect,Label label,ButtonDraw button,RawLabel raw,std::string& hint){
    auto const& l=draft.display;
    auto const& style=l.overlays;
    auto map=[&](Rect r){return geo.map(r);};
    constexpr char const* labels[]={"边框不透明度","边框距离（格）","连线不透明度","连线距离（格）"};
    hint="距离为自动时沿用原范围，预览不改变设置";
    for(int i=0;i<4;++i){
        auto r=sightAdjust(i);
        rect(map(r),0x212c35);
        label(map({r.x+4,r.y,106,r.h}),labels[i],0xdaebf1,false,.88f);
        button(map({r.x+111,r.y,22,r.h}),"-");
        button(map({r.x+181,r.y,22,r.h}),"+");
        int n=style.tuning[i];
        auto field=map({r.x+133,r.y,48,r.h});
        if(!n)label(field,"自动",0xacffcd,true,.9f);
        else raw(field,std::to_string(n)+(i%2?"":"%"),0xacffcd,true,.92f);
        float progress=float(n-OverlayRules::low(i))/(OverlayRules::high(i)-OverlayRules::low(i));
        rect(map({r.x+2,r.y+20,106,1}),0x14202c);
        if(progress>0)rect(map({r.x+2,r.y+20,106*progress,1}),0x70d0a7);
        if(map(r).hit(pointer))hint=i%2?"点击横条调距离，最左为自动":"点击横条调不透明度，最低 10%";
    }
    for(int i=0;i<3;++i)
        button(map(sightStyle(i)),std::string(village::controls[10+i].get(l.language)),l.village.style==i,.88f);
    int width=storedLinkWidth(l.villageWidth);
    for(int i=0;i<4;++i){
        auto r=sightWidth(i);
        button(map(r),"",width==i+1);
        bool pale=standalone && width!=i+1;
        raw(map({r.x+2,r.y,15,r.h}),std::to_string(i+1),pale?0x222d36:0xe1f5fb,true,.94f);
        rect(map({r.x+19,r.y+10.f-.5f*i,24,1.f+i}),pale?0x25573c:0xc0f6d9);
    }
    // A villager, a bed and a half-wall at a fixed sample distance.
    rect(map({220,56,172,126}),0x18252f);
    label(map({224,58,164,17}),"村民与床位示例 · 8 格",0xc8ebfc,true,.88f);
    auto patch=[&](float x,float y,float w,float h,unsigned c,float opacity=1.f){
        rect(map({x,y,w,h}),c,opacity);
    };
    patch(224,152,164,12,0x29463f);
    patch(224,152,164,2,0x668254);
    patch(243,97,21,21,0xc38961);patch(246,104,15,3,0x4d332c);
    patch(247,107,4,2,0x8ada94);patch(256,107,4,2,0x8ada94);
    patch(251,108,5,7,0x936043);patch(246,118,16,24,0x775243);
    patch(242,122,24,8,0xa37156);patch(247,142,5,10,0x4a352e);patch(256,142,5,10,0x4a352e);
    patch(335,138,34,8,0xb94343);patch(357,138,12,8,0xe6ddd4);
    patch(336,146,32,3,0xa68154);patch(336,149,4,3,0x936540);patch(364,149,4,3,0x936540);
    if(exampleWall){
        patch(301,82,79,70,0x495563);
        for(int i=0;i<5;++i){
            float y=82.f+14*i;
            patch(301,y,79,1,0x2c3740);
            for(int j=0;j<3;++j)patch(302.f+j*26.f+(i%2)*12.f,y,1,14,0x2c3740);
        }
    }
    auto visible=[&](OverlayKind k,bool covered){
        int r=style.range(k==OverlayKind::BedLink);
        return (!r || r>=8) && style.shown(k,int(exampleLocked),l.focus) && (!covered || style.get(k,2));
    };
    auto outline=[&](float x,float y,float w,float h,unsigned color){
        float t=linkWeight(width).frame*.72f;
        float alpha=style.opacity(false);
        patch(x,y,w,t,color,alpha);patch(x,y+h-t,w,t,color,alpha);
        patch(x,y+t,t,h-2*t,color,alpha);patch(x+w-t,y+t,t,h-2*t,color,alpha);
    };
    if(visible(OverlayKind::Villager,false))outline(238,92,31,64,l.residentColor);
    if(visible(OverlayKind::Bed,exampleWall))outline(331,134,42,22,l.villageColor);
    if(visible(OverlayKind::BedLink,false)){
        int length=visible(OverlayKind::BedLink,exampleWall)?40:16;
        auto t=linkWeight(width).line*.72f;
        for(int i=0;i<length;++i){
            if(l.village.style==1 && (i%6)>3)continue;
            float x=269.f+2*i,y=93.f+i;
            auto alpha=style.opacity(true);
            patch(x,y,2,t,l.villageColor,alpha);
            if(l.village.style==2)patch(x,y+t+2,2,t,l.villageColor,alpha);
        }
    }
    if(!l.villageLine || !l.village.residentBox || !l.village.bedLink)
        hint="示例仅演示样式，游戏中需开启对应连线与描边";
    button(map(sightExample(0)),exampleLocked?"锁定示例":"未锁定示例",exampleLocked,.88f);
    button(map(sightExample(1)),exampleWall?"移走墙面":"加入墙面",exampleWall,.88f);
}
void clickSightOptions(Pointer p){
    auto& l=draft.display;
    for(int i=0;i<4;++i){
        auto r=sightAdjust(i);
        if(r.hit(p)){
            auto& n=l.overlays.tuning[i];
            int step=OverlayRules::step(i);
            float x=p.x-r.x;
            int minV=OverlayRules::low(i),maxV=OverlayRules::high(i);
            if(x<111)n=minV+int(std::round((x-2)*(maxV-minV)/(106*step)))*step;
            else if(x<133)n-=step;
            else if(x>=181)n+=step;
            else return;
            n=std::clamp(n,minV,maxV);
        }else if(i<3 && sightStyle(i).hit(p))l.village.style=i;
        else if(sightWidth(i).hit(p))l.villageWidth=i+1;
        else if(i==0 && sightExample(0).hit(p))exampleLocked=!exampleLocked;
        else if(i==1 && sightExample(1).hit(p))exampleWall=!exampleWall;
        else continue;
        requestClick(false);still.invalidate();return;
    }
}

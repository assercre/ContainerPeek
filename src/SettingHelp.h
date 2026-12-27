#pragma once
#include "MenuLayout.h"

namespace peek::menu {
inline Rect exitRow(int i){return {94,102.f+27*i,216,22};}
inline constexpr Rect langButton{111,5,99,18};
inline constexpr Rect langMenu{113,43,178,161};
inline Rect langRow(size_t i){return {121,73.f+24*i,162,21};}

inline constexpr loc::Phrase hints[]={
#include "HelpText.inc"
#include "ToolHelp.inc"
};
inline loc::Phrase const* tipFor(std::string_view key,bool camera=false){
    if(camera){
        if(key=="水平位置")key="@x";
        if(key=="垂直位置")key="@y";
        if(key=="格子大小")key="@size";
        if(key=="不透明度")key="@opacity";
    }
    if(key=="自由摄像机距离")key="距离（格）";
    if(key=="内置速度")key="飞行速度";
    if(key=="本类全开" || key=="本类全关")key="@all";
    if(key=="结果全开" || key=="结果全关")key="@results";
    if(key=="保存" || key=="保存并完成")key="@save";
    if(key=="返回设置")key="@back";
    if(key=="返回" || key=="取消")key="@cancel";
    for(auto& t:hints)if(t.key==key)return &t;
    return nullptr;
}
// Use the same rectangles as input. A move from a glyph to the switch
// within one row must not restart the hover delay.
template<class Map,class Offer>
inline void toolHelp(AdvancedPage const& a,Pointer mouse,Map const& map,Offer const& offer){
    using P=AdvancedPage;
    auto check=[&](Rect area,std::string_view key){
        auto screen=map(area);
        if(!screen.hit(mouse))return false;
        offer(screen,tipFor(key));
        return true;
    };
    if(check(P::toolsButton,"功能扩展"))return;
    if(a.tab==P::effectsTab){
        if(check(P::heartLink,"嘎枝与嘎枝之心连线") || check(P::tracking,"村民连线"))return;
        if(check(P::colorPage,"颜色设置") || check({210,61,187,20},"连线粗细"))return;
        check(P::animations,"启用动画");
    }
    if(a.tab==P::filesTab){
        if(a.dialogPending || a.overwrite>=0)return;
        if(check(P::exportFile,"导出") || check(P::importFile,"导入"))return;
        for(int i=0;i<4;++i)if(check(P::slot(i),"@profileSlot"))return;
        return;
    }
    if(a.tab!=P::toolsTab)return;
    if(check(P::prev,"@toolPrev") || check(P::next,"@toolNext"))return;
    if(a.page<7){
        for(int i=P::start[a.page];i<P::start[a.page+1];++i)
            if(check(P::option(i-P::start[a.page],a.page),P::functions[i]))return;
        return;
    }
    for(int i=0;i<4;++i)if(check(P::toolCategory(i),"@toolGroup"))return;
    static constexpr std::string_view keys[]={"@toolX","@toolEnter","@toolY","@toolResize","@toolSize","@toolHold"};
    for(int i=0;i<6;++i)if(check(P::adjust(i),keys[i]))return;
}
struct HoverHelp {
    loc::Phrase const* tip=nullptr;
    Rect anchor{};
    Clock::time_point since{};
    bool update(loc::Phrase const* next,Rect r,Clock::time_point now){
        if(tip!=next || r.x!=anchor.x || r.y!=anchor.y || r.w!=anchor.w || r.h!=anchor.h)
            *this={next,r,now};
        return tip && now-since>=std::chrono::milliseconds(260);
    }
};
struct Bubble {
    Rect box{};
    float scale=0;
    std::array<std::string_view,8> lines{};
    size_t count=0;
};
// Break on spaces where possible, otherwise on UTF-8 code point boundaries.
// Both the text and hit areas use the same scaled GUI coordinate space.
inline Bubble fitHelp(std::string_view s,Rect anchor,float w,float h,float k){
    Bubble b;
    b.scale=.92f*k;
    float pad=7*k,margin=3*k;
    float limit=std::min(258.f,(w-2*(margin+pad))/b.scale);
    float longest=0;
    while(!s.empty() && b.count<b.lines.size()){
        size_t pos=0,space=0;
        float width=0;
        while(pos<s.size()){
            auto c=uint8_t(s[pos]);
            size_t n=c<128?1:c<224?2:c<240?3:4;
            float unit=loc::width(s.substr(pos,n));
            if(c==' ')space=pos;
            if(pos && width+unit>limit)break;
            width+=unit;pos+=n;
        }
        if(pos<s.size() && space>pos/2)pos=space;
        auto part=s.substr(0,pos);
        b.lines[b.count++]=part;
        longest=std::max(longest,loc::width(part));
        s.remove_prefix(pos);
        while(s.starts_with(' '))s.remove_prefix(1);
    }
    auto& r=b.box;
    r.w=longest*b.scale+2*pad;
    r.h=(10+13*b.count)*k;
    r.x=std::clamp(anchor.x+anchor.w*.5f-r.w*.5f,margin,std::max(margin,w-r.w-margin));
    float below=anchor.y+anchor.h+4*k;
    r.y=below+r.h+margin<=h?below:anchor.y-r.h-4*k;
    r.y=std::clamp(r.y,margin,std::max(margin,h-margin-r.h));
    return b;
}
} // namespace peek::menu

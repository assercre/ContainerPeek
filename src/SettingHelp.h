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
#include "HudHelp30.inc"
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
    if(key=="保存" || key=="保存并完成" || key=="保存并退出")key="@save";
    if(key=="返回设置")key="@back";
    if(key=="返回" || key=="取消")key="@cancel";
    for(auto& t:hints)if(t.key==key)return &t;
    return nullptr;
}
// Use the same rectangles as input. A move from a glyph to the switch
// within one row must not restart the hover delay.
template<class Hit,class Map,class Offer>
inline void toolHelp(AdvancedPage const& a,Hit const& hit,Map const& map,Offer const& offer,bool compact=true){
    using P=AdvancedPage;
    auto check=[&](Rect area,std::string_view key){
        auto screen=map(area);
        if(!hit(screen))return false;
        offer(screen,tipFor(key));
        return true;
    };
    if(compact && check(P::toolsButton,"功能扩展"))return;
    if(a.tab==P::focusTab && check(P::focusCell(8),"@linkPreview"))return;
    if(a.tab==P::hsaTab){
        static constexpr char const* keys[]={"@hsa0","@hsa1","@hsa2","@hsa3","@hsa4","@hsa5","@hsa6","@hsa7","@hsa8","@hsa9"};
        for(int i=0;i<10;++i)if(check(P::focusCell(i),keys[i]))return;
        return;
    }
    if(a.tab==P::areaTab){
        static constexpr char const* keys[]={"容器库存","生物名称与数量","显示统计边界","地面掉落物"};
        for(int i=0;i<4;++i)if(check(P::focusCell(i),keys[i]))return;
        if(a.categorized){
            if(check(P::focusCell(5),"联动生物检测") || check({12,133,380,21},"统计速率单位"))return;
            for(int i=0;i<3;++i)if(check(P::surveyMode(i),i==2?"@areaCorners":"@areaSize"))return;
        }
        return;
    }
    if(a.tab==P::censusTab && a.categorized){
        static constexpr char const* keys[]={"水平半径","上下各几格","记录数量变化","其他生物"};
        for(int i=0;i<4;++i)if(check(P::focusCell(i),keys[i]))return;
        if(check(P::censusMode(0),"站位中心") || check(P::censusMode(1),"@censusCorners") ||
           check(P::censusMode(2),"自动识别") || check(P::focusCell(8),"每页行数") ||
           check(P::focusCell(9),"选择生物") || check({12,183,380,21},"到访速率"))return;
        check({152,30,240,21},"显示统计边界");return;
    }
    if(a.tab==P::appearanceTab){
        for(int i=0;i<6;++i)if(check(P::personalize(i),P::appearanceFields[i]))return;
        if(check(P::guideButton,"使用引导"))return;
        check(P::restoreLook,"恢复外观");return;
    }
    if(a.tab==P::villageTab){
        for(int i=0;i<int(std::size(village::help));++i){
            auto box=map(P::villageCell(i));
            if(hit(box)){offer(box,&village::help[i]);return;}
        }
        return;
    }

    if(a.tab==0 && (check(P::barsEntry,"血条详细设置") || check(P::mobInfoEntry,"生物信息")))return;
    if(compact && a.onGroup(7) && (check(P::barsShortcut,"血条详细设置") || check(P::mobInfoShortcut,"生物信息")))return;
    if(a.tab==P::barStyleTab || a.tab==P::mobInfoTab){
        if(compact && a.tab==P::barStyleTab && check(P::priorityEntry,"优先显示血量"))return;
        if(compact && a.tab==P::mobInfoTab && check(P::barChoice(7),"血条详细设置"))return;
        for(int i=0;i<8;++i)if(check(P::barChoice(i),a.tab==P::mobInfoTab?P::mobTitles[i]:P::barTitles[i]))return;
        if(a.tab==P::barStyleTab){
            if(check(P::tweak(4),"血条透明度"))return;
            for(int i=0;i<6;++i)if(check(P::barPaint(i),"血条颜色"))return;
        }
        return;
    }
    if(a.tab==P::barsTab){
        if(check(P::barsSwitch,"生物头顶血条") || check(P::avoidSwitch,"血条防重叠") ||
           check(P::injuredSwitch,"仅显示受伤生物"))return;
        if(!check(P::barStyleEntry,"分类与外观"))check(P::tweak(1),"血条上限");
        return;
    }
    if(a.tab==P::effectsTab && a.categorized){
        if(check(P::fxRules,"边框显示与透视") || check(P::fxColors,"颜色设置") ||
           check(P::fxSample,"颜色设置") || check(P::tracking,"村民连线") ||
           check(P::fxHeart,"嘎枝与嘎枝之心连线") || check(P::fxAnimation,"启用动画") ||
           check(P::fxCustom,"自定动画时间") || check(P::fxLayout,"分类布局"))return;
        if(check({205,111,187,20},"连线粗细") || check({12,111,187,20},"连线样式"))return;
        for(int i=0;i<3;++i)if(check(P::fxTime(i),"自定动画时间"))return;
        return;
    }
    if(a.tab==P::effectsTab){
        if(check(P::heartLink,"嘎枝与嘎枝之心连线") || check(P::tracking,"村民连线"))return;
        if(compact && (check(P::colorPage,"颜色设置") || check({210,61,187,20},"连线粗细")))return;
        check(P::animations,"启用动画");
    }
    if(a.tab==P::filesTab){
        if(a.dialogPending || a.overwrite>=0)return;
        if(check(P::exportFile,"导出") || check(P::importFile,"导入"))return;
        for(int i=0;i<4;++i)if(check(P::slot(i),"@profileSlot"))return;
        return;
    }
    if(a.tab==P::toolsTab){
        if(check(P::prev,"@toolPrev") || check(P::next,"@toolNext"))return;
        a.visible([&](int i,Rect r){check(r,P::functions[i]);});
        return;
    }
    if(a.tab!=P::tuneTab)return;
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
        // Keep CJK closing punctuation with the preceding glyph. Moving
        // the boundary left also keeps the measured line within the box.
        while(pos && pos<s.size()){
            size_t prev=pos-1;
            while(prev && (uint8_t(s[prev])&0xc0)==0x80)--prev;
            if(!prev)break;
            auto tail=s.substr(pos),last=s.substr(prev,pos-prev);
            bool closer=tail.starts_with("。") || tail.starts_with("，") || tail.starts_with("、") ||
                        tail.starts_with("！") || tail.starts_with("？") || tail.starts_with("：") ||
                        tail.starts_with("」") || tail.starts_with("）") || tail.starts_with("”");
            if(!closer && last!="「" && last!="（" && last!="“")break;
            pos=prev;
        }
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

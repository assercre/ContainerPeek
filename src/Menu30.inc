// Included within menu::Integration. All page coordinates are local to the
// 404 x 247 canvas. Child pages never retain user data or renderer pointers.
template<class Fill,class Label,class ButtonDraw,class RawLabel>
void drawPersonalization(Fill rect,Label label,ButtonDraw button,RawLabel raw,std::string& hint){
    using P=AdvancedPage;
    auto map=[&](Rect r){return geo.map(r);};
    auto const& l=draft.display;
    auto const& a=l.appearance;
    const unsigned ink=0xe9f4fa,soft=0xbacbd3;
    auto card=[&](Rect r,glyph::Icon icon){
        rect(map(r),still.hot(map(r),pointer)?0x415c66:0x212c35);
        optionGlyph(icon,map({r.x+6,r.y,9,r.h}),0xb5e7ca,rect);
    };
    if(advanced.tab==P::guideTab){
        constexpr char const* steps[]={"对准容器即可预览，无需打开","按住详情键查看物品，移开准星即可收起",
            "在预览对象中选择要显示的方块和生物","在功能扩展中搜索、收藏和恢复单项设置"};
        constexpr glyph::Icon icons[]={glyph::Sight,glyph::PointerTip,glyph::Box,glyph::Wrench};
        for(int i=0;i<4;++i){
            Rect r{12,61.f+i*29,380,24};card(r,icons[i]);
            label(map({34,r.y,352,r.h}),steps[i],ink,false,.94f);
        }
        button(map(P::guideDone),"知道了",true);
        hint="返回主面板后保存生效";return;
    }
    constexpr auto& fields=P::appearanceFields;
    constexpr glyph::Icon symbols[]={glyph::Layout,glyph::Tag,glyph::Drop,glyph::Grid,glyph::Frame,glyph::Plate};
    constexpr char const* themes[]={"跟随界面","松绿","高对比度"};
    constexpr char const* papers[]={"原版材质","暖白","雾蓝","浅绿"};
    constexpr char const* edges[]={"默认","深蓝","深绿","棕色","紫色","石墨"};
    for(int i=0;i<6;++i){
        auto r=P::personalize(i);card(r,symbols[i]);
        label(map({r.x+20,r.y,73,r.h}),fields[i],ink,false,.94f);
        if(i==3){
            button(map({r.x+96,r.y+1,89,r.h-2}),a.crisp?"开启":"关闭",a.crisp,.9f);continue;
        }
        button(map({r.x+96,r.y+1,20,r.h-2}),i<2?"-":"<");
        button(map({r.x+165,r.y+1,20,r.h-2}),i<2?"+":">");
        std::string value=i<2?std::to_string(i==0?a.scale:a.font)+"%":
            i==2?themes[a.theme]:i==4?edges[a.edge]:papers[a.surface];
        label(map({r.x+117,r.y,47,r.h}),value,0xc7f6c6,true,.90f);
    }
    rect(map({12,140,380,42}),a.rim());
    rect(map({13,141,378,40}),0xffffff);
    rect(map({14,142,376,38}),a.paper());
    optionGlyph(glyph::Box,map({22,142,13,38}),0x634330,rect);
    label(map({42,142,171,38}),"预览示例",0x27323c,false,a.fontFactor());
    raw(map({215,142,167,38}),"24 / 27    89%",0x244633,true,a.fontFactor());

    button(map(P::guideButton),"使用引导",!a.guided,.95f);
    button(map(P::restoreLook),"恢复外观",false,.95f);
    hint="滚轮调整，设置缩放以屏幕可用空间为限";
}
void clickPersonalization(Pointer p,int wheel){
    using P=AdvancedPage;
    auto& a=draft.display.appearance;
    if(advanced.tab==P::guideTab){
        if(!wheel && P::guideDone.hit(p)){
            requestClick();a.guided=true;advanced.tab=P::appearanceTab;
        }
        return;
    }
    if(!wheel){

        if(P::guideButton.hit(p)){requestClick();advanced.tab=P::guideTab;return;}
        if(P::restoreLook.hit(p)){
            requestClick();auto stars=a.starred;bool seen=a.guided;
            a={};a.starred=stars;a.guided=seen;return;
        }
    }
    for(int i=0;i<6;++i){
        auto r=P::personalize(i);
        if(!r.hit(p))continue;
        if(!wheel && i!=3 && (p.x<r.x+96 || (p.x>=r.x+116 && p.x<r.x+165)))return;
        int d=wheel?wheel:p.x<r.x+116?-1:1;
        requestClick(wheel!=0);
        switch(i){
        case 0:a.scale=std::clamp(a.scale+5*d,75,150);break;
        case 1:a.font=std::clamp(a.font+5*d,70,125);break;
        case 2:a.theme=(a.theme+3+d)%3;break;
        case 3:a.crisp=wheel?d>0:!a.crisp;break;
        case 4:a.edge=(a.edge+6+d)%6;break;
        case 5:a.surface=(a.surface+4+d)%4;break;
        }
        return;
    }
}

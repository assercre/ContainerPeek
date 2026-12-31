static constexpr Rect villageCell(int i){return AdvancedPage::villageCell(i);}
template<class Fill,class Label,class ButtonDraw,class RawLabel>
void drawVillageOptions(Fill rect,Label,ButtonDraw button,RawLabel raw,std::string& hint){
    auto const& l=draft.display;
    auto const& v=l.village;
    auto lang=l.language;
    auto phrase=[&](int i){return std::string(village::controls[i].get(lang));};
    auto map=[&](Rect r){return geo.map(r);};
    for(int i=0;i<=10;++i){
        auto r=villageCell(i);
        if(i==8){
            if(!advanced.categorized)raw(map(r),phrase(8)+"  "+Shortcut::unpack(l.actions.resident(0,l.pinKey)).name(),0xbdf3c2,true,.92f);
        }else if(i==3 || i==10){
            button(map(r),i==3?"边框与连线外观":"颜色设置",false,.93f);
        }else if(i==7){
            bool active=v.stationLimit>0;
            button(map(r),"",active,.93f);
            rect(map({r.x+5,r.y+8,50,3}),0x162e34);
            rect(map({r.x+5+46*v.stationLimit/64.f,r.y+5,4,9}),active?0xb5f4cb:0x9db7bf);
            raw(map({r.x+62,r.y,123,r.h}),village::control(i,v,lang),0xffffff,true,.9f);
        }else button(map(r),village::control(i,v,lang),v.on(i),.93f);
    }
    if(!advanced.categorized){
    raw(map(villageCell(11)),loc::text("连线开关键",lang)+"  "+Shortcut::unpack(l.villageKey).name(),0xbdf3c2,true,.92f);
    button(map(AdvancedPage::villageRules),"显示与透视",false,.96f);
    button(map(AdvancedPage::villageFocus),"框选与锁定",false,.92f);
    }
    if(!advanced.categorized)raw(map(AdvancedPage::villageKeys),loc::text("特殊锁定",lang)+"  "+Shortcut::unpack(l.actions.resident(0,l.pinKey)).name(),0xbdf3c2,true,.92f);
    hint=phrase(geo.map(villageCell(7)).hit(pointer)?18:19);
    if(!advanced.categorized && map(AdvancedPage::villageRules).hit(pointer))hint="透视只影响标记，不改变选取和读取";
    if(map(villageCell(8)).hit(pointer))hint=phrase(15);
    if(!advanced.categorized && map(AdvancedPage::villageKeys).hit(pointer)){
        auto key=[&](int i){return Shortcut::unpack(l.actions.resident(i,l.pinKey)).name();};
        hint=key(0)+" "+phrase(15)+"  "+key(1)+" "+phrase(16)+"  "+key(2)+" "+phrase(17);
    }
}
void clickVillageOptions(Pointer p,int wheel){
    if(advanced.categorized && (villageCell(11).hit(p) || p.y>=184))return;
    if(!wheel && AdvancedPage::villageRules.hit(p)){
        requestClick(false);advanced.rulesPage=0;advanced.rulesParent=AdvancedPage::villageTab;advanced.tab=AdvancedPage::rulesTab;return;
    }
    if(!wheel && AdvancedPage::villageFocus.hit(p)){
        requestClick(false);advanced.focusParent=AdvancedPage::villageTab;advanced.tab=AdvancedPage::focusTab;return;
    }
    for(int i=0;i<12;++i){
        auto r=villageCell(i);
        if(!r.hit(p))continue;
        if(wheel && i!=7)return;
        auto& l=draft.display;
        float x=p.x-r.x-3;
        if(i==8 || i==11)return;
        else if(i==10){advanced.colorParent=AdvancedPage::villageTab;advanced.tab=AdvancedPage::colorTab;}
        else if(i==3){advanced.sightParent=AdvancedPage::villageTab;advanced.tab=AdvancedPage::sightTab;}
        else if(i==7 && !wheel && x>=2 && x<=52)l.village.stationLimit=std::clamp(int(std::round((x-4)*64/46)),0,64);
        else l.village.change(i,wheel);
        requestClick(wheel!=0);
        still.invalidate();return;
    }
}

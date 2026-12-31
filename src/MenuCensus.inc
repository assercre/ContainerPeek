static auto const& censusList(int group=0){
    static const auto ids=[]{
        std::array<std::vector<size_t>,4> v;
        for(size_t i=0;i<types::count;++i)if(CensusOptions::selectable(i))
            v[1+types::all[i].group-types::Friendly].push_back(i);
        for(int k=1;k<=3;++k)v[0].insert(v[0].end(),v[k].begin(),v[k].end());
        return v;
    }();
    return ids[group];
}
static Rect censusGroup(int i){return {12.f+96*i,58,92,21};}
static Rect censusFooter(int i){return {12.f+77*i,185,72,20};}
static Rect censusStep(int i,bool plus){
    auto r=AdvancedPage::focusCell(i);
    return {r.x+(plus?165:91),r.y,22,r.h};
}
template<class Fill,class Label,class ButtonDraw,class Toggle>
void drawCensus(Fill rect,Label label,ButtonDraw button,Toggle toggle,std::string& hint){
    using P=AdvancedPage;
    auto const& o=draft.display.census;
    auto map=[&](Rect r){return geo.map(r);};
    if(advanced.tab==P::speciesTab){
        for(int k=0;k<4;++k)button(map(censusGroup(k)),k?types::groups[types::Friendly+k-1]:std::string_view("全部"),k==advanced.speciesGroup);
        auto& ids=censusList(advanced.speciesGroup);
        int pages=std::max(1,(int(ids.size())+7)/8);
        for(int i=0;i<8;++i){
            int at=advanced.speciesPage*8+i;
            if(at>=int(ids.size()))break;
            auto k=ids[at];
            toggle(P::focusCell(i+2),std::string(types::all[k].label),!o.excluded[k],glyph::People);
        }
        button(map(censusFooter(0)),"<");
        label(map(censusFooter(1)),std::to_string(advanced.speciesPage+1)+" / "+std::to_string(pages),0xf1f3f5,true,.95f);
        button(map(censusFooter(2)),">");
        button(map(censusFooter(3)),"全选");button(map(censusFooter(4)),"全不选");
        hint="按种类筛选表格，隐藏后保留本次记录";return;
    }
    constexpr char const* names[]={"水平半径","上下各几格","面板水平位置","面板垂直位置"};
    int values[]={o.radius,o.vertical,o.x,o.y};
    for(int i=0;i<(advanced.categorized?2:4);++i){
        auto r=P::focusCell(i);
        label(map({r.x+3,r.y,87,r.h}),names[i],0xe7f4ff,false,.91f);
        button(map(censusStep(i,false)),"-");button(map(censusStep(i,true)),"+");
        label(map({r.x+114,r.y,50,r.h}),std::to_string(values[i])+(i>=2?"%":""),0xbdf3c2,true,.96f);
    }
    toggle(P::focusCell(advanced.categorized?2:4),"记录数量变化",o.changes,glyph::People);
    if(!advanced.categorized)button(map(P::focusCell(5)),"选择生物");
    if(!advanced.categorized)label(map(P::focusCell(6)),loc::text("生物检测",draft.display.language)+"  "+keyCaption(15),0xbdf3c2,true,.95f);
    toggle(P::focusCell(advanced.categorized?3:7),"其他生物",o.other,glyph::People);
    auto span=std::to_string(o.radius*2+1);
    if(advanced.categorized){
        auto const& l=draft.display;
        bool frame=l.overlays.shown(OverlayKind::Survey,1,l.focus);
        if(!frame || o.mode==CensusOptions::corners)label(map({152,30,240,21}),frame?"黄框预选 · 绿框检测":"统计范围框已关闭",frame?0x93ebbe:0xffdb85,true,.92f);
        constexpr char const* modes[]={"站位中心","两点框选","自动识别"};
        constexpr char const* units[]={"每秒","每分钟","每小时"};
        for(int i=0;i<3;++i){
            button(map(P::censusMode(i)),modes[i],o.mode==i,.93f);
            button(map(P::censusUnit(i)),units[i],o.unit==i,.91f);
        }
        auto r=P::focusCell(8);
        label(map({r.x+3,r.y,87,r.h}),"每页行数",0xe7f4ff,false,.91f);
        button(map(censusStep(8,false)),"-");button(map(censusStep(8,true)),"+");
        label(map({r.x+114,r.y,50,r.h}),std::to_string(o.rows),0xbdf3c2,true,.96f);
        button(map(P::focusCell(9)),"选择生物",false,.96f);
        label(map(P::focusCell(10)),"到访速率",0x9dd5ff,false,.95f);
        hint=o.mode==CensusOptions::standing?"站在中心按检测键，走开后范围保持固定":
            o.mode==CensusOptions::corners?"依次对准两个方块，各按一次检测键":"对空固定站位，对准方块选两角";
        if(frame && o.mode!=CensusOptions::corners)
            label(map({152,30,240,21}),span+" × "+std::to_string(2*o.vertical+1)+" × "+span,0x93ebbe,true,.92f);
        return;
    }
    label(map({12,160,380,20}),span+" × "+std::to_string(2*o.vertical+1)+" × "+span,0xbdf3c2,true,1.f);
    label(map({12,185,380,20}),"以启动时的位置为中心，每秒统计一次",0xe7f4ff,true,.94f);
    hint="按一次开始检测，再按一次停止";
}
void clickCensus(Pointer p,int wheel){
    using P=AdvancedPage;
    auto& o=draft.display.census;
    auto& a=advanced;
    auto hit=[&](Rect r){if(!r.hit(p))return false;if(!wheel)requestClick();return true;};
    if(a.tab==P::speciesTab){
        if(!wheel)for(int k=0;k<4;++k)if(hit(censusGroup(k))){a.speciesGroup=k;a.speciesPage=0;return;}
        auto& ids=censusList(advanced.speciesGroup);
        int pages=std::max(1,(int(ids.size())+7)/8);
        if(wheel || hit(censusFooter(0)) || hit(censusFooter(2))){
            int d=wheel?(wheel>0?-1:1):censusFooter(0).hit(p)?-1:1;
            a.speciesPage=(a.speciesPage+pages+d)%pages;return;
        }
        if(hit(censusFooter(3)) || hit(censusFooter(4))){
            bool enable=censusFooter(3).hit(p);
            if(!a.speciesGroup)o.other=enable;
            for(auto i:ids)o.excluded.set(i,!enable);
            return;
        }
        for(int i=0;i<8;++i){
            int at=a.speciesPage*8+i;
            if(at<int(ids.size()) && hit(P::focusCell(i+2))){o.excluded.flip(ids[at]);return;}
        }
        return;
    }
    if(a.categorized){
        if(P::focusCell(8).hit(p)){
            int delta=wheel?(wheel>0?1:-1):hit(censusStep(8,false))?-1:hit(censusStep(8,true))?1:0;
            o.rows=std::clamp(o.rows+delta,1,CensusOptions::maxRows);return;
        }
        if(!wheel){
            for(int i=0;i<3;++i){
                if(hit(P::censusMode(i))){o.mode=i;return;}
                if(hit(P::censusUnit(i))){o.unit=i;return;}
            }
            if(hit(P::focusCell(9))){a.tab=P::speciesTab;a.speciesGroup=a.speciesPage=0;return;}
        }
    }
    int* fields[]={&o.radius,&o.vertical,&o.x,&o.y};
    int limits[]={32,16,100,100};
    for(int i=0;i<(a.categorized?2:4);++i)if(P::focusCell(i).hit(p)){
        int step=wheel?(wheel>0?1:-1):hit(censusStep(i,false))?-1:hit(censusStep(i,true))?1:0;
        *fields[i]=std::clamp(*fields[i]+step,i<2?1:0,limits[i]);return;
    }
    if(wheel)return;
    if(hit(P::focusCell(a.categorized?2:4)))o.changes=!o.changes;
    else if(!a.categorized && hit(P::focusCell(5)))a.tab=P::speciesTab;

    else if(hit(P::focusCell(a.categorized?3:7)))o.other=!o.other;
}

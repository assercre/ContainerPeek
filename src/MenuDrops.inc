// The registry is copied only on entry. Filter a cached list, never build
// thousands of widgets or resolve item translations in the render loop.
struct DropList {
    struct Row {std::string id,name,index;};
    std::vector<Row> rows;
    std::vector<size_t> hits;
    std::string query;
    int page=0,checked=0;
    bool selected=false;
    static constexpr int per=12;
    static constexpr Rect field{12,56,159,20},clear{172,56,19,20},only{195,56,69,20},
        all{268,56,60,20},none{332,56,60,20},prev{12,186,32,20},next{121,186,32,20},
        include{157,186,115,20},exclude{276,186,116,20};
    static constexpr Rect row(int i){return {12.f+193*(i%2),80.f+17*(i/2),187,16};}
    static std::string folded(std::string text){
        for(auto& c:text)if(c>='A' && c<='Z')c+=32;
        return text;
    }
    int pages()const{return std::max(1,(int(hits.size())+per-1)/per);}
    void turn(int delta){page=(page+delta+pages())%pages();}
    void refresh(drops::Filter const& filter){
        checked=0;hits.clear();
        auto term=folded(query);
        for(size_t i=0;i<rows.size();++i){
            bool on=filter.allows(rows[i].id);
            checked+=on;
            if((!selected || on) && rows[i].index.find(term)!=std::string::npos)hits.push_back(i);
        }
        page=std::min(page,pages()-1);
    }
    void open(Layout const& l){
        rows.clear();query.clear();page=0;selected=false;
        auto ids=drops::catalog.snapshot(l.dropFilter);
        auto label=drops::catalog.label;
        rows.reserve(ids.size());
        for(auto const& id:ids){
            std::string name=label?label(id,l.language,true):id;
            std::string full=id.find(':')==id.npos?"minecraft:"+id:id;
            auto index=full+" "+name;
            if(label && l.language!=loc::Lang::Chinese)index+=" "+label(id,loc::Lang::Chinese,true);
            if(label && l.language!=loc::Lang::English)index+=" "+label(id,loc::Lang::English,true);
            rows.push_back({id,std::move(name),folded(std::move(index))});
        }
        refresh(l.dropFilter);
    }
} dropList;
void clickDrops(Pointer p){
    using D=DropList;
    auto& d=dropList;auto& f=draft.display.dropFilter;
    auto hit=[&](Rect r){if(!r.hit(p))return false;requestClick();return true;};
    if(hit(D::prev))d.turn(-1);
    else if(hit(D::next))d.turn(1);
    else if(hit(D::clear)){d.query.clear();d.page=0;}
    else if(hit(D::only)){d.selected=!d.selected;d.page=0;}
    else if(hit(D::all) || hit(D::none)){
        f={};f.all=D::all.hit(p);d.selected=false;d.page=0;
    }else if(hit(D::include) || hit(D::exclude)){
        for(auto at:d.hits)f.set(d.rows[at].id,D::include.hit(p));
    }else for(int i=0;i<D::per && d.page*D::per+i<int(d.hits.size());++i){
        if(!hit(D::row(i)))continue;
        auto& id=d.rows[d.hits[d.page*D::per+i]].id;
        f.set(id,!f.allows(id));break;
    }
    d.refresh(f);still.invalidate();
}
void dropKey(int vk,int mods){
    auto& d=dropList;
    still.invalidate();
    if(vk==27 && d.query.empty()){backFromRuleJump();return;}
    if(vk==33 || vk==34){d.turn(vk==33?-1:1);return;}
    if(vk==13 && d.hits.size()==1){
        auto r=DropList::row(0);clickDrops({r.x+3,r.y+3});return;
    }
    AdvancedPage edit;edit.query=d.query;edit.typing=true;
    auto lang=draft.display.language;
    if((mods&1) && vk=='V')edit.search(pasteSearch(),lang);
    else if(vk==189 && mods==2)edit.search("_",lang);
    else if(vk==186 && mods==2)edit.search(":",lang);
    else if(vk==190 && !mods)edit.search(".",lang);
    else if(!mods || (mods==2 && vk>='A' && vk<='Z'))edit.editSearch(vk,lang);
    if(d.query!=edit.query){d.query=std::move(edit.query);d.page=0;d.refresh(draft.display.dropFilter);}
}
template<class Fill,class Label,class ButtonDraw,class Raw>
void drawDrops(Fill rect,Label label,ButtonDraw button,Raw raw,std::string& hint){
    using D=DropList;
    auto const& d=dropList;
    auto const& l=draft.display;
    auto map=[&](Rect r){return geo.map(r);};
    raw(map({187,30,205,21}),loc::text("已选",l.language)+" "+std::to_string(d.checked)+" / "+std::to_string(d.rows.size())+
        "    "+loc::text("结果",l.language)+" "+std::to_string(d.hits.size()),0xbff5d0,true,.93f);
    rect(map(D::field),0x1d3039);
    rect(map({12,75,159,1}),0x8bdabd);
    if(d.query.empty())label(map({16,56,151,20}),"名称 / ID · Ctrl+V",0xc9d8df,false,.9f);
    else raw(map({16,56,151,20}),d.query,0xffffff,false,.9f);
    button(map(D::clear),"x");button(map(D::only),"仅看已选",d.selected,.9f);
    button(map(D::all),"全选");button(map(D::none),"全不选");
    hint=l.focus.areaDrops?"仅筛选地面掉落物，保留容器库存":"请在范围统计开启地面掉落物";
    if(d.hits.empty())label(map({12,108,380,40}),"没有匹配的物品",0xbac7d4,true);
    for(int i=0;i<D::per && d.page*D::per+i<int(d.hits.size());++i){
        auto const& row=d.rows[d.hits[d.page*D::per+i]];
        auto r=D::row(i);
        bool on=l.dropFilter.allows(row.id),hot=still.hot(map(r),pointer);
        rect(map(r),hot?0x475a65:on?0x354640:0x36393e);
        rect(map({r.x+4,r.y+3,10,10}),0x151d22);
        rect(map({r.x+5,r.y+4,8,8}),on?0x508538:0x535960);
        if(on){
            rect(map({r.x+6,r.y+7,2,2}),0xe1ffda);rect(map({r.x+8,r.y+9,2,2}),0xe1ffda);
            rect(map({r.x+10,r.y+5,2,4}),0xe1ffda);
        }
        bool translated=row.name!=row.id;
        raw(map({r.x+18,r.y,translated?76.f:165.f,16}),row.name,on?0xe0ffdc:0xd1d5da,false,.88f);
        if(translated)raw(map({r.x+96,r.y,87,16}),row.id,0xb4c9cc,false,.75f);
        if(hot)hint=row.name+"   "+(row.id.find(':')==row.id.npos?"minecraft:":"")+row.id;
    }
    button(map(D::prev),"<");button(map(D::next),">");
    raw(map({45,186,75,20}),std::to_string(d.page+1)+" / "+std::to_string(d.pages()),0xf0f2f4,true,.9f);
    button(map(D::include),"勾选搜索结果",false,.92f);
    button(map(D::exclude),"取消勾选结果",false,.92f);
}

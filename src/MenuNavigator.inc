// Included inside menu::Integration. Index and favorites store identifiers only.
// Build the index on user input, never in the steady-state render loop.
struct Navigator {
    static constexpr Rect entry{12,4,58,19},field{12,57,171,19},clear{184,57,17,19};
    static constexpr Rect previous{12,195,24,17},next{88,195,24,17},undo{118,195,121,17},restore{245,195,147,17};
    static constexpr Rect category(int i){return {205.f+63*i,57,61,19};}
    static constexpr Rect row(int i){return {12,79.f+i*19,380,17};}
    static constexpr Rect star(int i){return {12,row(i).y,23,17};}
    static constexpr Rect diffPrev{29,158,24,23},diffNext{351,158,24,23};
    struct Item {
        std::string name,group,aliases;
        int tab,index;
        Rect target;
        std::string id()const{return std::to_string(tab)+"/"+name;}
    };
    std::vector<Item> items;
    std::vector<int> hits;
    std::vector<std::string> recent,stars,diff;
    std::filesystem::path file;
    std::string original;
    bool writable=false,dirty=false;
    int page=0,mode=0,from=0,marked=-1,diffPage=0;
    std::string query;
    struct Change {Draft draft;Shortcut binding;};
    std::vector<Change> changes;
    unsigned editDepth=0,revision=0;
    void push(Change const& before){
        if(changes.size()==16)changes.erase(changes.begin());
        changes.push_back(before);
    }
    void build(){
        using P=AdvancedPage;
        if(!items.empty())return;
        auto add=[&](int tab,std::string_view group,std::string_view name,std::string_view aliases="",Rect at={},int i=-1){
            items.push_back({std::string(name),std::string(group),std::string(aliases),tab,i,at});
        };

        add(P::keyTab,"容器预览","统一按键设置","绑定 快捷键 anjian kuaijiejian key bindings 按键冲突 chongtu tab lamium modmenube");

        add(P::focusTab,"高级内容","框选与锁定","边框 固定 锁定 kuangxuan suoding");
        add(P::areaTab,"范围统计","掉落物筛选","diaoluowu shaixuan drops filter",P::dropEntry);
        add(P::areaTab,"高级内容","范围统计","区域 产量 速度 fangwei tongji shengchan");
        add(P::hsaTab,"高级内容","结构生成点 HSA","hsa 建筑 生成位置 jiegou shengchengdian");
        add(P::barsTab,"高级内容","血条详细设置","生命值 血量 头顶 xuetiao xueliang hp");
        add(P::barStyleTab,"血条详细设置","分类与外观","血条颜色 透明度 xuetiao");
        add(P::mobInfoTab,"预览内容","生物信息","shengwu");
        add(P::villageTab,"高级内容","边框设置","村庄设置 村民 cunzhuang cunmin biankuang");
        add(P::rulesTab,"连线与动画","边框显示与透视","透视 遮挡 穿墙 锁定 toushi");
        add(P::sightTab,"边框设置","边框与连线外观","透明度 距离 描边 粗细 线宽 线型 样式 lianxian cubi miaobian juli");
        for(int i=0;i<int(OverlayRules::count);++i)
            add(P::rulesTab,"边框显示与透视",P::ruleNames[i],i==int(OverlayKind::Dust)?"红石路线引导 红石粉 中继器 比较器 分段 延迟 未锁定 锁定 透视 toushi hongshi redstone":"未锁定 锁定 透视 toushi",Rect{12,P::ruleCell(P::ruleRow(i),0).y,140,14},i);
        constexpr char const* sight[]={"边框不透明度","边框距离（格）","连线不透明度","连线距离（格）"};
        for(int i=0;i<4;++i)add(P::sightTab,"边框与连线外观",sight[i],"miaobian juli",sightAdjust(i));
        add(P::effectsTab,"连线与动画","连线样式","实线 双线 虚线 lianxian",P::fxStyle(0));
        add(P::effectsTab,"连线与动画","连线粗细","最细 档位 线宽 cuxi",P::fxStroke(0));
        add(P::effectsTab,"连线与动画","村民连线","cunmin",P::tracking);
        add(P::effectsTab,"连线与动画","嘎枝与嘎枝之心连线","树心 嘎吱 gazi gazhi",P::fxHeart);
        add(P::effectsTab,"连线与动画","启用动画","donghua",P::fxAnimation);
        add(P::colorTab,"连线与动画","颜色设置","线条 床位 村长 嘎枝 农田 作物 成熟 小麦 漏斗 范围 HSA yanse color");
        add(P::flightTab,"兼容其他","灵魂出窍","自由镜头 摄像机 Lamium 飞行速度 jingshi jingtou feixing");
        add(P::hudTab,"灵魂出窍","镜头显示","方块描边 距离 独立布局 jingtou miaobian");
        add(P::playbackTab,"兼容其他","Playback","录制 录像 回放 容器 时间轴 记录 luzhi luxiang huifang");
        add(P::playbackTab,"Playback","录制容器与生物信息","录像 容器 luzhi",P::focusCell(0));
        add(P::playbackTab,"Playback","回放时显示预览","录像 huifang",P::focusCell(1));
        add(P::filesTab,"容器预览","预设与文件","设置卡 保存 导入 导出 改名 覆盖 yushe daoru daochu");
        add(P::appearanceTab,"预览内容","外观","主题 字号 缩放 waiguan");
        add(P::guideTab,"外观","使用引导","帮助 shiyong bangzhu");
        add(P::effectsTab,"容器预览","连线与动画","边框与连线 动效 donghua lianxian");
        add(P::tuneTab,"连线与动画","布局与动画微调","位置 大小 时长 buju donghua");
        add(P::diagnosticsTab,"容器预览","诊断与帮助","性能 耗时 安全启动 反馈 更新 zhenduan xingneng");
        add(-1,"预览内容","预览对象","方块 生物 物品 类型 预览过滤 yulan duixiang");
        add(-2,"容器预览","容器预览","首页 标题 进度 shouye");
        add(-4,"容器预览","位置与布局","微调 水平 垂直 大小 对齐 灵魂出窍 偏移 weizhi buju");
        add(-10,"位置与布局","调整布局","一起移动 拖动 容器 生物检测 距离 调整位置 buju hud");
        add(-8,"位置与布局","容器预览面板位置","容器监测 面板位置 weizhi chest");
        add(-9,"位置与布局","灵魂出窍布局","镜头 面板位置 预览框位置 灵魂出窍距离提示 拖动 距离位置 juli weizhi camera");
        add(-5,"容器预览","预览内容","透明度 标题 进度 yulan neirong");
        add(-3,"预览内容","背景颜色","beijing yanse");
        constexpr auto& look=P::appearanceFields;
        for(int i=0;i<6;++i)add(P::appearanceTab,"外观",look[i],"waiguan",P::personalize(i));
        constexpr char const* modes[]={"原版格子","隐藏空格","物品统计"};
        for(int i=0;i<3;++i)add(-4,"位置与布局",modes[i],"箱子 存储 xiangzi");
        constexpr char const* aim[]={"对准时框选","锁定时框选","特殊锁定","隐藏原版方块框","漏斗物品流向","固定村庄信息","标出成熟作物","只看同种作物"};
        add(P::focusTab,"框选与锁定","特殊锁定同步固定预览","联动 锁定 suoding",P::focusCell(8));
        for(int i=0;i<8;++i)add(P::focusTab,"框选与锁定",aim[i],"suoding",P::focusCell(i));
        constexpr char const* area[]={"容器库存","生物名称与数量","显示统计边界","地面掉落物"};
        add(P::censusTab,"高级内容","生物检测","生物变化 检测范围 shengwu");
        add(P::speciesTab,"生物检测","选择生物","种类 过滤 友好 敌对 中立 guolv");
        add(P::censusTab,"生物检测","站位中心","固定 脚下 半径 框选 范围",P::censusMode(0));
        add(P::censusTab,"生物检测","两点框选","角 范围",P::censusMode(1));
        add(P::censusTab,"生物检测","到访速率","每秒 每分钟 每小时 产率 刷怪",P::focusCell(10));
        add(P::censusTab,"生物检测","每页行数","生物种类 表格",P::focusCell(8));
        for(int i=0;i<4;++i)add(P::areaTab,"范围统计",area[i],i?"shengwu":"生产速度 产量 kucun",P::focusCell(i));
        add(P::areaTab,"范围统计","两点框选","范围 选区",P::surveyMode(2));
        add(P::areaTab,"范围统计","联动生物检测","共享 选区",P::focusCell(5));
        add(P::areaTab,"范围统计","统计速率单位","每秒 每分 每小时 累计",P::focusCell(6));
        constexpr char const* points[]={"显示 HSA 生成点","显示结构边界","显示坐标列表","缩小到 3×3 区块","女巫小屋","掠夺者前哨站","海底神殿","下界要塞","未识别结构","高亮西北角"};
        for(int i=0;i<10;++i)add(P::hsaTab,"结构生成点 HSA",points[i],"hsa",P::focusCell(i));
        for(int i=0;i<keyCount;++i)add(P::keyTab,"统一按键设置",keyNames[i],"anjian key",P::keyCell(i));
        for(int i=0;i<8;++i){
            add(P::barStyleTab,"血条详细设置",P::barTitles[i],"xuetiao",P::barChoice(i));
            if(i<7)add(P::mobInfoTab,"生物信息",P::mobTitles[i],"shengwu",P::barChoice(i));
        }
        add(-6,"兼容其他","Lamium 血量协调","优先显示血量 生命协调 lamium xueliang");
        add(-11,"位置与布局","范围统计面板位置","统计 库存 掉落 位置 weizhi survey");
        add(-12,"位置与布局","特殊锁定提示条位置","提示条 漏斗 路线 位置 weizhi lock");
        add(-7,"位置与布局","生物检测面板位置","生物监测 面板位置 weizhi census");
        add(P::barsTab,"血条详细设置","仅显示受伤生物","shoushang",P::injuredSwitch);
        add(P::barsTab,"血条详细设置","血条防重叠","遮挡 chongdie",P::avoidSwitch);
        constexpr char const* barModes[]={"头顶优先","仅头顶","两处显示"};
        for(int i=0;i<3;++i)add(P::barsTab,"血条详细设置",barModes[i],"lamium",P::displayMode(i));
        constexpr char const* metrics[]={"血条距离","血条上限","血条大小","提醒阈值","血条透明度"};
        for(int i:{0,1,2,4})add(i==4?P::barStyleTab:P::barsTab,"血条详细设置",metrics[i],"xuetiao",P::tweak(i));
        for(int i=0;i<10;++i)if(i!=3 && i!=8)add(P::villageTab,"边框设置",village::controls[i].zh,
            i==9?"本地备注 beizhu note":i==6?"刷铁机 shuatieji":"村庄 村民 cunmin",P::villageCell(i));
        for(int i=0;i<int(P::toolIds.size());++i)add(P::toolsTab,"功能扩展",P::functions[i],"",{},i);
    }
    void open(std::filesystem::path const& config){
        if(config.empty())return;
        auto path=config.parent_path()/"preview-navigation.json";
        if(file==path)return;
        file=path;original.clear();recent.clear();stars.clear();dirty=writable=false;
        if(!configBackup::read(file,original,configBackup::mainLimit,true))return;
        if(!original.empty()){
            auto data=nlohmann::json::parse(original,nullptr,false);
            if(!data.is_object() || !data.contains("format") || data["format"]!="ContainerPeek.navigation/1")return;
            auto read=[&](char const* key,auto& list,size_t cap){
                auto i=data.find(key);
                if(i==data.end() || !i->is_array())return;
                for(auto& name:*i)if(name.is_string() && list.size()<cap && name.get_ref<std::string const&>().size()<=96)
                    list.push_back(name.get<std::string>());
            };
            read("recent",recent,16);read("stars",stars,128);
        }
        writable=true;
    }
    void save(){
        if(!dirty || !writable)return;
        auto s=nlohmann::json{{"format","ContainerPeek.navigation/1"},{"recent",recent},{"stars",stars}}.dump()+"\n";
        if(configBackup::replace(file,s,original)){original=std::move(s);dirty=false;}
    }
    void touch(Item const& item){
        auto key=item.id();
        if(!recent.empty() && recent.front()==key)return;
        std::erase(recent,key);
        recent.insert(recent.begin(),std::move(key));
        if(recent.size()>16)recent.pop_back();
        dirty=true;
    }
    bool starred(Item const& item,Layout const& l)const{
        if(item.tab==AdvancedPage::toolsTab)return l.appearance.favorite(AdvancedPage::toolIds[item.index]);
        return std::find(stars.begin(),stars.end(),item.id())!=stars.end();
    }
    void filter(Layout const& l){
        hits.clear();page=0;
        auto lang=l.language;
        AdvancedPage extensions;
        if(!query.empty())extensions.search(query,lang);
        auto match=[&](int i){
            auto const& entry=items[i];
            if(mode==1 && !starred(entry,l))return;
            if(query.empty()){hits.push_back(i);return;}
            if(entry.tab==AdvancedPage::toolsTab){
                auto start=extensions.results.begin(),end=start+extensions.matches;
                if(std::find(start,end,entry.index)!=end){hits.push_back(i);return;}
            }
            auto has=[&](std::string_view key,std::string_view term){
                return loc::contains(key,term) || loc::contains(loc::word(key,lang),term) ||
                       loc::contains(loc::word(key,loc::Lang::English),term);
            };
            for(std::string_view q=query;!q.empty();){
                auto split=q.find(' ');auto token=q.substr(0,split);
                if(!token.empty() && !has(entry.name,token) && !has(entry.group,token) && !loc::contains(entry.aliases,token))return;
                if(split==std::string_view::npos)break;
                q.remove_prefix(split+1);
            }
            hits.push_back(i);
        };
        if(mode==2){
            for(auto const& id:recent)for(int i=0;i<int(items.size());++i)if(items[i].id()==id){match(i);break;}
        }else for(int i=0;i<int(items.size());++i)match(i);
    }
    int pages()const{return std::max(1,(int(hits.size())+5)/6);}
    void turn(int dir){page=(page+pages()+dir)%pages();}
} nav;

// A drag is one edit. Never serialize or copy a draft during idle frames.
struct DraftEdit {
    Integration& host;
    unsigned revision;
    std::optional<Navigator::Change> before;
    DraftEdit(Integration& h,bool record=true):host(h),revision(h.nav.revision){
        if(!h.nav.editDepth++ && record && h.opened && !h.inEditor)
            before.emplace(Navigator::Change{h.draft,h.binding});
    }
    ~DraftEdit(){
        --host.nav.editDepth;
        if(!before || revision!=host.nav.revision)return;
        if(before->binding.packed()!=host.binding.packed() ||
           before->draft!=host.draft)host.nav.push(*before);
    }
};
void undoDraft(){
    if(nav.changes.empty()){advanced.message="暂无可撤销的操作";return;}
    ++nav.revision;
    draft=nav.changes.back().draft;binding=nav.changes.back().binding;
    nav.changes.pop_back();
    advanced.history.clear();advanced.ruleUndo.reset();advanced.selectedSlot=-1;
    advanced.message="已撤销上次设置修改";
    if(advanced.tab==AdvancedPage::dropTab)dropList.refresh(draft.display.dropFilter);
    if(advanced.tab==AdvancedPage::navigatorTab)nav.filter(draft.display);
    still.invalidate();
}
void restoreLastSave(){
    // Load the backup into the draft only. Saving remains an explicit action.
    auto path=reader.file;path+=".bak";
    std::string bytes;
    if(!configBackup::read(path,bytes)){advanced.message="暂无可恢复的保存记录";return;}
    auto doc=nlohmann::json::parse(bytes,nullptr,false,true);
    if(!doc.is_object() || !doc.contains("enabled") || !doc["enabled"].is_boolean()){
        advanced.message="无法读取上次保存";return;
    }
    Settings prior;prior.apply(doc);
    draft={prior.layout,prior.inspectKey};binding={prior.toggleKey,prior.toggleModifiers};
    profileApplied();nav.filter(draft.display);
}
void openNav(){
    using P=AdvancedPage;
    if(advanced.tab!=P::navigatorTab)nav.from=advanced.tab;
    nav.open(reader.file);nav.build();
    nav.query.clear();nav.mode=0;nav.marked=-1;
    advanced.resetSlots();advanced.endSearch();advanced.tab=P::navigatorTab;
    nav.filter(draft.display);
}
void visitNav(int key){
    using P=AdvancedPage;
    auto const& item=nav.items[key];
    nav.touch(item);nav.marked=key;
    auto& a=advanced;
    a.endSearch();a.resetSlots();
    a.tab=item.tab;
    if(a.tab<0){
        a.active=false;a.tab=0;
        if(homePage>=0 && (item.tab==-1 || item.tab==-3))homePage=2;
        if(item.tab==-1)objects.open(draft.display);
        if(item.tab==-3)picker.start(draft.display);
        if(item.tab==-10){
            homePage=1;placement=Placement::Choose;
            beforeArrange=Navigator::Change{draft,binding};
            beginArrange();
        }
        if(item.tab==-4 || item.tab==-5 || item.tab==-7){
            homePage=item.tab==-5?2:1;
            placement=item.tab==-7?Placement::Census:Placement::Choose;
        }
        if(item.tab==-6)homePage=6;
        if(item.tab==-11 || item.tab==-12){homePage=1;placement=item.tab==-11?Placement::Survey:Placement::Lock;}
        if(item.tab==-8 || item.tab==-9){homePage=1;placement=item.tab==-8?Placement::Preview:Placement::Camera;}
        if(item.tab==-2 && homePage>=0)homePage=0;
        return;
    }
    if(a.tab==P::filesTab){
        a.selectedSlot=-1;
        a.slotsReady=files.open(reader.file);
        if(!a.slotsReady)a.message="无法读取设置卡";
    }
    if(homePage>=0){
        homeTarget=a.tab;
        // Match the category breadcrumb and Back action to the same route as a direct click.
        homePage=0;placement=Placement::Choose;
        for(int group=2;group<=categoryCount;++group)for(int i=0;i<homeSlots;++i){
            auto dest=routeHome(group,i);
            if(dest.name && dest.page==a.tab)homePage=group;
        }
        if(a.tab==P::speciesTab){homePage=4;homeTarget=P::censusTab;}
        if(a.tab==P::guideTab)homePage=2;
        if(a.tab==P::sightTab){homePage=4;homeTarget=P::villageTab;}
        if(a.tab==P::colorTab || a.tab==P::rulesTab || a.tab==P::tuneTab)homeTarget=P::effectsTab;
        if(a.tab==P::barStyleTab)homePage=4;
        if(a.tab==P::hudTab)homePage=6;
        if(a.page>=a.groupCount())a.page=0;
    }
    if(a.tab==P::toolsTab){
        a.query=item.name;a.results[0]=item.index;a.matches=1;
    }
    if(a.tab==P::rulesTab){a.rulesPage=item.index<0?0:P::ruleGroup(item.index);a.rulesParent=homePage>=0?P::effectsTab:P::villageTab;}
    a.keyParent=a.mobParent=a.focusParent=a.hsaParent=a.areaParent=0;
    a.colorParent=P::effectsTab;
    a.tuneParent=P::effectsTab;a.sightParent=P::villageTab;a.playbackParent=P::flightTab;a.flightParent=-1;
}
void recordNav(Pointer p){
    using P=AdvancedPage;
    nav.marked=-1;
    if(advanced.tab==P::navigatorTab || advanced.overwrite>=0)return;
    int tool=-1;
    if(advanced.tab==P::toolsTab)advanced.visible([&](int i,Rect r){if(r.hit(p))tool=i;});
    if(tool<0 && !(p.y>=55 && p.y<214))return;
    nav.build();
    for(auto const& it:nav.items){
        if(it.tab!=advanced.tab)continue;
        if(it.tab==P::rulesTab && it.index>=0 && P::ruleGroup(it.index)!=advanced.rulesPage)continue;
        if(tool>=0?it.index==tool:it.target.w>0 && (it.target.hit(p) ||
            (it.tab==P::rulesTab && p.y>=it.target.y && p.y<it.target.y+it.target.h))){
            nav.open(reader.file);nav.touch(it);return;
        }
    }
}
void navClick(Pointer p){
    using N=Navigator;
    if(N::clear.hit(p)){nav.query.clear();nav.filter(draft.display);return;}
    if(N::previous.hit(p)){nav.turn(-1);return;}
    if(N::next.hit(p)){nav.turn(1);return;}
    if(N::undo.hit(p)){undoDraft();return;}
    if(N::restore.hit(p)){restoreLastSave();return;}
    for(int i=0;i<3;++i)if(N::category(i).hit(p)){
        nav.mode=i;nav.filter(draft.display);return;
    }
    for(int i=0;i<6;++i)if(N::row(i).hit(p)){
        int slot=nav.page*6+i;
        if(slot>=int(nav.hits.size()))return;
        int key=nav.hits[slot];
        if(!N::star(i).hit(p)){visitNav(key);return;}
        auto const& item=nav.items[key];
        if(item.tab==AdvancedPage::toolsTab){
            draft.display.appearance.starred^=MenuAppearance::star(AdvancedPage::toolIds[item.index]);
        }else{
            auto id=item.id();
            if(!std::erase(nav.stars,id))nav.stars.push_back(id);
            nav.dirty=true;
        }
        int page=nav.page;
        nav.filter(draft.display);nav.page=std::min(page,nav.pages()-1);return;
    }
}
void navKey(int vk,int mods){
    if(vk==27){
        if(!nav.query.empty()){nav.query.clear();nav.filter(draft.display);}
        else if(!returnHome())advanced.tab=nav.from;
        return;
    }
    if(vk==33 || vk==34){nav.turn(vk==33?-1:1);return;}
    if(vk==13){if(!nav.hits.empty())visitNav(nav.hits[nav.page*6]);return;}
    // Reuse the extension editor's UTF-8 and paste limits; do not retain searches on disk.
    AdvancedPage edit;
    edit.query=nav.query;edit.typing=true;
    if((mods&1) && vk=='V')edit.search(pasteSearch(),draft.display.language);
    else if(!mods)edit.editSearch(vk,draft.display.language);
    if(edit.query!=nav.query){nav.query=std::move(edit.query);nav.filter(draft.display);}
}
template<class Fill,class Label,class ButtonDraw,class Raw>
void drawNav(Fill rect,Label label,ButtonDraw button,Raw raw,std::string& hint){
    using N=Navigator;
    auto map=[&](Rect r){return geo.map(r);};
    constexpr char const* tabs[]={"全部","收藏","最近使用"};
    for(int i=0;i<3;++i)button(map(N::category(i)),tabs[i],i==nav.mode,.88f);
    rect(map(N::field),0x24443f);
    if(nav.query.empty())label(map({16,57,163,19}),"拼音 / Ctrl+V",0xbececb,false,.9f);
    else raw(map({16,57,163,19}),nav.query,0xffffff,false,.92f);
    button(map(N::clear),"x");
    for(int i=0;i<6 && nav.page*6+i<int(nav.hits.size());++i){
        auto const& item=nav.items[nav.hits[nav.page*6+i]];
        auto r=N::row(i);
        bool selected=nav.starred(item,draft.display);
        rect(map(r),still.hot(map(r),pointer)?0x445f69:(i%2?0x27333d:0x202c35));
        ObjectPage::drawStar(N::star(i),selected,[&](Rect box){rect(map(box),selected?0xffdb83:0x97b0ba);});
        label(map({39,r.y,210,r.h}),item.name,0xffffff,false,.9f);
        label(map({252,r.y,135,r.h}),item.group,0xb0cec0,false,.86f);
    }
    if(nav.hits.empty())label(map({12,109,380,27}),"暂无匹配项",0xbacdcd);
    button(map(N::previous),"<");button(map(N::next),">");
    label(map({38,195,49,17}),std::to_string(nav.page+1)+" / "+std::to_string(nav.pages()),0xe0e5e7);
    button(map(N::undo),"撤销上次修改",!nav.changes.empty(),.88f);
    button(map(N::restore),"载入上次保存前的配置",false,.86f);
    hint=advanced.message.empty()?"星标收藏，点击定位，回车打开首项":advanced.message;
}

void prepareDiff(int slot){
    nav.diff.clear();nav.diffPage=0;
    auto old=draft;auto keys=binding;
    if(!files.load(slot,old,keys)){nav.diff.emplace_back("无法读取设置卡");return;}
    auto lang=draft.display.language;
    auto value=[&](nlohmann::json const& v)->std::string{
        if(v.is_boolean())return loc::text(v.get<bool>()?"开启":"关闭",lang);
        if(v.is_null())return loc::text("默认",lang);
        if(v.is_array() || v.is_object())return std::to_string(v.size());
        return v.dump();
    };
    auto add=[&](std::string_view name,auto const& a,auto const& b){
        if(a!=b)nav.diff.push_back(loc::text(name,lang)+"   "+value(a)+"  →  "+value(b));
    };
    for(int i=0;i<int(AdvancedPage::toolIds.size());++i){
        auto id=AdvancedPage::toolIds[i];
        add(AdvancedPage::functions[i],old.display.tools.on(id),draft.display.tools.on(id));
    }
    // Show names and effective bindings rather than JSON masks or virtual key codes.
    auto bindings=[&](Draft const& state,Shortcut toggle,int i){
        auto const& layout=state.display;
        if(i==0)return toggle;
        if(i==1)return Shortcut{state.key};
        if(i==2)return Shortcut{layout.pinKey};
        if(i==3)return Shortcut{layout.villageKey};
        if(i==4)return Shortcut{layout.flightKey};
        if(i<9)return Shortcut{layout.actions.detail[actionOrder[i-5]],detailChord(i,layout.actions.directRoute)?modBit(state.key):0};
        if(i==15)return Shortcut::unpack(layout.census.key);
        if(i==16)return Shortcut::unpack(layout.resetStatsKey);
        if(i==17)return Shortcut::unpack(layout.itemStatsKey);
        if(i==18)return Shortcut::unpack(layout.mobStatsKey);
        if(i==19)return Shortcut::unpack(layout.hsaKey);
        return Shortcut::unpack(layout.actions.resident(i-9,layout.pinKey));
    };
    for(int i=0;i<keyCount;++i){
        auto before=bindings(old,keys,i),after=bindings(draft,binding,i);
        if(before.packed()!=after.packed())
            nav.diff.push_back(loc::text(keyNames[i],lang)+"   "+before.name()+"  →  "+after.name());
    }
    constexpr char const* cols[]={"指向时显示","锁定时显示","允许透视"};
    for(unsigned i=0;i<OverlayRules::count;++i)for(int col=0;col<3;++col){
        if(i==unsigned(OverlayKind::Survey) && !col)continue;
        add(std::string(AdvancedPage::ruleNames[i])+" · "+cols[col],
            old.display.overlays.get(OverlayKind(i),col),draft.display.overlays.get(OverlayKind(i),col));
    }
    auto const& prior=old.display.tools;
    auto const& current=draft.display.tools;
    for(int i=0;i<8;++i){
        int bit=1<<(i%4);
        add(AdvancedPage::barTitles[i],bool((i<4?prior.barGroups:prior.barFeatures)&bit),
            bool((i<4?current.barGroups:current.barFeatures)&bit));
    }
    for(int i=0;i<5;++i)add(AdvancedPage::mobTitles[i],bool(prior.mobInfo&(1<<i)),bool(current.mobInfo&(1<<i)));
    auto show=[&](std::string_view label,std::string const& before,std::string const& after){
        if(before!=after)nav.diff.push_back(loc::text(label,lang)+"   "+before+"  →  "+after);
    };
    auto line=[&](int i){return std::string(village::controls[10+std::clamp(i,0,2)].get(lang));};
    show("连线样式",line(old.display.village.style),line(draft.display.village.style));
    auto mode=[&](int i){return loc::text(i==1?"仅头顶":i==2?"两处显示":"头顶优先",lang);};
    auto tint=[&](int i){
        constexpr char const* names[]={"红色","绿色","蓝色","紫色","橙色","随血量"};
        return loc::text(names[std::clamp(i,0,5)],lang);
    };
    show("血条显示",mode(prior.barMode),mode(current.barMode));
    show("血条颜色",tint(prior.barTint),tint(current.barTint));
    add("血条上限",prior.barLimit,current.barLimit);
    add("血条防重叠",prior.barAvoid,current.barAvoid);
    add("仅显示受伤生物",prior.barInjuredOnly,current.barInjuredOnly);
    auto percent=[](int n){return std::to_string(n)+"%";};
    show("血条大小",percent(prior.barScale),percent(current.barScale));
    show("血条透明度",percent(prior.barOpacity),percent(current.barOpacity));
    show("提醒阈值",percent(prior.fullPercent),percent(current.fullPercent));
    add("血条距离",prior.barRange,current.barRange);
    nlohmann::json a,b;
    Settings::writeValues(a,old.display,old.key,keys.key,keys.mods);
    Settings::writeValues(b,draft.display,draft.key,binding.key,binding.mods);
    // Normalize sparse profile fields so a first change does not list the untouched defaults.
    auto writeFull=[](nlohmann::json& doc,Layout const& l){
        auto const& style=l.appearance;
        doc["appearance"]={{"scale",style.scale},{"font",style.font},{"theme",style.theme},{"edge",style.edge},
            {"surface",style.surface},{"crisp",style.crisp},{"guided",style.guided},{"starred",style.starred}};
        for(auto k:{"overlayRules","villageStyle","pinKey","toggleKey","toggleModifiers","inspectKey","flightKey","villageKey","actionKeys","mobScanKey","resetStatsKey","itemStatsKey","mobStatsKey","hsaKey"})
            doc.erase(k);
        // Following a key can change future bindings with no change in the current shortcut.
        for(int i=0;i<3;++i)doc["followKey"][i]=l.actions.villagers[i]<0;
        doc["directRoute"]=l.actions.directRoute;
        doc["toolkit"]=Settings::toolkitValues(l.tools);
    };
    writeFull(a,old.display);writeFull(b,draft.display);
    for(auto* doc:{&a,&b})if(auto i=doc->find("toolkit");i!=doc->end()){
        for(auto k:{"flags","overheadHealth","showChiefBed","preferPreviewHealth","barGroups","barFeatures","barMode",
                    "barLimit","barRange","barInjuredOnly","barAvoid","barScale","barTint","barOpacity","mobInfo","fullPercent"})i->erase(k);
    }
    auto name=[](std::string const& key)->std::string{
        constexpr std::pair<std::string_view,std::string_view> labels[]={
            {"scale","格子大小"},{"opacity","不透明度"},{"x","水平位置"},{"y","垂直位置"},
            {"toggleKey","预览开关"},{"pinKey","固定预览"},{"inspectKey","详情键"},{"flightKey","内置开关键"},
            {"villageKey","连接键"},{"flightSpeed","飞行速度"},{"villageWidth","连线粗细"},{"frameAim","对准时框选"},
            {"frameLocked","锁定时框选"},{"areaMobs","生物名称与数量"},{"areaItems","容器库存"},{"areaDrops","地面掉落物"},{"areaLinked","联动生物检测"},{"linkPreview","特殊锁定同步固定预览"},{"areaCorners","两点框选"},{"dropUnit","统计速率单位"},{"dropFilter","掉落物筛选"},
            {"surveyPanelX","统计水平位置"},{"surveyPanelY","统计垂直位置"},{"lockBarX","提示条水平位置"},{"lockBarY","提示条垂直位置"},
            {"mobRadius","水平半径"},{"mobVertical","上下各几格"},{"mobPanelX","面板水平位置"},{"mobPanelY","面板垂直位置"},
            {"mobExcluded","选择生物"},{"mobChanges","记录数量变化"},{"mobOther","其他生物"},
            {"mobRateUnit","到访速率"},{"mobTableRows","每页行数"},{"mobRangeMode","检测方式"},
            {"hsa","显示 HSA 生成点"},{"hsaBounds","显示结构边界"},{"hsaInfo","显示坐标列表"},{"hsaNear","缩小到 3×3 区块"},
            {"hsaHut","女巫小屋"},{"hsaOutpost","掠夺者前哨站"},{"hsaFortress","下界要塞"},{"hsaMonument","海底神殿"},
            {"hsaOther","未识别结构"},{"hsaCorner","高亮西北角"},{"specialLock","特殊锁定"},{"hideNativeFrame","隐藏原版方块框"},
            {"lockHopperFlow","漏斗物品流向"},{"lockVillage","固定村庄信息"},{"lockHarvest","标出成熟作物"},
            {"lockSameCrop","只看同种作物"},{"areaBox","显示统计边界"},{"areaSmall","缩小统计范围至 5×5"},
            {"toolkit.signalUnits","信号单位"},{"toolkit.farmRange","农场范围"},{"enabled","显示预览"},{"showHeader","图标和名称"},
            {"showProgress","进度查询"},{"showSpawnRules","生成条件"},{"viewMode","显示模式"},{"outlineEnabled","启用描边"},
            {"outlineWidth","描边粗细"},{"outlineAlpha","描边不透明度"},{"outlineColor","描边颜色"},{"adaptiveColors","界面配色"},
            {"offsetX","左右微调"},{"offsetY","上下微调"},{"pivotX","左右对齐"},{"pivotY","上下对齐"},
            {"appearance.guided","使用引导"},{"appearance.starred","收藏"},{"lastTransition","上次动画"},
            {"jobColor","工作站颜色"},{"chiefBedColor","村长床颜色"},{"residentColor","村民颜色"},{"villageColor","连线颜色"},
            {"chiefColor","村长颜色"},{"creakingColor","嘎枝颜色"},{"heartColor","树心颜色"},{"cameraX","镜头水平位置"},
            {"cameraY","镜头垂直位置"},{"cameraMode","镜头模式"},{"cameraScale","镜头缩放"},{"freeCameraDistance","镜头距离"},
            {"cameraSeparate","独立镜头布局"},{"cameraLabel","镜头提示"},{"cameraHintX","提示水平位置"},{"cameraHintY","提示垂直位置"},{"backgroundColor","背景颜色"},
            {"highlightMatches","同类高亮与合计"},{"capacity","容量与信号条"},{"machineDetails","装置详情"},{"diagnostics","性能监视"},
            {"villageLine","村民连线"},{"creakingLine","嘎枝与嘎枝之心连线"},{"transition","启用动画"},
            {"overlayStyle.0","边框不透明度"},{"overlayStyle.1","边框距离（格）"},
            {"overlayStyle.2","连线不透明度"},{"overlayStyle.3","连线距离（格）"},
            {"playbackRecord","录制容器与生物信息"},{"playbackPreview","回放时显示预览"},
            {"villageNotes","本地备注"},{"villageIron","刷铁机范围"},{"villageBounds","村庄边界"},
            {"villagePanel","村庄面板"},{"villageFar","工作站距离预警"},
            {"bedLink","床位连线"},{"jobLink","工作站连线"},{"residentBox","村民与嘎枝描边"},
            {"appearance.font","预览字号"},{"appearance.scale","设置缩放"},{"appearance.edge","边框颜色"},
            {"appearance.theme","设置主题"},{"appearance.surface","背景样式"},{"appearance.crisp","像素对齐"}
        };
        for(auto [raw,label]:labels)if(key==raw)return std::string(label);
        return key;
    };
    auto compare=[&](auto&& self,std::string key,nlohmann::json const& first,nlohmann::json const& second)->void{
        if(first==second)return;
        nlohmann::json empty;
        if(first.is_object() || second.is_object()){
            auto sub=[&](std::string const& field){
                self(self,key.empty()?field:key+"."+field,first.contains(field)?first[field]:empty,second.contains(field)?second[field]:empty);
            };
            if(first.is_object())for(auto const& [field,v]:first.items())sub(field);
            if(second.is_object())for(auto const& [field,v]:second.items())if(!first.contains(field))sub(field);
        }else if(key=="disabledPreviews" || key=="favoritePreviews" || key=="collapsedGroups"){
            auto enumerate=[&](auto const& source,auto const& target,bool on){
                for(auto const& id:source)if(std::find(target.begin(),target.end(),id)==target.end())
                    add(key+" · "+id.template get<std::string>(),on,!on);
            };
            enumerate(first,second,true);enumerate(second,first,false);
        }else if(first.is_array() || second.is_array()){
            for(size_t i=0;i<std::max(first.size(),second.size());++i)
                self(self,key+"."+std::to_string(i),i<first.size()?first[i]:empty,i<second.size()?second[i]:empty);
        }else add(name(key),first,second);
    };
    compare(compare,"",a,b);
}
int diffPages()const{return std::max(1,(int(nav.diff.size())+2)/3);}
void turnDiff(int direction){nav.diffPage=(nav.diffPage+direction+diffPages())%diffPages();}
template<class Fill,class Label,class ButtonDraw,class Raw>
void drawChanges(Fill rect,Label label,ButtonDraw button,Raw raw){
    auto map=[&](Rect r){return geo.map(r);};
    auto index=advanced.overwrite;
    rect(map({21,57,362,132}),0x557779);rect(map({22,58,360,130}),0x17212b);
    label(map({29,60,190,17}),"是否覆盖这张设置卡？",0xffdb92,false,.93f);
    auto const& name=files.name(index);
    if(name.empty())label(map({221,60,151,17}),AdvancedPage::slotNames[index],0xeaeff4,true,.93f);
    else raw(map({221,60,151,17}),name,0xeaeff4,true,.93f);
    label(map({29,78,210,17}),"原设置 → 当前草稿",0xa8d8d0,false,.88f);
    raw(map({240,78,132,17}),std::to_string(nav.diff.size())+"   ·   "+std::to_string(nav.diffPage+1)+" / "+std::to_string(diffPages()),0xa8d8d0,true,.88f);
    if(nav.diff.empty())label(map({29,106,346,21}),"两份设置相同",0xc7e8cd,true,.94f);
    for(int i=0;i<3 && i+nav.diffPage*3<int(nav.diff.size());++i)
        raw(map({29,97.f+18*i,346,17}),nav.diff[i+nav.diffPage*3],0xe3ebf2,false,.9f);
    if(diffPages()>1){button(map(Navigator::diffPrev),"<");button(map(Navigator::diffNext),">");}
    button(map(AdvancedPage::cancelReplace),"取消");
    button(map(AdvancedPage::confirmReplace),"确认覆盖",true);
}

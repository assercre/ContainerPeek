// One category tree for the pause menu and the Lamium integration.
int homePage=0,homeTarget=-1;
enum class Placement { Choose, Preview, Camera, Census, Survey, Lock };
Placement placement=Placement::Choose;
bool editingPlacement()const{return homePage==1 && placement!=Placement::Choose;}
void homeBackOne(){
    if(editingPlacement())placement=Placement::Choose;
    else homePage=0;
}
std::optional<Navigator::Change> beforeArrange;
// Undo history includes edits that cancel each other. Compare against the
// saved values only after the draft changes, never once per idle frame.
struct HomeStatus {
    Navigator::Change checked;
    bool hasUndo,modified;
};
std::optional<HomeStatus> homeStatus;
bool homeModified(){
    bool hasUndo=!nav.changes.empty();
    if(!homeStatus || homeStatus->hasUndo!=hasUndo || homeStatus->checked.binding!=binding ||
       draft!=homeStatus->checked.draft)
        homeStatus.emplace(HomeStatus{{draft,binding},hasUndo,unsaved()});
    return homeStatus->modified;
}
static constexpr Rect homeToggle{271,6,121,21},homeSearch{145,6,119,21};
static constexpr Rect homeUndo{152,217,41,19},homeBack{6,5,22,21},homeReset{12,217,90,19};

static constexpr Rect homeTile(int i){return {12.f+193*(i%2),39.f+34*(i/2),187,28};}
static constexpr int categoryCount=6;
static constexpr Rect categoryTile(int i){return {12.f+193*(i%2),42.f+44*(i/2),187,35};}
static constexpr Rect homeTool(int i){return {12.f+128*(i%3),180,124,22};}
static constexpr Rect placeRow(int i){return {12,39.f+24*i,205,21};}
static constexpr Rect placePreset(int i){return {231.f+54*(i%3),52.f+30*(i/3),51,27};}
static constexpr Rect placePreview{12,36,187,33},placeCensus{205,36,187,33};
static constexpr Rect placeSurvey{12,77,187,33},placeLock{205,77,187,33};
static constexpr Rect placeBoth{205,118,187,33},placeCamera{12,118,187,33};
static constexpr Rect gridMode(int i){return {12.f+i*128,171,124,28};}
static constexpr char const* gridModes[]={"原版格子","隐藏空格","物品统计"};
static constexpr Rect placeSpecies{12,98,205,22};
static constexpr int homeSlots=9;
static constexpr Rect saveHere{197,217,47,19},saveExit{321,217,71,19};
static constexpr Rect detailStay{249,243,60,19},detailExit{314,243,78,19};
bool savedHere=false;
bool opacityDrag=false,opacityEdited=false;
static constexpr Rect homeControl(int page,int i){
    if(page==2){
        constexpr Rect controls[]={
            {12,36,187,27},{205,36,187,27},
            {12,70,187,27},{12,102,187,27},{12,134,187,27},
            {205,70,187,37},{205,171,187,29},{205,113,187,48},{12,171,187,29}
        };
        static_assert(std::size(controls)==homeSlots);
        return controls[i];
    }
    auto r=homeTile(i);
    if(page==6 && i==2)r.h=23;
    return r;
}
static constexpr Rect placeDrag{231,156,159,23};
static constexpr char const* homeTitles[]={"容器预览 3.0","位置与布局","预览内容","连线与动画","高级内容","统一按键设置","兼容其他"};
struct Destination {char const* name;int page;};
static Destination routeHome(int group,int index){
    using P=AdvancedPage;
    static constexpr Destination choices[categoryCount-1][homeSlots]={
        {{"预览对象",-1},{"功能扩展",P::toolsTab},{"图标和名称",-2},{"显示进度",-3},{"自适应颜色",-4},{"背景颜色",-5},{"外观",P::appearanceTab},{"不透明度",-6},
         {"生物信息",P::mobInfoTab}},
        {}, // Links and animation opens directly.
        {{"血条详细设置",P::barsTab},{"框选与锁定",P::focusTab},
         {"范围统计",P::areaTab},{"生物检测",P::censusTab},{"结构生成点 HSA",P::hsaTab},{"边框设置",P::villageTab}},
        {}, // The main keys tile opens the editor directly.
        {{"灵魂出窍",P::flightTab},{"Playback",P::playbackTab},{"Lamium 血量协调",-7}}
    };
    return choices[group-2][index];
}
static const char* detailTitle(int tab){
    using P=AdvancedPage;
    switch(tab){
    case 0:return "显示与按键";
    case P::navigatorTab:return "全局搜索";
    case P::toolsTab:return "功能扩展";
    case P::hudTab:return "镜头显示";
    case P::filesTab:return "预设与文件";
    case P::flightTab:return "灵魂出窍";
    case P::effectsTab:return "连线与动画";
    case P::colorTab:return "颜色设置";
    case P::appearanceTab:return "外观";
    case P::diagnosticsTab:return "诊断与帮助";
    case P::villageTab:return "边框设置";
    case P::guideTab:return "使用引导";
    case P::barsTab:return "血条详细设置";
    case P::barStyleTab:return "分类与外观";
    case P::mobInfoTab:return "生物信息";
    case P::keyTab:return "统一按键设置";
    case P::focusTab:return "框选与锁定";
    case P::areaTab:return "范围统计";
    case P::dropTab:return "掉落物筛选";
    case P::hsaTab:return "结构生成点 HSA";
    case P::rulesTab:return "边框显示与透视";
    case P::sightTab:return "边框与连线外观";
    case P::playbackTab:return "Playback";
    case P::tuneTab:return "布局与动画微调";
    case P::censusTab:return "生物检测";
    case P::speciesTab:return "选择生物";
    default:return "容器预览 3.0";
    }
}
void homeOpen(int tab){
    using P=AdvancedPage;
    advanced={};advanced.categorized=homePage>=0;advanced.active=true;homeTarget=tab;
    if(tab==P::navigatorTab)openNav();
    else advanced.tab=tab;
    if(tab==P::filesTab){
        advanced.selectedSlot=-1;advanced.slotsReady=files.open(reader.file);
        if(!advanced.slotsReady)advanced.message="无法读取设置卡";
    }
}
bool returnHome(){
    if(homePage<0 || homeTarget<0 || advanced.tab!=homeTarget)return false;
    advanced.resetSlots();advanced.endSearch();advanced.active=false;advanced.tab=0;homeTarget=-1;
    return true;
}
static constexpr Action placementFields[]={Horizontal,Vertical,OffsetX,OffsetY,Size,PivotX,PivotY};
Action placementField(int i)const{
    constexpr Action camera[]={CamX,CamY,CamSize,HintX,HintY};
    if(placement==Placement::Census)return i?CensusY:CensusX;
    if(placement==Placement::Survey)return i?SurveyY:SurveyX;
    if(placement==Placement::Lock)return i?LockY:LockX;
    return placement==Placement::Camera?camera[i]:placementFields[i];
}
Rect editPosition(int i)const{
    return placeRow(placement==Placement::Camera && i>=3?i+2:i);
}
int placementRows()const{
    return placement==Placement::Preview?7:placement==Placement::Camera?5:2;
}
// Keep bindings, favorites, filters and other categories untouched.
void resetHomePage(int page=-1){
    using P=AdvancedPage;
    auto& l=draft.display;
    Layout d;
    switch(page<0?homePage:page){
    case 1:
        if(!editingPlacement() || placement==Placement::Preview)HudLayout::placement(l)=HudLayout::placement(d);
        if(!editingPlacement() || placement==Placement::Survey)l.surveyPanel=d.surveyPanel;
        if(!editingPlacement() || placement==Placement::Lock)l.lockBar=d.lockBar;
        if(!editingPlacement() || placement==Placement::Census){l.census.x=d.census.x;l.census.y=d.census.y;}
        if(!editingPlacement() || placement==Placement::Camera){
            l.cameraX=d.cameraX;l.cameraY=d.cameraY;l.cameraScale=d.cameraScale;l.cameraSeparate=d.cameraSeparate;
            l.cameraHintX=d.cameraHintX;l.cameraHintY=d.cameraHintY;
        }
        if(!editingPlacement())l.viewMode=d.viewMode;
        break;
    case 2:
        l.showHeader=d.showHeader;l.showProgress=d.showProgress;l.adaptiveColors=d.adaptiveColors;
        l.background=d.background;l.opacity=d.opacity;
        break;
    case 3:
        l.village.style=d.village.style;l.overlays.masks=d.overlays.masks;
        l.villageLine=d.villageLine;l.creakingLine=d.creakingLine;l.villageWidth=d.villageWidth;
        l.frameOverrides={};l.outlineColor=d.outlineColor;
        for(int i=0;i<Preferences::linkCount;++i)l.linkColor(i)=d.linkColor(i);
        l.transition=d.transition;l.lastTransition=d.lastTransition;l.tools.times=d.tools.times;
        if(l.tools.on(43)!=d.tools.on(43))l.tools.flip(43);
        break;
    case 4:{
        auto style=l.village.style;l.village=d.village;l.village.style=style;
        l.overlays.tuning=d.overlays.tuning;
        l.outlineAlpha=d.outlineAlpha;l.outlineWidth=d.outlineWidth;
        l.outlineEnabled=d.outlineEnabled;l.outlineOnlyKnown=d.outlineOnlyKnown;
        l.focus=d.focus;l.dropFilter=d.dropFilter;
        l.census.radius=d.census.radius;l.census.vertical=d.census.vertical;
        l.census.mode=d.census.mode;l.census.unit=d.census.unit;l.census.rows=d.census.rows;
        l.census.changes=d.census.changes;l.census.other=d.census.other;
        l.tools.farmRange=d.tools.farmRange;
        static_cast<extra::BarOptions&>(l.tools)=d.tools;
        break;
    }
    case 6:
        l.cameraMode=d.cameraMode;l.flightSpeed=d.flightSpeed;l.freeCameraDistance=d.freeCameraDistance;
        l.cameraLabel=d.cameraLabel;l.playbackRecord=d.playbackRecord;l.playbackPreview=d.playbackPreview;
        l.tools.preferPreviewHealth=d.tools.preferPreviewHealth;
        break;
    }
}
void moveOpacity(float x){
    if(!opacityDrag || !std::isfinite(x))return;
    auto r=homeControl(2,7);
    int percent=20+int(std::round(80*std::clamp((x-r.x-10)/(r.w-20),0.f,1.f)));
    if(draft.value(Opacity)==percent)return;
    // Mouse-down runs under DraftEdit. Record the first actual change during
    // movement only when the initial press landed on the current value.
    if(!opacityEdited && !nav.editDepth)nav.push({draft,binding});
    opacityEdited=true;
    draft.setValue(Opacity,percent);
    still.invalidate();
}
void homeClick(Pointer p,int wheel=0){
    using P=AdvancedPage;
    auto hit=[&](Rect r){if(wheel || !r.hit(p))return false;requestClick();return true;};
    auto& l=draft.display;
    if(hit({248,217,66,19})){pending.push_back({{},Cancel,1});return;}
    if(hit(saveHere)){pending.push_back({{},Save,0});return;}
    if(hit(saveExit)){pending.push_back({{},Save,1});return;}
    if(hit(homeUndo)){undoDraft();return;}
    if(hit(homeBack)){
        if(homePage)homeBackOne();
        else pending.push_back({{},Cancel,1});
        return;
    }
    if(hit(homeReset)){
        if(homePage)resetHomePage();
        else pending.push_back({{},Reset,1});
        return;
    }
    if(homePage==1){
        if(!editingPlacement()){
            for(int i=0;i<3;++i)if(hit(gridMode(i))){l.viewMode=i;return;}
            if(hit(placePreview))placement=Placement::Preview;
            else if(hit(placeCensus))placement=Placement::Census;
            else if(hit(placeSurvey))placement=Placement::Survey;
            else if(hit(placeLock))placement=Placement::Lock;
            else if(hit(placeCamera))placement=Placement::Camera;
            else if(hit(placeBoth)){beforeArrange=Navigator::Change{draft,binding};beginArrange();}
            return;
        }
        bool cameraPlacement=placement==Placement::Camera;
        if(placement==Placement::Census && hit(placeSpecies)){homeOpen(P::speciesTab);return;}
        if(cameraPlacement && hit(placeRow(3))){l.cameraSeparate=!l.cameraSeparate;return;}
        for(int i=0;i<placementRows();++i){
            auto r=editPosition(i);if(!r.hit(p))continue;
            auto a=placementField(i);
            if(i==1 && (wheel || p.x>=r.x+95)){
                if(placement==Placement::Survey && l.surveyPanel.y<0)l.surveyPanel.y=l.surveyPanel.percent(viewportH,148,66);
                if(placement==Placement::Lock && l.lockBar.y<0)l.lockBar.y=l.lockBar.percent(viewportH,18,38);
            }
            if(cameraPlacement && (wheel || p.x>=r.x+95)){
                if(i<3)l.cameraSeparate=true;
                else if(l.cameraHintY<0)l.cameraHintY=l.defaultHintPercent(viewportH);
            }
            if(wheel)draft.change(a,wheel*((heldModifiers()&2) && Draft::numeric(a)?10:1));
            else if(hit({r.x+95,r.y,22,r.h}))draft.change(a,-1);
            else if(hit({r.x+183,r.y,22,r.h}))draft.change(a,1);
            else if(hit({r.x+118,r.y,64,r.h})){
                if(Draft::numeric(a))number.begin(draft,a,p.x);
                else draft.change(a,1);
            }
            return;
        }
        for(int i=0;i<9;++i)if(hit(placePreset(i))){
            float x=(i%3)*.5f,y=(i/3)*.5f;
            if(placement==Placement::Census){l.census.x=(i%3)*50;l.census.y=(i/3)*50;}
            else if(placement==Placement::Survey)l.surveyPanel={(i%3)*50,(i/3)*50};
            else if(placement==Placement::Lock)l.lockBar={(i%3)*50,(i/3)*50};
            else if(cameraPlacement){l.cameraSeparate=true;l.cameraX=x;l.cameraY=y;}
            else{l.x=l.pivotX=x;l.y=l.pivotY=y;l.dx=l.dy=0;}
            return;
        }
        if((cameraPlacement || placement==Placement::Survey || placement==Placement::Lock) && hit(placeDrag)){beforeArrange=Navigator::Change{draft,binding};beginArrange();}
        return;
    }
    if(hit(homeSearch)){homeOpen(P::navigatorTab);return;}
    if(hit(homeToggle)){draft.change(Enabled,1);return;}
    if(homePage==0){
        for(int i=0;i<categoryCount;++i)if(hit(categoryTile(i))){
            if(i==2 || i==4){conflicts.refresh(true);homeOpen(i==2?P::effectsTab:P::keyTab);}
            else{homePage=i+1;placement=Placement::Choose;}
            return;
        }
        if(hit(homeTool(0)))homeOpen(P::filesTab);
        else if(hit(homeTool(1)))homeOpen(P::diagnosticsTab);
        else if(hit(homeTool(2))){choosingLanguage=true;langIndex=int(l.language);}
        return;
    }
    for(int i=0;i<homeSlots;++i){
        auto dest=routeHome(homePage,i);auto r=homeControl(homePage,i);
        if(!dest.name || !r.hit(p))continue;
        if(homePage==2 && dest.page<-1){
            if(wheel){
                if(dest.page==-6)draft.change(Opacity,wheel>0?1:-1);
                return;
            }
            requestClick();
            if(dest.page==-5)picker.start(l);
            else if(dest.page==-6){
                opacityDrag=true;opacityEdited=false;
                moveOpacity(p.x);
            }else draft.change(i==2?Header:i==3?Progress:Colors,1);
            return;
        }
        if(!hit(r))return;
        switch(dest.page){
        case -1:objects.open(l);break;
        case -7:l.tools.flip(54);break;
        default:homeOpen(dest.page);break;
        }
        return;
    }
}
template<class Fill,class Label,class ButtonDraw,class Offer>
void drawHome(Fill rect,Label label,ButtonDraw button,Offer offer){
    using P=AdvancedPage;
    auto map=[&](Rect r){return geo.map(r);};
    auto& l=draft.display;
    auto hot=[&](Rect r){return !overlayOpen() && still.hot(map(r),pointer);};
    unsigned strip=standalone?0x36383du:0x212c35u;
    unsigned ink=standalone?0xf3f4f5u:0xe9eff3u;
    auto chevron=[&](Rect r,unsigned color){
        for(int i=-2;i<=2;++i)
            rect(map({r.x+r.w-9-std::abs(i),r.y+std::floor(r.h*.5f)+i,1,1}),color);
    };
    auto rowLink=[&](Rect r,char const* text,glyph::Icon icon){
        bool hover=hot(r);
        rect(map(r),hover?0x49565f:strip);
        optionGlyph(icon,map({r.x+7,r.y,9,r.h}),hover?0xc7f8d4:0xb8cddb,rect);
        label(map({r.x+22,r.y,r.w-36,r.h}),text,ink,false,1.f,20);
        chevron(r,hover?0xe6ffd7:0xb5c1ca);
        if(hover)offer(map(r),tipFor(text));
    };
    auto category=[&](int i){
        static constexpr const char* captions[]={
            "拖动面板 · 格子模式","预览对象 · 颜色 · 外观","线宽 · 颜色 · 透视",
            "边框 · 生物检测 · HSA","改绑按键 · 检查冲突","灵魂出窍 · 回放 · Lamium"
        };
        static_assert(std::size(homeArt::categories)==categoryCount && std::size(captions)==categoryCount);
        auto r=categoryTile(i);
        auto const& art=homeArt::categories[i];
        bool hover=hot(r);
        rect(map(r),standalone?0x1c1e21:0x0c131b);
        rect(map({r.x,r.y,r.w,r.h-1}),hover?0x475560:standalone?0x393c41:strip);
        rect(map({r.x,r.y,r.w,1}),hover?art.accent:standalone?0x494c51:0x354453);
        if(hover)rect(map({r.x,r.y,1,r.h-1}),art.accent);
        for(int n=0;n<art.count;++n){
            auto part=art.parts[n];
            rect(map({r.x+7+2*part.x,r.y+5+2*part.y,2.f*part.w,2.f*part.h}),part.color);
        }
        label(map({r.x+38,r.y+3,r.w-53,15}),homeTitles[i+1],0xf7f9fa,false,1.04f);
        label(map({r.x+38,r.y+18,r.w-53,13}),captions[i],hover?0xffffff:0xc0cbd3,false,.88f);
        chevron(r,art.accent);
        if(hover)offer(map(r),tipFor(homeTitles[i+1]));
    };
    auto toggle=[&](Rect r,char const* text,glyph::Icon icon,bool on){
        bool hover=hot(r);
        rect(map(r),hover?0x49565f:strip);
        optionGlyph(icon,map({r.x+5,r.y,8,r.h}),on?0xb4f1c8:0xa0adb8,rect);
        label(map({r.x+18,r.y,r.w-57,r.h}),text,ink,false,.96f,16);
        float x=r.x+r.w-35,y=r.y+std::floor((r.h-14)*.5f);
        if(standalone){
            auto texture=on?(hover?"textures/ui/toggle_on_hover":"textures/ui/toggle_on"):
                            (hover?"textures/ui/toggle_off_hover":"textures/ui/toggle_off");
            still.addSwitch(map({x,y,29,14}),texture,on);
            still.controls=true;
        }else{
            rect(map({x,y,29,14}),on?0x237656:0x15191e);
            rect(map({x+(on?15:1),y+1,13,12}),on?0xefffe9:0x939ba5);
        }
    };
    if(standalone)rect(map({0,2,404,247}),0x000000,.40f);
    rect(map({0,0,404,247}),standalone?0x111214:0x566372);
    rect(map({1,1,402,245}),standalone?0x2b2c30:0x141a22);
    rect(map({1,1,402,29}),standalone?0x8b8d90:0x39434f);
    rect(map({1,1,402,27}),standalone?0xe6e8eb:0x212c35);
    if(standalone){
        rect(map({1,1,402,1}),0xffffff);
        rect(map({1,209,402,37}),0x383a3f);
        rect(map({1,209,402,1}),0x505359);
        still.gear=map({32,7,16,16});still.controls=true;
    }
    const char* title=!editingPlacement()?homeTitles[homePage]:placement==Placement::Camera?"灵魂出窍布局":
                      placement==Placement::Survey?"范围统计面板位置":placement==Placement::Lock?"特殊锁定提示条位置":
                      placement==Placement::Census?"生物检测面板位置":"容器预览面板位置";
    bool overBack=hot(homeBack);
    rect(map(homeBack),overBack?0x49565f:strip);
    rect(map({12,15,10,2}),0xe6ffd7);
    for(int j=1;j<=4;++j){
        rect(map({12.f+j,15.f-j,2,2}),0xe6ffd7);
        rect(map({12.f+j,15.f+j,2,2}),0xe6ffd7);
    }
    if(overBack)offer(map(homeBack),tipFor(homePage?"@pageBack":"@exitSettings"));
    float left=standalone?51.f:33.f;
    label(map({left,4,(homePage==1?390.f:142.f)-left,22}),title,standalone?0x1e2024u:0xaaf4ceu,false,1.04f);
    if(homePage==1 && !editingPlacement()){
        rowLink(placePreview,"容器预览面板位置",glyph::Grid);
        rowLink(placeCensus,"生物检测面板位置",glyph::People);
        rowLink(placeSurvey,"范围统计面板位置",glyph::Grid);
        rowLink(placeLock,"特殊锁定提示条位置",glyph::Layout);
        rowLink(placeCamera,"灵魂出窍布局",glyph::Camera);
        rowLink(placeBoth,"调整布局",glyph::Layout);
        rect(map({12,159,380,1}),0x637482);
        for(int i=0;i<3;++i)button(map(gridMode(i)),gridModes[i],l.viewMode==i,.94f);
    }else if(homePage==1){
        bool cameraPlacement=placement==Placement::Camera;
        bool censusPlacement=placement==Placement::Census;
        constexpr char const* fields[]={"水平位置","垂直位置","左右微调","上下微调","格子大小","水平对齐","垂直对齐"};
        for(int i=0;i<placementRows();++i){
            auto a=placementField(i);auto r=editPosition(i);
            int field=cameraPlacement?(i==2?4:i>=3?i-3:i):i;
            constexpr glyph::Icon symbols[]={glyph::Across,glyph::Vertical,glyph::NudgeX,glyph::NudgeY,glyph::Grid,glyph::AlignX,glyph::AlignY};
            rect(map(r),hot(r)?0x494c51:strip);
            optionGlyph(symbols[field],map({r.x+4,r.y,8,r.h}),0xb8cddb,rect);
            label(map({r.x+16,r.y,76,r.h}),cameraPlacement && i>=3?(i==3?"提示左右":"提示上下"):fields[field],ink,false,.95f);
            button(map({r.x+95,r.y,22,r.h}),"-");
            bool focus=number.field==a;
            button(map({r.x+118,r.y,64,r.h}),focus && !number.dragging?number.text:draft.label(a),focus,.93f);
            button(map({r.x+183,r.y,22,r.h}),"+");
        }
        if(censusPlacement){
            button(map(placeSpecies),"选择生物");
            label(map({12,128,205,24}),"按一次开始检测，再按一次停止",0xb6cad6,false,.88f);
        }
        if(placement==Placement::Survey || placement==Placement::Lock)rowLink(placeDrag,"调整布局",glyph::Layout);
        if(cameraPlacement)toggle(placeRow(3),"独立位置",glyph::Layout,l.cameraSeparate);
        for(int i=0;i<9;++i){
            auto r=placePreset(i);
            float x=(i%3)*.5f,y=(i/3)*.5f;
            bool selected=placement==Placement::Survey?l.surveyPanel.x==(i%3)*50 && l.surveyPanel.y==(i/3)*50:
                placement==Placement::Lock?l.lockBar.x==(i%3)*50 && l.lockBar.y==(i/3)*50:
                censusPlacement?l.census.x==(i%3)*50 && l.census.y==(i/3)*50:
                cameraPlacement?l.cameraSeparate && l.cameraX==x && l.cameraY==y:
                l.x==x && l.y==y && l.pivotX==x && l.pivotY==y && !l.dx && !l.dy;
            button(map(r),"",selected);
            rect(map({r.x+6+30*x,r.y+5+11*y,9,6}),selected?0xe5ffd4:0xa8c1ce);
        }
        if(cameraPlacement){
            rect(map({12,136,205,1}),0x637482);
            label(map({12,138,205,18}),"镜头提示",0xb6cad6,false,.88f);
            label(map({231,32,159,18}),"灵魂出窍面板位置",0xb6cad6,true,.88f);
            rowLink(placeDrag,"拖动预览框和提示",glyph::Layout);
        }
    }else{
        auto search=homeSearch;
        bool overSearch=hot(search);
        rect(map(search),overSearch?0x9ecbd7:standalone?0x838990:0x566372);
        rect(map({search.x+1,search.y+1,search.w-2,search.h-2}),overSearch?0x49565f:strip);
        optionGlyph(glyph::Search,map({search.x+6,search.y,9,search.h}),0xc2e3ec,rect);
        label(map({search.x+20,search.y,search.w-69,search.h}),"全局搜索",ink,false,.96f);
        rect(map({search.x+search.w-46,search.y+4,42,14}),0x1b2026);
        rect(map({search.x+search.w-45,search.y+4,40,12}),0x555f6b);
        label(map({search.x+search.w-45,search.y+4,40,12}),"Ctrl+F",0xf6f8fa,true,.84f);
        toggle(homeToggle,"显示预览",glyph::Eye,l.enabled);
        constexpr glyph::Icon icons[][homeSlots]={
            {},{},
            {glyph::Boxes,glyph::Wrench,glyph::Tag,glyph::Chart,glyph::Drop,glyph::Drop,glyph::Spark,glyph::Eye,glyph::Paw},
            {},
            {glyph::HealthBar,glyph::Lock,glyph::Chart,glyph::People,glyph::Map,glyph::Box},
            {},
            {glyph::Camera,glyph::Play,glyph::Heart}
        };
        static_assert(std::size(icons)==categoryCount+1);
        for(int i=0;i<(homePage?homeSlots:categoryCount);++i){
            auto icon=icons[homePage][i];
            if(!homePage){category(i);continue;}
            auto dest=routeHome(homePage,i);if(!dest.name)continue;
            auto r=homeControl(homePage,i);
            if(dest.page>=-1){rowLink(r,dest.name,icon);continue;}
            if(homePage==2){
                bool hover=hot(r);
                if(dest.page==-5){
                    rect(map(r),hover?0x49565f:strip);
                    optionGlyph(icon,map({r.x+5,r.y,9,r.h}),0xb8cddb,rect);
                    label(map({r.x+19,r.y,85,r.h}),dest.name,ink,false,.96f);
                    auto color=l.background?l.background-1:autoTint("chest");
                    label(map({r.x+101,r.y,49,r.h}),l.background?"#"+ColorPicker::hex(color):"自动",0xd9e3ea,true,.84f);
                    rect(map({r.x+r.w-34,r.y+10,28,17}),0x121517);
                    rect(map({r.x+r.w-33,r.y+11,26,15}),color);
                }else if(dest.page==-6){
                    rect(map(r),hover?0x49565f:strip);
                    label(map({r.x+9,r.y+3,112,18}),dest.name,ink,false,.96f);
                    label(map({r.x+128,r.y+3,52,18}),draft.label(Opacity),0xbdf3c2,true,1.f);
                    float fill=(r.w-20)*std::clamp((l.opacity-.2f)/.8f,0.f,1.f);
                    rect(map({r.x+8,r.y+29,r.w-16,5}),0x14191d);
                    if(fill>0)rect(map({r.x+10,r.y+30,fill,3}),0x85dcae);
                    rect(map({r.x+6+fill,r.y+24,8,15}),0x161b1f);
                    rect(map({r.x+7+fill,r.y+25,6,13}),hover?0xffffff:0xd8e2eb);
                }else toggle(r,dest.name,icon,i==2?l.showHeader:i==3?l.showProgress:l.adaptiveColors);
                if(hover)offer(map(r),tipFor(dest.name));
            }else toggle(r,dest.name,icon,l.tools.preferPreviewHealth);
        }
        if(homePage==6){
            auto warning=P::dependency(54,l);
            label(map({12,114,380,20}),"Lamium 血量协调说明",0xe5f4f6,false,.95f);
            if(!warning.empty())label(map({12,137,380,20}),warning,0xffdb85,false,.95f);
            else if(l.tools.overheadHealth && l.tools.barMode==2)
                label(map({12,137,380,20}),"两处显示时始终保留框内血量",0xffdb85,false,.95f);

        }
        if(!homePage){
            constexpr glyph::Icon symbols[]={glyph::Disk,glyph::Wrench,glyph::Globe};
            for(int i=0;i<3;++i){
                auto r=homeTool(i);
                bool hover=hot(r);
                rect(map(r),hover?0x49565f:standalone?0x24282e:0x1c2834);
                optionGlyph(symbols[i],map({r.x+7,r.y,8,r.h}),hover?0xc7f8d4:0xb8cddb,rect);
                label(map({r.x+21,r.y,r.w-26,r.h}),i==0?"预设和文件":i==1?"诊断与帮助":loc::native[size_t(l.language)],ink,false,.95f);
            }
        }
    }
    rect(map({12,208,380,1}),0x46515a);
    button(map(homeReset),homePage?"恢复本页默认":"恢复默认",false,.94f);
    if(failed)label(map({104,217,46,19}),"保存失败",0xff9988,true,.83f);
    else if(homeModified())label(map({104,217,46,19}),"已修改",0xffdb85,true,.83f);
    else if(savedHere)label(map({104,217,46,19}),"已保存",0x9ee6b0,true,.83f);
    button(map(homeUndo),"撤销",!nav.changes.empty());
    button(map({248,217,66,19}),"取消");
    button(map(saveHere),"保存",false,.94f);
    if(hot(saveHere))offer(map(saveHere),tipFor("@stay"));
    button(map(saveExit),"保存并退出",true,.94f);
}

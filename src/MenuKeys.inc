// Shared bindings. The main page and the existing camera / line shortcuts
// continue to edit the same draft as the keyboard overview.
static constexpr int actionOrder[]={0,3,1,2};
static constexpr char const* keyNames[]={
    "预览开关","详情键","固定预览","连线开关键","内置开关键","追踪漏斗",
    "追踪备用键","详情上一页","详情下一页","特殊锁定","粘贴备注","删除备注",
    "取消目标","移除村民","清空特殊锁定","生物检测","重置统计","物品统计","范围生物统计","HSA 开关"
};
static constexpr int keyCount=int(std::size(keyNames));
static bool detailChord(int i,bool direct){return i>=5 && i<=8 && !(i==6 && direct);}
Shortcut shortcutAt(int i)const{
    auto const& l=draft.display;
    if(i==0)return binding;
    if(i==1)return {draft.key};
    if(i==2)return {l.pinKey};
    if(i==3)return {l.villageKey};
    if(i==4)return {l.flightKey};
    if(i<9)return {l.actions.detail[actionOrder[i-5]]};
    if(i==15)return Shortcut::unpack(l.census.key);
    if(i==16)return Shortcut::unpack(l.resetStatsKey);
    if(i==17)return Shortcut::unpack(l.itemStatsKey);
    if(i==18)return Shortcut::unpack(l.mobStatsKey);
    if(i==19)return Shortcut::unpack(l.hsaKey);
    return Shortcut::unpack(l.actions.resident(i-9,l.pinKey));
}
std::string keyCaption(int i)const{
    auto k=shortcutAt(i);
    if(!k.key || !detailChord(i,draft.display.actions.directRoute))return k.name();
    return draft.key?Shortcut{draft.key}.name()+" + "+k.name():loc::text("详情键已关闭",draft.display.language);
}
// Validate the effective bindings, including inherited chords after a change
// to their base key. Never store an expanded inherited binding in a preset.
int duplicateKey(int i,Shortcut candidate,bool follow=false)const{
    auto const& l=draft.display;
    const int inspect=i==1?candidate.key:draft.key;
    const int pin=i==2?candidate.key:l.pinKey;
    const bool direct=i==6?true:l.actions.directRoute;
    auto effective=[&](int j){
        if(j==i)return candidate;
        if(j>=9 && j<12 && (follow || l.actions.villagers[j-9]<0))
            return Shortcut::unpack(ActionKeys{}.resident(j-9,pin));
        return shortcutAt(j);
    };
    auto clashes=[&](int a,int b){
        auto x=effective(a),y=effective(b);
        if(!x.key || x.key!=y.key)return false;
        if(a==1 || b==1 || (a>=5 && a<=8 && b>=5 && b<=8) ||
           ((a<5 || b<5) && a<9 && b<9))return true;
        if(detailChord(a,direct))x.mods=modBit(inspect);
        if(detailChord(b,direct))y.mods=modBit(inspect);
        return x.mods==y.mods;
    };
    for(int a=0;a<keyCount;++a){
        if(a!=i && !(i==1 && detailChord(a,direct)) &&
           !((i==2 || follow) && a>=9 && a<12 && (follow || l.actions.villagers[a-9]<0)))continue;
        for(int j=0;j<keyCount;++j)if(a!=j && clashes(a,j))return j;
    }
    return -1;
}
std::string collisionText(int j)const{
    return loc::text(keyNames[j],draft.display.language)+" · "+loc::text("快捷键冲突",draft.display.language);
}
void changeShortcut(int i,int vk,int mods){
    if(i<0 || i>=keyCount)return;
    auto& a=advanced;
    auto& l=draft.display;
    still.invalidate();
    if(!vk)mods=0;
    Shortcut candidate{vk,mods};
    if(vk){
        if(i==1 && modBit(vk))candidate.mods=0;
        if(i>=1 && i<=8 && candidate.mods){a.message="请使用单键";return;}
        bool detail=i>=5 && i<=8 && i!=6;
        conflicts.refresh(true);
        KeyCheck check;
        if(i==6 && flightKeyReserved(vk))check={true,"请避开移动键"};
        else if(i==3)check=linkStatus(vk);
        else if(i==4)check=flightStatus(vk);
        else if(i==2)check=pinStatus(vk);
        else if(i==1)check=conflicts.checkInspect(vk);
        else check=conflicts.check({vk,detail?modBit(draft.key):mods},draft.key);
        if(check.blocked){a.message=check.message;return;}
        if(int j=duplicateKey(i,candidate);j>=0){a.message=collisionText(j);return;}
    }
    if(i==0){binding=candidate;rejected.clear();}
    else if(i==1)draft.key=vk;
    else if(i==2)l.pinKey=vk;
    else if(i==3)l.villageKey=vk;
    else if(i==4)l.flightKey=vk;
    else if(i<9){
        l.actions.detail[actionOrder[i-5]]=vk;
        if(i==6)l.actions.directRoute=true;
    }
    else if(i<12)l.actions.villagers[i-9]=candidate.packed();
    else if(i==15)l.census.key=candidate.packed();
    else if(i==16)l.resetStatsKey=candidate.packed();
    else if(i==17)l.itemStatsKey=candidate.packed();
    else if(i==18)l.mobStatsKey=candidate.packed();
    else if(i==19)l.hsaKey=candidate.packed();
    else l.actions.release[i-12]=candidate.packed();
    a.recording=-1;a.listenPin=a.listenLink=a.listenFlight=false;a.message.clear();
}
KeyCheck keyStatus(int i){
    auto key=shortcutAt(i);
    if(!key.key || (i==4 && !usesFlight()))return {};
    if(detailChord(i,draft.display.actions.directRoute)){
        if(!draft.key)return {true,"详情键已关闭"};
        key.mods=modBit(draft.key);
    }
    if(int j=duplicateKey(i,shortcutAt(i));j>=0)return {true,collisionText(j)};
    KeyCheck result=i==1?conflicts.checkInspect(key.key):i==2?pinStatus(key.key):
        i==3?linkStatus(key.key):i==4?flightStatus(key.key):conflicts.check(key,draft.key);
    if(!result.blocked && key.key==9 && result.message.empty())result.message="Tab 可能与玩家列表或叠加层冲突";
    return result;
}
template<class Fill,class Label,class ButtonDraw>
void drawShortcuts(Fill rect,Label label,ButtonDraw button,std::string& hint){
    using P=AdvancedPage;
    auto& a=advanced;
    std::string advice;
    for(int i=0;i<keyCount;++i){
        auto r=P::keyCell(i);
        bool focus=i==a.recording;
        auto name=keyCaption(i);
        rect(geo.map(r),standalone?0x353b41:0x202c35);
        auto status=keyStatus(i);
        unsigned tone=status.blocked?0xff9988:status.message.empty()?0xd7ece5:0xffdb85;
        if(!status.message.empty()){
            rect(geo.map({r.x,r.y,2,r.h}),tone);
            if(still.hot(geo.map(r),pointer))advice=status.message;
        }
        label(geo.map({r.x+4,r.y,75,r.h}),keyNames[i],tone,false,.89f);
        button(geo.map(P::keyBind(i)),focus?"请按新键":name,focus,.91f);
        button(geo.map(P::keyClear(i)),"x",false,.9f);
    }
    if(!a.message.empty())hint=a.message;
    else if(a.recording==6)hint="备用键直接按，不需要按住详情键";
    else if(a.recording>=5 && a.recording<=8)hint="按住详情键使用，这里只录入第二个键";
    else if(a.recording==1)hint="按下详情键，可使用左右 Alt、Ctrl 或 Shift";
    else if(a.recording>=9 || a.recording==0)hint="支持组合键，退格清除，Esc 取消";
    else if(a.capturing())hint="退格清除 · Esc 取消录入";
    else if(!advice.empty())hint=advice;
    else if(still.hot(geo.map(P::followKeys),pointer))hint="特殊锁定与备注重新跟随固定键";
    else if(still.hot(geo.map(P::keyCell(12)),pointer))hint="取消当前目标，保留统计范围和村民";
    else if(still.hot(geo.map(P::keyCell(13)),pointer))hint="只移除准星指向的固定村民";
    else if(still.hot(geo.map(P::keyCell(14)),pointer))hint="解除村民和特殊目标，保留普通固定";
    else if(still.hot(geo.map(P::keyCell(15)),pointer))hint="按一次开始检测，再按一次停止";
    else if(still.hot(geo.map(P::keyCell(16)),pointer))hint="统计归零并保留选区";
    else if(still.hot(geo.map(P::keyCell(17)),pointer))hint="切换范围内的库存与掉落物";
    else if(still.hot(geo.map(P::keyCell(18)),pointer))hint="切换范围内的生物名称与数量";
    else if(still.hot(geo.map(P::keyCell(19)),pointer))hint="切换 HSA 显示，保留结构选择";
    else hint="点击键名改绑，点击 x 清除";
}
// Only expose keys used by this page. The keyboard overview remains the
// single source for conflict detection and the effective modifier chords.
template<class Emit>
void localKeys(Emit emit)const{
    using P=AdvancedPage;
    auto const& a=advanced;
    if(!a.categorized)return;
    auto pair=[&](float y,int left,int right,float h=21){
        emit(left,Rect{12,y,187,h});emit(right,Rect{205,y,187,h});
    };
    auto pages=[&]{
        emit(1,Rect{12,185,108,21});
        emit(7,Rect{124,185,132,21});emit(8,Rect{260,185,132,21});
    };
    switch(a.tab){
    case P::areaTab:
        emit(16,Rect{205,156,187,16});pair(174,17,18,16);
        emit(1,Rect{12,192,108,16});emit(7,Rect{124,192,132,16});emit(8,Rect{260,192,132,16});break;
    case P::hsaTab:emit(19,P::hsaBinding);pages();break;
    case P::focusTab:pair(185,2,9);break;
    case P::censusTab:pair(108,15,16,15);pair(124,17,18,15);break;
    case P::effectsTab:emit(3,P::sightEntry);break;
    case P::villageTab:
        emit(9,P::villageCell(8));emit(3,P::villageCell(11));pair(184,10,11);break;
    case P::flightTab:emit(4,Rect{12,105,187,20});break;
    case P::toolsTab:if(a.onGroup(1))pair(163,5,6);break;
    }
}
void listenForKey(int index){
    advanced.recording=index;
    advanced.listenLink=index==3;advanced.listenFlight=index==4;
    advanced.message.clear();flightHeld=sideState();still.invalidate();
}
template<class Fill,class Label>
void showLocalKeys(Fill rect,Label label,std::string& hint){
    auto& a=advanced;
    localKeys([&](int i,Rect r){
        bool chosen=a.recording==i;
        bool hover=still.hot(geo.map(r),pointer);
        float width=r.w>150?80.f:i==1?49.f:61.f;
        rect(geo.map(r),hover?0x465960:standalone?0x393c41:0x202c35);
        label(geo.map({r.x+4,r.y,width-6,r.h}),keyNames[i],0xe2ecf1,false,.91f);
        Rect cap{r.x+width,r.y+1,r.w-width-2,r.h-2};
        rect(geo.map(cap),chosen?0xbaffbc:hover?0xbce7f6:0x7896a2);
        rect(geo.map({cap.x+1,cap.y+1,cap.w-2,cap.h-3}),chosen?0x246a50:hover?0x335869:0x18232b);
        label(geo.map({cap.x+3,cap.y,cap.w-6,cap.h-1}),chosen?"请按新键":keyCaption(i),chosen?0xffffff:0xbff5d0,true,.93f);
        if(hover && !a.capturing())hint="点击键名改绑，退格清除";
    });
    if(a.recording<0)return;
    if(!a.message.empty())hint=a.message;
    else if(a.recording==1)hint="按下详情键，可使用左右 Alt、Ctrl 或 Shift";
    else if(a.recording==5 || a.recording==7 || a.recording==8)hint="按住详情键使用，这里只录入第二个键";
    else if(a.recording>=9)hint="支持组合键，退格清除，Esc 取消";
    else hint="退格清除 · Esc 取消录入";
}

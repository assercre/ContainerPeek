// Historical test controls for the original mouse and keyboard event traces.
        else{
        if(standalone) {
            rect(map({0,2,404,247}),0x000000,.40f);
            rect(map({0,0,404,247}),0x111214);
            rect(map({1,1,402,245}),0x2b2c30);
            rect(map({1,1,402,27}),0x8b8d90);
            rect(map({1,1,402,25}),0xe6e8eb);
            rect(map({1,1,402,1}),0xffffff);
            still.gear=map({12,5,17,17});
            still.controls=true;
            label(map({33,4,74,20}),"容器预览 3.0",0x1e2024u,true,1.15f);
            for(int i=0;i<12;++i) {
                auto rr=i==11?Rect{12,142,185,17}:row(i);
                auto strip=map({rr.x-4,rr.y-1,193,19});
                rect(strip,hotAt(strip)?0x494c51:0x36383d);
                if(i>=3 && i<11) rect(map({rr.x+104,rr.y,63,17}),0x242529);
            }
            for(float x:{8.f,203.f}) {
                auto strip=map({x,162,193,19});
                rect(strip,hotAt(strip)?0x494c51:0x36383d);
            }
            rect(map({1,209,402,37}),0x383a3f);
            rect(map({1,209,402,1}),0x505359);
            button(map(arrangeButton),"调整布局");
        } else {
            rect(map({0,0,404,247}),0x566372);
            rect(map({1,1,402,245}),0x141a22);
            rect(map({1,1,402,26}),0x212c35);
            label(map({12,4,94,20}),"容器预览 3.0",0xaaf4ceu,false,1.15f);
        }
        auto languageName="Language  "+std::string(loc::native[size_t(lang)]);
        button(map(langButton),languageName,false,.92f);
        offer(map(langButton),tipFor("语言"));
        button(map(AdvancedPage::entry),"进阶设置");
        button(map(ObjectPage::entry),"预览对象");
        if(!standalone) rect(map({201,37,1,143}),0x39434f);
        rect(map({12,208,380,1}),standalone?0x18191b:0x39434f);
        unsigned ink=standalone?0xf3f4f5u:0xd0dce3u;
        static constexpr char const* names[]={"显示预览","图标和名称","按住查看","格子大小","不透明度",
            "水平位置","垂直位置","左右微调","上下微调","水平对齐","垂直对齐"};
        for(int i=0;i<11;++i) {
            auto r=row(i);
            optionGlyph(glyph::mainRows[i],map({r.x+1,r.y,8,17}),0xb8cddb,rect);
            label(map({r.x+13,r.y,70+homeCaptionExtra(Action(i+1),lang),17}),names[i],ink,false,1,13);
            if(i>=3) {
                auto action=Action(i+1);
                auto value=map(numberBox(action));
                bool numeric=Draft::numeric(action);
                bool focus=numeric && number.field==action;
                bool hover=numeric && hotAt(value);
                if(numeric) {
                    if(focus || hover || !standalone)
                        rect(value,standalone?(focus?0x203b21u:0x35373bu):(focus?0x184436u:0x1c2a34u));
                    float span=(draft.value(action)-Draft::lower(action))/float(Draft::upper(action)-Draft::lower(action));
                    if(span>0) rect({value.x+k,value.y+value.h-2*k,(value.w-2*k)*span,k},
                        focus || hover?0xa2e175u:standalone?0x638859u:0x487464u);
                }
                auto caption=draft.label(action);
                if(focus && !number.dragging) caption=number.text+(Draft::percentValue(action) && !number.text.empty()?"%":"");
                label(value,std::move(caption),focus?0xc4f598u:standalone?ink:0xe4f6f0u);
            }
        }
        auto status=conflicts.check(binding,draft.key);
        optionGlyph(glyph::Key,map({13,142,8,17}),0xb8cddb,rect);
        optionGlyph(glyph::Chart,map({13,163,8,17}),0xb8cddb,rect);
        label(map({25,142,47+homeCaptionExtra(Bind,lang),17}),"开关键",ink,false,1,13);
        label(map({25,163,73,17}),"进度查询",ink,false,1,13);
        button(map(ColorPicker::entry),"界面配色",false,.91f);
        offer(map(ColorPicker::entry),tipFor("界面配色"));
        buttons([&](Button b){
            if(standalone && (b.action==Enabled || b.action==Header || b.action==Progress || b.action==Colors)) {
                auto box=map(b.box);
                bool checked=b.action==Enabled?draft.display.enabled:b.action==Progress?draft.display.showProgress:
                    b.action==Colors?draft.display.adaptiveColors:draft.display.showHeader;
                bool hover=hotAt(box);
                auto state=checked?(hover?"textures/ui/toggle_on_hover":"textures/ui/toggle_on"):
                                   (hover?"textures/ui/toggle_off_hover":"textures/ui/toggle_off");
                auto t=map({b.box.x+b.box.w-34,b.box.y+1,31,15});
                still.addSwitch(t,state,checked);
                Rect stateText=b.box.w<99?Rect{b.box.x,b.box.y,b.box.w-36,17}:Rect{b.box.x+19,b.box.y,41,17};
                label(map(stateText),draft.label(b.action),checked?0xa2e175u:0xd0d1d4u);
                return;
            }
            if (b.action==Bind) {
                auto r=map(b.box);
                auto text=listening?std::string("请按新键"):binding.name();
                float factor=std::min(1.f,80.f/(6.5f*text.size()));
                if(standalone) { button(r,std::move(text),false,factor);return; }
                bool bad=status.blocked || !rejected.empty();
                rect(r,bad?0xd37060:hotAt(r)?0xa6f6cb:0x58997e);
                rect({r.x+k,r.y+k,r.w-2*k,r.h-2*k},bad?0x50282c:0x163d34);
                label(r,text,0xfffffeu,true,factor);
                return;
            }
            if (b.action==Unbind) {button(map(b.box),"清除");return;}
            std::string caption=b.action==Reset?"恢复默认":b.action==Cancel?(standalone?"返回":"取消"):
                b.action==Save?(standalone?"保存并完成":"保存"):
                b.action==Key && draft.key && draft.key!=164 && draft.key!=162?Shortcut{draft.key}.name():
                (b.action<=Key || b.action==Progress || b.action==Colors)?draft.label(b.action):b.step<0?"-":"+";
            button(map(b.box),caption,b.action==Save);
        },lang);
        std::string hint;
        if(!rejected.empty()) hint=rejected;
        else if(status.blocked) hint=status.message+" · 请重新绑定或清除";
        else if(listening) hint="按单键或组合键   Ctrl / Shift / Alt   退格清除   Esc 取消录入";
        else if(auto pin=pinStatus(draft.display.pinKey);pin.blocked)hint="固定预览 · "+pin.message+" · 请在进阶设置中改绑";
        else if(auto line=linkStatus(draft.display.villageKey);line.blocked)hint=loc::text("连线开关键",draft.display.language)+" · "+line.message+" · 请在进阶设置中改绑";
        else if(!binding.key) hint="开关键已清除 · 点击未绑定可录入新键";
        else if(!status.message.empty()) hint=status.message;
        else if(!draft.display.appearance.guided)hint="对准容器即可预览，进阶设置里的外观页有使用引导";
        else hint="拖动数字或滚轮调整 · Shift 加速 · 点击数字直接输入";
        if(number.active()) {
            auto a=number.field;
            auto unit=Draft::percentValue(a)?"%":"";
            hint=number.dragging?"左右拖动 · Shift 加速 · 松开确定 · Esc 撤销":
                "范围 "+std::to_string(Draft::lower(a))+unit+" 至 "+std::to_string(Draft::upper(a))+unit+
                " · Enter 确认 · Esc 撤销";
        }
        if(failed) hint="写入失败，请检查配置";
        else if(standalone && closeOnRelease && !confirmingExit) hint="已保存，松开鼠标返回暂停菜单";
        else if(standalone && !listening && !status.blocked && Clock::now()<layoutSavedUntil)
            hint="布局已自动保存，点击「保存并完成」返回暂停菜单";
        bool warning=!rejected.empty() || status.blocked || failed;
        label(map({12,186,380,18}),hint,standalone?(warning?0xffae92u:0xc6c8ccu):(warning?0xff9d88u:0xa0d7c3u),false,.89f);
        button(map({190,217,53,19}),"分类",false,.86f);
        }

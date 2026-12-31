// Queue order can differ from the current Windows key state. Replay with
// an already released Ctrl (heldModifiers()==0) and explicit down/up events.
{
    auto& a=test.advanced;
    auto before=prefs;
    auto oldUntil=test.until;
    auto event=[&](int key,bool down=true){
        ll::event::KeyInputEvent e{false,key,down};
        test.keyboard(e);
        return e.stopped;
    };
    auto tap=[&](int key){assert(event(key));event(key,false);};
    auto ctrl=[&](int key,int modifier=17){
        assert(event(modifier));tap(key);event(modifier,false);
    };
    auto savedShortcut=test.binding;int savedDetail=test.draft.key;
    test.binding={'K',0};test.draft.key=164;prefs.pinKey=9;prefs.villageKey='J';prefs.flightKey=115;
    objectClick(Adv::section(0));objectClick(Adv::focusEntry);
    assert(a.tab==Adv::focusTab && !prefs.focus.aim && prefs.focus.locked);
    for(int i=0;i<8;++i){
        auto old=prefs.focus;objectClick(Adv::focusCell(i));assert(!(prefs.focus==old));
        peek::Settings round;round.apply(test.values());assert(round.layout.focus==prefs.focus);
        objectClick(Adv::focusCell(i));assert(prefs.focus==old);
    }
    objectClick(Adv::back);assert(a.tab==0);objectClick(Adv::hsaEntry);assert(a.tab==Adv::hsaTab);
    assert(!prefs.focus.hsa && !prefs.focus.showHsa());
    for(int i=0;i<10;++i){
        auto old=prefs.focus;objectClick(Adv::focusCell(i));
        auto field=peek::FocusOptions::fields[peek::FocusOptions::hsaStart+i];
        assert(old.*field!=prefs.focus.*field);
        if(i==0)assert(prefs.focus.showHsa());
        peek::Settings round;round.apply(test.values());assert(round.layout.focus==prefs.focus);
        objectClick(Adv::focusCell(i));assert(old==prefs.focus);
    }
    objectClick(Adv::back);assert(a.active && a.tab==0);
    objectClick(Adv::areaEntry);assert(a.tab==Adv::areaTab);
    for(int i=0;i<3;++i){
        auto old=prefs.focus;objectClick(Adv::focusCell(i));assert(!(old==prefs.focus));
        peek::Settings round;round.apply(test.values());assert(round.layout.focus==prefs.focus);
        objectClick(Adv::focusCell(i));assert(prefs.focus==old);
    }
    objectClick(Adv::farmSize(1));assert(prefs.focus.areaSmall && !prefs.tools.farmRange);
    objectClick(Adv::farmSize(0));assert(!prefs.focus.areaSmall);
    objectClick(Adv::back);assert(a.active && a.tab==0);
    objectClick(Adv::focusEntry);
    objectClick(Adv::farmSize(1));assert(prefs.tools.farmRange==1);
    objectClick(Adv::farmSize(0));assert(!prefs.tools.farmRange);
    objectClick(Adv::back);assert(a.active && a.tab==0);
    objectClick(Adv::keysEntry);assert(a.tab==0);test.homeOpen(Adv::keyTab);
    assert(a.tab==Adv::keyTab);
    {
        peek::Settings cfg;cfg.apply(nlohmann::json::object());
        assert(cfg.layout.actions.directRoute && cfg.layout.actions.detail[0]==36 && cfg.layout.actions.detail[3]==35);
        auto previous=test.values();previous["actionKeys"]={{"detail",{'R',33,34,36}},{"villagers",{-1,-1,-1}}};
        cfg.apply(previous);
        assert(!cfg.layout.actions.directRoute && cfg.layout.actions.detail[0]=='R' && cfg.layout.actions.detail[3]==36);
        prefs.actions=cfg.layout.actions;
        auto oldCard=test.values();cfg.apply(oldCard);assert(cfg.layout.actions==prefs.actions);
        assert(oldCard["actionKeys"]==previous["actionKeys"]);
        {
            auto card=test.reader.file.parent_path()/"legacy-keys-v1.json";
            auto copy=test.draft;auto key=test.binding;
            assert(PresetFiles::exportTo(card,copy,key));
            copy.display.actions=peek::ActionKeys{};
            assert(PresetFiles::importFrom(card,copy,key));
            assert(copy.display.actions==prefs.actions);
            nlohmann::json oldProfile;
            { std::ifstream in(card); in >> oldProfile; }
            for(auto name:peek::FocusOptions::names)oldProfile.erase(name);
            { std::ofstream out(card);out<<oldProfile; }
            copy.display.focus.aim=true;copy.display.focus.sameCrop=false;
            oldProfile.erase("overlayRules");
            {std::ofstream out(card);out<<oldProfile;}
            copy.display.overlays.masks[2]=17;
            auto oldFocus=copy.display.focus;
            assert(PresetFiles::importFrom(card,copy,key));
            assert(copy.display.focus==oldFocus && copy.display.overlays.masks[2]==17);
            oldProfile["frameAim"]=42;
            { std::ofstream out(card);out<<oldProfile; }
            assert(!PresetFiles::importFrom(card,copy,key));
            assert(std::filesystem::remove(card));
        }
        objectClick(Adv::keyBind(6));tap(35);
        assert(prefs.actions.directRoute && prefs.actions.detail[3]==35 && prefs.actions.detail[0]=='R');
        prefs.actions=peek::ActionKeys{};
    }
    const int keys[]={'B',165,9,'N',116,'T','O','P','U','I','G','H','Y','L','M','B','R'};
    assert(test.shortcutAt(15).packed()==('M'|(3<<8)));
    for(int i=0;i<17;++i){
        objectClick(Adv::keyClear(i));assert(!test.shortcutAt(i).key);
        objectClick(Adv::keyBind(i));assert(a.recording==i);
        if(i==10 || i>=15)ctrl(keys[i]);else tap(keys[i]);
        if(a.capturing() || test.shortcutAt(i).key!=keys[i])std::cerr<<"capture "<<i<<" "<<a.message<<std::endl;
        assert(!a.capturing() && test.shortcutAt(i).key==keys[i]);
        assert(test.shortcutAt(i).mods==int(i==10 || i>=15));
    }
    {peek::Settings cfg;cfg.apply(test.values());assert(cfg.layout.actions==prefs.actions);}
    {
        peek::Settings cfg;cfg.apply(test.values());assert(cfg.layout.census.key==prefs.census.key);
        peek::Settings old;old.apply(nlohmann::json{{"areaItems",false}});assert(!old.layout.focus.areaDrops);
        constexpr int censusDefault='M'|(3<<8);
        assert(old.layout.census.key==censusDefault);
        // Legacy profiles may have reserved Ctrl+Shift+M for a destructive command.
        old.apply(nlohmann::json{{"pinKey",77}});
        assert(old.layout.pinKey=='M' && old.layout.actions.resident(2,old.layout.pinKey)==censusDefault);
        assert(!old.layout.census.key);
        old.apply(nlohmann::json{{"toggleKey",77},{"toggleModifiers",3}});
        assert(!old.layout.census.key && old.toggleKey=='M' && old.toggleModifiers==3);
        old.apply(nlohmann::json{{"toggleKey",77},{"toggleModifiers",1}});
        assert(old.layout.census.key==censusDefault);
        old.apply(nlohmann::json{{"inspectKey",77}});
        assert(!old.layout.census.key && old.inspectKey=='M');
        old.apply(nlohmann::json{{"actionKeys",{{"release",{0,0,censusDefault}}}}});
        assert(!old.layout.census.key && old.layout.actions.release[2]==censusDefault);
        old.apply(nlohmann::json{{"actionKeys",{{"villagers",{censusDefault,-1,-1}}}}});
        assert(!old.layout.census.key && old.layout.actions.villagers[0]==censusDefault);
        old.apply(nlohmann::json{{"pinKey",77},{"actionKeys",{{"villagers",{-1,-1,0}}}}});
        assert(old.layout.census.key==censusDefault);
        old.apply(nlohmann::json{{"pinKey",77},{"mobScanKey",int('N')}});
        assert(old.layout.census.key=='N');
        old.apply(nlohmann::json{{"mobScanKey",0}});
        assert(!old.layout.census.key);
        std::cout<<"PASS: legacy census bindings keep existing toggle, inspect, note and release commands\n";
    }
    objectClick(Adv::followKeys);assert(prefs.actions.villagers==peek::ActionKeys{}.villagers);
    assert(test.shortcutAt(9).key==9 && test.shortcutAt(9).mods==2);
    objectClick(Adv::keyBind(12));ctrl(9,16);
    assert(a.capturing() && test.shortcutAt(12).key=='Y');tap(27);
    objectClick(Adv::keyBind(8));tap('T');
    assert(a.capturing() && test.shortcutAt(8).key=='U' && !a.message.empty());tap(27);assert(!a.capturing());
    objectClick(Adv::back);assert(a.tab==0);
    a.tab=Adv::villageTab;
    for(int i=0;i<12;++i){
        auto r=Adv::villageCell(i);int found=0;
        toolHelp(a,[&](Rect box){return box.hit({r.x+r.w/2,r.y+r.h/2});},[](Rect box){return box;},
            [&](Rect,auto tip){assert(tip==&peek::village::help[i]);++found;});
        assert(found==1);
    }
    {
        auto saved=prefs;
        using K=peek::OverlayKind;
        objectClick(Adv::villageRules);assert(a.tab==Adv::rulesTab);
        assert(!prefs.focus.aim && !prefs.overlays.get(K::Health,2));
        objectClick(Adv::ruleCell(0,0));
        assert(prefs.focus.aim && prefs.overlays.get(K::Block,0) && !prefs.overlays.get(K::Villager,0));
        for(int p=0;p<3;++p){
            objectClick(Adv::rulePage(p));assert(a.rulesPage==p);
            static_assert(Adv::ruleCount(0)==7 && Adv::ruleCount(1)==8 && Adv::ruleCount(2)==6);
            static_assert(Adv::ruleGroup(int(K::Iron))==1 && Adv::ruleRow(int(K::Iron))==7);
            static_assert(Adv::ruleGroup(int(K::Hopper))==2 && Adv::ruleRow(int(K::Hopper))==0);
            static_assert(Adv::ruleCell(7,0).y+Adv::ruleCell(7,0).h<=Adv::rulePage(0).y);
            for(int row=0;row<Adv::ruleCount(p);++row)for(int col=0;col<3;++col){
                auto k=K(Adv::ruleStart(p)+row);
                auto original=prefs.overlays;
                objectClick(Adv::ruleCell(row,col));
                if(!col && k==K::Survey){assert(prefs.overlays==original);continue;}
                assert(prefs.overlays.get(k,col)!=original.get(k,col));
                peek::Settings round;round.apply(test.values());assert(round.layout.overlays==prefs.overlays);
                objectClick(Adv::ruleCell(row,col));assert(prefs.overlays==original);
            }
        }
        for(int col=0;col<3;++col){
            objectClick(Adv::ruleMaster(col));
            auto state=prefs.overlays.masks[col];
            auto affected=63u<<15;assert(!(state&affected) || (state&affected)==affected);
            objectClick(Adv::ruleMaster(col));
            assert((state^prefs.overlays.masks[col])==affected);
            objectClick(Adv::conflictEntry);assert(prefs.overlays.masks[col]==state);
        }
        objectClick(Adv::ruleReset);assert(prefs.overlays.masks[2]==peek::OverlayRules{}.masks[2]);
        objectClick(Adv::back);assert(a.tab==Adv::villageTab);
        objectClick(Adv::villageFocus);assert(a.tab==Adv::focusTab);
        objectClick(Adv::focusRules);assert(a.tab==Adv::rulesTab);
        objectClick(Adv::back);assert(a.tab==Adv::focusTab);
        objectClick(Adv::back);assert(a.tab==Adv::villageTab);
        prefs=saved;
        std::cout<<"PASS: all 62 overlay switches, master columns, config and both navigation paths\n";
    }
    objectClick(Adv::villageKeys);assert(a.tab==Adv::villageTab);
    prefs=before;test.binding=savedShortcut;test.draft.key=savedDetail;
    objectClick(Adv::section(0));
    std::cout<<"PASS: 15 key rebinds, persistence, duplicate protection, single editor and 12 village tooltips\n";
    objectClick(Adv::toolsButton);
    a.endSearch();a.page=0;
    assert(mask==0);
    tap(34);assert(a.page==1);tap(33);assert(a.page==0);
    ctrl('F');ctrl('V');assert(a.query=="hopper");
    tap(8);assert(a.query=="hoppe");tap(46);assert(a.query.empty());tap(13);assert(!a.typing);
    {auto oldObjects=test.objects;
     test.objects.active=test.objects.searching=true;test.objects.query.clear();
     ctrl('V');assert(test.objects.query=="hopper");tap(8);assert(test.objects.query=="hoppe");
     tap(46);assert(test.objects.query.empty());test.objects=oldObjects;}
    std::cout<<"PASS: paging, paste into tool and target searches, erase, clear and confirm\n";
    ctrl('6');
    assert(a.page==5 && "queued Ctrl+6 lost because OS state has already changed");
    for(int c:{17,162,163})for(int base:{48,96})for(int n=1;n<=8;++n){
        a.page=n%8;
        ctrl(base+n,c);
        assert(a.page==n-1 && !a.typing && a.query.empty());
        tap(base+1);assert(a.page==n-1);
    }
    ctrl('F',162);assert(a.typing);
    tap('H');assert(a.query=="h");
    ctrl(0x67,163);assert(a.page==6 && !a.typing && a.query.empty());
    assert(event(162));assert(event(163));event(162,false);
    tap('8');assert(a.page==7);event(163,false);
    tap('3');assert(a.page==7);
    // A modified digit must not silently navigate or load a preset.
    assert(event(16));ctrl('3');event(16,false);assert(a.page==7);
    assert(event(18));ctrl('3');event(18,false);assert(a.page==7);
    test.menuModifiers.reconcile(0);
    mask=1;tap('2');mask=0;assert(a.page==1);
    auto item=Adv::option(0,1);auto tools=prefs.tools;
    objectClick(item);assert(prefs.tools!=tools);
    ctrl('Z');assert(prefs.tools==tools && a.history.empty());
    assert(event(17));test.releaseGestures();tap('7');assert(a.page==1);
    assert(event(17));test.menuModifiers.reconcile(0);
    tap('5');assert(a.page==4);
    test.menuModifiers.reconcile(0);tap('1');assert(a.page==4);
    a.page=1;
    simulatedForeground=false;
    event(17);event('4');event(17,false);assert(a.page==1);
    simulatedForeground=true;test.outOfFocus=false;
    tap('7');assert(a.page==1);
    test.until=Clock::now()-std::chrono::milliseconds(80);
    ctrl('4');assert(a.page==3);
    test.until=Clock::now()-std::chrono::seconds(1);
    assert(!event(17) && !event('5'));event(17,false);assert(a.page==3);
    test.until=oldUntil;a.page=0;test.menuModifiers.reconcile(0);
    objectClick(Adv::section(0));
    assert(prefs.tools==before.tools && prefs.appearance==before.appearance);
    std::cout<<"PASS: menu shortcuts, 48 Ctrl+digit event streams, overlap, search, undo, missed release, focus and timeout\n";
}

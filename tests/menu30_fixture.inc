// ContainerPeek 3.0 menu behavior through real click hit boxes.
{
    using A=peek::MenuAppearance;
    assert(placePause(1278,665)->scale==2.f && placePause(640,360)->scale==1.f);
    auto initial=prefs;
    auto& a=test.advanced;
    for(auto w:{160.f,320.f,512.f,638.f,1440.f,2560.f})for(auto h:{96.f,216.f,360.f,900.f,1440.f})
    for(auto pct:{75,95,100,105,150}){
        auto g=*placePause(w,h);
        auto old=g;fitDialog(g,w,h,pct);
        auto area=g.map({0,0,404,247});
        assert(g.scale>0 && area.x>=0 && area.y>=0 && area.x+area.w<=w+.001f && area.y+area.h<=h+.001f);
        auto r=g.map(Adv::appearanceEntry);
        assert(Adv::appearanceEntry.hit(g.local({r.x+r.w*.5f,r.y+r.h*.5f})));
        assert(old.entry.x==g.entry.x && old.entry.y==g.entry.y);
    }
    objectClick(Adv::toolsButton);
    auto first=Adv::option(0,0);
    objectClick(Adv::starBox(first));assert(prefs.appearance.favorite(2) && prefs.tools==initial.tools);
    objectClick(Adv::favoritesButton);assert(a.matches==1 && a.favoritesOnly && a.results[0]==0);
    assert(!Adv::canReset(prefs.tools,2));
    objectClick(first);assert(prefs.tools.on(2)!=initial.tools.on(2));
    assert(Adv::canReset(prefs.tools,2));
    objectClick(Adv::resetBox(first));assert(prefs.tools==initial.tools && !Adv::canReset(prefs.tools,2));
    objectClick(Adv::undoButton);assert(prefs.tools.on(2)!=initial.tools.on(2));
    objectClick(Adv::starBox(first));assert(!a.matches && a.favoritesOnly);
    objectClick(Adv::undoButton);assert(a.matches==1 && a.favoritesOnly);
    objectClick(Adv::searchBox);assert(!a.favoritesOnly && a.typing && a.query.empty());
    a.search("HP",Lang::English);assert(a.matches>0);
    objectClick(Adv::searchClear);assert(a.query.empty());
    a.search("村庄  HP  ",Lang::Chinese);assert(a.matches==1 && Adv::toolIds[a.results[0]]==55);
    a.endSearch();
    prefs.tools.flip(8);prefs.tools.fullPercent=66;
    auto beforeReset=prefs.tools;
    objectClick(Adv::resetCategory);assert(prefs.tools.on(2)==initial.tools.on(2) && prefs.tools.fullPercent==90 &&
                                            prefs.tools.on(8)==beforeReset.on(8));
    int previousLimit=prefs.tools.barLimit;
    prefs.tools.barLimit=96;
    objectClick(Adv::undoButton);assert(prefs.tools.barLimit==96);
    prefs.tools.barLimit=previousLimit;assert(prefs.tools==beforeReset);
    a.page=5;objectClick(Adv::mobInfoShortcut);assert(a.tab==Adv::tuneTab);objectClick(Adv::adjust(0));auto tuned=prefs.tools;
    objectClick(Adv::conflictEntry);assert(prefs.tools.places==initial.tools.places && prefs.tools.flags==beforeReset.flags);
    objectClick(Adv::adjust(0));assert(prefs.tools==tuned);objectClick(Adv::back);assert(a.tab==Adv::toolsTab);
    a.page=0;for(int i=0;i<24;++i)objectClick(first);
    assert(a.history.size()==16);a.history.clear();
    prefs.capacity=false;assert(!Adv::dependency(7,prefs).empty());
    prefs.villageLine=false;assert(!Adv::dependency(53,prefs).empty());
    prefs.transition=0;assert(!Adv::dependency(39,prefs).empty());
    prefs=initial;
    for(int id:Adv::toolIds)prefs.appearance.starred|=A::star(id);
    assert(prefs.appearance.starred==A::validStars);
    objectClick(Adv::favoritesButton);assert(a.matches==57 && a.pages()==6);
    a.turn(-1);assert(a.resultPage==5);
    objectClick(Adv::appearanceEntry);assert(a.tab==Adv::appearanceTab && !a.favoritesOnly);
    auto inc=[&](int i){auto r=Adv::personalize(i);objectClick({r.x+165,r.y,20,r.h});};
    for(int i=0;i<6;++i)inc(i);
    auto& look=prefs.appearance;
    assert(look.scale==105 && look.font==105 && look.theme==1 && look.crisp && look.edge==1 && look.surface==1);
    assert(look.fontFactor()>1 && look.rim()==A::edges[1] && look.paper()==A::papers[1] && look.menuInk(0x141a22)!=0x141a22);
    assert(prefs.scale==initial.scale);
    objectClick(Adv::guideButton);assert(a.tab==Adv::guideTab);
    objectClick(Adv::guideDone);assert(look.guided && a.tab==Adv::appearanceTab);
    peek::Settings reload;reload.apply(test.values());assert(reload.layout.appearance==look);
    objectClick(Adv::restoreLook);
    assert(look.guided && look.starred==A::validStars && look.theme==0 && look.scale==100 && look.font==100);
    objectClick(Adv::conflictsButton);assert(a.tab==Adv::appearanceTab);test.homeOpen(Adv::keyTab);assert(a.tab==Adv::keyTab && test.watchesHostKeys());
    prefs.pinKey=test.binding.key;assert(test.pinStatus(prefs.pinKey).blocked);
    assert(test.keyStatus(2).blocked && a.tab==Adv::keyTab);
    objectClick(Adv::villageEntry);assert(a.tab==Adv::villageTab);
    objectClick(Adv::diagnosticsEntry);assert(a.tab==Adv::diagnosticsTab);
    objectClick(Adv::section(0));prefs=initial;a.history.clear();
    std::cout<<"PASS: 3.0 menu 150 sizes, 57 favorites, filtered restore, 16-step undo, conflicts, live styles, tutorial, navigation\n";
}

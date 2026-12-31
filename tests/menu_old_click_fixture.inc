// Historical test controls for the original mouse and keyboard event traces.
        if(geo.map({190,217,53,19}).hit(p)){requestClick();homePage=0;advanced={};listening=false;rejected.clear();return;}
        if(geo.map(ColorPicker::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();picker.start(draft.display);return;
        }
        if(geo.map(langButton).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();choosingLanguage=true;
            langIndex=int(draft.display.language);
            return;
        }
        if(geo.map(AdvancedPage::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();advanced.categorized=false;advanced.active=true;return;
        }
        if(geo.map(ObjectPage::entry).hit(p)){
            requestClick();
            listening=failed=false;rejected.clear();objects.open(draft.display);return;
        }
        for(int i=Size;i<=OffsetY;i++) {
            auto a=Action(i);
            if(!geo.map(numberBox(a)).hit(p)) continue;
            requestClick();
            listening=failed=false;rejected.clear();layoutSavedUntil={};
            number.begin(draft,a,geo.local(p).x);
            note(86,"numeric settings input focused");
            return;
        }
        if(standalone && geo.map(arrangeButton).hit(p)) {
            requestClick();
            beginArrange();
            return;
        }
        if(pending.size()<64)
            buttons([&](Button b){
                if(!geo.map(b.box).hit(p)) return;
                requestClick();
                pending.push_back(b);
                if(!standalone) note(61,"Lamium settings control pressed");
            },draft.display.language);

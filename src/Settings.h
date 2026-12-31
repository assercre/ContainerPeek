#pragma once
#include "Sdk.h"
#include "Preview.h"

namespace peek {
struct Settings {
    std::filesystem::path file;
    std::filesystem::file_time_type last{};
    Clock::time_point next{};
    Layout layout;
    int inspectKey=164;
    int toggleKey='K',toggleModifiers=0;
    bool operatorsOnly=true;
    int interval=2;
    float range=6.f,cameraRange=15.f;
    static nlohmann::json toolkitValues(extra::Tools const& t){
        nlohmann::json out={{"flags",t.flags&extra::activeToolMask},{"durations",t.times},{"layouts",t.places}};
        if(t.showChiefBed)out["showChiefBed"]=true;
        if(t.preferPreviewHealth)out["preferPreviewHealth"]=true;
        if(t.overheadHealth)out["overheadHealth"]=true;
        if(t.barInjuredOnly)out["barInjuredOnly"]=true;
        constexpr auto defaults=extra::Tools::storageDefaults();
        if(t.signalUnits)out["signalUnits"]=t.signalUnits;
        if(t.farmRange)out["farmRange"]=t.farmRange;
        if(t.barRange!=defaults.barRange)out["barRange"]=t.barRange;
        if(t.barLimit!=defaults.barLimit)out["barLimit"]=t.barLimit;
        if(t.barScale!=defaults.barScale)out["barScale"]=t.barScale;
        if(t.barMode!=defaults.barMode)out["barMode"]=t.barMode;
        if(t.barAvoid!=defaults.barAvoid)out["barAvoid"]=t.barAvoid;
        if(t.barGroups!=defaults.barGroups)out["barGroups"]=t.barGroups;
        if(t.barFeatures!=defaults.barFeatures)out["barFeatures"]=t.barFeatures;
        if(t.barTint!=defaults.barTint)out["barTint"]=t.barTint;
        if(t.barOpacity!=defaults.barOpacity)out["barOpacity"]=t.barOpacity;
        if(t.mobInfo!=defaults.mobInfo)out["mobInfo"]=t.mobInfo;
        if(t.fullPercent!=defaults.fullPercent)out["fullPercent"]=t.fullPercent;
        return out;
    }
    // Keep the client profile separate from world data, server permissions,
    // labels from other mods and unknown extension fields in the live config.
    static void writeValues(nlohmann::json& j,Layout const& l,int inspect,int toggle,int mods,bool layoutOnly=false){
        auto rounded=[](float x){return std::round(double(x)*100000)/100000;};
        j["scale"]=rounded(l.scale);
        j["x"]=rounded(l.x); j["y"]=rounded(l.y);
        j["pivotX"]=rounded(l.pivotX); j["pivotY"]=rounded(l.pivotY);
        j["offsetX"]=rounded(l.dx); j["offsetY"]=rounded(l.dy);
        if(layoutOnly)return;
        auto const& a=l.appearance;
        if(a==MenuAppearance{})j.erase("appearance");
        else j["appearance"]={{"scale",a.scale},{"font",a.font},{"theme",a.theme},{"edge",a.edge},
            {"surface",a.surface},{"crisp",a.crisp},{"guided",a.guided},{"starred",a.starred}};
        if(l.tools==extra::Tools::storageDefaults())j.erase("toolkit");
        else j["toolkit"]=toolkitValues(l.tools);
        j["enabled"]=l.enabled;j["showHeader"]=l.showHeader;j["inspectKey"]=inspect;
        j["opacity"]=rounded(l.opacity);j["showProgress"]=l.showProgress;
        j["adaptiveColors"]=l.adaptiveColors;
        if(l.background)j["backgroundColor"]=l.background-1;
        else j.erase("backgroundColor");
        auto colors=nlohmann::json::object();
        for(size_t i=0;i<types::count;++i)if(l.backgrounds[i])
            colors[std::string(types::all[i].id)]=l.backgrounds[i]-1;
        if(!colors.empty())j["objectColors"]=std::move(colors);
        else j.erase("objectColors");
        j["freeCameraDistance"]=int(std::round(l.freeCameraDistance));
        j["toggleKey"]=toggle;j["toggleModifiers"]=mods;
        j["villageLine"]=l.villageLine;j["creakingLine"]=l.creakingLine;j["villageColor"]=l.villageColor;
        auto const& v=l.village;
        j["bedLink"]=v.bedLink;j["jobLink"]=v.jobLink;j["residentBox"]=v.residentBox;
        j["villagePanel"]=v.panel;j["villageBounds"]=v.bounds;j["villageIron"]=v.iron;
        j["villageStyle"]=v.style;j["villageFar"]=v.stationLimit;
        j["villageNotes"]=v.notes;
        j["villageWidth"]=storedLinkWidth(l.villageWidth);j["transition"]=l.transition;
        j["lastTransition"]=l.transition?l.transition:l.lastTransition;
        if(l.frameOverrides==decltype(l.frameOverrides){})j.erase("frameColors");
        else j["frameColors"]=l.frameOverrides;
        j["residentColor"]=l.residentColor;j["chiefColor"]=l.chiefColor;
        j["chiefBedColor"]=l.chiefBedColor;j["jobColor"]=l.jobColor;
        j["creakingColor"]=l.creakingColor;j["heartColor"]=l.heartColor;
        if(l.actions==ActionKeys{})j.erase("actionKeys");
        else {
            j["actionKeys"]={{"detail",l.actions.detail},{"villagers",l.actions.villagers}};
            // Preserve the old shape for strict v1 profile/card round trips.
            if(l.actions.directRoute)j["actionKeys"]["directRoute"]=true;
            if(l.actions.release!=std::array<int,3>{})j["actionKeys"]["release"]=l.actions.release;
        }
        j["pinKey"]=l.pinKey;j["villageKey"]=l.villageKey;j["viewMode"]=l.viewMode;
        j["capacity"]=l.capacity;j["highlightMatches"]=l.highlightMatches;j["machineDetails"]=l.machineDetails;j["diagnostics"]=l.diagnostics;
        j["cameraMode"]=l.cameraMode;j["flightKey"]=l.flightKey;j["flightSpeed"]=l.flightSpeed;
        j["areaDrops"]=l.focus.areaDrops;
        j["dropFilter"]=l.dropFilter.encode();
        j["areaCorners"]=l.focus.areaCorners;j["areaLinked"]=l.focus.areaLinked;
        j["linkPreview"]=l.focus.linkPreview;
        j["dropUnit"]=l.focus.dropUnit;j["resetStatsKey"]=l.resetStatsKey;
        j["itemStatsKey"]=l.itemStatsKey;j["mobStatsKey"]=l.mobStatsKey;j["hsaKey"]=l.hsaKey;
        auto const& scan=l.census;
        j["mobRadius"]=scan.radius;j["mobVertical"]=scan.vertical;
        j["mobPanelX"]=scan.x;j["mobPanelY"]=scan.y;j["mobScanKey"]=scan.key;
        j["mobChanges"]=scan.changes;j["mobOther"]=scan.other;
        j["mobRateUnit"]=scan.unit;j["mobTableRows"]=scan.rows;j["mobRangeMode"]=scan.mode;
        auto excluded=nlohmann::json::array();
        for(size_t i=0;i<types::count;i++)if(scan.excluded[i])excluded.push_back(std::string(types::all[i].id));
        j["mobExcluded"]=std::move(excluded);
        j["cameraSeparate"]=l.cameraSeparate;j["cameraLabel"]=l.cameraLabel;
        j["surveyPanelX"]=l.surveyPanel.x;
        j["surveyPanelY"]=l.surveyPanel.y;
        j["lockBarX"]=l.lockBar.x;
        j["lockBarY"]=l.lockBar.y;
        j["cameraHintX"]=l.cameraHintX;j["cameraHintY"]=l.cameraHintY;
        j["playbackRecord"]=l.playbackRecord;j["playbackPreview"]=l.playbackPreview;
        j["cameraX"]=rounded(l.cameraX);j["cameraY"]=rounded(l.cameraY);j["cameraScale"]=rounded(l.cameraScale);
        for(size_t i=0;i<std::size(FocusOptions::fields);++i)
            j[FocusOptions::names[i]]=l.focus.*FocusOptions::fields[i];
        j["overlayRules"]=l.overlays.masks;
        j["overlayStyle"]=l.overlays.tuning;
        j["outlineEnabled"]=l.outlineEnabled;j["outlineOnlyKnown"]=l.outlineOnlyKnown;
        j["outlineColor"]=l.outlineColor;j["outlineAlpha"]=rounded(l.outlineAlpha);j["outlineWidth"]=rounded(l.outlineWidth);
        auto disabled=nlohmann::json::array(),favorites=nlohmann::json::array(),collapsed=nlohmann::json::array();
        for(size_t i=0;i<types::count;++i){
            if(i!=types::spawnSetting && l.filters.disabled[i])disabled.push_back(std::string(types::all[i].id));
            if(l.favorites[i])favorites.push_back(std::string(types::all[i].id));
        }
        for(size_t i=0;i<types::Count;++i)if(l.collapsed[i])collapsed.push_back(std::string(types::groupIds[i]));
        for(size_t v=0;v<controls::count;++v)if(l.filters.materialOff[v])
            disabled.push_back(std::string(controls::variants[v].id));
        j["disabledPreviews"]=std::move(disabled);
        j["showSpawnRules"]=!l.filters.disabled[types::spawnSetting];
        j["favoritePreviews"]=std::move(favorites);
        j["collapsedGroups"]=std::move(collapsed);
    }
    void refresh() {
        auto now=Clock::now();
        if (now<next) return;
        next=now+std::chrono::seconds(1);
        std::error_code ec;
        auto modTime=std::filesystem::last_write_time(file,ec);
        if (ec || last==modTime || std::filesystem::file_size(file,ec)>16384 || ec) return;
        std::ifstream stream(file);
        if (!stream) return;
        auto j=nlohmann::json::parse(stream,nullptr,false,true);
        if (!j.is_object()) return;
        apply(j); last=modTime;
    }
    void apply(nlohmann::json const& j) {
        auto decimal=[&](char const* key,float fallback,float lo,float hi) {
            auto it=j.find(key);
            if (it==j.end() || !it->is_number()) return fallback;
            float v=it->get<float>();
            return std::isfinite(v)? std::clamp(v,lo,hi) : fallback;
        };
        Layout l;
        if(!j.empty())l.tools=extra::Tools::storageDefaults();
        if (j.contains("enabled") && j["enabled"].is_boolean()) l.enabled=j["enabled"].get<bool>();
        if (j.contains("showHeader") && j["showHeader"].is_boolean()) l.showHeader=j["showHeader"].get<bool>();
        if (j.contains("showProgress") && j["showProgress"].is_boolean()) l.showProgress=j["showProgress"].get<bool>();
        if (j.contains("adaptiveColors") && j["adaptiveColors"].is_boolean()) l.adaptiveColors=j["adaptiveColors"].get<bool>();
        auto rgb=[](nlohmann::json const& value)->unsigned{
            if(!value.is_number_integer())return 0;
            auto n=value.get<int64_t>();
            return n>=0 && n<=0xffffff?unsigned(n)+1:0;
        };
        if(auto it=j.find("backgroundColor");it!=j.end())l.background=rgb(*it);
        if(auto it=j.find("objectColors");it!=j.end() && it->is_object())
            for(auto const& [key,color]:it->items()){
                auto i=types::lookup(key);
                if(i<types::count)l.backgrounds[i]=rgb(color);
            }
        if(auto it=j.find("language");it!=j.end() && it->is_string())
            l.language=loc::parse(it->get_ref<std::string const&>());
        l.x=decimal("x",l.x,0,1);
        l.y=decimal("y",l.y,0,1);
        l.pivotX=decimal("pivotX",l.pivotX,0,1);
        l.pivotY=decimal("pivotY",l.pivotY,0,1);
        l.dx=decimal("offsetX",l.dx,-4096,4096);
        l.dy=decimal("offsetY",l.dy,-4096,4096);
        l.scale=decimal("scale",l.scale,.35f,1.5f);
        l.opacity=decimal("opacity",l.opacity,.2f,1.f);
        if(auto list=j.find("disabledPreviews");list!=j.end() && list->is_array()){
            for(auto const& key:*list)if(key.is_string()){
                auto i=types::lookup(key.get_ref<std::string const&>());
                if(i<types::count)l.filters.setGroup(i,true);
                else if(auto v=controls::find(key.get_ref<std::string const&>());v<controls::count)
                    l.filters.setMaterial(v,true);
            }
        }
        l.freeCameraDistance=std::round(decimal("freeCameraDistance",15,1,maxViewDistance));
        auto flag=[&](char const* name,bool fallback){
            auto it=j.find(name);
            return it!=j.end() && it->is_boolean()?it->get<bool>():fallback;
        };
        if(auto it=j.find("appearance");it!=j.end() && it->is_object()){
            auto& a=l.appearance;
            auto read=[&](char const* key,int& dst,int lo,int hi){
                auto v=it->find(key);
                if(v!=it->end() && v->is_number_integer())dst=int(std::clamp<int64_t>(v->get<int64_t>(),lo,hi));
            };
            read("scale",a.scale,75,150);read("font",a.font,70,125);
            read("theme",a.theme,0,2);read("edge",a.edge,0,5);read("surface",a.surface,0,3);
            if(auto v=it->find("crisp");v!=it->end() && v->is_boolean())a.crisp=v->get<bool>();
            if(auto v=it->find("guided");v!=it->end() && v->is_boolean())a.guided=v->get<bool>();
            if(auto v=it->find("starred");v!=it->end() && v->is_number_unsigned())a.starred=v->get<uint64_t>()&MenuAppearance::validStars;
        }
        l.filters.disabled.set(types::spawnSetting,!flag("showSpawnRules",false));
        l.capacity=flag("capacity",l.capacity);
        l.highlightMatches=flag("highlightMatches",j.contains("capacity")?l.capacity:l.highlightMatches);
        l.diagnostics=flag("diagnostics",l.diagnostics);
        l.machineDetails=flag("machineDetails",l.machineDetails);
        l.cameraMode=int(decimal("cameraMode",l.cameraMode,0,2));
        l.flightKey=int(decimal("flightKey",l.flightKey,0,254));
        l.flightSpeed=int(std::round(decimal("flightSpeed",l.flightSpeed,1,40)));
        l.cameraSeparate=flag("cameraSeparate",l.cameraSeparate);
        l.cameraLabel=flag("cameraLabel",l.cameraLabel);
        l.surveyPanel.x=int(decimal("surveyPanelX",l.surveyPanel.x,0,100));
        l.surveyPanel.y=int(decimal("surveyPanelY",l.surveyPanel.y,-1,100));
        l.lockBar.x=int(decimal("lockBarX",l.lockBar.x,0,100));
        l.lockBar.y=int(decimal("lockBarY",l.lockBar.y,-1,100));
        l.cameraHintX=int(decimal("cameraHintX",l.cameraHintX,0,100));
        l.cameraHintY=int(decimal("cameraHintY",l.cameraHintY,-1,100));
        l.playbackRecord=flag("playbackRecord",l.playbackRecord);
        l.playbackPreview=flag("playbackPreview",l.playbackPreview);
        l.cameraX=decimal("cameraX",l.cameraX,0,1);
        l.cameraY=decimal("cameraY",l.cameraY,0,1);
        l.cameraScale=decimal("cameraScale",l.cameraScale,.35f,1.5f);
        l.viewMode=int(decimal("viewMode",l.viewMode,0,2));
        l.villageLine=flag("villageLine",l.villageLine);
        auto& v=l.village;
        v.bedLink=flag("bedLink",v.bedLink);v.jobLink=flag("jobLink",v.jobLink);
        v.residentBox=flag("residentBox",v.residentBox);v.panel=flag("villagePanel",v.panel);
        v.bounds=flag("villageBounds",v.bounds);v.iron=flag("villageIron",v.iron);
        v.style=int(decimal("villageStyle",v.style,0,2));v.stationLimit=int(decimal("villageFar",v.stationLimit,0,64));
        v.notes=flag("villageNotes",v.notes);
        // Before independent heart links, this switch controlled both overlays.
        l.creakingLine=flag("creakingLine",l.villageLine);
        l.villageColor=unsigned(decimal("villageColor",float(l.villageColor),0,0xffffff));
        l.villageWidth=storedLinkWidth(int(decimal("villageWidth",l.villageWidth,1,4)));
        l.transition=int(decimal("transition",l.transition,0,2));
        l.lastTransition=l.transition?l.transition:int(decimal("lastTransition",1,1,2));
        if(auto a=j.find("frameColors");a!=j.end() && a->is_array() && a->size()<=l.frameOverrides.size()){
            for(size_t i=0;i<a->size();++i)if((*a)[i].is_number_unsigned() && (*a)[i]<=0x1000000)
                l.frameOverrides[i]=(*a)[i].get<unsigned>();
        }
        l.residentColor=unsigned(decimal("residentColor",float(l.residentColor),0,0xffffff));
        l.chiefColor=unsigned(decimal("chiefColor",float(l.chiefColor),0,0xffffff));
        l.chiefBedColor=unsigned(decimal("chiefBedColor",float(l.chiefBedColor),0,0xffffff));
        l.jobColor=unsigned(decimal("jobColor",float(l.jobColor),0,0xffffff));
        l.creakingColor=unsigned(decimal("creakingColor",float(l.creakingColor),0,0xffffff));
        l.heartColor=unsigned(decimal("heartColor",float(l.heartColor),0,0xffffff));
        if(auto keys=j.find("actionKeys");keys!=j.end() && keys->is_object()){
            auto loadKeys=[&](char const* name,auto& dest,bool combine){
                auto it=keys->find(name);
                if(it==keys->end() || !it->is_array() || it->size()!=dest.size())return;
                for(size_t i=0;i<dest.size();++i){
                    auto const& n=(*it)[i];
                    if(!n.is_number_integer() || n<(combine?-1:0) || n>(combine?2046:254))continue;
                    int code=n.get<int>(),key=code&255;
                    if(code<=0 || (key>=9 && key<=254 && (key<16 || key>18) && (key<160 || key>165) &&
                       key!=27 && key!=91 && key!=92 && key!=122 && !(key==115 && (code&1024))))dest[i]=code;
                }
            };
            // A pre-update detail array explicitly bound two Inspect chords. Keep
            // its modifiers until the player rebinds the alternate route action.
            auto detail=keys->find("detail");
            if(detail!=keys->end() && detail->is_array() && detail->size()==4){
                auto mode=keys->find("directRoute");
                l.actions.directRoute=mode!=keys->end() && mode->is_boolean() && mode->get<bool>();
            }
            loadKeys("detail",l.actions.detail,false);
            loadKeys("villagers",l.actions.villagers,true);
            loadKeys("release",l.actions.release,true);
            for(int& k:l.actions.release)if(k<0)k=0;
        }
        l.pinKey=int(decimal("pinKey",l.pinKey,0,254));
        l.villageKey=int(decimal("villageKey",l.villageKey,0,254));
        for(size_t i=0;i<std::size(FocusOptions::fields);++i){
            auto& option=l.focus.*FocusOptions::fields[i];
            option=flag(FocusOptions::names[i],option);
        }
        l.focus.areaDrops=flag("areaDrops",l.focus.areaItems);
        if(auto it=j.find("dropFilter");it!=j.end() && it->is_string())
            l.dropFilter=drops::Filter::decode(it->get_ref<std::string const&>(),validId);
        else l.dropFilter={};
        l.focus.areaCorners=flag("areaCorners",false);l.focus.areaLinked=flag("areaLinked",false);
        l.focus.linkPreview=flag("linkPreview",true);
        l.focus.dropUnit=int(decimal("dropUnit",2,0,2));
        auto& scan=l.census;
        scan.unit=int(decimal("mobRateUnit",scan.unit,0,2));
        scan.rows=int(decimal("mobTableRows",scan.rows,1,CensusOptions::maxRows));
        scan.mode=int(decimal("mobRangeMode",scan.mode,0,CensusOptions::automatic));
        scan.radius=int(decimal("mobRadius",scan.radius,1,32));
        scan.vertical=int(decimal("mobVertical",scan.vertical,1,16));
        scan.x=int(decimal("mobPanelX",scan.x,0,100));scan.y=int(decimal("mobPanelY",scan.y,0,100));
        scan.changes=flag("mobChanges",scan.changes);scan.other=flag("mobOther",scan.other);
        auto scanBinding=[&](char const* name,int& binding){
            int chord=int(decimal(name,binding,0,2046)),code=chord&255;
            if(!chord || (code>=9 && code<=254 && (code<16 || code>18) &&
               (code<160 || code>165) && code!=27 && code!=91 && code!=92 && code!=122 &&
               !(code==115 && (chord&1024))))binding=chord;
        };
        scanBinding("mobScanKey",scan.key);
        scanBinding("resetStatsKey",l.resetStatsKey);
        scanBinding("itemStatsKey",l.itemStatsKey);
        scanBinding("mobStatsKey",l.mobStatsKey);
        scanBinding("hsaKey",l.hsaKey);
        if(auto list=j.find("mobExcluded");list!=j.end() && list->is_array()){
            scan.excluded.reset();
            for(auto const& entry:*list)if(entry.is_string()){
                auto i=types::lookup(entry.get<std::string>());
                if(i<types::count && types::all[i].group>=types::Friendly)scan.excluded.set(i);
            }
        }
        if(auto rules=j.find("overlayRules");rules!=j.end() && rules->is_array() && rules->size()==3){
            for(int col=0;col<3;++col){
                auto const& value=(*rules)[col];
                if(value.is_number_integer() && value>=0 && value<=OverlayRules::all)
                    l.overlays.masks[col]=value.get<unsigned>();
            }
        }
        if(auto style=j.find("overlayStyle");style!=j.end() && style->is_array() && style->size()==4){
            for(int i=0;i<4;++i){
                auto const& item=(*style)[i];
                if(item.is_number_integer() && item>=OverlayRules::low(i) && item<=OverlayRules::high(i))
                    l.overlays.tuning[i]=item.get<int>();
            }
        }
        l.outlineEnabled=flag("outlineEnabled",l.outlineEnabled);
        l.outlineOnlyKnown=flag("outlineOnlyKnown",l.outlineOnlyKnown);
        l.outlineColor=unsigned(decimal("outlineColor",float(l.outlineColor),0,0xffffff));
        l.outlineAlpha=decimal("outlineAlpha",l.outlineAlpha,.1f,1);
        l.outlineWidth=std::round(decimal("outlineWidth",l.outlineWidth,1,4));
        if(auto it=j.find("favoritePreviews");it!=j.end() && it->is_array())
            for(auto const& id:*it)if(id.is_string()){
                auto i=types::lookup(id.get_ref<std::string const&>());
                if(i<types::count)l.favorites.set(i);
            }
        if(auto it=j.find("collapsedGroups");it!=j.end() && it->is_array())
            for(auto const& group:*it)if(group.is_string())
                for(size_t i=0;i<types::Count;++i)if(types::groupIds[i]==group.get_ref<std::string const&>())l.collapsed.set(i);
        if(auto it=j.find("toolkit");it!=j.end() && it->is_object()){
            auto& t=l.tools;
            auto load3=[](auto const& a,auto& dst,bool time){
                if(!a.is_array() || a.size()!=3)return;
                for(int i=0;i<3;++i)if(a[i].is_number_integer()){
                    auto value=a[i].template get<int64_t>();
                    dst[i]=int(std::clamp<int64_t>(value,time?0:(i==2?35:0),time?(i==2?240:500):(i==2?150:100)));
                }
            };
            if(auto v=it->find("flags");v!=it->end() && v->is_number_unsigned())t.flags=v->get<uint64_t>()&extra::activeToolMask;
            if(auto v=it->find("showChiefBed");v!=it->end() && v->is_boolean())t.showChiefBed=v->get<bool>();
            if(auto v=it->find("preferPreviewHealth");v!=it->end() && v->is_boolean())t.preferPreviewHealth=v->get<bool>();
            if(auto v=it->find("overheadHealth");v!=it->end() && v->is_boolean())t.overheadHealth=v->get<bool>();
            if(auto v=it->find("barInjuredOnly");v!=it->end() && v->is_boolean())t.barInjuredOnly=v->get<bool>();
            auto bounded=[&](char const* key,int& value,int low,int high){
                auto v=it->find(key);
                if(v==it->end() || !v->is_number_integer())return;
                if(v->is_number_unsigned())value=int(std::clamp<uint64_t>(v->get<uint64_t>(),low,high));
                else value=int(std::clamp<int64_t>(v->get<int64_t>(),low,high));
            };
            bounded("signalUnits",t.signalUnits,0,2);bounded("farmRange",t.farmRange,0,1);
            bounded("barRange",t.barRange,8,64);
            bounded("barLimit",t.barLimit,4,128);
            bounded("barScale",t.barScale,50,200);
            bounded("barMode",t.barMode,0,2);
            bounded("barGroups",t.barGroups,0,15);
            bounded("barFeatures",t.barFeatures,0,15);
            bounded("barTint",t.barTint,0,5);
            bounded("barOpacity",t.barOpacity,10,100);
            bounded("mobInfo",t.mobInfo,0,31);
            bounded("fullPercent",t.fullPercent,50,100);
            if(auto v=it->find("barAvoid");v!=it->end() && v->is_boolean())t.barAvoid=v->get<bool>();
            if(auto v=it->find("durations");v!=it->end())load3(*v,t.times,true);
            if(auto v=it->find("layouts");v!=it->end() && v->is_array() && v->size()==4)
                for(int i=0;i<4;++i)load3((*v)[i],t.places[i],false);
        }
        layout=l;
        inspectKey=int(decimal("inspectKey",164,0,254));
        toggleKey=int(decimal("toggleKey",'K',0,254));
        toggleModifiers=int(decimal("toggleModifiers",0,0,7));
        if(!j.contains("pinKey")){
            // A profile predating the new default may already assign Y to another action.
            // Do not displace that binding or activate two actions on the same key.
            int key=layout.pinKey;
            auto uses=[&](int code){return code>0 && (code&255)==key;};
            auto used=[&](auto const& list){return std::any_of(list.begin(),list.end(),uses);};
            if(uses(toggleKey) || uses(inspectKey) || uses(layout.flightKey) || uses(layout.villageKey) ||
               used(layout.actions.detail) || used(layout.actions.villagers) || used(layout.actions.release))layout.pinKey=0;
        }
        if(!j.contains("villageKey") && (layout.villageKey==toggleKey || layout.villageKey==inspectKey ||
           layout.villageKey==layout.pinKey || layout.villageKey==layout.flightKey))layout.villageKey=0;
        if(!j.contains("mobScanKey")){
            // Older profiles may already own Ctrl+Shift+M. M as the pin
            // key also makes this the inherited "delete note" command.
            int code=layout.census.key;
            bool taken=(code&255)==inspectKey || code==(toggleKey|(toggleModifiers<<8));
            for(int i=0;i<6;++i)taken|=code==layout.actions.resident(i,layout.pinKey);
            if(taken)layout.census.key=0;
        }
        if(int code=layout.resetStatsKey){
            bool taken=(code&255)==inspectKey || code==(toggleKey|(toggleModifiers<<8)) || code==layout.census.key ||
                       code==layout.flightKey || code==layout.pinKey || code==layout.villageKey;
            for(int i=0;i<6;++i)taken|=code==layout.actions.resident(i,layout.pinKey);
            if(taken)layout.resetStatsKey=0;
        }
        // Existing bindings win over new defaults when loading older profiles.
        auto reserveSurveyKey=[&](int& code,int other){
            if(!code)return;
            bool taken=(code&255)==inspectKey || code==(toggleKey|(toggleModifiers<<8)) ||
                code==layout.census.key || code==layout.resetStatsKey || code==other ||
                code==layout.flightKey || code==layout.pinKey || code==layout.villageKey;
            for(int i=0;i<6;++i)taken|=code==layout.actions.resident(i,layout.pinKey);
            for(int i=0;i<4;++i){
                int key=layout.actions.detail[i];
                int mod=(i==3 && layout.actions.directRoute)?0:
                    (inspectKey==164 || inspectKey==165 || inspectKey==18)?4:
                    (inspectKey==160 || inspectKey==161 || inspectKey==16)?2:
                    (inspectKey==162 || inspectKey==163 || inspectKey==17)?1:0;
                taken|=code==(key|(mod<<8));
            }
            if(taken)code=0;
        };
        if(j.contains("hsaKey")){
            if(!j.contains("itemStatsKey") && layout.itemStatsKey==layout.hsaKey)layout.itemStatsKey=0;
            if(!j.contains("mobStatsKey") && layout.mobStatsKey==layout.hsaKey)layout.mobStatsKey=0;
        }
        reserveSurveyKey(layout.itemStatsKey,j.contains("mobStatsKey") && !j.contains("itemStatsKey")?layout.mobStatsKey:0);
        reserveSurveyKey(layout.mobStatsKey,layout.itemStatsKey);
        reserveSurveyKey(layout.hsaKey,layout.itemStatsKey);
        if(layout.hsaKey==layout.mobStatsKey)layout.hsaKey=0;
        operatorsOnly=!j.contains("operatorsOnly") || !j["operatorsOnly"].is_boolean() || j["operatorsOnly"].get<bool>();
        interval=int(decimal("intervalTicks",2,1,10));
        range=decimal("maxDistance",6,1,6);
        cameraRange=decimal("cameraDistance",maxViewDistance,1,maxViewDistance);
    }
};
} // namespace peek

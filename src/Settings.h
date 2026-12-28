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
        extra::Tools defaults;
        if(t.barRange!=defaults.barRange)out["barRange"]=t.barRange;
        if(t.barLimit!=defaults.barLimit)out["barLimit"]=t.barLimit;
        if(t.barScale!=defaults.barScale)out["barScale"]=t.barScale;
        if(t.barMode!=defaults.barMode)out["barMode"]=t.barMode;
        if(t.barAvoid!=defaults.barAvoid)out["barAvoid"]=t.barAvoid;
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
        if(l.tools==extra::Tools{})j.erase("toolkit");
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
        j["villageWidth"]=storedLinkWidth(l.villageWidth);j["transition"]=l.transition;
        j["lastTransition"]=l.transition?l.transition:l.lastTransition;
        j["residentColor"]=l.residentColor;j["chiefColor"]=l.chiefColor;
        j["chiefBedColor"]=l.chiefBedColor;j["jobColor"]=l.jobColor;
        j["creakingColor"]=l.creakingColor;j["heartColor"]=l.heartColor;
        j["pinKey"]=l.pinKey;j["villageKey"]=l.villageKey;j["viewMode"]=l.viewMode;
        j["capacity"]=l.capacity;j["machineDetails"]=l.machineDetails;j["diagnostics"]=l.diagnostics;
        j["cameraMode"]=l.cameraMode;j["flightKey"]=l.flightKey;j["flightSpeed"]=l.flightSpeed;
        j["cameraSeparate"]=l.cameraSeparate;j["cameraLabel"]=l.cameraLabel;
        j["cameraX"]=rounded(l.cameraX);j["cameraY"]=rounded(l.cameraY);j["cameraScale"]=rounded(l.cameraScale);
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
        l.filters.disabled.set(types::spawnSetting,!flag("showSpawnRules",false));
        l.capacity=flag("capacity",l.capacity);
        l.diagnostics=flag("diagnostics",l.diagnostics);
        l.machineDetails=flag("machineDetails",l.machineDetails);
        l.cameraMode=int(decimal("cameraMode",l.cameraMode,0,2));
        l.flightKey=int(decimal("flightKey",l.flightKey,0,254));
        l.flightSpeed=int(std::round(decimal("flightSpeed",l.flightSpeed,1,40)));
        l.cameraSeparate=flag("cameraSeparate",l.cameraSeparate);
        l.cameraLabel=flag("cameraLabel",l.cameraLabel);
        l.cameraX=decimal("cameraX",l.cameraX,0,1);
        l.cameraY=decimal("cameraY",l.cameraY,0,1);
        l.cameraScale=decimal("cameraScale",l.cameraScale,.35f,1.5f);
        l.viewMode=int(decimal("viewMode",l.viewMode,0,2));
        l.villageLine=flag("villageLine",l.villageLine);
        // Before independent heart links, this switch controlled both overlays.
        l.creakingLine=flag("creakingLine",l.villageLine);
        l.villageColor=unsigned(decimal("villageColor",float(l.villageColor),0,0xffffff));
        l.villageWidth=storedLinkWidth(int(decimal("villageWidth",l.villageWidth,1,4)));
        l.transition=int(decimal("transition",l.transition,0,2));
        l.lastTransition=l.transition?l.transition:int(decimal("lastTransition",1,1,2));
        l.residentColor=unsigned(decimal("residentColor",float(l.residentColor),0,0xffffff));
        l.chiefColor=unsigned(decimal("chiefColor",float(l.chiefColor),0,0xffffff));
        l.chiefBedColor=unsigned(decimal("chiefBedColor",float(l.chiefBedColor),0,0xffffff));
        l.jobColor=unsigned(decimal("jobColor",float(l.jobColor),0,0xffffff));
        l.creakingColor=unsigned(decimal("creakingColor",float(l.creakingColor),0,0xffffff));
        l.heartColor=unsigned(decimal("heartColor",float(l.heartColor),0,0xffffff));
        l.pinKey=int(decimal("pinKey",l.pinKey,0,254));
        l.villageKey=int(decimal("villageKey",l.villageKey,0,254));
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
            auto bounded=[&](char const* key,int& value,int low,int high){
                auto v=it->find(key);
                if(v==it->end() || !v->is_number_integer())return;
                if(v->is_number_unsigned())value=int(std::clamp<uint64_t>(v->get<uint64_t>(),low,high));
                else value=int(std::clamp<int64_t>(v->get<int64_t>(),low,high));
            };
            bounded("barRange",t.barRange,8,64);
            bounded("barLimit",t.barLimit,4,128);
            bounded("barScale",t.barScale,50,200);
            bounded("barMode",t.barMode,0,2);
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
        if(!j.contains("villageKey") && (layout.villageKey==toggleKey || layout.villageKey==inspectKey ||
           layout.villageKey==layout.pinKey || layout.villageKey==layout.flightKey))layout.villageKey=0;
        operatorsOnly=!j.contains("operatorsOnly") || !j["operatorsOnly"].is_boolean() || j["operatorsOnly"].get<bool>();
        interval=int(decimal("intervalTicks",2,1,10));
        range=decimal("maxDistance",6,1,6);
        cameraRange=decimal("cameraDistance",maxViewDistance,1,maxViewDistance);
    }
};
} // namespace peek

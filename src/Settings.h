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
    void refresh() {
        auto now=Clock::now();
        if (now<next) return;
        next=now+std::chrono::seconds(1);
        std::error_code ec;
        auto modTime=std::filesystem::last_write_time(file,ec);
        if (ec || last==modTime || std::filesystem::file_size(file,ec)>8192 || ec) return;
        std::ifstream stream(file);
        if (!stream) return;
        auto j=nlohmann::json::parse(stream,nullptr,false,true);
        if (!j.is_object()) return;
        auto decimal=[&](char const* key,float fallback,float lo,float hi) {
            auto it=j.find(key);
            if (it==j.end() || !it->is_number()) return fallback;
            float v=it->get<float>();
            return std::isfinite(v)? std::clamp(v,lo,hi) : fallback;
        };
        Layout l;
        if (j.contains("enabled") && j["enabled"].is_boolean()) l.enabled=j["enabled"].get<bool>();
        if (j.contains("showHeader") && j["showHeader"].is_boolean()) l.showHeader=j["showHeader"].get<bool>();
        l.x=decimal("x",l.x,0,1);
        l.y=decimal("y",l.y,0,1);
        l.pivotX=decimal("pivotX",l.pivotX,0,1);
        l.pivotY=decimal("pivotY",l.pivotY,0,1);
        l.dx=decimal("offsetX",l.dx,-4096,4096);
        l.dy=decimal("offsetY",l.dy,-4096,4096);
        l.scale=decimal("scale",l.scale,.35f,1.5f);
        l.opacity=decimal("opacity",l.opacity,.2f,1.f);
        layout=l;
        inspectKey=int(decimal("inspectKey",164,0,254));
        toggleKey=int(decimal("toggleKey",'K',0,254));
        toggleModifiers=int(decimal("toggleModifiers",0,0,7));
        operatorsOnly=!j.contains("operatorsOnly") || !j["operatorsOnly"].is_boolean() || j["operatorsOnly"].get<bool>();
        interval=int(decimal("intervalTicks",2,1,10));
        range=decimal("maxDistance",6,1,6);
        cameraRange=decimal("cameraDistance",15,1,15);
        last=modTime;
    }
};
} // namespace peek

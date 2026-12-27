#pragma once
#include "Appearance.h"
#include <nlohmann/json.hpp>
namespace peek {
// Accept only direct texture references from the active JSON UI. Bindings, atlases,
// animated controls and arbitrary expressions keep the game's default nine-slice.
struct PackStyle {
    Style chest,shulker;
    bool scanned=false;
    static std::string texture(std::string path) {
        if(!path.starts_with("textures/") || path.size()>160 || path.find("..")!=path.npos) return {};
        if(path.ends_with(".png") || path.ends_with(".tga")) path.resize(path.size()-4);
        for(unsigned char ch:path) if(!(ch=='/' || ch=='-' || ch=='_' || (ch>='0' && ch<='9')
            || (ch>='A' && ch<='Z') || (ch>='a' && ch<='z'))) return {};
        return path;
    }
    // Scope roles by control name, never by e.g. the first image in the screen.
    void collect(nlohmann::json const& node,bool colored=false,int depth=0) {
        if(depth>32 || (!node.is_object() && !node.is_array()))return;
        for(auto const& [key,v]:node.items()) {
            bool box=colored || key.find("shulker")!=key.npos;
            auto& style=box?shulker:chest;
            auto role=key.substr(0,key.find('@'));
            if(role.ends_with("|default"))role.resize(role.size()-8);
            if(v.is_object() && !v.contains("uv") && !v.contains("uv_size")) {
                auto image=v.find("texture");
                if(image!=v.end() && image->is_string()) {
                    auto path=texture(image->get<std::string>());
                    if(!path.empty()) {
                        if(role=="container_background" || role=="chest_background" || role=="shulker_box_background" ||
                           role=="dialog_background_opaque" || role=="chest_panel_background")style.panel=path;
                        if(role=="cell_image" || role=="slot_background" || role=="inventory_cell_background")style.cell=path;
                    }
                }
            }
            if(v.is_string() && !role.empty() && role[0]=='$') {
                auto path=texture(v.get<std::string>());
                if(!path.empty()) {
                    if(role=="$chest_background_texture" || role=="$container_background_texture" ||
                       role=="$shulker_box_background_texture" || role=="$dialog_background_texture")style.panel=path;
                    if(role=="$cell_texture" || role=="$slot_background_texture")style.cell=path;
                }
            }
            if((role=="$title_text_color" || role=="$container_title_color") && v.is_array() && v.size()==3) {
                unsigned rgb=0;bool valid=true;
                for(auto const& c:v) {
                    if(!c.is_number() || c<0 || c>1) {valid=false;break;}
                    rgb=(rgb<<8)|unsigned(c.get<double>()*255+.5);
                }
                if(valid)style.title=rgb;
            }
            collect(v,box,depth+1);
        }
    }
    void read(std::string const& data) {
        if(data.empty() || data.size()>512*1024) return;
        auto json=nlohmann::json::parse(data,nullptr,false,true);
        if(!json.is_discarded())collect(json);
    }
    Style const& choose(bool box) const {return box?shulker:chest;}
    void finish(){
        if(shulker.panel.empty())shulker.panel=chest.panel;
        if(shulker.cell.empty())shulker.cell=chest.cell;
        if(shulker.title==0x3f3f3f)shulker.title=chest.title;
        scanned=true;
    }
};
}

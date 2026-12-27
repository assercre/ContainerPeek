#pragma once
#include "Preview.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <atomic>
#ifdef LL_PLAT_C
#include <Windows.h>
#endif

namespace peek {
#ifdef LL_PLAT_C
inline int heldModifiers() {
    return ((GetAsyncKeyState(VK_CONTROL)&0x8000)?1:0) |
           ((GetAsyncKeyState(VK_SHIFT)&0x8000)?2:0) |
           ((GetAsyncKeyState(VK_MENU)&0x8000)?4:0);
}
#endif
inline constexpr bool flightKeyReserved(int key){
    return key=='W' || key=='A' || key=='S' || key=='D' || key==32;
}
// Bedrock ActionX1 and ActionX2 are 5 and 6. ActionWheel is 4.
// These match the Windows XBUTTON virtual keys, not mouse button labels.
inline constexpr bool flightMouseKey(int key){return key==5 || key==6;}
inline constexpr int flightMouseVk(int button){return flightMouseKey(button)?button:0;}
inline int modBit(int k) {
    if(k==17 || k==162 || k==163) return 1;
    if(k==16 || k==160 || k==161) return 2;
    if(k==18 || k==164 || k==165) return 4;
    return 0;
}
struct Shortcut {
    int key='K',mods=0;
    bool operator==(Shortcut const&) const=default;
    std::string name() const {
        if(!key) return "未绑定";
        std::string n;
        if(mods&1)n+="Ctrl+";
        if(mods&2)n+="Shift+";
        if(mods&4)n+="Alt+";
        if((key>='A' && key<='Z') || (key>='0' && key<='9')) return n+char(key);
        if(key>=112 && key<=135) return n+"F"+std::to_string(key-111);
        if(key>=96 && key<=105) return n+"Num"+std::to_string(key-96);
        switch(key) {
            case 5:return n+"Mouse 4";case 6:return n+"Mouse 5";
            case 9:return n+"Tab";case 13:return n+"Enter";case 32:return n+"空格";
            case 33:return n+"PgUp";case 34:return n+"PgDn";case 35:return n+"End";case 36:return n+"Home";
            case 37:return n+"左";case 38:return n+"上";case 39:return n+"右";case 40:return n+"下";
            case 45:return n+"Ins";case 46:return n+"Del";case 186:return n+";";case 187:return n+"=";
            case 188:return n+",";case 189:return n+"-";case 190:return n+".";case 191:return n+"/";
            case 192:return n+"\x60";case 219:return n+"[";case 220:return n+"\\";case 221:return n+"]";case 222:return n+"'";
            default:return n+"VK"+std::to_string(key);
        }
    }
    bool valid() const {
        return key>=9 && key<=254 && !modBit(key) && key!=27 && key!=91 && key!=92 &&
               key!=122 && !(key==115 && (mods&4)) && mods>=0 && mods<=7;
    }
};
inline bool validFlightKey(int key){
    return flightMouseKey(key) || (!flightKeyReserved(key) && Shortcut{key,0}.valid());
}
struct KeyCheck {bool blocked=false;std::string message;};
class LamiumKeys {
    struct Binding {
        std::string id;
        std::vector<int> keys;
        int mods=0;
        bool extra=false;
    };
    std::vector<Binding> slots;
    std::filesystem::path source;
    std::filesystem::file_time_type last{};
    Clock::time_point next{};
    bool unreadable=false,loaded=false;
    double healthReach=0;
    std::string cameraText;
    // Lamium 0.11: targetHealth 0/1/2 means hearts/bar/number. None of
    // these disables health. The target card owns it even without extra
    // mob rows (targetStates) or the separate information HUD (hud).
    static double targetHealthReach(nlohmann::json const& settings){
        auto info=settings.find("information");
        if(info==settings.end() || !info->is_object())return 0;
        auto flag=[&](char const* key,bool defaultValue=false){
            auto v=info->find(key);
            return v!=info->end() && v->is_boolean()?v->get<bool>():defaultValue;
        };
        if(!flag("target") || (flag("debug") && flag("debugHideTarget",true)))return 0;
        if(flag("targetFullRange"))return std::numeric_limits<double>::infinity();
        auto range=info->find("targetDistance");
        double blocks=range!=info->end() && range->is_number()?range->get<double>():6.;
        return std::isfinite(blocks)?std::clamp(std::round(blocks),2.,64.):6.;
    }
    static bool inventoryOnly(std::string_view id) {
        for(auto name:{"sort","masscraft","showrecipes","showuses","recipefavorite","recipewanted",
                       "focussearch","takeone","takestack","recipeback"}) if(id==name)return true;
        return false;
    }
    static std::string title(std::string const& id) {
        static const std::map<std::string,std::string> labels={
            {"settings","设置"},{"openhudlayout","HUD 布局"},{"openhotkeys","快捷键"},
            {"zoom","缩放"},{"nightvision","夜视"},{"debugview","调试信息"},{"chunkborders","区块边界"},
            {"hitboxes","碰撞箱"},{"toolswitch","工具切换"},{"openworldmap","世界地图"},{"minimap","小地图"},
            {"lightoverlay","光照显示"},{"freecamera","自由相机"},{"hideeffects","隐藏效果"},
            {"edgeguard","边缘保护"},{"swapoffhand","交换副手"},{"playerlist","玩家列表"},
            {"showrecipes","查看配方"},{"showuses","查看用途"},{"recipeback","返回配方"},
            {"recipefavorite","收藏配方"},{"recipewanted","需求清单"},{"focussearch","搜索"},
            {"infohud","信息 HUD"},{"sort","整理物品"},{"freelook","自由视角"},{"targetinfo","目标信息"}};
        auto it=labels.find(id);
        if(it!=labels.end()) return it->second;
        if(id.size()>26 || !std::all_of(id.begin(),id.end(),[](unsigned char c){return c>=32 && c<127;})) return "自定义快捷键";
        return id;
    }
public:
    bool connected() const {return !source.empty();}
    bool showsHealth(double distance=0.)const{
        return connected() && loaded && !unreadable && healthReach>0 && distance>=0 && distance<=healthReach;
    }
    std::string_view cameraName()const{
        if(unreadable)return "暂时无法读取";
        return cameraText.empty()?"未绑定":std::string_view(cameraText);
    }
    void connect(std::filesystem::path path) {
        source=std::move(path);last={};next={};slots.clear();cameraText.clear();loaded=unreadable=false;healthReach=0;
        refresh(true);
    }
    bool refresh(bool force=false) {
        if(!connected())return false;
        auto now=Clock::now();
        if(!force && now<next) return false;
        next=now+std::chrono::milliseconds(500);
        std::error_code ec;
        auto stamp=std::filesystem::last_write_time(source,ec);
        bool missing=ec==std::errc::no_such_file_or_directory;
        if(!force && !unreadable && loaded && stamp==last && (!ec || missing)) return false;
        nlohmann::json j=nlohmann::json::object();
        if(!missing) {
            if(!ec && std::filesystem::file_size(source,ec)<1024*1024 && !ec) {
                std::ifstream in(source);
                j=nlohmann::json::parse(in,nullptr,false,true);
            } else j=nullptr;
            if(!j.is_object() || (j.contains("bindings") && !j["bindings"].is_object())) {
                bool changed=!unreadable;
                unreadable=true;
                return changed;
            }
        }
        // Lamium 0.11.0 saves only overrides. A valid empty list unbinds
        // an action, except for the settings opener. Keep row IDs too.
        std::map<std::string,std::vector<int>> keys={
            {"settings",{'L'}},{"zoom",{'C'}},{"debugview",{114}},{"openworldmap",{'M'}},
            {"swapoffhand",{'F'}},{"playerlist",{9}},{"chunkborders",{114,'G'}},{"hitboxes",{114,'B'}},
            {"showrecipes",{'R'}},{"showuses",{'U'}},{"recipeback",{8}},{"recipefavorite",{'A'}},
            {"recipewanted",{'W'}},{"focussearch",{17,'F'}}};
        cameraText.clear();
        if(j.contains("bindings")) for(auto const& [id,tokens]:j["bindings"].items()) {
            if(id=="freecamera" && (!tokens.is_array() || tokens.size()>8))cameraText="暂时无法读取";
            if(!tokens.is_array() || tokens.size()>8 || (tokens.empty() && id=="settings") ||
               id=="capturebreaking" || id=="resetbreaking" || id=="bossbarposition")continue;
            bool good=true;int wheels=0;
            std::vector<int> chord;
            for(auto const& t:tokens) {
                if(!t.is_object() || !t.contains("device") || !t.contains("code") || !t["code"].is_number_integer()) {good=false;break;}
                int k=t["code"].get<int>();
                if(t["device"]=="key" && k>=1 && k<=255)chord.push_back(k);
                // Lamium serializes mouse buttons as 1..5. Wheel has its
                // own device code. Keep both side buttons distinct.
                else if(t["device"]=="mouse" && k>=1 && k<=5)chord.push_back(k>=4?k+1:-1);
                else if(t["device"]=="wheel" && (k==1 || k==-1) && ++wheels==1 && id!="zoom" && id!="playerlist")chord.push_back(-1);
                else {good=false;break;}
            }
            if(id=="freecamera"){
                if(!good)cameraText="暂时无法读取";
                else if(!chord.empty()){
                    int mods=0;
                    std::string names;
                    for(size_t i=0;i<chord.size();++i){
                        int k=chord[i];
                        if(int m=modBit(k)){mods|=m;continue;}
                        if(!names.empty())names+="+";
                        if(k>0)names+=Shortcut{k,0}.name();
                        else if(tokens[i]["device"]=="wheel")names+=tokens[i]["code"]==1?"Wheel Up":"Wheel Down";
                        else names+="Mouse "+std::to_string(tokens[i]["code"].get<int>());
                    }
                    cameraText=std::string(mods&1?"Ctrl+":"")+(mods&2?"Shift+":"")+(mods&4?"Alt+":"")+names;
                    if(cameraText.ends_with('+'))cameraText.pop_back();
                }
            }
            if(good) keys[id]=std::move(chord);
        }
        slots.clear();
        for(auto const& [id,tokens]:keys) {
            if(tokens.empty())continue;
            Binding b{id};
            for(auto k:tokens) {
                if(k<0) b.extra=true;
                else if(int m=modBit(k)) b.mods|=m;
                else if(std::find(b.keys.begin(),b.keys.end(),k)==b.keys.end())b.keys.push_back(k);
            }
            slots.push_back(std::move(b));
        }
        healthReach=targetHealthReach(j);
        last=stamp; loaded=true;unreadable=false;
        return true;
    }
    KeyCheck check(Shortcut s,int inspect) const {
        if(!s.key)return {};
        if(!s.valid())return {true,"该键不能单独绑定"};
        return checkBinding(s,inspect);
    }
    KeyCheck checkFlight(int key,int inspect) const{
        if(!key)return {};
        if(flightKeyReserved(key))return {true,"请避开移动键"};
        if(!validFlightKey(key))return {true,"该键不能单独绑定"};
        return checkBinding({key,0},inspect);
    }
private:
    KeyCheck checkBinding(Shortcut s,int inspect)const{
        if(s.key==inspect) return {true,"与按住查看详情冲突"};
        if(unreadable)return {true,"Lamium 键位读取失败，暂缓使用"};
        KeyCheck warning;
        for(auto const& b:slots) {
            bool standalone=b.keys.empty() && !b.extra && b.mods && (s.mods&b.mods)==b.mods;
            if(!standalone && std::find(b.keys.begin(),b.keys.end(),s.key)==b.keys.end())continue;
            bool allMods=(s.mods&b.mods)==b.mods;
            if(!allMods && (s.mods&b.mods)!=s.mods)continue;
            if(inventoryOnly(b.id)) {
                if(warning.message.empty()) warning.message="仅背包界面有同键 · Lamium "+title(b.id);
                continue;
            }
            if(allMods && !b.extra && b.keys.size()<=1)
                return {true,"冲突 · Lamium "+title(b.id)};
            // A second ordinary key or a mouse button can be held when this key is pressed.
            if(allMods) return {true,"组合键重叠 · Lamium "+title(b.id)};
            warning.message="Lamium "+title(b.id)+" 使用更多修饰键";
        }
        return warning;
    }
};
// The input listener only records a rising edge of the configured key.
// The game HUD thread validates it and writes the switch to the config.
class TogglePress {
    std::atomic_int watch=0,request=0,down=0;
    bool flight=false;
    int packed(Shortcut s)const{
        bool valid=flight?!s.mods && validFlightKey(s.key):s.valid();
        return valid?s.key|(s.mods<<8):0;
    }
public:
    explicit TogglePress(bool forFlight=false):flight(forFlight){}
    void bind(Shortcut s) {
        int code=packed(s);
        if(watch.load()!=code && watch.exchange(code)!=code){request=0;down=0;}
    }
    bool matches(int key) const {return key>0 && (watch.load()&255)==key;}
    void observe(int key,bool pressed,int mods,bool playing) {
        if(!pressed){int old=key;down.compare_exchange_strong(old,0);return;}
        int expected=watch.load();
        if (!key || (expected&255)!=key || down.exchange(key)==key) return;
        if(playing && (expected>>8)==mods)request=expected;
    }
    bool take(Shortcut s) {
        if(!request.load())return false;
        int code=request.exchange(0);
        return code && code==packed(s);
    }
    void clear() {watch=0;down=0;request=0;}
};
inline bool saveSwitch(std::filesystem::path const& path,Shortcut key,bool enabled,bool link) {
    std::error_code ec;
    if(std::filesystem::file_size(path,ec)>16384 || ec) return false;
    std::ifstream in(path);
    auto j=nlohmann::json::parse(in,nullptr,false,true);
    in.close();
    if(!j.is_object())return false;
    if(link){
        if((j.contains("villageKey") && j["villageKey"]!=key.key) ||
           (!j.contains("villageKey") && key.key!='J'))return false;
        // Preserve the old shared preference on the first villager shortcut.
        if(!j.contains("creakingLine"))
            j["creakingLine"]=j.contains("villageLine") && j["villageLine"].is_boolean()?j["villageLine"].get<bool>():true;
        j["villageLine"]=enabled;
    }else{
        if((j.contains("toggleKey") && j["toggleKey"]!=key.key) ||
           (j.contains("toggleModifiers") && j["toggleModifiers"]!=key.mods))return false;
        j["enabled"]=enabled;
    }
    auto s=j.dump(4)+"\n";
    if(s.size()>16384)return false;
    auto tmp=path;tmp+=".toggle.tmp";
    std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
    out<<s;out.close();
    if(!out)return false;
    std::filesystem::rename(tmp,path,ec);
    return !ec;
}
inline bool saveEnabled(std::filesystem::path const& path,Shortcut key,bool enabled){
    return saveSwitch(path,key,enabled,false);
}
inline bool saveVillageLine(std::filesystem::path const& path,Shortcut key,bool enabled){
    return saveSwitch(path,key,enabled,true);
}
} // namespace peek

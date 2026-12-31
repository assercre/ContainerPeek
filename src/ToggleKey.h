#pragma once
#include "Preview.h"
#include "ConfigBackup.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <limits>
#include <utility>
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
// LL dispatches ordered key edges, sometimes a frame after the physical key
// has been released. Preserve that event order instead of sampling the whole
// chord at render time. The live high bits also cover a modifier already held
// when a new input context opened. Caps Lock's toggle bit is never a modifier.
class ChordModifiers {
    static constexpr unsigned anySide=1,left=2,right=4,keys=7,released=8,missing=16;
    std::array<std::atomic_uint,3> groups{}; // Ctrl, Shift, Alt
public:
    bool observe(int vk,bool down){
        int bit=modBit(vk);
        if(!bit)return false;
        auto& group=groups[bit==1?0:bit==2?1:2];
        unsigned side=vk<160?anySide:(vk&1)?right:left;
        auto old=group.load();
        for(;;){
            unsigned next=old&keys;
            if(down)next|=side;
            else{
                // Some input paths normalize the side only on release.
                next=side==anySide?0:next&~(anySide|side);
                if(!next)next=released;
            }
            if(group.compare_exchange_weak(old,next))return true;
        }
    }
    int snapshot(int held)const{
        for(int i=0;i<3;++i){
            auto state=groups[i].load();
            if(state&keys)held|=1<<i;
            else if(state==released)held&=~(1<<i);
        }
        return held&7;
    }
    bool active()const{return groups[0].load() || groups[1].load() || groups[2].load();}
    void reconcile(int held){
        for(int i=0;i<3;++i){
            auto& group=groups[i];
            unsigned old=group.load();
            if(!old)continue;
            // One render pass may fall between queued modifier and main key.
            // Two consecutive up samples repair a lost modifier release.
            unsigned next=old&keys;
            if(next && !(held&(1<<i)))next=(old&missing)?0:next|missing;
            if(old!=next)group.compare_exchange_strong(old,next);
        }
    }
    void clear(){for(auto& group:groups)group=0;}
};
// A whole inspection chord can arrive and release between two HUD passes.
// Publish the configured key, held keys, lost-release checks, explicit ups
// and pending actions together so a rebind cannot replay a queued command.
class InspectChords {
public:
    static constexpr int homeKey=36;
    static constexpr unsigned home=8;
private:
    // The fourth action can be either an old Inspect chord or a standalone key.
    static constexpr unsigned detail=16,actions=15,keys=31;
    // One atomic snapshot holds all five bindings and their edge state.
    // Rebinding between a key event and a frame cannot replay old input.
    using State=uint64_t;
    static constexpr State directBit=State(1)<<59;
    static constexpr State bindingBits=((State(1)<<40)-1)|directBit;
    static int actionKey(State s,int i){return int((s>>(8+8*i))&255);}
    static bool plainHome(int key,int mods,auto held){
        return !(mods & ~modBit(key)) && !held(91) && !held(92);
    }
    std::atomic<State> state{};
    static unsigned keyBit(State s,int vk){
        int key=s&255;
        if(!key)return (s&directBit) && vk && vk==actionKey(s,3)?home:0;
        if(key==vk || ((key<160 || vk<160) && modBit(key) && modBit(key)==modBit(vk)))return detail;
        if(vk)for(int i=0;i<4;++i)if(vk==actionKey(s,i))return 1u<<i;
        return 0;
    }
public:
    void clear(){state=0;}
    void bind(int key,std::array<int,4> const& actionsIn,bool direct=false){
        State binding=key>0 && key<255?unsigned(key):0;
        if(binding)for(int i=0;i<4;++i)binding|=State(actionsIn[i]&255)<<(8+8*i);
        if(direct && actionsIn[3])binding|=directBit|(State(actionsIn[3]&255)<<32);
        if((state.load()&bindingBits)!=binding)state=binding;
    }
    bool listens(int vk)const{return keyBit(state.load(),vk)!=0;}
    bool routeKey(int vk)const{return (keyBit(state.load(),vk)&(home|1u))!=0;}
    template<class Held>
    void observe(int vk,bool pressed,bool playing,Held held,int mods=0){
        State old=state.load(),binding=old&bindingBits;
        int key=old&255;
        unsigned bit=keyBit(old,vk);
        if(!bit)return;
        if(pressed && !playing){clear();return;}
        // A generic modifier event can stand for the configured side, unless
        // the only live key is explicitly the opposite one.
        if(pressed && bit==detail && vk<160 && key>=160 && !held(key) && held(key^1))return;
        do {
            unsigned down=(old>>40)&keys,miss=(old>>45)&keys,up=(old>>50)&keys,pending=(old>>55)&actions;
            if(pressed){
                bool direct=bit==home && (binding&directBit);
                bool inspecting=key && ((down&detail) || (!(up&detail) && held(key)));
                bool trigger=direct?!inspecting && plainHome(0,mods,held):
                    inspecting && (!(bit&(home|1u)) || plainHome(key,mods,held));
                if((bit&actions) && !(down&bit) && trigger)pending|=bit;
                down|=bit;up&=~bit;
            }else{down&=~bit;up|=bit;}
            miss&=~bit;
            State next=binding|(State(down|(miss<<5)|(up<<10)|(pending<<15))<<40);
            if(state.compare_exchange_weak(old,next))return;
        }while((old&bindingBits)==binding);
    }
    template<class Held>
    unsigned take(bool expanded,Held held){
        State old=state.load(),binding=old&bindingBits;
        int key=old&255;
        if((!key && !(binding&directBit)) || (!expanded && old==binding))return 0;
        unsigned physical=expanded?detail:0;
        for(int i=0;i<4;++i){
            int k=actionKey(binding,i);
            if(k && k!=key && held(k))physical|=1u<<i;
        }
        do {
            unsigned down=(old>>40)&keys,miss=(old>>45)&keys,up=(old>>50)&keys,pending=(old>>55)&actions;
            // Preserve polling when Bedrock omits a system key event. Share
            // the same latch with events, including the explicit key-up.
            auto live=physical&~up;
            unsigned fallback=(live&detail)?(live&actions)&~down:0;
            unsigned absent=down&~live;
            down=(down&~(miss&absent))|fallback;
            State next=binding|(State(down|((absent&down)<<5)|((up&physical)<<10))<<40);
            // Standalone keys require a foreground gameplay edge. Never fire
            // from a held key on returning from chat or another application.
            if(binding&directBit)fallback&=~home;
            if((fallback&(home|1u)) && !plainHome(key,(held(17)?1:0)|(held(16)?2:0)|(held(18)?4:0),held))
                fallback&=~(home|1u);
            if(state.compare_exchange_weak(old,next))return pending|fallback;
        }while((old&bindingBits)==binding);
        return 0;
    }
};
struct Shortcut {
    int key='K',mods=0;
    bool operator==(Shortcut const&) const=default;
    static Shortcut unpack(int code){return {code&255,(code>>8)&7};}
    int packed()const{return key?key|(mods<<8):0;}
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
            case 16:return "Shift";case 17:return "Ctrl";case 18:return "Alt";
            case 160:return "L Shift";case 161:return "R Shift";case 162:return "L Ctrl";
            case 163:return "R Ctrl";case 164:return "L Alt";case 165:return "R Alt";
            case 5:return n+"Mouse 4";case 6:return n+"Mouse 5";
            case 20:return n+"Caps Lock";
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
    std::filesystem::path modMenuConfig;
    std::filesystem::file_time_type menuStamp{};
    int menuKey=0;
    bool refreshModMenu(bool force){
        if(modMenuConfig.empty())return false;
        std::error_code ec;
        auto stamp=std::filesystem::last_write_time(modMenuConfig,ec);
        if(!force && stamp==menuStamp)return false;
        // ModMenuBE 0.3 uses a single Windows virtual key, F8 before its first save.
        // Keep the last valid key while the host is rewriting its configuration.
        int key=119;
        if(ec!=std::errc::no_such_file_or_directory){
            if(ec || std::filesystem::file_size(modMenuConfig,ec)>1024*1024 || ec)return false;
            std::ifstream input(modMenuConfig,std::ios::binary);
            if(!input)return false;
            auto cfg=nlohmann::json::parse(input,nullptr,false,true);
            if(!cfg.is_object())return false;
            if(auto it=cfg.find("hotkey");it!=cfg.end()){
                if(!it->is_number_integer())return false;
                auto vk=it->get<int64_t>();
                key=vk>0 && vk<=254?int(vk):0;
            }
        }
        menuStamp=stamp;
        return std::exchange(menuKey,key)!=key;
    }
    std::filesystem::file_time_type last{};
    Clock::time_point next{};
    std::string lastContents;
    bool confirmWrite=false;
    bool unreadable=false,loaded=false;
    double healthReach=0;
    float infoBottom=0,infoLeft=0;
    void readInfoHud(nlohmann::json const& settings){
        infoBottom=infoLeft=0;
        auto info=settings.find("information");
        if(info==settings.end() || !info->is_object())return;
        auto flag=[&](char const* key,bool fallback=false){
            auto v=info->find(key);
            return v!=info->end() && v->is_boolean()?v->get<bool>():fallback;
        };
        if(!flag("hud") || (flag("debug") && flag("debugHideHud",true)))return;
        auto number=[&](char const* path,float fallback){
            nlohmann::json::json_pointer key(path);
            if(!settings.contains(key) || !settings.at(key).is_number())return fallback;
            auto v=settings.at(key).get<float>();
            return std::isfinite(v)?v:fallback;
        };
        if(number("/hud/info/anchor",0)!=0)return; // Top left only.
        // Reserve optional lines even when there is no current hit or ping.
        // Changing the crosshair target should not move the other cards.
        int rows=flag("coordinates",true)+flag("biome",true)+flag("facing",true)+flag("fps",true);
        for(auto key:{"scaledCoordinates","dimension","difficulty","yaw","pitch","sprinting","frameTime",
                      "tps","mspt","light","ping","rotation","block","targetBlock","chunk","slimeChunk",
                      "speed","horizontalSpeed","verticalSpeed","time","realTime","weather","moon"})
            rows+=flag(key);
        if(!rows)return;
        float zoom=std::clamp(number("/hud/info/scale",100),25.f,400.f)/100.f;
        float line=std::clamp(number("/interface/hudRowHeight",12),9.f,16.f);
        float padding=number("/hud/info/background",0)==1?6.f:0.f;
        infoLeft=number("/hud/info/dx",0);
        infoBottom=std::ceil(std::max(0.f,number("/hud/info/dy",0))+(line*rows+padding)*zoom);
    }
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
    struct HudSpace {float inset{};int rows{};float left{};};
    HudSpace hudSpace(float w,float h,bool badge)const{
        if(!connected() || !loaded || unreadable || !infoBottom || !(w>=42 && h>=28) || infoLeft>w*.52f)return {};
        float inset=std::min({infoBottom,96.f,h*.4f});
        // Watch::show starts at y=38, then adds 6 points and 14 per reserved row.
        float top=inset+(badge?21.f:4.f);
        return {inset,top<=38?0:std::max(1,int(std::ceil((top-44)/14))),std::max(0.f,infoLeft)};
    }
    bool showsHealth(double distance=0.)const{
        return connected() && loaded && !unreadable && healthReach>0 && distance>=0 && distance<=healthReach;
    }
    std::string_view cameraName()const{
        if(unreadable)return "暂时无法读取";
        return cameraText.empty()?"未绑定":std::string_view(cameraText);
    }
    bool modMenuUses(int key)const{return key && key==menuKey;}
    void connect(std::filesystem::path path,std::filesystem::path menu={}) {
        modMenuConfig=std::move(menu);menuStamp={};menuKey=0;
        source=std::move(path);last={};next={};slots.clear();cameraText.clear();loaded=unreadable=false;healthReach=0;
        lastContents.clear();confirmWrite=false;
        refresh(true);
    }
    bool refresh(bool force=false) {
        if(!connected() && modMenuConfig.empty())return false;
        auto now=Clock::now();
        if(!force && now<next) return false;
        next=now+std::chrono::milliseconds(500);
        bool menuChanged=refreshModMenu(force);
        return (connected() && refreshLamium(force)) || menuChanged;
    }
private:
    bool refreshLamium(bool force) {
        std::error_code ec;
        auto stamp=std::filesystem::last_write_time(source,ec);
        bool missing=ec==std::errc::no_such_file_or_directory;
        // Two saves can share both the timestamp and the length. Recheck the
        // bytes once on the next poll after a change, then go back to stat only.
        bool sameStamp=!unreadable && loaded && stamp==last && (!ec || missing);
        if(!force && sameStamp && !confirmWrite)return false;
        std::string contents;
        nlohmann::json j=nlohmann::json::object();
        if(!missing) {
            auto size=ec?0:std::filesystem::file_size(source,ec);
            if(!ec && size>0 && size<1024*1024) {
                std::ifstream in(source,std::ios::binary);
                contents.resize(size);
                if(!in.read(contents.data(),contents.size()) || in.peek()!=std::char_traits<char>::eof() || in.bad())j=nullptr;
                else if(!force && sameStamp && contents==lastContents){
                    confirmWrite=false;
                    return false;
                }else j=nlohmann::json::parse(contents,nullptr,false,true);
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
        readInfoHud(j);
        confirmWrite=!missing && (force || !sameStamp || contents!=lastContents);
        lastContents=std::move(contents);
        last=stamp; loaded=true;unreadable=false;
        return true;
    }
public:
    KeyCheck check(Shortcut s,int inspect) const {
        if(!s.key)return {};
        if(!s.valid())return {true,"该键不能单独绑定"};
        return checkBinding(s,inspect);
    }
    KeyCheck checkInspect(int key)const{
        if(!key)return {};
        // A modifier is a valid hold key. Only a standalone modifier
        // binding in the host owns it, not e.g. Ctrl+F.
        if(int mods=modBit(key))return checkBinding({key,mods},0);
        return check({key,0},0);
    }
    bool pageAllowed(int key,int inspect)const{
        return key && inspect && !check({key,modBit(inspect)},inspect).blocked;
    }
    bool routeRequested(unsigned down,int inspect,int toggle,int pin,int link,int flight,
                        int primary,int other,bool direct)const{
        auto free=[&](int k,int mods){
            return k && k!=toggle && k!=pin && k!=link && k!=flight && !check({k,mods},inspect).blocked;
        };
        return ((down&1u) && free(primary,modBit(inspect))) ||
               ((down&InspectChords::home) && free(other,direct?0:modBit(inspect)));
    }
    KeyCheck checkFlight(int key,int inspect) const{
        if(!key)return {};
        if(flightKeyReserved(key))return {true,"请避开移动键"};
        if(!validFlightKey(key))return {true,"该键不能单独绑定"};
        return checkBinding({key,0},inspect);
    }
private:
    KeyCheck checkBinding(Shortcut s,int inspect)const{
        if(modMenuUses(s.key))return {true,"冲突 · ModMenuBE 模组列表"};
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
    static constexpr int lostRelease=256;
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
    int pressedKey()const{return down.load()&255;}
    void reconcile(int key,bool held){
        // A swallowed key-up must not poison the next tap. Never synthesize
        // a press, and do not touch a request waiting for the HUD to consume it.
        int old=down.load();
        if(!key || (old&255)!=key)return;
        int next=held?key:old&lostRelease?0:key|lostRelease;
        if(old!=next)down.compare_exchange_strong(old,next);
    }
    void observe(int key,bool pressed,int mods,bool playing) {
        if(!pressed){
            int old=down.load();
            while(old && (old&255)==key && !down.compare_exchange_weak(old,0)){}
            return;
        }
        int expected=watch.load();
        if (!key || (expected&255)!=key || (down.exchange(key)&255)==key) return;
        if(playing && (expected>>8)==mods)request=expected;
    }
    bool take(Shortcut s) {
        if(!request.load())return false;
        int code=request.exchange(0);
        return code && code==packed(s);
    }
    void clear() {watch=0;down=0;request=0;}
};
inline bool saveSwitch(std::filesystem::path const& path,Shortcut key,bool enabled,bool link) try{
    std::string previous;
    if(!configBackup::read(path,previous))return false;
    auto j=nlohmann::json::parse(previous,nullptr,false,true);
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
    return configBackup::replace(path,configBackup::encode(j),previous);
}catch(...){return false;}
inline bool saveEnabled(std::filesystem::path const& path,Shortcut key,bool enabled){
    return saveSwitch(path,key,enabled,false);
}
inline bool saveHsaSwitch(std::filesystem::path const& path,int key,bool enabled) try{
    std::string previous;
    if(!configBackup::read(path,previous))return false;
    auto j=nlohmann::json::parse(previous,nullptr,false,true);
    if(!j.is_object() || j.value("hsaKey",'H'|(3<<8))!=key || j.value("hsa",false)==enabled)return false;
    j["hsa"]=enabled;
    return configBackup::replace(path,configBackup::encode(j),previous);
}catch(...){return false;}
inline bool saveVillageLine(std::filesystem::path const& path,Shortcut key,bool enabled){
    return saveSwitch(path,key,enabled,true);
}
} // namespace peek

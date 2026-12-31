#pragma once
#include "ExtraData.h"
#include <array>
#include <algorithm>
namespace peek::extra {
// Saved settings and the wire format keep the original bit positions.
inline constexpr uint64_t retiredTools=bit(1)|bit(5);
inline constexpr uint64_t activeToolMask=all&~retiredTools;
// Client-only settings shared by the HUD, factory restore and its undo action.
struct BarOptions {
    enum BarGroup { Monster=1, Other=2, Villagers=4, Special=8 };
    enum BarFeature { Numbers=1, Species=2, Damage=4, LargeSpecial=8 };
    bool overheadHealth=true,barAvoid=true,barInjuredOnly=false;
    int barRange=32,barLimit=48,barScale=60,barMode=1;
    int barGroups=15,barFeatures=Numbers,barTint=5,barOpacity=100;
    bool operator==(BarOptions const&)const=default;
};
struct Tools : BarOptions {
    // Keep discovery available, but noisy overlays and area scans opt-in.
#ifdef LL_PLAT_S
    uint64_t flags=activeToolMask;
#else
    uint64_t flags=activeToolMask&~(bit(6)|bit(11)|bit(12)|bit(21)|bit(23)|bit(29)|bit(35)|bit(40)|bit(41)|bit(42)|bit(51));
#endif
    std::array<int,3> times{108,116,105};
    std::array<std::array<int,3>,4> places{{{96,85,75},{96,72,75},{92,68,75},{90,58,75}}};
    // Client presentation only. The legacy wire mask still ends at bit 52.
    bool showChiefBed=false;
    bool preferPreviewHealth=true;
    int fullPercent=90,signalUnits=0,farmRange=0;
    enum MobDetail { Conditions=1, Taming=2, Attributes=4, Wear=8, Cooldowns=16 };
    int mobInfo=Cooldowns;
    // Existing sparse configs and profile/1 cards omit these values. Keep
    // their meaning stable when changing the new-install defaults above.
    static constexpr Tools storageDefaults(){
        Tools t;
        t.preferPreviewHealth=t.overheadHealth=false;
        t.barLimit=32;t.barScale=100;t.barMode=t.barFeatures=t.barTint=0;
        return t;
    }
    static constexpr unsigned barColors[]={0xbe2835,0x228a46,0x237fbb,0xa645ba,0xd48818};
    static constexpr unsigned barShine[]={0xff7161,0x7fe864,0x63dfff,0xf793ff,0xffdd6c};
    int tint(float ratio)const{
        return barTint==5?(ratio<=.25f?0:ratio<=.5f?4:1):std::clamp(barTint,0,4);
    }
    // A separate target HUD should only suppress the preview's own health row
    // when both are showing the same mob and the user has left priority off.
    bool previewHealth(bool allowHealth,bool lamiumOnTarget,bool barDrawn=false)const{
        if(!allowHealth)return false;
        if(overheadHealth){
            if(barMode==1)return false;
            if(barMode==2)return true;
            if(barDrawn)return false;
        }
        return preferPreviewHealth || !lamiumOnTarget;
    }
    bool on(int id)const{
        if(id==53)return showChiefBed;
        if(id==54)return preferPreviewHealth;
        if(id==55)return overheadHealth;
        return enabled(flags&activeToolMask,id);
    }
    void flip(int id){
        if(id==53)showChiefBed=!showChiefBed;
        else if(id==54)preferPreviewHealth=!preferPreviewHealth;
        else if(id==55)overheadHealth=!overheadHealth;
        else flags^=bit(id)&activeToolMask;
    }
    bool operator==(Tools const&)const=default;
};
}

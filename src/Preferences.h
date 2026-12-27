#pragma once
#include "PreviewTypes.h"
#include "Language.h"
#include "ToolOptions.h"
#include <algorithm>

namespace peek {
// Physical screen pixels for HUD annotations. Camera selection uses its own control.
struct LinkWeight {float line,frame,person;};
// Keep the persisted IDs of the three working widths for older profiles.
// The menu numbers them 1..3. The retired ID 1 falls back to the old ID 2.
inline constexpr int firstLinkWidth=2,linkWidthCount=3;
inline constexpr int storedLinkWidth(int id){
    return std::clamp(id,firstLinkWidth,firstLinkWidth+linkWidthCount-1);
}
inline constexpr LinkWeight linkWeight(int level){
    constexpr LinkWeight steps[]={{1.55f,2.5f,2.8f},{2.75f,4.f,4.5f},{3.75f,5.f,5.5f}};
    static_assert(std::size(steps)==linkWidthCount);
    return steps[storedLinkWidth(level)-firstLinkWidth];
}
struct Preferences {
    extra::Tools tools;
    loc::Lang language=loc::Lang::Chinese;
    // Zero means inherit. Store an explicit RGB as RGB+1 so black is selectable.
    unsigned background=0;
    std::array<unsigned,types::count> backgrounds{};
    unsigned previewColor(size_t index,unsigned automatic)const{
        auto selected=index<types::count && backgrounds[index]?backgrounds[index]:background;
        return selected?(selected==1?0x010101u:selected-1):automatic;
    }
    int viewMode=0;
    bool capacity=true, diagnostics=false, cameraSeparate=false;
    float cameraX=.5f,cameraY=.5f,cameraScale=.72f;
    bool cameraLabel=true;
    int cameraMode=0,flightKey=0x73,flightSpeed=8; // Auto (Lamium first), built-in, Lamium only.
    unsigned outlineColor=0xffffff;
    float outlineWidth=1.f,outlineAlpha=.92f;
    bool villageLine=true,creakingLine=true;
    unsigned villageColor=0xffdf15;
    unsigned residentColor=0x3897ff,chiefColor=0x43d6ff,chiefBedColor=0xffab12,jobColor=0x3dff70;
    unsigned creakingColor=0xffcb70,heartColor=0xffad45;
    static constexpr unsigned Preferences::* linkFields[]={
        &Preferences::residentColor,&Preferences::chiefColor,&Preferences::villageColor,
        &Preferences::chiefBedColor,&Preferences::jobColor,&Preferences::creakingColor,&Preferences::heartColor
    };
    static constexpr int linkCount=int(std::size(linkFields));
    unsigned& linkColor(int row){return this->*linkFields[row];}
    unsigned linkColor(int row)const{return this->*linkFields[row];}
    int villageWidth=firstLinkWidth,transition=1,lastTransition=1;
    void toggleAnimation(){
        if(transition){lastTransition=transition;transition=0;}
        else transition=lastTransition==2?2:1;
    }
    int pinKey=0x77, villageKey='J';
    bool machineDetails=true;
    bool outlineEnabled=true,outlineOnlyKnown=false;
    std::bitset<types::count> favorites{};
    std::bitset<types::Count> collapsed{};
    bool shouldOutline(std::string_view blockId) const {
        return outlineEnabled && (!outlineOnlyKnown || types::lookup(types::key(blockId))<types::count);
    }
};
}

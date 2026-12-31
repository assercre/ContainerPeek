#pragma once
#include "PreviewTypes.h"
#include "PanelStyle.h"
#include "DropCatalog.h"
#include "Language.h"
#include "ToolOptions.h"
#include "VillageOptions.h"
#include <algorithm>
#include <cmath>

namespace peek {
// Physical screen pixels for HUD annotations. Camera selection uses its own control.
struct LinkWeight {float line,frame,person;};
// Stored IDs 2..4 keep their physical widths. ID 1 is the restored fine stroke.
inline constexpr int firstLinkWidth=1,linkWidthCount=4;
inline constexpr int storedLinkWidth(int id){
    return std::clamp(id,firstLinkWidth,firstLinkWidth+linkWidthCount-1);
}
inline constexpr LinkWeight linkWeight(int level){
    constexpr LinkWeight steps[]={{1.f,1.25f,1.5f},{1.55f,2.5f,2.8f},{2.75f,4.f,4.5f},{3.75f,5.f,5.5f}};
    static_assert(std::size(steps)==linkWidthCount);
    return steps[storedLinkWidth(level)-firstLinkWidth];
}
// Presentation options are local to this client, independent of the wire mask.
struct MenuAppearance {
    int scale=100, font=100, theme=0, edge=0, surface=0;
    bool crisp=false, guided=false;
    uint64_t starred=0;
    static constexpr uint64_t validStars=((uint64_t(1)<<59)-1)&~extra::retiredTools;
    static constexpr uint64_t star(int id){return id>0 && id<=59?uint64_t(1)<<(id-1):0;}
    bool favorite(int id) const{return (starred & star(id))!=0;}
    static constexpr unsigned edges[]={0x141414,0x1f506b,0x155544,0x99592d,0x70498e,0x42424a};
    static constexpr unsigned papers[]={0xc6c6c6,0xe3e1d7,0xc7dce3,0xb8d1be};
    float fontFactor() const{return std::clamp(font,70,125)/100.f;}
    unsigned rim() const{return edges[std::clamp(edge,0,5)];}
    unsigned paper() const{return papers[std::clamp(surface,0,3)];}
    unsigned menuInk(unsigned c)const{
        if(!theme)return c;
        // Do not touch item swatches, red warnings, selection or text.
        if(c==0x2b2c30 || c==0x141a22)return theme==1?0x172b2a:0x070c13;
        if(c==0x393c41 || c==0x383b40 || c==0x36383d || c==0x212c35)return theme==1?0x23413d:0x172330;
        if(c==0x242d38)return theme==1?0x284c44:0x182634;
        if(c==0x566372 || c==0x596575)return theme==1?0x75a99a:0x94afcb;
        if(c==0xe6e8eb || c==0xd0d1d4)return theme==1?0xc2e1d2:0xf7f9fc;
        return c;
    }
    bool operator==(MenuAppearance const&)const=default;
};
// Extra shortcut overrides are local to the client. Negative values follow
// the original Shift/Ctrl combinations on the current preview pin key.
struct ActionKeys {
    std::array<int,4> detail{36,33,34,35}; // inspect + Home/PgUp/PgDn, standalone End
    bool directRoute=true; // Existing explicit bindings retain their original second chord.
    std::array<int,3> villagers{-1,-1,-1}; // pin, paste, erase
    // Optional destructive actions never inherit a key from an older profile.
    std::array<int,3> release{}; // non-villager, targeted villager, all special
    int resident(int i,int pin)const{
        if(i>=3)return release[i-3];
        constexpr int modifiers[]={2,1,3};
        return villagers[i]<0?(pin?pin|(modifiers[i]<<8):0):villagers[i];
    }
    bool operator==(ActionKeys const&)const=default;
};
struct CensusOptions {
    static constexpr int standing=0,corners=1,automatic=2,maxRows=12;
    static constexpr float panelWidth=212,headerHeight=57,lineHeight=13,exampleHeight=headerHeight+2*lineHeight;
    // Columns shared by the real HUD and the layout editor.
    static constexpr float column[]={0,.19f,.55f,.81f,1};
    static constexpr unsigned ink[]={panelStyle::ochre,panelStyle::ink,panelStyle::blue,panelStyle::green};
    static constexpr loc::Phrase headings[]={
        {"","累计","Seen","累計","누적","Tổng"},
        {"","生物","Mob","種類","종류","Loài"},
        {"","只/秒","Mobs/s","体/秒","마리/초","Con/giây"},
        {"","只/分","Mobs/min","体/分","마리/분","Con/phút"},
        {"","只/小时","Mobs/h","体/時","마리/시간","Con/giờ"},
        {"","当前","Now","現在","현재","Hiện có"}
    };
    std::string heading(int index,loc::Lang lang)const{
        return std::string(headings[index==3?5:index==2?2+std::clamp(unit,0,2):index].get(lang));
    }
    int mode=standing,rows=7,unit=2;
    static constexpr bool selectable(size_t i){
        return i<types::count && types::all[i].group>=types::Friendly && types::all[i].id!="armor_stand" && types::all[i].id!="other_actor";
    }
    int radius=8,vertical=4,x=98,y=8;
    int key='M'|(3<<8);
    bool changes=true,other=true;
    std::bitset<types::count> excluded{};
    bool operator==(CensusOptions const&)const=default;
};
struct FocusOptions {
    bool aim=false,locked=true,flow=true,harvest=true,town=true,sameCrop=true;
    bool special=true,hideNative=true;
    bool areaItems=true,areaDrops=true,areaMobs=true,areaSmall=false,areaBox=false;
    bool areaCorners=false,areaLinked=false,linkPreview=true;
    int dropUnit=2;
    bool hsa=false,hsaBounds=false,hsaInfo=true,hsaNear=false;
    bool hsaHut=true,hsaOutpost=true,hsaMonument=true,hsaFortress=true,hsaOther=true,hsaCorner=true;
    int surveyMask()const{return int(areaItems || areaDrops)+2*int(areaMobs);}
    bool showHsa()const{return hsa && (hsaHut || hsaOutpost || hsaMonument || hsaFortress || hsaOther);}
    bool visible(bool fixed)const{return fixed?locked:aim;}
    bool operator==(FocusOptions const&)const=default;
    static constexpr bool FocusOptions::* fields[]={&FocusOptions::aim,&FocusOptions::locked,
        &FocusOptions::special,&FocusOptions::hideNative,&FocusOptions::flow,
        &FocusOptions::town,&FocusOptions::harvest,&FocusOptions::sameCrop,
        &FocusOptions::areaItems,&FocusOptions::areaMobs,&FocusOptions::areaSmall,&FocusOptions::areaBox,
        &FocusOptions::hsa,&FocusOptions::hsaBounds,&FocusOptions::hsaInfo,&FocusOptions::hsaNear,
        &FocusOptions::hsaHut,&FocusOptions::hsaOutpost,&FocusOptions::hsaMonument,&FocusOptions::hsaFortress,
        &FocusOptions::hsaOther,&FocusOptions::hsaCorner};
    static constexpr int hsaStart=12;
    static constexpr unsigned hsaColors[]={0xc8ced8,0xe59aff,0xffc259,0x4ce4ef,0xff755e};
    static constexpr char const* names[]={"frameAim","frameLocked","specialLock","hideNativeFrame",
        "lockHopperFlow","lockVillage","lockHarvest","lockSameCrop",
        "areaItems","areaMobs","areaSmall","areaBox","hsa","hsaBounds","hsaInfo","hsaNear",
        "hsaHut","hsaOutpost","hsaMonument","hsaFortress","hsaOther","hsaCorner"};
    static_assert(std::size(names)==std::size(fields) && fields[hsaStart]==&FocusOptions::hsa);
};
// Append new kinds only. The three JSON masks use this order for unlocked, locked and through walls.
enum class OverlayKind : unsigned {
    Block,Actor,Health,Creaking,Heart,HeartLink,Survey,
    Villager,Bed,Job,BedLink,JobLink,Centre,Village,
    Iron,Hopper,Flow,Dust,Harvest,Spawn,Structure,Count
};
struct OverlayRules {
    static constexpr unsigned count=unsigned(OverlayKind::Count),all=(1u<<count)-1;
    static_assert(count==21);
    static constexpr unsigned independent=(1u<<unsigned(OverlayKind::Health))|(1u<<unsigned(OverlayKind::Spawn))|(1u<<unsigned(OverlayKind::Structure));
    std::array<unsigned,3> masks{all,all,all^(1u<<unsigned(OverlayKind::Health))};
    // Alpha (%) and range (blocks) for outlines, then links. A zero range
    // keeps each overlay's own view distance, including large HSA boxes.
    std::array<int,4> tuning{100,0,100,0};
    static constexpr int low(int index){return index%2?0:10;}
    static constexpr int high(int index){return index%2?128:100;}
    static constexpr int step(int index){return index%2?4:5;}
    float opacity(bool line)const{return tuning[line?2:0]*.01f;}
    int range(bool line)const{return tuning[line?3:1];}
    bool get(OverlayKind m,int col)const{return (masks[col]&(1u<<unsigned(m)))!=0;}
    void set(OverlayKind m,int col,bool value){
        auto bit=1u<<unsigned(m);
        if(value)masks[col]|=bit;else masks[col]&=~bit;
    }
    bool shown(OverlayKind m,int col,FocusOptions const& f)const{
        return get(m,col) && (col==2 || (independent&(1u<<unsigned(m))) || f.visible(col==1));
    }
    void toggle(OverlayKind m,int col,FocusOptions& f){
        // When the old master switch is off, enabling a row opts in only that row.
        bool value=!shown(m,col,f);
        if(col<2 && !(independent&(1u<<unsigned(m))) && !f.visible(col==1)){
            masks[col]&=independent;
            (col?f.locked:f.aim)=true;
        }
        set(m,col,value);
    }
    bool operator==(OverlayRules const&)const=default;
};
struct Preferences {
    bool operator==(Preferences const&)const=default;
    FocusOptions focus;
    CensusOptions census;
    OverlayRules overlays;
    MenuAppearance appearance;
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
    bool capacity=true, highlightMatches=true, diagnostics=false, cameraSeparate=false;
    float cameraX=.5f,cameraY=.5f,cameraScale=.72f;
    bool cameraLabel=true;
    struct Anchor {
        int x=0,y=-1; // Default follows the HUD lane until explicitly placed.
        bool operator==(Anchor const&)const=default;
        float left(float w,float width)const{return 4+std::max(0.f,w-width-8)*x/100.f;}
        float top(float h,float height,float automatic)const{
            float travel=std::max(0.f,h-height-8);
            return y<0?std::clamp(automatic,4.f,4+travel):4+travel*y/100.f;
        }
        int percent(float h,float height,float automatic)const{
            return int(std::round(100*(top(h,height,automatic)-4)/std::max(1.f,h-height-8)));
        }
    } surveyPanel,lockBar;
    int cameraHintX=50,cameraHintY=-1; // -1 keeps the original crosshair offset.
    static int defaultHintPercent(float h){
        if(h<=19)return 50;
        return std::clamp(int(std::round((std::min(h-16,h*.5f+10)-3)*100/(h-19))),0,100);
    }
    std::pair<float,float> hintOrigin(float w,float h,float width)const{
        if(cameraHintY<0)return {(w-width)*.5f,std::min(h-16,h*.5f+10)};
        return {3+(w-width-6)*cameraHintX/100.f,3+(h-19)*cameraHintY/100.f};
    }
    bool playbackRecord=true,playbackPreview=true;
    int cameraMode=0,flightKey=0x73,flightSpeed=8; // Auto (Lamium first), built-in, Lamium only.
    unsigned outlineColor=0xffffff;
    float outlineWidth=1.f,outlineAlpha=.92f;
    bool villageLine=true,creakingLine=true;
    village::Options village;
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
    // First bank shares the original villager colors. Other banks may
    // inherit dynamic game colors until the user chooses an override.
    enum Frame {AimFrame=7,PinFrame,SpecialFrame,AreaFrame,CensusFrame,SelectionFrame,CenterFrame,
                TownFrame,IronFrame,RipeFrame,FarmFrame,PrimaryFlow,BackupFlow,DustFrame,
                HsaFrame,HutFrame,OutpostFrame,MonumentFrame,FortressFrame,StructureFrame,CornerFrame,
                WheatFrame,CarrotFrame,PotatoFrame,BeetFrame,PumpkinFrame,MelonFrame,
                WartFrame,CocoaFrame,BerryFrame,TorchFrame,PitcherFrame,
                ReceiverFrame,PoweredFrame,BlockedFrame,InvalidFrame,FrameCount};
    struct FrameGroup {char const* label;int begin,end;};
    static constexpr FrameGroup frameGroups[]={
        {"村民与连线",0,AimFrame},{"锁定与范围",AimFrame,TownFrame},
        {"农田与设备",TownFrame,HsaFrame},{"结构 HSA",HsaFrame,WheatFrame},
        {"田间作物",WheatFrame,WartFrame},{"其他作物",WartFrame,ReceiverFrame},
        {"状态标记",ReceiverFrame,FrameCount}
    };
    static constexpr std::string_view cropIds[]={"wheat","carrots","potatoes","beetroot","pumpkin_stem",
        "melon_stem","nether_wart","cocoa","sweet_berry_bush","torchflower_crop","pitcher_crop"};
    static_assert(std::size(cropIds)==ReceiverFrame-WheatFrame);
    static int cropFrame(std::string_view id){
        auto key=types::key(id);
        for(int i=0;i<int(std::size(cropIds));++i)if(key==cropIds[i])return WheatFrame+i;
        return RipeFrame;
    }
    static constexpr char const* frameLabels[]={
        "村民框","村长框","床头框","村长床头框","工作方块框","嘎枝框","树心框与连线",
        "指向描边","普通锁定框","特殊锁定框","范围统计框","生物检测框","两点框选","检测中心",
        "村庄范围框","刷铁机范围框","成熟作物通用色","农田范围框","漏斗 A 主路","漏斗 B 备选","红石线路标记",
        "其他生成点","女巫小屋","掠夺者前哨站","海底神殿","下界要塞","HSA 结构边界","HSA 角标",
        "小麦","胡萝卜","马铃薯","甜菜根","南瓜茎","西瓜茎",
        "下界疣","可可果","甜浆果丛","火把花","瓶子草",
        "漏斗接收端","漏斗红石锁定","漏斗断路与环路","框选超出范围"
    };
    static constexpr unsigned frameDefaults[]={
        0x68e6ff,0xffce68,0x65dfca,0x69f5bf,0xffdb85,0xffdb75,
        0x63dac5,0xffbd51,0x7cff68,0xffce68,0x59e4fc,0xffbc58,0xff5147,
        0xc8ced8,0xe59aff,0xffc259,0x4ce4ef,0xff755e,0x9ab0be,0xfff492,
        0x7cff68,0x7cff68,0x7cff68,0x7cff68,0x7cff68,0x7cff68,
        0x7cff68,0x7cff68,0x7cff68,0x7cff68,0x7cff68,
        0x7fff86,0xff903b,0xff5147,0xff7777
    };
    static_assert(std::size(frameLabels)==FrameCount && std::size(frameDefaults)==FrameCount-PinFrame);
    std::array<unsigned,FrameCount-PinFrame> frameOverrides{};
    bool customCrops()const{
        return std::any_of(frameOverrides.begin()+WheatFrame-PinFrame,frameOverrides.begin()+ReceiverFrame-PinFrame,
                           [](unsigned v){return v!=0;});
    }
    unsigned frameColor(int i,unsigned inherit=0x1000000)const{
        if(i<linkCount)return linkColor(i);
        if(i==AimFrame)return outlineColor;
        auto n=frameOverrides[i-PinFrame];
        if(!n && i>=WheatFrame && i<ReceiverFrame)n=frameOverrides[RipeFrame-PinFrame];
        return n?n-1:inherit<0x1000000?inherit:frameDefaults[i-PinFrame];
    }
    void setFrame(int i,unsigned color,bool reset=false){
        if(i<linkCount)linkColor(i)=reset?Preferences{}.linkColor(i):color;
        else if(i==AimFrame)outlineColor=reset?0xffffff:color;
        else frameOverrides[i-PinFrame]=reset?0:color+1;
    }
    int villageWidth=2,transition=1,lastTransition=1;
    void toggleAnimation(){
        if(transition){lastTransition=transition;transition=0;}
        else transition=lastTransition==2?2:1;
    }
    int pinKey='Y', villageKey='J',resetStatsKey='R'|(3<<8);
    int itemStatsKey='I'|(3<<8),mobStatsKey='N'|(3<<8),hsaKey='H'|(3<<8);
    drops::Filter dropFilter;
    ActionKeys actions;
    bool machineDetails=true;
    bool outlineEnabled=true,outlineOnlyKnown=false;
    std::bitset<types::count> favorites{};
    std::bitset<types::Count> collapsed{};
    bool shouldOutline(std::string_view blockId) const {
        return outlineEnabled && (!outlineOnlyKnown || types::lookup(types::key(blockId))<types::count);
    }
};
}

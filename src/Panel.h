#pragma once
#include "Preview.h"
#include "Appearance.h"
#include "Growth.h"
#include "InstrumentArt.h"

namespace peek {
inline std::string containerItemId(std::string_view block) {
    if (block.starts_with("minecraft:")) block.remove_prefix(10);
    else if (block.find(':')!=std::string_view::npos) return std::string(block);
    if (block=="lava_cauldron" || block=="powder_snow_cauldron") block="cauldron";
    if (block=="lit_furnace" || block=="lit_blast_furnace" || block=="lit_smoker")
        block.remove_prefix(4);
    return "minecraft:"+std::string(block);
}
// A HUD view may still render underneath an inventory or other UI.
inline bool gameplayTop(std::string_view top) {
    return top=="hud" || top=="hud.hud_screen" || top=="hud_screen" || top.starts_with("hud_screen - ");
}
struct Pointer { float x{},y{}; };
struct Cell {
    float x,y,size;
    bool contains(Pointer p) const { return p.x>=x && p.x<x+size && p.y>=y && p.y<y+size; }
};
struct TipBox {float x,y,w,h,k;};
inline TipBox fitTip(float sw,float sh,float width,float height,Pointer at,Grid const* g) {
    const float limit=std::min({g?std::clamp(g->k+.09f,.65f,1.1f):1.f,(sw-6)/width,(sh-6)/height});
    float k=limit;
    auto fit=[](float p,float span,float total){return std::clamp(p,2.f,std::max(2.f,total-span-2));};
    // Prefer the sides. If neither fits, try the space above or below the
    // entire preview. Shrink a little before allowing overlap on tiny screens.
    if(g) {
        float x=g->x,y=g->y,r=x+g->w,b=y+g->h;
        const float available[]={(sw-r-2)/(width+5),(x-2)/(width+5),
                                 (y-2)/(height+5),(sh-b-2)/(height+5)};
        int best=0;
        for(int i=0;i<4;++i) {
            if(available[i]>=limit){best=i;break;}
            if(available[i]>available[best])best=i;
        }
        if(available[best]>=limit*.76f) {
            k=std::min(k,available[best]);
            float w=width*k,h=height*k;
            float tx=best==0?r+5*k:best==1?x-5*k-w:x+(g->w-w)*.5f;
            float ty=best==2?y-5*k-h:best==3?b+5*k:at.y-10*k;
            return {fit(tx,w,sw),fit(ty,h,sh),w,h,k};
        }
    }
    float w=width*k,h=height*k;
    float x=at.x+10+w<=sw-2?at.x+10:at.x-w-10;
    if(x<2)x=at.x<sw*.5f?sw-w-2:2;
    float y=at.y-10*k;
    if(at.x>=x && at.x<=x+w)y=at.y>sh*.5f?at.y-h-8:at.y+8;
    return {fit(x,w,sw),fit(y,h,sh),w,h,k};
}
// Match a slot's recessed top/left edges. Keep the center lighter
// than an inventory slot because this surface carries small text.
template<class Fill>
inline void drawInset(Fill box,float x,float y,float w,float h,float k,unsigned tint) {
    if(w<3*k || h<3*k)return;
    box(x,y,w,h,0x434449);
    box(x+k,y+k,w-k,h-k,0xf4f4f4);
    box(x+k,y+k,w-2*k,h-2*k,tint?mix(0xb1b4b5,tint,23):0xb2b2b2);
}
template<class Fill>
inline void drawStage(Fill box,float x,float y,float k,bool grown,bool paused=false){
    if(grown){
        for(int i=0;i<3;++i)box(x+i*k,y+(4+i)*k,k,2*k,0x15512a);
        for(int i=0;i<6;++i)box(x+(3+i)*k,y+(6-i)*k,k,2*k,0x15512a);
    }else if(paused){
        for(float dx:{1.f,6.f})box(x+dx*k,y+k,2*k,7*k,0x803f1b);
    }else{
        for(float v:{0.f,8.f})box(x+k,y+v*k,7*k,k,0x384250);
        for(int i=1;i<=3;++i)for(auto row:{i,8-i}){
            box(x+i*k,y+row*k,k,k,0x384250);
            box(x+(8-i)*k,y+row*k,k,k,0x384250);
        }
        box(x+4*k,y+4*k,k,k,0x684214);
        box(x+3*k,y+7*k,3*k,k,0x845319);
    }
}
template<class Skin,class Fill>
inline void drawReady(Skin& skin,Fill box,float x,float y,float k){
    // Ask for the current pack's heart only when this row is visible.
    // An unloaded texture must not become a missing-texture square.
    if(!skin.glyph("textures/ui/heart",x,y,10*k,10*k)){
        constexpr int widths[]={3,4,9,9,7,5,3,1};
        for(int i=0;i<8;++i){
            float w=float(widths[i]);
            if(i<2){
                box(x+(4.5f-w)*k,y+(i+1)*k,w*k,k,0xe32737);
                box(x+5.5f*k,y+(i+1)*k,w*k,k,0xe32737);
            }else box(x+(10-w)*.5f*k,y+(i+1)*k,w*k,k,i<5?0xe32737:0xb61a2e);
        }
    }
}
// The inset starts at y=2 under the title and y=4 without it. Leave two
// clear units after its one-unit bevel and between the three beacon rows.
inline constexpr float beaconMargin=7.f; // 4 outer + 1 bevel + 2 clear
inline constexpr float beaconSlotTop(bool header){return header?5.f:7.f;}
inline constexpr float beaconCursorScale(float k){return std::min(k,1.15f);}
inline constexpr float effectTop(bool header,bool secondary) {
    return beaconSlotTop(header)+18+2+(secondary?14:0);
}
inline Grid infoPanel(BlockInfo info,float sw,float sh,Layout const& l) {
    float head=l.showHeader?19.f:0.f;
    // Match the furnace width. The payment slot shares the base row so that
    // long effects have the full width below it without shrinking the font.
    float width=info.beacon()?90.f:info.note()?116.f:144.f;
    float height=head+(info.beacon()?effectTop(l.showHeader,true)+12+beaconMargin:
                       info.note()?57.f:info.animal()?24.f:info.kind==InfoKind::Cauldron?38.f:34.f);
    if(pumpkinCard(info) || (!l.showHeader && info.columnHeight))height+=14.f;
    float k=std::min({std::clamp(l.scale,.35f,1.5f),(sw-4)/width,(sh-4)/height});
    // On short screens the 63-unit furnace body is height-limited first.
    if(info.beacon()) k=std::min(k,(sh-4)/(63.f+(l.showHeader?17.f:0.f)));
    width*=k;height*=k;
    auto fit=[](float at,float size,float limit) {
        return std::clamp(std::round(at),2.f,std::max(2.f,limit-size-2));
    };
    return {fit(sw*l.x+l.dx-width*l.pivotX,width,sw),fit(sh*l.y+l.dy-height*l.pivotY,height,sh),
            width,height,k,0,0,head*k,info.potion()};
}
// Use the same status-effect sprites as Bedrock. Paths are resolved against
// the current resource stack. No texture or atlas pointer crosses frames.
struct EffectSprite {
    std::string_view hud,alternate;
};
inline EffectSprite beaconSprite(unsigned id) {
    switch(id) {
        case 1:return {"textures/ui/speed_effect","textures/gui/newgui/mob_effects/speed_effect"};
        case 3:return {"textures/ui/haste_effect","textures/gui/newgui/mob_effects/haste_effect"};
        case 5:return {"textures/ui/strength_effect","textures/gui/newgui/mob_effects/strength_effect"};
        case 8:return {"textures/ui/jump_boost_effect","textures/gui/newgui/mob_effects/jump_boost_effect"};
        case 10:return {"textures/ui/regeneration_effect","textures/gui/newgui/mob_effects/regeneration_effect"};
        case 11:return {"textures/ui/resistance_effect","textures/gui/newgui/mob_effects/resistance_effect"};
        default:return {};
    }
}
inline EffectSprite rowSprite(BlockInfo s,bool secondary) {
    if(!s.beacon() || (secondary && s.a==s.b))return {};
    return beaconSprite(secondary?s.b:s.a);
}
inline Cell effectCell(Grid const& g,bool secondary) {
    return {g.x+19*g.k,g.y+g.head+effectTop(g.head>0,secondary)*g.k,12*g.k};
}
template<class Skin>
inline void drawBeaconIcons(Grid const& g,BlockInfo s,Skin& skin) {
    for(bool secondary:{false,true}) {
        auto paths=rowSprite(s,secondary);
        if(paths.hud.empty())continue;
        auto c=effectCell(g,secondary);
        if(!skin.glyph(paths.hud,c.x,c.y,c.size,c.size))
            skin.glyph(paths.alternate,c.x,c.y,c.size,c.size);
    }
}
inline Cell supportCell(Grid const& g){return {g.x+29*g.k,g.y+g.head+35*g.k,16*g.k};}
template<class Fill>
inline void supportFallback(Grid const& g,std::string_view id,Fill fill){
    auto c=supportCell(g);
    auto f=[&](int x,int y,int w,int h,unsigned rgb){fill(c.x+x*g.k,c.y+y*g.k,w*g.k,h*g.k,rgb);};
    if(id.ends_with("water") || id.ends_with("lava")){
        bool lava=id.ends_with("lava");
        f(2,3,12,11,lava?0xbb4b15:0x2559a4);
        f(2,3,12,3,lava?0xffbd27:0x86d7fd);
        f(2,6,8,8,lava?0xf67517:0x388ad6);
        return;
    }
    for(int i=2;i<14;i+=4){f(i,2,3,1,0x565d64);f(i,13,3,1,0x565d64);f(2,i,1,3,0x565d64);f(13,i,1,3,0x565d64);}
}
template<class Fill,class Label>
inline void drawInfo(Grid const& g,BlockInfo s,std::string const& caption,Fill fill,Label label,float progress=-1,bool harvest=false) {
    auto k=g.k,x=g.x,y=g.y+g.head,w=g.w/k;
    auto text=[&](float left,float top,float width,std::string line,unsigned color) {
        label(x+left*k,y+top*k,width*k,11*k,line,color);
    };
    if(s.note()) {
        text(8,5,20,s.a>=20?"调音":"音高",0x42525c);
        text(31,5,w-39,noteLabel(s.level),0x213139);
        art::draw(s.a,x+29*k,y+16*k,k,fill);
        text(8,19,20,s.a>=20?"音效":"乐器",0x42525c);
        text(48,19,w-56,instrumentName(s.a),0x202735);
        text(8,38,20,"下方",0x42525c);
        text(48,38,w-56,caption,0x262e37);
        return;
    }
    if(s.beacon()) {
        text(beaconMargin,beaconSlotTop(g.head>0)+3.5f,w-2*beaconMargin-18-2,infoName(s),0x244244);
        for(bool secondary:{false,true}) {
            float top=effectTop(g.head>0,secondary)+.5f;
            text(beaconMargin,top,10,secondary?"副":"主",0x39434a);
            float start=rowSprite(s,secondary).hud.empty()?19.f:33.f;
            text(start,top,w-start-beaconMargin,beaconLine(s,secondary),0x202735);
        }
        return;
    }
    if(s.animal()) {
        text(22,6,w-30,caption,s.a?0x713717:s.level?0x193f4d:0x124723);
        return;
    }
    if(s.plant() && !s.a){
        text(8,10,w-16,caption,0x232536);
        return;
    }
    int total=s.plant()?std::max(1,int(s.a)):s.kind==InfoKind::Compost?8:6;
    bool percent=s.plant() && total>1 && PlantStage(s.b)!=PlantStage::Segment &&
                 (s.b<uint8_t(PlantStage::Height) || pumpkinCard(s));
    if(pumpkinCard(s))text(8,30,w-16,fruitLine(s),0x25443b);
    if(percent){
        text(8,5,w-73,caption,harvest?0x135122:0x232536);
        text(w-64,5,27,std::to_string(100*s.level/total)+"%",0x24462b);
    }
    float pad=s.potion()?26.f:8.f;
    float top=s.potion()?7.f:5.f;
    if(!percent)text(pad,top,w-pad-40,caption,0x232536);
    text(w-37,top,29,std::to_string(s.level)+" / "+std::to_string(total),0x303649);
    if(s.potion())y+=4*k;
    float bar=w-16;
    fill(x+8*k,y+18*k,bar*k,8*k,0xededed);
    fill(x+8*k,y+18*k,(bar-1)*k,7*k,0x35383e);
    float segment=(bar-2)/total;
    if(progress<0)progress=s.level;
    for(int i=0;i<total;++i){
        auto at=x+(9+segment*i)*k,width=(segment-(i+1==total?0:1))*k;
        auto fraction=std::clamp(progress-i,0.f,1.f);
        fill(at,y+19*k,width,5*k,fraction>=1?meterColor(s):0x62636a);
        if(fraction>0 && fraction<1)fill(at,y+19*k,width*fraction,5*k,meterColor(s));
    }
    if(harvest){
        for(int i=0;i<3;++i)fill(x+(w-20+i)*k,y+(20+i)*k,1.5f*k,1.5f*k,0x164619);
        for(int i=1;i<=4;++i)fill(x+(w-18+i)*k,y+(22-i)*k,1.5f*k,1.5f*k,0x164619);
    }
}
inline Cell bottleCell(Grid const& g) {
    return {g.x+7*g.k,g.y+g.head+5*g.k,16*g.k};
}
inline bool saddleChestFor(Preview const& p,std::string_view id) {
    if(p.slots.size()!=16 || !entityTarget(p.target) || p.pendingLoot || p.info || p.furnace)return false;
    return livestock::saddleMount(id);
}
inline Grid saddleChestPanel(float w,float h,Layout const& l) {
    return arrange(16,w,h,l,false,true);
}
inline Grid panelFor(Preview const& p,float w,float h,Layout const& l,bool saddleChest=false) {
    if(p.info) return infoPanel(*p.info,w,h,l);
    return arrange(p.pendingLoot?5:int(p.slots.size()),w,h,l,p.furnace.has_value(),saddleChest);
}
inline Cell slotCell(Grid const& g,int i,bool furnace) {
    if(g.saddleChest) {
        // Keep slot 0 level with the middle row. Slots 1..15 retain their
        // original indices even when the saddle or some cargo slots are empty.
        float x=g.x+(g.w-(saddleChestOffset+18*g.columns)*g.k)*.5f;
        float y=g.y+g.head+4*g.k,pitch=18*g.k;
        if(!i)return {x,y+pitch,pitch};
        x+=saddleChestOffset*g.k;
        --i;
        // Add the same pitch as Cell::contains so fractional scales never
        // leave a seam or overlap between a cell and its neighbour.
        for(int col=i%g.columns;col>0;--col)x+=pitch;
        for(int row=i/g.columns;row>0;--row)y+=pitch;
        return {x,y,pitch};
    }
    if(!g.columns) return {g.x+g.w-(beaconMargin+18)*g.k,g.y+g.head+beaconSlotTop(g.head>0)*g.k,18*g.k};
    if(g.columns==1 && g.rows==1)
        return {g.x+g.w-22*g.k,g.y+4*g.k,18*g.k};
    if(!furnace && g.columns==3 && g.rows==1)
        return {g.x+g.w*.5f+(18*i-27)*g.k,g.y+g.head+4*g.k,18*g.k};
    if (furnace) {
        constexpr Cell wells[]={{4,5,18},{4,41,18},{60,19,26}};
        auto const& a=wells[std::clamp(i,0,2)];
        return {g.x+a.x*g.k,g.y+g.head+a.y*g.k,a.size*g.k};
    }
    return {g.x+g.w*.5f+(18*(i%g.columns)-9*g.columns)*g.k,g.y+g.head+(4+18*(i/g.columns))*g.k,18*g.k};
}
inline Pointer initialPointer(Grid const& g) {
    if(!g.columns) {
        auto c=g.focusBottle?bottleCell(g):slotCell(g,0,false);
        // Centre the full 9x12 arrow over the payment slot. Its hotspot is
        // the upper left pixel, so starting it at the centre clips the tail.
        float arrow=g.focusBottle?0.f:beaconCursorScale(g.k);
        return {c.x+(c.size-9*arrow)*.5f,c.y+(c.size-12*arrow)*.5f};
    }
    if(g.saddleChest || (g.columns==1 && g.rows==1)) {
        auto cell=slotCell(g,g.saddleChest?8:0,false);
        return {cell.x+cell.size*.5f,cell.y+cell.size*.5f};
    }
    return {g.x+g.w*.5f,g.y+(g.h+g.head)*.5f};
}
inline int hoverIndex(Preview const& p,Grid const& g,Pointer cursor) {
    if (!p.pendingLoot) for (int i=0;i<int(p.slots.size());++i)
        if (slotCell(g,i,p.furnace.has_value()).contains(cursor)) return i;
    return -1;
}
// A flame with a cool hollow silhouette and a warm core. Fill from the
// bottom as fuel burns. The arrow fills horizontally with each recipe.
template<class Draw>
inline void drawGauges(Grid const& g,Furnace state,Draw&& rect) {
    auto bar=[&](int x,int y,int w,int h,unsigned color) {
        if (w>0 && h>0) rect(g.x+(x-2)*g.k,g.y+g.head+y*g.k,w*g.k,h*g.k,color);
    };
    constexpr int start[]={7,6,5,5,4,2,2,1,1,1,1,2,3,4};
    constexpr int end[]={8,9,9,10,10,12,12,13,13,13,13,12,11,10};
    for (int y=0;y<flameHeight;++y) {
        bool hot=y>=flameHeight-state.fire;
        int a=start[y], b=end[y];
        bar(8+a,25+y,b-a,1,hot?0xb43b0d:0x707070);
        bar(9+a,25+y,b-a-2,1,hot?(y<7?0xffd53c:0xff8115):0x969696);
        if (hot && y>=7 && y<13) {
            int wide=(y==7||y==12)?1:(y==8?2:3);
            bar(15-wide,25+y,2*wide,1,y>=10?0xfff897:0xffcf38);
        }
    }
    for (int y=0;y<14;++y) {
        int edge=std::min(y,13-y);
        int x=edge>=4?0:14, w=16+edge-x;
        bar(29+x,25+y,w,1,edge==0||y>=10?0x797979:0x969696);
        bar(29+x,25+y,std::min(w,int(state.cook)-x),1,0xffffff);
    }
}
} // namespace peek

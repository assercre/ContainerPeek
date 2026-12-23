#pragma once
#include "Preview.h"

namespace peek {
inline std::string containerItemId(std::string_view block) {
    if (block.starts_with("minecraft:")) block.remove_prefix(10);
    else if (block.find(':')!=std::string_view::npos) return std::string(block);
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
inline Grid panelFor(Preview const& p,float w,float h,Layout const& l) {
    return arrange(p.pendingLoot?5:int(p.slots.size()),w,h,l,p.furnace.has_value());
}
inline Cell slotCell(Grid const& g,int i,bool furnace) {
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
    if(g.columns==1 && g.rows==1) {
        auto cell=slotCell(g,0,false);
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

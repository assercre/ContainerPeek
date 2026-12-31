#pragma once
#include "DevicePanel.h"
#include <string_view>

namespace peek::extra {
// IDs above 35 are local to the HUD. Never send them as tool flags.
// Select from the source row before translation, so the glyph is language independent.
inline int detailIcon(int tool,std::string_view raw){
    if(tool<8 || tool>35)return 0;
    if(tool==9){
        if(raw=="红石锁定")return 42;
        if(raw=="出口畅通" || raw=="下方可抽取")return 43;
        if(raw=="未同步" || raw=="暂无物品" || raw=="出口未加载" || raw=="出口未同步")return 44;
    }
    if(tool==21)return 39;
    if(tool>=20 && tool<=25){
        if(raw.starts_with("床") || raw=="睡眠中")return 36;
        if(raw.starts_with("工作站") || raw.starts_with("工作方块") || raw.starts_with("上次工作") ||
           raw.starts_with("已绑定工作站") || raw=="未工作")return 37;
        if(raw.starts_with("售罄"))return 41;
        if(raw.starts_with("已补货") || raw.starts_with("暂无补货记录") || raw.starts_with("今日剩余补货") || raw.starts_with("补货"))return 38;
        if(raw.starts_with("村民 "))return 40;
    }
    if(tool==34 && raw.starts_with("巢内蜜蜂"))return 45;
    return tool;
}

// All rectangles share the caller's fill batch. Origin and scale are in GUI units.
template<class Fill>
inline void paintDetail(int id,float x,float y,float k,Fill fill){
    if(!(k>0))return;
    using M=device::Mark;
    auto mark=[&](M m){device::paint(m,x,y,k,fill);};
    auto r=[&](int i,int j,int w,int h,unsigned c){fill(x+i*k,y+j*k,w*k,h*k,c);};
    constexpr unsigned ink=0x32343a,steel=0x8294a3,white=0xf2f7ef,wood=0x93512c,
                       gold=0xffc44b,red=0xe5433d,leaf=0x29744a;
    switch(id){
    case 8: // Hopper
        r(0,0,10,3,ink);r(1,1,8,1,steel);r(1,3,8,2,ink);r(2,5,6,2,ink);
        r(3,7,4,3,ink);r(2,3,5,1,steel);r(3,4,2,2,steel);r(4,6,1,3,steel);break;
    case 9:case 24: // Warning
        r(2,0,6,10,ink);r(0,2,10,6,ink);r(2,1,6,8,gold);r(1,2,8,6,gold);
        r(4,2,2,4,ink);r(4,7,2,1,ink);break;
    case 10:mark(M::Arrows);break;
    case 11: // Signal history
        r(0,1,10,8,ink);r(1,6,8,1,red);r(3,3,4,4,red);r(4,4,2,3,ink);break;
    case 12:mark(M::Clock);break;
    case 13:mark(M::Compare);break;
    case 14: // Extended piston
        r(0,1,5,8,ink);r(1,2,3,6,steel);r(2,2,1,6,gold);r(5,3,2,4,ink);
        r(5,4,2,2,wood);r(7,0,3,10,ink);r(8,1,1,8,gold);break;
    case 15: // Observer
        r(0,1,10,8,ink);r(1,2,8,6,steel);r(1,2,8,1,white);r(2,4,2,2,ink);
        r(6,4,2,2,ink);r(3,7,4,1,ink);break;
    case 16:mark(M::Craft);break;
    case 17:mark(M::Flame);break;
    case 18:mark(M::Signal);break;
    case 19: // Hopper route
        r(1,2,2,6,leaf);r(2,6,7,2,leaf);r(6,4,1,6,leaf);r(7,5,1,4,leaf);
        r(0,0,4,4,ink);r(1,1,2,2,gold);break;
    case 20:mark(M::Person);break;
    case 22:case 25:mark(M::Location);break;
    case 26: // Heart
        r(1,1,3,5,ink);r(6,1,3,5,ink);r(0,2,10,4,ink);
        for(int i=0;i<4;++i)r(1+i,6+i,8-2*i,1,ink);
        r(2,2,1,1,white);r(7,2,1,1,red);r(1,3,8,2,red);
        for(int i=0;i<3;++i)r(2+i,5+i,6-2*i,1,red);
        break;
    case 27:mark(M::Bottle);break;
    case 28: // Chestplate
        r(0,0,3,5,ink);r(7,0,3,5,ink);r(1,2,8,8,ink);
        r(1,1,1,3,white);r(8,1,1,3,white);r(2,3,6,6,0x299cac);
        r(2,3,5,4,0x70e9e7);r(2,3,2,2,white);break;
    case 29: // Loot bag
        r(2,0,6,2,ink);r(3,2,4,2,ink);r(2,4,6,6,ink);r(1,5,8,4,ink);
        r(3,0,4,1,wood);r(3,2,4,1,gold);r(2,5,6,3,wood);r(3,4,4,5,wood);
        r(4,5,2,2,gold);break;
    case 30: // Sprout
        r(4,3,2,6,leaf);r(1,2,3,4,leaf);r(6,0,3,4,leaf);
        r(1,2,2,2,0x94d347);r(6,1,2,2,0x94d347);r(1,8,8,2,wood);break;
    case 31: // Daylight
        r(4,0,2,10,wood);r(0,4,10,2,wood);
        for(int i:{1,7})for(int j:{1,7})r(i,j,2,2,wood);
        r(2,2,6,6,0xbf711d);r(3,3,4,4,gold);r(3,3,2,2,0xfff5ab);break;
    case 32: // Water
        r(4,0,2,2,ink);r(3,2,4,2,ink);r(2,4,6,5,ink);r(3,9,4,1,ink);
        r(4,2,2,3,0x3788ce);r(3,4,4,4,0x3788ce);r(4,8,2,1,0x3788ce);
        r(3,5,1,2,0x9fefff);break;
    case 33: // Bone meal
        r(3,2,4,3,ink);r(2,4,6,2,ink);r(0,6,10,3,ink);
        r(4,3,2,3,white);r(3,5,4,2,white);r(1,7,8,1,white);
        r(1,1,1,1,wood);r(8,2,1,1,wood);break;
    case 34:mark(M::Honey);break;
    case 36: // Bed
        r(0,2,10,6,ink);r(0,8,2,2,ink);r(8,8,2,2,ink);
        r(1,3,3,3,white);r(4,3,5,3,red);r(4,3,5,1,0xff8670);r(1,6,8,1,wood);break;
    case 37: // Workstation
        r(0,0,10,10,ink);r(1,1,8,8,wood);r(1,5,8,4,0xd69a51);
        r(1,4,8,1,ink);r(4,5,2,4,wood);
        for(int i:{2,6})r(i,1,2,2,gold);
        break;
    case 38: // Restocking crate
        r(0,3,10,7,ink);r(1,4,8,5,wood);r(1,5,8,1,gold);
        r(3,1,4,7,ink);r(2,2,6,3,ink);r(4,0,2,7,0x54ed86);
        r(3,1,4,2,0x54ed86);r(2,3,6,1,0x54ed86);break;
    case 21:case 39: // Trade emerald
        r(2,0,6,10,ink);r(1,2,8,6,ink);r(3,1,4,8,leaf);r(2,2,6,6,leaf);
        r(3,1,4,2,0xa9ffbb);r(2,2,2,5,0x60f19e);r(4,3,3,4,0x23bf69);
        r(3,2,2,2,white);break;
    case 23:case 35:case 40: // Statistics
        r(0,8,10,2,ink);r(1,4,2,4,leaf);r(4,1,2,7,0x236497);r(7,3,2,5,wood);
        r(1,4,2,1,0x70d270);r(4,1,2,1,0x81d6ff);r(7,3,2,1,gold);break;
    case 41: // Sold out
        r(2,0,6,10,ink);r(0,2,10,6,ink);r(2,1,6,8,0xad2525);
        r(1,2,8,6,0xad2525);r(2,4,6,2,white);break;
    case 42:mark(M::Lock);break;
    case 43:mark(M::Open);break;
    case 44:mark(M::Wait);break;
    case 45:mark(M::Bee);break;
    }
}
}

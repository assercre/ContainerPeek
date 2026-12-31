#pragma once
#include "ExtraData.h"
#include "VillageOptions.h"
#include <charconv>
#include <cmath>

namespace peek::village {
// Distinct sentinels in the existing village statistics group. Old clients
// ignore these marks and the older wire format needs no new tag.
inline constexpr unsigned minimumMark=0x564d31,maximumMark=0x564d32;
inline bool validBounds(ExtraMark const& a,ExtraMark const& b){
    auto span=[](int x,int y,int limit){return x<y && int64_t(y)-x<=limit;};
    return a.id==23 && b.id==23 && a.rgb==minimumMark && b.rgb==maximumMark &&
           a.x>=-31000000 && b.x<=31000000 && a.z>=-31000000 && b.z<=31000000 &&
           a.y>=-4096 && b.y<=4096 && span(a.x,b.x,1024) && span(a.z,b.z,1024) && span(a.y,b.y,512);
}
// Optional opaque town identifier. Never transfer a world or resident UUID.
inline constexpr unsigned townMark=0x564d33;
struct Area {
    ExtraMark lo{},hi{};
    int town{};
    bool valid()const{return validBounds(lo,hi);}
    bool same(Area const& other)const{
        if(town && other.town)return town==other.town;
        return valid() && lo==other.lo && hi==other.hi;
    }
    Area iron()const{
        if(!valid())return {};
        auto mid=[](int a,int b){return int(std::floor((double(a)+b)*.5));};
        int x=mid(lo.x,hi.x),y=mid(lo.y,hi.y),z=mid(lo.z,hi.z);
        return {{23,x-8,y-6,z-8,minimumMark},{23,x+9,y+7,z+9,maximumMark},town};
    }
};
inline Area areaOf(ExtraData const& data){
    Area result;
    for(size_t i=0;i<data.marks.size();++i){
        auto& m=data.marks[i];
        if(i && validBounds(data.marks[i-1],m)){
            result.lo=data.marks[i-1];result.hi=m;
        }
        if(m.id==23 && m.rgb==townMark && m.x>0 && m.x<=4096 && !m.y && !m.z)result.town=m.x;
    }
    return result;
}
inline void bounds(ExtraData& e,auto lo,auto hi){
    auto valid=[](auto p){return std::abs(p.x)<=31000000 && std::abs(p.y)<=4096 && std::abs(p.z)<=31000000;};
    if(!valid(lo) || !valid(hi) || e.marks.size()>30)return;
    ExtraMark a{23,int(std::floor(lo.x)),int(std::floor(lo.y)),int(std::floor(lo.z)),minimumMark};
    ExtraMark b{23,int(std::ceil(hi.x)),int(std::ceil(hi.y)),int(std::ceil(hi.z)),maximumMark};
    if(!validBounds(a,b))return;
    e.marks.push_back(a);e.marks.push_back(b);
    using std::to_string;
    e.add(23,"村界 X"+to_string(a.x)+"…"+to_string(b.x)+"  Z"+to_string(a.z)+"…"+to_string(b.z));
}
inline void growth(ExtraData& e,int ticks,bool paused){
    if(paused)e.add(24,"幼年 · 成长暂停");
    else if(ticks<0 && ticks>=-20*86400)e.add(24,"幼年 · 距成年 "+std::to_string((19-ticks)/20)+" s");
    else e.add(24,"幼年 · 暂不工作");
}
inline void levelRow(ExtraData& e,int tier){
    static constexpr char const* labels[]={"新手","学徒","老手","专家","大师"};
    if(tier>=0 && tier<5)e.add(20,"交易等级 "+std::to_string(tier+1)+"/5 · "+labels[tier]);
}
inline void ironRows(ExtraData& e,size_t residents,int occupied,int free,size_t active,bool partial){
    using std::to_string;
    e.add(23,"刷铁参考 · 村民 "+to_string(residents)+"/10 · 床 "+to_string(occupied+free)+"/20");
    e.add(23,"刷铁参考 · 已绑床 "+to_string(occupied)+"/"+to_string(residents)+
             " · 近期工作 "+to_string(active)+(partial?" · 局部":""));
    // A POI count alone cannot prove spawnability or an unobstructed platform.
    if(!partial && (residents<10 || occupied+free<20 || size_t(occupied)<residents))
        e.add(23,"刷铁参考 · 请检查人数和床位");
}
inline bool showStat(std::string_view line,Options const& options,bool statistics){
    if(line.starts_with("刷铁参考"))return options.iron;
    if(line.starts_with("村界 "))return options.bounds || options.panel;
    return statistics || options.panel;
}
inline bool farStation(std::string_view text,int threshold){
    if(threshold<=0 || !text.starts_with("工作站 ΔX") || !text.ends_with("m"))return false;
    auto space=text.rfind(' ');
    if(space==text.npos || space+2>=text.size())return false;
    auto last=text.data()+text.size()-1;
    int distance{};
    auto result=std::from_chars(text.data()+space+1,last,distance);
    return result.ec==std::errc{} && result.ptr==last && distance>threshold;
}
inline bool warning(ExtraLine const& row){
    auto text=std::string_view(row.text);
    if(row.id==21)return text.ends_with(" · 0") && text.find(" → ")!=text.npos;
    if(row.id==20)return text.starts_with("售罄 ") && !text.starts_with("售罄 0/");
    if(row.id==23)return text.ends_with("请检查人数和床位");
    return row.id==24 && (text.ends_with("未认领") || text.ends_with("认领失效") ||
                            text.ends_with("职业不符") || text.ends_with("区块未加载"));
}
inline bool jobMatches(int job,std::string_view block){
    if(block.starts_with("lit_"))block.remove_prefix(4);
    constexpr std::string_view jobs[]={"","composter","barrel","loom","fletching_table","lectern",
        "cartography_table","brewing_stand","blast_furnace","grindstone","smithing_table","smoker",
        "cauldron","stonecutter_block"};
    return job<1 || job>13 || block==jobs[job] || (job==12 && block.ends_with("_cauldron")) ||
           (job==13 && block=="stonecutter");
}
}

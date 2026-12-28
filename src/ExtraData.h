#pragma once
#include "Language.h"
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
namespace peek {
struct ExtraLine {
    int id{}; std::string text;
    bool operator==(ExtraLine const&) const=default;
};
struct ExtraMark {
    int id{},x{},y{},z{}; unsigned rgb{};
    bool operator==(ExtraMark const&) const=default;
};
struct ExtraData {
    std::vector<ExtraLine> lines;
    std::vector<ExtraMark> marks;
    int signal=-1;
    // Only the client builds local entity detail pages. Both wire profiles retain
    // the original UTF-8 byte limit.
    bool localDetails=false;
    static constexpr size_t legacyRows=24,expandedRows=96;
    bool wideDetails=false;
    size_t maxLines()const{return localDetails?512:wideDetails?expandedRows:legacyRows;}
    size_t maxBytes()const{return localDetails?512:140;}
    void partial(){
        // Keep the last offer intact. Prefer a heading over an item ID
        // or one of the special-purpose status tags in feature 26.
        constexpr std::string_view suffix=" · 局部";
        for(auto& line:lines){
            if(line.id<20 || line.id>35 || line.id==26 || line.id==28 || line.id==29)continue;
            if(line.text.ends_with(suffix))return;
            if(line.text.size()+suffix.size()>maxBytes())continue;
            line.text+=suffix;
            return;
        }
    }
    void add(int id,std::string text){
        if(id<1 || id>52 || text.empty())return;
        if(lines.size()>=maxLines()){
            if(id>=20 && id<=35)partial();
            return;
        }
        if(text.size()>maxBytes()){
            size_t cut=maxBytes()-3;
            while(cut && (static_cast<unsigned char>(text[cut])&192)==128)--cut;
            text.resize(cut);text+="…";
        }
        lines.push_back({id,std::move(text)});
    }
    // Merge whole missing groups into a display copy. A server-supplied
    // group stays authoritative, even when it has just one line.
    bool supplement(ExtraData const& local){
        if(this==&local || local.lines.empty())return false;
        auto group=[](int id){return id>=26 && id<=29?1u<<(id-26):0u;};
        unsigned missing=0xf;
        for(auto const& line:lines)missing&=~group(line.id);
        if(!missing)return false;
        auto before=lines.size();
        for(auto const& line:local.lines){
            if(!(missing&group(line.id)) || line.text.empty())continue;
            localDetails=true;
            if(lines.size()>=maxLines())break;
            add(line.id,line.text);
        }
        return lines.size()!=before;
    }
    void mark(int id,int x,int y,int z,unsigned rgb){
        if(id>=1 && id<=52 && marks.size()<32)marks.push_back({id,x,y,z,rgb&0xffffffu});
    }
    bool empty()const{return lines.empty() && marks.empty() && signal<0;}
    bool operator==(ExtraData const&)const=default;
};
namespace extra {
// Route 22 carries the default tint so older peers can still draw it.
// Only the world that owns the claims can confirm a village centre on V1's bed.
inline constexpr unsigned centreTint=0xffb638,centreOnChiefBed=0xffab12;
// Restrict the optional equipment/drop footer to hand-using mobs. A
// spectator's health bar and an animal's own inventory are independent.
inline constexpr bool handUser(std::string_view type){
    if(type.starts_with("minecraft:"))type.remove_prefix(10);
    constexpr std::string_view ids[]={"zombie","zombie_villager","zombie_villager_v2","husk","drowned",
        "zombie_pigman","zombified_piglin","piglin","piglin_brute","vindicator","pillager","witch",
        "skeleton","stray","bogged","wither_skeleton","parched","vex","allay","evocation_illager","evoker"};
    for(auto id:ids)if(type==id)return true;
    return false;
}
inline constexpr uint64_t bit(int id){return id>0 && id<=52?uint64_t{1}<<(id-1):0;}
inline constexpr bool enabled(uint64_t features,int id){return (features&bit(id))!=0;}
inline constexpr uint64_t all=(1ULL<<52)-1;
}
}

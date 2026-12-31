#pragma once
#include "Language.h"
#include <algorithm>
#include <string>
#include <unordered_map>

namespace peek::loc {
inline constexpr Phrase phrases[]={
#include "LocaleMenu.inc"
#include "LocaleMenu30.inc"
#include "LocaleTools.inc"
#include "LocaleHud30.inc"
#include "LocaleObjects.inc"
#include "LocaleStatus.inc"
#include "LocaleMobs.inc"
#include "LocalePair.inc"
#include "LocalePower.inc"
#include "LocaleSpawn.inc"
#include "LocaleHsa.inc"
};
// Phrase keys never come from the world or the network. The two small indices
// are built once and refer only to static strings in ContainerPeek.
struct Catalog {
    std::unordered_map<std::string_view,Phrase const*> exact;
    std::unordered_multimap<unsigned,Phrase const*> prefix;
    static unsigned first(std::string_view s){
        auto a=uint8_t(s.front());
        if(a<128 || s.size()<3)return a;
        return (unsigned(a)<<16)|(unsigned(uint8_t(s[1]))<<8)|uint8_t(s[2]);
    }
    Catalog(){
        exact.reserve(std::size(phrases));prefix.reserve(std::size(phrases));
        for(auto& p:phrases){exact.emplace(p.key,&p);prefix.emplace(first(p.key),&p);}
    }
    Phrase const* find(std::string_view s)const{
        auto i=exact.find(s);
        return i==exact.end()?nullptr:i->second;
    }
};
inline Catalog const& catalog(){static const Catalog data;return data;}
inline std::string_view word(std::string_view s,Lang lang){
    auto p=catalog().find(s);
    return p?p->get(lang):s;
}
// For UI-owned combinations like "燃烧剩余 15 秒". Never apply this
// function to a player name, item label, lore, pasted query or raw tooltip.
inline std::string text(std::string_view s,Lang lang){
    if(s.empty())return {};
    auto& c=catalog();
    if(auto p=c.find(s))return std::string(p->get(lang));
    std::string result;
    result.reserve(s.size());
    while(!s.empty()){
        Phrase const* best=nullptr;
        auto [it,end]=c.prefix.equal_range(Catalog::first(s));
        for(;it!=end;++it){
            auto p=it->second;
            if((!best || best->key.size()<p->key.size()) && s.starts_with(p->key))best=p;
        }
        if(best){result+=best->get(lang);s.remove_prefix(best->key.size());}
        else {
            size_t n=1;
            while(n<s.size() && (uint8_t(s[n])&0xc0)==0x80)++n;
            result+=s.substr(0,n);s.remove_prefix(n);
        }
    }
    return result;
}
inline float width(std::string_view s){
    float units=0;
    for(size_t i=0;i<s.size();){
        auto c=uint8_t(s[i]);
        if(c==0xc2 && i+2<s.size() && uint8_t(s[i+1])==0xa7){i+=3;continue;}
        if(c<128){units+=c==' '?4.f:c=='W'||c=='M'?8.f:6.5f;++i;}
        else {units+=10.f;i+=c<224?2:c<240?3:4;}
    }
    return units;
}
inline bool contains(std::string_view name,std::string_view query){
    auto fold=[](char c){return c>='A' && c<='Z'?char(c+32):c==' '||c=='-'?'_':c;};
    return std::search(name.begin(),name.end(),query.begin(),query.end(),
        [&](char a,char b){return fold(a)==fold(b);})!=name.end();
}
}

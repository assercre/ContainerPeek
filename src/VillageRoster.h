#pragma once
#include "ConfigBackup.h"
#include "ResidentKey.h"
#include "VillageOptions.h"
#include <nlohmann/json.hpp>
#include <array>
#include <map>

namespace peek::village {
struct Roster {
    // The special key owns a single villager. A new choice replaces the old one.
    std::array<ResidentKey,1> entries{};
    size_t count{};
    int dim{};
    void enter(int d){if(dim!=d){count=0;dim=d;}}
    bool remove(ResidentKey key){
        if(!count || entries[0]!=key)return false;
        entries[0]={};count=0;return true;
    }
    int toggle(ResidentKey key){
        if(!key.runtime || !key.id)return 0;
        if(count && entries[0].id==key.id){entries[0]={};count=0;return -1;}
        entries[0]=key;count=1;return 1;
    }
};
inline bool noteOK(std::string_view s){
    if(s.empty() || s.size()>96)return false;
    size_t count=0;
    bool nonSpace=false;
    while(!s.empty()){
        unsigned c=static_cast<unsigned char>(s.front());s.remove_prefix(1);
        if(++count>24 || (c>=128 && (c<194 || c>244)))return false;
        int n=c<128?0:c<224?1:c<240?2:3;
        if(n)c&=127u>>(n+1);
        for(int i=0;i<n;++i){
            if(s.empty() || (s.front()&192)!=128)return false;
            c=(c<<6)|(s.front()&63);s.remove_prefix(1);
        }
        if((n==2 && c<2048) || (n==3 && c<65536) || c>0x10ffff || (c>=0xd800 && c<=0xdfff) ||
           c<32 || (c>=127 && c<=160) || c==0xa7 || c==0xad || c==0x61c || c==0xfeff ||
           (c>=0x200b && c<=0x200f) || (c>=0x2028 && c<=0x202e) || (c>=0x2060 && c<=0x206f))return false;
        nonSpace|=c!=32 && c!=0x3000;
    }
    return nonSpace;
}
struct Notes {
    // Never include notes in Preview, the network packet, a preset or a profile.
    std::filesystem::path file;
    std::string previous,prefix;
    std::map<std::string,std::string> records;
    bool loaded=false,writable=false;
    static constexpr size_t limit=262144;
    void open(std::filesystem::path const& config,std::string const& world)try{
        *this={};loaded=true;
        // A missing world identity must not associate unrelated multiplayer sessions.
        if(world.empty() || world.size()>256 || config.empty()){writable=true;return;}
        prefix=std::to_string(world.size())+"."+world+".";
        file=config.parent_path()/"preview-villagers.json";
        if(!configBackup::read(file,previous,limit,true))return;
        if(!previous.empty()){
            auto doc=nlohmann::json::parse(previous,[](int depth,auto,auto&){
                if(depth>2)throw std::invalid_argument("Note depth");
                return true;
            },false);
            if(!doc.is_object() || doc.size()>512)return;
            std::map<std::string,std::string> checked;
            for(auto const& [key,value]:doc.items()){
                if(key.empty() || key.size()>300 || !value.is_string())return;
                auto const& s=value.get_ref<std::string const&>();
                if(!noteOK(s))return;
                checked.emplace(key,s);
            }
            records=std::move(checked);
        }
        writable=true;
    }catch(...){writable=false;}
    std::string const& get(int64_t id)const{
        static std::string const empty;
        auto it=records.find(prefix+std::to_string(id));
        return it==records.end()?empty:it->second;
    }
    bool edit(int64_t id,std::string const& text,bool erase=false)try{
        if(!id || !writable || (!erase && !noteOK(text)))return false;
        auto next=records;
        auto key=prefix+std::to_string(id);
        if(erase){
            if(!next.erase(key))return false;
        }else next[key]=text;
        if(next.size()>512)return false;
        if(!file.empty()){
            auto data=nlohmann::json(next).dump(2)+"\n";
            if(!configBackup::replace(file,data,previous,limit))return false;
            previous=std::move(data);
        }
        records=std::move(next);
        return true;
    }catch(...){return false;}
};
}

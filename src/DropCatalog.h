#pragma once
#include "Language.h"
#include <algorithm>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace peek::drops {
inline constexpr std::string_view dictionary[]={
#include "DropIds.inc"
};
inline std::string_view bare(std::string_view id){
    return id.starts_with("minecraft:")?id.substr(10):id;
}
using Ids=std::set<std::string,std::less<>>;
// A selection is copied into undo snapshots and the sampling thread. Share
// immutable sets and only detach when editing. New items inherit the base.
struct Filter {
    bool all=true;
    std::shared_ptr<Ids> changed;
    bool allows(std::string_view id)const{return all!=bool(changed && changed->contains(bare(id)));}
    size_t count()const{return changed?changed->size():0;}
    bool operator==(Filter const& o)const{
        return all==o.all && (changed==o.changed || (changed && o.changed && *changed==*o.changed));
    }
    void set(std::string_view id,bool value){
        id=bare(id);
        if(id.empty() || value==allows(id))return;
        if(!changed)changed=std::make_shared<Ids>();
        else if(changed.use_count()!=1)changed=std::make_shared<Ids>(*changed);
        if(value!=all)changed->emplace(id);
        else {changed->erase(std::string(id));if(changed->empty())changed.reset();}
    }
    // Keep a dense selection well under the 16 KiB profile limit. The bit
    // positions are frozen, never the registry's runtime order. Other IDs
    // retain their namespace and remain portable across worlds.
    std::string encode()const{
        std::string result=all?"*":"-";
        if(!changed)return result;
        if(count()<24){for(auto& id:*changed)result+=","+id;return result;}
        result+='#';
        unsigned bits=0;
        for(size_t i=0;i<std::size(dictionary);++i){
            if(changed->contains(dictionary[i]))bits|=1u<<(i%4);
            if(i%4==3 || i+1==std::size(dictionary)){result+="0123456789abcdef"[bits];bits=0;}
        }
        for(auto& id:*changed)if(!std::binary_search(std::begin(dictionary),std::end(dictionary),std::string_view(id)))result+=","+id;
        return result;
    }
    template<class Valid>
    static Filter decode(std::string_view value,Valid valid){
        if(value.empty() || (value[0]!='*' && value[0]!='-'))return {};
        Filter out;out.all=value[0]=='*';value.remove_prefix(1);
        if(value.starts_with('#')){
            value.remove_prefix(1);
            auto hex=value.substr(0,value.find(','));
            if(hex.empty() || hex.size()>(std::size(dictionary)+3)/4)return {};
            for(size_t i=0;i<hex.size();++i){
                auto nibble=std::string_view("0123456789abcdef").find(hex[i]);
                if(nibble==hex.npos)return {};
                for(int j=0;j<4;++j)if((nibble&(1u<<j)) && 4*i+j<std::size(dictionary))out.set(dictionary[4*i+j],!out.all);
            }
            value.remove_prefix(hex.size());
        }
        while(!value.empty()){
            if(value.front()!=',')return {};
            value.remove_prefix(1);
            auto id=value.substr(0,value.find(','));
            if(!valid(id))return {};
            out.set(id,!out.all);value.remove_prefix(id.size());
        }
        return out;
    }
};
struct Catalog {
    std::mutex guard;
    Ids registry,seen;
    std::string (*label)(std::string_view,loc::Lang,bool)=nullptr;
    void publish(Ids ids){
        std::lock_guard hold(guard);registry=std::move(ids);seen.clear();
    }
    template<class Items>
    void observe(Items const& items){
        std::lock_guard hold(guard);
        for(auto const& [id,q]:items)if(q.loose && seen.size()<4096 && !registry.contains(bare(id)))seen.emplace(bare(id));
    }
    Ids snapshot(Filter const& filter){
        Ids ids;
        {
            std::lock_guard hold(guard);ids=registry;ids.insert(seen.begin(),seen.end());
            if(registry.empty())for(auto id:dictionary)ids.emplace(id);
        }
        if(filter.changed)ids.insert(filter.changed->begin(),filter.changed->end());
        return ids;
    }
};
inline Catalog catalog;
}

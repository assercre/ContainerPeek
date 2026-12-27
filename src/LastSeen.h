#pragma once
#include "Sight.h"
#include <deque>
#include <memory>

namespace peek {
// Private to one client world. No packet, file, automatic open or interaction.
// Keep only immutable values sampled while a real block container is open.
inline bool rememberEnabled(Layout const& layout){
    return layout.enabled && !layout.filters.disabled[types::lookup("last_seen")];
}
inline size_t expectedSlots(std::string_view key) {
    if(key=="chest" || key=="trapped_chest" || key=="copper_chest" || key=="shulker_box" ||
       key=="barrel" || key=="ender_chest")return 27;
    if(key=="hopper" || key=="brewing_stand")return 5;
    if(key=="dropper" || key=="dispenser" || key=="crafter")return 9;
    if(key=="furnace" || key=="smoker" || key=="blast_furnace")return 3;
    return 0;
}
inline bool expectsGrid(std::string_view key){
    return expectedSlots(key) || key=="jukebox" || key=="decorated_pot" || key=="frame" ||
           key=="glow_frame" || key=="shelf" || key=="campfire" || key=="soul_campfire" ||
           key=="lectern" || key=="chiseled_bookshelf" || key=="flower_pot";
}
// A snapshot is tied to both a coordinate and the container which occupied it.
// Keep no world pointers. Lit furnaces can switch IDs without changing identity.
struct ContainerBinding {
    std::weak_ptr<Preview const> source;
    std::string type;
    bool accepts(std::shared_ptr<Preview const> const& sample,std::string_view id,
                 std::optional<Target> mate,bool hasInventory){
        id=types::base(id);
        if(id.starts_with("lit_"))id.remove_prefix(4);
        if(!hasInventory || id.empty() || id=="air" || sample->mate!=mate)return false;
        auto n=expectedSlots(types::key(id));
        if(n && sample->slots.size()!=n*(mate?2:1))return false;
        if(source.lock()==sample)return type==id;
        source=sample;
        if(type!=id)type=id;
        return true;
    }
};
struct LastSeen {
    struct Record {
        std::shared_ptr<Preview const> view;
        std::string id;
        Clock::time_point when;
    };
    static constexpr size_t capacity=48;
    std::deque<Record> entries;
    Clock::time_point next{};
    void reset(){entries.clear(); next={};}
    static bool samePosition(Preview const& v,Target t){return v.target==t || v.mate==t;}
    void remember(Preview&& v,std::string_view id,Clock::time_point now) {
        auto n=expectedSlots(types::key(id));
        if(!n || entityTarget(v.target) || (v.mate && (n!=27 || !pairDirection(v.target,*v.mate))) ||
           v.slots.size()!=n*(v.mate?2:1))return;
        std::erase_if(entries,[&](auto const& old){
            return samePosition(*old.view,v.target) || (v.mate && samePosition(*old.view,*v.mate));
        });
        // Empty loading grids are indistinguishable from an empty chest.
        if(std::none_of(v.slots.begin(),v.slots.end(),[](auto const& s){return s.count;}))return;
        entries.push_front({std::make_shared<Preview const>(std::move(v)),std::string(id),now});
        if(entries.size()>capacity)entries.pop_back();
    }
    template<class Valid>
    std::shared_ptr<Preview const> recall(Sight const& sight,Clock::time_point now,Valid&& valid,
                                          Clock::time_point* captured=nullptr) {
        while(!entries.empty() && now-entries.back().when>=std::chrono::minutes(10))entries.pop_back();
        if((sight.direct && entityTarget(*sight.direct)) || (!sight.direct && sight.seamsChecked))return {};
        for(auto it=entries.begin();it!=entries.end();++it){
            auto const& v=*it->view;
            if(!matches(v,sight))continue;
            if(valid(v,it->id)){
                if(captured)*captured=it->when;
                return it->view;
            }
            entries.erase(it);return {};
        }
        return {};
    }
};
}

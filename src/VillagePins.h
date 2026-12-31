#pragma once
#include "ResidentKey.h"
#include "VillageSurvey.h"
#include "Preview.h"
#include <mutex>

namespace peek::village {
// A menu can be open while the game is paused. Share values, never an
// entity pointer, a Level or a reference to a mutable network snapshot.
struct PinRow {
    ResidentKey key{};
    Area area{};
    VillagerSites sites{};
    int village=0;
    uint32_t rank=0,population=0;
    bool box=true,loaded=false;
    std::string job,position,note,center;
    int jobId=-1;
    double distance=-1.;
    std::string title(loc::Lang lang)const{
        constexpr loc::Phrase villageName{"","村庄","Village","村","마을","Làng"};
        std::string s(villageName.get(lang));
        s+=" "+(village?std::to_string(village):"?")+" · V"+(rank?std::to_string(rank):"?");
        return s;
    }
};
struct PinnedVillages {
    std::mutex mutex;
    std::array<PinRow,5> rows{}; // Four roster entries plus a separate Tab preview.
    std::vector<Area> villages;
    PinRow recent;
    size_t count=0;
    int dim=0;
    void clear(int dimension=0){
        std::lock_guard lock(mutex);
        rows={};count=0;recent={};villages.clear();dim=dimension;
    }
    int number(Area const& area){
        if(!area.valid() && !area.town)return 0;
        for(size_t i=0;i<villages.size();++i)if(villages[i].same(area)){
            villages[i]=area;return int(i+1);
        }
        if(villages.size()>=4096)return 0;
        villages.push_back(area);return int(villages.size());
    }
    // Refresh on an actual synchronized observation. The slot index and
    // village population are not substitutes for the resident's real rank.
    void observe(ResidentKey key,Preview const& view){
        if(!key.id || !key.runtime || view.target!=forEntity(view.target.dim,key.runtime) ||
           !view.resident || view.resident->state!=State::Resident)return;
        auto area=areaOf(view.extra);
        std::lock_guard lock(mutex);
        if(view.target.dim!=dim)return;
        if(recent.key!=key){recent={};recent.key=key;}
        recent.rank=view.resident->rank;recent.population=view.resident->population;
        recent.sites=view.sites;
        recent.center.clear();
        constexpr std::string_view prefix="村庄中心 ";
        for(auto const& line:view.extra.lines)if(line.id==22 && line.text.starts_with(prefix)){
            recent.center=line.text.substr(prefix.size());break;
        }
        if(!recent.village || recent.area.town!=area.town || recent.area.lo!=area.lo || recent.area.hi!=area.hi)
            recent.village=number(area);
        recent.area=area;
        for(size_t i=0;i<count;++i)if(rows[i].key==key){
            auto& p=rows[i];p.rank=recent.rank;p.population=recent.population;
            p.sites=recent.sites;p.center=recent.center;p.area=area;p.village=recent.village;
        }
    }
    void sync(ResidentKey const* keys,size_t n){
        // Caller owns mutex while filling in the live job and coordinates.
        std::array<PinRow,5> next{};
        for(size_t i=0;i<n;++i){
            if(keys[i]==recent.key)next[i]=recent;
            for(size_t j=0;j<count;++j)if(rows[j].key==keys[i])next[i]=std::move(rows[j]);
            next[i].key=keys[i];
        }
        rows=std::move(next);count=n;
    }
    bool toggle(ResidentKey key){
        std::lock_guard lock(mutex);
        for(size_t i=0;i<count;++i)if(rows[i].key==key){rows[i].box=!rows[i].box;return true;}
        return false;
    }
};
inline PinnedVillages pinned;
}

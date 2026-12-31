"""Regression test for persisted claims after a world unload/reload."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
src=(build.ROOT/'src/ReadVillage.h').read_text('utf8')
nature=(build.ROOT/"src/ExtraNature.h").read_text("utf8")
code=r"""
#include "Preview.h"
#define PEEK_NATURE_TEST
#include "ExtraNature.h"
#include <cassert>
#include <iostream>
#include <memory>
#include <map>
#include <unordered_set>
#include <unordered_map>
using namespace peek;

namespace mce {using UUID=int;}
struct ActorUniqueID {int64_t rawID{};auto operator<=>(ActorUniqueID const&)const=default;};
struct BlockPos {int x,y,z;auto operator<=>(BlockPos const&)const=default;};
template<class T> struct Field {T data{};auto& get(){return data;}auto const& get()const{return data;}};
enum class POIType {Bed=0,Jobsite=2};
enum class DwellerRole {DwellingInhabitant};
struct Village;
struct POIInstance {Field<BlockPos> mPosition;POIType mType;int mOwnerCount=1;Village* mVillage=nullptr;};
struct DwellerData {Field<BlockPos> mLastSavedPosition;};
struct Village {
    Field<int> mUniqueID;
    struct Tick {uint64_t tickID=30;} tick;
    Tick* mGameTick=&tick;
    Field<std::array<std::map<ActorUniqueID,DwellerData>,1>> mDwellers;
    Field<std::map<ActorUniqueID,std::array<std::weak_ptr<POIInstance>,3>>> mClaimedPOIs;
    Field<std::array<std::vector<std::weak_ptr<POIInstance>>,3>> mUnclaimedPOIStacks;
    Field<std::vector<std::pair<ActorUniqueID,Tick>>> mVillagerWorkTimestamps;
    struct Bounds{BlockPos min{-32,58,-32},max{32,82,32};BlockPos center()const{return {0,70,0};}};
    Field<Bounds> mBounds;
};
struct Manager {
    Field<std::map<int,std::shared_ptr<Village>>> mVillages;
    Field<std::array<std::map<BlockPos,std::shared_ptr<POIInstance>>,3>> mClusteredPOIs;
};
struct Block {
    bool isBed;
    std::string_view getTypeName()const{return isBed?"minecraft:bed":"minecraft:barrel";}
};
struct BlockSource{
    std::unique_ptr<Manager> mVillageManager=std::make_unique<Manager>();
    bool loaded=true;
    mutable int blocks=0,chunks=0;
    Village::Tick tick{120};
    auto& getLevel(){return *this;}
    auto const& getCurrentTick()const{return tick;}
    auto& getDimension(){return *this;}
    int getDimensionId()const{return 0;}
    bool getChunkAt(BlockPos)const{++chunks;return loaded;}
    Block getBlock(BlockPos b)const{++blocks;return {b.x==10};}
};
struct DwellerComponent {
    bool mHasJoinedDwelling=false;
    Field<int> mDwellingUniqueID;
};
enum class ActorFlags{Sleeping};
struct AgeableComponent {int mAge=-601;bool mGrowthPaused=false;};
struct Actor {
    AgeableComponent age;
    bool young=false;
    DwellerComponent dw;
    ActorUniqueID id{1};
    struct Runtime{uint64_t rawID;};
    bool isAlive()const{return true;}
    bool isInWorld()const{return true;}
    int getDimensionId()const{return 0;}
    std::string_view getTypeName()const{return "minecraft:villager_v2";}
    Runtime getRuntimeID()const{return {uint64_t(id.rawID)+1000};}
    BlockPos getFeetBlockPos()const{return {20,80,30};}
    auto& getEntityContext(){return *this;}
    template<class T> T* tryGetComponent(){
        if constexpr(std::is_same_v<T,AgeableComponent>)return &age;
        else return &dw;
    }
    bool hasUniqueID()const{return true;}
    bool isBaby()const{return young;}
    bool getStatusFlag(ActorFlags)const{return false;}
    ActorUniqueID getOrCreateUniqueID()const{return id;}
};
struct Level {
    Actor* a;
    Actor* fetchEntity(ActorUniqueID id,bool){return a && a->id==id?a:nullptr;}
};
namespace peek::village {
uint8_t jobOf(Actor const&){return 2;}
inline std::optional<BlockPos> bedHead(BlockSource& r,BlockPos const& p){
    // Match resolveBed: the resolver owns the chunk and block check.
    if(!r.getChunkAt(p) || !r.getBlock(p).isBed)return {};
    return p.z==4?BlockPos{p.x,p.y,5}:p;
}
std::optional<BlockPos> otherHalf(BlockSource&,BlockPos const& p,Block const& b){
    if(!b.isBed || (p.z!=4 && p.z!=5))return {};
    return BlockPos{p.x,p.y,9-p.z};
}
""" + src[src.index("inline void position("):src.index("// Only an owning world")] + src[src.index("// Owner tick only."):]+r"""
using VillageManager=Manager;
namespace peek::extra::natural {
using std::to_string;
""" + nature[nature.index("inline std::optional<BlockPos> chiefPillow"):nature.index("inline void living(")]+r"""
}
int main(){
    using namespace peek::village;
    using namespace peek::extra::natural;
    using peek::extra::bit;
    const BlockPos bedPos{10,70,5},jobPos{8,70,5};
    for(int entry=0;entry<4;++entry){
        Actor a;Level level{&a};BlockSource region;
        auto& mgr=*region.mVillageManager;
        auto town=std::make_shared<Village>();
        town->mUniqueID.data=37;
        mgr.mVillages.get()[37]=town;
        mgr.mVillages.get()[7]=std::make_shared<Village>();
        mgr.mVillages.get()[7]->mUniqueID.data=7;
        a.dw.mDwellingUniqueID.data=37;
        a.dw.mHasJoinedDwelling=(entry==0);
        auto& claims=town->mClaimedPOIs.get();
        auto& people=town->mDwellers.get()[0];
        for(int i=1;i<=16;++i){
            people[{i}].mLastSavedPosition.data={30,70,40};claims[{i}]={};
        }
        auto add=[&](POIType type,BlockPos pos){
            auto site=std::make_shared<POIInstance>();
            site->mType=type;site->mPosition.data=pos;
            if(entry==0)site->mVillage=town.get();
            mgr.mClusteredPOIs.get()[size_t(type)][pos]=site;
            claims[a.id][size_t(type)]=site;
            return site;
        };
        auto bedSite=add(POIType::Bed,bedPos),job=add(POIType::Jobsite,jobPos);
        auto atCentre=[&](){return chiefPillow(region,mgr,claims)==bedPos;};
        assert(atCentre());
        assert(chiefPillow(region,mgr,claims)!=jobPos);
        bedSite->mOwnerCount=0;assert(!atCentre());bedSite->mOwnerCount=1;
        assert(atCentre());
        auto reverse=[&](){
            Info r;VillagerSites sites;
            membership(a,region,r,&sites);
            return sites;
        };
        auto forward=[&](BlockPos pos){return lookupSite(level,region,pos);};
        {
            // Reproduced on BDS when many beds are assembled one half
            // at a time. First assign different owners to the two halves.
            BlockPos foot{10,70,4};
            auto orphan=add(POIType::Bed,foot);
            claims[{2}][0]=bedSite;
            assert(!reverse().bed && !atCentre());
            assert(forward(bedPos)->rank==2 && forward(foot)->rank==2);
            // Once only the foot is claimed, either half resolves to V1.
            bedSite->mOwnerCount=0;
            assert(reverse().bed->z==5 && atCentre());
            assert(forward(bedPos)->rank==1 && forward(foot)->rank==1);
            bedSite->mOwnerCount=1;claims[{2}][0].reset();
            claims[a.id][0]=bedSite;
            mgr.mClusteredPOIs.get()[0].erase(foot);
        }
        auto inspect=[&](VillagerSites const* verified){
            ExtraData ext;
            townInfo(a,region,ext,bit(20)|bit(24)|bit(25),false,verified);
            return ext.lines;
        };
        town->mVillagerWorkTimestamps.get().push_back({a.id,{60}});
        region.blocks=region.chunks=0;
        auto checked=reverse();
        auto lines=inspect(&checked);
        assert(region.blocks==2 && region.chunks==2 && lines.size()==3);
        assert(lines[0].text.starts_with("床 ΔX") && lines[1].text.starts_with("工作站 ΔX"));
        assert(lines[2].text=="上次工作 3 s" && inspect(nullptr)==lines);
        town->mVillagerWorkTimestamps.get().clear();
        assert(inspect(&checked).size()==2);
        a.young=true;
        assert(inspect(&checked).front().text=="幼年 · 距成年 31 s");
        a.age.mGrowthPaused=true;
        assert(inspect(&checked).front().text=="幼年 · 成长暂停");
        a.young=false;
        ExtraData survey;
        townInfo(a,region,survey,bit(23),false,&checked);
        assert(survey.marks.size()==3 && validBounds(survey.marks[0],survey.marks[1]));
        auto villageArea=areaOf(survey);
        assert(villageArea.valid() && villageArea.town>0 && survey.marks[2].rgb==townMark);
        ExtraData nextSurvey;townInfo(a,region,nextSurvey,bit(23),false,&checked);
        assert(areaOf(nextSurvey).same(villageArea));
        ExtraData justId;townInfo(a,region,justId,bit(22),false,&checked);
        assert(justId.marks.size()==1 && areaOf(justId).town==villageArea.town);
        for(auto const& entry:justId.lines)assert(entry.id!=23);
        ExtraData withJobs;townInfo(a,region,withJobs,bit(20),false,&checked);
        assert(areaOf(withJobs).town==villageArea.town);
        assert(survey.lines.back().text=="刷铁参考 · 请检查人数和床位");
        for(int i=0;i<3;++i){
            auto sites=reverse();
            assert(sites.bed && sites.bed->x==10 && sites.job && sites.job->x==8);
            for(auto pos:{bedPos,jobPos}){
                auto r=forward(pos);
                assert(r && r->state==State::Linked && r->runtime==1001);
                assert(r->population==16 && r->rank==1);
            }
        }
        // Replacement can reorder the roster without changing its size,
        // the inspected villager, their bed or their workstation.
        auto orderMatches=[&](unsigned rank){
            Info actor;VillagerSites sites;
            membership(a,region,actor,&sites);
            auto bed=forward(bedPos),work=forward(jobPos);
            return actor.rank==rank && actor.claimed==16 && actor.population==16 &&
                sites.bed && sites.job && bed && work && bed->rank==rank && work->rank==rank &&
                bed->runtime==a.getRuntimeID().rawID && work->runtime==bed->runtime;
        };
        auto replace=[&](int removed,int added){
            people.erase({removed});claims.erase({removed});
            people[{added}]={};claims[{added}]={};
        };
        replace(16,-10);assert(!atCentre());
        ++town->tick.tickID;
        if(!orderMatches(2)){std::cerr<<"stale chief after demotion\n";return 1;}
        replace(15,-9);
        if(!orderMatches(3)){std::cerr<<"stale non-chief rank within tick\n";return 1;}
        replace(-9,15);
        if(!orderMatches(2)){std::cerr<<"stale non-chief after departure\n";return 1;}
        replace(-10,16);assert(atCentre());
        ++town->tick.tickID;
        if(!orderMatches(1)){std::cerr<<"stale rank after promotion to V1\n";return 1;}
        // An unclaimed replacement at the exact old position is not the old bed.
        auto& index=mgr.mClusteredPOIs.get()[0];
        index[bedPos]=std::make_shared<POIInstance>(*bedSite);assert(!atCentre());
        assert(forward(bedPos)->state==State::Unavailable && !reverse().bed);
        checked=reverse();
        assert(inspect(&checked).front().text=="床 认领失效" && inspect(&checked)==inspect(nullptr));
        index[bedPos]->mOwnerCount=0;
        assert(forward(bedPos)->state==State::Vacant);
        index[bedPos]=bedSite;
        // Same roster size, same site, different owner: invalidate cached match.
        claims[{1}][0].reset();claims[{2}][0]=bedSite;assert(!atCentre());
        assert(!reverse().bed && reverse().job);
        assert(forward(bedPos)->state==State::LastKnown && forward(bedPos)->rank==2);
        a.id={2};assert(forward(bedPos)->runtime==1002 && reverse().bed && !reverse().job);
        Info reused;VillagerSites reusedSites;
        membership(a,region,reused,&reusedSites);
        assert(reused.rank==2 && reusedSites.bed);
        region.loaded=false;assert(!forward(bedPos) && !reverse().bed);
        checked=reverse();
        assert(inspect(&checked).front().text=="床 区块未加载");
        region.loaded=true;
        mgr.mVillages.get().erase(37);
        membership(a,region,reused,&reusedSites);
        assert(!reused.rank && !reused.population && !reused.claimed && !reusedSites.bed && !reusedSites.job);
        assert(forward(bedPos)->state==State::Unavailable && !reverse().bed);
    }
    std::cout<<"PASS: live ranks for villager, bed and job, fresh and restored claims, cache invalidation, ownership change, block replacement, unloaded chunks\n";
}
"""
(build.BUILD/'village-reload.cpp').write_text(code,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8','/I'+str(build.ROOT/'src'),'village-reload.cpp','/Fe:village-reload.exe')
build.run(build.BUILD/'village-reload.exe')

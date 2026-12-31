#pragma once
#include "ExtraData.h"
#include "SurveyChunks.h"
#include "VillageSurvey.h"
#include "Breeding.h"
#include <chrono>
#include <atomic>
#include <optional>
namespace peek::extra {
inline std::atomic<uint64_t> natureGeneration{1};
inline void clearNatureCaches() noexcept {natureGeneration.fetch_add(1,std::memory_order_acq_rel);}
}
#include <cmath>
#include <algorithm>
namespace peek::extra::natural {
inline std::string centerCoordinate(float coord){
    int twice=int(std::lround(double(coord)*2.));
    if(!(twice%2))return std::to_string(twice/2);
    return (twice<0?"-":"")+std::to_string(std::abs(twice)/2)+".5";
}
inline std::string where(int x,int y,int z){
    using std::to_string;
    auto delta=[](int n){return (n>0?"+":"")+to_string(n);};
    auto dist=std::lround(std::hypot(double(x),double(y),double(z)));
    return "ΔX"+delta(x)+" Y"+delta(y)+" Z"+delta(z)+" · "+to_string(dist)+"m";
}
inline int stock(int tier,int recipeTier,int maximum,int used){
    if(tier<0 || tier>127 || recipeTier<0 || recipeTier>tier || maximum<=0 || used<0)return -1;
    return std::max(0,maximum-used);
}
// Bound the work of malformed or unusually large add-on lists independently
// of the number of rows displayed. Locked entries do not consume a row.
inline constexpr size_t scanLimit=1024;
// The SDK exposes a flag only. A missing component is different from a
// confirmed false flag. The state is independent of existing offers.
inline void restockRow(ExtraData& e,std::optional<bool> state,bool hasTrades){
    if(state)e.add(20,*state?"已补货":"暂无补货记录");
    else if(hasTrades)e.add(20,"补货记录不可用");
}
inline void tradeRows(ExtraData& e,int tier,uint64_t f,auto const& recipes,auto name){
    using std::to_string;
    bool listing=enabled(f,21),summary=enabled(f,20);
    if(!listing && !summary)return;
    if(tier<0 || tier>127){if(listing)e.add(21,"交易等级未知");return;}
    int offers=0,sold=0,shown=0;
    size_t checked=0;
    bool incomplete=false;
    for(auto const& r:recipes){
        if(++checked>scanLimit)break;
        int remaining=stock(tier,r.mTier,r.mMaxUses,r.mUses);
        if(remaining<0)continue;
        ++offers;
        if(!remaining)++sold;
        if(!listing)continue;
        // Keep one line for the sold-out summary on capped hosts. Even
        // the first offer needs both a heading and an item row.
        if(e.lines.size()+size_t(summary)+size_t(!shown)>=e.maxLines()){
            incomplete=true;
            if(!summary)break;
            continue;
        }
        auto x=name(r.mBuyA.get()),y=name(r.mBuyB.get()),z=name(r.mSell.get());
        if(x.empty() || z.empty())continue;
        if(!shown++)e.add(21,"基础报价 · 剩余次数");
        e.add(21,x+(y.empty()?"":" + "+y)+" → "+z+" · "+to_string(remaining));
    }
    if(listing && !shown)e.add(21,"暂无现成交易");
    if(listing && (incomplete || checked>scanLimit))e.partial();
    if(summary && offers)e.add(20,"售罄 "+to_string(sold)+"/"+to_string(offers)+(checked>scanLimit?" · 局部":""));
}
inline void effectRows(ExtraData& e,auto const& effects){
    using std::to_string;
    static constexpr std::string_view names[]={"","速度","缓慢","急迫","挖掘疲劳","力量","瞬间治疗","瞬间伤害","跳跃提升","反胃","生命恢复","抗性提升","抗火","水下呼吸","隐身","失明","夜视","饥饿","虚弱","中毒","凋零","生命提升","伤害吸收","饱和","飘浮","致命中毒","潮涌能量","缓降","不祥之兆","村庄英雄","黑暗","试炼之兆","蓄风","盘丝","渗浆","寄生","袭击之兆","鹦鹉螺之息","冰冻"};
    size_t checked=0;
    for(auto const& fx:effects){
        if(++checked>scanLimit){e.partial();break;}
        auto n=fx.mId;int t=fx.mDuration->mValue;
        if(!n || !t || t< -1)continue;
        if(e.lines.size()>=e.maxLines()){e.partial();break;}
        auto left=t==-1?"∞":to_string((t+19LL)/20)+" s";
        e.add(27,(n<std::size(names)?std::string(names[n]):"Effect "+to_string(n))+" "+to_string(fx.mAmplifier+1LL)+" · "+left);
    }
}
struct Survey {
    int ready=0,total=0,water=0;
    int inner=0,ripe=0,reeds[2]{},bamboo[2]{};
    struct Point {int x,z;};
    std::array<Point,81> mature{};
    void plant(int x,int z,int level,int maximum){
        int n=total,r=ready;count(level,maximum);
        if(ready!=r)mature[r]={x,z};
        if(std::abs(x)<=2 && std::abs(z)<=2){inner+=total-n;ripe+=ready-r;}
    }
    void stalk(int x,int z,bool cane){
        auto* v=cane?reeds:bamboo;
        ++v[0];if(std::abs(x)<=2 && std::abs(z)<=2)++v[1];
    }
    std::string panel(bool small)const{
        int a=small?ripe:ready,b=small?inner:total;
        auto result=small?"5×5 成熟 "+std::to_string(a)+"/"+std::to_string(b)+(partial?" · 局部":""):report();
        if(b)result+=" · "+std::to_string((100*a+b/2)/b)+"%";
        return result;
    }
    bool partial=false;
    void count(int level,int maximum){
        if(maximum>0 && level>=0 && level<=maximum){++total;if(level==maximum)++ready;}
    }
    std::string report()const{return "同层 9×9 成熟 "+std::to_string(ready)+"/"+std::to_string(total)+(partial?" · 局部":"");}
    std::string source()const{return water==2?"附近有水源":water==1?"附近有水":partial?"水源未知":"附近未见水";}
};
inline bool fresh(uint64_t now,uint64_t last,std::chrono::steady_clock::duration age){
    return now>=last && now-last<10 && age>=std::chrono::steady_clock::duration::zero() && age<std::chrono::milliseconds(500);
}
}
#ifndef PEEK_NATURE_TEST
#include "ReadContainer.h"
#include <mc/common/Brightness.h>
#include <mc/entity/components/MobEffectsComponent.h>
#include <mc/entity/components/TradeResupplyComponent.h>
#include <mc/entity/components_json_legacy/EconomyTradeableComponent.h>
#include <mc/entity/definitions/BreedableDefinition.h>
#include "ReadMobFacts.h"
#include <mc/world/actor/ActorDefinitionBreedItem.h>
#include <mc/world/actor/ActorDataIDs.h>
#include <mc/world/effect/MobEffectInstance.h>
#include <mc/world/item/trading/MerchantRecipe.h>
#include <mc/world/item/trading/MerchantRecipeList.h>
#include <mc/world/level/block/actor/BeehiveBlockActor.h>
#include <unordered_set>
#include <unordered_map>

namespace peek::extra::natural {
using std::to_string;
inline std::string compactId(std::string_view name){
    name=types::base(name);
    if(name.size()>42)return "…";
    for(unsigned char ch:name)if(ch<32 || ch==127)return "?";
    return std::string(name);
}
inline std::string itemName(ItemStackBase const& i){
    if(!i.mItem || !i.mCount || i.isNull())return {};
    auto name=compactId(i.getTypeName());
    return i.mCount>1?name+" ×"+to_string(int(i.mCount)):name;
}
inline void trades(Actor& a,ExtraData& e,uint64_t f){
    auto& ctx=a.getEntityContext();
    auto c=ctx.tryGetComponent<EconomyTradeableComponent>();
    auto const& data=a.mEntityData.get();
    constexpr auto tag=static_cast<unsigned short>(ActorDataIDs::TradeTier);
    int tier=data.hasData(tag)?data.getInt(tag):-1;
    if(enabled(f,20)){
        village::levelRow(e,tier);
        auto state=ctx.tryGetComponent<TradeResupplyComponent>();
        std::optional<bool> flag;
        if(state)flag=bool(state->mHasResupplied);
        restockRow(e,flag,c && c->mOffers.get());
    }
    if(!c || !c->mOffers.get()){
        if(enabled(f,21))e.add(21,"暂无现成交易");
        return;
    }
    if(tier<0 || tier>127){if(enabled(f,21))e.add(21,"交易等级未知");return;}
    // Read existing offers only. Accessors that lazily generate trades are excluded.
    tradeRows(e,tier,f,c->mOffers.get()->mRecipeList.get(),itemName);
}
// Use exactly the owner selected by rankedRow. A village centre alone
// does not establish that a block belongs to the leader.
inline std::optional<BlockPos> chiefPillow(BlockSource& r,VillageManager const& manager,auto const& claimed){
    if(claimed.empty())return {};
    auto k=size_t(POIType::Bed);
    auto poi=claimed.begin()->second[k].lock();
    if(!poi || poi->mType!=POIType::Bed || !poi->mOwnerCount)return {};
    auto pos=poi->mPosition.get();
    auto const& index=manager.mClusteredPOIs.get()[k];
    auto it=index.find(pos);
    if(it==index.end() || it->second.get()!=poi.get())return {};
    return village::claimedPillow(r,pos,index);
}
inline void townInfo(Actor& a,BlockSource& r,ExtraData& e,uint64_t f,bool showChief,VillagerSites const* verified){
    if(!(f & (bit(20)|bit(22)|bit(23)|bit(24)|bit(25))))return;
    auto job=village::jobOf(a);
    bool baby=a.isBaby(),nitwit=job==14;
    if(enabled(f,24)){
        if(baby){
            auto age=a.getEntityContext().tryGetComponent<AgeableComponent>();
            if(age)village::growth(e,age->mAge,age->mGrowthPaused);
            else village::growth(e,0,false);
        }
        else if(nitwit)e.add(24,"傻子 · 不工作");
    }
    auto d=a.getEntityContext().tryGetComponent<DwellerComponent>();
    auto* manager=r.getDimension().mVillageManager.get();
    if(!manager || !d || !a.hasUniqueID())return;
    auto const& towns=manager->mVillages.get();
    auto found=towns.find(d->mDwellingUniqueID.get());
    if(found==towns.end() || !found->second){
        if(enabled(f,24))e.add(24,"村庄未加载或未加入");
        return;
    }
    auto const& v=*found->second;
    auto const& who=a.getOrCreateUniqueID();
    auto const& residents=village::residents(v);
    if(!d->mHasJoinedDwelling && residents.find(who)==residents.end())return;
    auto const& claimed=v.mClaimedPOIs.get();
    auto row=claimed.find(who);
    if(enabled(f,22)){
        auto center=v.mBounds.get().center();
        if(std::abs(center.x)<32000000 && std::abs(center.z)<32000000 && std::abs(center.y)<32000)
            e.add(22,"村庄中心 "+centerCoordinate(center.x)+" "+centerCoordinate(center.y)+" "+centerCoordinate(center.z));
        if(showChief && row!=claimed.end() && row!=claimed.begin()){
            if(auto head=chiefPillow(r,*manager,claimed))
                e.mark(22,head->x,head->y,head->z,centreOnChiefBed);
        }
    }
    if(enabled(f,23)){
        e.add(23,"村民 "+to_string(residents.size())+" · 认领 / 空闲");
        auto const& box=v.mBounds.get();
        village::bounds(e,box.min,box.max);
    }
    {
        // Keep a village identifiable even after its bounds change. Older
        // clients ignore this extra statistics mark, older servers omit it.
        static thread_local uint64_t townEpoch=0;
        static thread_local std::unordered_map<mce::UUID,int> townsSeen;
        auto epoch=natureGeneration.load(std::memory_order_acquire);
        if(epoch!=townEpoch){townsSeen.clear();townEpoch=epoch;}
        auto const& town=v.mUniqueID.get();
        if(townsSeen.size()<4096)townsSeen.try_emplace(town,int(townsSeen.size()+1));
        if(auto it=townsSeen.find(town);it!=townsSeen.end())e.mark(23,it->second,0,0,village::townMark);
    }
    // Deduplicate work records once per sample interval across all residents.
    // Do not cache any POI, entity, rank or ownership decision here.
    auto tick=r.getLevel().getCurrentTick().tickID;
    struct WorkLog {
        uint64_t generation{},tick{};
        mce::UUID town{};
        size_t size{},population{};
        std::chrono::steady_clock::time_point time{};
        std::unordered_map<int64_t,uint64_t> latest;
        size_t active{};
        bool partial{};
    };
    static thread_local WorkLog work;
    if(enabled(f,20) || enabled(f,23)){
        auto now=std::chrono::steady_clock::now();
        auto generation=natureGeneration.load(std::memory_order_acquire);
        auto const& times=v.mVillagerWorkTimestamps.get();
        if(work.generation!=generation || work.town!=v.mUniqueID.get() || work.size!=times.size() ||
           work.population!=residents.size() || !fresh(tick,work.tick,now-work.time)){
            work.latest.clear();work.active=0;work.partial=false;
            size_t checked=0;
            for(auto const& [id,stamp]:times){
                if(++checked>512){work.partial=true;break;}
                if(!stamp.tickID || stamp.tickID>tick || residents.find(id)==residents.end())continue;
                auto& value=work.latest[id.rawID];
                if(stamp.tickID>value)value=stamp.tickID;
            }
            for(auto const& pair:work.latest)if(tick-pair.second<=24000)++work.active;
            work.generation=generation;work.town=v.mUniqueID.get();work.size=times.size();
            work.population=residents.size();work.tick=tick;work.time=now;
        }
    }
    int bedsUsed=0,bedsFree=0;
    bool partial=false;
    for(POIType kind:{POIType::Bed,POIType::Jobsite}){
        size_t k=size_t(kind);
        bool bed=kind==POIType::Bed,jobless=!bed && (baby || nitwit);
        std::string label=bed?"床 ":"工作站 ";
        if(enabled(f,23)){
            // Cache only counts. Never retain POI handles or entity pointers between samples.
            using Time=std::chrono::steady_clock;
            struct TownSample {
                uint64_t generation{},tick{};
                uintptr_t level{};
                mce::UUID uuid{};
                size_t registry{},unclaimed{};
                Time::time_point wall{};
                std::string text;
                int used{},free{};
                bool partial{};
            };
            static thread_local std::array<TownSample,12> memo{};
            auto const& available=v.mUnclaimedPOIStacks.get()[k];
            auto generation=natureGeneration.load(std::memory_order_acquire);
            auto tick=r.getLevel().getCurrentTick().tickID;
            auto level=reinterpret_cast<uintptr_t>(&r.getLevel());
            auto now=Time::now();
            auto& cached=memo[3*((reinterpret_cast<uintptr_t>(&v)>>6)%4)+k];
            if(cached.generation==generation && cached.level==level && cached.uuid==v.mUniqueID.get()
               && cached.registry==claimed.size() && cached.unclaimed==available.size() && fresh(tick,cached.tick,now-cached.wall)){
                e.add(23,cached.text);
            }else{
                int used=0,free=0,visited=0;
                auto const& index=manager->mClusteredPOIs.get()[k];
                for(auto const& pair:claimed){
                    if(++visited>512)break;
                    auto poi=pair.second[k].lock();
                    if(!poi || poi->mType!=kind || !poi->mOwnerCount)continue;
                    auto it=index.find(poi->mPosition.get());
                    if(it!=index.end() && it->second.get()==poi.get())++used;
                }
                // The stack may still hold stale weak references after a POI is reclaimed.
                std::unordered_set<POIInstance const*> counted;
                for(size_t i=0;i<std::min(available.size(),size_t(512));++i){
                    auto poi=available[i].lock();
                    if(!poi || poi->mType!=kind || poi->mOwnerCount)continue;
                    auto it=index.find(poi->mPosition.get());
                    if(it!=index.end() && it->second.get()==poi.get() && counted.insert(poi.get()).second)++free;
                }
                cached={generation,tick,level,v.mUniqueID.get(),claimed.size(),available.size(),now,
                        label+to_string(used)+" / "+to_string(free)+(visited>512 || available.size()>512?" · 局部":""),
                        used,free,visited>512 || available.size()>512};
                e.add(23,cached.text);
            }
            if(bed){bedsUsed=cached.used;bedsFree=cached.free;partial=cached.partial;}
        }
        if(!enabled(f,24) && !enabled(f,25) && (bed || !enabled(f,20)))continue;
        // Forward reads already resolved these two claims in membership()
        // on this same owner-thread call. Reuse those coordinates only here.
        // Reverse reads and unresolved claims must still check the live index.
        auto site=verified?(bed?verified->bed:verified->job):std::optional<Target>{};
        bool unloaded=false,invalid=false,mismatch=false;
        if(!site && row!=claimed.end()){
            auto poi=row->second[k].lock();
            invalid=bool(poi);
            if(poi && poi->mType==kind && poi->mOwnerCount){
                auto pos=poi->mPosition.get();
                auto const& index=manager->mClusteredPOIs.get()[k];
                auto it=index.find(pos);
                if(!r.getChunkAt(pos))unloaded=true;
                else if(it!=index.end() && it->second.get()==poi.get()){
                    if(bed && !verified){
                        if(auto head=village::claimedPillow(r,pos,index))
                            site=Target{int(r.getDimensionId()),head->x,head->y,head->z};
                    }else if(!bed){
                        auto id=types::base(r.getBlock(pos).getTypeName());
                        mismatch=village::work(id) && !village::jobMatches(job,id);
                        if(!verified && !mismatch && village::work(id))
                            site=Target{int(r.getDimensionId()),pos.x,pos.y,pos.z};
                    }
                }
            }
        }
        if(site && enabled(f,25)){
            auto origin=a.getFeetBlockPos();
            e.add(25,label+where(site->x-origin.x,site->y-origin.y,site->z-origin.z));
        }
        if(enabled(f,24) && !jobless){
            if(!site)e.add(24,label+(unloaded?"区块未加载":mismatch?"职业不符":invalid?"认领失效":"未认领"));
        }
        if(!bed && enabled(f,20)){
            if(a.getStatusFlag(ActorFlags::Sleeping))e.add(20,"睡眠中");
            else if(jobless || unloaded)continue;
            else if(!site){if(!enabled(f,24))e.add(20,"工作站 未认领");}
            else{
                auto recent=work.latest.find(who.rawID);
                if(recent!=work.latest.end())e.add(20,"上次工作 "+to_string((tick-recent->second)/20)+" s");
                else if(!enabled(f,25))e.add(20,"已绑定工作站");
            }
        }
    }
    if(enabled(f,23))village::ironRows(e,residents.size(),bedsUsed,bedsFree,work.active,partial || work.partial);
}
inline void living(Actor& a,ExtraData& e,uint64_t f){
    auto& ctx=a.getEntityContext();
    if(enabled(f,26))if(auto breed=ctx.tryGetComponent<BreedableComponent>()){
        if(auto def=breed->mStaticData){
            if(def->mTame)e.add(26,(a.isTame() || a.getStatusFlag(ActorFlags::Tamed))?"已驯服":"需驯服");
            if(def->mRequireFullHealth && a.getHealth()<a.getMaxHealth())e.add(26,"需满血");
            size_t seen=0;
            for(auto const& ref:def->mBreedItems.get()){
                if(++seen>scanLimit || e.lines.size()>=e.maxLines()){e.partial();break;}
                if(!ref.mItemDescriptor->mImpl.get())continue;
                auto name=compactId(ref.mItemDescriptor->getRawNameId());
                if(!name.empty() && name!="…" && name!="?")e.add(26,"繁殖食物 "+name);
            }
        }
    }
    if(enabled(f,26))if(auto diet=breeding::lookup(a.getTypeName()))
        breeding::hints(e,diet,a.isTame() || a.getStatusFlag(ActorFlags::Tamed),a.getHealth()>=a.getMaxHealth());
    if(enabled(f,27))if(auto effects=ctx.tryGetComponent<MobEffectsComponent>())
        effectRows(e,effects->mMobEffects.get());
    if(!handUser(a.getTypeName()))return;
    if(enabled(f,28)){
        auto show=[&](std::string label,ItemStackBase const& stack){auto name=itemName(stack);if(!name.empty())e.add(28,label+" "+name);};
        using Gear=SharedTypes::Legacy::ArmorSlot;
        show("主手",a.getCarriedItem());show("副手",a.getOffhandSlot());
        show("头部",a.getArmor(Gear::Head));show("胸部",a.getArmor(Gear::Torso));
        show("腿部",a.getArmor(Gear::Legs));show("脚部",a.getArmor(Gear::Feet));
    }
    if(enabled(f,29)){
        // Representative common drops, never run a loot table or consume game RNG.
        static constexpr std::pair<std::string_view,std::string_view> examples[]={
            {"zombie","rotten_flesh"},{"zombie_villager_v2","rotten_flesh"},{"husk","rotten_flesh"},
            {"drowned","rotten_flesh / copper_ingot"},{"skeleton","bone / arrow"},{"stray","bone / arrow"},
            {"wither_skeleton","bone / coal"},{"witch","redstone / glowstone_dust"},
            {"evocation_illager","totem_of_undying"}};
        auto id=types::base(a.getTypeName());
        for(auto const& [kind,loot]:examples)if(id==kind){
            if(!a.isBaby() || kind=="zombie" || kind=="husk" || kind=="drowned")e.add(29,"掉落参考 "+std::string(loot));
            break;
        }
    }
}

inline int value(Block const& b,std::string_view tag){
    auto states=blockStates(b);return states?tagNumber(*states,tag,-1):-1;
}
inline bool inRange(BlockSource& r,BlockPos const& pos){
    return pos.y>=r.getMinHeight() && pos.y<r.getMaxHeight() && bool(r.getChunkAt(pos));
}
inline bool crop(std::string_view id){
    auto i=types::lookup(types::key(id));return i<types::count && types::cropPlant(types::all[i]);
}
inline Survey survey(BlockSource& r,BlockPos soil,bool wet,bool farm){
    using Time=std::chrono::steady_clock;
    struct Cache {
        uintptr_t level{};Target target{};uint64_t tick{},generation{};Time::time_point time{};
        bool wet{},farm{};Survey result{};
    };
    static thread_local std::array<Cache,16> cache{};
    auto id=reinterpret_cast<uintptr_t>(&r.getLevel());
    auto tick=r.getLevel().getCurrentTick().tickID;
    auto now=Time::now();
    auto& c=cache[(unsigned(soil.x)*7u+unsigned(soil.y)*3u+unsigned(soil.z))%cache.size()];
    Target target{int(r.getDimensionId()),soil.x,soil.y,soil.z};
    auto generation=natureGeneration.load(std::memory_order_acquire);
    if(c.generation==generation && c.level==id && c.target==target && c.wet==wet && c.farm==farm && fresh(tick,c.tick,now-c.time))return c.result;
    Survey s;
    // One 9×9 crop plane plus the soil layer. Never visit unloaded chunks.
    SurveyChunks chunks(soil.x,soil.z,4,[&](int x,int z){return inRange(r,{x,soil.y,z});});
    s.partial=chunks.partial;
    for(int x=-4;x<=4;++x)for(int z=-4;z<=4;++z){
        BlockPos pos{soil.x+x,soil.y,soil.z+z};
        if(!chunks.loaded(pos.x,pos.z))continue;
        for(int dy=0;dy<=1 && pos.y<r.getMaxHeight();++dy,++pos.y){
            if(!dy && !wet)continue;
            auto const& block=r.getBlock(pos);
            auto name=types::base(block.getTypeName());
            if(wet && s.water<2){
                auto const& liquid=(name=="water" || name=="flowing_water")?block:r.getLiquidBlock(pos);
                auto type=types::base(liquid.getTypeName());
                if(type=="water" || type=="flowing_water")s.water=value(liquid,"liquid_depth")==0?2:1;
            }
            if(!dy || !farm)continue;
            if(name=="reeds" || name=="bamboo"){s.stalk(x,z,name=="reeds");continue;}
            if(!crop(name))continue;
            if(name.starts_with("pitcher_") && value(block,"upper_block_bit")==1)continue;
            if(auto stage=plantStatus(name,[&](std::string_view key){return value(block,key);})){
                s.plant(x,z,stage->level,stage->a);
            }
        }
    }
    c={id,target,tick,generation,now,wet,farm,s};return s;
}
inline std::string garden(BlockSource& r,BlockPos pos,ExtraData& e,uint64_t f,bool owning){
    if(!inRange(r,pos))return {};
    auto const& block=r.getBlock(pos);
    auto name=types::base(block.getTypeName());
    auto key=types::key(name);
    if(name=="beehive" || name=="bee_nest"){
        if(!enabled(f,34))return {};
        auto honey=value(block,"honey_level");
        if(honey>=0 && honey<=5)e.add(34,"蜂蜜 "+to_string(honey)+"/5"+(honey==5?" · 可采收":""));
        if(owning)if(auto a=r.getBlockEntity(pos);a && a->getType()==BlockActorType::Beehive){
            auto const& bees=static_cast<BeehiveBlockActor const&>(*a).mOccupants.get();
            e.add(34,"巢内蜜蜂 "+to_string(bees.size()));
        }
        if(honey==5)e.add(34,"烟熏后用空瓶或剪刀");
        return name=="beehive"?"蜂箱":"蜂巢";
    }
    bool field=name=="farmland";
    auto i=types::lookup(key);
    if(!field && (i>=types::count || (types::all[i].group!=types::Crops && types::all[i].group!=types::Plants)))return {};
    bool isCrop=!field && crop(name);
    bool farmland=field || isCrop || key=="reeds" || key=="bamboo";
    std::optional<BlockInfo> stage;
    if(isCrop && (enabled(f,31) || enabled(f,33)))
        stage=plantStatus(name,[&](std::string_view k){return value(block,k);});
    if(enabled(f,31) && stage && stage->a>0 && stage->level<=stage->a)
        e.add(31,"阶段 "+to_string(stage->level)+"/"+to_string(stage->a));
    if(!field && (enabled(f,31) || enabled(f,33))){
        auto tip=pos;
        if(key=="reeds" || key=="bamboo" || key=="kelp" || key=="cactus"){
            for(int j=0;j<64 && tip.y+1<r.getMaxHeight();++j){
                BlockPos next{tip.x,tip.y+1,tip.z};
                if(types::key(r.getBlock(next).getTypeName())!=key)break;
                tip=next;
            }
        }
        BlockPos up{tip.x,tip.y+1,tip.z};
        bool checkSpace=key=="reeds" || key=="kelp" || key=="bamboo" || key=="cactus" || key=="sapling";
        bool hasAbove=(checkSpace || enabled(f,33)) && inRange(r,up);
        auto const* overhead=hasAbove?&r.getBlock(up):nullptr;
        auto above=checkSpace && overhead?types::base(overhead->getTypeName()):std::string_view{};
        bool obstructed=checkSpace && overhead && above!="air" && above!="water" &&
                        above!="flowing_water" && above!="cave_air";
        if(enabled(f,31)){
            auto light=r.getBrightnessPair(tip);
            int sky=int(light.sky->mValue)-int(r.getDimension().mSkyDarken->mValue);
            int level=std::max(sky,int(light.block->mValue));
            bool needs=key=="wheat" || key=="carrots" || key=="potatoes" || key=="beetroot" ||
                       key=="pumpkin_stem" || key=="melon_stem" || key=="bamboo" || key=="sapling";
            e.add(31,"光照 "+to_string(level)+"/15"+(needs && level<9?" · 偏暗":""));
            if(checkSpace){
                if(!hasAbove)e.add(31,"上方空间不足");
                else if(obstructed)e.add(31,"上方受阻 "+compactId(above));
                else e.add(31,"上方 "+std::string(above=="air" || above=="cave_air"?"空气":"水"));
            }
            if(key=="pumpkin_stem" || key=="melon_stem"){
                int free=0;bool known=true;
                for(int n=0;n<4;++n){
                    BlockPos q{tip.x+(n==0)-(n==1),tip.y,tip.z+(n==2)-(n==3)};
                    if(!inRange(r,q)){known=false;break;}
                    if(types::base(r.getBlock(q).getTypeName())=="air")++free;
                }
                if(known)e.add(31,"相邻空位 "+to_string(free)+"/4");
            }
        }
        if(enabled(f,33) && overhead){
            auto const& top=r.getBlock(tip);
            // Bedrock may allow fertilization for the crop type even at its last stage.
            // Other plants, including saplings and growing columns, use the native check.
            bool mature=stage && stage->a>0 && stage->level==stage->a;
            bool can=!mature && top.getBlockType().canBeFertilized(r,tip,*overhead);
            // The native check permits spending bone meal even under a stone ceiling.
            e.add(33,!can?"当前不能用骨粉":obstructed?"上方受阻，骨粉可能无效":"可用骨粉");
        }
    }
    if(farmland && (enabled(f,32) || enabled(f,35))){
        BlockPos soil=pos;
        if(!field){
            if(name.starts_with("pitcher_") && value(block,"upper_block_bit")==1)--soil.y;
            --soil.y;
        }
        if(inRange(r,soil)){
            auto const& substrate=r.getBlock(soil);
            bool wet=enabled(f,32) && types::base(substrate.getTypeName())=="farmland";
            if(wet || enabled(f,35)){
                auto result=survey(r,soil,wet,enabled(f,35));
                if(wet){
                    int humidity=value(substrate,"moisturized_amount");
                    if(humidity>=0 && humidity<=7)e.add(32,"湿度 "+to_string(humidity)+"/7");
                    e.add(32,result.source());
                }
                if(enabled(f,35)){
                    for(int small:{0,1}){
                        e.add(35,result.panel(small));
                        if(result.reeds[small] || result.bamboo[small])
                            e.add(35,std::string(small?"5×5 ":"9×9 ")+"甘蔗 "+to_string(result.reeds[small])+" · 竹子 "+to_string(result.bamboo[small]));
                    }
                    // Prioritize inner plants if the wire mark budget is exhausted.
                    for(bool nearPlant:{true,false})for(int j=0;j<result.ready && e.marks.size()<32;++j){
                        auto v=result.mature[j];
                        if((std::abs(v.x)<=2 && std::abs(v.z)<=2)==nearPlant)
                            e.mark(35,soil.x+v.x,soil.y+1,soil.z+v.z,0x7cff68);
                    }
                }
            }
        }
    }
    return field?"耕地":std::string(types::all[i].label);
}
// A same-species census of living, loaded animals. Never infer that
// an adult is off cooldown, in love, or has a valid mate from this count.
inline void herd(Player& player,Actor& aim,std::string_view id,Target t,ExtraData& e){
    struct Memo {
        Target key{};uint64_t generation=0,tick=0,alert=0;
        bool young=false;int64_t unique{};std::string species,census;
    };
    static thread_local std::array<Memo,32> recent{};
    auto& m=recent[runtimeId(t)%recent.size()];
    auto gen=natureGeneration.load(std::memory_order_acquire);
    auto tick=player.getLevel().getCurrentTick().tickID;
    auto uid=aim.hasUniqueID()?aim.getOrCreateUniqueID().rawID:0;
    bool first=m.generation!=gen || m.key!=t || m.unique!=uid || m.species!=id ||
               tick<m.tick || tick-m.tick>100;
    bool baby=aim.isBaby();
    if(first)m={t,gen,tick,0,baby,uid,std::string(id)};
    bool changed=m.young!=baby;
    if(changed)m.alert=baby?0:tick+100;
    m.young=baby;
    if(tick<m.alert)e.add(35,"已成年");
    if(first || changed || tick-m.tick>=10){
        auto center=aim.getPosition();
        int counted=0,young=0,adults=0;
        for(auto* a:player.getLevel().getRuntimeActorList()){
            if(++counted>1024)break;
            if(!a || a->mRemoved || !a->isInWorld() || a->isPlayer() || !a->hasType(ActorType::Mob) ||
               int(a->getDimensionId())!=t.dim || !a->isAlive() || a->isInvisible())continue;
            auto pos=a->getPosition();float x=pos.x-center.x,y=pos.y-center.y,z=pos.z-center.z;
            if(x*x+y*y+z*z<=64 && types::base(a->getTypeName())==id)
                ++(a->isBaby()?young:adults);
        }
        m.census="8m · 成年 "+to_string(adults)+" · 幼年 "+to_string(young)+(counted>1024?" · 局部":"");
        m.tick=tick;
    }
    e.add(35,m.census);
}
inline void collect(Player& player,Target t,std::optional<Preview>& p,uint64_t f,bool owning,bool showChief=false,bool wide=false){
    if(!(f & ((bit(36)-bit(20))&~bit(30))) || int(player.getDimensionId())!=t.dim || (p && p->pendingLoot))return;
    auto& region=player.getDimensionBlockSource();
    bool entity=entityTarget(t);
    auto runtime=entity?runtimeId(t):(owning && p && p->resident?p->resident->runtime:0);
    ExtraData temp;
    auto& e=p?p->extra:temp;
#ifdef LL_PLAT_C
    // A local entity sample goes straight to the HUD, never through ExtraWire.
    if(entity)e.localDetails=true;
#else
    if(wide && runtime)e.wideDetails=true;
#endif
    std::string title;
    if(!entity && !p && enabled(f,26)){
        BlockPos pos{t.x,t.y,t.z};
        if(inRange(region,pos) && types::base(region.getBlock(pos).getTypeName())=="creaking_heart"){
            auto link=owning?livestock::readHeart(player.getLevel(),region,pos,t.dim):heart::Bond{heart::State::Unknown};
            p.emplace(Preview{t});
            heart::send(p->extra,link);
            return;
        }
    }
    if(!entity && (f & (bit(36)-bit(31))))title=garden(region,{t.x,t.y,t.z},e,f,owning);
    if(runtime && (f & ((bit(30)-bit(20))|bit(35)))){
        auto a=player.getLevel().getRuntimeEntity(ActorRuntimeID{runtime},false);
        if(a && a->isInWorld() && !a->isPlayer() && a->isAlive() && a->hasType(ActorType::Mob) &&
           a->getRuntimeID().rawID==runtime && int(a->getDimensionId())==t.dim){
            auto id=types::base(a->getTypeName());
            if(entity && enabled(f,35) && !speciesName(a->getTypeName()).empty())herd(player,*a,id,t,e);
            if(entity && owning && id!="armor_stand")livestock::ownerFacts(*a,id,e);
            if(owning && village::villager(id) && (f & (bit(26)-bit(20)))){
                auto resident=entity && p && p->resident && p->resident->state==village::State::Resident;
                townInfo(*a,region,e,f,entity && showChief,resident?&p->sites:nullptr);
                if(entity && !a->isBaby() && (enabled(f,20) || enabled(f,21))){
                    auto job=resident?p->resident->job:village::jobOf(*a);
                    if(job!=0 && job!=14)trades(*a,e,f);
                }
            }
            if(entity && id!="armor_stand" && (f & (bit(30)-bit(26))))living(*a,e,f);
            if(!p && entity && !e.empty()){
                auto index=types::lookup(types::key(id,true));
                title=index<types::count?std::string(types::all[index].label):compactId(id);
            }
        }
    }
    if(!p && !temp.empty()){p.emplace(Preview{t});p->extra=std::move(temp);p->machine.title=std::move(title);}
}
}
namespace peek::extra {
inline void nature(Player& p,Target t,std::optional<Preview>& data,uint64_t f,bool showChief,bool wide=false){natural::collect(p,t,data,f,true,showChief,wide);}
inline void localNature(Player& p,Target t,std::optional<Preview>& data,uint64_t f){natural::collect(p,t,data,f,false);}
}
#endif

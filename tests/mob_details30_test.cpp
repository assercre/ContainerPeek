// Exercise the actual read/format path with scalar stand-ins. The matching
// client headers are also syntax checked separately against the real SDK.
#include "../src/Preview.h"
#include "../src/AnimalPreview.h"
#include "../src/Presentation.h"
#include <cassert>
#include <iostream>
struct Attribute {int slot;};
namespace SharedAttributes {
    Attribute const& MOVEMENT_SPEED(){static Attribute a{0};return a;}
    Attribute const& ATTACK_DAMAGE(){static Attribute a{1};return a;}
    Attribute const& JUMP_STRENGTH(){static Attribute a{2};return a;}
}
struct AttributeInstance {Attribute const* mAttribute;float mCurrentValue;};
struct Ref {AttributeInstance const* mPtr;};
struct Id {long long rawID;};
namespace SharedTypes::Legacy {enum class ArmorSlot{Head,Torso,Legs,Feet};}
enum class ActorFlags {Sitting,HasDashCooldown};
struct Item {int total;int getMaxDamage()const{return total;}};
struct ItemStackBase {
    Item* mItem{};
    unsigned mCount{};
    int used{};
    bool* mUserData{};
    bool isNull()const{return !mItem;}
    bool isDamageableItem()const{return mItem->total>0;}
    int getDamageValue()const{return used;}
};
int tagNumber(bool value,char const*){return value;}
struct Actor {
    Id owner{42},own{42};
    bool sitting=false,dash=false;
    AttributeInstance values[3]={{&SharedAttributes::MOVEMENT_SPEED(),.238f},
        {&SharedAttributes::ATTACK_DAMAGE(),4.5f},{&SharedAttributes::JUMP_STRENGTH(),.79f}};
    ItemStackBase slots[6]{};
    mutable int reads=0;
    bool hasUniqueID()const{return own.rawID>0;}
    Id getOwnerId()const{return owner;}
    Id getOrCreateUniqueID()const{return own;}
    bool getStatusFlag(ActorFlags f)const{return f==ActorFlags::Sitting?sitting:dash;}
    Ref getAttribute(Attribute const& a)const{
        ++reads;
        return {values[a.slot].mAttribute?&values[a.slot]:nullptr};
    }
    ItemStackBase const& getCarriedItem()const{return slots[0];}
    ItemStackBase const& getOffhandSlot()const{return slots[1];}
    ItemStackBase const& getArmor(SharedTypes::Legacy::ArmorSlot s)const{return slots[2+int(s)];}
};
#define PEEK_MOB_DETAIL_TEST 1
#include "../src/ReadMobDetails.h"
int main(){
    using namespace peek;
    using namespace peek::livestock;
    using T=extra::Tools;
    Actor subject,player;
    auto test=[&](std::string_view id,int flags=31,bool tame=false){
        return readDetails(subject,player,id,flags,tame);
    };
    assert(test("wolf",0,true)==Details{} && subject.reads==0);
    for(auto id:{"zombie","husk","piglin","piglin_brute","hoglin","skeleton","zombie_villager","zombie_villager_v2"}){
        auto d=test(id,T::Conditions);
        assert(!d.condition.empty() && d.taming.empty() && subject.reads==0);
        for(size_t i=0;i<5;++i)assert(!loc::text(d.condition,loc::Lang(i)).empty());
    }
    assert(test("cow",T::Conditions|T::Taming)==Details{});
    assert(test("horse",T::Taming).taming=="未驯服");
    subject.sitting=true;
    auto wolf=test("wolf",T::Taming,true);
    assert(wolf.taming=="由你驯服" && wolf.sitting);
    player.own={110};
    assert(test("wolf",T::Taming,true).taming=="已驯服");
    auto horse=test("horse",T::Attributes);
    assert(subject.reads==3 && horse.stats[0]==238 && horse.stats[1]==4500 && horse.stats[2]==790);
    assert(numberText(238)=="0.238" && numberText(4500)=="4.5" && numberText(0)=="0");
    assert(toMilli(NAN)<0 && toMilli(INFINITY)<0 && toMilli(-1.f)<0);
    subject.values[0].mAttribute=nullptr;
    subject.values[1].mAttribute=&SharedAttributes::JUMP_STRENGTH();
    subject.values[2].mCurrentValue=NAN;
    assert(test("horse",T::Attributes)==Details{});
    subject.dash=true;
    assert(test("camel",T::Cooldowns).dash && !test("camel",0).dash);
    Item sword{250},broken{0};
    bool unbreakable=true;
    for(auto& slot:subject.slots)slot={&sword,1,50};
    auto zombie=test("zombie",T::Wear);
    for(auto v:zombie.wear)assert(v.left==200 && v.total==250);
    assert(test("cow",T::Wear)==Details{});
    subject.slots[0].mUserData=&unbreakable;
    subject.slots[1].used=999;
    subject.slots[2].mItem=&broken;
    subject.slots[3].mCount=0;
    subject.slots[4].mItem=nullptr;
    subject.slots[5].used=-1;
    assert(test("zombie",T::Wear)==Details{});
    Preview preview{forEntity(0,23)};
    extra::Dashboard dashboard;
    extra::gear::State state{true,true,true};
    Layout layout;int requested=0;
    state.details=zombie;
    state.details.dash=true;
    state.details.duplicate=11;
    state.details.stats=horse.stats;
    state.details.taming=wolf.taming;
    state.details.sitting=true;
    state.details.condition=conditionFor("zombie");
    for(size_t i=0;i<5;++i){
        layout.language=loc::Lang(i);
        dashboard.update(preview,layout,Clock::now(),true,requested,false,false,state);
        assert(dashboard.lines.size()==13 && dashboard.icons.size()==13);
        assert(dashboard.lines[3].find("11")!=std::string::npos);
        assert(dashboard.lines[4].find("0.238")!=std::string::npos);
        constexpr std::string_view movement[]={"移动属性","Movement","移動属性","이동 속성","Chỉ số di chuyển"};
        assert(dashboard.lines[4].starts_with(movement[i]));
        for(size_t j=7;j<13;++j){
            assert(dashboard.lines[j].find("200/250")!=std::string::npos);
            assert(dashboard.icons[j]==28);
        }
    }
    state.details={};
    dashboard.update(preview,layout,Clock::now(),false,requested,false,false,state);
    assert(dashboard.lines.empty() && dashboard.icons.empty());
    std::cout<<"PASS: eight conversion sources, owner and sitting, missing/sentinel attributes, six gear slots, cooldowns, 65 label rows, clear\n";
}

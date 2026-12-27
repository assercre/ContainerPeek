#pragma once
#include "MachineInfo.h"
#include "BlockInfo.h"

namespace peek::live {
// Only send bounded numeric readings. Both ends build display strings locally.
// The sole variable field is a spawn type identifier, never an entity name.
inline bool ageValid(BlockInfo const& s){
    return s.animal() && s.level<=1 && s.a<=s.level && !s.b &&
        s.color<=86400 && (s.level || !s.color);
}
inline bool valid(Readout const& r,bool animal,size_t n){
    auto [a,b,c,d]=r.values;
    for(auto v:r.values)if(v< -1 || v>1728000)return false;
    if(r.kind!=Meter::Spawn && !r.species.empty())return false;
    if(r.kind==Meter::Breed)return animal && !d;
    if(r.kind==Meter::Cart)return animal && n==5 && a>=0 && a<=1 && !b && !c && !d;
    if(animal)return false;
    switch(r.kind){
    case Meter::Rail:return !n && a>=0 && a<=1 && b>=0 && b<=1 &&
        (b?(c==-1 || (c>=1 && c<=15)):c==0) && !d;
    case Meter::Heat:return n==3;
    case Meter::Potion:return n==5 && a<=400 && !d;
    case Meter::Craft:return n==9 && a<=1 && b<=1 && c<=511 && !d;
    case Meter::Spawn:return !n && b>=0 && b<=1 && !c && !d &&
        r.species.size()<=64 && r.species.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_:.-/")==std::string::npos;
    case Meter::Bees:return !n && a>=0 && a<=1 && b<=5 && !d;
    case Meter::Transfer:return n==5 && a<=1 && !d;
    case Meter::Dust:return !n && a>=0 && a<=15 && !b && !c && !d;
    case Meter::Repeat:return !n && a>=0 && a<=3 && b>=0 && b<=1 && c<=1 && !d;
    case Meter::Compare:return !n && a<=1 && b<=15 && c<=15 && d<=15;
    default:return false;
    }
}
inline MachineInfo format(Readout const& r){
    auto [a,b,c,d]=r.values;
    switch(r.kind){
    case Meter::Cart:return machines::hopperCart(a!=0);
    case Meter::Rail:return machines::rail(a!=0,b,c);
    case Meter::Heat:return machines::furnace(a,b,c,d);
    case Meter::Potion:return machines::brew(a,b,c);
    case Meter::Breed:{MachineInfo m;machines::breed(m,a,b,c);return m;}
    case Meter::Craft:return machines::crafter(a,b,c);
    case Meter::Spawn:return machines::spawner(r.species,a,b!=0);
    case Meter::Bees:return machines::hive(a!=0,b,c);
    case Meter::Transfer:return machines::hopper(a,b,c);
    case Meter::Dust:return machines::wire(a);
    case Meter::Repeat:return machines::repeater(a,b!=0,c);
    case Meter::Compare:return machines::comparator(a,b,c,d);
    default:return {};
    }
}
}

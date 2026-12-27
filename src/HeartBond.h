#pragma once
#include "ExtraData.h"
#include <charconv>

namespace peek::heart {
// The runtime ID is session-local. Never export a saved UUID or infer a
// relationship from proximity. The existing extra channel carries this tag.
inline constexpr std::string_view prefix="@heart=";
enum class State { None, Unknown, Empty, Missing, Linked };
struct Bond {
    State state=State::None;
    uint64_t runtime=0;
    bool operator==(Bond const&)const=default;
};
inline void send(ExtraData& e,Bond b){
    std::string value(prefix);
    if(b.state==State::Empty)value+="empty";
    else if(b.state==State::Missing)value+="lost";
    else if(b.state==State::Linked && b.runtime)value+=std::to_string(b.runtime);
    else value+="?";
    e.add(26,std::move(value));
}
inline Bond read(ExtraData const& e){
    for(auto const& s:e.lines){
        std::string_view v=s.text;
        if(s.id!=26 || !v.starts_with(prefix))continue;
        v.remove_prefix(prefix.size());
        if(v=="empty")return {State::Empty};
        if(v=="lost")return {State::Missing};
        uint64_t id=0;
        auto end=v.data()+v.size();
        auto [p,ec]=std::from_chars(v.data(),end,id);
        if(ec==std::errc{} && p==end && id)return {State::Linked,id};
        break;
    }
    return {State::Unknown};
}
template<class A>
inline bool matches(A const* actor,int dimension,uint64_t runtime){
    if(!actor || !runtime || !actor->isInWorld() || !actor->isAlive() ||
       int(actor->getDimensionId())!=dimension || actor->getRuntimeID().rawID!=runtime)return false;
    auto const& name=actor->getTypeName();
    return name=="minecraft:creaking" || name=="creaking";
}
} // namespace peek::heart

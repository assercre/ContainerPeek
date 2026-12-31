#pragma once
#include "ExtraWire.h"

namespace peek::extra {
// A suppressed name must not fall through to another copy or the other half.
enum class TitleResult { Missing, Suppressed, Added };

template<class Component,class Inventory>
TitleResult addContainerTitle(ExtraData& data,Component const* main,Inventory&& inventory){
    auto add=[&](std::string_view name){
        constexpr std::string_view prefix="@name ";
        if(name.size()>140-prefix.size() || !wire52::textOK(name) ||
           name.find("§")!=name.npos || name.find_first_not_of(' ')==name.npos ||
           data.lines.size()>=data.maxLines())return TitleResult::Suppressed;
        std::string line(prefix);
        line+=name;
        data.add(2,std::move(line));
        return TitleResult::Added;
    };
    auto read=[&](auto const& value){
        return add(value.mRedactedString?*value.mRedactedString:value.mUnredactedString);
    };
    // Bedrock can keep a placed chest's CustomName on the block actor
    // separately from the inventory. Never retry a rejected filtered value.
    if(main){
        if(main->hasFilteredNameTag())return add(main->getFilteredNameTag());
        if(main->hasCustomName())return read(main->getCustomName());
    }
    auto* c=inventory();
    return c && c->hasCustomName()?read(c->mName):TitleResult::Missing;
}
}

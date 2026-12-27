#pragma once
#include "Sdk.h"
#include "Preview.h"
#include "Localize.h"
#include <mc/deps/nbt/CompoundTagVariant.h>
#include <mc/safety/RedactableString.h>
#include <mc/world/item/Item.h>
#include <mc/locale/I18n.h>
#include <sstream>

namespace peek {
inline std::vector<std::string> splitLines(std::string const& s) {
    std::vector<std::string> lines;
    std::istringstream stream(s);
    for (std::string row;std::getline(stream,row);) if (!row.empty()) lines.push_back(std::move(row));
    return lines;
}
// Only local, display-only item copies receive these fields. The network
// carries typed, bounded properties, not a serialized item or arbitrary NBT.
inline void restoreDisplay(ItemStack& item,Slot const& s) {
    if (!s.detailed()) return;
    auto data=std::make_unique<CompoundTag>();
    if (!s.title.empty()) (*data)["display"]["Name"]=s.title;
    if (!s.lore.empty()) {
        ListTag lore;
        for (auto& line:splitLines(s.lore)) lore.add(std::make_unique<StringTag>(std::move(line)));
        (*data)["display"]["Lore"]=std::move(lore);
    }
    if (s.repair>0) (*data)["RepairCost"]=s.repair;
    if (s.unbreakable) (*data)["Unbreakable"]=uint8_t(1);
    if (!s.enchants.empty()) {
        ListTag ench;
        for (auto e:s.enchants) {
            auto tag=std::make_unique<CompoundTag>();
            (*tag)["id"]=e.id;
            (*tag)["lvl"]=e.level;
            ench.add(std::move(tag));
        }
        (*data)["ench"]=std::move(ench);
    }
    if (!s.contents.empty() && s.id.ends_with("shulker_box")) {
        ListTag items;
        for (auto const& nested:s.contents) {
            auto tag=std::make_unique<CompoundTag>();
            (*tag)["Slot"]=nested.index;
            (*tag)["Name"]=nested.id;
            (*tag)["Damage"]=nested.aux;
            (*tag)["Count"]=nested.count;
            items.add(std::move(tag));
        }
        (*data)["Items"]=std::move(items);
    }
    if (!data->empty()) item.setUserData(std::move(data));
    if (s.maximum && item.isDamageableItem()) item.setDamageValue(short(s.damage));
}
struct HoverText {
    std::vector<std::string> rows;
    bool lamiumGrid=false;
};
inline HoverText describe(ItemStack* item,Slot const& src,Level& level,bool standalone,loc::Lang lang=loc::Lang::Chinese) {
    HoverText result;
    std::string raw;
    bool shulker=src.id.ends_with("shulker_box");
    bool hasGrid=shulker || isBundle(src.id);
    // Request the game's own name, category and extra lines from a copy
    // without contents. The original slot is still used for all 27 icons.
    // This avoids matching translated names or deleting player-written lore.
    try {
        auto formatted=[&](ItemStack const& stack) {
            auto hover=stack.getFormattedHovertext(level,false);
            raw=hover.mRedactedString.value_or(hover.mUnredactedString);
        };
        if(standalone && hasGrid) {
            auto info=src;
            info.contents.clear();
            auto copy=ItemStack::EMPTY_ITEM();
            copy.reinit(std::string_view(info.id),info.count,std::max(0,int(info.aux)));
            if(copy.mItem && !copy.isNull()) {
                restoreDisplay(copy,info);
                formatted(copy);
            }
        } else if(item) formatted(*item);
    } catch (...) {}
    for (auto& row:splitLines(raw)) {
        // Lamium uses private-use blank glyphs as layout reservations in
        // inventory screens. The HUD supplies its own read-only grid.
        if (row.find("\xee\x83\xbf")!=std::string::npos) {
            if (hasGrid) result.lamiumGrid=true;
            continue;
        }
        result.rows.push_back(std::move(row));
    }
    if (result.rows.empty()) result.rows.push_back(src.title.empty()?src.id:src.title);
    if(standalone && shulker) {
        auto& gameLang=getI18n();
        auto category=gameLang.get("tile.storage.tooltip",gameLang.getCurrentLanguage());
        if(!category.empty() && category!="tile.storage.tooltip" && raw.find(category)==std::string::npos)
            result.rows.insert(result.rows.begin()+1,"§9"+category);
    }
    if (src.maximum) {
        auto left=std::to_string(src.maximum-src.damage), max=std::to_string(src.maximum);
        if (raw.find(left+" / "+max)==std::string::npos && raw.find(left+"/"+max)==std::string::npos)
            result.rows.push_back(loc::text("§7耐久 ",lang)+left+" / "+max);
    }
    if(src.unbreakable){
        auto term=loc::catalog().find("无法破坏");
        bool present=false;
        if(term)for(size_t i=0;i<loc::codes.size();++i)
            if(raw.find(term->get(loc::Lang(i)))!=std::string::npos){present=true;break;}
        if(!present)result.rows.emplace_back(loc::word("§9无法破坏",lang));
    }
    if (raw.empty()) {
        for (auto e:src.enchants) result.rows.push_back(loc::text("§7附魔 #",lang)+std::to_string(e.id)+"  "+std::to_string(e.level));
        for (auto& line:splitLines(src.lore)) result.rows.push_back("§5"+line);
    }
    if (raw.find(src.id)==std::string::npos && result.rows.front()!=src.id)
        result.rows.emplace_back("§8"+src.id);
    return result;
}
} // namespace peek

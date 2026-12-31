#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace peek::statues {
inline bool isStatue(std::string_view name) {
    if (!name.starts_with("minecraft:")) return false;
    name.remove_prefix(10);
    if (name.starts_with("waxed_")) name.remove_prefix(6);
    return name=="copper_golem_statue" || name=="exposed_copper_golem_statue" ||
        name=="weathered_copper_golem_statue" || name=="oxidized_copper_golem_statue";
}
struct Anchor {float x=0,y=0;};
struct Label {float right,bottom;int count;};
struct Slot {std::string id; int count=0;};
struct Box {
    std::array<Slot,27> slots;
    bool copper=false,occupied=false;
    bool clear() {
        // Every UI layer calls beforeView. A non-container layer after the
        // first reset should not touch all 27 item records again.
        if(!occupied)return false;
        for(auto& s:slots) s.count=0;
        occupied=copper=false;
        return true;
    }
    void set(int index,std::string_view name,std::string_view block,int count) {
        if(index<0 || index>=27 || count<1 || count>255 || slots[index].count) return;
        occupied=true; // A non-statue slot also has a count to clear.
        auto& s=slots[index];
        s.count=count;
        s.id=isStatue(name)?name:(isStatue(block)?block:std::string_view{});
        copper|=!s.id.empty();
    }
    // The host flushes the quantity labels together in slot order. Each
    // ends at (cell.right,cell.bottom+1), including the one-unit cell rim.
    // Require the whole pattern to match, including missing and singleton slots.
    std::optional<Anchor> labels(Label const* values,size_t n) const {
        if(!copper || !n || n>27) return {};
        size_t k=0;
        Anchor first;
        for(int i=0;i<27;i++) {
            if(slots[i].count<=1) continue;
            if(k>=n || values[k].count!=slots[i].count) return {};
            auto x=values[k].right-17.f-18.f*(i%9),y=values[k].bottom-18.f-18.f*(i/9);
            if(!std::isfinite(x) || !std::isfinite(y)) return {};
            if(!k) first={x,y};
            if(std::abs(first.x-x)>.26f || std::abs(first.y-y)>.26f) return {};
            ++k;
        }
        return k==n ? std::optional<Anchor>{first} : std::nullopt;
    }
    template<class Draw> void visit(Anchor top, Draw draw) const {
        if(!copper) return;
        for(int i=0;i<27;i++) {
            auto const& s=slots[i];
            if(s.count && isStatue(s.id)) draw(s,top.x+18.f*(i%9),top.y+18.f*(i/9));
        }
    }
};

// Lamium reserves six lines with the blank U+E0FF glyph for shulker contents.
// A food icon, bundle or ordinary tooltip does not have this reservation.
inline constexpr std::string_view blank="\xee\x83\xbf";
struct Marker {int line,glyphs;};
inline std::optional<Marker> marker(std::string_view text) {
    if(text.size()<6*11*blank.size() || text.find(blank)==text.npos) return {};
    int run=0,prev=0;
    for(int line=0;line<256 && !text.empty();++line) {
        auto end=text.find('\n');
        auto row=text.substr(0,end);
        int count=0;
        while(!row.empty()) {
            if(row.starts_with(blank)) {row.remove_prefix(blank.size());++count;}
            else if(row.starts_with("\xc2\xa7") && row.size()>=3) row.remove_prefix(3);
            else if(row[0]=='\r') row.remove_prefix(1);
            else {count=0;break;}
        }
        if(line && count>=11 && count<=162) {
            run=prev==count?run+1:1;
            if(run==6) return Marker{line-5,count};
        } else run=0;
        prev=count;
        if(end==text.npos) break;
        text.remove_prefix(end+1);
    }
    return {};
}
inline std::optional<Anchor> locate(Marker m,float x,float y,float width,double inverseScale) {
    if(!(width>=1.f && width<=16.f) || !std::isfinite(x) || !std::isfinite(y)) return {};
    float extra=m.glyphs*width-162.f;
    if(extra<-.01f || extra>width+.01f) return {};
    if(!std::isfinite(inverseScale) || inverseScale<=0) inverseScale=1;
    auto snap=[&](float v){return float(std::round(v/inverseScale)*inverseScale)+1.f;};
    return Anchor{snap(x+extra*.5f),snap(y+10.f*m.line+3.f)};
}
inline int parseCount(std::string_view label) {
    if(label.empty() || label.size()>3) return 0;
    int result=0;
    for(auto c:label) {if(c<'0'||c>'9') return 0;result=result*10+c-'0';}
    return result;
}
}

#ifdef LL_PLAT_C
#include "ReadContainer.h"
#include <mc/client/gui/Font.h>
#include <mc/client/gui/screens/ScreenController.h>
#include <mc/client/gui/screens/controllers/ContainerScreenController.h>
#include <mc/deps/core/string/HashedString.h>
#include "ClientStartup.h"
#include <ll/api/mod/ModManagerRegistry.h>
namespace peek::statues {
inline std::atomic_bool active=false;
inline std::atomic_uint stages=0;
inline unsigned takeStages(){
    // Diagnostic flags are independent of tooltip data. A concurrent first
    // flag that misses the idle check remains queued for the next UI layer.
    if(!stages.load(std::memory_order_relaxed))return 0;
    return stages.exchange(0);
}
inline bool installed=false;
struct Frame {
    Box box;
    std::optional<Anchor> position;
    bool inventory=false,overlay=false,drawn=false,drawing=false;
    double inv=1;
};
inline thread_local Frame pass;
inline void beforeView(ll::event::BeforeUIRenderEvent& ev) {
    pass.inventory=pass.overlay=pass.drawn=false;
    pass.box.clear();
    pass.position.reset();
    if(!active.load(std::memory_order_relaxed)) return;
    auto controller=ev.screenView().mController.get();
    if(!controller || !controller->_isContainerScreen()) return;
    pass.inv=ev.uiRenderContext().mClient.getGuiData()->mInvGuiScale;
    pass.inventory=true;
}
inline void beginOverlay(ll::event::AfterUIRenderEvent& e) {
    if(!active.load(std::memory_order_relaxed)) return;
    auto controller=e.screenView().mController.get();
    pass.inventory=controller && controller->_isContainerScreen();
    pass.overlay=pass.inventory;
    if(pass.inventory) stages.fetch_or(1);
}
// Read only the hovered item. Do not change the stack, its NBT or the
// decoded preview. Lamium retains control of normal slots and all bundles.
LL_TYPE_INSTANCE_HOOK(HoveredItem,ll::memory::HookPriority::Normal,ContainerScreenController,
    &ContainerScreenController::_getVisualItemStack,ItemStackBase const&,std::string const& collection,int index) {
    auto const& item=origin(collection,index);
    if(!pass.overlay || !pass.inventory || pass.drawing || !active.load(std::memory_order_relaxed)) return item;
    try {
        if(!item.mItem || !item.mUserData || !item.getTypeName().ends_with("shulker_box")) return item;
        stages.fetch_or(2);
        auto& box=pass.box;
        box.clear();
        forItems(*item.mUserData,"Items",27,[&](CompoundTag const& entry) {
            auto name=tagText(entry,"Name",maxName);
            auto it=entry.mTags.find("Block");
            std::string block;
            if(it!=entry.mTags.end() && it->second.hold(Tag::Compound))
                block=tagText(it->second.get<CompoundTag>(),"name",maxName);
            box.set(tagNumber(entry,"Slot",-1),name,block,tagNumber(entry,"Count"));
        });
        if(box.copper) stages.fetch_or(4);
    } catch(...) {pass.box.clear();stages.fetch_or(32);}
    return item;
}
LL_TYPE_INSTANCE_HOOK(GridText,ll::memory::HookPriority::Normal,Font,&Font::$drawCached,void,
    ScreenContext& screen,std::string_view text,float x,float y,mce::Color const& color,
    bool ignore,bool darken,bool symbol,mce::MaterialPtr const* mat,int caret,bool shadow,
    float padding,mce::Color const& reset,mce::Color const& shader,float outline,float offset,
    OffscreenCaptureDescription const& capture,bool normals) {
    if(pass.inventory && !pass.drawing && active.load(std::memory_order_relaxed)) {
        if(auto m=marker(text)) {
            stages.fetch_or(8);
            pass.position=locate(*m,x,y,float(getLineLength(blank,1,false)),pass.inv);
            if(pass.position) stages.fetch_or(16);
        }
    }
    origin(screen,text,x,y,color,ignore,darken,symbol,mat,caret,shadow,padding,reset,shader,outline,offset,capture,normals);
}
// Draw between the host's icons and quantities, or at the end of the
// overlay if there is no quantity batch. Only cover the 16x16 icon well.
inline void paint(MinecraftUIRenderContext& ui,Anchor anchor,bool redrawCounts) {
    if(pass.drawing || pass.drawn || !pass.box.copper || !std::isfinite(anchor.x) || !std::isfinite(anchor.y)) return;
    pass.drawing=true;
    try {
        BaseActorRenderContext rc(ui.mScreenContext,ui.mClient,ui.mClient.getMinecraftGame_DEPRECATED());
        bool labels=false;
        pass.box.visit(anchor,[&](Slot const& s,float x,float y){
            auto model=ItemStack::EMPTY_ITEM();
            model.reinit(std::string_view(s.id),s.count,0);
            if(model.isNull() || !model.mItem) {stages.fetch_or(32);return;}
            model.mShowPickUp=false;
            model.mWasPickedUp=false;
            model.mPickupTime=std::chrono::steady_clock::now()-std::chrono::seconds(5);
            ui.fillRectangle(RectangleArea{x,x+16,y,y+16},mce::Color{.129f,.102f,.137f,1.f},1.f);
            ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
            rc.mItemRenderer.renderGuiItemNew(rc,model,0,x,y,false,1.f,1.f,1.f,0);
            if(redrawCounts && s.count>1) {
                TextMeasureData style{1.f,0.f,true,false,true,ui::TextAlignment::Right};
                CaretMeasureData caret{-1,false};
                ui.drawDebugText(RectangleArea{x-1,x+17,y+8,y+18},std::to_string(s.count),
                    mce::Color(0xffffffu),1.f,ui::TextAlignment::Right,style,caret);
                labels=true;
            }
            stages.fetch_or(64);
            pass.drawn=true;
        });
        if(labels) ui.flushText(0,std::nullopt);
    } catch(...) {stages.fetch_or(32);}
    pass.drawing=false;
}
inline void beforeCounts(MinecraftUIRenderContext& ui) {
    if(!pass.inventory || !pass.box.copper || pass.drawn || pass.drawing ||
       !active.load(std::memory_order_relaxed)) return;
    auto const& batch=ui.mTextToDraw.get();
    if(batch.empty() || batch.size()>27) return;
    std::array<Label,27> labels{};
    size_t count=0;
    for(auto const& item:batch) {
        std::variant<std::string,std::string_view> const& text=item.mText;
        if(text.valueless_by_exception()) return;
        int n=std::visit([](auto const& str){return parseCount(str);},text);
        if(n<=1) return;
        RectangleArea const& area=item.mArea;
        labels[count++]={area._x1,area._y1,n};
    }
    stages.fetch_or(128);
    if(auto a=pass.box.labels(labels.data(),count)) {
        if(pass.position && (std::abs(pass.position->x-a->x)>1.f || std::abs(pass.position->y-a->y)>1.f)) return;
        if(!pass.position && count<2) return;
        stages.fetch_or(256);
        paint(ui,pass.position.value_or(*a),false);
    }
}
inline void finish(ll::event::AfterUIRenderEvent& ev) {
    if(!pass.inventory || !active.load(std::memory_order_relaxed)) return;
    if(pass.box.copper && pass.position && !pass.drawn) {
        stages.fetch_or(512);
        paint(ev.uiRenderContext(),*pass.position,true);
    }
    pass.inventory=false;
}
inline bool install() {
    return OptionalHooks<HoveredItem,GridText>::change(true);
}
inline bool connect(bool enabled) {
    active.store(false);
    if(!enabled) return true;
    auto m=ll::mod::ModManagerRegistry::getInstance().getMod("Lamium");
    if(!m || !m->isEnabled()) return false;
    auto const& v=m->getManifest().version;
    if(!v || v->major!=0 || v->minor!=11 || v->patch!=0) return false;
    if(!installed) installed=install();
    active.store(installed);
    return installed;
}
inline void stop() {
    active.store(false);
    if(installed) {
        OptionalHooks<HoveredItem,GridText>::change(false);
        installed=false;
    }
    stages.store(0);
}
}
#endif

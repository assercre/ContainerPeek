#pragma once
#include "Panel.h"
#include "Presentation.h"
#include "ChestHandoff.h"
#include "AnimalPreview.h"
#include "ItemDisplay.h"
#include "Vanilla.h"
#include "PackStyle.h"
#include <utility>
#include <mc/resources/ResourcePackManager.h>
#include <mc/locale/I18n.h>
#include <mc/world/level/block/Block.h>
#ifdef LL_PLAT_C
#include <mc/world/actor/ActorDataIDs.h>
#endif
#include <mc/client/gui/FontHandle.h>

namespace peek {
class Hud {
    bool deepTips=true;
    device::HopperMotion hopperMotion;
    device::CureMotion cureMotion;
    struct Icon {
        Slot src;
        std::unique_ptr<ItemStack> item;
        std::string label,shortName;
        std::string const& name(){
            if(shortName.empty())shortName=!src.title.empty()?src.title:item?item->getHoverName():src.id;
            return shortName;
        }
        void set(Slot const& s,bool reuse=false) {
            if (src==s) return;
            if(reuse && item && src.count && s.count && src.count!=s.count && sameStack(src,s) &&
               !src.deferred && !s.deferred && src.maxStack==s.maxStack){
                src.count=s.count;
#ifdef LL_PLAT_C
                item->mCount=s.count;
#endif
                label=s.count>1?std::to_string(s.count):"";
                return;
            }
            item.reset();
            src=s;
            shortName.clear();
            label=s.count>1 ? std::to_string(s.count) : "";
            if (!s.count || s.id=="containerpeek:unknown") return;
            auto copy=std::make_unique<ItemStack>(ItemStack::EMPTY_ITEM());
            copy->reinit(std::string_view(s.id),s.count,std::max(0,int(s.aux)));
            if (copy->isNull()) return;
            restoreDisplay(*copy,s);
            finish(std::move(copy));
        }
        void fromBlock(Block const& block) {
            item.reset();src={};label.clear();
            auto id=block.getTypeName();
            if(id.empty() || types::base(id)=="air" || id.ends_with("water") || id.ends_with("lava"))return;
            auto copy=std::make_unique<ItemStack>(ItemStack::EMPTY_ITEM());
            copy->reinit(block,1);
            if(copy->isNull() || !copy->mItem)return;
            src=Slot{std::string(id),1};
            finish(std::move(copy));
        }
        void finish(std::unique_ptr<ItemStack> copy){
            // Rebuilding a HUD copy (including a shulker slot) is never a pickup.
            copy->mShowPickUp=false;
            copy->mWasPickedUp=false;
            copy->mPickupTime=std::chrono::steady_clock::now()-std::chrono::seconds(5);
            item=std::move(copy);
        }
    };
    std::weak_ptr<Preview const> iconSource;
    std::array<Icon,maxSlots> icons{};
    std::array<Icon,64> inside{};
    Icon titleIcon,bottle,foundation,priorTitle;
    unsigned priorAccent=0;
    unsigned underData=0;
    PackStyle pack;
    uint64_t occupiedMask=0;
    Capacity capacity{};
    Health lastHealth{};
    std::string healthText;
    bool capacityReady=false,capacitySignal=false;
    std::string capacityText,signalText,matchLabel;
    int matchSlot=-1;
    StackMatches matchesInView;
    bool adaptive=true;
    loc::Lang language=loc::Lang::Chinese;
    std::string potionTitle,underId,underName;
    void readStyle(IClientInstance& client) {
        if(pack.scanned || !adaptive)return;
        // One read per world. Retain strings only and ask the active stack for
        // each texture at draw time, including after a resource reload.
        try {
            auto& loader=client.getResourcePackManager();
            for(std::string_view path:{"ui/ui_common.json","ui/chest_screen.json"}) {
                std::string json;
                if(loader.load(ResourceLocation(Core::PathView(path)),json))pack.read(json);
            }
        } catch(...) {pack=PackStyle{};}
        pack.finish();
    }
    std::string heading;
    bool isDouble=false,headingActor=false,headingGrowing=false;
    std::string headingType;
    void setHeading(Block const* block,Actor const* actor,bool large,bool growing) {
        auto type=actor?types::actorDisplayId(*actor):std::string_view(block->getTypeName());
        if(headingType==type && !heading.empty() && isDouble==large &&
           headingActor==bool(actor) && headingGrowing==growing)return;
        headingType=type;
        headingActor=bool(actor);headingGrowing=growing;isDouble=large;
        auto id=containerItemId(growing && !actor?plantItem(type):std::string_view(type));
        std::string actorLabel;
        if(actor) {
            if(village::villager(types::base(type))){
                actorLabel="村民";id="minecraft:villager_spawn_egg";
            }else if(village::zombie(types::base(type))){
                actorLabel="僵尸村民";id="minecraft:zombie_villager_spawn_egg";
            }else if(auto i=types::lookup(types::key(type,true));i<types::count && village::canConvert(types::base(type))){
                actorLabel=types::all[i].label;
                id+="_spawn_egg";
            }else if(auto species=speciesName(id);!species.empty()){
                actorLabel=species;
                auto kind=types::key(id,true);
                id=kind=="ender_dragon"?"minecraft:dragon_egg":kind=="wither"?"minecraft:nether_star":
                   std::string("minecraft:")+std::string(kind)+"_spawn_egg";
            }
            else if(id=="minecraft:armor_stand") actorLabel="盔甲架";
            else if(id=="minecraft:chest_minecart") actorLabel="运输矿车";
            else if(id=="minecraft:hopper_minecart") actorLabel="漏斗矿车";
            else if(id.ends_with("chest_raft")) {
                id="minecraft:bamboo_chest_raft"; actorLabel="运输竹筏";
            } else if(id.ends_with("chest_boat")) {
                id="minecraft:oak_chest_boat"; actorLabel="运输船";
            } else {
                auto& i=getI18n();
                auto key="entity."+id.substr(id.find(':')+1)+".name";
                actorLabel=i.get(key,i.getCurrentLanguage());
                if(actorLabel.empty() || actorLabel==key)actorLabel=std::string(types::base(type));
                // Only use known vanilla eggs. Unknown custom mobs get the HUD mob mark.
                auto kind=types::base(type);
                constexpr std::string_view eggs[]{"blaze","bogged","breeze","cave_spider","creeper","drowned",
                    "elder_guardian","enderman","endermite","evocation_illager","ghast","guardian","magma_cube",
                    "phantom","pillager","ravager","shulker","silverfish","slime","spider","stray","vex",
                    "vindicator","warden","witch","wither_skeleton","zoglin","zombie_pigman","allay","bat",
                    "cod","glow_squid","parrot","pufferfish","salmon","squid","tropicalfish","wandering_trader"};
                if(std::find(std::begin(eggs),std::end(eggs),kind)!=std::end(eggs))id+="_spawn_egg";
                else id.clear();
            }
        }
        if(growing && block){
            auto i=types::lookup(types::key(type));
            actorLabel=i<types::count?std::string(types::all[i].label):block->buildDescriptionName();
        }
        if(id.empty())titleIcon=Icon{};
        else titleIcon.set(Slot{id,1});
        heading=(actor || growing)?actorLabel:titleIcon.item?titleIcon.item->getHoverName():block->buildDescriptionName();
        if(!actor && types::base(type)=="creaking_heart")heading="嘎枝之心";
        if (large) {
            auto& i=getI18n();
            std::string key=id.find("copper_chest")!=std::string::npos?"container.chestDoubleCopper":"container.chestDouble";
            auto label=i.get(key,i.getCurrentLanguage());
            heading=label.empty() || label==key?"大箱子":label;
            if (id=="minecraft:trapped_chest") heading="大型陷阱箱";
        }
        if (heading.empty()) heading="容器";
    }
    std::optional<Slot> described;
    HoverText tip;
    std::unique_ptr<Hud> deeper;
    std::optional<TipBox> tipBox;
    struct TipLayout {
        uint64_t occupied{};
        int cols{},rows{};
        float width{},height{},sw{},sh{};
        Grid anchor{};
        bool standalone{},bundle{},nested{};
        void measure(Slot const& slot,HoverText const& text,bool native){
            standalone=native;
            bundle=isBundle(slot.id);
            nested=slot.id.ends_with("shulker_box") || !slot.contents.empty();
            int cells=bundle?0:int(nestedLimit(slot.id));
            for(auto const& entry:slot.contents)if(entry.index<64){
                occupied|=uint64_t{1}<<entry.index;
                cells=std::max(cells,int(entry.index)+1);
            }
            cols=bundle?std::min(8,std::max(4,cells)):std::max(1,std::min(cells,9));
            rows=(cells+cols-1)/cols;
            width=nested?float(18*cols):32.f;
            for(auto const& row:text.rows)width=std::max(width,estimate(row)+2);
            width+=10;
            height=10+11*float(text.rows.size())+(nested?3.f+18*rows:0.f);
        }
        bool samePlacement(float w,float h,Grid const& g)const{
            return sw==w && sh==h && anchor.x==g.x && anchor.y==g.y && anchor.w==g.w &&
                   anchor.h==g.h && anchor.k==g.k;
        }
    } tipLayout;
    int originIndex=-1;
    Pointer lastPointer{};
    bool headingIntoTip=false;
    // Keep a nested panel reachable across intervening slots only during
    // uninterrupted motion aimed into its actual bounds. No timeout, extra
    // hit margin, or grace period when leaving the panel.
    bool movingIntoTip(Pointer p)const{
        if(!tipBox)return false;
        auto const& b=*tipBox;
        float dx=p.x-lastPointer.x,dy=p.y-lastPointer.y;
        if(dx==0 && dy==0)return false;
        auto between=[](float v,float lo,float span){return v>=lo && v<lo+span;};
        if((p.x<b.x && dx>0) || (p.x>=b.x+b.w && dx<0)){
            float x=dx>0?b.x:b.x+b.w;
            if(between(p.y+(x-p.x)*dy/dx,b.y,b.h))return true;
        }
        if((p.y<b.y && dy>0) || (p.y>=b.y+b.h && dy<0)){
            float y=dy>0?b.y:b.y+b.h;
            if(between(p.x+(y-p.y)*dx/dy,b.x,b.w))return true;
        }
        return false;
    }
    bool overTrail(Pointer p)const{
        if(!tipBox)return false;
        auto const& b=*tipBox;
        return (p.x>=b.x && p.x<b.x+b.w && p.y>=b.y && p.y<b.y+b.h)
            || (headingIntoTip && movingIntoTip(p)) || (deeper && deeper->overTrail(p));
    }
    int followTrail(int index,Pointer point)const{
        if(originIndex!=index && originIndex>=0 && tipLayout.occupied && overTrail(point))
            return originIndex;
        return index;
    }
    size_t used=0;
    void forgetTip() {
        if (!described) return;
        tipBox.reset();originIndex=-1;headingIntoTip=false;
        if(deeper)deeper->forgetTip();
        for(auto bits=tipLayout.occupied;bits;bits&=bits-1)inside[std::countr_zero(bits)]=Icon{};
        tipLayout={};
        described.reset();
        tip={};
    }
    static std::string heightCaption(uint16_t height,loc::Lang lang){
        auto n=std::to_string(height);
        switch(lang){
        case loc::Lang::English:return n+(height==1?" block tall":" blocks tall");
        case loc::Lang::Japanese:return "高さ "+n+" ブロック";
        case loc::Lang::Korean:return "높이 "+n+"블록";
        case loc::Lang::Vietnamese:return "Cao "+n+" khối";
        default:return "高度 "+n+" 格";
        }
    }
    static float estimate(std::string_view line) {
        float units=0,extra=0;
        for(size_t i=0;i<line.size();) {
            auto c=static_cast<unsigned char>(line[i]);
            if (c==0xc2 && i+2<line.size() && (unsigned char)line[i+1]==0xa7) {
                if(line[i+2]=='l')extra=1;
                if(line[i+2]=='r')extra=0;
                i+=3; continue;
            }
            units+=extra;
            if (c<128) {units+=c==' '?4.f:6.5f;++i;}
            else {units+=10.f;i+=c<224?2:(c<240?3:4);}
        }
        return units;
    }
    struct Canvas {
        MinecraftUIRenderContext& ui;
        float opacity,reveal;
        float labelFactor=1.f;
        // Larger labels stay in their allotted column; icons and stack counts
        // keep the size dictated by the resource pack's slot geometry.
        float fitLabel(float k,float width,float cells)const{
            return std::min(k*labelFactor,width/std::max(1.f,cells));
        }
        Vanilla skin;
        unsigned features=0;
        bool hasFill=false;
        Canvas(MinecraftUIRenderContext& context,float alpha,float fade=1.f)
            :ui(context),opacity(alpha*fade),reveal(fade),skin(ui,opacity){}
        void box(float x,float y,float w,float h,unsigned color) {
            if (w<=0 || h<=0) return;
            ui.fillRectangle(RectangleArea{x,x+w,y,y+h},mce::Color(color),opacity);
            hasFill=true;
        }
        void flushFill() {
            if(!hasFill) return;
            ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
            hasFill=false;
        }
        void inset(float x,float y,float w,float h,float k,unsigned tint) {
            drawInset([&](auto... a){box(a...);},x,y,w,h,k,tint);
        }
        void stageMark(float x,float y,float k,bool grown,bool paused=false){
            drawStage([&](auto... a){box(a...);},x,y,k,grown,paused);
        }
        void well(Cell a,float scale,bool selected) {
            box(a.x,a.y,a.size,a.size,0x373737);
            box(a.x+scale,a.y+scale,a.size-scale,a.size-scale,0xf5f5f5);
            box(a.x+scale,a.y+scale,a.size-2*scale,a.size-2*scale,selected?0xd7d7d7:0x8b8b8b);
        }
        // Slide only the lower edge. Full rows keep the resource pack's
        // own texture. At most one unfinished row needs a temporary bevel.
        void unfolding(Grid body,WellFlow const& flow){
            float k=body.k,pitch=18*k,top=body.y+4*k;
            float h=std::clamp(flow.bottom-top,0.f,pitch*flow.rows);
            body.rows=std::min(flow.rows,int((h+.0001f)/pitch));
            body.h=8*k+body.rows*pitch;
            if(body.rows)grid(body,body.columns*body.rows>=4);
            float part=h-pitch*body.rows;
            if(part<=.001f)return;
            float x=body.x+(body.w-pitch*body.columns)*.5f,y=top+body.rows*pitch;
            float edge=std::min(k,part*.5f);
            for(int i=0;i<body.columns;++i,x+=pitch){
                box(x,y,pitch,part,0x373737);
                box(x+k,y+edge,pitch-k,part-edge,0xf5f5f5);
                box(x+k,y+edge,pitch-2*k,part-2*edge,0x8b8b8b);
            }
            flushFill();
        }
        void folding(Card const& card){
            auto const& flow=card.flow;
            auto const& b=card.shell();
            auto final=card.wells();
            float alpha=opacity;
            // Keep moving recesses behind the new labels. No icon from the
            // old inventory is ever copied onto a new object.
            opacity*=.72f*(1-flow.progress);
            for(int i=0;i<flow.origin.count;++i){
                auto a=flow.fold(i,final,b);
                if(a.size<.45f || a.size>b.w-6*b.k || a.size>b.h-6*b.k)continue;
                a.x=std::clamp(a.x,b.x+3*b.k,std::max(b.x+3*b.k,b.x+b.w-3*b.k-a.size));
                a.y=std::clamp(a.y,b.y+3*b.k,std::max(b.y+3*b.k,b.y+b.h-3*b.k-a.size));
                well(a,a.size/18.f,false);
            }
            flushFill();opacity=alpha;
        }
        void grid(Grid const& r,bool joined=false) {
            if (skin.slots(r,r.columns*r.rows,false,joined)) { features|=32; return; }
            float q=r.k,w=18*r.columns*q, x=r.x+(r.w-w)*.5f,y=r.y+4*q,h=r.h-8*q;
            box(x,y,w,h,0x8b8b8b);
            for (int i=0;i<r.columns;++i) {
                box(x+18*q*i,y,q,h,0x373737);
                box(x+(18*i+17)*q,y,q,h,0xf5f5f5);
            }
            for (int i=0;i<r.rows;++i) {
                box(x,y+18*q*i,w,q,0x373737);
                box(x,y+(18*i+17)*q,w,q,0xf5f5f5);
            }
            flushFill();
        }
        bool hasText=false;
        void text(std::string label,RectangleArea const& rect,ui::TextAlignment align,float size) {
            TextMeasureData style{size,0.f,true,false,true,align};
            CaretMeasureData caret{-1,false};
            ui.drawDebugText(rect,std::move(label),mce::Color(0xffffffu),reveal,align,style,caret);
            hasText=true;
        }
        void flush(){if (hasText) {ui.flushText(0.f,std::nullopt);hasText=false;}}
        std::optional<BaseActorRenderContext> rc;
        void line(float x,float y,float width,float k,std::string const& text,unsigned color=0x252730,bool right=false){
            if(text.empty() || width<=0)return;
            auto a=right?ui::TextAlignment::Right:ui::TextAlignment::Left;
            float size=fitLabel(k,width,estimate(text));
            float top=y+4.5f*(k-size);
            TextMeasureData style{size,0.f,false,false,true,a};
            CaretMeasureData caret{-1,false};
            ui.drawDebugText({x,x+width,top,top+12*size},std::string(text),mce::Color(color),reveal,a,style,caret);
            hasText=true;
        }
        void glyph(Icon const& icon,Cell cell,float scale,bool count=true,float alpha=1.f) {
            if (!icon.src.count) return;
            alpha*=reveal;
            auto x=cell.x+(cell.size-16*scale)*.5f,y=cell.y+(cell.size-16*scale)*.5f;
            if (icon.item) {
                if (!rc) rc.emplace(ui.mScreenContext,ui.mClient,ui.mClient.getMinecraftGame_DEPRECATED());
                rc->mItemRenderer.renderGuiItemNew(*rc,*icon.item,0,x,y,false,alpha,1.f,scale,0);
                if (icon.src.foil) rc->mItemRenderer.renderGuiItemNew(*rc,*icon.item,0,x,y,true,alpha,1.f,scale,0);
                if (!icon.item->mShowPickUp && !icon.item->mWasPickedUp) features|=16;
            } else text("?",{x,x+16*scale,y+2*scale,y+16*scale},ui::TextAlignment::Center,scale);
            if (icon.src.maximum && icon.src.damage && !icon.src.unbreakable) {
                float ratio=1.f-float(icon.src.damage)/icon.src.maximum;
                unsigned red=unsigned(std::min(1.f,2.f-2.f*ratio)*255);
                unsigned green=unsigned(std::min(1.f,2.f*ratio)*245);
                box(x+scale,y+13*scale,14*scale,2*scale,0x171717);
                box(x+scale,y+13*scale,std::max(1.f,std::round(13*ratio))*scale,scale,(red<<16)|(green<<8)|0x13);
                features|=4;
            }
            if (count && !icon.label.empty())
                text(icon.label,{x-scale,x+16*scale,y+8*scale,y+18*scale},ui::TextAlignment::Right,scale*.87f);
        }
    };
    void drawTip(Canvas& canvas,Slot const& slot,ItemStack* item,Level& level,float sw,float sh,
                 Pointer cursor,Grid const* panel,bool standalone,int from=-1,int depth=0,bool sameSource=false) {
        // Only immutable snapshots and child icons owned by this tooltip may
        // skip a recursive comparison. Inventory hover still checks the live slot.
        if (!described || from!=originIndex || tipLayout.standalone!=standalone ||
            (!sameSource && *described!=slot)) {
            forgetTip();
            described=slot;originIndex=from;
            tip=describe(item,slot,level,standalone,language);
            tipLayout.measure(slot,tip,standalone);
            for (auto const& s:slot.contents)
                if(s.index<inside.size()){
                    if(s.nestedDetail.empty())inside[s.index].set(Slot{s.id,s.count,s.aux,s.foil});
                    else inside[s.index].set(s.nestedDetail.front());
                }
        }
        auto& features=canvas.features;
        features|=1;
        if (tip.lamiumGrid) features|=8;
        auto const nested=tipLayout.nested,bundle=tipLayout.bundle;
        auto const cols=tipLayout.cols,rows=tipLayout.rows;
        TipBox box;
        if(panel && nested && tipBox && tipLayout.samePlacement(sw,sh,*panel)){
            headingIntoTip=movingIntoTip(cursor);
            lastPointer=cursor;
            box=*tipBox;
        }else{
            box=fitTip(sw,sh,tipLayout.width,tipLayout.height,cursor,panel);
            if(panel && nested){
                headingIntoTip=false;
                lastPointer=cursor;
                tipBox=box;
                tipLayout.sw=sw;tipLayout.sh=sh;tipLayout.anchor=*panel;
            }
        }
        auto [tx,ty,tw,th,q]=box;
        unsigned accent=adaptive?shulkerColor(slot.id,slot.aux):0;
        canvas.skin.theme(adaptive && accent?&pack.shulker:nullptr,accent);
        canvas.box(tx,ty,tw,th,0x100d15);
        canvas.box(tx+q,ty+q,tw-2*q,th-2*q,accent?mix(accent,0xffffff,24):0x5e3e82);
        canvas.box(tx+2*q,ty+2*q,tw-4*q,th-4*q,accent?mix(0x130f19,accent,16):0x201827);
        canvas.flushFill();
        float y=ty+5*q;
        for (auto const& row:tip.rows) {
            canvas.text(row,{tx+5*q,tx+tw-3*q,y,y+11*q},ui::TextAlignment::Left,q);
            y+=11*q;
        }
        if (nested) {
            features|=bundle?512:2;
            float width=(8+18*cols)*q;
            Grid small{tx+(tw-width)*.5f,y-q,width,(8+18*rows)*q,q,cols,rows};
            canvas.grid(small,panel!=nullptr);
            int next=-1;
            for(auto bits=tipLayout.occupied;bits;bits&=bits-1){
                int i=std::countr_zero(bits);
                auto cell=slotCell(small,i,false);
                if(panel && deepTips && depth<3 && inside[i].src.count && cell.contains(cursor)){
                    next=i;
                    canvas.box(cell.x+q,cell.y+q,16*q,16*q,0xd9e4ce);
                    canvas.flushFill();
                }
                canvas.glyph(inside[i],cell,q);
            }
            if(deeper && deepTips)next=deeper->followTrail(next,cursor);
            if(next>=0 && next<int(inside.size()) && inside[next].src.count && deepTips && depth<3 && panel){
                canvas.flush();
                if(!deeper)deeper=std::make_unique<Hud>();
                deeper->adaptive=adaptive;
                deeper->setLanguage(language);
                Grid previous{tx,ty,tw,th,q,cols,rows};
                auto& hover=inside[next];
                deeper->drawTip(canvas,hover.src,hover.item.get(),level,sw,sh,cursor,&previous,standalone,next,depth+1,true);
                features|=2048;
            }else if(deeper)deeper->forgetTip();
        }
        canvas.flush();
    }
public:
    extra::Dashboard dashboard;
    static void badge(MinecraftUIRenderContext& ui,std::string const& text,float w,float h,bool center=false,float inset=0,std::array<float,4>* bounds=nullptr,Preferences const* hint=nullptr) {
        if(text.empty() || w<42 || h<28)return;
        float width=std::min(w-6,estimate(text)*.8f+10);
        float x=center?(w-width)*.5f:4.f,y=center?std::min(h-16,h*.5f+10):std::min(h-14,4.f+inset);
        if(hint){auto pos=hint->hintOrigin(w,h,width);x=pos.first;y=pos.second;}
        if(bounds)*bounds={x,x+width,y,y+13};
        Canvas canvas(ui,.78f);
        if(hint)panelStyle::draw<mce::Color>(ui,x,y,width,13,panelStyle::distance);
        else canvas.box(x,y,width,13,0x131a1c);
        canvas.flushFill();
        canvas.line(x+5,y+3,width-10,.8f,text,hint?panelStyle::ink:0xeefaf6);
        canvas.flush();
    }
    unsigned lastAccent=0;
    MenuAppearance lastAppearance{};
    struct VillageText {
        village::Info key;
        loc::Lang language;
        device::VillageLines lines;
        std::string caption,job;
        VillageText(village::Info const& value,loc::Lang lang):key(value),language(lang),lines(value){
            if(value.patient()){
                caption=loc::text("净化后",lang);
                job=loc::text(value.job<std::size(village::jobs)?village::jobs[value.job]:"职业未知",lang);
            }
            for(int i=0;i<lines.rows.count;++i){
                lines.words[i]=loc::text(lines.words[i],lang);
                lines.rows.lines[i].text=lines.words[i];
            }
        }
    };
    std::unique_ptr<VillageText> villageText;
    // The bars run before the card is laid out. Publish only the last shell
    // actually painted, including transition, replay and pending chest frames.
    std::array<float,4> lastSurface{};
    std::string pinLabel;
    std::array<float,4> takeSurface(){return std::exchange(lastSurface,{});}
    void surface(Canvas& canvas,Grid const& outer,unsigned accent){
        lastSurface={outer.x,outer.x+outer.w,outer.y,outer.y+outer.h};
        auto k=outer.k;
        if(lastAppearance.surface){
            canvas.box(outer.x,outer.y,outer.w,outer.h,lastAppearance.rim());
            canvas.box(outer.x+k,outer.y+k,outer.w-2*k,outer.h-2*k,0xffffff);
            canvas.box(outer.x+2*k,outer.y+2*k,outer.w-4*k,outer.h-4*k,
                       accent?mix(lastAppearance.paper(),accent,14):lastAppearance.paper());
            canvas.flushFill();return;
        }
        if(canvas.skin.panel(outer)){
            canvas.features|=256;
            if(lastAppearance.edge){
                auto c=lastAppearance.rim();
                canvas.box(outer.x,outer.y,outer.w,k,c);canvas.box(outer.x,outer.y+outer.h-k,outer.w,k,c);
                canvas.box(outer.x,outer.y+k,k,outer.h-2*k,c);canvas.box(outer.x+outer.w-k,outer.y+k,k,outer.h-2*k,c);
                canvas.flushFill();
            }
            // Multiplying a grey texture by white alone can never lighten it.
            // Restore light coats on the inside, leaving the bevel and cells intact.
            unsigned light=std::min({accent>>16,(accent>>8)&255,accent&255});
            if(light>182 && outer.w>6*k && outer.h>6*k){
                float alpha=(light-182)*(.56f/73.f)*canvas.opacity;
                canvas.ui.fillRectangle({outer.x+3*k,outer.x+outer.w-3*k,outer.y+3*k,outer.y+outer.h-3*k},
                                        mce::Color(accent),alpha);
                canvas.hasFill=true;canvas.flushFill();
            }
            return;
        }
        canvas.box(outer.x,outer.y,outer.w,outer.h,lastAppearance.rim());
        canvas.box(outer.x+k,outer.y+k,outer.w-2*k,outer.h-2*k,0x545454);
        canvas.box(outer.x+k,outer.y+k,outer.w-4*k,outer.h-4*k,0xffffff);
        canvas.box(outer.x+3*k,outer.y+3*k,outer.w-6*k,outer.h-6*k,accent?mix(0xc6c6c6,accent,32):0xc6c6c6);
        canvas.flushFill();
    }
    // Scope the Bedrock clip to the inner panel only. The original UI state
    // must be back in place before we draw a tooltip or the free pointer.
    struct RevealClip {
        MinecraftUIRenderContext* active=nullptr;
        RevealClip(MinecraftUIRenderContext& ui,Card const* card){
            if(!card || !card->revealing())return;
            auto const& b=card->shell();
            float pad=3*b.k;
            active=&ui;
            ui.saveCurrentClippingRectangle();
            ui.setClippingRectangle({b.x+pad,b.x+b.w-pad,b.y+pad,b.y+b.h-pad});
        }
        void finish(){
            if(active){active->restoreSavedClippingRectangle();active=nullptr;}
        }
        ~RevealClip(){finish();}
    };
    // Keep a single immutable block sample during a short interruption.
    // Nothing in it participates in picking, network reads or pinning.
    struct Hold {
        ChestHandoff transfer;
        std::shared_ptr<Preview const> sample;
        Card card;
        float opacity=1.f;
        std::string type;
        // Only the pair handoff can bridge different chest inventories.
        // The generic animation must not replay an unrelated device's items
        // during the first response for a chest.
        bool canReplayAt(Target hit,std::string_view key)const{
            return sample && (hit==sample->target || sample->mate==hit ||
                (key!="chest" && key!="trapped_chest" && key!="copper_chest"));
        }
        bool covers(Preview const* incoming,bool statusOnly,bool inventory)const{
            if(!sample)return false;
            if(!incoming)return true;
            // A full empty inventory contains real zero-count slots and must
            // replace the previous one immediately. Only a slotless client
            // readout can be provisional (e.g. a crafter's redstone state).
            return inventory && statusOnly && incoming->slots.empty()
                && !incoming->info && !incoming->resident && !incoming->pendingLoot;
        }
        void remember(Preview const& p,std::shared_ptr<Preview const> const& source,std::string_view id){
            transfer={};
            if(source.get()==&p)sample=source;
            else if(!sample || *sample!=p)sample=std::make_shared<Preview const>(p);
            if(type!=id)type=id;
        }
    } hold;
    // A verified pair has 54 slots. Do not borrow the previous box's name,
    // contents, fill level, tooltip or hit target while the request is in flight.
    void pendingChest(MinecraftUIRenderContext& ui,Card const& card,bool indicator){
        Canvas canvas(ui,hold.opacity);
        canvas.skin.theme(adaptive?&pack.choose(false):nullptr,lastAccent,0);
        auto const& shell=card.shell();
        surface(canvas,shell,lastAccent);
        RevealClip clip(ui,&card);
        if(!card.mode && card.wellCount==54){
            auto body=card.content.body();
            // Unconfirmed contents must not look like an empty inventory.
            // Keep the same bounds and average well colour, with one quiet
            // recessed surface instead of painting 54 empty interactive wells.
            float k=body.k,w=std::min(162*k,body.w-8*k),h=body.h-8*k;
            if(w>2*k && h>2*k){
                float x=body.x+(body.w-w)*.5f,y=body.y+4*k;
                canvas.inset(x,y,w,h,k,0x909090);
                // Subtle horizontal guides stay on the real row boundaries.
                for(int row=1;row<6 && (row*18+1)*k<h;++row)
                    canvas.box(x+k,y+(row*18-1)*k,w-2*k,k,0x9b9b9b);
            }
        }
        float k=shell.k,cx=shell.x+shell.w*.5f,cy=shell.y+(shell.head?shell.head:shell.h)*.5f;
        if(shell.head){
            // Match the normal heading's baseline without copying a custom name or icon.
            static constexpr loc::Phrase pendingTitle{"","大箱子","Large Chest","ラージチェスト","큰 상자","Rương lớn"};
            static constexpr loc::Phrase waiting{"","大箱子 · 等待同步","Large Chest · Syncing","ラージチェスト · 同期中","큰 상자 · 동기화 중","Rương lớn · Đang đồng bộ"};
            canvas.flushFill();
            canvas.line(shell.x+22*k,cy-4.5f*k,shell.w-44*k,k,std::string((indicator?waiting:pendingTitle).get(language)),0x3f3f3f);
            canvas.flush();
            cx=shell.x+shell.w-11*k;
        }
        if(indicator)for(int i=-1;i<=1;++i)canvas.box(cx+(4*i-1)*k,cy-k,2*k,2*k,0x595959);
        canvas.flushFill();
    }
    void suspend(){
        demand.slot=DetailRead::outer;
        forgetTip();
    }
    void resetPack() {priorTitle=Icon{};headingType.clear();pack=PackStyle{};underId.clear();underName.clear();foundation=Icon{};}
    void setLanguage(loc::Lang lang){
        if(language!=lang){forgetTip();headingType.clear();capacityReady=false;matchSlot=-1;language=lang;}
    }
    void setAdaptive(bool value){adaptive=value;}
    DetailRead demand{DetailRead::outer};
    void clear() {
        lastSurface={};
        dashboard.clear();
        hold.sample.reset();hold.transfer={};matchSlot=-1;
        demand.slot=DetailRead::outer;
        hopperMotion={};cureMotion={};villageText.reset();if(priorTitle.item)priorTitle=Icon{};
        if(!underId.empty()){underId.clear();underName.clear();foundation=Icon{};}
        if(bottle.src.count){bottle=Icon{};potionTitle.clear();}
        iconSource.reset();
        forgetTip();
        if (!heading.empty()) { heading.clear();headingType.clear();titleIcon=Icon{}; }
        while(used) icons[--used]=Icon{};
    }
    unsigned inventory(MinecraftUIRenderContext& ui,Slot const& slot,Level& level,float sw,float sh,Pointer cursor) {
        if(!slot.count || sw<32 || sh<32) return 0;
        if(slot.id.ends_with("shulker_box"))readStyle(ui.mClient);
        Canvas canvas(ui,1.f);
        drawTip(canvas,slot,nullptr,level,sw,sh,cursor,nullptr,true);
        return canvas.features;
    }
    unsigned draw(MinecraftUIRenderContext& ui,Preview const& p,Layout const& l,float sw,float sh,
                  Grid const& g,std::optional<Pointer> cursor,Level& level,Block const* block,Actor const* actor,bool standalone,std::shared_ptr<Preview const> const* stable=nullptr,Block const* below=nullptr,std::optional<BlockInfo> age={},bool historical=false,Card const* card=nullptr,Plan const* plan=nullptr,bool pinned=false,bool replay=false,bool refreshing=false) {
        demand.slot=DetailRead::outer;
        setLanguage(l.language);
        bool stateOnly=card && card->standalone;
        bool formatted=card && plan && card->mode;
        auto outer=card?card->frame:g;
        if(card)outer.h-=card->extraHeight;
        if(card && card->core)outer.w-=24*outer.k;
        deepTips=l.tools.on(4);
        // Replay freezes the last sample's clock. Evaluating the same ease at
        // that clock avoids jumping to the end of a bar and back on a ray miss.
        bool smooth=dashboard.target && l.transition && !pinned && !historical;
        bool animate=smooth && !replay;
        if ((!p.info && p.slots.empty() && !stateOnly) || p.slots.size()>maxSlots || sw<32 || sh<32) return 0;
        Canvas canvas(ui,l.opacity);
        lastAppearance=l.appearance;canvas.labelFactor=lastAppearance.fontFactor();
        auto& features=canvas.features;
        auto& skin=canvas.skin;
        float k=g.k;
        int n=int(p.slots.size());
        static constexpr loc::Phrase refreshingLabel{"","上次查看 · 刷新中","Last seen · Refreshing","前回の内容 · 更新中","마지막 확인 · 갱신 중","Lần xem trước · Đang cập nhật"};
        // Some item renderers use a separate render pass. Don't submit a
        // model, or its hover target, until its well fits inside the reveal.
        auto visibleCell=[card](Cell cell){return !card || card->showsCell(cell);};
        bool inView=cursor && (!card || card->visible(*cursor));
        int hovered=inView?(formatted?card->hit(*plan,*cursor):hoverIndex(p,g,*cursor)):-1;
        if(!formatted && hovered>=0 && card && (card->revealing() || card->flow.rows) &&
           !visibleCell(slotCell(g,hovered,p.furnace.has_value())))hovered=-1;
        bool sameSource=l.tools.on(46) && stable && *stable && stable->get()==&p && iconSource.lock()==*stable;
        if(cursor && (!card || (!card->revealing() && !card->flow.rows))){
            auto candidate=followTrail(hovered,*cursor);
            if(candidate>=0 && candidate<n && (candidate==hovered ||
               (described && (sameSource || p.slots[candidate]==*described))))hovered=candidate;
        }
        adaptive=l.adaptiveColors;
        std::string_view id=actor?types::actorDisplayId(*actor):
                            block?std::string_view(block->getTypeName()):std::string_view{};
        unsigned accent=0,dye=0;
        Style const* theme=nullptr;
        if(adaptive){
            auto index=types::index(id,actor!=nullptr,n==54);
            auto key=types::all[index].id;
            int variant=actor && coat(key)?actor->getVariant():-1;
#ifdef LL_PLAT_C
            if(actor && types::base(id)=="sheep"){
                // Only the synced ColorIndex is wool dye. Actor variants
                // identify other traits and must not be treated as dyes.
                auto const& data=actor->mEntityData.get();
                constexpr auto colorId=static_cast<unsigned short>(ActorDataIDs::ColorIndex);
                if(data.hasData(colorId))variant=data.getInt8(colorId);
            }
#endif
            auto automatic=indexedTint(id,index,variant);
            constexpr auto history=types::lookup("last_seen");
            accent=l.previewColor(historical && l.backgrounds[history]?history:index,automatic);
            if(chestStyle(id) || (actor && n==27)){
                readStyle(ui.mClient);
                dye=shulkerColor(id);
                theme=&pack.choose(dye!=0);
            }
        }
        float blend=card?card->change:1.f;
        if(card && card->freshBlock){
            priorAccent=lastAccent;
            priorTitle=Icon{};
            if(g.head>0 && titleIcon.item && block && headingType!=block->getTypeName()){
                priorTitle=std::move(titleIcon);
                titleIcon=Icon{};headingType.clear();
            }
        }
        if(blend>=1.f && priorTitle.item)priorTitle=Icon{};
        if(blend<1.f && priorAccent && accent)
            accent=mix(priorAccent,accent,int(blend*100.f));
        skin.theme(theme,accent,dye);
        lastAccent=accent;
        auto const& shell=card?card->shell():outer;
        surface(canvas,shell,accent);
        RevealClip reveal(ui,card);
        auto body=g.body();
        bool framed=n==1 && !p.pendingLoot && !p.info && !formatted;
        bool animalPanel=p.info && p.info->animal();
        if(p.info){
            float top=outer.y+outer.head+(outer.head?2:4)*k;
            canvas.inset(outer.x+4*k,top,outer.w-8*k,(card && card->villageRows?card->villageTop-4*k:card && card->health?card->healthTop:outer.y+outer.h)-4*k-top,k,accent);
            canvas.flushFill();
        }
        if(card && card->details && !animalPanel){
            float top=card->detailTop-4*k;
            float end=(card->villageRows?card->villageTop-4*k:card->meter || card->health?card->meterTop:outer.y+outer.h)-4*k;
            if(!outer.head && card->standalone)top+=k;
            canvas.inset(outer.x+4*k,top,outer.w-8*k,end-top,k,accent);
            canvas.flushFill();
        }
        if (g.head>0 || (framed && l.showHeader)) {
            if(stateOnly && !p.resident && !actor && !p.machine.icon.empty()){
                headingType.clear();
                if(titleIcon.src.id!=p.machine.icon){
                    if(!p.machine.icon.empty())titleIcon.set(Slot{p.machine.icon,1});
                    else titleIcon=Icon{};
                }
                heading=p.machine.title.empty()?block->buildDescriptionName():p.machine.title;
            }else setHeading(block,actor,!actor && n==54,p.info && p.info->plant());
            std::string title(loc::word(heading,language));
            if(!actor && n && !p.pendingLoot)for(auto const& line:p.extra.lines)
                if(line.id==2 && line.text.starts_with("@name ") && line.text.size()>6){title=line.text.substr(6);break;}
            if(!card && age && age->level && n && l.showProgress)title+="  "+loc::text(ageLabel(*age),language);
            // Keep the header attached to the moving left edge, even when
            // the smaller destination grid is centred in the old width.
            float titleX=(framed || (card && card->whole))?outer.x:shell.x;
            Cell titleCell{titleX+4*k,outer.y+(framed?5:3)*k,16*k};
            if(actor && !titleIcon.item){
                device::paint(device::Mark::Mob,titleCell.x+2*k,titleCell.y+2*k,1.2f*k,[&](auto... a){canvas.box(a...);});
                canvas.flushFill();
            }else if(blend<1.f && priorTitle.item){
                canvas.glyph(priorTitle,titleCell,k,false,1.f-blend);
                if(blend>0.f)canvas.glyph(titleIcon,titleCell,k,false,blend);
            }else canvas.glyph(titleIcon,titleCell,k,false);
            if(historical){
                auto stamp=lastSeenLabel(card?card->historySeconds:-1,language);
                if(card && card->recordingView){
                    static constexpr loc::Phrase recorded{"","录像","Replay","録画","녹화","Bản ghi"};
                    auto clock=recordingClock(card->recordingSeconds);
                    auto sample=std::string(recorded.get(language))+(clock.empty()?"":" "+clock);
                    stamp=card->historySeconds>0?sample+" · "+stamp:sample;
                }
                title=n<=5?stamp:title+" · "+stamp;
            }else if(card && card->syncedInventory && !pinned && !replay && !refreshing){
                constexpr loc::Phrase live{"","实时","Live","現在","실시간","Trực tiếp"};
                title+=" · "+std::string(live.get(language));
            }
            if(pinned){
                constexpr loc::Phrase release{"","解除","Release","解除","해제","Gỡ"};
                title=loc::text("[固定] ",language)+title;
                if(!pinLabel.empty())title+="  ·  "+pinLabel+" "+std::string(release.get(language));
            }
            if(refreshing)title=refreshingLabel.get(language);
            float labelEnd=titleX+outer.w-(framed?25:4)*k;
            std::string heightText;
            float heightWidth=0;
            if(p.info && p.info->columnHeight){
                heightText=heightCaption(p.info->columnHeight,language);
                heightWidth=std::min(64.f,estimate(heightText)+2)*k;
                labelEnd=titleX+outer.w-8*k-heightWidth-5*k;
            }
            float titleWidth=std::max(1.f,estimate(title));
            float size=canvas.fitLabel(k,std::max(k,labelEnd-titleX-23*k),titleWidth);
            auto align=ui::TextAlignment::Left;
            TextMeasureData style{size,0.f,false,false,true,align};
            CaretMeasureData caret{-1,false};
            float y=outer.y+(framed?13:11)*k-4.5f*size;
            ui.drawDebugText({titleX+22*k,labelEnd,y,y+13*size},std::string(title),
                             mce::Color(theme?theme->title:0x3f3f3fu),canvas.reveal,align,style,caret);
            canvas.hasText=true;
            if(!heightText.empty())
                canvas.line(labelEnd+5*k,outer.y+6.5f*k,heightWidth,k,heightText,0x25443b,true);
            canvas.flush();
            if (titleIcon.item) features|=64;
        }
        if (p.pendingLoot) {
            iconSource.reset();
            forgetTip();
            while(used) icons[--used]=Icon{};
            canvas.box(g.x+4*k,body.y+4*k,g.w-8*k,body.h-8*k,0x575757);
            canvas.flushFill();
            auto waiting=loc::text("战利品未生成",language);
            canvas.text(waiting,{g.x,g.x+g.w,body.y+8*k,body.y+body.h},ui::TextAlignment::Center,
                        std::min(k,g.w/std::max(1.f,estimate(waiting))));
            canvas.flush();
            return features;
        }
        bool onBottle=false;
        if(card && card->flow.folding())canvas.folding(*card);
        if(stateOnly) {
            forgetTip();
        } else if(formatted){
            if(!plan->used)canvas.line(g.x+7*k,g.y+g.head+8*k,g.w-14*k,k,loc::text("空",language),0x45494e);
            for(int j=0;j<plan->used;++j){
                auto cell=card->entry(j);
                if(card->mode==2)canvas.box(cell.x,cell.y,119*k,17*k,hovered==plan->index[j]?0xe6ecd9u:(j%2?0xbababa:0xb2b2b2));
                else canvas.well(cell,k,hovered==plan->index[j]);
            }
        } else if(p.info) {
            auto s=*p.info;
            auto caption=animalPanel?std::string{}:infoName(s);
            if(!g.head && s.columnHeight)
                canvas.line(g.x+8*k,g.y+30*k,g.w-16*k,k,heightCaption(s.columnHeight,language),0x25443b,true);
            if(s.note()) {
                caption="下方方块未同步";
                if(below) {
                    auto const& id=below->getTypeName();
                    if(underId!=id || underName.empty() || underData!=unsigned(below->getData())) {
                        underData=unsigned(below->getData());
                        foundation.fromBlock(*below);
                        underId=id;
                        underName=id=="minecraft:air" || id=="air"?"空气":below->buildDescriptionName();
                        if(underName.empty())underName=id.substr(id.find(':')+1);
                    }
                    caption=underName;
                }
            }
            if(s.potion()) {
                Slot item{std::string(bottleId(s)),1,int16_t(s.b)};
                if(item!=bottle.src) {
                    bottle.set(item);
                    potionTitle=bottle.item?bottle.item->getHoverName():std::string{};
                }
                if(!potionTitle.empty())caption=potionTitle;
                auto cell=bottleCell(g);
                onBottle=inView && visibleCell(cell) && cell.contains(*cursor);
                if(onBottle) canvas.box(cell.x,cell.y,cell.size,cell.size,0xeeeeee);
            }
            if(s.beacon()) {
                if(n && skin.slots(g,1,false))features|=32;
                else if(n) canvas.well(slotCell(g,0,false),k,hovered==0);
                if(hovered==0) {
                    auto c=slotCell(g,0,false);
                    canvas.box(c.x+k,c.y+k,16*k,16*k,0xd7d7d7);
                }
                canvas.flushFill();
                drawBeaconIcons(g,s,skin);
            }
            if(!animalPanel)drawInfo(g,s,caption,[&](auto... a){canvas.box(a...);},
                [&](float x,float y,float width,float height,std::string const& line,unsigned color) {
                    auto align=ui::TextAlignment::Left;
                    bool nativeName=(s.note() && !underName.empty() && line==underName) ||
                                    (s.potion() && !potionTitle.empty() && line==potionTitle);
                    auto translated=nativeName?std::string(loc::word(line,language)):loc::text(line,language);
                    float size=std::min(height/9.f,canvas.fitLabel(k,width,estimate(translated)));
                    TextMeasureData style{size,0.f,false,false,true,align};
                    CaretMeasureData caret{-1,false};
                    float top=y+(height-9*size)*.5f;
                    ui.drawDebugText({x,x+width,top,top+12*size},std::move(translated),mce::Color(color),canvas.reveal,align,style,caret);
                    canvas.hasText=true;
                },dashboard.plant.step(s.level,dashboard.now,smooth && l.tools.on(38)),l.tools.on(30) && extra::harvest(s));
            if(s.note() && (!below || !foundation.item))supportFallback(g,below?std::string_view(underId):std::string_view{},[&](auto... a){canvas.box(a...);});
            canvas.flushFill();
            if(s.note() && below && foundation.item && visibleCell(supportCell(g)))canvas.glyph(foundation,supportCell(g),k);
            if(s.potion() && bottle.item && visibleCell(bottleCell(g)))canvas.glyph(bottle,bottleCell(g),k*.88f);
            canvas.flush();
        } else if (p.furnace) {
            if (skin.slots(g,3,true)) {
                features|=32;
                if (hovered>=0) {
                    auto c=slotCell(g,hovered,true);
                    canvas.box(c.x+k,c.y+k,c.size-2*k,c.size-2*k,0xd7d7d7);
                }
            } else for(int i=0;i<3;++i) canvas.well(slotCell(g,i,true),k,i==hovered);
            canvas.flushFill();
            if (skin.gauges(g,*p.furnace)) features|=128;
            else drawGauges(g,*p.furnace,[&](auto... args){canvas.box(args...);});
        } else {
            if(card && card->flow.rows)canvas.unfolding(body,card->flow);
            else if(n==3 || g.saddleChest) {
                if(skin.slots(g,n,false)) features|=32;
                else for(int i=0;i<n;++i) canvas.well(slotCell(g,i,false),k,hovered==i);
            }
            else if(!framed) canvas.grid(body,n>=27);
            else if(skin.slots(g,1,false)) features|=32;
            else canvas.well(slotCell(g,0,false),k,hovered==0);
            if (hovered>=0) {
                auto cell=slotCell(g,hovered,false);
                canvas.box(cell.x+k,cell.y+k,16*k,16*k,0xd7d7d7);
            }
        }
        canvas.flushFill();
        while(used>p.slots.size()) icons[--used]=Icon{};
        used=p.slots.size();
        // Snapshots from publish() are immutable. Avoid comparing all nested
        // items per frame until the snapshot identity actually changes.
        if(!sameSource){
            occupiedMask=0;
            capacityReady=false;matchSlot=-1;
            for(int i=0;i<n;++i){
                icons[i].set(p.slots[i],l.tools.on(46));
                if(p.slots[i].count)occupiedMask|=uint64_t{1}<<i;
            }
            if(stable && stable->get()==&p)iconSource=*stable;
            else iconSource.reset();
        }
        if(!replay)dashboard.collect(p,sameSource);
        auto cellMark=[&](int i,Cell cell){
            if(!visibleCell(cell))return;
            if(animate && l.tools.on(39) && ((dashboard.changes>>i)&1)){
                auto& d=dashboard.slots[i];auto ms=extra::millis(dashboard.now,d.changed);
                if(ms<370){
                    auto alpha=canvas.opacity;canvas.opacity*=.68f*(1-ms/370.f);
                    canvas.box(cell.x+k,cell.y+k,16*k,16*k,d.diff>=0?0x94f784:0xf58b74);canvas.opacity=alpha;
                }
            }
        };
        if(dashboard.changes){
            if(formatted){for(int j=0;j<plan->used;++j)cellMark(plan->index[j],card->entry(j));}
            else for(auto bits=dashboard.changes;bits;bits&=bits-1){
                int i=std::countr_zero(bits);if(i<n)cellMark(i,slotCell(g,i,p.furnace.has_value()));
            }
            canvas.flushFill();
        }
        // Keep the original order. Collect totals once per hovered slot and
        // immutable sample; never inspect nested contents for this feature.
        bool compare=l.highlightMatches && card && plan && plan->storage && card->mode!=2 && hovered>=0 &&
                     hovered<n && p.slots[hovered].count && !card->revealing();
        if(compare && matchSlot!=hovered){
            matchSlot=hovered;
            auto const& icon=icons[hovered];
            matchesInView=icon.item && icon.item->getMaxStackSize()>1?
                StackMatches::find(p,hovered):StackMatches{};
            if(matchesInView.mask)matchLabel=loc::text("合计 ",language)+std::to_string(matchesInView.count);
        }
        bool matching=compare && matchesInView.mask;
        if(matching){
            auto highlight=[&](Cell c){canvas.box(c.x+k,c.y+k,16*k,16*k,0xf5d98b);};
            auto mask=matchesInView.mask&~(uint64_t{1}<<hovered);
            if(formatted){
                for(int j=0;j<plan->used;++j)
                    if(mask&(uint64_t{1}<<plan->index[j]))highlight(card->entry(j));
            }else for(;mask;mask&=mask-1)
                highlight(slotCell(g,std::countr_zero(mask),false));
            canvas.flushFill();
        }
        auto storageBadge=[&](int i,Cell cell){
            int used=boxBadge(p.slots[i]);
            if(used<0 || !l.capacity)return;
            canvas.box(cell.x,cell.y,10*k,6*k,0x232b37);
            canvas.flushFill();
            canvas.line(cell.x+k,cell.y+.45f*k,8*k,.58f*k,std::to_string(used),used==27?0xff9686:used>=21?0xffdb83:0x9bffab,true);
        };
        if(formatted){
            for(int j=0;j<plan->used;++j){
                auto& icon=icons[plan->index[j]];
                auto cell=card->entry(j);
                if(!visibleCell(cell))continue;
                canvas.glyph(icon,cell,k,card->mode!=2);
                storageBadge(plan->index[j],cell);
                if(card->mode==2){
                    static constexpr unsigned colors[]{0xae76cd,0x4e89d5,0x53a958,0xe24a3a,0xbf8833,0x64757d};
                    canvas.box(cell.x-k,cell.y,1.5f*k,15*k,colors[itemFamily(p.slots[plan->index[j]].id)]);
                    canvas.flushFill();
                }
                if(card->mode==2){
                    canvas.line(cell.x+20*k,cell.y+4*k,66*k,k,icon.name());
                    canvas.line(cell.x+87*k,cell.y+4*k,30*k,k,"×"+std::to_string(plan->counts[j]),0x244633,true);
                }
            }
        }else{
          // The background already covers empty slots. Keep disabled crafter
          // overlays even on empty cells, and visit the rest in slot order.
          static_assert(maxSlots<64);
          uint64_t disabled=l.machineDetails?p.machine.disabled&((uint64_t{1}<<n)-1):0;
          for(auto bits=occupiedMask|disabled;bits;bits&=bits-1){
            int i=std::countr_zero(bits);
            auto cell=slotCell(g,i,p.furnace.has_value());
            if(!visibleCell(cell))continue;
            if((disabled>>i)&1){
                canvas.box(cell.x+k,cell.y+k,16*k,16*k,0x4b4846);
                for(int j=4;j<14;++j)canvas.box(cell.x+j*k,cell.y+(17-j)*k,2*k,k,0xd5a39c);
                canvas.flushFill();
            }
            auto& d=dashboard.slots[i];
            bool tween=animate && l.tools.on(37) && ((dashboard.changes>>i)&1) && extra::millis(dashboard.now,d.changed)<145;
            canvas.glyph(icons[i],cell,k,!tween);
            storageBadge(i,cell);
            if(tween){
                auto v=int(std::lround(d.shown.get(dashboard.now)));
                if(v>1)canvas.text(std::to_string(v),{cell.x,cell.x+17*k,cell.y+9*k,cell.y+19*k},ui::TextAlignment::Right,k*.87f);
            }
          }
        }
        if(l.tools.on(2) && !replay && !pinned && !historical && dashboard.changes){
            auto badge=[&](int i,Cell cell){
                auto& d=dashboard.slots[i];
                if(!d.diff || !visibleCell(cell) || !((dashboard.changes>>i)&1))return;
                auto fade=canvas.reveal;
                if(animate)canvas.reveal*=std::clamp((850-extra::millis(dashboard.now,d.changed))/350.f,0.f,1.f);
                std::string s=(d.diff>0?"+":"")+std::to_string(d.diff);
                canvas.line(cell.x+k,cell.y+1.5f*k,16*k,.68f*k,s,0x142125);
                canvas.line(cell.x+.6f*k,cell.y+k,16*k,.68f*k,s,d.diff<0?0xffac9b:0xacf999);
                canvas.reveal=fade;
            };
            if(formatted){for(int j=0;j<plan->used;++j)badge(plan->index[j],card->entry(j));}
            else for(auto bits=dashboard.changes;bits;bits&=bits-1){
                int i=std::countr_zero(bits);if(i<n)badge(i,slotCell(g,i,p.furnace.has_value()));
            }
        }
        auto meter=p.machine.readout.kind;
        bool observe=card && card->details && (meter==Meter::Transfer || meter==Meter::Cart) && !historical && !pinned;
        if(!observe && hopperMotion.previous>=0)hopperMotion={};
        if(card && card->details && !card->animalAge && p.machine.readout.kind!=Meter::Breed){
            auto flow=observe?(replay?hopperMotion.flow:hopperMotion.sample(p,Clock::now(),false,l.tools.on(10))):device::Flow::Unknown;
            auto lines=device::rows(p.machine,flow,l.tools.on(18));
            std::string tweenSignal;
            if(smooth && l.tools.on(37) && (meter==Meter::Rail || meter==Meter::Dust)){
                int index=meter==Meter::Rail?1:0;
                int v=p.machine.readout.values[index?2:0];
                int shown=int(std::round(dashboard.deviceSignal.step(float(v),dashboard.now,v>=0)));
                if(v>=0 && shown!=v && index<lines.count){
                    tweenSignal="信号 "+std::to_string(shown)+"/15";
                    lines.lines[index].text=tweenSignal;
                }
            }
            auto const& rate=hopperMotion.rate.label(language);
            int row=0;
            device::draw(lines,outer.x,card->detailTop,outer.w,k,
                [&](auto... a){canvas.box(a...);},
                [&](float x,float y,float w,float scale,std::string_view line,unsigned ink){
                    auto text=loc::text(line,language);
                    if(++row==lines.count && l.tools.on(10) && !rate.empty()){
                        auto room=w-3*scale;
                        auto leftWidth=estimate(text);
                        auto share=room*leftWidth/(leftWidth+estimate(rate));
                        canvas.line(x,y,share,scale,text,ink);
                        canvas.line(x+share+3*scale,y,room-share,scale,rate,0x154c40u,true);
                    }else canvas.line(x,y,w,scale,text,ink);
                });
        }else if(l.showProgress && (animalPanel || (card && card->animalAge))){
            auto stage=animalPanel?*p.info:*card->animalAge;
            auto status=livestock::status(stage,p.machine,actor?std::string_view(actor->getTypeName()):std::string_view{},
                                         dashboard.same(p)?dashboard.actorState:std::nullopt);
            float x=outer.x+8*k,y=animalPanel?outer.y+outer.head+7*k:card->detailTop;
            auto fill=[&](auto... a){canvas.box(a...);};
            using Stage=livestock::Stage;
            unsigned color=0x21313b;
            switch(status.stage){
            case Stage::Ready:
                drawReady(skin,fill,x,y,k);color=0x173c25;break;
            case Stage::Wild:case Stage::Blocked:
                device::paint(device::Mark::Lock,x,y,k,fill);color=0x663321;break;
            case Stage::Young:
                canvas.stageMark(x+k,y,k,false,stage.a!=0);color=stage.a?0x713717:0x193f4d;break;
            case Stage::Observed:
                device::paint(device::Mark::Mob,x,y,k,fill);break;
            case Stage::Busy: case Stage::Waiting:
                device::paint(device::Mark::Clock,x,y,k,fill);break;
            }
            canvas.flushFill();
            canvas.line(outer.x+22*k,y,outer.w-30*k,k,loc::text(status.text,language),color);
        }
        if(cureMotion.present && (!p.resident || !p.resident->patient()))cureMotion={};
        if(card && card->villageRows && p.resident){
            auto top=card->villageTop;
            canvas.inset(outer.x+4*k,top-4*k,outer.w-8*k,card->meterTop-top,k,accent);
            auto const& resident=card->tracking?*card->tracking:*p.resident;
            if(!villageText || villageText->key!=resident || villageText->language!=language)
                villageText=std::make_unique<VillageText>(resident,language);
            int lineIndex=0;
            if(resident.patient()){
                auto phase=cureMotion.sample(p.target,resident.state,Clock::now(),l.transition,pinned || historical,resident.seconds);
                device::drawCure(villageText->lines,resident.state,outer.x,top,outer.w,k,phase,
                    villageText->caption,villageText->job,[&](auto... a){canvas.box(a...);},
                    [&](float x,float y,float width,float scale,std::string const& line,unsigned color){
                        canvas.line(x,y,width,scale,line,color);
                    });
            }else device::draw(villageText->lines.rows,outer.x,top,outer.w,k,
                [&](auto... a){canvas.box(a...);},
                [&](float x,float y,float width,float scale,std::string_view line,unsigned color){
                    canvas.line(x,y,width,scale,villageText->lines.words[lineIndex++],color);
                });
            auto fraction=device::changeProgress(resident,cureMotion.initialSeconds);
            if(!fraction || dashboard.conversionState!=resident.state)dashboard.conversion={};
            dashboard.conversionState=resident.state;
            if(fraction){
                auto ratio=dashboard.conversion.step(*fraction,dashboard.now,animate && l.tools.on(38));
                device::changeTrack(resident.state,outer.x+8*k,card->meterTop-13*k,outer.w-16*k,k,ratio,
                    [&](auto... a){canvas.box(a...);});
            }
            canvas.flushFill();
        }
        if(card && card->health){
            auto hp=*card->health;
            if(hp!=lastHealth){
                healthText=std::to_string(hp.current)+" / "+std::to_string(hp.maximum);
                lastHealth=hp;
            }
            float x=outer.x+7*k,y=card->healthTop+2*k;
            float labelWidth=std::min(outer.w*.46f,(loc::width(healthText)*.88f+1)*k);
            float barWidth=outer.w-30*k-labelWidth;
            drawReady(skin,[&](auto... a){canvas.box(a...);},x,y,k);
            x+=13*k;
            canvas.inset(x,y+k,barWidth,8*k,k,0);
            canvas.box(x+k,y+2*k,barWidth-2*k,6*k,0x4a383e);
            float life=(barWidth-2*k)*dashboard.life.step(hp.fraction(),dashboard.now,animate && l.tools.on(38));
            if(life>0){
                canvas.box(x+k,y+2*k,life,6*k,0xbe2835);
                canvas.box(x+k,y+2*k,life,2*k,0xff7161);
            }
            canvas.flushFill();
            canvas.line(outer.x+outer.w-7*k-labelWidth,y,labelWidth,.88f*k,healthText,0x44212b,true);
        }
        if(plan && card && card->meter){
            auto at=card->meterTop;
            float x=outer.x+6*k,width=outer.w-12*k;
            if(!capacityReady || capacitySignal!=plan->signal){
                capacity=fullness(p,*plan,[&](int i){return icons[i].item?int(icons[i].item->getMaxStackSize()):0;});
                capacityText=loc::text(std::to_string(plan->occupied)+"/"+std::to_string(plan->size)+" 格",language);
                auto right=capacity.output>=0?"比较器 "+std::to_string(capacity.output):"空位 "+std::to_string(plan->size-plan->occupied);
                signalText=loc::text(right,language);
                capacitySignal=plan->signal;
                capacityReady=true;
            }
            auto right=signalText;
            int spare=-1;
            if(l.tools.on(3) && hovered>=0 && hovered<n && icons[hovered].item){
                auto maxPerSlot=p.slots[hovered].maxStack;
                spare=extra::room(p,hovered,maxPerSlot?int(maxPerSlot):int(icons[hovered].item->getMaxStackSize()));
                if(spare>=0)right=loc::text("还可放",language)+" "+std::to_string(spare);
            }
            float signal=refreshing?float(capacity.output):dashboard.power.step(float(capacity.output),dashboard.now,smooth && l.tools.on(37));
            if(spare<0 && capacity.output>=0 && int(std::round(signal))!=capacity.output)
                right=loc::text("比较器 "+std::to_string(int(std::round(signal))),language);
            bool alarm=l.tools.on(7) && capacity.ratio+1.e-6f>=std::clamp(l.tools.fullPercent,50,100)/100.f;
            if(alarm && spare<0)right=loc::text(capacity.ratio>=.99999f?"已装满":"即将装满",language)+" · "+right;
            if(matching && width>=146*k){
                canvas.line(x,at,width*.3f,k*.85f,capacityText);
                canvas.line(x+width*.33f,at,width*.34f,k*.85f,matchLabel,0x523812);
                canvas.line(x+width*.7f,at,width*.3f,k*.85f,right,alarm?0x8a241f:0x4a2827,true);
            }else{
                canvas.line(x,at,width*.5f,k*.85f,matching?matchLabel:capacityText,matching?0x523812:0x252730);
                canvas.line(x+width*.5f,at,width*.5f,k*.85f,right,alarm?0x8a241f:0x4a2827,true);
            }
            canvas.inset(x,at+9*k,width,5*k,k,0);
            canvas.box(x+k,at+10*k,width-2*k,3*k,0x4a4846);
            auto fraction=refreshing?capacity.ratio:dashboard.fill.step(capacity.ratio,dashboard.now,smooth && l.tools.on(38));
            canvas.box(x+k,at+10*k,(width-2*k)*fraction,3*k,alarm?0xde5740:capacity.color());
        }
        if(matching && !card->meter){
            // A total without the capacity bar must not add empty space to every preview.
            float width=std::min(sw-4*k,(estimate(matchLabel)*.86f+10)*k);
            float left=std::clamp(shell.x,2*k,std::max(2*k,sw-width-2*k));
            float top=shell.y>=15*k?shell.y-14*k:std::min(sh-14*k,shell.y+shell.h+k);
            canvas.box(left,top,width,13*k,0x232b37);canvas.flushFill();
            canvas.line(left+5*k,top+2*k,width-10*k,.86f*k,matchLabel,0xffdf9b);
        }
        if(!refreshing && card && card->extraHeight>0)dashboard.footer(canvas,outer,card->extraHeight,k,hopperMotion.rate,
            dashboard.production.visible() && !dashboard.production.eject && n?
                fullness(p,Plan{.size=n},[&](int i){return icons[i].item?int(icons[i].item->getMaxStackSize()):0;}).ratio:-1);
        canvas.flushFill();
        canvas.flush();
        reveal.finish();
        if(refreshing && !g.head){
            auto label=std::string(refreshingLabel.get(language));
            float width=std::min(sw-4*k,std::max(62.f,estimate(label)*.9f+8.f)*k);
            float x=std::max(2*k,shell.x+shell.w-width);
            float y=shell.y>=15*k?shell.y-14*k:std::min(sh-14*k,shell.y+shell.h+k);
            canvas.box(x,y,width,13*k,0x23333d);canvas.flushFill();
            canvas.line(x+3*k,y+2*k,width-6*k,.9f*k,label,0xffdf9b);canvas.flush();
        }
        if(!onBottle && hovered>=0 && hovered<n && nestedLimit(p.slots[hovered].id))
            demand.slot=hovered;
        if (onBottle)drawTip(canvas,bottle.src,bottle.item.get(),level,sw,sh,*cursor,&shell,standalone);
        else if (hovered<0 || hovered>=n || !p.slots[hovered].count || p.slots[hovered].deferred) forgetTip();
        else {
            auto& icon=icons[hovered];
            drawTip(canvas,icon.src,icon.item.get(),level,sw,sh,*cursor,&shell,standalone,hovered,0,sameSource);
        }
        if (cursor) {
            float c=std::clamp(k,.74f,1.15f),x=cursor->x,y=cursor->y;
            if(p.info && p.info->beacon())c=beaconCursorScale(k);
            for (int i=0;i<9;++i) {
                canvas.box(x,y+i*c,(i+1)*c,c,0x17151c);
                if (i>1 && i<8) canvas.box(x+c,y+i*c,(i-1)*c,c,0xffffff);
            }
            for (int i=0;i<4;++i) {
                canvas.box(x+(3+i/2)*c,y+(8+i)*c,3*c,c,0x17151c);
                canvas.box(x+(4+i/2)*c,y+(8+i)*c,c,c,0xffffff);
            }
        }
        return features;
    }
};
} // namespace peek

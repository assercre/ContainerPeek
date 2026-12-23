#pragma once
#include "Panel.h"
#include "ItemDisplay.h"
#include "Vanilla.h"
#include <mc/locale/I18n.h>
#include <mc/world/level/block/Block.h>
#include <mc/client/gui/FontHandle.h>

namespace peek {
class Hud {
    struct Icon {
        Slot src;
        std::unique_ptr<ItemStack> item;
        std::string label;
        void set(Slot const& s) {
            if (src==s) return;
            item.reset();
            src=s;
            label=s.count>1 ? std::to_string(s.count) : "";
            if (!s.count || s.id=="containerpeek:unknown") return;
            auto copy=std::make_unique<ItemStack>(ItemStack::EMPTY_ITEM());
            copy->reinit(std::string_view(s.id),s.count,std::max(0,int(s.aux)));
            if (copy->isNull()) return;
            restoreDisplay(*copy,s);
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
    Icon titleIcon;
    std::string heading;
    bool isDouble=false;
    std::string entityLabel;
    void setHeading(Block const* block,Actor const* actor,bool large) {
        auto id=containerItemId(actor?actor->getTypeName():block->getTypeName());
        std::string actorLabel;
        if(actor) {
            if(id=="minecraft:armor_stand") actorLabel="盔甲架";
            else if(id=="minecraft:chest_minecart") actorLabel="运输矿车";
            else if(id=="minecraft:hopper_minecart") actorLabel="漏斗矿车";
            else if(id.ends_with("chest_boat") || id.ends_with("chest_raft")) {
                id="minecraft:oak_chest_boat"; actorLabel="运输船";
            } else {
                auto& i=getI18n();
                auto key="entity."+id.substr(id.find(':')+1)+".name";
                actorLabel=i.get(key,i.getCurrentLanguage());
                if(actorLabel.empty() || actorLabel==key) actorLabel="实体物品";
                id="minecraft:chest";
            }
        }
        if (titleIcon.src.id==id && isDouble==large && actorLabel==entityLabel) return;
        entityLabel=actorLabel;
        isDouble=large;
        titleIcon.set(Slot{id,1});
        heading=actor?actorLabel:titleIcon.item?titleIcon.item->getHoverName():block->buildDescriptionName();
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
    size_t used=0;
    void forgetTip() {
        if (!described) return;
        if (!described->contents.empty()) for(auto& cell:inside) cell=Icon{};
        described.reset();
        tip={};
    }
    static float estimate(std::string_view line) {
        float units=0;
        for(size_t i=0;i<line.size();) {
            auto c=static_cast<unsigned char>(line[i]);
            if (c==0xc2 && i+2<line.size() && (unsigned char)line[i+1]==0xa7) { i+=3; continue; }
            if (c<128) {units+=c==' '?4.f:6.5f;++i;}
            else {units+=10.f;i+=c<224?2:(c<240?3:4);}
        }
        return units;
    }
    struct Canvas {
        MinecraftUIRenderContext& ui;
        float opacity;
        Vanilla skin;
        unsigned features=0;
        bool hasFill=false;
        Canvas(MinecraftUIRenderContext& context,float alpha):ui(context),opacity(alpha),skin(ui,opacity){}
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
        void well(Cell a,float scale,bool selected) {
            box(a.x,a.y,a.size,a.size,0x373737);
            box(a.x+scale,a.y+scale,a.size-scale,a.size-scale,0xf5f5f5);
            box(a.x+scale,a.y+scale,a.size-2*scale,a.size-2*scale,selected?0xd7d7d7:0x8b8b8b);
        }
        void grid(Grid const& r) {
            if (skin.slots(r,r.columns*r.rows,false)) { features|=32; return; }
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
            ui.drawDebugText(rect,std::move(label),mce::Color(0xffffffu),1.f,align,style,caret);
            hasText=true;
        }
        void flush(){if (hasText) {ui.flushText(0.f,std::nullopt);hasText=false;}}
        std::optional<BaseActorRenderContext> rc;
        void glyph(Icon const& icon,Cell cell,float scale) {
            if (!icon.src.count) return;
            auto x=cell.x+(cell.size-16*scale)*.5f,y=cell.y+(cell.size-16*scale)*.5f;
            if (icon.item) {
                if (!rc) rc.emplace(ui.mScreenContext,ui.mClient,ui.mClient.getMinecraftGame_DEPRECATED());
                rc->mItemRenderer.renderGuiItemNew(*rc,*icon.item,0,x,y,false,1.f,1.f,scale,0);
                if (icon.src.foil) rc->mItemRenderer.renderGuiItemNew(*rc,*icon.item,0,x,y,true,1.f,1.f,scale,0);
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
            if (!icon.label.empty())
                text(icon.label,{x-scale,x+16*scale,y+8*scale,y+18*scale},ui::TextAlignment::Right,scale*.87f);
        }
    };
    void drawTip(Canvas& canvas,Slot const& slot,ItemStack* item,Level& level,float sw,float sh,
                 Pointer cursor,Grid const* panel,bool standalone) {
        if (!described || *described!=slot) {
            forgetTip();
            described=slot;
            tip=describe(item,slot,level,standalone);
            for (auto const& s:slot.contents)
                if(s.index<inside.size()) inside[s.index].set(Slot{s.id,s.count,s.aux,s.foil});
        }
        auto& features=canvas.features;
        features|=1;
        if (tip.lamiumGrid) features|=8;
        bool bundle=isBundle(slot.id);
        bool nested=slot.id.ends_with("shulker_box") || !slot.contents.empty();
        int cells=bundle?0:int(nestedLimit(slot.id));
        for(auto const& it:slot.contents) cells=std::max(cells,int(it.index)+1);
        int cols=bundle?std::min(8,std::max(4,cells)):std::max(1,std::min(cells,9));
        int rows=(cells+cols-1)/cols;
        float width=nested?float(18*cols):32.f;
        for(auto const& row:tip.rows) width=std::max(width,estimate(row)+2);
        width+=10;
        float height=10+11*float(tip.rows.size())+(nested?3.f+18*rows:0.f);
        float q=std::min({panel?std::clamp(panel->k+.09f,.65f,1.1f):1.f,(sw-6)/width,(sh-6)/height});
        float tw=width*q,th=height*q;
        float tx=panel?panel->x+panel->w+5*q:cursor.x+10.f;
        if (tx+tw>sw-2) tx=panel?panel->x-5*q-tw:cursor.x-10.f-tw;
        if (tx<2) tx=cursor.x<sw*.5f?sw-tw-2:2;
        float ty=std::clamp(cursor.y-10*q,2.f,std::max(2.f,sh-th-2));
        canvas.box(tx,ty,tw,th,0x100d15);
        canvas.box(tx+q,ty+q,tw-2*q,th-2*q,0x5e3e82);
        canvas.box(tx+2*q,ty+2*q,tw-4*q,th-4*q,0x201827);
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
            canvas.grid(small);
            for (int i=0;i<cells;++i) canvas.glyph(inside[i],slotCell(small,i,false),q);
        }
        canvas.flush();
    }
public:
    void clear() {
        iconSource.reset();
        forgetTip();
        if (!heading.empty()) { heading.clear(); titleIcon=Icon{}; }
        while(used) icons[--used]=Icon{};
    }
    unsigned inventory(MinecraftUIRenderContext& ui,Slot const& slot,Level& level,float sw,float sh,Pointer cursor) {
        if(!slot.count || sw<32 || sh<32) return 0;
        Canvas canvas(ui,1.f);
        drawTip(canvas,slot,nullptr,level,sw,sh,cursor,nullptr,true);
        return canvas.features;
    }
    unsigned draw(MinecraftUIRenderContext& ui,Preview const& p,Layout const& l,float sw,float sh,
                  Grid const& g,std::optional<Pointer> cursor,Level& level,Block const* block,Actor const* actor,bool standalone,std::shared_ptr<Preview const> const* stable=nullptr) {
        if (p.slots.empty() || p.slots.size()>maxSlots || sw<32 || sh<32) return 0;
        Canvas canvas(ui,l.opacity);
        auto& features=canvas.features;
        auto& skin=canvas.skin;
        float k=g.k;
        int n=int(p.slots.size());
        int hovered=cursor?hoverIndex(p,g,*cursor):-1;
        if (skin.panel(g)) features|=256;
        else {
            canvas.box(g.x,g.y,g.w,g.h,0x141414);
            canvas.box(g.x+k,g.y+k,g.w-2*k,g.h-2*k,0x545454);
            canvas.box(g.x+k,g.y+k,g.w-4*k,g.h-4*k,0xffffff);
            canvas.box(g.x+3*k,g.y+3*k,g.w-6*k,g.h-6*k,0xc6c6c6);
            canvas.flushFill();
        }
        auto body=g.body();
        bool framed=n==1 && !p.pendingLoot;
        if (g.head>0 || (framed && l.showHeader)) {
            setHeading(block,actor,!actor && n==54);
            canvas.glyph(titleIcon,{g.x+4*k,g.y+(framed?5:3)*k,16*k},k);
            float labelEnd=g.x+g.w-(framed?25:4)*k;
            float size=std::min(k,std::max(k,labelEnd-g.x-23*k)/std::max(1.f,estimate(heading)));
            auto align=ui::TextAlignment::Left;
            TextMeasureData style{size,0.f,false,false,true,align};
            CaretMeasureData caret{-1,false};
            float y=g.y+(framed?13:11)*k-4.5f*size;
            ui.drawDebugText({g.x+22*k,labelEnd,y,y+13*size},std::string(heading),
                             mce::Color(0x3f3f3fu),1.f,align,style,caret);
            canvas.hasText=true;
            canvas.flush();
            if (titleIcon.item) features|=64;
        }
        if (p.pendingLoot) {
            iconSource.reset();
            forgetTip();
            while(used) icons[--used]=Icon{};
            canvas.box(g.x+4*k,body.y+4*k,g.w-8*k,body.h-8*k,0x575757);
            canvas.flushFill();
            canvas.text("战利品未生成",{g.x,g.x+g.w,body.y+8*k,body.y+body.h},ui::TextAlignment::Center,k);
            canvas.flush();
            return features;
        }
        if (p.furnace) {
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
            if(n==3) {
                if(skin.slots(g,3,false)) features|=32;
                else for(int i=0;i<3;++i) canvas.well(slotCell(g,i,false),k,hovered==i);
            }
            else if(!framed) canvas.grid(body);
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
        if(!stable || !*stable || iconSource.lock()!=*stable){
            for(int i=0;i<n;++i)icons[i].set(p.slots[i]);
            if(stable)iconSource=*stable;
            else iconSource.reset();
        }
        for (int i=0;i<n;++i) {
            canvas.glyph(icons[i],slotCell(g,i,p.furnace.has_value()),k);
        }
        canvas.flush();
        if (hovered<0 || !p.slots[hovered].count) forgetTip();
        else {
            auto& icon=icons[hovered];
            drawTip(canvas,icon.src,icon.item.get(),level,sw,sh,*cursor,&g,standalone);
        }
        if (cursor) {
            float c=std::clamp(k,.74f,1.15f),x=cursor->x,y=cursor->y;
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

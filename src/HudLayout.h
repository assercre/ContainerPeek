#pragma once
#include "MenuLayout.h"

namespace peek::menu {
// The idle HUD editor has a centered instruction panel. Its title and first
// instruction are distinct from the navigation label on Lamium's main page.
inline std::optional<Rect> editorPanel(std::string_view text,Rect line,float w,float h) {
    if (w<160 || h<100 || line.w<65 || line.h<10 || line.h>17 ||
        std::abs(line.x+line.w*.5f-w*.5f)>3) return {};
    bool hint=text=="点击选择，拖动移动" || text=="點擊選取，拖曳移動" ||
              text=="Click to select, drag to move" || text=="クリックで選択、ドラッグで移動";
    bool title=text=="HUD 布局" || text=="HUD 版面配置" || text=="HUD layout" || text=="HUD レイアウト";
    if (!title && !hint) return {};
    float top=std::round(std::max(0.f,h*.5f-100.f));
    if (std::abs(line.y-top-(hint?17.f:6.f))>3) return {};
    return Rect{line.x,top,line.w,88};
}
inline bool overlaps(Rect a,Rect b) {
    return a.x<b.x+b.w && a.x+a.w>b.x && a.y<b.y+b.h && a.y+a.h>b.y;
}
struct Sample {
    char const* title; int slots; bool oven=false; BlockInfo info{};
    unsigned tint(Layout const& l) const {
        if(!l.adaptiveColors)return 0;
        std::string_view label=title;
        if(label=="荧光展示框")label="荧光物品展示框";
        if(label=="铜箱子")label="铜箱";
        if(label=="化学实验台")label="化学工作台";
        size_t index=types::lookup(label=="驮箱动物"?"donkey":"custom");
        for(size_t i=0;i<types::count;++i)if(types::all[i].label==label){index=i;break;}
        return l.previewColor(index,indexedTint(types::all[index].id,index));
    }
};
struct HudLayout {
    float w=0,h=0;
    Rect instructions{};
    static inline const Sample samples[]={
        {"箱子",27},{"大箱子",54},{"熔炉",3,true},{"錾制书架",6},{"唱片机",1},
        {"收纳袋",8},{"潜影盒",27},{"展示架",3},{"物品展示框",1},{"荧光展示框",1},
        {"漏斗",5},{"发射器",9},{"投掷器",9},{"合成器",9},{"酿造台",5},
        {"高炉",3,true},{"烟熏炉",3,true},{"营火",4},{"灵魂营火",4},{"讲台",1},
        {"饰纹陶罐",1},{"花盆",1},{"信标",1,false,beaconInfo(4,3,10)},{"木桶",27},{"末影箱",27},
        {"陷阱箱",27},{"铜箱子",27},{"运输矿车",27},{"漏斗矿车",5},{"运输船",27},
        {"盔甲架",6},{"驮箱动物",16},{"炼药锅",0,false,{InfoKind::Cauldron,4,uint8_t(Liquid::Potion),14}},{"化学实验台",9},
        {"堆肥桶",0,false,{InfoKind::Compost,5}},{"音符盒",0,false,{InfoKind::Note,6,4}},
        {"鸡",0,false,animalStage(false)},{"运输竹筏",27}
    };
    static constexpr int count=sizeof(samples)/sizeof(Sample);
    int sample=0;
    Sample const& current() const { return samples[sample]; }
    bool cycle(int step) {
        if(moving()) return false;
        sample=(sample+count+step)%count;
        return true;
    }
    bool selected=false;
    enum Grab { None,Move,Resize } grab=None;
    Layout original{};
    Grid startBox{};
    Pointer start{};
    bool changed=false;
    bool dirty=false;
    bool moving() const {return grab!=None;}
    Grid panel(Layout const& l) const {
        if(current().slots==16)return saddleChestPanel(w,h,l);
        return current().info.kind!=InfoKind{} ? infoPanel(current().info,w,h,l) : arrange(current().slots,w,h,l,current().oven);
    }
    struct Parts {Rect box,tag,kind,reset,done,handle,prev,next;};
    Parts parts(Layout const& l) const {
        auto g=panel(l);
        Rect box{g.x,g.y,g.w,g.h};
        // Keep arrows stationary as the selected sample changes size.
        auto anchor=selected?arrange(54,w,h,l):g;
        float tw=std::min(w-4.f,selected?265.f:121.f);
        float x=std::clamp(std::round(anchor.x+(anchor.w-tw)/2),2.f,w-tw-2);
        float y=anchor.y-19;
        if(y<2 || overlaps({x,y,tw,16},instructions)) y=anchor.y+anchor.h+3;
        if(y+16>h-2 || overlaps({x,y,tw,16},instructions)) {
            y=instructions.y+instructions.h+5;
            if(y+16>h-2) y=std::max(2.f,instructions.y-19);
        }
        if(selected && (tw<265 || overlaps({x,y,tw,16},{anchor.x,anchor.y,anchor.w,anchor.h}))) {
            if (anchor.y>20) y=anchor.y-19;
            else if(anchor.y+anchor.h+19<h) y=anchor.y+anchor.h+3;
            else y=2;
        }
        float extra=selected?std::min(165.f,tw-37.f):0.f,tx=x+tw-extra;
        float end=x+tw, nameWidth=std::max(20.f,extra-97);
        return {box,{x,y,tw-extra,16},{tx+16,y,nameWidth,16},{end-65,y,32,16},{end-33,y,33,16},
                {g.x+g.w-9,g.y+g.h-9,10,10},{tx,y,16,16},{end-81,y,16,16}};
    }
    bool bodyHit(Parts const& p,Pointer at) const {
        return p.box.hit(at) && (selected || !instructions.hit(at));
    }
    static float snap(float pos,float length,float extent) {
        for(float mark:{2.f,(extent-length)*.5f,extent-length-2})
            if (std::abs(pos-mark)<3) return mark;
        return pos;
    }
    void place(Layout& l,float x,float y,bool magnetic=false) const {
        auto g=panel(l);
        if (magnetic) { x=snap(x,g.w,w);y=snap(y,g.h,h); }
        x=std::clamp(x,2.f,std::max(2.f,w-2-g.w));
        y=std::clamp(y,2.f,std::max(2.f,h-2-g.h));
        // Store the chosen pivot as a fraction of the display. Double chests,
        // hoppers and ovens can change size without losing the anchor.
        l.x=(x+g.w*l.pivotX)/w; l.y=(y+g.h*l.pivotY)/h;
        l.dx=l.dy=0;
    }
    bool press(Layout& l,Pointer at) {
        auto p=parts(l);
        if(selected) {
            if(p.done.hit(at)) { selected=false;return true; }
            if(p.prev.hit(at)) return cycle(-1);
            if(p.next.hit(at) || p.kind.hit(at)) return cycle(1);
            if(p.reset.hit(at)) {
                bool enabled=l.enabled, header=l.showHeader;
                float opacity=l.opacity;
                l=Layout{}; l.enabled=enabled; l.showHeader=header; l.opacity=opacity;
                dirty=true;return true;
            }
        }
        bool size=selected && p.handle.hit(at);
        if(!size && !p.tag.hit(at) && !bodyHit(p,at)) {selected=false;return false;}
        selected=true;
        original=l; start=at; startBox=panel(l); changed=false;
        grab=size?Resize:Move;
        return true;
    }
    void follow(Layout& l,Pointer p,bool free) {
        if (!moving()) return;
        auto& b=startBox;
        float dx=p.x-start.x,dy=p.y-start.y;
        if (!changed && std::abs(dx)<1.5f && std::abs(dy)<1.5f) return;
        changed=true;
        if(grab==Resize) {
            float scale=b.k*(1+(dx*b.w+dy*b.h)/(b.w*b.w+b.h*b.h));
            l.scale=std::clamp(std::round(100*scale)/100,.35f,1.5f);
            place(l,b.x,b.y);
        } else place(l,b.x+dx,b.y+dy,!free);
    }
    void release(Layout& l,Pointer at,bool free) {
        if(!moving()) return;
        follow(l,at,free);
        if(changed) dirty=true;
        grab=None; changed=false;
    }
    bool wheel(Layout& l,Pointer at,int direction) {
        if(moving()) return true;
        auto p=parts(l);
        if(selected && (p.prev.hit(at)||p.next.hit(at)||p.kind.hit(at))) return cycle(direction>0?-1:1);
        if(!p.tag.hit(at) && !bodyHit(p,at)) return false;
        selected=true;
        l.scale=std::clamp(std::round(l.scale*100+5*direction)/100,.35f,1.5f);
        dirty=true;
        return true;
    }
    bool key(Layout& l,int vk,bool shift) {
        if(!selected) return false;
        if(vk==0x1b) {
            if(moving()) {l=original;grab=None;changed=false;} else selected=false;
            return true;
        }
        if(moving()) return vk>=0x25 && vk<=0x28;
        if(vk==0x21 || vk==0x22) return cycle(vk==0x21?-1:1);
        if(vk==0x0d) {selected=false;return true;}
        if(vk<0x25 || vk>0x28) return false;
        auto g=panel(l);
        float amount=shift?10:1;
        place(l,g.x+amount*((vk==0x27)-(vk==0x25)),g.y+amount*((vk==0x28)-(vk==0x26)));
        dirty=true;
        return true;
    }
};
} // namespace peek::menu

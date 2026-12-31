#pragma once
#include "MenuLayout.h"
#include <tuple>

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
    bool camera=false; // edit the free-camera override instead of the normal preview
    static auto cameraPlacement(Layout& l){
        return std::tie(l.cameraSeparate,l.cameraX,l.cameraY,l.cameraScale);
    }
    std::tuple<bool,float,float,float> originalCamera{};
    static constexpr int panels=5;
    int target=0; // preview, census, freecam distance, survey, lock bar
    int savedX=0,savedY=0;
    static float margin(int index){return index==2?3.f:4.f;}
    auto coordinates(Layout& l)const{
        if(target==3)return std::tie(l.surveyPanel.x,l.surveyPanel.y);
        if(target==4)return std::tie(l.lockBar.x,l.lockBar.y);
        return target==1?std::tie(l.census.x,l.census.y):std::tie(l.cameraHintX,l.cameraHintY);
    }
    Sample const& current() const { return samples[sample]; }
    bool cycle(int step) {
        if(target || moving()) return false;
        sample=(sample+count+step)%count;
        return true;
    }
    bool selected=false;
    enum Grab { None,Move,Resize } grab=None;
    // Match Settings::writeValues(layoutOnly). The standalone editor shares
    // its draft with the settings page, including uncommitted non-HUD edits.
    static auto placement(Layout& l){
        return std::tie(l.x,l.y,l.pivotX,l.pivotY,l.dx,l.dy,l.scale);
    }
    std::tuple<float,float,float,float,float,float,float> original{};
    Grid startBox{};
    Pointer start{};
    bool changed=false;
    bool dirty=false;
    bool moving() const {return grab!=None;}
    Grid preview(Layout const& l,bool large) const {
        if(large)return arrange(54,w,h,l);
        if(current().slots==16)return saddleChestPanel(w,h,l);
        return current().info.kind!=InfoKind{} ? infoPanel(current().info,w,h,l) : arrange(current().slots,w,h,l,current().oven);
    }
    Grid container(Layout const& l,bool large=false) const {
        if(!camera || !l.cameraSeparate)return preview(l,large);
        auto projected=l;
        projected.useCameraPlacement();
        return preview(projected,large);
    }
    Grid panel(Layout const& l) const {return panel(l,target);}
    Grid panel(Layout const& l,int which) const {
        if(which==3 || which==4){
            bool table=which==3;
            auto const& a=table?l.surveyPanel:l.lockBar;
            float width=table?std::min(246.f,w*.49f):std::min(344.f,w*.52f);
            float height=table?std::min(148.f,h-8):18.f;
            return {a.left(w,width),a.top(h,height,table?66.f:38.f),width,height,1,0,0};
        }
        if(which==1){
            float width=std::min(CensusOptions::panelWidth,w-8),height=CensusOptions::exampleHeight;
            return {4+(w-width-8)*l.census.x/100.f,4+(h-height-8)*l.census.y/100.f,width,height,1,0,0};
        }
        if(which==2){
            float width=std::min(w-6,l.freeCameraDistance<10?34.f:39.2f);
            auto [left,top]=l.hintOrigin(w,h,width);
            return {left,top,width,13,1,0,0};
        }
        return container(l);
    }
    static Rect bounds(Grid const& g){return {g.x,g.y,g.w,g.h};}
    int hitPanel(Layout const& l,Pointer at)const{
        if(!selected && instructions.hit(at))return -1;
        // A newly added table can intersect a previously saved preview.
        // Keep existing handles usable and let Tab raise a covered panel.
        if(selected && bounds(panel(l,target)).hit(at))return target;
        for(int i:{2,1,0,4,3})if(bounds(panel(l,i)).hit(at))return i;
        return -1;
    }
    // Prefer the space next to the selected sample. Keep a clear path to
    // the other two samples and to Lamium's own controls when possible.
    float barY(Layout const& l,Grid const& anchor,float x,float width)const{
        Rect zones[]={instructions,bounds(target?panel(l,0):anchor),bounds(panel(l,1)),bounds(panel(l,2)),bounds(panel(l,3)),bounds(panel(l,4))};
        float best=2;
        int cost=100;
        auto offer=[&](float y){
            if(y<2 || y+18>h)return;
            Rect bar{x,y,width,16};
            int score=overlaps(bar,zones[0])?16:0;
            for(int i=1;i<=panels;++i)if(overlaps(bar,zones[i]))score+=i==target+1?4:1;
            if(score<cost){cost=score;best=y;}
        };
        offer(anchor.y-19);offer(anchor.y+anchor.h+3);
        for(auto r:zones){offer(r.y-19);offer(r.y+r.h+3);}
        offer(2);offer(h-18);
        return best;
    }
    struct Parts {Rect box,tag,kind,reset,done,handle,prev,next;};
    Parts parts(Layout const& l) const {
        auto g=panel(l);
        Rect box{g.x,g.y,g.w,g.h};
        // Keep arrows stationary as the selected sample changes size.
        auto anchor=selected && !target?container(l,true):g;
        float tw=std::min(w-4.f,selected?(target?168.f:265.f):121.f);
        float x=std::clamp(std::round(anchor.x+(anchor.w-tw)/2),2.f,w-tw-2);
        float y=barY(l,anchor,x,tw);
        float extra=!selected?0.f:target?66.f:std::min(165.f,tw-37.f),tx=x+tw-extra;
        float end=x+tw, nameWidth=std::max(20.f,extra-97);
        return {box,{x,y,tw-extra,16},{tx+16,y,nameWidth,16},{end-65,y,32,16},{end-33,y,33,16},
                {g.x+g.w-9,g.y+g.h-9,10,10},{tx,y,16,16},{end-81,y,16,16}};
    }
    float& editScale(Layout& l)const{
        if(!camera)return l.scale;
        if(!l.cameraSeparate){
            auto g=container(l);
            l.cameraX=(g.x+g.w*.5f)/w;
            l.cameraY=(g.y+g.h*.5f)/h;
            l.cameraScale=l.scale;
            l.cameraSeparate=true;
        }
        return l.cameraScale;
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
        if(target){
            auto [u,v]=coordinates(l);
            float pad=margin(target);
            auto pct=[&](float value,float range,int old){
                return range<=0?old:std::clamp(int(std::round(100*(value-pad)/range)),0,100);
            };
            u=pct(x,w-g.w-2*pad,u);v=pct(y,h-g.h-2*pad,v);
            return;
        }
        if(camera){
            if(!l.cameraSeparate)l.cameraScale=l.scale;
            l.cameraSeparate=true;
            l.cameraX=(x+g.w*.5f)/w;
            l.cameraY=(y+g.h*.5f)/h;
            return;
        }
        // Store the chosen pivot as a fraction of the display. Double chests,
        // hoppers and ovens can change size without losing the anchor.
        l.x=(x+g.w*l.pivotX)/w; l.y=(y+g.h*l.pivotY)/h;
        l.dx=l.dy=0;
    }
    bool press(Layout& l,Pointer at) {
        auto p=parts(l);
        if(selected) {
            if(p.done.hit(at)) { selected=false;return true; }
            if(!target && p.prev.hit(at)) return cycle(-1);
            if(!target && (p.next.hit(at) || p.kind.hit(at))) return cycle(1);
            if(p.reset.hit(at)) {
                Layout defaults{};
                if(target)coordinates(l)=coordinates(defaults);
                else if(camera)cameraPlacement(l)=cameraPlacement(defaults);
                else placement(l)=placement(defaults);
                dirty=true;return true;
            }
        }
        bool size=!target && selected && p.handle.hit(at);
        if(!size && !p.tag.hit(at)){
            int hit=hitPanel(l,at);
            if(hit<0){selected=false;return false;}
            target=hit;
        }
        selected=true;
        originalCamera=cameraPlacement(l);
        if(target)std::tie(savedX,savedY)=coordinates(l);
        original=placement(l); start=at; startBox=panel(l); changed=false;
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
            editScale(l)=std::clamp(std::round(100*scale)/100,.35f,1.5f);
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
        if(selected && !target && (p.prev.hit(at)||p.next.hit(at)||p.kind.hit(at))) return cycle(direction>0?-1:1);
        if(selected && (p.done.hit(at)||p.reset.hit(at)))return false;
        if(p.tag.hit(at)?target!=0:hitPanel(l,at)!=0)return false;
        target=0;selected=true;
        float& scale=editScale(l);
        scale=std::clamp(std::round(scale*100+5*direction)/100,.35f,1.5f);
        dirty=true;
        return true;
    }
    bool key(Layout& l,int vk,bool shift) {
        if(!selected) return false;
        if(vk==0x1b) {
            if(moving()) {
                if(target)coordinates(l)=std::tie(savedX,savedY);
                else if(camera)cameraPlacement(l)=originalCamera;
                else placement(l)=original;
                grab=None;changed=false;
            } else selected=false;
            return true;
        }
        if(moving()) return vk>=0x25 && vk<=0x28;
        // A sample entirely covered by another can still be moved by its title.
        if(vk==0x09){target=(target+(shift?panels-1:1))%panels;return true;}
        if(vk==0x21 || vk==0x22) return cycle(vk==0x21?-1:1);
        if(vk==0x0d) {selected=false;return true;}
        if(vk<0x25 || vk>0x28) return false;
        auto g=panel(l);
        float amount=shift?10:1;
        if(target){
            auto [x,y]=coordinates(l);
            if(y<0)y=target==3?l.surveyPanel.percent(h,g.h,66):
                       target==4?l.lockBar.percent(h,g.h,38):l.defaultHintPercent(h);
            x=std::clamp(x+int(amount)*((vk==0x27)-(vk==0x25)),0,100);
            y=std::clamp(y+int(amount)*((vk==0x28)-(vk==0x26)),0,100);
        }else place(l,g.x+amount*((vk==0x27)-(vk==0x25)),g.y+amount*((vk==0x28)-(vk==0x26)));
        dirty=true;
        return true;
    }
};
} // namespace peek::menu

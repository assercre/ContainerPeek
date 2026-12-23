#pragma once
#include "Panel.h"

namespace peek::menu {
struct Rect {
    float x,y,w,h;
    bool hit(Pointer p) const {return p.x>=x && p.y>=y && p.x<x+w && p.y<y+h;}
};
struct Geometry {
    float scale{},left{},top{};
    Rect entry{};
    Rect map(Rect r) const {return {left+r.x*scale,top+r.y*scale,r.w*scale,r.h*scale};}
    Pointer local(Pointer p) const {return {(p.x-left)/scale,(p.y-top)/scale};}
};
inline bool pauseScreen(std::string_view name) {
    return name=="pause_screen" || name=="pause.pause_screen" || name=="pause";
}
// The view can stay in the render stack under a child menu. Only its
// foreground instance may take mouse input.
inline bool showPauseEntry(bool linked,std::string_view view,std::string_view top,bool closing) {
    return !linked && !closing && pauseScreen(view) &&
           (top.empty() || pauseScreen(top) || top.starts_with("pause_screen - "));
}
inline std::optional<Geometry> placePause(float w,float h) {
    if (!(w>=160 && h>=96 && std::isfinite(w) && std::isfinite(h))) return {};
    float k=std::min({1.f,(w-12)/404.f,(h-12)/226.f});
    float b=std::min({1.f,w/330.f,h/178.f});
    float width=std::round(82*b),height=std::round(23*b);
    return Geometry{k,std::round((w-404*k)*.5f),std::round((h-226*k)*.5f),
                    {std::floor(w-width-9*b),std::floor(h-height-7*b),width,height}};
}
// Lamium 0.11 draws its title at the table's top-left and leaves room
// between the version and its search box. Match the title and its position.
inline std::optional<Geometry> place(float w,float h,float titleX,float titleY,float lineHeight) {
    float k=lineHeight/14.f;
    if (!(k>=.15f && k<=1.01f && w>=450*k && h>=235*k)) return {};
    float width=std::min(640.f,w/k-16),height=std::min(380.f,h/k-12);
    float x=std::round((w/k-width)*.5f),y=std::round((h/k-height)*.5f);
    if (std::abs(titleX/k-x-6)>3 || std::abs(titleY/k-y-6)>4) return {};
    float search=x+width-70-std::min(170.f,width*.4f);
    return Geometry{k,std::round((w/k-404)*.5f)*k,std::round((h/k-226)*.5f)*k,
                    {(search-69)*k,(y+2)*k,64*k,16*k}};
}
enum Action { Open,Enabled,Header,Key,Size,Opacity,Horizontal,Vertical,OffsetX,OffsetY,PivotX,PivotY,
              Reset,Cancel,Save,Bind,Unbind,Nothing };
inline constexpr Rect arrangeButton={99,196,87,19};
struct Draft {
    Layout display{};
    int key=164;
    static bool numeric(Action a) { return a>=Size && a<=OffsetY; }
    static bool percentValue(Action a) {return a>=Size && a<=Vertical;}
    static int lower(Action a) {return a==Size?35:a==Opacity?20:percentValue(a)?0:-4096;}
    static int upper(Action a) {return a==Size?150:percentValue(a)?100:4096;}
    float& field(Action a) {
        switch(a) {
        case Size:return display.scale;
        case Opacity:return display.opacity;
        case Horizontal:return display.x;
        case Vertical:return display.y;
        case OffsetX:return display.dx;
        default:return display.dy;
        }
    }
    int value(Action a) {
        return int(std::round(field(a)*(percentValue(a)?100.f:1.f)));
    }
    void setValue(Action a,int v) {
        if(numeric(a)) field(a)=float(std::clamp(v,lower(a),upper(a)))/(percentValue(a)?100.f:1.f);
    }
    void change(Action a,int direction) {
        if(numeric(a)) {setValue(a,value(a)+direction*(a==Opacity?5:1));return;}
        auto cycle=[&](float& v){v=((int(std::round(v*2))+3+direction)%3)*.5f;};
        switch(a) {
        case Enabled: display.enabled=!display.enabled; break;
        case Header: display.showHeader=!display.showHeader; break;
        case Key: {
            constexpr int choices[]={164,162,86,0};
            int i=0;
            while(i<4 && choices[i]!=key) ++i;
            key=choices[i==4?0:(i+direction+4)%4]; break;
        }
        case PivotX: cycle(display.pivotX); break;
        case PivotY: cycle(display.pivotY); break;
        case Reset: *this=Draft{}; break;
        default: break;
        }
    }
    std::string label(Action a) const {
        auto percent=[](float v){return std::to_string(int(std::round(v*100)))+"%";};
        auto const& l=display;
        switch(a) {
        case Enabled: return l.enabled?"开启":"关闭";
        case Header: return l.showHeader?"显示":"隐藏";
        case Key: return key==164?"左 Alt":key==162?"左 Ctrl":key==86?"V":!key?"关闭":"VK "+std::to_string(key);
        case Size: return percent(l.scale);
        case Opacity: return percent(l.opacity);
        case Horizontal: return percent(l.x);
        case Vertical: return percent(l.y);
        case OffsetX: return std::to_string(int(l.dx));
        case OffsetY: return std::to_string(int(l.dy));
        case PivotX: return l.pivotX==0?"靠左":l.pivotX==1?"靠右":l.pivotX==.5f?"居中":percent(l.pivotX);
        case PivotY: return l.pivotY==0?"顶部":l.pivotY==1?"底部":l.pivotY==.5f?"居中":percent(l.pivotY);
        default: return {};
        }
    }
};
struct Button { Rect box; Action action; int step; };
inline Rect row(int i) { return {i<5?12.f:207.f,37.f+21.f*(i<5?i:i-5),185,17}; }
inline Rect numberBox(Action a) {
    auto r=row(int(a)-1);
    return {r.x+104,r.y,63,r.h};
}
// Input is in displayed units (whole percentages or GUI pixels). While
// typing we keep the text separate, so '-' and '1' are valid partial edits.
struct NumberInput {
    Action field=Nothing;
    bool down=false,dragging=false,fresh=false;
    float start=0,previous=0,remainder=0,original=0;
    std::string text;
    bool active() const {return Draft::numeric(field);}
    void finish(Draft& d,bool accept=true) {
        if(!active()) return;
        if(!accept) d.field(field)=original;
        else if(!dragging && !fresh && !text.empty() && text!="-") {
            int n=0;
            for(char ch:text) if(ch>='0' && ch<='9') n=n*10+ch-'0';
            d.setValue(field,text[0]=='-'?-n:n);
        }
        *this={};
    }
    void begin(Draft& d,Action a,float x) {
        finish(d);
        field=a;original=d.field(a);start=previous=x;
        fresh=down=true;text=std::to_string(d.value(a));
    }
    void follow(Draft& d,float x,bool fast) {
        if(!down || !std::isfinite(x) || (!dragging && std::abs(x-start)<2.f)) return;
        dragging=true;
        remainder+=(x-previous)*(fast?5.f:.5f);
        previous=x;
        int step=int(std::clamp(remainder,-8192.f,8192.f));
        if(step) {d.setValue(field,d.value(field)+step);remainder-=step;}
    }
    void release(Draft& d,float x,bool fast) {
        if(!down) return;
        follow(d,x,fast);
        down=false;
        if(dragging) finish(d);
    }
    void key(Draft& d,int vk,bool fast) {
        if(vk==27 || vk==13) {finish(d,vk==13);return;}
        if(dragging) return;
        if(vk>=0x60 && vk<=0x69) vk='0'+vk-0x60;
        if(vk>='0' && vk<='9') {
            if(fresh) text.clear();
            fresh=false;
            if(text.size()<(text.starts_with("-")?5u:4u)) text+=char(vk);
        } else if((vk==0xbd || vk==0x6d) && Draft::lower(field)<0) {
            if(fresh) text.clear();
            fresh=false;
            if(text.starts_with("-")) text.erase(0,1); else text.insert(text.begin(),'-');
        } else if(vk==8 || vk==46) {
            if(fresh || vk==46) text.clear();else if(!text.empty()) text.pop_back();
            fresh=false;
        } else if(vk>=0x25 && vk<=0x28) {
            auto a=field;
            auto saved=original;
            finish(d);d.setValue(a,d.value(a)+((vk==0x26 || vk==0x27)?1:-1)*(fast?10:1));
            field=a;original=saved;fresh=true;text=std::to_string(d.value(a));
        }
    }
};
template<class Fn>
inline void buttons(Fn visit) {
    for(int i=0;i<11;++i) {
        auto r=row(i);
        auto a=Action(i+1);
        if (i<3) visit(Button{{r.x+86,r.y,99,17},a,1});
        else {
            visit(Button{{r.x+86,r.y,18,17},a,-1});
            visit(Button{{r.x+167,r.y,18,17},a,1});
        }
    }
    visit(Button{{75,142,92,17},Bind,1});
    visit(Button{{169,142,28,17},Unbind,1});
    visit(Button{{12,196,80,19},Reset,1});
    visit(Button{{248,196,66,19},Cancel,1});
    visit(Button{{321,196,71,19},Save,1});
}
} // namespace peek::menu

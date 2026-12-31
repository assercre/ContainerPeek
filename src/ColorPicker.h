#pragma once
#include "MenuLayout.h"
namespace peek::menu {
struct ColorPicker {
    bool active=false,typing=false,fresh=false,automatic=false;
    size_t index=types::count;
    int frame=-1;
    std::string code;
    static constexpr Rect entry{207,163,83,17},field{216,141,112,19},inherit{76,141,131,19};
    static constexpr Rect back{76,185,119,20},apply{205,185,123,20};
    static constexpr unsigned palette[]={
        0xef5350,0xfa8044,0xe0ab35,0xffeb74,0x93c64c,0x36b578,0x23afae,0x63caef,
        0x4b89dd,0x5258bb,0x9352cd,0xd573cc,0xf09aaf,0x906340,0x617583,0xefefef
    };
    static Rect chip(int i){return {76.f+(i%8)*32,88.f+(i/8)*24,28,20};}
    static std::string hex(unsigned color){
        std::string out(6,'0');
        for(int i=5;i>=0;--i){out[i]="0123456789ABCDEF"[color&15];color>>=4;}
        return out;
    }
    unsigned color()const{
        unsigned out=0;
        for(char c:code)out=out*16+(c<='9'?c-'0':c-'A'+10);
        return out;
    }
    void start(Layout const& l,size_t target=types::count){
        *this={};active=true;index=target;
        auto selected=index<types::count?l.backgrounds[index]:l.background;
        automatic=!selected;code=selected?hex(selected-1):"";
    }
    void startFrame(Layout const& l,int i){
        *this={};active=true;frame=i;code=hex(l.frameColor(i));
    }
    unsigned fallback(Layout const& l)const{
        if(frame>=Preferences::WheatFrame && frame<Preferences::ReceiverFrame)return l.frameColor(Preferences::RipeFrame);
        if(frame>=0)return Preferences{}.frameColor(frame);
        if(index==types::count)return autoTint("chest");
        auto const& e=types::all[index];
        return l.background?l.background-1:autoTint(e.id,e.group>=types::Cargo);
    }
    bool valid()const{return automatic || code.size()==6;}
    void accept(Layout& l){
        if(!valid())return;
        if(frame>=0){l.setFrame(frame,color(),automatic);active=false;return;}
        auto& target=index<types::count?l.backgrounds[index]:l.background;
        target=automatic?0:color()+1;
        l.adaptiveColors=true;
        active=false;
    }
    bool click(Pointer p,Layout& l){
        if(back.hit(p)){active=false;return true;}
        if(apply.hit(p)){accept(l);return true;}
        if(field.hit(p)){typing=fresh=true;return true;}
        typing=false;
        if(inherit.hit(p)){automatic=true;code.clear();return true;}
        for(int i=0;i<int(std::size(palette));++i)if(chip(i).hit(p)){
            automatic=false;code=hex(palette[i]);return true;
        }
        return false;
    }
    void paste(std::string_view s){
        if(s.starts_with('#'))s.remove_prefix(1);
        if(s.size()!=6 || s.find_first_not_of("0123456789abcdefABCDEF")!=s.npos)return;
        code=s;
        for(char& c:code)if(c>='a')c=char(c-32);
        fresh=automatic=false;
    }
    void key(int key,Layout& l){
        if(key==27){active=false;return;}
        if(key==13){accept(l);return;}
        if(!typing)return;
        if(key>=96 && key<=105)key=key-96+'0';
        bool input=(key>='0' && key<='9') || (key>='A' && key<='F');
        if(!input && key!=8 && key!=46)return;
        if(fresh || key==46)code.clear();
        fresh=automatic=false;
        if(input && code.size()<6)code+=char(key);
        if(key==8 && !code.empty())code.pop_back();
    }
};
}

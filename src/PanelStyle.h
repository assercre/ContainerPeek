#pragma once
namespace peek::panelStyle {
struct Style {unsigned paper,heading,edge,shade;};
inline constexpr Style area{0xe3d6bf,0xcab18c,0xfff6de,0x806e54},
                       mobs{0xcde2d2,0x94c3a8,0xf0fff1,0x537769},
                       lock{0xe4c998,0xd5b77d,0xfff4cf,0x856845},
                       distance{0xc0d7e7,0xa2bed3,0xf3fcff,0x526b80};
inline constexpr unsigned ink=0x282723,muted=0x494a47,ochre=0x723c05,green=0x07533e,blue=0x14496b;
// Pixel bevels follow the chest's lit top/left and shaded bottom/right.
// The editor and the in-world renderer must share the same outer bounds.
template<class Fill>
void paint(float x,float y,float w,float h,Style s,Fill fill){
    if(w<7 || h<7)return;
    fill(x,y,w,h,0x211e1bu);
    fill(x+1,y+1,w-2,h-2,s.shade);
    fill(x+1,y+1,w-3,1,s.edge);
    fill(x+1,y+2,1,h-4,s.edge);
    fill(x+2,y+2,w-4,h-4,s.paper);
    if(h>=30){
        fill(x+2,y+2,w-4,12,s.heading);
        fill(x+2,y+14,w-4,1,s.shade);
    }
}
template<class Color,class UI>
void draw(UI& ui,float x,float y,float w,float h,Style s){
    paint(x,y,w,h,s,[&](float a,float b,float width,float height,unsigned color){
        ui.fillRectangle({a,a+width,b,b+height},Color(color),1.f);
    });
}
}

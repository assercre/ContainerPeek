#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace peek::art {
// Original 16-unit sprites, batched as horizontal runs. No disk, image atlas
// lookups, texture lifetime or loading frame on the HUD render path.
using Ink=uint32_t;
inline constexpr Ink ink=0x302736,gold=0xf4ad36,light=0xffe89a,wood=0x9b4b29,plum=0x663348,
    sky=0x55bada,blue=0x285587,red=0xd44a3b,paper=0xfff4d4,metal=0x8192a3,silver=0xd2ebf5;
struct Tile {
    Ink pix[16][16]{};
    void box(int x,int y,int w,int h,Ink c){
        for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)if(i>=0&&j>=0&&i<16&&j<16)pix[j][i]=c;
    }
    void dot(int x,int y,Ink c){box(x,y,1,1,c);}
    void disc(int x,int y,int r,Ink c){
        for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r+r/2)dot(x+i,y+j,c);
    }
    void outline(){
        auto raw=*this;
        for(int y=0;y<16;++y)for(int x=0;x<16;++x)if(!raw.pix[y][x] &&
            ((x&&raw.pix[y][x-1]) || (x<15&&raw.pix[y][x+1]) ||
             (y&&raw.pix[y-1][x]) || (y<15&&raw.pix[y+1][x])))dot(x,y,ink);
    }
};
inline Tile make(unsigned code){
    Tile t;
    auto B=[&](int x,int y,int w,int h,Ink c){t.box(x,y,w,h,c);};
    auto D=[&](int x,int y,int r,Ink c){t.disc(x,y,r,c);};
    switch(code){
    case 0: // arched harp
        B(3,2,2,12,wood);B(3,2,1,10,gold);B(2,13,6,2,gold);
        for(int j=0;j<4;j++)B(5+2*j,4-j/2,1,9-2*j,paper);
        B(2,2,5,2,light);B(6,3,4,2,gold);B(9,2,4,2,light);B(12,1,2,4,gold);
        for(int j=0;j<5;j++)B(5+j*2,12-j*2,2,2,gold);
        break;
    case 1:
        B(2,12,2,3,metal);B(12,12,2,3,metal);
        D(9,7,6,blue);D(7,7,6,sky);D(7,7,5,ink);D(7,7,4,paper);
        D(7,7,1,metal);B(11,5,3,1,silver);B(12,9,2,1,silver);break;
    case 2:
        B(2,7,12,6,red);B(2,7,12,1,paper);B(2,12,12,2,metal);
        for(int i=3;i<14;i+=3)B(i,8,1,5,silver);
        for(int i=0;i<6;i++){B(2+i,1+i,2,1,gold);B(12-i,1+i,2,1,light);}
        break;
    case 3:
        B(7,2,2,12,metal);B(5,13,6,1,silver);B(1,6,14,1,wood);B(2,5,12,1,gold);
        B(5,4,6,1,light);B(1,8,14,1,light);B(3,9,10,1,gold);break;
    case 4:case 7:case 14: {
        bool bass=code==4,banjo=code==14;
        D(5,10,4,banjo?wood:bass?red:gold);
        if(banjo)D(5,10,3,paper);
        else if(bass){B(2,6,2,4,red);B(7,10,4,2,plum);B(3,9,3,3,plum);}
        else {D(7,8,3,gold);D(6,9,2,wood);D(6,9,1,ink);}
        for(int i=0;i<8;i++){B(6+i,8-i,2,2,bass?ink:wood);t.dot(6+i,9-i,paper);}
        B(12,1,3,3,bass?red:gold);B(3,11,3,1,ink);break;
    }
    case 5:
        for(int i=0;i<11;i++){
            B(2+i,12-i,2,2,metal);t.dot(2+i,12-i,silver);
            if(i%2==0)t.dot(3+i,12-i,ink);
        }
        B(11,1,4,2,paper);B(1,12,3,2,silver);break;
    case 6:
        D(8,8,5,gold);B(7,1,2,3,wood);B(3,7,10,4,gold);B(5,5,2,5,light);
        B(2,11,12,2,wood);B(2,11,12,1,light);B(7,13,2,2,gold);break;
    case 8:
        B(1,2,14,2,wood);B(1,2,14,1,gold);
        for(int i=0;i<4;i++){B(2+3*i,4,2,10-2*i,blue);B(2+3*i,4,1,9-2*i,silver);}
        break;
    case 9:case 10: {
        Ink notes[]{red,0xe07932,gold,0x6fc566,sky};
        B(1,6,14,4,wood);
        for(int i=0;i<5;i++){
            int y=2+i;
            B(1+3*i,y,2,12-i*2,code==9?notes[i]:metal);
            B(1+3*i,y,1,11-i*2,code==9?notes[i]:silver);
            t.dot(1+3*i,y+1,paper);
        }break;
    }
    case 11:
        B(6,2,4,3,metal);B(7,3,2,2,ink);B(4,5,8,4,wood);B(3,8,10,4,wood);
        B(2,11,12,3,gold);B(3,12,10,1,ink);B(5,6,2,5,gold);break;
    case 12:
        for(int i=0;i<11;i++){B(2+i,11-i,2,3,wood);B(2+i,11-i,1,2,i%3==0?gold:red);}
        D(3,12,2,gold);D(3,12,1,ink);B(12,1,2,2,paper);break;
    case 13:
        for(int i=3;i<14;i+=3){B(1,i,14,1,silver);B(i,1,1,14,silver);}
        B(3,3,10,10,0x24764c);B(5,5,6,6,ink);B(6,6,4,4,0xa9e960);t.dot(4,4,paper);break;
    case 15: // Pling: a plucked string and a bright note.
        B(1,5,2,9,wood);B(13,5,2,9,wood);B(2,12,12,2,gold);
        B(3,8,3,1,paper);B(6,7,2,1,paper);B(8,6,2,1,light);B(10,7,3,1,paper);
        B(8,1,1,4,light);B(7,2,3,1,light);t.dot(12,3,paper);t.dot(5,4,gold);break;
    case 16:case 17:case 18:case 19: {
        Ink finish[]{0xe88446,0xc18a58,0x59aa88,0x33978e};
        Ink body=finish[code-16],shine=code>=18?0xacf1c8:light;
        B(1,6,12,2,body);B(1,5,1,3,shine);B(3,7,2,5,body);B(8,7,2,5,body);B(4,11,5,2,body);
        for(int x=4;x<10;x+=2){B(x,4,1,5,shine);B(x,3,1,1,body);}
        B(11,5,3,4,body);B(13,3,2,8,body);B(14,3,1,8,shine);break;
    }
    default:
        B(1,6,4,4,metal);for(int i=0;i<4;i++)B(4+i,5-i,1,6+2*i,silver);
        if(code==26)for(int i=0;i<5;i++){t.dot(10+i,6+i,red);t.dot(14-i,6+i,red);}
        else {B(10,6,1,4,sky);B(13,5,1,6,blue);t.dot(12,4,blue);t.dot(12,11,blue);}
    }
    t.outline();
    return t;
}
struct Run {uint8_t x,y,w,h;Ink color;};
struct Sprite {
    std::array<Run,256> runs{};
    int count=0;
    void bake(Tile const& t){
        for(int y=0;y<16;++y)for(int x=0;x<16;){
            auto color=t.pix[y][x];int start=x++;
            while(x<16 && t.pix[y][x]==color)++x;
            if(!color)continue;
            bool merged=false;
            for(int i=count-1;i>=0;--i){
                auto& r=runs[i];
                if(r.color==color && r.y+r.h==y && r.x==start && r.w==x-start){++r.h;merged=true;break;}
            }
            if(!merged)runs[count++]={uint8_t(start),uint8_t(y),uint8_t(x-start),1,color};
        }
    }
};
inline Sprite const& instrument(unsigned code){
    static auto const sprites=[]{
        std::array<Sprite,22> out{};
        for(unsigned i=0;i<out.size();++i)out[i].bake(make(i==21?26:i));
        return out;
    }();
    return sprites[code<20?code:code<26?20:21];
}
template<class Fill>inline void draw(unsigned code,float x,float y,float k,Fill&& fill){
    auto& s=instrument(code);
    for(int j=0;j<s.count;++j){
        auto r=s.runs[j];
        fill(x+r.x*k,y+r.y*k,r.w*k,r.h*k,r.color);
    }
}
}

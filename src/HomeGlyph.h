#pragma once
#include <array>
#include <cstdint>

namespace peek::menu::homeArt {
// Compile the small palette sprites once. Equal runs in adjacent rows
// share a single fill in the existing menu batch.
struct Tile {
    struct Span {uint8_t x,y,w,h;unsigned color;};
    unsigned accent;
    Span parts[144]{};
    int count=0;
    template<class... Row>
    consteval Tile(unsigned tint,std::array<unsigned,7> colors,Row const&... row):accent(tint){
        static_assert(sizeof...(Row)==12 && ((sizeof(Row)==13) && ...));
        char const* pixels[]{row...};
        for(int y=0;y<12;++y)for(int x=0;x<12;){
            int left=x;
            char ch=pixels[y][x++];
            if(ch=='.')continue;
            while(x<12 && pixels[y][x]==ch)++x;
            auto color=colors[ch-'0'];
            int i=0;
            for(;i<count;++i){
                auto& p=parts[i];
                if(p.y+p.h==y && p.color==color && p.x==left && p.w==x-left){++p.h;break;}
            }
            if(i==count)parts[count++]={uint8_t(left),uint8_t(y),uint8_t(x-left),1,color};
        }
    }
};
inline constexpr Tile categories[]={
    // Panel arrangement
    {0x9eeaff,{0x141b25,0x76ceee,0xd4f5ff,0x3887b7,0x28506f,0x6dd4b1,0xc0ffdf},
        "............","000000000...","022222210...",
        "011111110...","033000000000","034066666650",
        "034055555550","033044444440","000045544540",
        "...044444440","...000000000","............"},
    // Chest
    {0xffd680,{0x141b25,0xdd8c35,0xffd471,0xa55127,0x67351f,0xd6e7ee,0x859caf},
        "............",".0000000000.","022222222210",
        "021111111130","011110011130","000005500000",
        "043305603340","021106601130","021110011130",
        "011111111130","033333333340","000000000000"},
    // Linked outlines
    {0xc8afff,{0x141b25,0xa986f0,0xe1d4ff,0x7655bf,0x493982,0x6fdadd,0xabf9fc},
        "0000000.....","0222220.....","02...10.....",
        "02...100000.","02...10..05.","0111110..05.",
        "000000000000","..5..0666660","..5..06...50",
        "..55506...50",".....0555550",".....0000000"},
    // Villager
    {0xa5e6ab,{0x141b25,0xc48159,0xf4b886,0x8d513a,0x52312c,0x63da80,0xfff6d8},
        "..00000000..",".0222222220.",".0211111110.",
        ".0211111110.",".0444444440.",".0650110560.",
        ".0110220110.",".0310210130.","..03031030..",
        ".0400330040.","044430034440","000000000000"},
    // Keyboard
    {0x8edbff,{0x141b25,0x9ad7f7,0xe3f8ff,0x4876a1,0x253b5b,0x57cbc7,0xb4ffed},
        "............","......00000.",".....0666660",
        "000000000000","022222222210","024141414130",
        "021414141430","024141414130","021666666130",
        "033555555330","000000000000","............"},
    // Modules
    {0xffaba0,{0x141b25,0xf98577,0xffc2a2,0xb64550,0x50334e,0x6abfc5,0xb7fbef},
        "...00.......","..0220......","..0210......",
        "00011000....","02211110....","021100100000",
        "0110..066650","011100666550","033333055550",
        "000000055550","......055550","......000000"},
};
} // namespace peek::menu::homeArt

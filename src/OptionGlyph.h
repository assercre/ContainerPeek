#pragma once
#include <array>
#include <cstdint>

namespace peek::menu::glyph {
// Seven-pixel symbols, batched with the existing UI fills. Build runs once so
// menu frames do not decode bitmaps or request additional texture resources.
enum Icon { Eye, Tag, PointerTip, Grid, Drop, Across, Vertical, NudgeX, NudgeY, AlignX, AlignY, Key, Chart,
    CountChange, Plus, Boxes, StorageBin, Warn, Funnel, Lock, Swap, Pulse, Clock, Arrow, Push, Sight,
    Fire, Rail, Path, Trade, List, House, People, Bed, Heart, Spark, Armor, Seed, Sun, Leaf, Bee, Map, Layout,
    Play, Flash, Wrench, Refresh, Chip, Net, Trash, Stop, Camera, Box, Skull, Cart, Sprout, Gone, Paw, Link,
    Button, Plate, Ruler, Stroke, Speed, Comparator, Bone, Number, Progress, Hourglass, Notes,
    Loot, Badge, Frame, PlantPot, Lamp, Brewing, Lever, Torch, ChestBoat, Crown, Pin, Pencil, Disk, ChiefBed, HealthBar, OverheadBar, Search, Globe, Total };
struct Run {uint8_t x,y,w,h;};
struct Shape {
    Run parts[28]{};
    int n=0;
    constexpr Shape(int a,int b,int c,int d,int e,int f,int g){
        int rows[]{a,b,c,d,e,f,g};
        for(int y=0;y<7;++y)for(int x=0;x<7;){
            if(!(rows[y] & (64>>x))){++x;continue;}
            int start=x++;
            while(x<7 && (rows[y] & (64>>x)))++x;
            int i=0;
            for(;i<n;++i)if(parts[i].x==start && parts[i].w==x-start && parts[i].y+parts[i].h==y){
                ++parts[i].h;break;
            }
            if(i==n)parts[n++]={uint8_t(start),uint8_t(y),uint8_t(x-start),1};
        }
    }
};
inline constexpr Shape shapes[]={
    {0,28,34,73,34,28,0}, {120,100,82,65,34,20,8}, {64,96,112,120,124,88,12},
    {127,73,73,127,73,73,127}, {8,8,28,62,94,62,28}, {0,0,34,127,34,0,0},
    {8,28,42,8,42,28,8}, {8,8,10,127,10,8,8}, {8,28,8,127,8,8,8},
    {64,95,64,92,64,95,64}, {127,0,42,42,34,34,0}, {48,72,72,62,10,14,0}, {0,3,3,27,27,123,123},
    {16,56,124,0,31,14,4}, {0,8,8,62,8,8,0},
    {120,72,78,122,34,34,62},
    {0b0111110,0b1000001,0b1111111,0b1000001,0b1011101,0b1000001,0b1111111}, // Lidded bin with inset handle
    {8,28,54,54,127,119,127},
    {127,65,62,28,8,8,12}, {28,34,34,127,119,119,127}, {4,126,4,0,16,63,16},
    {0,16,20,85,85,10,0}, {28,42,73,77,65,34,28}, {0,4,2,127,2,4,0},
    {4,114,87,114,4,0,0}, {8,62,42,107,42,62,8},
    {8,12,44,62,119,99,62}, {34,127,34,127,34,127,34}, {96,96,62,2,62,48,48},
    {8,28,34,73,34,28,8}, {0,95,0,95,0,95,0}, {8,28,62,127,54,54,54},
    {0,54,54,0,54,127,127}, {0,64,112,95,127,65,0}, {0,54,127,127,62,28,8},
    {8,8,28,127,28,8,8}, {99,119,127,62,62,62,62}, {0,14,18,54,44,48,64},
    {42,8,28,107,28,8,42}, {0,15,19,37,41,22,32}, {0,54,8,119,53,119,28},
    {0,51,77,73,89,103,0}, {127,65,95,85,93,65,127}, {32,48,56,60,56,48,32},
    {12,24,48,126,12,24,48}, {5,7,6,12,24,48,96}, {1,29,35,65,98,92,64},
    {42,127,99,99,99,127,42}, {28,34,65,28,34,8,0}, {28,127,34,42,42,34,62},
    {0,54,54,54,54,54,0}, {0,24,123,77,123,0,0}, {0,127,65,127,73,65,127},
    {28,62,127,73,127,62,42}, {0,127,65,65,62,0,34}, {0,3,51,28,8,8,62},
    {0,57,64,78,64,57,0}, {20,85,65,28,62,62,0}, {0,54,73,93,73,54,0},
    {0,62,65,93,65,62,0}, {0,0,30,33,65,127,0}, {0,127,85,65,85,127,0},
    {0,127,0,127,127,0,0}, {0,28,34,69,73,65,99}, {0,34,42,8,28,62,0},
    {6,7,6,8,48,112,48}, {0,20,62,20,62,20,0}, {0,0,127,113,127,0,0},
    {127,34,20,8,20,42,127}, {0,15,9,9,57,59,3},
    {0,8,20,34,65,34,28}, {28,34,42,34,28,54,34}, {127,65,73,85,99,65,127},
    {0,35,22,8,127,34,28}, {28,34,65,73,34,28,8}, {28,8,8,20,42,65,62},
    {3,3,4,8,16,62,127}, {28,34,28,8,8,8,8}, {0,28,20,28,127,34,28},
    {0,73,107,93,127,0,127}, {28,20,20,62,8,8,8}, {3,7,14,28,56,112,64}, {126,75,75,127,93,93,127}, {21,31,64,112,95,127,65},
    {20,62,62,28,8,0,127}, // Heart over a health bar
    {127,97,127,0,62,42,62}, // Health bar above a mob
    {56,68,68,68,56,6,3}, {28,42,73,127,73,42,28}
};
static_assert(std::size(shapes)==Total);
inline constexpr Icon mainRows[]={Eye,Tag,PointerTip,Grid,Drop,Across,Vertical,NudgeX,NudgeY,AlignX,AlignY,Key,Chart};
inline constexpr Icon tools[]={
    CountChange,Plus,Boxes,StorageBin,Warn, // Storage
    Funnel,Lock,Swap,Pulse,Clock,Comparator,
    Push,Sight,Grid,Fire,Rail,Path,
    Refresh,Trade,House,People,Badge,Bed,ChiefBed,Heart,Spark,Armor,Loot,HealthBar,OverheadBar,
    Sprout,Sun,Drop,Bone,Bee,Map,
    Frame,Number,Progress,Flash,Drop,PointerTip,Layout,Hourglass,Disk,
    Chip,Boxes,Stop,Net,Box,Trash,Chart,Clock,Chart,Boxes,Wrench,Pulse
};
static_assert(std::size(tools)==57);
inline constexpr Icon tuning[]={Across,Play,Vertical,Frame,Grid,Hourglass};
inline constexpr Icon links[]={People,Crown,Bed,Bed,Wrench,Leaf,Link};
inline constexpr Icon category[]={Box,Fire,Tag,Chart,Seed,Leaf,Flash,Cart,Heart,Paw,Skull};
template<class Fill>
inline void paint(Icon id,float left,float top,float unit,unsigned ink,Fill&& fill){
    auto const& shape=shapes[id];
    for(int i=0;i<shape.n;++i){
        auto p=shape.parts[i];
        fill(left+p.x*unit,top+p.y*unit,p.w*unit,p.h*unit,ink);
    }
}
}

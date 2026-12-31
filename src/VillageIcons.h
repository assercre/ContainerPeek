#pragma once
namespace peek::village {
// Ten-pixel silhouettes, independent of pack textures and font coverage.
inline void professionIcon(int job,auto r){
    constexpr unsigned dark=0x313a46,gold=0xffc44b,steel=0xbfd8df,brown=0x774025;
    switch(job){
    case 1: // straw hat
        r(2,1,6,6,brown);r(3,2,4,3,gold);r(0,6,10,2,brown);r(1,6,8,1,gold);break;
    case 2: // fish
        r(0,2,2,6,0x26607d);r(1,4,9,2,dark);r(3,2,6,6,dark);r(4,3,4,4,0x5fbfe4);r(7,4,1,1,dark);break;
    case 3: // wool
        r(0,2,10,6,dark);r(2,1,6,8,dark);r(1,3,8,4,steel);r(3,2,4,6,0xfff7d9);r(5,4,3,1,0xa38f77);break;
    case 4: // arrow
        for(int i=1;i<8;++i)r(i,8-i,2,2,brown);
        r(5,0,5,2,dark);r(8,0,2,5,dark);r(0,6,2,4,steel);r(0,8,4,2,steel);break;
    case 5: // book
        r(1,0,8,10,brown);r(2,1,6,6,0xa42328);r(2,7,6,2,0xfff8d3);r(3,1,1,5,gold);break;
    case 6: // map
        r(0,1,10,8,brown);r(1,2,8,6,0xf5d397);r(2,3,4,2,0x648443);r(5,5,3,2,0x488aab);r(7,2,1,3,0xac3126);break;
    case 7: // potion
        r(3,0,4,2,brown);r(4,2,2,3,dark);r(1,4,8,5,dark);r(2,5,6,3,0x8f40c9);r(3,5,1,2,steel);break;
    case 8: // chestplate
        r(0,0,3,6,dark);r(7,0,3,6,dark);r(1,2,8,8,dark);r(1,1,1,4,steel);r(8,1,1,4,steel);r(2,3,6,6,steel);break;
    case 9: // sword
        for(int i=0;i<8;++i)r(i,8-i,2,2,i<2?brown:steel);
        for(int i=0;i<5;++i)r(i,i+5,2,1,dark);r(8,0,2,2,steel);break;
    case 10: // hammer
        r(4,4,2,6,brown);r(0,1,10,4,dark);r(1,2,8,2,steel);r(2,2,1,2,gold);break;
    case 11: // meat
        r(0,7,3,3,steel);r(2,5,3,3,steel);r(3,1,6,6,0x762523);r(4,2,4,4,0xdf5850);r(5,2,2,1,0xffb783);break;
    case 12: // hide
        r(1,0,2,10,brown);r(7,0,2,10,brown);r(1,2,8,6,brown);r(2,3,6,4,0xb96637);r(3,4,1,2,gold);break;
    case 13: // bricks
        r(0,1,10,8,dark);r(1,2,3,2,0xbe6747);r(5,2,4,2,0xbe6747);r(1,5,5,3,0xbe6747);r(7,5,2,3,0xbe6747);break;
    }
}
}

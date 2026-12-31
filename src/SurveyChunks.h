#pragma once
#include <algorithm>

namespace peek {
// One 5x5 or 9x9 plane crosses at most one seam per axis. Keep only
// presence bits for this synchronous scan, never chunk or block pointers.
struct SurveyChunks {
    int cx,cz;
    bool present[2][2]{};
    bool partial=false;
    SurveyChunks(int x,int z,int radius,auto probe):
        SurveyChunks(x-radius,z-radius,x+radius,z+radius,probe,radius==2 || radius==4){}
    SurveyChunks(int x,int z,int xmax,int zmax,auto probe,bool valid=true):cx(x>>4),cz(z>>4){
        if(!valid || xmax<x || zmax<z || xmax-x>8 || zmax-z>8){partial=true;return;}
        for(int i=cx;i<=(xmax>>4);++i)for(int j=cz;j<=(zmax>>4);++j){
            // Even the probe must fall inside the requested area.
            bool ok=probe(std::max(i*16,x),std::max(j*16,z));
            present[i-cx][j-cz]=ok;
            if(!ok)partial=true;
        }
    }
    bool loaded(int x,int z)const{
        unsigned i=unsigned((x>>4)-cx),j=unsigned((z>>4)-cz);
        return i<2 && j<2 && present[i][j];
    }
};
}

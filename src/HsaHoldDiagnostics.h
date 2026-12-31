#pragma once
#include <chrono>

namespace peek::hsa {
// A quick chord may display the list for a single frame after Alt is up.
// Count only consecutive HUD observations of a physically held left Alt
// on the same visible list. No key events are consumed or generated here.
struct HoldDiagnostics {
    using Time=std::chrono::steady_clock::time_point;
    Time started{},last{};
    int serial{},per{},pages{},page{};
    unsigned directions{};
    bool sustained=false;

    void observe(Time now,auto const& panel,bool held,bool list,bool visible,unsigned edge,auto note){
        using namespace std::chrono_literals;
        if(!visible || !panel.displayed || panel.focused<0 || panel.previousPer<1){*this={};return;}
        int count=(int(panel.points.size())+panel.previousPer-1)/panel.previousPer;
        if(count<2){*this={};return;}
        if(serial!=panel.shownSerial || per!=panel.previousPer || pages!=count ||
           now<last || now-last>250ms)*this={};
        if(!held || !list){
            if(!held && !list && panel.previousPage==-1 && directions==6)
                note(183,"HSA left Alt held through both page changes, released to summary");
            *this={};return;
        }
        if(!pages){
            started=now;serial=panel.shownSerial;per=panel.previousPer;pages=count;
        }else if(now-started>=1s){
            if(!sustained){
                sustained=true;
                note(180,"HSA left Alt list held for at least 1 s");
            }
            if(edge==4 && panel.page==(page+1)%pages && !(directions&4)){
                directions|=4;note(181,"HSA next page drawn while holding left Alt");
            }
            if(edge==2 && panel.page==(page+pages-1)%pages && !(directions&2)){
                directions|=2;note(182,"HSA previous page drawn while holding left Alt");
            }
        }
        last=now;page=panel.page;
    }
};
}

#pragma once
#include "Preview.h"
#include <cstdio>
#include "PerfSections.h"
namespace peek {
// Time only our HUD handler. Never use the frame interval as CPU time.
struct Performance {
    Clock::time_point update{};
    double elapsed=0,peak=0;
    int samples=0;
    std::string caption,summary,sections;
    Clock::time_point sectionUpdate{};
    bool watch=false;
    Clock::time_point since{};
    double totalMs=0,longMax=0;
    unsigned totalFrames=0,slow=0;
    void setWatch(bool on){
        if(watch==on)return;
        watch=on;since={};sections.clear();sectionUpdate={};if(!on)perf209::drain();totalMs=longMax=0;totalFrames=slow=0;summary.clear();caption.clear();
    }
    void watchSample(Clock::time_point now,double ms){
        if(!watch)return;
        if(since==Clock::time_point{} || now<since)since=now;
        totalMs+=ms;longMax=std::max(ms,longMax);++totalFrames;slow+=ms>2.;
        if(now-since<std::chrono::seconds(30))return;
        char buf[128];
        std::snprintf(buf,sizeof buf,"30 s   AVG %.2f ms   MAX %.2f ms   >2 ms  %u/%u",totalMs/totalFrames,longMax,slow,totalFrames);
        summary=buf;
        since=now;totalMs=longMax=0;totalFrames=slow=0;
    }
    void finish(Clock::time_point start){
        auto now=Clock::now();
        auto ms=std::chrono::duration<double,std::milli>(now-start).count();
        watchSample(now,ms);
        if(watch && now>=sectionUpdate){
            sections=perf209::drain();
            sectionUpdate=now+std::chrono::seconds(4);
        }
        elapsed+=ms;peak=std::max(ms,peak);++samples;
        if(now<update)return;
        char buf[108]{};
        std::snprintf(buf,sizeof(buf),"ContainerPeek  HUD  %.2f ms   MAX  %.2f ms",elapsed/samples,peak);
        caption=buf;elapsed=peak=0;samples=0;update=now+std::chrono::milliseconds(750);
    }
    struct Timing {
        Performance* stats;
        Clock::time_point start;
        ~Timing(){if(stats)stats->finish(start);}
    };
};
// One bounded local sample per hover kind. Do not record slot contents,
// world identifiers or coordinates. UI submission and frame interval are
// distinct measurements. No per-frame I/O and no overlay.
struct HoverSample {
    static constexpr unsigned target=48;
    unsigned frames{};
    Clock::time_point last{};
    double draws{},peak{},interval{};
    bool done()const{return frames==target;}
    bool add(Clock::time_point start,Clock::time_point end){
        if(done() || end<start)return false;
        if(last==Clock::time_point{} || start<=last || start-last>std::chrono::milliseconds(500)){
            last=start;
            return false;
        }
        double ms=std::chrono::duration<double,std::milli>(end-start).count();
        interval+=std::chrono::duration<double,std::milli>(start-last).count();
        draws+=ms;peak=std::max(peak,ms);last=start;
        return ++frames==target;
    }
    std::string summary(bool nested)const{
        if(!done())return {};
        char buf[160]{};
        std::snprintf(buf,sizeof(buf),"Alt %s: %u samples, draw %.3f ms, max %.3f ms, frame interval %.2f ms",
            nested?"nested":"base",target,draws/frames,peak,interval/frames);
        return buf;
    }
};
struct AltTimings {
    HoverSample base,nested;
    bool complete()const{return base.done() && nested.done();}
    void interrupt(){base.last={};nested.last={};}
    bool record(bool hasGrid,Clock::time_point start,Clock::time_point end){
        (hasGrid?base:nested).last={};
        return (hasGrid?nested:base).add(start,end);
    }
};
inline std::string distanceLabel(double d) {
    if(!std::isfinite(d) || d<0 || d>maxViewDistance+.01)return {};
    int tenths=int(std::round(d*10));
    return std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" m";
}
}

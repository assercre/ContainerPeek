#pragma once
#include "PerfSections.h"
#include <ostream>

namespace peek::menu::timing {
// Local, bounded transition metrics. Do not mix waiting for another game
// frame with time spent in a mod function, or log names, keys or positions.
using Time=std::chrono::steady_clock;
enum Stage : unsigned { SaveSettings, CancelSettings, ClosePass, NativePass, NextPause, CachedPaint, RebuildPaint, PaintInterval, StageCount };
enum Edge : unsigned { Down, Up, Entry, Control, Recovery, DragRejected, FocusLost, SlowCadence, CadenceRestored, FastTap, EdgeCount };
inline std::array<perf209::Bucket,StageCount> samples{};
inline std::array<std::atomic<uint64_t>,StageCount> slow{};
inline std::array<std::atomic<uint64_t>,EdgeCount> events{};
inline void reset(){
    for(auto& b:samples){b.count=0;b.nanos=0;b.peak=0;}
    for(auto& n:slow)n=0;
    for(auto& n:events)n=0;
}
inline void hit(Edge e){events[e].fetch_add(1,std::memory_order_relaxed);}
// Detect a *transition* from normal foreground rendering to repeated
// ~100 ms callbacks. A single shader hitch or an always-slow device is
// insufficient. This describes observed timing, not the engine's cause.
struct ForegroundCadence {
    Time::time_point last{};
    int normal=0,spaced=0;
    bool slow=false;
    // True only on measured recovery. A pause or a clock reset starts a
    // fresh observation window without implying the game got faster.
    bool frame(Time::time_point now){
        using namespace std::chrono;
        auto gap=now-last;
        if(last==Time::time_point{} || gap>=milliseconds(500) || gap<Time::duration::zero()){
            *this={};last=now;return false;
        }
        last=now;
        if(slow){
            normal=gap<milliseconds(50)?normal+1:0;
            if(normal==2){slow=false;spaced=0;hit(CadenceRestored);return true;}
        }else if(normal<8){
            normal=gap<milliseconds(50)?normal+1:0;
        }else{
            spaced=gap>=milliseconds(90) && gap<=milliseconds(140)?spaced+1:0;
            if(spaced==4){slow=true;normal=0;hit(SlowCadence);}
        }
        return false;
    }
};
inline void measure(Stage s,Time::time_point start,Time::time_point end){
    auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count();
    if(ns<0)return;
    samples[s].record(uint64_t(ns));
    if(ns>100000000)slow[s].fetch_add(1,std::memory_order_relaxed);
}
struct Timer {
    Stage stage;
    Time::time_point start=Time::now();
    ~Timer(){measure(stage,start,Time::now());}
};
struct Return {
    Time::time_point closed{};
    bool native=false;
    void finish(Time::time_point start,Time::time_point end){
        measure(ClosePass,start,end);
        closed=end;
        native=false;
    }
    void after(Time::time_point now){
        if(!native && closed!=Time::time_point{}){
            measure(NativePass,closed,now);
            native=true;
        }
    }
    void next(Time::time_point now){
        if(closed==Time::time_point{})return;
        if(native)measure(NextPause,closed,now);
        closed={};
    }
};
inline void write(std::ostream& out){
    static constexpr char const* names[]={"Save","CancelCheck","ClosingPass","ToNativeAfter","ToNextPause","CachedPaint","RebuildPaint","ForegroundFrameGap"};
    static constexpr char const* edgeNames[]={"dialogDown","dialogUp","opened","controlFeedback","recovered","discardedDrag","focusLost","slowCadence","cadenceRestored","fastTap"};
    out<<"settings transitions: samples mean_ms peak_ms over100ms (closing pass includes its substeps)\n";
    for(unsigned i=0;i<StageCount;++i){
        auto& b=samples[i];
        auto count=b.count.load();
        out<<names[i]<<' '<<count<<' '<<(count?double(b.nanos.load())/count/1e6:0.)<<' '
           <<double(b.peak.load())/1e6<<' '<<slow[i].load()<<'\n';
    }
    for(unsigned i=0;i<EdgeCount;++i)out<<edgeNames[i]<<'='<<events[i].load()<<' ';
    out<<'\n';
}
}

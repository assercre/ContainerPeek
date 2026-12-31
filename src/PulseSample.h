#pragma once
#include "Preview.h"

namespace peek::extra {
// A signal-only packet gets its device description from the synchronized
// client block. Keep the pulse stamp and signal from one owner snapshot.
inline void mergeOwnerSignal(Preview& layer,Preview const& snapshot){
    layer.extra=snapshot.extra;
    layer.pulses=snapshot.pulses;
    machines::mergeSignal(layer.machine,layer.extra.signal);
}
inline std::string_view idleDevice(Preview const& p,std::string_view block={}){
    if(p.machine.readout.kind!=Meter::Idle)return {};
    auto id=types::base(block.empty()?std::string_view(p.machine.icon):block);
    // These are state variants of a single device, not replacements.
    if(id=="lit_redstone_lamp")return "redstone_lamp";
    if(id=="unlit_redstone_torch")return "redstone_torch";
    if(id=="daylight_detector_inverted")return "daylight_detector";
    return id;
}
// Called on the owning world thread, after ray, permission and signal checks.
// Keep no world references or history of blocks no longer under the crosshair.
struct PulseSample {
    PulseStamp stamp;
    Target target{};
    uint64_t tick{};
    Meter meter{};
    std::string device;
    int previous=-1;
    Clock::time_point last{},rise{};
    bool rising=false;
    static bool eligible(Preview const& p,uint64_t flags){
        return enabled(flags,12) && p.extra.signal>=0 && p.extra.signal<=15 &&
               !entityTarget(p.target) && !p.pendingLoot;
    }
    void sample(Preview& p,uint64_t flags,uint64_t step,Clock::time_point now){
        if(!eligible(p,flags)){previous=-1;p.pulses.reset();return;}
        using namespace std::chrono;
        auto power=p.extra.signal;
        auto kind=p.machine.readout.kind;
        auto current=idleDevice(p);
        if(previous<0 || target!=p.target || meter!=kind || device!=current || step!=tick+1 ||
           now<last || now-last>milliseconds(350)){
            stamp={uint32_t(step)?uint32_t(step):UINT32_MAX};
            if(device!=current)device=current;
            rising=false;
        }else{
            // Freeze the interval between transitions. Jitter alone must never
            // turn an unchanged signal into a new preview every tick.
            if(!stamp.interval || bool(power)!=bool(previous))
                stamp.interval=uint16_t(std::max<int64_t>(1,duration_cast<milliseconds>(now-last).count()));
            if(rising && now-rise>seconds(10)){
                rising=false;stamp.high=stamp.period=0;
            }
            if(power && !previous){
                ++stamp.edges;
                stamp.high=0; // Wait for this pulse's falling edge.
                if(rising)stamp.period=uint16_t(duration_cast<milliseconds>(now-rise).count());
                rising=true;rise=now;
            }else if(!power && previous && rising){
                stamp.high=uint16_t(duration_cast<milliseconds>(now-rise).count());
            }
        }
        target=p.target;meter=kind;previous=power;tick=step;last=now;
        p.pulses=stamp;
    }
};
}

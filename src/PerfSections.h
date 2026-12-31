#pragma once
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
namespace peek::perf209 {
// Count only time spent in the named mod operations. The integrated world
// thread and the GUI can run concurrently. No world objects, history or I/O.
enum Section : unsigned { Menu, Inventory, Links, Bars, Village, Count };
struct Bucket {
    std::atomic<uint64_t> count{},nanos{},peak{};
    void record(uint64_t ns) noexcept {
        nanos.fetch_add(ns,std::memory_order_relaxed);
        auto prev=peak.load(std::memory_order_relaxed);
        while(prev<ns && !peak.compare_exchange_weak(prev,ns,std::memory_order_relaxed)){}
        count.fetch_add(1,std::memory_order_relaxed);
    }
};
inline std::array<Bucket,Count> buckets{},totals{};
struct Timer {
    using Clock=std::chrono::steady_clock;
    Section section;
    bool enabled;
    Clock::time_point start;
    Timer(Section s,bool on):section(s),enabled(on),start(on?Clock::now():Clock::time_point{}){}
    ~Timer(){if(enabled){
        auto ns=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count());
        buckets[section].record(ns);totals[section].record(ns);
    }}
};
inline std::string drain(){
    static constexpr char const* labels[]={"UI","Box","Link","HP","Mob"};
    std::string line;
    for(unsigned i=0;i<Count;++i){
        auto& b=buckets[i];
        auto count=b.count.exchange(0);
        auto ns=b.nanos.exchange(0),peak=b.peak.exchange(0);
        if(!count)continue;
        char field[72];
        std::snprintf(field,sizeof field,"%s %.2f/%.2f  ",labels[i],double(ns)/count/1e6,double(peak)/1e6);
        line+=field;
    }
    if(!line.empty())line+="ms";
    return line;
}
}

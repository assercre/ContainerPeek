#pragma once
#include "PerfSections.h"
#include "ReadPerf.h"
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace peek::serverperf {
// Server-level tick owns the measurements. Preserve the *same* peak event's
// segments and early returns. Do not retain locations, payloads or player IDs.
struct Breakdown {
    using Clock=std::chrono::steady_clock;
    enum Phase : unsigned { Resolve, Read, Extra, Compare, Encode, Send, Commit, N };
    using Times=std::array<uint64_t,N>;
    Times peakParts{},maxima{};
    uint64_t total{},peak{},over2{},over10{},over50{};
    unsigned peakTick{};
    struct ReadPeak {
        readperf::Times parts{};
        uint64_t ns{},count{},over2{};
        unsigned tick{};
        bool crafter{},wear{};
        void add(unsigned t,uint64_t duration,readperf::Span const& span) noexcept {
            ++count;over2+=duration>=2000000;
            if(duration<=ns)return;
            parts=span.times;ns=duration;tick=t;crafter=span.crafter;wear=span.wear;
        }
        void write(std::ostream& out,char const* group) const {
            if(!count)return;
            out<<group<<" samples="<<count<<" >=2ms="<<over2<<" tick="<<tick<<" ns="<<ns
               <<" crafter="<<crafter<<" wear="<<wear;
            constexpr char const* names[]={"base","machine","slots","identity","glint","durability","tags","village"};
            static_assert(std::size(names)==readperf::Count);
            for(unsigned i=0;i<readperf::Count;++i)out<<" "<<names[i]<<"="<<parts[i];
            out<<'\n';
        }
    } reads,craftWear;
    void record(unsigned tick,Times const& parts) noexcept {
        uint64_t sum=0;
        for(unsigned i=0;i<N;++i){
            sum+=parts[i];
            if(parts[i]>maxima[i])maxima[i]=parts[i];
        }
        ++total;over2+=sum>=2000000;over10+=sum>=10000000;over50+=sum>=50000000;
        if(sum>peak){peak=sum;peakTick=tick;peakParts=parts;}
        perf209::buckets[perf209::Inventory].record(sum);
        perf209::totals[perf209::Inventory].record(sum);
    }
    void write(std::ostream& out)const{
        if(!total)return;
        out<<"Box samples="<<total<<" >=2ms="<<over2<<" >=10ms="<<over10<<" >=50ms="<<over50
           <<" peak_tick="<<peakTick<<" peak_ns="<<peak<<'\n';
        constexpr char const* names[]={"resolve","read","extra","compare","encode","send","commit"};
        for(unsigned i=0;i<N;++i)
            out<<"Box "<<names[i]<<" peak_event_ns="<<peakParts[i]<<" max_ns="<<maxima[i]<<'\n';
        reads.write(out,"ReadPeak");
        craftWear.write(out,"CrafterWearPeak");
    }
    struct Sample {
        Breakdown* sink;
        unsigned tick;
        Phase active=Resolve;
        Times times{};
        readperf::Span detail;
        Clock::time_point last;
        Sample(Breakdown* s,unsigned t):sink(s),tick(t),last(s?Clock::now():Clock::time_point{}){}
        Sample(Sample const&)=delete;
        Sample& operator=(Sample const&)=delete;
        void step(Phase phase)noexcept{
            if(!sink)return;
            auto now=Clock::now();
            times[active]+=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last).count();
            if(active==Read){
                detail.finish(now);
                sink->reads.add(tick,times[Read],detail);
                if(detail.crafter && detail.wear)sink->craftWear.add(tick,times[Read],detail);
            }
            if(phase==Read)detail.begin(now);
            last=now;active=phase;
        }
        ~Sample(){if(sink){step(Commit);sink->record(tick,times);}}
    };
};

// At most one literal per stage per run. Only copies of counters and static
// messages cross threads. Never hold the queue lock while touching the disk.
class StageLog {
    struct Line {unsigned tick;char const* text;};
    std::array<Line,32> lines{};
    size_t count=0;
    bool closing=false;
    std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
public:
    void stop(){
        if(!worker.joinable())return;
        {std::lock_guard guard(mutex);closing=true;}
        wake.notify_one();worker.join();
    }
    ~StageLog(){stop();}
    void start(std::filesystem::path const& path){
        stop();count=0;closing=false;
        if(path.empty())return;
        try{
            worker=std::thread([this,path]()noexcept{
                try{
                    std::ofstream file(path,std::ios::trunc);
                    if(!file)return;
                    size_t read=0;
                    for(;;){
                        std::unique_lock lock(mutex);
                        wake.wait(lock,[&]{return closing || count>read;});
                        size_t end=count;
                        if(read==end && closing)return;
                        lock.unlock();
                        for(;read<end;++read)file<<lines[read].tick<<" "<<lines[read].text<<'\n';
                        file.flush();
                    }
                }catch(...){}
            });
        }catch(...){}
    }
    void push(unsigned tick,char const* literal){
        if(!worker.joinable())return;
        {
            std::lock_guard guard(mutex);
            if(count==lines.size() || closing)return;
            lines[count++]={tick,literal};
        }
        wake.notify_one();
    }
};
}

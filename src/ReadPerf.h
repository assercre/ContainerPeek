#pragma once
#include <array>
#include <chrono>
#include <cstdint>

namespace peek::readperf {
// Only the synchronous, timed block read may populate a span. No game objects,
// positions, item names or player identifiers enter the diagnostics.
enum Part : unsigned { Base, Machine, Slots, Identity, Glint, Durability, Tags, Village, Count };
using Times = std::array<uint64_t,Count>;
struct Span {
    using Clock=std::chrono::steady_clock;
    static inline thread_local Span* current=nullptr;
    Span* previous{};
    Times times{};
    Clock::time_point last{};
    Part part=Base;
    bool crafter=false,wear=false;
    void begin(Clock::time_point start) noexcept {
        previous=current;current=this;last=start;
    }
    void advance(Part next,Clock::time_point now) noexcept {
        times[part]+=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last).count();
        last=now;part=next;
    }
    void finish(Clock::time_point now) noexcept {
        advance(Base,now);
        current=previous;
    }
};
inline void mark(Part next) noexcept {
    if(auto* s=Span::current;s && s->part!=next)s->advance(next,Span::Clock::now());
}
}

#include "../src/WaterClock.h"
#include "../src/DevicePanel.h"
#include "../src/Localize.h"
#include <cassert>
#include <iostream>

using namespace peek;
using namespace peek::village;

int main(){
    auto a=forEntity(0,9),b=forEntity(0,9+(1ULL<<32)),c=forEntity(1,9);
    Info wet{State::DrownWait},turn{State::Drowning};
    WaterClock clock;
    for(int i=0;i<=600;++i){
        auto step=clock.sample(a,1100+i,wet);
        assert(step && step->estimated && step->state==State::DrownWait);
        assert(step->seconds==secondsLeft(600-i));
        assert(!step->valid(true)); // Display-only estimates cannot cross the wire.
        assert(clock.sample(a,1100+i,wet)==step); // No advance on paused frames.
        if(i==160)assert(clock.sample(b,1100+i,wet)->seconds==30);
        if(i==200){
            assert(clock.sample(b,1100+i,wet)->seconds==28);
            assert(clock.sample(c,1100+i,wet)->seconds==30);
            clock.cancel(b);
            assert(clock.sample(b,1100+i,wet)->seconds==30);
        }
    }
    assert(!wet.seconds && !wet.estimated);
    assert(clock.sample(a,1701,wet)->state==State::DrownWait);
    for(int i=0;i<=300;++i){
        auto step=clock.sample(a,1702+i,turn);
        assert(step && step->estimated && step->state==State::Drowning);
        assert(step->seconds==secondsLeft(300-i));
    }
    assert(!clock.sample(a,2003,std::nullopt));
    assert(clock.sample(a,2004,wet)->seconds==30);
    Info known{State::DrownWait,unknown,8};
    assert(!clock.sample(a,2024,known));
    assert(known.seconds==8 && !known.estimated && known.valid(true));
    Preview packet{a};
    packet.resident=known;
    auto encoded=encode(packet,true,true,true,true,true,true);
    assert(!encoded.empty() && decode(encoded,true,true,true,true)==packet);
    packet.resident=clock.sample(a,2044,wet);
    assert(packet.resident->seconds==7 && encode(packet,true,true,true,true,true,true).empty());
    assert(clock.sample(a,2045,turn)->seconds==15);
    assert(!clock.sample(a,2050,Info{State::Drowning,unknown,3}));
    assert(clock.sample(a,2070,turn)->seconds==2);
    assert(clock.sample(a,2090,Info{State::HuskWait})->seconds==30);
    assert(clock.sample(a,2110,Info{State::HuskWait})->seconds==29);
    assert(clock.sample(a,2111,Info{State::ToZombie})->seconds==15);
    assert(clock.sample(a,2800,Info{State::ToZombie})->seconds==15);
    assert(clock.sample(a,2820,Info{State::ToZombie})->seconds==14);
    assert(clock.sample(a,1,Info{State::ToZombie})->seconds==15);
    assert(!clock.sample(a,2,Info{State::Curing}));
    assert(!clock.sample(a,3,Info{State::Freezing}));
    assert(!clock.sample(Target{},4,wet));
    assert(!clock.sample(forEntity(0,0),4,wet));
    assert(clock.sample(a,UINT64_MAX-20,turn)->seconds==15);
    assert(clock.sample(a,UINT64_MAX,turn)->seconds==14);
    assert(clock.sample(a,0,turn)->seconds==15);
    for(int lang=0;lang<5;++lang){
        auto language=loc::Lang(lang);
        auto check=[&](Info r,std::string_view timing){
            device::VillageLines lines(r);
            assert(lines.rows.count==2 && r.rows()==2);
            assert(lines.words[1]==timing && lines.words[2].empty());
            assert(lines.rows.lines[1].icon==(soaking(r.state)?device::Mark::Bottle:device::Mark::Clock));
            for(int i=0;i<lines.rows.count;++i){
                auto const& raw=lines.words[i];
                auto label=loc::text(raw,language);
                assert(!label.empty() && (lang==0 || label!=raw));
                if(lang!=0)assert(label.find("约")==std::string::npos);
            }
        };
        check(known,"已浸水 22/30 秒");
        auto estimate=known;
        estimate.estimated=true;
        check(estimate,"浸水约 22/30 秒");
        estimate.seconds=0;
        check(estimate,"浸水约 30/30 秒");
        estimate.state=State::Drowning;
        estimate.seconds=15;
        check(estimate,"转化还需约 15 秒");
        estimate.seconds=0;
        check(estimate,"等待转化确认");
        check(Info{State::Drowning,unknown,5},"转化还需 5 秒");
        check(Info{State::ToZombie,unknown,12},"转化还需 12 秒");
        check(Info{State::HuskWait,unknown,30},"已浸水 0/30 秒");
        check(Info{State::DrownWait},"浸水中");
        check(Info{State::Drowning},"剩余时间未同步");
    }
    std::cout<<"PASS: 600 soak and 300 conversion ticks, cancel, paused frames, separate actors, resync and reset\n";
}

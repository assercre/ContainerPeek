#include "../src/Presentation.h"
#include "../src/AreaLedger.h"
#include "../src/PulseSample.h"
#include "../src/ExtraWire.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace std::chrono_literals;

static Preview electrical(Target target,std::string_view id,int power){
    Preview p{target};
    p.extra.signal=power;
    p.machine=machines::electric(id,power,[&](std::string_view){return int(power!=0);});
    assert(p.machine.readout.kind==Meter::Idle && p.machine.power.side!=Connector::None);
    return p;
}
// The dropper runs the same ten cycles in both cases. Move only the 550 ms
// obstruction: between pulses two and three, or across all of pulse three.
static void obstructedDropper(bool ownerTicks,bool hidesPulse){
    Layout layout;layout.tools.flags=extra::bit(10)|extra::bit(12);
    extra::PulseSample owner;
    extra::Dashboard hud;
    Preview dropper{{0,20,224,9},false,std::vector<Slot>(9)};
    Preview cow{forEntity(0,123)};
    dropper.slots[0]={"minecraft:arrow",30};
    int page=0;
    const int start=hidesPulse?32:23,back=start+11;
    for(int tick=1;tick<=160;++tick){
        const auto now=Clock::time_point{}+tick*50ms;
        const int phase=tick%16;
        dropper.extra.signal=phase==4 || phase==5?15:0;
        if(phase==6)--dropper.slots[0].count;
        if(tick>=start && tick<back){
            // While aiming at the cow neither side samples the dropper.
            hud.update(cow,layout,now,true,page,false,false,{},false,"cow",now);
            assert(hud.interrupted && hud.interrupted->edges==2);
            continue;
        }
        if(ownerTicks)owner.sample(dropper,layout.tools.flags,tick,now);
        hud.update(dropper,layout,now,true,page,false,false,{},false,"dropper",now);
        if(tick==back){
            assert(!hud.interrupted && hud.trace.missed && hud.trace.edges==2);
            assert(hud.trace.high<0 && hud.trace.period<0);
            if(ownerTicks)assert(owner.stamp.session==back && !owner.stamp.edges);
        }
        if(tick==80 || tick==160){
            const int fired=tick/16;
            assert(hud.production.stock==30-fired);
            assert(hud.trace.missed && hud.trace.edges==fired-int(hidesPulse));
            assert(hud.trace.high==100 && hud.trace.period==800);
        }
    }
}
static void peers(int size,bool shared,bool alternate){
    struct Peer {
        PreviewStream client,server;
        extra::PulseSample samples;
        wire52::Sender tx;
        wire52::Receiver rx;
        extra::Dashboard hud;
        int page=0,seen=0;
    };
    std::vector<Peer> group(size);
    Layout layout;layout.tools.flags=extra::bit(12);
    for(int i=0;i<size;++i){
        auto& q=group[i];
        q.client.extras=true;q.client.features=layout.tools.flags;
        q.client.pulses=bool(i%2)!=alternate;
        q.client.wide=q.client.pulses || (i%4>=2);
        assert(q.server.apply(q.client.advance(true)));
    }
    for(int tick=1;tick<=72;++tick){
        auto arrived=Clock::time_point{}+tick*50ms;
        for(int i=0;i<size;++i){
            auto& q=group[i];
            if(tick<1+4*i)continue; // Different subscription times at one block.
            auto point=Target{0,20+(shared?0:i),224,9};
            auto v=tick%(shared?4:4+2*i)==0?15:0;
            auto p=electrical(point,"lever",v);
            if(q.server.pulses)q.samples.sample(p,q.server.features,tick,arrived);
            auto bytes=q.tx.write(p,nullptr,arrived,q.server.features,q.server.wide,q.server.pulses);
            assert(uint8_t(bytes.front())==wire52::only);
            bool text=(tick+i)%2==0;
            auto data=q.rx.read(text?toText(bytes):bytes,text,q.client.revision,q.client.wide,q.client.pulses);
            assert(data && data->target==point && data->pulses.has_value()==q.client.pulses);
            assert(data->machine.summary.empty() && !data->extra.empty());
            auto layered=electrical(point,"lever",v?0:15);
            extra::mergeOwnerSignal(layered,*data);
            assert(layered.pulses==p.pulses && layered.machine.power.value==v);
            if(v && tick>1+4*i)++q.seen;
            if(v && q.client.pulses && tick%8==0 && tick>1+4*i)continue;
            for(int render:{4,17}){
                q.hud.update(layered,layout,arrived+render*1ms,true,q.page,false,false,{},false,"lever",arrived);
                assert(q.hud.trace.reading==arrived && q.hud.trace.edges==q.seen);
                if(q.client.pulses && v)assert(q.hud.trace.high<0);
            }
        }
    }
}

int main(){
    Clock::time_point t{};
    for(bool owner:{false,true})for(bool hides:{false,true})obstructedDropper(owner,hides);
    std::cout<<"PASS: 550 ms cow between pulses 5->10, across pulse 4->9, arrows 30->25->20, local and owner counts\n";
    {
        for(int n:{1,4,8})for(bool same:{false,true})for(bool swap:{false,true})peers(n,same,swap);
        for(bool modern:{false,true}){
            extra::PulseSample owner;extra::Dashboard hud;Layout layout;int page=0;
            layout.tools.flags=extra::bit(12);
            auto step=[&](int tick,std::string_view id,int power){
                auto p=electrical({0,20,224,9},id,power);
                auto at=t+tick*50ms;
                if(modern)owner.sample(p,layout.tools.flags,tick,at);
                hud.update(p,layout,at,true,page,false,false,{},false,id,at);
            };
            step(1,"lever",0);step(2,"lever",15);step(3,"lever",0);
            assert(hud.trace.edges==1 && hud.trace.high==50);
            step(4,"lever",15);
            if(modern)assert(!owner.stamp.high && hud.trace.high<0);
            step(5,"lever",15);step(6,"lever",0);
            assert(hud.trace.edges==2 && hud.trace.high==100);
            step(7,"stone_button",15);
            assert(!hud.trace.edges && hud.trace.high<0 && !owner.stamp.edges);
            step(8,"redstone_lamp",0);step(9,"lit_redstone_lamp",15);step(10,"redstone_lamp",0);
            assert(hud.trace.edges==1 && hud.trace.high==50);
            step(11,"unlit_redstone_torch",0);step(12,"redstone_torch",15);step(13,"unlit_redstone_torch",0);
            assert(hud.trace.edges==1 && hud.trace.high==50);
        }
        std::cout<<"PASS: 1/4/8 peers same and distinct targets, legacy/owner only frames, device swaps, pulse width rebasing\n";
    }
    {
        PreviewStream client,server;
        client.features=extra::bit(12);client.extras=client.wide=client.pulses=true;
        assert(server.apply(client.advance(true)) && server.pulses && server.wide);
        wire52::Sender tx;
        wire52::Receiver rx;
        Preview dust{{0,20,224,9}};
        extra::PulseSample sampling;
        extra::Dashboard panel;Layout l;l.tools.flags=client.features;int page=0;
        int messages=0;
        Recent sent;
        std::string packet;
        // One-tick highs. Even if EVERY high packet falls between HUD frames
        // and only lows are painted, the owner's count must remain exact.
        for(int tick=1;tick<=351;++tick){
            auto now=t+62ms*tick;
            dust.extra.signal=tick%10==0?15:0;
            sampling.sample(dust,client.features,tick,now);
            if(sent.needsUpdate(dust,now)){
                packet=tx.write(dust,nullptr,now,server.features,server.wide,server.pulses);
                ++messages;sent={dust,now};
                if(dust.extra.signal)continue;
                auto p=rx.read(packet,false,server.revision,true,true);
                assert(p && p->pulses==dust.pulses);
                panel.update(*p,l,now,true,page,false,false,{},false,"redstone_wire",now);
                panel.update(*p,l,now+1ms,true,page,false,false,{},false,"redstone_wire",now);
            }
        }
        assert(panel.trace.edges==35 && panel.trace.period==620 && panel.trace.high==62 && panel.trace.interval==62);
        assert(messages<100 && !rx.read(packet,false,server.revision,true,true));
        wire52::Receiver legacy;
        assert(!legacy.read(packet,false,1,true) && legacy.resync);
        auto old=wire52::pack(dust,nullptr,1,false,true);
        assert(old.size()+14==packet.size());
        auto plain=legacy.read(old,false,1,true);
        assert(plain && !plain->pulses);
        wire52::Receiver text;
        assert(text.read(toText(packet),true,1,true,true)->pulses==dust.pulses);
        for(auto len:{1,2,4,10,13}){
            wire52::Receiver bad;
            assert(!bad.read(packet.substr(0,packet.size()-len),false,1,true,true));
        }
        auto now=t+62ms*351;
        auto run=[&](Preview const& p,int ms,std::string_view id){
            panel.update(p,l,now+ms*1ms,true,page,false,false,{},false,id,now+ms*1ms);
        };
        dust.pulses->edges+=99;
        run(dust,50,"redstone_wire");run(dust,60,"redstone_wire");
        assert(panel.trace.edges==35 && panel.trace.missed);
        ++dust.pulses->edges;run(dust,100,"redstone_wire");
        assert(panel.trace.edges==36);
        run(Preview{forEntity(0,701)},160,"villager_v2");
        assert(panel.interrupted && !panel.trace.edges);
        sampling.sample(dust,client.features,366,now+930ms);
        run(dust,930,"redstone_wire");
        assert(panel.trace.edges==36 && panel.trace.high<0 && panel.trace.missed);
        ++dust.pulses->edges;run(dust,980,"redstone_wire");
        assert(panel.trace.edges==37);
        run(Preview{forEntity(0,702)},1020,"villager_v2");run(dust,2281,"redstone_wire");
        assert(!panel.trace.edges);
        ++dust.pulses->edges;run(dust,2350,"redstone_wire");
        assert(panel.trace.edges==1);
        ++dust.target.x;run(dust,2390,"redstone_wire");
        assert(!panel.trace.edges);
        dust.extra.signal=-1;sampling.sample(dust,client.features,367,now+2400ms);
        assert(!dust.pulses);
        dust.extra.signal=15;sampling.sample(dust,client.features,368,now+2450ms);
        assert(dust.pulses && !dust.pulses->edges);
        sampling.sample(dust,0,369,now+2500ms);assert(!dust.pulses);
        std::cout<<"PASS: 35 one-tick highs with all high packets skipped, bounded resync, villager crossing, legacy and text codecs\n";
    }
    {
        for(int gap:{600,900,1300})for(bool blocked:{false,true}){
            Layout l;l.tools.flags=extra::bit(10)|extra::bit(12);
            Preview p{{0,14,60,2},false,std::vector<Slot>(9)};
            extra::Dashboard d;int page=0;
            auto read=[&](int ms,int power,int left,int received){
                p.extra.signal=power;p.slots[0]={"minecraft:arrow",uint8_t(left)};
                d.update(p,l,t+ms*1ms,true,page,false,false,{},false,"dropper",t+received*1ms);
            };
            read(0,0,30,0);read(50,15,30,50);read(100,0,29,100);
            read(150,15,29,150);read(200,0,28,200);
            assert(d.trace.edges==2 && d.production.out==2 && d.trace.interval==50);
            if(blocked)d.update(Preview{forEntity(0,1)},l,t+220ms,true,page,false,false,{},false,"cow");
            int at=200+gap;
            read(at,15,28,at);read(at+50,0,28,at+50);
            assert(d.trace.high<0 && d.trace.period<0);
            assert(d.trace.missed==(gap<1300));
            for(int i=1;i<=3;++i){
                int now=at+i*100;
                read(now,15,29-i,now);read(now+50,0,28-i,now+50);
            }
            auto expected=gap<1300?5:3;
            assert(d.trace.edges==expected && d.production.out==expected && !d.production.in);
            assert(d.trace.high==50 && d.trace.period==100);
            ++p.target.x;read(at+400,15,25,at+400);
            assert(!d.trace.edges && !d.production.visible() && !d.trace.missed);
        }
        for(int gap:{600,900,1300}){
            Layout l;l.tools.flags=extra::bit(10)|extra::bit(12);
            Preview p{{0,14,60,2},false,std::vector<Slot>(5)};
            p.machine.readout.kind=Meter::Transfer;
            extra::Dashboard d;int page=0;
            auto read=[&](int ms,int count,int received){
                p.slots[0]={"minecraft:iron_ingot",uint8_t(count)};
                d.update(p,l,t+ms*1ms,true,page,false,false,{},false,"hopper",t+received*1ms);
            };
            read(0,30,0);read(50,29,50);
            for(int ms=51;ms<50+gap;++ms)read(ms,29,50);
            read(50+gap,26,50+gap);
            assert(d.ledger.outgoing==(gap<1300?4:0) && !d.ledger.incoming);
            assert(d.ledger.estimated==(gap==900));
        }
        for(int width:{10,25,50,100,150,300,600}){
            extra::Trace tr;
            for(int ms=0;ms<=5000;ms+=50){
                tr.push(ms%1000>=50 && ms%1000<50+width?15:0,t+ms*1ms);
            }
            assert(tr.edges==5 && tr.high==((width+49)/50)*50 && tr.period==1000);
            assert(tr.interval==50 && !tr.missed);
            extra::Trace delayed;
            for(int ms=0;ms<=5000;ms+=50)
                delayed.push(ms%1000>=51 && ms%1000<51+width?15:0,t+ms*1ms);
            assert(delayed.edges==(width<50?0:5));
        }
        extra::Trace timed;
        timed.push(0,t,true,true,t);
        timed.push(15,t+80ms,true,true,t+50ms);
        timed.push(0,t+170ms,true,true,t+150ms);
        assert(timed.high==100 && timed.interval==100);
        extra::Trace tr;
        tr.push(0,t,true,true,t);
        assert(tr.observed(loc::Lang::Chinese).find("↑—")!=std::string::npos);
        for(int ms=1;ms<600;++ms)tr.push(0,t+ms*1ms,true,true,t);
        assert(tr.interval==-1);
        tr.push(0,t+600ms,true,true,t+600ms);
        assert(tr.interval==600 && !tr.missed && !tr.edges);
        for(int ms=601;ms<1500;++ms)tr.push(0,t+ms*1ms,true,true,t+600ms);
        tr.push(15,t+1500ms,true,true,t+1500ms);
        assert(tr.interval==-1 && tr.missed && !tr.edges);
        tr.push(0,t+1550ms,true,true,t+1550ms);
        assert(tr.interval==50 && tr.missed && tr.high<0);
        for(int i=0;i<5;++i){
            auto label=tr.observed(loc::Lang(i));
            assert(label.find("↑0")!=std::string::npos && label.find("50 ms")!=std::string::npos);
            assert((label.find("断样")!=std::string::npos)==(i==0));
        }
        std::cout<<"PASS: 5 ejections, 600/900/1300 ms gaps, seven pulse widths, deduplicated samples, five languages\n";
    }
    {
        area::History history;
        area::Sample data;
        std::string id="minecraft:iron_ingot";
        data.items[id]={51,4};history.record(t,data);
        data.items[id]={55,0};history.record(t+2s,data);
        assert(history.speed("")=="0" && history.speed(id)=="0");
        for(int i=1;i<=75;++i){
            ++data.items[id].stored;history.record(t+2s+i*1s,data);
        }
        assert(history.rate(id)==60 && history.rate("")==60);
        for(int i=0;i<5;++i){
            auto label=history.rateLine(loc::Lang(i));
            assert(label.find("+60.0")!=std::string::npos && label.find("60.0 s")!=std::string::npos);
            assert(!history.advice(loc::Lang(i)).empty());
            assert((label.find("库存＋掉落净增/分")!=std::string::npos)==(i==0));
        }
        for(int i=1;i<=60;++i)history.record(t+77s+i*1s,data);
        assert(history.rate("")==0 && history.seconds()==60);
        data.partial=true;history.record(t+137100ms,data);
        assert(!history.rate("") && history.rateLine(loc::Lang::Chinese).find("暂停")!=std::string::npos);
        data.partial=false;history.record(t+137200ms,data);
        assert(!history.rate("") && !history.seconds());
        std::cout<<"PASS: stored + dropped net/min, 60-second sample, zero transfer, partial interruption and restart\n";
    }
    extra::Trace s;
    // Four 800 ms highs and 850 ms lows. An invalid status in the last
    // low should not cause pulse five to restart the counter at one.
    for(int i=0;i<=4*33;++i)s.push(i%33>=1 && i%33<=16?15:0,t+50ms*i);
    assert(s.edges==4 && s.period==1650 && s.high==800);
    s.push(-1,t+6610ms);s.push(16,t+6620ms);
    assert(s.edges==4 && !s.count && s.period<0 && s.high<0);
    s.push(0,t+6630ms);s.push(15,t+6650ms);
    assert(s.edges==5 && s.period<0 && s.high<0);
    s.push(0,t+6750ms);s.push(15,t+6800ms);
    assert(s.edges==6 && s.period==150 && s.high==100);
    // The first high after an unobserved interval is a baseline, not an edge.
    s.push(-1,t+6810ms);s.push(15,t+6900ms);s.push(0,t+7000ms);
    assert(s.edges==6 && s.high<0 && s.period<0);
    s.push(15,t+7450ms);s.push(0,t+7500ms);
    assert(s.edges==6 && s.high<0 && s.period<0);
    // 350 ms from a real sample, 399 ms from the chart tick.
    s.push(0,t+7549ms);s.push(8,t+7899ms);
    assert(s.edges==7 && s.count>1 && s.high<0);
    s.push(0,t+8249ms);s.push(15,t+8600ms);
    assert(s.edges==7 && s.count==1 && s.high<0 && s.period<0);
    s.push(-1,t+8900ms);s.push(-1,t+9200ms);s.push(-1,t+9500ms);
    assert(s.edges==7);
    s.push(15,t+9601ms);
    assert(!s.edges && s.count==1 && s.high<0);
    s.push(0,t+9650ms);s.push(1,t+9700ms);assert(s.edges==1);
    s.push(15,t+9699ms);assert(!s.edges && s.count==1);

    Layout l;l.machineDetails=true;l.tools.flags=extra::bit(11)|extra::bit(12);
    Preview p{{0,10,224,14},false,std::vector<Slot>(9)};
    extra::Dashboard d;int page=0;
    auto tick=[&](int value,bool frozen=false){
        p.extra.signal=value;t+=50ms;
        d.update(p,l,t,true,page,frozen,false,{},false,"minecraft:dropper");
    };
    tick(0);tick(15);tick(8);tick(0);tick(-1);tick(0);tick(15);
    assert(d.trace.edges==2 && d.trace.period<0 && d.pulse);
    tick(0,true);tick(15);assert(d.trace.edges==2 && d.trace.period<0);
    p.target.x++;tick(15);assert(!d.trace.edges);
    tick(0);tick(5);assert(d.trace.edges==1);
    p.target.dim++;tick(15);assert(!d.trace.edges);
    tick(0);tick(15);d.clear();tick(15);assert(!d.trace.edges);
    tick(0);tick(15);assert(d.trace.edges==1);
    l.tools.flip(12);tick(0);assert(!d.trace.edges && d.plot && !d.pulse);
    l.tools.flip(12);tick(15);assert(!d.trace.edges);
    tick(0);tick(15);l.machineDetails=false;tick(0);
    assert(!d.trace.edges && !d.trace.count && !d.pulse && !d.plot);
    std::cout<<"PASS: pulse gaps, baseline, widths, periods, chart, target, dimension and switch reset\n";
    {
        Layout layout;layout.machineDetails=true;
        layout.tools.flags=extra::bit(10)|extra::bit(11)|extra::bit(12);
        Preview device{{0,20,224,9},false,std::vector<Slot>(9)};
        Preview animal{forEntity(0,123)},villager{forEntity(0,124)};
        animal.slots.resize(1);
        auto show=[&](extra::Dashboard& screen,int ms,Preview const& p,std::string_view type){
            screen.update(p,layout,Clock::time_point{}+ms*1ms,true,page,false,false,{},false,type);
        };
        auto watch=[&](extra::Dashboard& screen,int ms,int code,uint8_t count){
            device.slots[0]={"minecraft:arrow",count};
            device.extra.signal=code;
            show(screen,ms,device,"minecraft:dropper");
        };
        auto before=[&](extra::Dashboard& screen){
            watch(screen,0,0,30);watch(screen,100,15,30);watch(screen,300,0,29);
            watch(screen,600,15,29);watch(screen,750,0,28);
            assert(screen.trace.edges==2 && screen.trace.high==150 && screen.trace.period==500);
            assert(screen.production.out==2);
        };
        {
            extra::Dashboard a;before(a);
            watch(a,2000,15,25); // 1250 ms: only three net ejections are visible.
            assert(a.trace.edges==2 && a.trace.high<0 && a.trace.period<0);
            assert(a.production.estimated && a.production.out==5 && a.production.seconds(-1)<0);
            watch(a,2010,15,25);watch(a,2100,0,25);
            assert(a.trace.edges==2 && a.trace.high<0 && a.production.out==5);
            watch(a,2200,15,25);watch(a,2320,0,24);
            assert(a.trace.edges==3 && a.trace.high==120 && a.trace.period<0 && a.production.out==6);
            show(a,2420,animal,"cow");watch(a,3250,15,21);
            assert(a.production.estimated && a.production.out==6 && a.trace.edges==3 && a.trace.high<0);
            watch(a,4501,0,20);
            assert(!a.trace.edges && !a.production.visible() && !a.production.estimated);
            std::cout<<"PASS: verified dropper gap keeps observed edges, estimates net ejections only, rebases after cow\n";
        }
        {
            // A filtered cow yields no Preview. The first card afterwards
            // may only contain public status, before the nine slots arrive.
            struct TestHud {
                extra::Dashboard dashboard;
                void clear(){dashboard.clear();}
            };
            auto cross=[&](TestHud& hud,int ms,std::string_view type="minecraft:cow"){
                return extra::filteredBlocker(hud,animal.target,type,layout,Clock::time_point{}+ms*1ms,true);
            };
            TestHud hud;auto& a=hud.dashboard;before(a);
            assert(!cross(hud,775) && a.trace.edges==2);
            layout.filters.setGroup(types::index("cow",true),true);
            assert(layout.filters.needsTargetCheck() && cross(hud,800) && cross(hud,1350));
            assert(!a.target && a.interrupted && !a.production.active && !a.trace.edges && !a.verifiedDevice);
            Preview status{device.target};status.extra.signal=15;
            show(a,1377,status,"dropper");
            assert(a.interrupted && !a.pulse && !a.production.visible());
            watch(a,1475,0,28);
            assert(!a.interrupted && a.trace.edges==2 && a.trace.high<0 && a.trace.period<0);
            assert(a.production.out==2 && !a.production.estimated);
            for(int i=0;i<3;++i){
                watch(a,1600+400*i,15,28-i);watch(a,1710+400*i,0,27-i);
                assert(a.trace.edges==3+i && a.production.out==3+i && a.trace.high==110);
                assert(a.trace.period==(i?400:-1));
            }
            assert(a.trace.edges==5 && a.production.stock==25 && !a.production.in);
            layout.filters.setGroup(types::index("chest_minecart",true),true);
            for(int mode=0;mode<10;++mode){
                TestHud h;auto& b=h.dashboard;before(b);
                assert(cross(h,810));
                auto changed=device;changed.slots[0].count=24;changed.extra.signal=15;
                std::string_view id="dropper";int at=1660;
                switch(mode){
                case 0:changed.target.x++;break;
                case 1:changed.target.dim++;break;
                case 2:id="dispenser";break;
                case 3:show(b,940,Preview{{0,21,224,9}},"hopper");break;
                case 4:h.clear();break;
                case 5:assert(cross(h,1800));at=2001;break;
                case 6:assert(cross(h,900,"chest_minecart"));break;
                case 7:layout.tools.flip(12);assert(cross(h,900));layout.tools.flip(12);break;
                case 8:layout.machineDetails=false;assert(cross(h,900));layout.machineDetails=true;break;
                case 9:changed.slots.resize(5);break;
                }
                show(b,at,changed,id);
                assert(!b.interrupted && !b.trace.edges && !b.production.visible());
            }
            TestHud h;auto& b=h.dashboard;before(b);
            assert(cross(h,800));watch(b,1740,15,25);
            assert(b.trace.edges==2 && b.trace.high<0 && b.trace.period<0);
            assert(b.production.stock==25 && b.production.out==2 && !b.production.estimated);
            TestHud fresh;auto& zero=fresh.dashboard;
            watch(zero,0,0,30);assert(cross(fresh,35));
            status.extra.signal=0;show(zero,610,status,"dropper");
            watch(zero,700,15,29);
            assert(!zero.trace.edges && zero.trace.high<0 && !zero.production.visible());
            watch(zero,800,0,29);watch(zero,950,15,29);
            assert(zero.trace.edges==1 && zero.trace.period<0);
            layout.filters.setGroup(types::index("chest_minecart",true),false);
            layout.filters.setGroup(types::index("cow",true),false);
            std::cout<<"PASS: filtered cow, status-only return and three true edges, expired/cleared/mismatched targets\n";
        }
        extra::Dashboard screen;
        before(screen);
        show(screen,810,animal,"camel");
        assert(screen.interrupted && !screen.trace.edges && !screen.production.visible());
        show(screen,1000,villager,"villager_v2");
        Preview partial{device.target};partial.extra.signal=0;
        show(screen,1275,partial,"dropper");
        assert(screen.interrupted && !screen.pulse && !screen.production.visible());
        watch(screen,1650,15,27);watch(screen,1651,15,27);
        assert(!screen.interrupted && screen.trace.edges==2 && screen.trace.high<0 && screen.trace.period<0);
        assert(screen.production.out==2 && !screen.production.in && screen.production.stock==27);
        watch(screen,1800,0,27);watch(screen,1900,15,27);watch(screen,2100,0,26);
        assert(screen.trace.edges==3 && screen.trace.high==200 && screen.trace.period<0);
        assert(screen.production.out==3 && !screen.production.in);
        watch(screen,2300,15,26);assert(screen.trace.period==400 && screen.trace.edges==4);
        watch(screen,2500,0,25);assert(screen.production.seconds(-1)>0);
        watch(screen,2700,0,26);
        assert(screen.production.in==1 && screen.production.out==4 && screen.production.seconds(-1)<0);
        // Same block, no actor, but the server status precedes the next grid.
        show(screen,2750,partial,"dropper");watch(screen,2790,15,23);
        assert(screen.trace.edges==4 && screen.trace.period<0 && screen.production.out==4);
        // No implicit return after coordinate/type/size/dimension changes, a
        // different block, a long absence, explicit clear, or monitoring off.
        for(int mode=0;mode<9;++mode){
            extra::Dashboard a;before(a);
            show(a,800,animal,"cow");
            auto changed=device;int ms=900;std::string_view id="dropper";
            switch(mode){
            case 0:changed.target.x++;break;
            case 1:changed.target.dim++;break;
            case 2:id="dispenser";break;
            case 3:changed.slots.resize(5);break;
            case 4:ms=2100;break;
            case 5:a.clear();break;
            case 6:show(a,850,Preview{{0,19,224,9}},"lever");break;
            case 7:layout.machineDetails=false;show(a,850,animal,"cow");layout.machineDetails=true;break;
            case 8:show(a,850,Preview{forEntity(0,125)},"chest_minecart");break;
            }
            show(a,ms,changed,id);watch(a,ms+5,0,28);
            assert(!a.interrupted && !a.trace.edges && !a.production.visible());
        }
        std::cout<<"PASS: brief mob occlusion restores one matched device, no speculative edges or ejections\n";
    }
}

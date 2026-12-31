#pragma once
#include "Preview.h"
#include "HopperRate.h"
#include "VillageIcons.h"

namespace peek::device {
enum class Mark { Clock, Powered, Off, Lock, Open, Arrows, In, Out, Pause, Wait,
                  Signal, Compare, Grid, Mob, Bee, Honey, Flame, Bottle, Fuel, Craft, Apple, Person, Location,
                  Frost, Crown, Profession };
struct Row { Mark icon{};std::string_view text{}; };
struct Rows {
    std::array<Row,3> lines{};
    int count=0;
    void add(Mark mark,std::string_view s){if(!s.empty() && count<int(lines.size()))lines[count++]={mark,s};}
};
inline constexpr float stride=15.f;
enum class Flow { Unknown, Receiving, Sending };
// A hopper's main cooldown runs for input, output and balanced throughput.
// Net inventory change can show a direction, but equal counts alone cannot.
struct HopperMotion {
    Target key{};
    int previous=-1,cooldown=-1;
    HopperRate rate{};
    Clock::time_point seen{},changed{};
    Flow flow{};
    Flow sample(Preview const& p,Clock::time_point now,bool frozen=false,bool monitorRate=true){
        const auto& r=p.machine.readout;
        bool cart=r.kind==Meter::Cart;
        if(frozen || p.pendingLoot || (!cart && r.kind!=Meter::Transfer) ||
           r.values[0]==1 || r.values[1]<0 || p.slots.size()!=5){
            *this={};return Flow::Unknown;
        }
        if(previous>=0 && (key!=p.target || cart!=rate.cart || now<seen ||
                           now-seen>std::chrono::milliseconds(650)))*this={};
        int n=0;
        for(auto const& s:p.slots)n+=s.count;
        if(monitorRate)rate.update(now,cart,n,cooldown,r.values[1]);
        else if(rate.used || rate.tenths>=0 || rate.cart!=cart){rate={};rate.cart=cart;}
        cooldown=r.values[1];
        if(previous<0 || cart || cooldown<=0){
            flow=Flow::Unknown;
        }else if(n!=previous){
            flow=n>previous?Flow::Receiving:Flow::Sending;
            changed=now;
        }else if(now-changed>std::chrono::milliseconds(520))flow=Flow::Unknown;
        key=p.target;previous=n;seen=now;
        return flow;
    }
};
// Keep the wire format and the source snapshot untouched. Unknown readings
// stay absent. Never split localized phrases to infer machine state.
inline Rows rows(MachineInfo const& m,Flow flow=Flow::Unknown,bool detectorSignal=true){
    Rows out;
    auto [a,b,c,d]=m.readout.values;
    auto pair=[&](Mark first,Mark second){
        out.add(first,m.summary);out.add(second,m.detail);
    };
    if(m.readout.kind==Meter::Idle && m.power.side!=Connector::None){
        out.add(m.power.active<0?Mark::Wait:m.power.active?Mark::Powered:Mark::Off,m.summary);
        if(detectorSignal || m.icon!="minecraft:detector_rail")out.add(Mark::Signal,m.power.line);
        if(controls::find(m.icon)<controls::count)out.add(Mark::Clock,m.detail);
        return out;
    }
    switch(m.readout.kind){
    case Meter::Repeat:{
        constexpr std::string_view delay[]{"延迟 1 / 4","延迟 2 / 4","延迟 3 / 4","延迟 4 / 4"};
        if(a>=0 && a<4)out.add(Mark::Clock,delay[a]);
        if(b>=0)out.add(b?Mark::Powered:Mark::Off,m.power.line.empty()?std::string_view(b?"已通电":"未通电"):std::string_view(m.power.line));
        if(c>=0)out.add(c?Mark::Lock:Mark::Open,c?"已锁定":"未锁定");
        break;
    }
    case Meter::Cart:out.add(a?Mark::Lock:Mark::Open,m.summary);break;
    case Meter::Rail:
        // Block state arrives before the strength sample. The second row
        // must already exist, without reporting an unknown signal as zero.
        pair(b?Mark::Powered:Mark::Off,Mark::Signal);
        if(m.detail.empty())out.add(Mark::Signal,"信号 --/15");
        break;
    case Meter::Transfer:
        if(a>=0)out.add(a?Mark::Lock:Mark::Open,a?"已锁定":"未锁定");
        out.add(Mark::Signal,m.power.line);
        if(b<0)break;
        if(a==1)out.add(Mark::Pause,"暂停传输");
        else if(!b)out.add(Mark::Wait,"待机");
        else if(flow==Flow::Receiving)out.add(Mark::In,"正在收取");
        else if(flow==Flow::Sending)out.add(Mark::Out,"正在传出");
        else out.add(Mark::Arrows,"传输中");
        break;
    case Meter::Dust:pair(Mark::Signal,Mark::Clock);break;
    case Meter::Compare:pair(Mark::Compare,Mark::Signal);break;
    case Meter::Craft:
        out.add(a<0 && b!=1?Mark::Grid:b==1?Mark::Craft:a?Mark::Powered:Mark::Wait,m.summary);
        out.add(Mark::Signal,m.power.line);
        out.add(Mark::Grid,m.detail);
        break;
    case Meter::Bees:pair(b<0?Mark::Bee:Mark::Honey,Mark::Bee);break;
    case Meter::Spawn:pair(m.readout.species.empty()?Mark::Clock:Mark::Mob,b?Mark::Clock:Mark::Pause);break;
    case Meter::Heat:pair(Mark::Flame,Mark::Clock);break;
    case Meter::Potion:pair(Mark::Bottle,Mark::Fuel);break;
    default:pair(m.icon=="minecraft:crafting_table"?Mark::Grid:Mark::Clock,Mark::Clock);break;
    }
    return out;
}
// Original 10x10 status marks. Emit solid runs so a status panel needs
// one fill batch and no texture requests or persistent texture handles.
template<class Fill>
inline void paint(Mark m,float x,float y,float k,Fill fill){
    auto r=[&](int i,int j,int w,int h,unsigned rgb){fill(x+i*k,y+j*k,w*k,h*k,rgb);};
    constexpr unsigned ink=0x32343a,gold=0xffc44b,light=0xfff3bf,green=0x246a49,grey=0x626974;
    auto arrow=[&](int j,bool right,unsigned color){
        r(1,j,8,1,color);
        for(int i=1;i<=2;++i){r(right?8-i:1+i,j-i,1,1,color);r(right?8-i:1+i,j+i,1,1,color);}
    };
    switch(m){
    case Mark::Frost:
        r(4,0,2,10,0x23506c);r(0,4,10,2,0x23506c);
        for(int i:{1,2,6,7}){
            r(i,i,2,2,0x23506c);r(i,8-i,2,2,0x23506c);
        }
        r(4,1,1,8,0x77dcff);r(1,4,8,1,0x77dcff);r(4,4,2,2,0xe2faff);break;
    case Mark::Crown:
        r(0,2,2,6,0x573919);r(8,2,2,6,0x573919);r(4,1,2,5,0x573919);
        r(1,4,8,5,0x573919);r(1,3,1,4,gold);r(8,3,1,4,gold);
        r(2,5,6,2,gold);r(4,3,2,3,gold);r(2,7,6,1,0xf3a92d);
        r(4,5,2,1,0xfff8d9);break;
    case Mark::Clock:
        r(2,0,6,10,ink);r(1,1,8,8,ink);r(0,2,10,6,ink);
        r(2,1,6,8,gold);r(1,2,8,6,gold);r(2,2,6,6,light);
        r(4,2,1,4,ink);r(5,5,2,1,0xb32d27);break;
    case Mark::Powered:case Mark::Off:{
        bool on=m==Mark::Powered;
        r(4,0,4,2,ink);r(3,1,4,3,ink);r(2,3,4,3,ink);r(1,4,8,2,ink);
        r(4,6,4,1,ink);r(3,7,4,1,ink);r(3,8,3,1,ink);r(3,9,2,1,ink);
        auto c=on?0xffda38:0x8b939a;
        r(5,1,1,2,c);r(4,2,1,2,c);r(3,4,4,1,c);r(5,5,1,2,c);r(4,7,1,1,c);
        if(!on)for(int i=0;i<8;i++)r(i+1,i+1,2,1,0x803b3a);
        break;
    }
    case Mark::Lock:case Mark::Open:{
        bool closed=m==Mark::Lock;
        r(3,0,4,1,ink);r(2,1,2,4,ink);r(6,1,2,closed?4:2,ink);r(3,1,4,1,ink);
        r(1,4,8,6,ink);r(2,5,6,4,closed?gold:0x69c499);r(2,5,6,1,closed?light:0xbbfad2);
        r(4,6,2,2,ink);r(4,8,1,1,ink);break;
    }
    case Mark::Arrows:arrow(2,true,green);arrow(7,false,0x265779);break;
    case Mark::In:case Mark::Out:
        r(1,8,8,2,ink);r(1,6,1,2,ink);r(8,6,1,2,ink);
        r(4,0,2,7,green);
        for(int i=1;i<=3;i++)r(4-i,m==Mark::In?6-i:i,2+i*2,1,green);
        break;
    case Mark::Pause:r(2,1,2,8,grey);r(6,1,2,8,grey);break;
    case Mark::Wait:r(1,4,2,2,grey);r(4,4,2,2,grey);r(7,4,2,2,grey);break;
    case Mark::Signal:
        for(int i=0;i<3;i++){r(1+3*i,6-3*i,2,3+i*3,0x782627);r(1+3*i,6-3*i,2,2,0xeb4841);}break;
    case Mark::Compare:r(1,2,8,2,ink);r(1,6,8,2,ink);r(2,1,2,4,0xa72628);r(6,5,2,4,0xa72628);break;
    case Mark::Craft:case Mark::Grid:
        r(0,0,10,10,ink);
        for(int i=0;i<9;i++)r(1+3*(i%3),1+3*(i/3),2,2,m==Mark::Craft?gold:0xccd6df);
        break;
    case Mark::Apple:
        r(5,0,1,3,ink);r(6,0,2,2,0x497336);r(1,3,8,5,0x9f6219);r(2,2,2,7,0x9f6219);
        r(6,2,2,7,0x9f6219);r(2,4,6,4,gold);r(2,3,2,2,light);r(6,3,2,2,gold);break;
    default:village::professionIcon(int(m)-int(Mark::Profession),r);break;
    case Mark::Person:
        r(1,0,8,9,ink);r(2,1,6,7,0xcc9367);r(2,3,6,1,0x573e2b);
        r(2,4,2,1,0x19563c);r(6,4,2,1,0x19563c);r(4,5,2,5,0x945636);break;
    case Mark::Location:
        r(2,0,6,7,ink);r(1,1,8,5,ink);r(3,7,4,1,ink);r(4,8,2,2,ink);
        r(3,1,4,5,gold);r(2,2,6,3,gold);r(4,2,2,3,ink);break;
    case Mark::Mob:
        r(1,0,8,8,ink);r(2,1,6,6,0x8bb165);r(2,3,2,2,ink);r(6,3,2,2,ink);r(3,7,4,2,ink);break;
    case Mark::Bee:
        r(2,0,2,3,0xe6ffff);r(6,0,2,3,0xe6ffff);r(0,3,10,5,ink);r(1,2,8,7,ink);
        r(1,4,2,3,gold);r(4,3,2,5,gold);r(7,4,2,3,gold);break;
    case Mark::Honey:case Mark::Flame:
        r(4,0,2,2,0xa14318);r(3,2,4,2,0xa14318);r(2,4,6,5,0xa14318);r(3,9,4,1,0xa14318);
        if(m==Mark::Flame){r(1,3,2,4,0xc84318);r(7,2,2,5,0xc84318);}
        r(3,4,4,4,gold);r(4,3,2,6,gold);r(4,6,2,2,light);break;
    case Mark::Bottle:
        r(3,0,4,2,0x81442e);r(3,2,4,3,ink);r(1,4,8,5,ink);r(2,9,6,1,ink);
        r(4,2,2,3,0xe1f4fb);r(2,5,6,3,0x9942bb);r(3,5,1,2,0xffcdfc);break;
    case Mark::Fuel:
        r(2,1,6,8,ink);r(1,3,8,5,ink);r(3,2,4,1,grey);r(2,4,2,2,grey);break;
    }
}
// The owned strings outlive this draw, including generated position and time.
struct VillageLines {
    std::array<std::string,3> words{};
    Rows rows;
    void add(Mark m,std::string line){
        auto& s=words[rows.count];s=std::move(line);rows.add(m,s);
    }
    explicit VillageLines(village::Info const& r){
        using S=village::State;
        auto job=r.job<std::size(village::jobs)?std::string(village::jobs[r.job]):"职业未知";
        if(r.transforming()){
            auto s=r.state;
            add(Mark::Arrows,s==S::DrownWait || s==S::Drowning?"转化为溺尸":
                s==S::HuskWait || s==S::ToZombie?"转化为僵尸":s==S::Freezing?"转化为流浪者":
                s==S::HoglinTurning?"转化为僵尸疣猪兽":"转化为僵尸猪灵");
            // The bottle and the countdown occupy the same line. The game
            // selects the phase, including a late or missing timer.
            if(village::soaking(s)){
                if(r.seconds || r.estimated){
                    int total=village::duration(s);
                    add(Mark::Bottle,(r.estimated?"浸水约 ":"已浸水 ")+std::to_string(total-r.seconds)+
                        "/"+std::to_string(total)+" 秒");
                }else add(Mark::Bottle,"浸水中");
            }else if(village::waterPhase(s)){
                add(Mark::Clock,r.seconds?(r.estimated?"转化还需约 ":"转化还需 ")+std::to_string(r.seconds)+" 秒":
                    r.estimated?"等待转化确认":"剩余时间未同步");
            }else if(s==S::Freezing){
                add(Mark::Frost,r.seconds?"细雪中冻结，剩余 "+std::to_string(r.seconds)+" 秒":
                    "细雪中冻结，时间未同步");
            }else{
                add(Mark::Mob,r.seconds?"正在僵尸化，剩余 "+std::to_string(r.seconds)+" 秒":
                    "正在僵尸化，时间未同步");
            }
            return;
        }
        if(r.patient()){
            if(r.state==S::Curing){
                add(Mark::Bottle,"已施加虚弱");
                add(Mark::Apple,"已喂金苹果");
                add(Mark::Clock,r.seconds?"净化中  "+machines::ticks(20*r.seconds):"净化中 · 时间未同步");
            }else{
                add(Mark::Bottle,r.state==S::NeedsApple?"已有虚弱效果":"先施加虚弱");
                add(Mark::Apple,"喂普通金苹果");
                add(Mark::Clock,"预计 3:00–5:00");
            }
            return;
        }
        if(r.state==S::Vacant){add(Mark::Open,"无人认领");return;}
        if(r.state==S::Unavailable){add(Mark::Wait,"归属未知");return;}
        auto mark=r.job>=1 && r.job<=13?Mark(int(Mark::Profession)+r.job):Mark::Person;
        add(mark,r.state==S::LastKnown || r.state==S::Unloaded?"村民未加载":
            r.state==S::Linked?"已认领 · "+job:"职业 · "+job);
        if(r.located()){
            std::string pos=r.state==S::LastKnown?"上次位置 ":"";
            add(Mark::Location,pos+"X "+std::to_string(r.x)+"  Y "+std::to_string(r.y)+"  Z "+std::to_string(r.z));
        }
        if(r.rank || r.population || r.site()){
            std::string order=r.rank?"V"+std::to_string(r.rank):"暂无编号";
            if(r.rank==1)order+=" 村长";
            if(r.population)order+=" · 共 "+std::to_string(r.population)+" 人";
            add(r.rank==1?Mark::Crown:Mark::Grid,std::move(order));
        }
    }
    VillageLines(VillageLines const&)=delete;
};
template<class Fill,class Label>
inline void draw(Rows const& text,float x,float y,float width,float k,Fill fill,Label label){
    for(int i=0;i<text.count;i++){
        auto const& line=text.lines[i];
        float top=y+i*stride*k;
        if(i)fill(x+8*k,top-3*k,width-16*k,k,0x939598);
        paint(line.icon,x+8*k,top,k,fill);
        label(x+22*k,top,width-30*k,k,line.text,i?0x292e38u:0x21313bu);
    }
}
}

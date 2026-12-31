#pragma once
#include <array>
#include <chrono>
#include <string>

namespace peek::extra {
inline constexpr auto flowGap=std::chrono::milliseconds(650);
inline constexpr auto resumeDeviceWithin=std::chrono::milliseconds(1250);
inline bool flowInterrupted(Clock::duration elapsed,bool sameDevice){
    return sameDevice?elapsed>=flowGap:elapsed>flowGap;
}
// Across a stall only the signed change in stock is observable. Do not infer
// a push and a pull from changed item kinds, slot order or a cooldown jump.
inline bool countNet(int delta,uint64_t& in,uint64_t& out){
    if(delta>0)in+=delta;
    if(delta<0)out+=-delta;
    return delta!=0;
}
// Aggregate item identity before differencing. A sort or a split is zero flow.
// Retain counts only, never any item object, inventory or nested payload.
struct Production {
    struct Kind {std::string id;int aux=0,count=0;};
    std::array<Kind,maxSlots> last{};
    int used=0,stock=0;
    uint64_t in=0,out=0;
    Clock::time_point begin{},seen{},changed{},observed{};
    bool active=false,eject=false,forward=false,estimated=false;
    void sample(Preview const& p,Clock::time_point now,bool drop,bool sameDevice=false){
        if(p.pendingLoot || p.slots.empty() || p.slots.size()>maxSlots){*this={};return;}
        bool device=drop || p.slots.size()==5;
        if(active && (eject!=drop || now<observed || now-observed>(device?resumeDeviceWithin:flowGap) ||
                     now-changed>std::chrono::seconds(30)))*this={};
        bool gap=active && flowInterrupted(now-observed,sameDevice);
        observed=now; // HUD calls need not coincide with the inventory throttle.
        if(active && now-seen<std::chrono::milliseconds(150)){
            if(!device)return;
            // A small device can reverse direction between two inventory scans.
            // Check its quantity first so an obsolete ETA disappears immediately.
            int quantity=0;
            for(auto const& s:p.slots)quantity+=s.count;
            if(quantity==stock)return;
        }
        std::array<Kind,maxSlots> next{};
        int n=0,total=0;
        for(auto const& s:p.slots)if(s.count){
            int j=0;
            for(;j<n;++j)if(s.aux==next[j].aux && s.id==next[j].id)break;
            if(j==n){next[j]={s.id,s.aux,0};++n;}
            next[j].count+=s.count;total+=s.count;
        }
        if(!active){active=true;begin=changed=now;eject=drop;}
        else if(gap){
            forward=false; // Wait for a fresh movement before predicting an ETA.
            if(sameDevice && countNet(total-stock,in,out)){
                estimated=true;changed=now;
            }
        }else{
            int common=0;
            for(int i=0;i<n;++i)for(int j=0;j<used;++j)
                if(next[i].aux==last[j].aux && next[i].id==last[j].id){
                    common+=std::min(next[i].count,last[j].count);break;
                }
            if(total!=common || stock!=common){
                changed=now;
                forward=eject?total<stock:total>stock;
            }
            in+=total-common;out+=stock-common;
        }
        used=n;stock=total;seen=now;last=std::move(next);
    }
    bool visible()const{return active && (in || out);}
    double elapsed()const{return std::chrono::duration<double>(seen-begin).count();}
    // Net flow includes refills. Do not give an ETA until a stable interval exists.
    int seconds(double fullness)const{
        if(!visible() || !forward || elapsed()<2. || (eject?out<=in:in<=out))return -1;
        if(stock<=0 || (!eject && !(fullness>0 && fullness<1)))return -1;
        double remaining=eject?stock:stock*(1./fullness-1.);
        return int(std::min(999999.,std::ceil(remaining*elapsed()/double(eject?out-in:in-out))));
    }
    std::string summary(double fullness,loc::Lang lang)const{
        auto s="+"+std::to_string(in)+"  −"+std::to_string(out);
        if(estimated){
            constexpr loc::Phrase estimate{"","  (估算)","  (est.)","  (推定)","  (추정)","  (ước tính)"};
            s+=estimate.get(lang);
        }
        auto qty=eject?out:in;
        if(qty && elapsed()>=2.)s+="  ~"+std::to_string(int(qty*60./elapsed()))+"/min";
        int eta=seconds(fullness);
        if(eta>=0)s+="  "+translateSignals(eject?"耗尽约 ":"装满约 ",lang)+std::to_string(eta)+"s";
        return s;
    }
};
}

#pragma once
#include "Preview.h"
#include "Language.h"

namespace peek::device {
// A cooldown restart represents one cycle, even when input and output
// balance. Carts do not send cooldowns, so display only net intake.
struct HopperRate {
    struct Point { Clock::time_point at; int items; };
    std::array<Point,11> samples{};
    int used=0,tenths=-1;
    bool cart=false;
    void push(Clock::time_point now,int items,int limit){
        if(used==limit){
            std::move(samples.begin()+1,samples.begin()+used,samples.begin());
            --used;
        }
        samples[used++]={now,items};
        auto elapsed=std::chrono::duration<double>(now-samples[0].at).count();
        if(elapsed<(cart?.5:.25))return;
        int delta=cart?std::max(0,items-samples[0].items):used-1;
        tenths=int(std::round(delta*10./elapsed));
    }
    void update(Clock::time_point now,bool minecart,int items,int before,int cooldown){
        using namespace std::chrono;
        cart=minecart;
        if(cart){
            // Roughly one second of samples. Repainting the same snapshot
            // must not re-count a pickup or turn the first sighting into one.
            if(!used || now-samples[used-1].at>=milliseconds(100))
                push(now,items,int(samples.size()));
        }else{
            if(!cooldown || (used && now-samples[used-1].at>milliseconds(650))){
                used=0;tenths=-1;
            }
            // Require two observed edges. The opening frame can be at
            // any phase of an existing transfer.
            if(before>=0 && cooldown>before)push(now,items,5);
        }
    }
    // The card is drawn at frame rate, but a reading changes only on a
    // new sample. Avoid rebuilding localized UTF-8 labels while hovering.
    int displayed=-1;
    loc::Lang language{};
    std::string formatted;
    std::string const& label(loc::Lang lang){
        if(tenths==displayed && language==lang)return formatted;
        language=lang;displayed=tenths;
        formatted.clear();
        if(tenths<0)return formatted;
        constexpr loc::Phrase intake{"","净吸收约","Net ~","純増 約","순흡수 약 ","Tăng ~"};
        constexpr loc::Phrase approx{"","约","~","約","약 ","~"};
        constexpr loc::Phrase items{""," 件/秒"," items/s"," 個/秒"," 개/초"," món/s"};
        constexpr loc::Phrase cycles{""," 次/秒"," cycles/s"," 回/秒"," 회/초"," lần/s"};
        formatted=(cart?intake:approx).get(lang);
        formatted+=std::to_string(tenths/10);
        if(tenths%10){formatted+='.';formatted+=char('0'+tenths%10);}
        formatted+=(cart?items:cycles).get(lang);
        return formatted;
    }
};
}

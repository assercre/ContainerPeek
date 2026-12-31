#pragma once
#include "Preview.h"
#include <map>
#include <deque>
#include <sstream>
#include <iomanip>

namespace peek::area {
using namespace std::chrono_literals;
struct Query {
    int serial{};
    Target at;
    int radius{},mask{};
    std::optional<Target> corner{};
    bool standing=false;
    bool operator==(Query const&)const=default;
    static bool fits(Target a,Target b){
        return a.dim==b.dim && std::abs(double(a.x)-b.x)<=8 &&
               std::abs(double(a.z)-b.z)<=8 && std::abs(double(a.y)-b.y)<=4;
    }
    bool validShape()const{return corner?!standing && radius==0 && fits(at,*corner):radius==2 || radius==4;}
    Target low()const{
        return corner?Target{at.dim,std::min(at.x,corner->x),std::min(at.y,corner->y),std::min(at.z,corner->z)}:
                      Target{at.dim,at.x-radius,at.y-2,at.z-radius};
    }
    Target high()const{
        return corner?Target{at.dim,std::max(at.x,corner->x),std::max(at.y,corner->y),std::max(at.z,corner->z)}:
                      Target{at.dim,at.x+radius,at.y+2,at.z+radius};
    }
    std::string size()const{
        auto a=low(),b=high();
        return std::to_string(b.x-a.x+1)+"×"+std::to_string(b.y-a.y+1)+"×"+std::to_string(b.z-a.z+1);
    }
    std::string request()const{
        std::ostringstream out;
        out<<"A "<<serial<<' '<<at.dim<<' '<<at.x<<' '<<at.y<<' '<<at.z<<' '<<radius<<' '<<mask;
        if(standing)out<<" F";
        if(corner)out<<' '<<corner->x<<' '<<corner->y<<' '<<corner->z;
        return out.str();
    }
    static std::optional<Query> parse(std::string_view wire){
        if(!wire.starts_with("A ") || wire.size()>80)return {};
        std::istringstream in{std::string(wire.substr(2))};
        Query q;
        auto& t=q.at;
        if(!(in>>q.serial>>t.dim>>t.x>>t.y>>t.z>>q.radius>>q.mask) ||
           q.serial<=0 || q.mask<1 || q.mask>3 ||
           std::abs(double(t.x))>30000000 || std::abs(double(t.z))>30000000 || std::abs(double(t.y))>4096)return {};
        if(!q.radius){
            Target other{t.dim};
            if(!(in>>other.x>>other.y>>other.z) || std::abs(double(other.x))>30000000 ||
               std::abs(double(other.z))>30000000 || std::abs(double(other.y))>4096)return {};
            q.corner=other;
        }
        if(!in.eof() && q.radius){
            if(in.get()!=' ' || in.get()!='F' || in.peek()!=std::char_traits<char>::eof())return {};
            q.standing=true;
        }
        if(!in.eof() || !q.validShape())return {};
        return q;
    }
    bool contains(double x,double y,double z)const{
        auto a=low(),b=high();
        return x>=a.x && x<b.x+1 && y>=a.y && y<b.y+1 && z>=a.z && z<b.z+1;
    }
};
struct Quantity {
    int stored{},loose{};
    int sum()const{return stored+loose;}
};
struct Sample {
    std::map<std::string,Quantity> items;
    std::map<std::string,int> mobs;
    bool partial=false;
    int population()const{int n=0;for(auto& [_,v]:mobs)n+=v;return n;}
    Quantity totals()const{
        Quantity n;
        for(auto& [_,v]:items){n.stored+=v.stored;n.loose+=v.loose;}
        return n;
    }
    void add(std::string_view id,int n,bool ground){
        std::string key(id);
        if(!validId(id) || n<1 || n>255 || (items.size()>=80 && !items.contains(key))){partial=true;return;}
        auto& v=items[key];
        (ground?v.loose:v.stored)+=n;
    }
    void mob(std::string_view id){
        std::string key(id);
        if(!validId(id) || (mobs.size()>=48 && !mobs.contains(key))){partial=true;return;}
        ++mobs[key];
    }
    std::string pack(int serial)const{
        std::ostringstream out;
        out<<"A "<<serial<<' '<<partial<<' '<<items.size()<<' '<<mobs.size();
        for(auto& [id,v]:items)out<<' '<<id<<' '<<v.stored<<' '<<v.loose;
        for(auto& [id,n]:mobs)out<<' '<<id<<' '<<n;
        return out.str();
    }
    static std::optional<Sample> unpack(std::string_view wire,int serial){
        if(!wire.starts_with("A ") || wire.size()>20000)return {};
        std::istringstream in{std::string(wire.substr(2))};
        Sample s;
        int seq,n,m;
        if(!(in>>seq>>s.partial>>n>>m) || seq!=serial || n<0 || n>80 || m<0 || m>48)return {};
        std::string id;
        for(int i=0;i<n;i++){
            Quantity v;
            if(!(in>>id>>v.stored>>v.loose) || !validId(id) || v.stored<0 || v.stored>1000000 ||
               v.loose<0 || v.loose>200000 || !v.sum() || !s.items.emplace(id,v).second)return {};
        }
        for(int i=0;i<m;i++){
            int count;
            if(!(in>>id>>count) || !validId(id) || count<1 || count>512 || !s.mobs.emplace(id,count).second)return {};
        }
        if(!in.eof())return {};
        return s;
    }
};
// Store only counts. Compare the same fixed volume at both ends of the window.
struct History {
    struct Record {Clock::time_point time;Sample data;};
    std::deque<Record> log;
    // The wire carries aggregate counts. Count only observed positive changes per
    // item type. Merging stacks or moving one into a chest must not inflate totals.
    uint64_t newDrops=0;
    double sampled=0;
    void reset(){log.clear();newDrops=0;sampled=0;}
    static std::string unitSuffix(loc::Lang lang,int unit){
        constexpr loc::Phrase units[]={
            {"","/秒","/s","/秒","/초","/giây"},{"","/分","/min","/分","/분","/phút"},{"","/小时","/h","/時間","/시간","/giờ"}
        };
        return std::string(units[std::clamp(unit,0,2)].get(lang));
    }
    static std::string column(loc::Lang lang,int unit){
        constexpr loc::Phrase net{"","净增","Net","純増","순증","Tăng"};
        return std::string(net.get(lang))+unitSuffix(lang,unit);
    }
    static int factor(int unit){return unit==0?1:unit==2?3600:60;}
    std::string dropLine(loc::Lang lang,int unit)const{
        constexpr loc::Phrase label{"","累计新增掉落","Drops added","累積ドロップ","누적 드롭","Vật rơi tăng"};
        std::ostringstream out;
        out<<label.get(lang)<<"  "<<newDrops<<"  ·  ";
        if(sampled<1 || log.empty() || log.back().data.partial)out<<"…";
        else out<<std::setprecision(2)<<std::fixed<<(double(newDrops)*factor(unit)/sampled);
        out<<unitSuffix(lang,unit);
        return out.str();
    }
    void record(Clock::time_point now,Sample data){
        if(!log.empty()){
            auto gap=now-log.back().time;
            if(gap<Clock::duration::zero())return;
            // A partial packet breaks the baseline even when two queued packets
            // arrive close together. Never bridge a known hole in the survey.
            if(gap>3500ms || log.back().data.partial || data.partial)log.clear();
            else if(gap<400ms)return;
            else{
                auto const& old=log.back().data.items;
                for(auto const& [id,v]:data.items)if(v.loose){
                    auto prev=old.find(id);
                    int delta=v.loose-(prev==old.end()?0:prev->second.loose);
                    if(delta>0)newDrops+=delta;
                }
                sampled+=std::chrono::duration<double>(gap).count();
            }
        }
        while(!log.empty() && now-log.front().time>60s)log.pop_front();
        log.push_back({now,std::move(data)});
    }
    double seconds()const{
        return log.empty()?0:std::chrono::duration<double>(log.back().time-log.front().time).count();
    }
    std::optional<double> rate(std::string const& id,int unit=1)const{
        if(seconds()<2 || log.back().data.partial)return {};
        auto count=[&](Sample const& s){
            if(id.empty())return s.totals().sum();
            auto it=s.items.find(id);
            return it==s.items.end()?0:it->second.sum();
        };
        return (count(log.back().data)-count(log.front().data))*double(factor(unit))/seconds();
    }
    std::string speed(std::string const& id,int unit=1)const{
        auto value=rate(id,unit);
        if(!value)return "…";
        if(!*value)return "0";
        std::ostringstream out;
        out<<std::fixed<<std::showpos<<std::setprecision(unit==0?3:1)<<*value;
        return out.str();
    }
    std::string rateLine(loc::Lang lang,int unit=1,bool stock=true,bool drops=true)const{
        constexpr loc::Phrase combined{"","库存＋掉落","Stored + drops ","在庫＋ドロップ","재고＋드롭 ","Kho + vật rơi "};
        constexpr loc::Phrase inventory{"","库存","Stock ","在庫","재고 ","Kho "};
        constexpr loc::Phrase loose{"","掉落","Drops ","ドロップ","드롭 ","Vật rơi "};
        constexpr loc::Phrase time{"","采样","Sample","計測","측정","Đo"};
        constexpr loc::Phrase pause{"","数据不全 · 测速暂停","Incomplete data · rate paused",
                                   "データ不足 · 計測停止","자료 부족 · 측정 중지","Thiếu dữ liệu · tạm dừng đo"};
        constexpr loc::Phrase start{"","采样中","Sampling","計測中","측정 중","Đang đo"};
        std::ostringstream out;
        out<<(stock?(drops?combined:inventory):loose).get(lang)<<column(lang,unit)<<"  ";
        if(log.empty() || log.back().data.partial)out<<pause.get(lang);
        else if(seconds()<2)out<<start.get(lang)<<"  "<<std::fixed<<std::setprecision(1)<<seconds()<<" / 2 s";
        else out<<speed("",unit)<<"    "<<time.get(lang)<<" "<<std::fixed<<std::setprecision(1)<<seconds()<<" s";
        return out.str();
    }
    std::string_view advice(loc::Lang lang)const{
        constexpr loc::Phrase tip{"","测产时请把产物留在范围内","Keep output inside the area","生産物は範囲内に残す",
                                 "생산물은 범위 안에 보관","Giữ sản phẩm trong khu vực"};
        constexpr loc::Phrase partial{"","检查范围上限、区块和容器","Check limits, chunks and storage","上限、チャンク、容器を確認",
                                     "한도, 청크, 보관함 확인","Kiểm tra giới hạn, vùng và kho"};
        return (!log.empty() && log.back().data.partial?partial:tip).get(lang);
    }
};
}

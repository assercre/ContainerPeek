#include "../src/Presentation.h"
#include <cassert>
#include <iostream>
using namespace peek;
struct Draw {
    Grid frame;
    std::vector<std::string> text;
    int fills=0;
    void check(float x,float y,float w,float h){
        assert(w>0 && h>0 && x+.01f>=frame.x && y+.01f>=frame.y);
        assert(x+w<=frame.x+frame.w+.02f && y+h<=frame.y+frame.h+.02f);
    }
    void box(float x,float y,float w,float h,unsigned){++fills;check(x,y,w,h);}
    void line(float x,float y,float w,float k,std::string const& label,unsigned){check(x,y,w,11*k);text.push_back(label);}
    void flushFill(){}
};
struct Rate {int tenths=0;bool cart=false;};
int main(){
    for(int i=0;i<5;++i){
        auto lang=loc::Lang(i);
        std::vector<std::string> text;
        for(auto raw:{"今日剩余补货未知","已补货 · 今日剩余未知","已补货","暂无补货记录"})
            extra::gear::append(text,{20,raw},lang,{});
        assert(text.size()==3 && text[0]==text[1] && text[0]!=text[2]);
        if(!i)assert(text[0]=="已补货" && text[2]=="暂无补货记录");
    }
    std::cout<<"PASS: five-language resupply states, legacy unknown quota removed\n";
    for(int language=0;language<5;++language){
        Layout l;l.language=loc::Lang(language);l.tools.flags|=extra::bit(21);
        Preview p{forEntity(0,12)};
        p.resident.emplace().job=5;
        p.extra.add(21,"基础报价 · 剩余次数");
        p.extra.add(25,"床 ΔX+1 Y0 Z0 · 1m");
        p.extra.add(22,"村庄中心 2 63 3");
        extra::Dashboard d;int requested=0;
        auto sample=[&](bool remoteOnly){
            d.update(p,l,Clock::now(),false,requested,false,false,{},remoteOnly);
        };
        sample(true);
        assert((d.sections==std::vector<uint8_t>{1,2,3,4}) && d.icons[2]==38);
        auto missing=d.lines[2];
        assert((missing=="补货状态未同步")==!language);
        sample(false);assert((d.sections==std::vector<uint8_t>{1,2,4}));
        p.resident->job=0;sample(true);assert(d.lines.size()==3);
        p.resident->job=5;p.extra.add(20,"已补货");sample(true);
        assert(d.lines.size()==4 && d.lines[2]!=missing);
        l.tools.flip(20);sample(true);assert(d.lines.size()==3);
    }
    std::cout<<"PASS: village summary and work grouped before trades, unsynced status only for eligible local-only views\n";
    int samples=0,allAtOnce=0;
    for(float w:{165.f,320.f,480.f,638.f,920.f})
    for(float h:{100.f,200.f,333.f,540.f})
    for(float scale:{.55f,.8f,1.f,1.5f})
    for(int n:{9,16,24,26,44,127,512}){
        Layout l;l.tools.flags=extra::activeToolMask&~extra::bit(41);
        l.scale=scale;l.showHeader=true;
        Preview p{forEntity(0,300)};
        auto& r=p.resident.emplace();r.rank=1;r.claimed=4;r.population=5;
        p.extra.localDetails=true;
        p.extra.add(22,"村庄中心 3 65 4");p.extra.add(25,"床 ΔX+3 Y0 Z-1 · 3m");
        p.extra.add(25,"工作站 ΔX-2 Y0 Z-1 · 2m");p.extra.add(20,"已补货");
        p.extra.add(21,"基础报价 · 剩余次数");
        for(int i=5;i<n;++i)p.extra.add(21,"emerald ×2 → bread ×3 · "+std::to_string(i));
        Plan plan;plan.build(p,"villager_v2",l);
        auto hp=Health{17,20};
        auto base=cardFor(p,w,h,l,plan,true,hp,1);
        extra::Dashboard d;
        int requested=0,visited=0;
        for(int pg=0;visited<n;++pg){
            requested=pg;d.update(p,l,Clock::now(),false,requested);
            d.fitDetails(w,h,l,base,requested);
            assert(int(d.lines.size())==n && requested==pg && d.page==pg && d.shown()>0);
            auto a=cardFor(p,w,h,l,plan,true,hp,d.rows(),{},0,d.footerWidth);
            extra::placeAboveHud(a,w,h,true);
            auto g=a.frame;assert(g.x>=0 && g.y>=0 && g.x+g.w<=w+.05f && g.y+g.h<=h+.05f);
            assert(g.h>=a.extraHeight && a.extraHeight>0 && a.extraHeight+.01f>=g.k*(8+12*d.rows()));
            Draw out{g};g.h-=a.extraHeight;
            d.footer(out,g,a.extraHeight,g.k,Rate{});
            assert(out.fills>1 && int(out.text.size())==d.shown()+int(n>d.pageSize));
            for(int i=0;i<d.shown();++i)assert(out.text[i]==d.lines[visited+i]);
            visited+=d.shown();++samples;
            if(n==24 && w==638 && h==333 && scale==1){
                assert(pg==0 && d.shown()==24 && d.columns==2 && d.rows()==12);
                std::cout<<"PASS: 24 lines on one villager card, "<<g.w<<" x "<<a.frame.h<<", "<<d.columns<<" columns, "<<d.rows()<<" rows\n";
            }
            if(visited==n && !pg)++allAtOnce;
        }
        assert(visited==n);
        p.extra.lines.resize(2);requested=50;
        d.update(p,l,Clock::now(),false,requested);
        assert(requested==0 && d.columns==1 && d.shown()==2);
        l.tools.flags|=extra::bit(41);d.update(p,l,Clock::now(),false,requested);assert(!d.rows());
    }
    std::cout<<"PASS: 560 viewport, scale and line-count scenarios, "<<samples<<" pages, "<<allAtOnce<<" single-screen, all rows and icons in bounds\n";
}

"""Exercise the production survey panel with both local and packet samples."""
from pathlib import Path
import sys, subprocess
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
build.toolchain()
out=build.BUILD/'area-panel'
out.mkdir(exist_ok=True)
src=build.ROOT/'src'
panel=(src/'AreaPanel.h').read_text('utf8')
code=r"""
#include "AreaLedger.h"
#include "EquipmentLabels.h"
#include "Localize.h"
#include <atomic>
#include <climits>
#include <cassert>
#include <iostream>
#include <mutex>
using namespace peek;
using namespace peek::area;
struct ActorUniqueID{int64_t rawID;};
struct Player{
    int id=4;bool mIsHostingPlayer=true,inRange=true;
    ActorUniqueID getOrCreateUniqueID(){return {id};}
};
struct Level{
    Player& player;
    Player* getPlayer(ActorUniqueID a){return a.rawID==player.id?&player:nullptr;}
    void forEachPlayer(auto fn){fn(player);}
};
namespace peek::area {
    int scans=0;
    bool nearby(Player& p,Target){return p.inRange;}
    Sample collect(Player&,Query){
        ++scans;Sample s;s.mob("minecraft:cow");s.add("minecraft:apple",10,false);return s;
    }
}
namespace peek::script {
    int messages=0;
    std::string last;
    void sendInterest(std::string s){++messages;last=std::move(s);}
}
namespace ui{enum class TextAlignment{Left};}
namespace mce{struct Color{Color(unsigned){}Color(int,int,int,int){}};}
struct HashedString{char const* s;};
struct TextMeasureData{float scale,unused;bool a,b,c;ui::TextAlignment align;};
struct CaretMeasureData{int a;bool b;};
struct Rect{float x,x1,y,y1;};
struct MinecraftUIRenderContext{
    float w=640,h=360;
    std::array<float,4> painted{};
    std::vector<std::string> lines;
    void check(Rect r){assert(0<=r.x && r.x<r.x1 && r.x1<=w && 0<=r.y && r.y<r.y1 && r.y1<=h);}
    void fillRectangle(Rect r,mce::Color,float){check(r);if(!painted[1])painted={r.x,r.x1,r.y,r.y1};}
    void flushImages(mce::Color,float,HashedString){}
    void flushText(int,std::nullopt_t){}
    void drawDebugText(Rect r,std::string const& s,mce::Color,float,ui::TextAlignment,TextMeasureData style,CaretMeasureData){
        check(r);assert(style.scale>0 && style.scale<=1);lines.push_back(s);
    }
};
namespace peek::village {struct Watch {
    static void show(MinecraftUIRenderContext& ui,float,float,std::array<std::string,5> const& lines,int,int,std::array<float,4>* bounds,Layout::Anchor const* = nullptr){
        ui.lines.push_back(lines[0]);
        ui.painted={5,139,72,90};if(bounds)*bounds=ui.painted;
    }
};}
""" + panel[panel.index('namespace peek::area'):] + r"""
int main(){
    Panel survey;Player player;Level level{player};Layout l;MinecraftUIRenderContext ui;
    l.focus.areaMobs=true;l.focus.areaItems=true;
    Target t{0,-16,64,16};
    std::array<float,4> card{};
    auto draw=[&](unsigned paging=0,int offset=0){
        ui.lines.clear();ui.painted={};
        bool used=survey.frame(ui,player,t,"minecraft:chest",l,ui.w,ui.h,Clock::now(),offset,paging,&card);
        assert(card==ui.painted && (card[1]>0)==!ui.lines.empty());
        return used;
    };
    survey.local(level);assert(scans==0);
    assert(!draw());survey.local(level);assert(scans==1);
    assert(!draw(4) && survey.rows.size()==2 && !survey.page);
    survey.receive("?a");assert(survey.history.log.empty());assert(!draw());
    auto id=survey.current->serial;
    assert(Query::parse(script::last)==survey.current);
    Sample s;
    for(int i=0;i<80;++i)s.add("minecraft:thing_"+std::to_string(i),i+1,i%2==0);
    for(int i=0;i<48;++i)s.mob("minecraft:entity_"+std::to_string(i));
    survey.receive(s.pack(id));assert(draw() && survey.rows.size()==128);
    auto fullPage=card;
    auto before=survey.page;
    assert(survey.frame(ui,player,t,"minecraft:chest",l,ui.w,ui.h,Clock::now(),0,4,&card,false));
    assert(before==survey.page && card==fullPage);
    assert(!survey.frame(ui,player,t,"minecraft:chest",l,ui.w,0,Clock::now(),0,4,&card,false));
    assert(!card[1] && before==survey.page && !survey.history.log.empty());
    assert(draw() && card==fullPage);
    assert(draw(2) && card[0]==fullPage[0] && card[3]<fullPage[3]);
    assert(draw(4) && card==fullPage);
    std::cout<<"PASS: survey reservation follows actual waiting, single, full, short and hidden pages\n";
    assert(draw(4) && survey.page==1);
    ui.w=160;assert(!draw(4) && ui.lines.empty() && survey.page==1);
    ui.w=640;ui.h=120;assert(!draw(4) && ui.lines.empty() && survey.page==1);
    ui.h=136;assert(draw() && survey.page==7 && survey.previousPer==1);
    ui.h=360;assert(draw() && survey.page==1);
    assert(draw(2) && survey.page==0);
    std::vector<bool> reached(128);
    for(int i=0;i<19;++i){
        assert(draw(i?4:0));
        for(int j=0;j<128;++j)if(std::find(ui.lines.begin(),ui.lines.end(),survey.rows[j][0])!=ui.lines.end())reached[j]=true;
    }
    assert(std::all_of(reached.begin(),reached.end(),[](bool b){return b;}));
    int layouts=0;
    for(int lang=0;lang<5;++lang){
        l.language=loc::Lang(lang);
        for(float w:{128,196,256,640,1920})for(float h:{114,120,124,136,166,208,353,540,1080})
        for(int offset=0;offset<5;++offset){
            ui.w=w;ui.h=h;bool used=draw(4,offset);
            assert(used==!ui.lines.empty());++layouts;
        }
    }
    ui.w=640;ui.h=360;
    std::cout<<"PASS: "<<layouts<<" survey layouts, 128 accessible rows, no hidden page turns or out-of-viewport draws\n";
    ++player.id;assert(!draw() && id!=survey.current->serial && survey.history.log.empty());
    survey.receive(s.pack(id));assert(survey.history.log.empty());
    l.focus.areaDrops=l.focus.areaItems=false;draw();id=survey.current->serial;
    survey.receive(s.pack(id));assert(survey.history.log.empty());
    s.items.clear();survey.receive(s.pack(id));assert(draw() && survey.rows.size()==48);
    player.inRange=false;
    assert(!draw() && !survey.current && !survey.running && script::last=="A 0");
    int sent=script::messages;
    for(int i=0;i<50000;++i){survey.stop(false,true);survey.local(level);}
    assert(script::messages==sent && scans==1);
    player.inRange=true;l.focus.areaDrops=l.focus.areaItems=true;l.focus.areaMobs=false;
    draw();assert(survey.current && survey.current->serial!=id);
    survey.receive(s.pack(survey.current->serial));assert(survey.history.log.empty());
    Sample apple;apple.add("minecraft:apple",13,false);apple.add("minecraft:apple",3,true);
    survey.receive(apple.pack(survey.current->serial));assert(!draw(4));
    assert(!survey.page && survey.rows[0][1]=="13" && survey.rows[0][2]=="3");
    assert(survey.rateLine.find("0.0 / 2 s")!=std::string::npos);
    for(bool stock:{false,true}){
        l.focus.areaItems=stock;l.focus.areaDrops=!stock;draw();
        assert(survey.history.log.empty());
        survey.receive(apple.pack(survey.current->serial));draw();
        assert(survey.rows[0][1]==(stock?"13":"") && survey.rows[0][2]==(stock?"":"3"));
        assert(survey.history.log.back().data.totals().sum()==(stock?13:3));
    }
    l.focus.areaItems=l.focus.areaDrops=true;
    {
        auto box=[&](){ui.lines.clear();return survey.frame(ui,player,t,"minecraft:chest",l,640,360,Clock::now(),0,0,&card,true,Target{0,-14,65,17});};
        assert(!box() && !survey.current && !ui.lines.empty());
        survey.receive("?a2");assert(!box() && survey.current && survey.current->size()=="3×2×2");
        auto serial=survey.current->serial;
        survey.receive(apple.pack(serial));box();
        assert(survey.history.newDrops==0 && !survey.dropTotals.empty());
        survey.history.log.back().time-=2s;apple.add("minecraft:apple",4,true);
        survey.receive(apple.pack(serial));box();assert(survey.history.newDrops==4);
        for(int unit:{1,0,2}){l.focus.dropUnit=unit;box();assert(survey.history.newDrops==4 && survey.current->serial==serial);}
        auto end=Clock::now();
        auto sent=script::messages;
        for(int tick=0;tick<120*60;++tick)survey.maintain(end+std::chrono::milliseconds(tick*1000/60));
        assert(survey.history.newDrops==4 && survey.current->serial==serial && script::messages-sent>=118 && script::messages-sent<=121);
        survey.resetStats();assert(survey.current && survey.history.newDrops==0 && survey.history.log.empty());
        survey.receive(apple.pack(serial));box();assert(survey.history.log.empty() && survey.current->serial!=serial);
        survey.receive(apple.pack(survey.current->serial));box();
        assert(survey.history.log.size()==1 && !survey.history.newDrops && survey.current->size()=="3×2×2");
    }
    survey.stop(true);assert(!survey.offered && !survey.running);
    std::array<std::string_view,5> rim{"请对准漏斗上沿","Aim at the hopper’s top rim","ホッパーの上縁を狙ってください","호퍼의 위쪽 테두리를 조준하세요","Nhắm vào mép trên của phễu"};
    for(int lang=0;lang<5;++lang){
        Panel test;l.language=loc::Lang(lang);
        auto when=Clock::now();
        auto check=[&](auto elapsed,std::string_view block,std::string_view expected){
            ui.lines.clear();
            assert(!test.frame(ui,player,t,block,l,640,360,when+elapsed,0,0));
            assert(ui.lines.size()==1 && ui.lines[0]==expected);
        };
        check(0ms,"minecraft:hopper",loc::text("正在统计",l.language));
        check(3s,"minecraft:hopper",loc::text("等待世界数据或配套服务端",l.language));
        test.stop(true);
        test.receive("?a");
        when+=4s;
        check(0ms,"minecraft:hopper",loc::text("正在统计",l.language));
        check(2999ms,"minecraft:hopper",loc::text("正在统计",l.language));
        check(3s,"minecraft:hopper",rim[lang]);
        check(3s,"hopper",rim[lang]);
        for(auto other:{"minecraft:chest","minecraft:hopper_minecart","custom:hopper"})
            check(3s,other,loc::text("请重新对准统计中心",l.language));
        test.receive(apple.pack(test.current->serial));
        assert(!test.history.log.empty());
        ui.lines.clear();
        assert(!test.frame(ui,player,t,"minecraft:hopper",l,640,360,when+5s,0,0));
        auto action=loc::text("请重新对准统计中心",l.language);
        assert(ui.lines.size()==1 && ui.lines[0].ends_with(action) && ui.lines[0].size()>action.size());
        if(!lang)assert(ui.lines[0].find("数据中断 · 测速暂停")!=std::string::npos);
    }
    std::cout<<"PASS: first hopper survey timeout in five languages, offline, non-hopper and stale sample fallbacks\n";
    std::cout<<"PASS: viewer and data-source changes, item/mob masks, stale packets, one release and 50000 idle passes\n";
    {
        Panel test;Layout opts;opts.focus.areaItems=opts.focus.areaDrops=true;opts.focus.areaMobs=false;
        opts.dropFilter.all=false;opts.dropFilter.set("wheat",true);
        test.receive("?a2");
        auto run=[&]{test.frame(ui,player,t,"minecraft:chest",opts,640,360,Clock::now(),0,0);};
        run();auto serial=test.current->serial;Sample raw;
        raw.items["minecraft:wheat"]={12,3};raw.items["bone"]={9,4};raw.items["iron_ingot"]={0,8};
        test.receive(raw.pack(serial));run();
        auto totals=test.history.log.back().data.totals();
        assert(totals.stored==21 && totals.loose==3 && test.rows.size()==2);
        test.history.log.back().time-=1s; // next scheduled sample, outside the packet debounce interval
        raw.items["minecraft:wheat"].loose=8;raw.items["bone"].loose=30;
        test.receive(raw.pack(serial));assert(test.history.newDrops==5);
        opts.dropFilter.set("bone",true);run();assert(test.current->serial==serial && test.history.log.empty());
        test.receive(raw.pack(serial));run();
        assert(test.history.log.back().data.totals().loose==38 && test.history.newDrops==0);
    }
    History stream;
    auto start=Clock::now();std::string key="minecraft:apple";
    for(int sec=0;sec<=7200;++sec){
        Sample value;
        value.items[key]={500+sec-(sec%100),sec%100};
        stream.record(start+1s*sec,std::move(value));
        if(sec>=2)assert(stream.rate(key)==60. && stream.rate("")==60.);
        assert(stream.log.size()<=61);
    }
    stream.record(start+7201s,{{},{},true});assert(!stream.rate(""));
    std::cout<<"PASS: 7201 samples over two simulated hours, +60/min with internal transfers, partial reset\n";
}
"""
(out/'panel.cpp').write_text(code,encoding='utf8')
subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/O2','/utf-8','/I'+str(src),'panel.cpp','/Fe:panel.exe'],cwd=out,check=True)
subprocess.run([str(out/'panel.exe')],cwd=out,check=True)

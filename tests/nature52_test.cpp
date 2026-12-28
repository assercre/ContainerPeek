#define PEEK_NATURE_TEST
#include "../src/ExtraNature.h"
#include "../src/NatureLabels.h"
#include "../src/ExtraWire.h"
#include <cassert>
#include <iostream>
using namespace peek::extra;
using namespace peek::extra::natural;
using namespace std::chrono_literals;
namespace {
struct Item {
    std::string id;
    std::string const& get()const{return id;}
};
struct Offer {
    int mTier=1,mMaxUses=12,mUses=3;
    Item mBuyA{"emerald ×3"},mBuyB{},mSell{"book"};
};
struct Duration {int mValue;};
struct Effect {unsigned mId;Duration const* mDuration;int mAmplifier;};
void mergedEntity(){
    using peek::ExtraData;
    ExtraData host;
    host.signal=7;
    host.mark(22,12,80,45,centreOnChiefBed);
    for(int i=0;i<23;++i)host.add(21,"offer "+std::to_string(i));
    host.add(27,"server effect");
    ExtraData local;local.localDetails=true;
    local.mark(22,0,0,0,centreTint);local.signal=15;
    local.add(21,"client offer");
    local.add(26,"food 1");local.add(26,"food 2");
    local.add(27,"client effect");
    local.add(28,"weapon");local.add(28,"helmet");
    local.add(29,"drops");local.add(30,"other");
    auto view=host;
    assert(view.supplement(local));
    assert(view.lines.size()==29 && view.localDetails);
    assert(view.marks==host.marks && view.signal==7);
    assert(std::equal(host.lines.begin(),host.lines.end(),view.lines.begin()));
    assert(view.lines[24].text=="food 1" && view.lines[25].text=="food 2");
    assert(view.lines[26].text=="weapon" && view.lines[27].text=="helmet" && view.lines[28].text=="drops");
    auto saved=view;
    assert(!view.supplement(local) && !view.supplement(view) && view==saved);
    assert(!host.localDetails && host.lines.size()==24);
    ExtraData unrelated;unrelated.add(22,"village");unrelated.add(27,"time");
    assert(!host.supplement(unrelated) && !host.localDetails);
    std::string encoded;
    assert(peek::wire52::writeExtra(encoded,host));
    assert(!peek::wire52::writeExtra(encoded,view));
    std::cout<<"PASS: server offers and village marks retained, only absent local groups appended\n";
}
void detailedLists(){
    using peek::ExtraData;
    auto name=[](std::string const& s){return s;};
    std::vector<Offer> offers(128);
    for(size_t i=0;i<offers.size();++i)offers[i].mSell.id="book_"+std::to_string(i);
    offers[0].mTier=2; // locked, excluded even with a full list
    offers[1].mBuyB.id="book";
    offers[9].mUses=12;
    ExtraData local;local.localDetails=true;
    for(int i=0;i<12;++i)local.add(23,"村民");
    tradeRows(local,1,bit(20)|bit(21),offers,name);
    assert(local.lines.size()==12+1+127+1);
    assert(local.lines[12].text=="基础报价 · 剩余次数");
    assert(local.lines[13].text=="emerald ×3 + book → book_1 · 9");
    assert(local.lines[21].text=="emerald ×3 → book_9 · 0");
    assert(local.lines[139].text=="emerald ×3 → book_127 · 9");
    assert(local.lines.back().text=="售罄 1/127");
    Duration zero{0},lasting{-1},shortLived{21};
    std::vector<Effect> effects{{0,&lasting,0},{1,&zero,0}};
    for(unsigned i=1;i<=38;++i)effects.push_back({i,&shortLived,1});
    effects.push_back({99,&lasting,2});
    effectRows(local,effects);
    assert(local.lines.size()==141+39);
    assert(local.lines[141].text=="速度 2 · 2 s");
    assert(local.lines.back().text=="Effect 99 3 · ∞");
    local.add(28,"主手 diamond_sword");
    assert(local.lines.back().id==28);
    std::string packet;
    assert(!peek::wire52::writeExtra(packet,local));
    ExtraData wire;
    tradeRows(wire,1,bit(21),offers,name);
    assert(wire.lines.size()==24 && wire.lines.front().text.ends_with(" · 局部"));
    assert(wire.lines.back().text=="emerald ×3 → book_23 · 9");
    assert(peek::wire52::writeExtra(packet,wire));
    peek::wire52::Reader reader{packet};
    ExtraData decoded;
    assert(peek::wire52::readExtra(reader,decoded) && reader.b.empty() && decoded==wire);
    ExtraData summary;
    tradeRows(summary,1,bit(20),offers,[](std::string const&){assert(false);return std::string{};});
    assert(summary.lines.size()==1 && summary.lines[0].text=="售罄 1/127");
    ExtraData locked;
    tradeRows(locked,0,bit(21),offers,name);
    assert(locked.lines.size()==1 && locked.lines[0].text=="暂无现成交易");
    ExtraData many;many.localDetails=true;
    offers.resize(scanLimit+1);
    tradeRows(many,1,bit(21),offers,name);
    assert(many.lines.size()==512 && many.lines.front().text=="基础报价 · 剩余次数 · 局部");
    assert(many.lines.back().text=="emerald ×3 → book · 9");
    ExtraData longLine;longLine.localDetails=true;
    offers[1].mBuyA.id=std::string(100,'a');
    offers[1].mBuyB.id=std::string(100,'b');
    tradeRows(longLine,1,bit(21),offers,name);
    assert(longLine.lines[1].text.size()>140 && longLine.lines[1].text.ends_with("book_1 · 9"));
    std::cout<<"PASS: 127 offers, 39 effects, local 512-line limit, wire 24-line round trip\n";
}
}
int main(){
    mergedEntity();
    detailedLists();
    assert(centerCoordinate(6.5f)=="6.5" && centerCoordinate(-.5f)=="-0.5");
    assert(centerCoordinate(-18.f)=="-18" && centerCoordinate(-2.5f)=="-2.5");
    assert(stock(-1,0,12,1)==-1 && stock(0,1,12,1)==-1 && stock(2,0,0,0)==-1 && stock(2,1,12,-1)==-1);
    assert(stock(0,0,12,9)==3 && stock(2,1,4,4)==0 && stock(2,1,4,8)==0);
    assert(where(3,0,-4)=="ΔX+3 Y0 Z-4 · 5m");
    assert(where(-3,4,12)=="ΔX-3 Y+4 Z+12 · 13m");
    Survey s;
    for(int i=0;i<81;++i)s.count(i%8,7);
    s.count(3,0);s.count(-1,7);s.count(9,7);
    assert(s.total==81 && s.ready==10);
    assert(s.source()=="附近未见水");
    s.partial=true;assert(s.source()=="水源未知");
    s.water=1;assert(s.source()=="附近有水");
    s.water=2;assert(s.source()=="附近有水源");
    assert(fresh(100,91,499ms) && !fresh(90,91,100ms) && !fresh(100,90,100ms) && !fresh(100,91,500ms));
    auto generation=natureGeneration.load();
    clearNatureCaches();
    assert(natureGeneration.load()==generation+1);
    using peek::loc::Lang;
    peek::ExtraData restock;
    restockRow(restock,std::nullopt,false);
    assert(restock.lines.empty());
    restockRow(restock,std::nullopt,true);
    restockRow(restock,false,true);
    restockRow(restock,true,false);
    assert(restock.lines[0].text=="补货记录不可用" && restock.lines[1].text=="暂无补货记录" &&
           restock.lines[2].text=="已补货");
    std::vector<Offer> capped(50);
    capped.back().mUses=12;
    tradeRows(restock,1,bit(20)|bit(21),capped,[](auto const& s){return s;});
    assert(restock.lines.size()==24 && restock.lines.back().text=="售罄 1/50");
    assert(translateNature("上次工作 3 s",Lang::Chinese)=="上次工作 3 秒前");
    assert(translateNature("上次工作 3 s",Lang::English)=="Last worked 3 s ago");
    assert(translateNature("已绑定工作站 · 工作时间未知",Lang::English)=="Workstation linked");
    for(auto const& phrase:naturePhrases)for(int i=0;i<5;++i){
        auto lang=Lang(i);
        assert(!phrase.get(lang).empty() && translateNature(phrase.zh,lang)==phrase.get(lang));
    }
    assert(translateNature(s.report(),Lang::English)=="Same level 9×9 Mature 10/81 · Partial");
    assert(translateNature("主手 diamond_sword ×4",Lang::Japanese)=="メインハンド diamond_sword ×4");
    std::cout<<"nature52 passed\n";
}

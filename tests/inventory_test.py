"""Run the standalone HUD / inventory tooltip code with a small recording UI."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

hud=Path('src/Hud.h').read_text(encoding='utf8')
desc=Path('src/ItemDisplay.h').read_text(encoding='utf8')
inv=Path('src/InventoryHover.h').read_text(encoding='utf8')
code=r"""
#include "InventoryHover.h"
#include "Localize.h"
#include "PackStyle.h"
#include "Presentation.h"
#include "ChestHandoff.h"
#include "AnimalPreview.h"
#include "WaterClock.h"
#include <sstream>
#include <memory>
#include <utility>
#include <atomic>
#include <cassert>
#include <iostream>
#include <fstream>
struct Level {};
struct Text {std::string mUnredactedString;std::optional<std::string> mRedactedString;};
struct ItemStack {
    inline static int builds=0,tooltipRequests=0;
    std::string model;
    bool mItem=false, mShowPickUp=true,mWasPickedUp=true;
    std::chrono::steady_clock::time_point mPickupTime{};
    peek::Slot metadata;
    static ItemStack EMPTY_ITEM(){return {};}
    void reinit(auto const& block,int n){
        model=block.getTypeName()+"@"+std::to_string(block.getData());
        mItem=block.getTypeName()!="pack:unrenderable";
    }
    void reinit(std::string_view name,int n,int aux){++builds;model=name;mItem=true;}
    std::string getHoverName()const{return model=="minecraft:splash_potion"?"喷溅型迅捷药水":model;}
    int getMaxStackSize() const{return 64;}
    bool isNull() const{return !mItem;}
    Text getFormattedHovertext(Level&,bool) const {
        ++tooltipRequests;
        std::string label=metadata.title.empty()?"潜影盒":metadata.title;
        if(!metadata.contents.empty())label+="\n石头 x64\n还有 5 个...";
        return {label+"\n"+metadata.lore,{}};
    }
};
struct Lang{
    int getCurrentLanguage(){return 1;}
    std::string get(std::string,int){return "存储";}
};
Lang& getI18n(){static Lang i;return i;}
struct RectangleArea {float x,x1,y,y1;};
struct HashedString {std::string name;};
namespace mce{struct Color{unsigned rgb{};Color(unsigned c):rgb(c){} Color(float,float,float,float){}};}
namespace ui{enum class TextAlignment{Left,Right,Center};}
struct TextMeasureData{float a,b;bool c,d,e;ui::TextAlignment f;};
struct CaretMeasureData{int a;bool b;};
namespace Core {using PathView=std::string_view;}
struct ResourceLocation {std::string_view path;};
struct Block {
    std::string id;
    std::string const& getTypeName()const{return id;}
    unsigned data=0;
    unsigned getData()const{return data;}
    int coatId=-1;
    int getVariant()const{return coatId;}
    std::string buildDescriptionName()const{return id;}
};
using Actor=Block;
struct Client {
    int getMinecraftGame_DEPRECATED(){return 0;}
    Client& getResourcePackManager(){return *this;}
    bool load(ResourceLocation const& path,std::string& out) {
        out=R"({"chest_background":{"texture":"textures/ui/test_chest"},"slot_background":{"texture":"textures/ui/test_slot"}})";
        return true;
    }
};
using IClientInstance=Client;
struct MinecraftUIRenderContext {
    int mScreenContext=0;
    Client mClient;
    std::vector<std::string> lines;
    RectangleArea tip{},panelBounds{},clipBounds{};
    bool saved=false,clipped=false;
    int restores=0;
    void saveCurrentClippingRectangle(){assert(!saved);saved=true;}
    void setClippingRectangle(RectangleArea r){assert(saved);clipBounds=r;clipped=true;}
    void restoreSavedClippingRectangle(){assert(saved && clipped);saved=clipped=false;++restores;}
    int fills=0,slots=0;
    unsigned tint=0; std::string panelPath;
    std::vector<std::string> glyphs;
    bool heartLoaded=true,joined=false;
    RectangleArea heart{};
    std::vector<RectangleArea> areas;
    std::vector<RectangleArea> solids;
    std::vector<unsigned> colors;
    void fillRectangle(RectangleArea rect,mce::Color c,float){colors.push_back(c.rgb);if(++fills==1)tip=rect;solids.push_back(rect);}
    void flushImages(auto,float,auto){}
    void flushText(float,auto){}
    void drawDebugText(RectangleArea a,std::string s,auto,float,auto,auto,auto){lines.push_back(s);areas.push_back(a);}
};
struct Stamp {std::string id;float x,y,alpha,scale;};
std::vector<Stamp> stamps;
struct Renderer {
    void renderGuiItemNew(auto&,ItemStack const& m,int frame,float x,float y,bool foil,float alpha,float,float scale,int) {
        assert(frame==0 && !m.mWasPickedUp && !m.mShowPickUp);
        if(!foil)stamps.push_back({m.model,x,y,alpha,scale});
    }
};
struct BaseActorRenderContext {Renderer mItemRenderer;BaseActorRenderContext(int,auto&,int){}};
namespace peek{
struct Vanilla {
    MinecraftUIRenderContext& ui;
    Vanilla(MinecraftUIRenderContext& u,float):ui(u){}
    void theme(Style const* s,unsigned c,unsigned cellColor=0){ui.tint=c;ui.panelPath=s?s->panel:"";}
    bool glyph(std::string_view path,float x,float y,float w,float h){
        ui.glyphs.emplace_back(path);
        if(path=="textures/ui/heart"){ui.heart={x,x+w,y,y+h};return ui.heartLoaded;}
        return true;
    }
    bool panel(Grid const& g){
        assert(!ui.clipped);
        ui.panelBounds={g.x,g.x+g.w,g.y,g.y+g.h};
        return true;
    }
    bool gauges(Grid const&,Furnace){return true;}
    bool slots(Grid const&,int n,bool,bool joined=false){ui.slots=n;ui.joined=joined;return true;}
};
void restoreDisplay(ItemStack& i,Slot const& s){i.metadata=s;}
"""
code+=desc[desc.index("inline std::vector<std::string> splitLines"):desc.index("// Only local")]
code+=desc[desc.index("struct HoverText {"):]
code+=hud[hud.index("namespace peek {"):]
# Exercise the actual SDK-facing reader with observed 26.60 component fields.
reader=Path('src/ReadMob.h').read_text(encoding='utf8')
code+=r"""
namespace peek::probe {
enum class ActorType { Mob };
enum class ActorFlags { Converting, Shaking };
struct TransformationComponent {int mDelayTicks;};
struct TimerComponent {
    int mTime;uint64_t mTimeStamp;int mStartTime,mMinTime,mMaxTime;
    bool mHasExecuted=false,mLooping=false,mRandomInterval=true;
};
struct Actor {
    std::string name;
    bool alive=true,loaded=true,mob=true,player=false,converting=false,shaking=false,underwater=false;
    int hp=15,maxHp=20;
    uint64_t tickID=107;
    std::optional<TimerComponent> timer;
    std::optional<TransformationComponent> delay;
    auto const& getTypeName()const{return name;}
    bool isAlive()const{return alive;}
    bool isInWorld()const{return loaded;}
    bool hasType(ActorType)const{return mob;}
    bool isPlayer()const{return player;}
    bool isImmersedInWater()const{return underwater;}
    bool getStatusFlag(ActorFlags f)const{return f==ActorFlags::Converting?converting:shaking;}
    int getHealth()const{return hp;}
    int getMaxHealth()const{return maxHp;}
    Actor& getEntityContext(){return *this;}
    Actor& getLevel(){return *this;}
    Actor& getCurrentTick(){return *this;}
    template<class T>auto tryGetComponent(){
        if constexpr(std::is_same_v<T,TimerComponent>)return timer;
        else {static_assert(std::is_same_v<T,TransformationComponent>);return delay;}
    }
};
"""
code+=reader[reader.index("namespace peek {")+len("namespace peek {"):]
code+=r"""
int main() {
    using namespace peek;
    using namespace peek::inventoryTip;
    Hover h;
    h.enter(10,"inventory_items",2);assert(h.matches(10));
    h.enter(10,"inventory_items",6);h.leave(10,"inventory_items",2);
    assert(h.index==6 && h.matches(10) && !h.matches(11));
    h.leave(10,"inventory_items",6);assert(!h.matches(10));
    h.enter(11,"container_items",0);assert(h.matches(11));
    assert(!previewable("minecraft:bundle") && !previewable("minecraft:stone"));
    assert(previewable("minecraft:undyed_shulker_box") && previewable("minecraft:purple_shulker_box"));
    Level level;
    {
        using namespace peek::device;
        // Rasterize the actual emitted marks to catch clipped pixels, empty
        // drawings, and accidentally identical states (including open/locked).
        std::vector<std::array<unsigned,100>> art;
        for(int i=0;i<=int(Mark::Craft);++i){
            std::array<unsigned,100> pixels{};
            paint(Mark(i),0,0,1,[&](int x,int y,int w,int h,unsigned rgb){
                assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=10 && y+h<=10);
                for(int j=y;j<y+h;++j)for(int k=x;k<x+w;++k)pixels[j*10+k]=rgb;
            });
            assert(std::count(pixels.begin(),pixels.end(),0u)<100);
            assert(std::find(art.begin(),art.end(),pixels)==art.end());
            art.push_back(pixels);
        }
        const std::string delays[]={"延迟 ","Delay ","遅延 ","지연 ","Độ trễ "};
        const std::string power[][2]={{"未通电","已通电"},{"Unpowered","Powered"},{"通電なし","通電中"},
                                      {"전원 꺼짐","전원 켜짐"},{"Mất điện","Có điện"}};
        const std::string locks[][2]={{"未锁定","已锁定"},{"Unlocked","Locked"},{"ロックなし","ロック中"},
                                      {"잠금 해제","잠김"},{"Không khóa","Đã khóa"}};
        Hud rig;
        int transportCases=0;
        for(int i=0;i<5;++i)for(bool header:{false,true})for(float w:{160.f,480.f})
        for(float scale:{.35f,.75f,1.5f})for(int on:{0,1}){
            float h=w*.62f;
            Layout l;l.language=loc::Lang(i);l.scale=scale;l.showHeader=header;
            for(int kind=0;kind<3;++kind){
                bool cart=kind==2;
                Preview src{cart?forEntity(0,107):Target{0,7,65,0}};
                src.machine=cart?machines::hopperCart(on):machines::rail(kind==0,on,8);
                if(cart){src.slots.resize(5);src.slots[2]={"minecraft:stone",12};}
                Block block{src.machine.icon};
                auto p=decode(encode(src,true,true,true),true);assert(p);
                Plan plan;plan.build(*p,block.id,l);
                auto card=cardFor(*p,w,h,l,plan);auto g=card.frame;
                MinecraftUIRenderContext c;stamps.clear();
                rig.draw(c,*p,l,w,h,card.content,{},level,cart?nullptr:&block,cart?&block:nullptr,true,
                     nullptr,nullptr,{},false,&card,&plan);
                assert(card.standalone==!cart && card.details && (p->slots.size()==(cart?5:0)));
                auto it=std::find(c.lines.begin(),c.lines.end(),cart?locks[i][on]:power[i][on]);
                assert(it!=c.lines.end());
                if(header)assert(c.lines.front()==loc::word(src.machine.title,l.language));
                if(!cart)assert(c.lines.back()==loc::text(on?"信号 8/15":"信号 0/15",l.language));
                assert(g.x>=1.99f && g.y>=1.99f && g.x+g.w<=w-1.99f && g.y+g.h<=h-1.99f);
                ++transportCases;
            }
            for(std::string_view id:{"reeds","bamboo","kelp"})for(int height:{1,2,13,27,384}){
                Preview column{{0,1,64,3}};
                column.info=columnStatus(id,[&](int dy)->std::string_view{
                    if(dy<0)return "sand";
                    if(dy<height)return id;
                    return id=="kelp" && height==13?"water":"air";
                },[](int,auto){return 4;},[](int){return false;});
                assert(column.info && column.info->columnHeight==height);
                Block stalk{"minecraft:"+std::string(id)};
                auto frame=panelFor(column,w,h,l);MinecraftUIRenderContext ui;
                rig.draw(ui,column,l,w,h,frame,{},level,&stalk,nullptr,true);
                std::string n=std::to_string(height);
                const std::string labels[]={"高度 "+n+" 格",n+(height==1?" block tall":" blocks tall"),"高さ "+n+" ブロック","높이 "+n+"블록","Cao "+n+" khối"};
                auto it=std::find(ui.lines.begin(),ui.lines.end(),labels[i]);assert(it!=ui.lines.end());
                auto b=ui.areas[it-ui.lines.begin()];
                assert(b.x>=frame.x && b.x1<frame.x+frame.w && b.y>=frame.y && b.y1<=frame.y+frame.h);
                if(header){
                    assert(b.x>ui.areas.front().x1 && b.y1<=frame.y+frame.head+.01f);
                }else assert(b.y>=frame.y+26*frame.k);
                auto has=[&](std::string line){return std::find(ui.lines.begin(),ui.lines.end(),line)!=ui.lines.end();};
                if(id=="reeds" && height==2)assert(has(loc::text("下一节",l.language)) && has("4 / 15"));
                if(id=="kelp" && height!=13)assert(has(loc::text("已到水面",l.language)) && has("25 / 25"));
                if(id=="kelp" && height==13)assert(has("4 / 25"));
                if(id=="bamboo" && height==13)assert(has("13 / 16"));
            }
            Preview plant{{0,1,64,3}};
            plant.info=BlockInfo{InfoKind::Plant,7,7,uint8_t(PlantStage::Pumpkin),614};
            Block stem{"minecraft:pumpkin_stem"};
            auto g=panelFor(plant,w,h,l);MinecraftUIRenderContext c;
            rig.draw(c,plant,l,w,h,g,{},level,&stem,nullptr,true);
            auto it=std::find(c.lines.begin(),c.lines.end(),loc::text("估算还需 10 分钟",l.language));
            assert(it!=c.lines.end() && std::find(c.lines.begin(),c.lines.end(),loc::text("等待结果",l.language))!=c.lines.end());
            auto area=c.areas[it-c.lines.begin()];
            assert(area.y>g.y+g.head+26*g.k && area.y1<g.y+g.h);
            if(i==1)assert(*it=="Est. wait 10 min");
        }
        std::cout<<"PASS: "<<transportCases<<" transport HUD layouts and translated pumpkin estimate bounds\n";
        int cases=0;
        for(int i=0;i<5;++i)for(int delay=0;delay<4;++delay)for(int on:{0,1})for(int lock:{-1,0,1})
        for(float scale:{.35f,.72f,1.f,1.5f})for(bool header:{false,true})for(float w:{160.f,640.f}){
            float h=w*.55f;
            Block block{on?"minecraft:powered_repeater":"minecraft:unpowered_repeater"};
            Layout l;l.language=loc::Lang(i);l.scale=scale;l.showHeader=header;
            Preview src{{0,7,65,0}};src.machine=machines::repeater(delay,on,lock);
            auto p=decode(encode(src,true,true,true),true);assert(p && p->machine==src.machine);
            auto r=rows(p->machine);
            assert(r.count==(lock<0?2:3) && r.lines[0].icon==Mark::Clock);
            assert(r.lines[1].icon==(on?Mark::Powered:Mark::Off));
            if(lock>=0)assert(r.lines[2].icon==(lock?Mark::Lock:Mark::Open));
            Plan plan;plan.build(*p,block.id,l);
            auto card=cardFor(*p,w,h,l,plan);auto g=card.frame;
            MinecraftUIRenderContext c;stamps.clear();
            rig.draw(c,*p,l,w,h,card.content,{},level,&block,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
            assert(card.standalone && card.details && c.lines.size()==header+r.count);
            assert(c.lines[header]==delays[i]+std::to_string(delay+1)+" / 4");
            assert(c.lines[header+1]==power[i][on]);
            if(lock>=0)assert(c.lines[header+2]==locks[i][lock]);
            assert(g.x>=1.99f && g.y>=1.99f && g.x+g.w<=w-1.99f && g.y+g.h<=h-1.99f);
            auto k=g.k;
            for(int j=0;j<r.count;++j){
                auto b=c.areas[header+j];auto top=card.detailTop+stride*j*k;
                assert(std::abs(b.x-g.x-22*k)<.01f && b.x1<=g.x+g.w-8*k+.01f);
                assert(b.y>=top-.01f && b.y1<=g.y+g.h-4*k+.01f);
                if(j)assert(c.areas[header+j-1].y1<=b.y+.01f);
                assert(std::any_of(c.solids.begin(),c.solids.end(),[&](RectangleArea s){
                    return s.x>=g.x+8*k-.01f && s.x1<=b.x-3*k+.01f && s.y>=top-.01f && s.y1<=top+10*k+.01f;
                }));
            }
            ++cases;
        }
        std::cout<<"PASS: "<<art.size()<<" distinct 10x10 status marks, "<<cases<<" repeater layouts, power and lock on separate rows, unknown lock hidden\n";
    }
    {
        using namespace peek::device;
        using namespace std::chrono;
        auto hopper=[](int x,int n,int lock,int cool,int move){
            Preview p{{0,x,180,0},false,std::vector<Slot>(5)};
            if(n)p.slots[0]={"minecraft:stone",uint8_t(n)};
            p.machine=machines::hopper(lock,cool,move);
            return p;
        };
        auto at=[](int ms){return Clock::time_point{}+milliseconds(ms);};
        HopperMotion history;
        auto a=hopper(0,12,0,2,0),b=hopper(0,11,0,4,0),other=hopper(3,5,0,4,0);
        assert(history.sample(a,at(0))==Flow::Unknown);
        assert(history.sample(b,at(100))==Flow::Sending);
        assert(history.sample(other,at(150))==Flow::Unknown);
        assert(history.sample(a,at(200))==Flow::Unknown);
        assert(history.sample(b,at(300))==Flow::Sending);
        assert(history.sample(b,at(840))==Flow::Unknown);
        assert(history.sample(a,at(850))==Flow::Receiving);
        assert(history.sample(b,at(880),true)==Flow::Unknown);
        assert(history.sample(a,at(900))==Flow::Unknown);
        assert(history.sample(b,at(1800))==Flow::Unknown);
        auto missing=hopper(0,12,0,-1,-1);
        assert(history.sample(missing,at(2000))==Flow::Unknown && rows(missing.machine).count==1);
        Block block{"minecraft:hopper"};
        const std::string sends[]={"正在传出","Sending items","搬出中","내보내는 중","Đang chuyển ra"};
        const std::string gets[]={"正在收取","Receiving items","搬入中","받는 중","Đang nhận"};
        const std::string activity[]={"传输中","Transferring","転送中","전송 중","Đang chuyển"};
        const std::string pause[]={"暂停传输","Transfer paused","転送停止中","전송 일시 중지","Tạm dừng chuyển"};
        const std::string idle[]={"待机中","Idle","待機中","대기 중","Đang chờ"};
        int cases=0;
        for(int i=0;i<5;++i)for(int mode:{0,1,2})for(float scale:{.35f,.75f,1.5f})for(bool header:{false,true})for(bool meter:{false,true}){
            Hud rig;
            Layout l;l.language=loc::Lang(i);l.scale=scale;l.showHeader=header;l.capacity=meter;l.viewMode=mode;
            auto check=[&](Preview const& p,std::string const& expected,bool pinned=false,bool past=false){
                auto packet=decode(encode(p,true,true,true),true);assert(packet && packet->machine==p.machine);
                Plan plan;plan.build(*packet,block.id,l);
                auto card=cardFor(*packet,206,102,l,plan);
                MinecraftUIRenderContext c;stamps.clear();
                rig.draw(c,*packet,l,206,102,card.content,{},level,&block,nullptr,true,nullptr,nullptr,{},past,&card,&plan,pinned);
                auto it=std::find(c.lines.begin(),c.lines.end(),expected);
                assert(it!=c.lines.end() && it!=c.lines.begin());
                auto index=it-c.lines.begin();
                assert(c.areas[index-1].y1<=c.areas[index].y+.01f && c.areas[index].y1<=card.meterTop+.01f);
                for(auto const& s:c.lines)assert(s.find("刻")==s.npos && s.find("传输 0")==s.npos && s.find("Transfer 0")==s.npos);
                ++cases;
            };
            check(a,activity[i]);check(b,sends[i]);check(a,gets[i]);
            check(other,activity[i]);check(hopper(3,6,1,2,0),pause[i]);check(hopper(3,5,0,0,0),idle[i]);
            check(a,activity[i],true);check(b,activity[i],false,true);
        }
        std::cout<<"PASS: "<<cases<<" hopper HUD frames, transfer/readiness, lock, disabled history, quantity transitions, stale direction and target isolation\n";
        // Optional local BDS recording. Keep CI portable when the file is absent.
        for(int step:{1,2}){
            std::ifstream data("hopper-samples.log");
            if(!data)break;
            std::array<HopperMotion,4> states{};
            int tick,x,n,lock,cool,move,speed;
            int reads=0,sending=0,receiving=0,balanced=0,paused=0,waiting=0;
            while(data>>tick>>x>>n>>lock>>cool>>move>>speed){
                if(tick%step)continue;
                assert(x%3==0 && x>=0 && x<=9);
                auto p=hopper(x,n,lock,std::max(0,cool),std::max(0,move));
                auto packet=decode(encode(p,true,true,true),true);assert(packet);
                auto flow=states[x/3].sample(*packet,at(tick*50));
                auto lines=rows(packet->machine,flow);assert(lines.count==2);
                auto line=lines.lines[1];++reads;
                if(lock){assert(line.icon==Mark::Pause && line.text=="暂停传输");++paused;}
                else if(cool<=0){assert(line.icon==Mark::Wait && line.text=="待机");++waiting;}
                else if(x==0){assert(line.icon==Mark::Out && line.text=="正在传出");++sending;}
                else if(x==3){assert(line.icon==Mark::In && line.text=="正在收取");++receiving;}
                else if(x==6){
                    if(flow==Flow::Receiving)assert(line.icon==Mark::In);
                    else {assert(line.icon==Mark::Arrows && line.text=="传输中");++balanced;}
                }else assert(false);
            }
            assert(data.eof() && sending && receiving && balanced && paused && waiting);
            std::cout<<"PASS: BDS step "<<step<<", "<<reads<<" snapshots: outbound "<<sending<<", inbound "<<receiving
                     <<", balanced "<<balanced<<", locked "<<paused<<", idle "<<waiting<<", initial fill "
                     <<reads-sending-receiving-balanced-paused-waiting<<"\n";
        }
    }
    Slot src{"minecraft:undyed_shulker_box",1};
    std::string golem="minecraft:waxed_oxidized_copper_golem_statue";
    const std::string ids[]={"minecraft:chiseled_quartz_block",golem,"minecraft:resin_block","minecraft:cooked_chicken",
        "minecraft:nether_brick",golem,"minecraft:oak_trapdoor","minecraft:netherite_scrap","minecraft:hopper","minecraft:honey_block"};
    for(int i=0;i<10;++i)
        src.contents.push_back({uint8_t(i),ids[i],uint8_t(i==3?1:i==6||i==8?63:64)});
    src.title="仓库";src.lore="保留这行 x64";
    auto original=src;
    ItemStack item;item.metadata=src;
    auto tip=describe(&item,src,level,true);
    assert(tip.rows.size()==4 && tip.rows[0]=="仓库" && tip.rows[1]=="§9存储" &&
        tip.rows[2]==src.lore && tip.rows[3]=="§8"+src.id);
    assert(src==original && item.metadata==original);
    assert(describe(&item,src,level,false).rows[1]=="石头 x64");
    Hud hud;
    {
        Hud preview;
        Block chest{"minecraft:chest"};
        Layout l;l.scale=.75f;
        Preview live{{},false,std::vector<Slot>(54)};
        live.slots[7]=src;
        live.slots[19]=src;live.slots[19].contents.clear();
        auto shot=std::make_shared<Preview const>(live);
        int width=740;
        auto inspect=[&](int slot){
            auto g=panelFor(*shot,float(width),360,l);
            auto cell=slotCell(g,std::max(slot,0),false);
            std::optional<Pointer> mouse;
            if(slot>=0)mouse=Pointer{cell.x+5,cell.y+5};
            stamps.clear();MinecraftUIRenderContext ui;
            unsigned f=preview.draw(ui,*shot,l,float(width),360,g,mouse,level,&chest,nullptr,true,&shot);
            assert(bool(f&2)==(slot>=0));
            if(slot>=0)assert(ui.slots==27 && ui.joined);
            return ui;
        };
        {
            auto pending=live;pending.slots[7].deferred=true;pending.slots[7].contents.clear();
            auto waiting=std::make_shared<Preview const>(pending);
            auto g=panelFor(*waiting,float(width),360,l);
            auto cell=slotCell(g,7,false);
            MinecraftUIRenderContext ui;
            auto mask=preview.draw(ui,*waiting,l,float(width),360,g,Pointer{cell.x+5,cell.y+5},level,&chest,nullptr,true,&waiting);
            assert(preview.demand.slot==7 && !(mask&2));
            preview.clear();assert(preview.demand.slot==DetailRead::outer);
        }
        auto first=inspect(7);
        assert(preview.demand.slot==7);
        assert(stamps.size()>=12);
        int builds=ItemStack::builds,texts=ItemStack::tooltipRequests;
        for(int i=0;i<1440;++i){
            auto ctx=inspect(7);
            assert(ctx.lines==first.lines);
            assert(stamps[stamps.size()-9].id==golem && stamps[stamps.size()-5].id==golem);
        }
        assert(ItemStack::builds==builds && ItemStack::tooltipRequests==texts);
        // Same address inside a new immutable snapshot must never be assumed.
        live.slots[7].contents[1].count=17;
        shot=std::make_shared<Preview const>(live);
        auto updated=inspect(7);
        assert(std::count(updated.lines.begin(),updated.lines.end(),"17")==1);
        assert(std::count(updated.lines.begin(),updated.lines.end(),"64")==6);
        live.slots[7].contents.erase(live.slots[7].contents.begin()+5);
        shot=std::make_shared<Preview const>(live);
        auto less=inspect(7);
        auto countGolems=[&](){return std::count_if(stamps.begin(),stamps.end(),[&](auto const& s){return s.id==golem;});};
        assert(countGolems()==1);
        // No fake clock advancement between draws: a different box, blank slot
        // or the outside must clear the previous nested contents in this frame.
        inspect(19);assert(!countGolems());
        inspect(7);assert(countGolems()==1);
        auto g=panelFor(*shot,float(width),360,l);
        auto move=[&](Pointer point){
            stamps.clear();MinecraftUIRenderContext ui;
            return preview.draw(ui,*shot,l,float(width),360,g,point,level,&chest,nullptr,true,&shot);
        };
        auto empty=slotCell(g,6,false);
        assert(!(move({empty.x+5,empty.y+5})&2) && !countGolems());
        inspect(7);assert(!(move({1,1})&2) && !countGolems());
        inspect(7);
        auto firstChild=*std::find_if(stamps.begin(),stamps.end(),[&](auto const& s){return s.id==golem;});
        assert((move({firstChild.x+4,firstChild.y+4})&2) && countGolems()==1);
        assert(!(move({1,1})&2) && !countGolems());
        width=320;inspect(7);
        for(auto const& s:stamps)assert(s.x>=0 && s.x<width);
        inspect(-1);inspect(19);assert(!countGolems());
        inspect(-1);inspect(7);assert(countGolems()==1);
        inspect(-1);assert(!countGolems() && preview.demand.slot==DetailRead::outer);
        std::cout<<"PASS: 1440 stable Alt frames without rebuilds, live counts, slot removal, resize, switching boxes, release\n";
    }
    for(float w:{200.f,320.f,641.f,1130.f}) for(float height:{96.f,343.f,500.f}) {
        for(Pointer p:{Pointer{1,1},Pointer{w-2,height-2},Pointer{w*.5f,height*.5f}}) {
            MinecraftUIRenderContext ctx;
            stamps.clear();
            auto flags=hud.inventory(ctx,src,level,w,height,p);
            assert((flags&2) && ctx.slots==27 && stamps.size()==10 && !ctx.joined);
            assert(ctx.tip.x>=1 && ctx.tip.x1<=w && ctx.tip.y>=1 && ctx.tip.y1<=height);
            assert(stamps[1].id==golem && stamps[5].id==golem && stamps[9].y>stamps[0].y);
            assert(std::count(ctx.lines.begin(),ctx.lines.end(),"64")==7);
            assert(std::count(ctx.lines.begin(),ctx.lines.end(),"63")==2);
            assert(ctx.lines.size()==13 && ctx.lines[3]=="§8"+src.id);
        }
    }
    MinecraftUIRenderContext ctx;
    stamps.clear();src.contents.clear();
    hud.inventory(ctx,src,level,641,343,{120,75});
    assert(ctx.slots==27 && stamps.empty());
    for (auto info:{cauldron(4,"water",14,1,false,0),beaconInfo(4,3,3),BlockInfo{InfoKind::Compost,8}}) {
        Preview v{{},false,{}};
        v.info=info;
        if(info.beacon()) v.slots={{"minecraft:emerald",1}};
        Block block{info.beacon()?"minecraft:beacon":info.potion()?"minecraft:cauldron":"minecraft:composter"};
        for(float w:{224.f,641.f})for(float height:{132.f,343.f})for(bool head:{false,true}) {
            Layout l;l.showHeader=head;auto g=panelFor(v,w,height,l);
            MinecraftUIRenderContext c;
            stamps.clear();
            auto f=hud.draw(c,v,l,w,height,g,initialPointer(g),level,&block,nullptr,true);
            auto has=[&](std::string sub){return std::any_of(c.lines.begin(),c.lines.end(),[&](auto const& v){return v.find(sub)!=v.npos;});};
            if(info.beacon()) {
                assert(has("急迫 II") && has("主效果已增强") && (f&1));
                assert(c.glyphs.size()==1 && c.glyphs[0]=="textures/ui/haste_effect");
            }
            else if(info.potion())assert(has("喷溅型迅捷药水") && has("4 / 6") && (f&1));
            else assert(has("骨粉可收取") && has("8 / 8") && !(f&1));
        }
    }
    Block note{"minecraft:noteblock"};
    for (auto support:{"橡木木板","金块","minecraft:air"}) {
        stamps.clear();
        Block below{support};
        Preview music{{},false,{}};
        music.info=BlockInfo{InfoKind::Note,6,4};
        MinecraftUIRenderContext c;
        auto g=panelFor(music,320,160,Layout{});
        hud.draw(c,music,Layout{},320,160,g,{},level,&note,nullptr,true,nullptr,&below);
        auto contains=[&](std::string s){return std::find(c.lines.begin(),c.lines.end(),s)!=c.lines.end();};
        assert(contains("C  6/24") && contains("贝斯"));
        assert(contains(below.id=="minecraft:air"?"空气":support));
        assert(c.glyphs.empty() && !c.slots);
        assert(stamps.size()==(below.id=="minecraft:air"?1u:2u));
        if(stamps.size()==2)assert(stamps[1].id==below.id+"@0");
    }
    // Reuse the same HUD to catch stale item renderers, especially when the
    // block type is shared by variants and itemless blocks follow a solid one.
    Layout compact;compact.showHeader=false;compact.scale=.75f;
    Preview music{{},false,{}};
    auto drawMusic=[&](Block* base,unsigned instrument,std::string expected){
        stamps.clear();
        music.info=BlockInfo{InfoKind::Note,3,uint8_t(instrument)};
        auto g=panelFor(music,320,160,compact);
        MinecraftUIRenderContext c;
        hud.draw(c,music,compact,320,160,g,{},level,&note,nullptr,true,nullptr,base);
        auto has=[&](std::string s){return std::find(c.lines.begin(),c.lines.end(),s)!=c.lines.end();};
        assert(c.fills>=art::instrument(instrument).count && has(instrumentName(instrument)) && !has("?"));
        if(expected.empty()){assert(stamps.empty());return;}
        auto cell=supportCell(g);
        assert(stamps.size()==1 && stamps.front().id==expected);
        assert(std::abs(stamps.front().x-cell.x)<.01f && std::abs(stamps.front().y-cell.y)<.01f);
    };
    Block support{"minecraft:planks",0};
    drawMusic(&support,4,"minecraft:planks@0");
    support.data=3;drawMusic(&support,4,"minecraft:planks@3");
    drawMusic(nullptr,0,"");
    for(auto id:{"minecraft:air","minecraft:water","minecraft:lava","pack:unrenderable"}){
        Block empty{id};
        drawMusic(&support,4,"minecraft:planks@3");
        drawMusic(&empty,0,"");
    }
    hud.resetPack();hud.clear();
    for(unsigned i=0;i<27;++i)drawMusic(&support,i,"minecraft:planks@3");
    std::cout<<"PASS: 27 note HUD sprites, support item and variant, scaled position, missing support and itemless fallback\n";
    for(bool header:{false,true}){
        Layout l;l.showHeader=header;
        Block crop{"minecraft:carrots"};
        Preview planted{{},false,{}};
        for(int stage:{0,3,7}){
            planted.info=plantStatus(crop.id,[&](auto){return stage;});
            auto g=panelFor(planted,320,160,l);
            MinecraftUIRenderContext c;
            stamps.clear();
            hud.draw(c,planted,l,320,160,g,{},level,&crop,nullptr,true);
            auto has=[&](std::string s){return std::find(c.lines.begin(),c.lines.end(),s)!=c.lines.end();};
            assert(has("胡萝卜")==header && has(stage==7?"已成熟":"生长中"));
            assert(has(std::to_string(100*stage/7)+"%") && has(std::to_string(stage)+" / 7"));
            assert(stamps.size()==unsigned(header) && (!header || stamps.front().id=="minecraft:carrot"));
        }
        Actor cow{"minecraft:cow"};
        Preview young{forEntity(1,19),false,{}};
        for(auto status:{animalStage(true,-1199),animalStage(true,-760,true),animalStage(true),animalStage(false)}){
            young.info=status;
            auto g=panelFor(young,320,160,l);
            MinecraftUIRenderContext c;
            stamps.clear();
            hud.draw(c,young,l,320,160,g,{},level,nullptr,&cow,true);
            auto expected=ageLabel(status);
            assert(c.lines.size()==1+unsigned(header) && c.lines.back()==expected && !c.slots);
            assert(stamps.size()==unsigned(header) && (!header || (c.lines.front()=="牛" && stamps.front().id=="minecraft:cow_spawn_egg")));
            assert(status.color || c.lines.back().find(':')==std::string::npos);
        }
    }
    {
        Actor cow{"minecraft:cow"};
        int cases=0;
        for(bool header:{false,true}) for(bool loaded:{false,true})for(float scale:{.35f,.75f,1.5f})
        for(int lang=0;lang<5;++lang)for(int state=0;state<6;++state){
            Layout l;l.showHeader=header;l.scale=scale;l.language=loc::Lang(lang);l.machineDetails=state!=5;
            Preview p{forEntity(1,19),false,{}};
            p.info=animalStage(state==4,-200);
            if(state!=3 && state!=4)machines::breed(p.machine,state==2?100:0,state==1?300:0,6000);
            auto packet=decode(encode(p,true,true,true),true);assert(packet && *packet==p);
            Plan plan;plan.build(p,"cow",l);
            auto card=cardFor(p,320,160,l,plan);
            MinecraftUIRenderContext c;c.heartLoaded=loaded;
            hud.draw(c,*packet,l,320,160,card.content,{},level,nullptr,&cow,true,nullptr,nullptr,{},false,&card,&plan);
            assert(c.lines.size()==(header?2u:1u));
            auto expected=state==0 || state==5?std::string("可繁殖"):state==1?std::string("不可繁殖 · 冷却 0:15"):
                          state==2?std::string("求偶剩余 5 秒"):state==4?ageLabel(*p.info):std::string("繁殖状态未同步");
            bool ready=state==0 || state==5;
            assert((std::count(c.glyphs.begin(),c.glyphs.end(),"textures/ui/heart")==1)==ready);
            assert(c.lines.back()==loc::text(expected,l.language));
            assert(c.fills>=3 && !c.slots && card.frame.w<=144.01f*card.frame.k);
            assert(!card.details && std::abs(card.frame.h-card.frame.head-24*card.frame.k)<.01f);
            auto label=c.areas.back();
            assert(label.y1<=card.frame.y+card.frame.h-4*card.frame.k+.01f);
            if(ready){
                auto r=c.heart;
                assert(r.x1<label.x && r.x>=card.frame.x && r.y>=card.frame.y);
                assert(r.y1<=card.frame.y+card.frame.h && label.x1<=card.frame.x+card.frame.w+.01f);
                assert(loaded || c.fills>=10);
            }
            ++cases;
        }
        std::cout<<"PASS: "<<cases<<" animal HUD checks, merged stage, juvenile timers, heart and fallback, breeding cooldown, unknown data, five languages\n";
    }
    {
        int frames=0;
        auto start=Clock::now();
        for(bool header:{false,true})for(float scale:{.35f,.75f,1.5f})for(int speed:{0,1,2}){
            Layout l;l.showProgress=true;l.machineDetails=true;l.showHeader=header;l.scale=scale;l.transition=speed;
            auto t=forEntity(0,703);
            livestock::Arrival gate;
            for(int ms:{0,12,25,49})assert(gate.wait(t,start+std::chrono::milliseconds(ms),false));
            assert(!gate.wait({},start+std::chrono::milliseconds(50),false));
            Preview p{t};p.info=animalStage(false);p.health=Health{4,4};
            machines::breed(p.machine,0,0,6000);
            auto diet=extra::breeding::lookup("minecraft:chicken");
            extra::breeding::hints(p.extra,diet,false,true);
            Actor a{"minecraft:chicken"};Hud rig;Plan plan;plan.build(p,a.id,l);PanelMotion m;int page=0;
            float last=0;auto elapsed=[](int n){return std::chrono::milliseconds(n);};
            for(int i=0;i<18;++i){
                auto now=start+elapsed(50+12*i);
                rig.dashboard.update(p,l,now,false,page,false,false,extra::gear::State{false,false,true,diet});
                assert(rig.dashboard.rows()==1 && rig.dashboard.lines.size()==1);
                auto card=cardFor(p,320,160,l,plan,true,p.health,rig.dashboard.rows());
                m.move(card,speed,320,160,now,t,{},Meter::Breed,false);
                assert(!card.backdrop && card.entryScale>=last);
                last=card.entryScale;
                MinecraftUIRenderContext c;
                rig.draw(c,p,l,320,160,card.content,{},level,nullptr,&a,true,nullptr,nullptr,p.info,false,&card,&plan);
                std::string text;
                for(size_t j=0;j<c.lines.size();++j){
                    auto rect=c.areas[j];
                    assert(rect.y>=card.frame.y-.05f && rect.y1<=card.frame.y+card.frame.h+.05f);
                    text+=c.lines[j];
                }
                assert(text.find("已成年")==text.npos);
                for(auto item:{"可繁殖","繁殖食物  种子"})
                    assert(text.find(item)!=text.npos);
                assert(text.find("PgUp")==text.npos);
                ++frames;
            }
            assert(last==1.f);
            // Miss the first packet, then receive the timer. No resizing,
            // false heart, pagination, or dimmed food during this handoff.
            auto real=cardFor(p,320,160,l,plan,true,p.health,rig.dashboard.rows());
            auto late=p;late.machine={};late.extra={};
            rig.dashboard.update(late,l,start+elapsed(300),false,page,false,false,
                extra::gear::State{false,false,true,diet});
            auto provisional=cardFor(late,320,160,l,plan,true,p.health,rig.dashboard.rows());
            assert(provisional.animalAge && PanelMotion::equal(provisional.frame,real.frame));
            assert(provisional.healthTop==real.healthTop && provisional.detailTop==real.detailTop);
            MinecraftUIRenderContext waiting;
            rig.draw(waiting,late,l,320,160,provisional.content,{},level,nullptr,&a,true,nullptr,nullptr,p.info,false,&provisional,&plan);
            assert(std::find(waiting.lines.begin(),waiting.lines.end(),"繁殖状态未同步")!=waiting.lines.end());
            assert(std::find(waiting.lines.begin(),waiting.lines.end(),"可繁殖")==waiting.lines.end());
            assert(gate.wait(t,start+elapsed(400),true));
            assert(!gate.wait(t,start+elapsed(546),true));
            assert(!gate.wait(t,start+elapsed(700),true));
            assert(gate.wait(forEntity(1,703),start+elapsed(701),false));
        }
        std::cout<<"PASS: "<<frames<<" complete animal entry frames, no clipped food rows, single zoom, bounded fallback\n";
    }
    {
        int checked=0;int page=0;
        for(bool hp:{false,true})for(bool header:{false,true})for(int lang=0;lang<5;++lang)
        for(auto id:{"llama","horse","donkey","mule","wolf"})for(int mode=0;mode<5;++mode){
            Layout l;l.showProgress=true;l.machineDetails=true;l.showHeader=header;l.language=loc::Lang(lang);
            Hud rig;Actor a{std::string("minecraft:")+id};
            Preview p{forEntity(0,830)};auto diet=extra::breeding::lookup(a.id);
            bool cargo=a.id=="minecraft:donkey" || a.id=="minecraft:mule";
            bool tame=mode>1;
            bool juvenile=mode==0;
            auto age=animalStage(juvenile,-2740);
            if(cargo){
                p.slots.resize(16);p.localAge=age;
                p.slots[0]={"minecraft:saddle",1};p.slots[15]={"minecraft:apple",5};
            }else p.info=age;
            bool full=a.id!="minecraft:wolf" || mode!=2;
            if(tame && full && diet)machines::breed(p.machine,0,mode==4?1200:0,6000);
            auto state=extra::gear::State{false,tame,full,diet};
            rig.dashboard.update(p,l,Clock::now(),false,page,false,false,state);
            Plan plan;plan.build(p,a.id,l);
            auto frame=cardFor(p,400,240,l,plan,true,hp?std::optional<Health>{{10,19}}:std::nullopt,rig.dashboard.rows(),age);
            MinecraftUIRenderContext c;stamps.clear();
            rig.draw(c,p,l,400,240,frame.content,{},level,nullptr,&a,true,nullptr,nullptr,age,false,&frame,&plan);
            auto expected=juvenile?ageLabel(age):!diet || !full?std::string("不可繁殖"):!tame?std::string("未驯服"):
                mode==4?std::string("不可繁殖 · 冷却 1:00"):std::string("可繁殖");
            auto row=unsigned(header)+unsigned(cargo); // stack count in cargo slot 15 precedes the status
            if(c.lines.size()<=row || c.lines[row]!=loc::text(expected,l.language)){
                std::cerr<<"Unexpected lifecycle for "<<a.id<<" mode "<<mode<<" hp "<<hp<<" header "<<header<<" lang "<<lang<<" want "<<loc::text(expected,l.language)<<" got "; for(auto &s:c.lines)std::cerr<<'['<<s<<']';std::cerr<<"\n";
            }
            assert(c.lines.size()>row && c.lines[row]==loc::text(expected,l.language));
            assert((std::count(c.lines.begin(),c.lines.end(),"10 / 19")==1)==hp);
            auto nextRow=hp?frame.healthTop:frame.frame.y+frame.frame.h-frame.extraHeight;
            assert(c.areas[row].y1<=nextRow+.01f);
            if(!lang && diet && !tame){
                assert(std::count(c.lines.begin(),c.lines.end(),"驯服后才能繁殖")==1);
                if(a.id=="minecraft:llama")assert(c.lines.back()=="繁殖食物  干草块");
            }
            for(auto const& text:c.lines)assert(text.find("已成年")==text.npos);
            if(cargo){
                assert(c.slots==16 && frame.content.saddleChest);
                auto saddle=slotCell(frame.content,0,false),last=slotCell(frame.content,15,false);
                assert(stamps.size()==(header?3u:2u) && stamps[header].id=="minecraft:saddle" && stamps.back().id=="minecraft:apple");
                assert(stamps[header].x<saddle.x+saddle.size && stamps.back().x>=last.x);
                assert(last.y+last.size<c.areas[row].y);
            }
            ++checked;
        }
        std::cout<<"PASS: "<<checked<<" one-row lifecycle HUDs, health on/off, llama taming, donkey and mule inventory split\n";
    }
    // A carrying animal keeps the original grid and a single title, even
    // when the progress layer is switched off while looking at its cargo.
    Actor donkey{"minecraft:donkey"};
    Preview cargo{forEntity(1,23),false,{{"minecraft:apple",1},{},{}}};
    for(bool progress:{true,false}){
        Layout l;l.showProgress=progress;
        auto g=panelFor(cargo,320,160,l);
        MinecraftUIRenderContext c;
        stamps.clear();
        hud.draw(c,cargo,l,320,160,g,{},level,nullptr,&donkey,true,nullptr,nullptr,animalStage(true,-600));
        assert(stamps.size()==2 && stamps.back().id=="minecraft:apple" && c.slots==3);
        assert(c.lines.size()==1 && c.lines.front().find("驴")!=std::string::npos);
        assert((c.lines.front().find("0:30")!=std::string::npos)==progress);
    }
    {
        Layout l;
        MinecraftUIRenderContext c;
        auto g=panelFor(cargo,320,160,l);
        hud.draw(c,cargo,l,320,160,g,{},level,nullptr,&donkey,true,nullptr,nullptr,animalStage(false));
        assert(c.lines.front()=="驴");
    }
    std::cout<<"PASS: plant icons and growth stages, animal header, paused and unknown timers, adult transition, cargo preservation\n";
    {
        Block box{"minecraft:chest"};
        Preview test{{0,4,72,11},false,std::vector<Slot>(54)};
        test.mate=Target{0,5,72,11};
        for(int i=0;i<16;++i)test.slots[i]=Slot{"minecraft:stone",64};
        {
            Hud live;
            Layout l;
            Preview boxData=test;boxData.slots[0].count=32;
            auto now=Clock::now();int page=0;
            auto draw=[&](int dt,bool hover){
                MinecraftUIRenderContext ui;Plan pl;pl.build(boxData,box.id,l);
                live.dashboard.update(boxData,l,now+std::chrono::milliseconds(dt),false,page);
                auto c=cardFor(boxData,600,300,l,pl,true,{},live.dashboard.rows());
                auto a=slotCell(c.content,0,false);std::optional<Pointer> cur;
                if(hover)cur=Pointer{a.x+a.size*.5f,a.y+a.size*.5f};
                live.draw(ui,boxData,l,600,300,c.content,cur,level,&box,nullptr,true,nullptr,nullptr,{},false,&c,&pl);
                return ui;
            };
            auto first=draw(0,true);
            assert(std::count(first.colors.begin(),first.colors.end(),0xffde79)==0);
            assert(std::find(first.lines.begin(),first.lines.end(),"还可放 2464")!=first.lines.end());
            int builds=ItemStack::builds;
            boxData.slots[0].count=64;boxData.slots[1].count=48;
            auto changed=draw(110,false);
            assert(ItemStack::builds==builds);
            for(auto s:{"+32","-16"})assert(std::find(changed.lines.begin(),changed.lines.end(),s)!=changed.lines.end());
            auto steady=draw(990,false);
            assert(std::find(steady.lines.begin(),steady.lines.end(),"+32")==steady.lines.end());
            for(auto& s:boxData.slots)s={"minecraft:stone",64};
            auto full=draw(2000,false);
            assert(std::any_of(full.lines.begin(),full.lines.end(),[](auto& s){return s.find("已装满")!=std::string::npos;}));
            for(auto& s:boxData.slots)s.count=32;
            for(int percent:{50,51,90,100}){
                l.tools.fullPercent=percent;
                auto half=draw(2200+percent,false);
                assert(std::any_of(half.lines.begin(),half.lines.end(),[](auto& s){return s.find("即将装满")!=std::string::npos;})==(percent==50));
            }
            for(auto& s:boxData.slots)s.count=64;
            auto atMax=draw(2400,false);
            assert(std::any_of(atMax.lines.begin(),atMax.lines.end(),[](auto& s){return s.find("已装满")!=std::string::npos;}));
            boxData.extra.add(8,"出口 → 东");
            auto details=draw(2900,false);
            assert(std::find(details.lines.begin(),details.lines.end(),"出口 → 东")!=details.lines.end());
            l.tools.flags|=extra::bit(41);
            auto reduced=draw(3000,false);
            assert(std::find(reduced.lines.begin(),reduced.lines.end(),"出口 → 东")==reduced.lines.end());
            std::cout<<"PASS: no search tint, room, delta, fade-out, full warning, footer, compact mode, unchanged renderer build count\n";
        }
        test.slots[28]=Slot{"minecraft:stone",1};test.slots[28].title="sample";
        test.slots[31]=Slot{"minecraft:diamond_pickaxe",1};test.slots[31].maxStack=1;
        test.slots[32]=Slot{"minecraft:diamond_pickaxe",1};test.slots[32].maxStack=1;
        {
            auto m=StackMatches::find(test,0);
            assert(m.mask==65535 && m.count==1024 && !StackMatches::find(test,28).mask);
            assert(!StackMatches::find(test,31).mask && !StackMatches::find(test,53).mask);
            assert(!StackMatches::find(test,-1).mask && !StackMatches::find(test,54).mask);
            auto unique=test;
            for(auto& s:unique.slots)s=Slot{"minecraft:shulker_box",1};
            assert(!StackMatches::find(unique,0).mask);
            for(auto& s:unique.slots)s=Slot{"minecraft:stone",64};
            unique.slots[0].aux=1;
            assert(!StackMatches::find(unique,0).mask && StackMatches::find(unique,53).count==3392);
            unique.slots[0].aux=0;unique.slots[0].foil=true;
            assert(!StackMatches::find(unique,0).mask);
            unique.slots[0].foil=false;unique.slots[0].deferred=true;
            assert(!StackMatches::find(unique,0).mask);
            unique.slots[0].deferred=false;assert(StackMatches::find(unique,53).count==3456);
            auto copy=std::make_shared<Preview const>(test);
            Hud picker;
            std::string const words[]={"合计 1024","Total 1024","合計 1024","합계 1024","Tổng 1024"};
            std::string const past[]={"32 秒前查看","Seen 32s ago","32秒前の記録","32초 전 기록","Đã xem 32 giây trước"};
            for(int lang=0;lang<5;++lang)for(int mode:{0,1,2})for(bool capacity:{true,false})for(bool matches:{true,false}){
                Layout layout;layout.language=loc::Lang(lang);layout.viewMode=mode;
                layout.capacity=capacity;layout.highlightMatches=matches;layout.showHeader=true;
                Plan pl;pl.build(*copy,box.id,layout);
                auto c=cardFor(*copy,640,360,layout,pl);c.historySeconds=32;
                auto cell=mode?c.entry(0):slotCell(c.content,0,false);
                auto hover=Pointer{cell.x+cell.size*.5f,cell.y+cell.size*.5f};
                for(bool active:{true,false}){
                    MinecraftUIRenderContext ctx;
                    picker.draw(ctx,*copy,layout,640,360,c.content,active?std::optional<Pointer>{hover}:std::nullopt,
                                level,&box,nullptr,true,&copy,nullptr,{},true,&c,&pl);
                    assert(std::any_of(ctx.lines.begin(),ctx.lines.end(),[&](auto& line){return line.find(past[lang])!=std::string::npos;}));
                    assert(c.meter==capacity);
                    bool enabled=matches && active && mode!=2;
                    assert((std::find(ctx.lines.begin(),ctx.lines.end(),words[lang])!=ctx.lines.end())==enabled);
                    assert(std::count(ctx.colors.begin(),ctx.colors.end(),0xf5d98b)==(enabled?15:0));
                    assert(lastSeenLabel(59,layout.language)!=lastSeenLabel(60,layout.language));
                    ctx.lines.clear();c.recordingView=true;c.recordingSeconds=3723;
                    picker.draw(ctx,*copy,layout,640,360,c.content,{},level,&box,nullptr,true,&copy,nullptr,{},true,&c,&pl,false,true);
                    assert(std::any_of(ctx.lines.begin(),ctx.lines.end(),[&](auto& line){
                        return line.find("01:02:03")!=std::string::npos && line.find(past[lang])!=std::string::npos;
                    }));
                    ctx.lines.clear();c.recordingView=false;c.syncedInventory=true;
                    picker.draw(ctx,*copy,layout,640,360,c.content,{},level,&box,nullptr,true,&copy,nullptr,{},false,&c,&pl);
                    if(!lang)assert(std::any_of(ctx.lines.begin(),ctx.lines.end(),[](auto& line){return line.find("实时")!=std::string::npos;}));
                    c.syncedInventory=false;
                }
            }
            std::cout<<"PASS: 120 hover and history cases, 5 languages, 3 layouts, metadata isolation, slot 54, hover exit and meter off\n";
        }
        // Keep the exact same snapshot, then change layout, language or block identity.
        {
            PlanCache cache;Layout l;l.capacity=false;
            auto saved=std::make_shared<Preview const>(test);
            auto renderStable=[&](std::string id,std::string expected){
                Block current{id};
                auto const& row=cache.get(*saved,current.id,l,saved);
                auto card=cardFor(*saved,700,380,l,row);
                MinecraftUIRenderContext ui;stamps.clear();
                hud.draw(ui,*saved,l,700,380,card.content,{},level,&current,nullptr,true,&saved,nullptr,{},false,&card,&row);
                if(!expected.empty())assert(std::find(ui.lines.begin(),ui.lines.end(),expected)!=ui.lines.end());
                return ui;
            };
            renderStable("minecraft:chest","");
            l.capacity=true;
            auto first=renderStable("minecraft:chest","比较器 5");
            assert(renderStable("minecraft:chest","19/54 格").lines==first.lines);
            l.language=loc::Lang::English;renderStable("minecraft:chest","Comparator 5");
            l.language=loc::Lang::Chinese;renderStable("minecraft:ender_chest","空位 35");
            renderStable("minecraft:chest","比较器 5");
            auto next=test;next.slots.assign(54,Slot{});next.slots[53]={"minecraft:apple",1};
            saved=std::make_shared<Preview const>(next);
            renderStable("minecraft:chest","1/54 格");
            assert(stamps.size()==2 && stamps.back().id=="minecraft:apple");
            hud.clear();
            renderStable("minecraft:chest","比较器 1");
            next.slots.assign(54,Slot{});saved=std::make_shared<Preview const>(next);
            renderStable("minecraft:chest","比较器 0");assert(stamps.size()==1);
            std::cout<<"PASS: meter toggling, language, target change, sparse final slot and cleared snapshots\n";
        }
        for(auto mode:{0,1,2})for(float scale:{.35f,.75f,1.5f})for(float w:{180.f,380.f,800.f})
        for(float edge:{0.f,.5f,1.f})for(bool meter:{false,true}){
            Layout l;l.scale=scale;l.x=l.y=l.pivotX=l.pivotY=edge;l.viewMode=mode;l.capacity=meter;
            Plan plan;plan.build(test,box.id,l);
            assert(plan.occupied==19 && plan.meter==meter && plan.mode==mode);
            auto ratio=fullness(test,plan,[](int){return 64;});
            assert(!meter || ratio.output==5);
            auto card=cardFor(test,w,w*.6f,l,plan);
            auto& g=card.frame;
            assert(g.x>=1.99f && g.y>=1.99f && g.x+g.w<=w-1.99f && g.y+g.h<=w*.6f-1.99f);
            if(mode==2)assert(plan.used==4 && plan.counts[0]==1024);
            if(mode==1)assert(plan.used==19);
            if(mode)for(int j=0;j<plan.used;++j){
                auto slot=card.entry(j);
                assert(slot.x>=g.x && slot.y>=g.y && slot.x+slot.size<=g.x+g.w && slot.y+slot.size<=g.y+g.h);
                assert(card.hit(plan,Pointer{slot.x+slot.size*.5f,slot.y+slot.size*.5f})==plan.index[j]);
            }
            MinecraftUIRenderContext c;
            hud.draw(c,test,l,w,w*.6f,card.content,{},level,&box,nullptr,true,nullptr,nullptr,{},false,&card,&plan,true);
            if(mode==2)assert(std::find(c.lines.begin(),c.lines.end(),"×1024")!=c.lines.end());
            assert(std::find(c.lines.begin(),c.lines.end(),"19/54 格")!=c.lines.end()?meter:!meter);
        }
        Layout l;Plan plan;Preview device{{0,1,74,2}};
        Block wire{"minecraft:redstone_wire"};
        device.machine=machines::wire(11);
        plan.build(device,wire.id,l);
        auto card=cardFor(device,320,160,l,plan);
        MinecraftUIRenderContext c;
        hud.draw(c,device,l,320,160,card.content,{},level,&wire,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
        assert(std::find(c.lines.begin(),c.lines.end(),device.machine.summary)!=c.lines.end());
        std::string signals[]={"信号 11/15","Signal 11/15","信号 11/15","신호 11/15","Tín hiệu 11/15"};
        for(int i=0;i<5;++i){
            l.language=loc::Lang(i);
            MinecraftUIRenderContext localized;
            hud.draw(localized,device,l,320,160,card.content,{},level,&wire,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
            assert(std::find(localized.lines.begin(),localized.lines.end(),signals[i])!=localized.lines.end());
            assert(device.machine.summary=="信号 11/15");
        }
        l.language=loc::Lang::Chinese;
        hud.clear();
        Slot bag{"minecraft:bundle",1};
        bag.contents.push_back({0,"minecraft:gold_ingot",12});
        Slot shell{"minecraft:purple_shulker_box",1};
        shell.contents.push_back({0,bag.id,1});
        shell.contents[0].nestedDetail.push_back(bag);
        test.slots[0]=shell;
        plan.build(test,box.id,l);
        card=cardFor(test,740,360,l,plan);
        auto s=slotCell(card.content,0,false);
        auto visit=[&](Pointer mouse){
            stamps.clear();MinecraftUIRenderContext ui;
            return hud.draw(ui,test,l,740,360,card.content,mouse,level,&box,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
        };
        assert(visit({s.x+5,s.y+5})&2);
        auto findStamp=[&](std::string id){
            auto it=std::find_if(stamps.begin(),stamps.end(),[&](auto x){return x.id==id;});
            assert(it!=stamps.end());return Pointer{it->x+4,it->y+4};
        };
        auto features=visit(findStamp(bag.id));
        assert((features&2048) && (features&512));
        auto gold=findStamp("minecraft:gold_ingot");
        assert(visit(gold)&2048);
        hud.clear();
        std::cout<<"PASS: 162 capacity/summary layouts, ×1024 without truncation, machine info, pinned card and deep Alt trail\n";
    }
    {
        Layout l;Plan layoutPlan;
        for(int lang=0;lang<5;++lang)for(int scenario=0;scenario<7;++scenario){
            l.language=loc::Lang(lang);
            bool entity=scenario<2;
            Block subject{scenario==0?"minecraft:villager_v2":scenario==1?"minecraft:zombie_villager_v2":
                scenario==2?"minecraft:bed":scenario==3?"minecraft:barrel":scenario==4?"minecraft:composter":
                scenario==5?"minecraft:brewing_stand":"minecraft:lectern"};
            Preview panel{entity?forEntity(0,23):Target{0,-1,65,77}};
            village::Info r{village::State::Linked,5,0,-15,64,17,1,2,2,123};
            if(scenario==0){r.runtime=0;r.state=village::State::Resident;}
            if(scenario==1)r=village::Info{village::State::Curing,5,287};
            if(scenario==3)panel.slots.resize(27);
            if(scenario==4)panel.info=BlockInfo{InfoKind::Compost,5};
            if(scenario==5){panel.slots.resize(5);panel.machine=machines::brew(320,1,20);}
            if(scenario==6)panel.slots.resize(1);
            panel.resident=r;
            layoutPlan.build(panel,subject.id,l);
            auto shape=cardFor(panel,360,190,l,layoutPlan);
            assert(shape.villageRows==3 && shape.meterTop>=shape.villageTop+47*shape.frame.k);
            assert(shape.frame.y+shape.frame.h<=188.01f);
            MinecraftUIRenderContext c;
            hud.draw(c,panel,l,360,190,shape.content,{},level,entity?nullptr:&subject,entity?&subject:nullptr,true,
                     nullptr,nullptr,{},false,&shape,&layoutPlan);
            auto const& shell=shape.shell();
            assert((hud.takeSurface()==std::array<float,4>{shell.x,shell.x+shell.w,shell.y,shell.y+shell.h}));
            assert((hud.takeSurface()==std::array<float,4>{})); // No replay without another draw.
            auto contains=[&](std::string_view text){
                return std::any_of(c.lines.begin(),c.lines.end(),[&](auto const& line){return line.find(text)!=line.npos;});
            };
            if(scenario==1)assert(contains("4:47"));
            else assert(contains("V1") && contains("X -15") && contains("Y 64") && contains("Z 17"));
            if(scenario!=1)assert(contains(loc::word("图书管理员",l.language)));
        }
        std::cout<<"PASS: 35 village HUD cases including beds, inventories, workstations, countdown and language changes\n";
    }
    {
        using S=village::State;
        probe::Actor a{"minecraft:zombie"};
        assert(!mobChange(a,true) && !mobChange(a,false));
        a.timer=probe::TimerComponent{600,686,600,600,600};
        auto underwater=mobChange(a,true);
        assert(underwater && underwater->state==S::DrownWait && underwater->seconds==29);
        assert(!mobChange(a,false));
        a.timer->mMaxTime=601;assert(!mobChange(a,true));a.timer->mMaxTime=600;
        a.timer->mStartTime=599;assert(!mobChange(a,true));a.timer->mStartTime=600;
        a.underwater=true;a.timer->mTime=579;
        assert(mobChange(a,true)->state==S::DrownWait && mobChange(a,true)->seconds==29);
        assert(mobChange(a,false)->state==S::DrownWait && !mobChange(a,false)->seconds);
        a.shaking=true;assert(mobChange(a,false)->state==S::Drowning);
        a.underwater=false;assert(!mobChange(a,false));a.shaking=false;
        a.timer->mTime=600;
        a.tickID=687;a.timer->mTimeStamp=1286;a.timer->mHasExecuted=true;
        auto turning=mobChange(a,true);
        assert(turning && turning->state==S::Drowning && turning->seconds==15);
        a.delay=probe::TransformationComponent{296};a.timer.reset();a.shaking=true;
        for(int tick=296;tick>=1;--tick){
            a.delay->mDelayTicks=tick;
            auto phase=mobChange(a,true);
            assert(phase && phase->state==S::Drowning && phase->seconds==(tick+19)/20);
        }
        a.delay.reset();a.shaking=false;assert(!mobChange(a,true));
        a.converting=true;
        auto unknown=mobChange(a,false);
        assert(unknown && !unknown->seconds && unknown->state==S::Drowning);
        a.name="minecraft:cow";assert(!mobChange(a,false));
        std::optional<Preview> draft;
        auto t=forEntity(0,406);
        attachHealth(draft,a,t);assert(draft && draft->target==t && (draft->health==Health{15,20}));
        draft->info=animalStage(true,-900);a.hp=6;
        attachHealth(draft,a,t);assert(draft->info==animalStage(true,-900) && draft->health->current==6);
        draft=Preview{t,true};attachHealth(draft,a,t);assert(!draft->health);
        a.hp=21;assert(!mobHealth(a));a.hp=5;
        a.mob=false;assert(!mobHealth(a));a.mob=true;
        a.loaded=false;assert(!mobHealth(a));a.loaded=true;
        a.player=true;assert(!mobHealth(a));a.player=false;
        a.name="minecraft:armor_stand";assert(!mobHealth(a));
        std::cout<<"PASS: component-backed timer fixtures, delays, absent time, health-only fallback and excluded targets\n";
    }
    {
        using S=village::State;
        struct Case {const char* type;S state;};
        static constexpr Case cases[]={
            {"zombie",S::DrownWait},{"zombie",S::Drowning},{"husk",S::HuskWait},{"husk",S::ToZombie},
            {"skeleton",S::Freezing},{"piglin",S::PiglinTurning},{"piglin_brute",S::PiglinTurning},
            {"hoglin",S::HoglinTurning},{"villager_v2",S::Resident},{"zombie_villager_v2",S::NeedsWeakness},
            {"zombie_villager_v2",S::NeedsApple},{"zombie_villager_v2",S::Curing}
        };
        Hud rig;
        int checked=0;
        for(int lang=0;lang<5;++lang)for(bool header:{false,true})for(float w:{160.f,530.f})
        for(int scenario=0;scenario<16;++scenario){
            Layout l;l.language=loc::Lang(lang);l.showHeader=header;l.scale=w<200?1.5f:.75f;
            float h=w*.65f;
            bool special=scenario<int(std::size(cases));
            Actor subject{std::string("minecraft:")+(special?cases[scenario].type:
                          scenario==12?"creeper":scenario==15?"donkey":"cow")};
            Preview p{forEntity(0,100+scenario)};
            if(special){
                auto s=cases[scenario].state;
                village::Info r{s};
                if(r.transforming())r.seconds=header?7:0;
                if(s==S::Resident){
                    r={s,1,0,12,64,15,2,3,3};
                    p.sites.bed=Target{0,4,64,8};p.sites.job=Target{0,4,64,9};
                }
                if(r.patient()){r.job=1;if(s==S::Curing)r.seconds=header?287:0;}
                p.resident=r;
            }else if(scenario==13)p.info=animalStage(true,-580);
            else if(scenario==14){p.info=animalStage(false);machines::breed(p.machine,0,0,0);}
            else if(scenario==15){p.slots.resize(15);p.slots[0]={"minecraft:apple",3};p.localAge=animalStage(false);}
            p.health=Health{7,20};
            auto packet=decode(encode(p,true,true,true,true,true,true),true,true,true,true);
            assert(packet && *packet==p);
            Plan plan;plan.build(p,subject.id,l);
            auto shape=cardFor(p,w,h,l,plan,true,p.health);
            assert(shape.health==p.health && shape.healthTop>=shape.meterTop-.01f);
            auto frame=shape.frame;
            assert(std::abs(shape.healthTop+16*frame.k-frame.y-frame.h)<.01f);
            if(special){
                int expectedRows=scenario<8?2:3;
                assert(shape.villageRows==expectedRows && shape.healthTop>=shape.villageTop+(expectedRows==2?32:47)*frame.k);
            }
            MinecraftUIRenderContext c;c.heartLoaded=w>200;stamps.clear();
            rig.draw(c,p,l,w,h,shape.content,{},level,nullptr,&subject,true,nullptr,nullptr,p.localAge,false,&shape,&plan);
            auto countColor=[&](unsigned v){return std::count(c.colors.begin(),c.colors.end(),v);};
            auto has=[&](std::string_view s){return std::find(c.lines.begin(),c.lines.end(),s)!=c.lines.end();};
            assert(has("7 / 20") && countColor(0xbe2835)==1 && countColor(0x4a383e)==1);
            auto bar=[&](unsigned color){
                return c.solids.at(std::find(c.colors.begin(),c.colors.end(),color)-c.colors.begin());
            };
            auto fill=bar(0xbe2835),track=bar(0x4a383e);
            assert(std::abs((fill.x1-fill.x)/(track.x1-track.x)-.35f)<.001f);
            assert(track.y>shape.healthTop && track.y1<frame.y+frame.h && track.x1<c.areas.back().x);
            assert(c.areas.back().y>=shape.healthTop && c.areas.back().y1<=frame.y+frame.h+.02f);
            assert(std::find(c.glyphs.begin(),c.glyphs.end(),"textures/ui/heart")!=c.glyphs.end());
            if(special){
                auto r=*p.resident;
                device::VillageLines rows(r);
                assert(rows.rows.count==shape.villageRows);
                if(r.transforming()){
                    assert(rows.rows.count==2 && rows.words[2].empty());
                    assert(countColor(0x343e49)==int(header));
                    if(header){
                        auto progress=bar(0x343e49);
                        assert(progress.y>shape.villageTop+24*frame.k && progress.y1<shape.healthTop);
                        auto value=bar(village::waterPhase(r.state)?0x319cdbu:r.state==S::Freezing?0x8ddef8u:0xe59430u);
                        auto rail=bar(0x58616a);
                        auto done=1.f-7.f/village::duration(r.state);
                        assert(std::abs((value.x1-value.x)/(rail.x1-rail.x)-done)<.001f);
                    }
                }
                if(r.state==S::PiglinTurning){
                    assert(rows.rows.count==2 && rows.words[0]=="转化为僵尸猪灵" && rows.words[2].empty());
                    assert(rows.words[1]==(header?"正在僵尸化，剩余 7 秒":"正在僵尸化，时间未同步"));
                    assert(rows.rows.lines[1].icon==device::Mark::Mob);
                    assert(!has(loc::text("正在僵尸化",l.language)) && !has(loc::text("剩余 7 秒",l.language)));
                }
                for(int j=0;j<rows.rows.count;++j){
                    auto& raw=rows.words[j];
                    auto line=loc::text(raw,l.language);
                    assert(!line.empty() && has(line));
                    if(lang==1 && r.transforming())assert(line!=raw);
                }
                if(r.patient()){
                    const char* result[]={"净化后","Result","治療後","치료 후","Kết quả"};
                    assert(has(result[lang]) && has(loc::word("农民",l.language)));
                    assert(countColor(0x269648)==(r.state==S::Curing?2:r.state==S::NeedsApple?1:0));
                    assert(countColor(0x402b21)==1);
                    auto face=bar(0x402b21);
                    assert(face.x>frame.x+frame.w-48*frame.k && face.x1<frame.x+frame.w);
                }
            }
            if(scenario==15)assert(c.slots==15 && stamps.back().id=="minecraft:apple");
            auto off=cardFor(p,w,h,l,plan);
            assert(!off.health);
            if(special || p.info || !p.slots.empty()){
                MinecraftUIRenderContext muted;
                rig.draw(muted,p,l,w,h,off.content,{},level,nullptr,&subject,true,nullptr,nullptr,p.localAge,false,&off,&plan);
                assert(std::find(muted.lines.begin(),muted.lines.end(),"7 / 20")==muted.lines.end());
            }
            ++checked;
        }
        int changes=0;
        for(bool z:{true,false})for(bool hp:{false,true})for(bool header:{false,true})
        for(int lang=0;lang<5;++lang)for(bool estimate:{false,true}){
            Layout l;l.language=loc::Lang(lang);l.showHeader=header;l.showProgress=true;
            Actor subject{z?"minecraft:zombie":"minecraft:husk"};
            Preview p{forEntity(0,1377)};
            Plan plan;plan.build(p,subject.id,l);Grid first{};
            float timerY=0;
            for(bool turning:{false,true}){
                village::Info phase{z?(turning?S::Drowning:S::DrownWait):(turning?S::ToZombie:S::HuskWait)};
                phase.estimated=estimate;phase.seconds=turning?15:27;
                p.resident=phase;
                auto card=cardFor(p,420,240,l,plan,true,hp?std::optional<Health>{{20,20}}:std::nullopt);
                assert(card.villageRows==2);
                MinecraftUIRenderContext c;
                rig.draw(c,p,l,420,240,card.content,{},level,nullptr,&subject,true,nullptr,nullptr,{},false,&card,&plan);
                assert(c.lines.size()==size_t(2+header+hp));
                auto row=1+int(header);
                std::string expected=turning?(estimate?"转化还需约 15 秒":"转化还需 15 秒"):
                                             (estimate?"浸水约 3/30 秒":"已浸水 3/30 秒");
                assert(c.lines[row]==loc::text(expected,l.language));
                if(turning){
                    assert(PanelMotion::equal(first,card.frame));
                    assert(std::abs(c.areas[row].y-timerY)<.01f);
                }else{first=card.frame;timerY=c.areas[row].y;}
            }
            ++changes;
        }
        std::cout<<"PASS: "<<changes<<" water timers replaced in-place, with identical timer and panel positions\n";
        std::cout<<"PASS: "<<checked<<" five-language health HUDs including all transitions, farm animals, villagers, cure ticks and portrait\n";
    }
    {
        using namespace std::chrono_literals;
        Hud rig;PanelMotion motion;Layout l;l.transition=1;l.showHeader=true;
        auto render=[&](int ms,Target t,char const* type,int size,std::optional<Target> mate={},bool hidden=false){
            Preview p{t};p.slots.resize(size);p.mate=mate;
            p.slots[0]={size==5?"minecraft:carrot":"minecraft:stone",1};
            Block subject{type};Plan plan;plan.build(p,type,l);
            auto card=cardFor(p,440,300,l,plan);
            motion.move(card,1,440,300,Clock::time_point{}+std::chrono::milliseconds(ms),t,mate,
                        Meter::Idle,false,&rig.hold.card);
            MinecraftUIRenderContext c;stamps.clear();
            std::optional<Pointer> cursor;
            if(hidden){
                p.slots.back()={"minecraft:undyed_shulker_box",1};
                auto last=slotCell(card.content,size-1,false);
                cursor=Pointer{last.x+last.size*.5f,last.y+last.size*.5f};
                assert(!card.visible(*cursor));
            }
            rig.draw(c,p,l,440,300,card.content,cursor,level,&subject,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
            if(size>=27 && !card.flow.rows)assert(c.joined && c.slots==size);
            auto const& s=card.shell();
            assert(c.panelBounds.x==s.x && c.panelBounds.x1==s.x+s.w && c.panelBounds.y==s.y && c.panelBounds.y1==s.y+s.h);
            assert(!c.saved && !c.clipped && c.restores==int(card.revealing()));
            if(card.revealing()){
                assert(c.clipBounds.x>=s.x && c.clipBounds.x1<=s.x+s.w && c.clipBounds.y>=s.y && c.clipBounds.y1<=s.y+s.h);
            }
            if(hidden){
                assert(rig.demand.slot==DetailRead::outer);
                assert(std::none_of(stamps.begin(),stamps.end(),[](Stamp const& st){return st.id=="minecraft:undyed_shulker_box";}));
            }
            for(auto& stamp:stamps){
                assert(std::abs(stamp.scale-l.scale*card.entryScale)<.00001f);
                if(stamp.id=="minecraft:hopper" || stamp.id=="minecraft:chest")
                    assert(std::abs(stamp.x-s.x-4*s.k)<.001f);
            }
            if(!hidden)assert(!stamps.empty() && stamps.back().id==p.slots[0].id && stamps.back().alpha==1.f);
            assert(std::count_if(stamps.begin(),stamps.end(),[](Stamp const& s){return s.id=="minecraft:stone";})==(size==5?0:1));
            return card;
        };
        Target a{0,1,65,20},b{0,6,65,8},c{0,7,65,8},d{0,9,65,8};
        auto entrance=render(0,a,"minecraft:chest",27);
        assert(stamps.size()==2 && stamps.front().alpha==1.f && entrance.entryScale<1.f);
        auto opening=render(7,a,"minecraft:chest",27);
        assert(stamps.front().alpha==1.f && opening.frame.w>entrance.frame.w && opening.frame.h>entrance.frame.h);
        {
            Preview actual{a};actual.slots.resize(27);actual.slots[0]={"minecraft:stone",1};
            auto sample=std::make_shared<Preview const>(actual);
            Plan plan;plan.build(*sample,"minecraft:chest",l);
            rig.hold.card=cardFor(*sample,440,300,l,plan);
            rig.hold.remember(*sample,sample,"minecraft:chest");
            assert(rig.hold.sample==sample && !rig.hold.card.tracking);
            Block block{"minecraft:chest"};MinecraftUIRenderContext ui;stamps.clear();
            rig.suspend();
            auto& saved=rig.hold;
            rig.draw(ui,*saved.sample,l,440,300,saved.card.content,{},level,&block,nullptr,true,
                     &saved.sample,nullptr,{},false,&saved.card,&plan,false,true);
            assert(stamps.size()==2 && stamps.back().id=="minecraft:stone" && rig.demand.slot==DetailRead::outer);
            Preview pending{b};pending.machine=machines::crafter(1,0,-1);
            assert(saved.covers(nullptr,false,true));
            for(auto key:{"chest","trapped_chest","copper_chest"}){
                assert(saved.canReplayAt(a,key));
                assert(!saved.canReplayAt(b,key));
                auto prior=actual;prior.slots.resize(54);prior.mate=b;
                auto pair=saved;pair.sample=std::make_shared<Preview const>(prior);
                assert(pair.canReplayAt(a,key) && pair.canReplayAt(b,key));
                auto other=b;other.z+=3;
                assert(!pair.canReplayAt(other,key));
                for(int n:{5,9,27}){
                    auto device=actual;device.slots.resize(n);
                    auto held=saved;held.sample=std::make_shared<Preview const>(device);
                    assert(!held.canReplayAt(b,key));
                    assert(held.canReplayAt(b,"crafter"));
                }
            }
            std::cout<<"PASS: no stale device replay on entry to chest, trapped or copper chest; pair seam preserved\n";
            assert(saved.covers(&pending,true,true));
            assert(!saved.covers(&pending,false,true));
            pending.slots.resize(9);
            assert(!saved.covers(&pending,true,true));
            rig.clear();assert(!rig.hold.sample);
        }
        auto same=render(10,b,"minecraft:chest",27);
        assert(!same.backdrop && !same.freshBlock && stamps.size()==2 && stamps.front().scale==stamps.back().scale);
        auto barrel=render(60,a,"minecraft:barrel",27);
        assert(!barrel.backdrop && !barrel.freshBlock && stamps.size()==2 && stamps.front().id=="minecraft:barrel");
        assert(stamps.front().alpha==1.f && barrel.entryScale>same.entryScale && barrel.entryScale<1.f);
        render(130,b,"minecraft:chest",27);
        assert(stamps.size()==2 && stamps.front().scale==stamps.back().scale);
        render(150,c,"minecraft:hopper",5);
        {
            Preview p{c};p.slots.resize(5);p.slots.front()={"minecraft:carrot",1};
            Plan plan;plan.build(p,"minecraft:hopper",l);
            Block hopper{"minecraft:hopper"};
            float lastAlpha=0.f;
            for(int ms:{155,170,182,199}){
                auto now=Clock::time_point{}+std::chrono::milliseconds(ms);
                assert(motion.bridge(now,1,440,300,0));
                auto card=rig.hold.card;motion.advance(card,now);
                assert(!card.freshBlock && card.change>lastAlpha);
                MinecraftUIRenderContext ui;stamps.clear();rig.suspend();
                rig.draw(ui,p,l,440,300,card.content,{},level,&hopper,nullptr,true,
                         nullptr,nullptr,{},false,&card,&plan,false,true);
                assert(stamps.size()==3 && stamps[0].id=="minecraft:chest" && stamps[1].id=="minecraft:hopper");
                assert(stamps[1].alpha==card.change && stamps[0].alpha==1.f-card.change);
                assert(rig.demand.slot==DetailRead::outer);
                lastAlpha=card.change;
            }
        }
        auto middle=render(208,c,"minecraft:hopper",5);
        assert(middle.backdrop && stamps.size()==3 && stamps[0].id=="minecraft:chest" && stamps[1].id=="minecraft:hopper");
        assert(std::abs(stamps[0].alpha-.5f)<.001f && std::abs(stamps[1].alpha-.5f)<.001f);
        render(270,c,"minecraft:hopper",5);
        assert(stamps.size()==2 && stamps.front().id=="minecraft:hopper" && stamps.front().alpha==1.f);
        auto first=render(280,d,"minecraft:chest",54,Target{0,10,65,8},true);
        assert(first.revealing());
        auto expanding=render(305,d,"minecraft:chest",54,Target{0,10,65,8},true);
        assert(expanding.revealing() && expanding.shell().h>first.shell().h);
        render(410,d,"minecraft:chest",54,Target{0,10,65,8});
        auto seam=render(420,Target{0,10,65,8},"minecraft:chest",54,d);
        assert(!seam.freshBlock && seam.change==1.f && stamps.size()==2 && stamps[0].alpha==1.f);
        {
            MinecraftUIRenderContext quiet,late;
            stamps.clear();
            rig.pendingChest(quiet,seam,false);
            rig.pendingChest(late,seam,true);
            assert(quiet.lines.size()==1 && quiet.lines.front()=="大箱子" && stamps.empty());
            assert(late.lines.size()==1 && late.lines.front()=="大箱子 · 等待同步");
            assert(quiet.lines[0].find("54")==std::string::npos && !quiet.slots && !late.slots);
            assert(quiet.panelBounds.x==late.panelBounds.x && quiet.panelBounds.y==late.panelBounds.y);
            assert(quiet.fills+3==late.fills && !quiet.clipped && !late.clipped);
            std::cout<<"PASS: cold pair retains panel and title, no empty wells or stale items, delayed sync label and dots\n";
        }
        std::cout<<"PASS: no border pulse, fixed-size title and slots, clipped reveal, invisible hover blocked and no seam replay\n";
    }
    {
        using namespace std::chrono_literals;
        using namespace std::chrono;
        auto origin=Clock::time_point{}+5s;
        int tested=0;
        for(int speed:{0,1,2})for(int n:{9,27,54}){
            Hud rig;Layout l;l.transition=speed;l.machineDetails=true;PanelMotion motion;
            Block block{n==9?"minecraft:crafter":"minecraft:chest"};
            for(int turn=0;turn<12;++turn){
                Target t{0,4*(turn%2),64,0};Preview p{t};p.slots.resize(n);
                if(n==54)p.mate=Target{0,t.x+1,64,0};
                if(n==9)p.machine=machines::crafter(1,0,0);
                p.slots[0]={turn%2?"minecraft:apple":"minecraft:carrot",2};
                auto live=std::make_shared<Preview const>(p);
                auto now=origin+milliseconds(100*turn);
                Plan plan;plan.build(p,block.id,l);
                Card card=cardFor(p,440,300,l,plan);
                motion.move(card,speed,440,300,now,t,p.mate,p.machine.readout.kind,false,&rig.hold.card);
                assert(!card.freshBlock && !card.flow.folding() && !card.backdrop);
                rig.hold.remember(*live,live,block.id);
                Preview partial{{0,4-t.x,64,0}};partial.machine=machines::crafter(1,0,-1);
                for(int dt:{0,10,24,50,75,90}){
                    auto visible=card;
                    if(dt){
                        assert(motion.canReplay(now+milliseconds(dt),speed,440,300,0,true));
                        assert(rig.hold.covers(n==9?&partial:nullptr,n==9,true));
                        visible=rig.hold.card;motion.advance(visible,now+milliseconds(dt));rig.suspend();
                    }
                    MinecraftUIRenderContext ui;stamps.clear();
                    rig.draw(ui,*live,l,440,300,visible.content,{},level,&block,nullptr,true,
                             &live,nullptr,{},false,&visible,&plan,false,dt!=0);
                    assert(stamps.size()==2 && stamps.front().alpha==1.f && stamps.back().alpha==1.f);
                    assert(stamps.back().id==p.slots[0].id && !ui.lines.empty());
                    assert(rig.demand.slot==DetailRead::outer && motion.seen==now);
                    ++tested;
                }
            }
        }
        std::cout<<"PASS: "<<tested<<" rapid chest, paired chest and crafter draws without a missing icon/text or opacity pulse\n";
    }
    {
        using namespace std::chrono_literals;
        Hud rig;Layout l;l.machineDetails=true;l.tools.flags|=extra::bit(10);
        Block subject{"minecraft:hopper"};Preview p{{0,3,44,1}};p.slots.resize(5);p.machine=machines::hopper(0,5,1);
        p.slots[0]={"minecraft:stone",6};int page=0;
        for(int j=0;j<2;++j){
            if(j){p.slots[0].count=3;p.slots[1]={"minecraft:apple",4};}
            rig.dashboard.update(p,l,Clock::time_point{}+j*100ms,true,page);
            Plan plan;plan.build(p,subject.id,l);auto c=cardFor(p,440,300,l,plan,true,{},rig.dashboard.rows());
            MinecraftUIRenderContext ui;rig.draw(ui,p,l,440,300,c.content,{},level,&subject,nullptr,true,
                                               nullptr,nullptr,{},false,&c,&plan);
            for(auto key:{"观测时长","输入","输出"})assert(std::find(ui.lines.begin(),ui.lines.end(),key)!=ui.lines.end());
            if(j)assert(rig.dashboard.ledger.incoming==4 && rig.dashboard.ledger.outgoing==3);
        }
        std::cout<<"PASS: hopper ledger headers and values rendered in HUD\n";
    }
    Block chest{"minecraft:red_shulker_box"};
    Preview v{{},false,std::vector<Slot>(27)};
    for(bool tint:{true,false}) {
        Layout l;l.adaptiveColors=tint;auto g=panelFor(v,320,160,l);
        MinecraftUIRenderContext c;
        hud.draw(c,v,l,320,160,g,{},level,&chest,nullptr,true);
        assert(c.tint==(tint?0xb43b36u:0u) && c.panelPath==(tint?"textures/ui/test_chest":""));
    }
    assert(autoTint("minecraft:cat",true,2)==0xee8b32 && autoTint("cat",true,4)==0x929ba6);
    assert(autoTint("cat",true,765)==autoTint("cat",true));
    assert(autoTint("trader_llama",true,2)==autoTint("llama",true,2));
    assert(autoTint("minecraft:undyed_shulker_box")==0x956fa8 && autoTint("white_shulker_box")==0xe9eef0);
    assert(autoTint("sugar_cane")==0x95c558 && autoTint("camel",true)==0xc08d59);
    for(int mode:{0,1,2,3}){
        Actor cat{"minecraft:cat"};cat.coatId=mode?4:2;
        Preview a{forEntity(1,118),false,{}};a.info=animalStage(false);
        Layout l;l.adaptiveColors=mode!=3;
        if(mode==2)l.backgrounds[types::index("cat",true)]=0xa93322+1;
        auto g=panelFor(a,320,160,l);MinecraftUIRenderContext c;
        hud.draw(c,a,l,320,160,g,{},level,nullptr,&cat,true);
        assert(c.tint==(mode==0?0xee8b32u:mode==1?0x929ba6u:mode==2?0xa93322u:0u));
    }
    for(int lang=0;lang<5;++lang){
        Layout layout;layout.language=loc::Lang(lang);layout.machineDetails=true;
        Block box{"minecraft:crafting_table"};
        Preview p{{0,5,64,2}};p.machine=machines::workbench();
        Plan plan;plan.build(p,box.id,layout);auto card=cardFor(p,480,256,layout,plan);
        assert(card.standalone && card.details && p.slots.empty());
        MinecraftUIRenderContext c;
        hud.draw(c,p,layout,480,256,card.content,{},level,&box,nullptr,true,nullptr,nullptr,{},false,&card,&plan);
        for(auto const& msg:{p.machine.title,p.machine.summary}){
            auto s=loc::text(msg,layout.language);
            assert((lang==0 || s!=msg) && std::find(c.lines.begin(),c.lines.end(),s)!=c.lines.end());
        }
    }
    auto bench=machines::workbench();
    assert(device::rows(bench).lines[0].icon==device::Mark::Grid);
    for(auto const& e:types::all)assert(autoTint(e.id,e.group>=types::Cargo)!=0);
    for(int i=0;i<16;++i){
        assert(autoTint("minecraft:sheep",true,i)==shulkerColor("shulker_box",i));
        for(int j=0;j<i;++j)assert(autoTint("sheep",true,i)!=autoTint("sheep",true,j));
    }
    // A transport raft and a wooden chest boat share the same Bedrock actor type.
    // Alternate on the same HUD to catch stale cached titles, icons and colours.
    {
        Hud transport;
        int sample=0;
        for(int lang=0;lang<5;++lang)for(int variant:{0,7,6,7,8,7,7,0}){
            Actor boat{"minecraft:chest_boat"};boat.coatId=variant;
            bool raft=variant==7;
            Layout l;l.language=loc::Lang(lang);l.showHeader=true;l.adaptiveColors=true;
            l.backgrounds[types::lookup("chest_boat")]=0x556677+1;
            l.backgrounds[types::lookup("chest_raft")]=0x338822+1;
            Preview model{forEntity(0,900+sample++)};model.slots.resize(27);
            Plan plan;plan.build(model,types::actorDisplayId(boat),l);
            auto card=cardFor(model,400,230,l,plan);
            MinecraftUIRenderContext ui;stamps.clear();
            transport.draw(ui,model,l,400,230,card.content,{},level,nullptr,&boat,true,nullptr,nullptr,{},false,&card,&plan);
            assert(!ui.lines.empty() && ui.lines.front()==loc::text(raft?"运输竹筏":"运输船",l.language));
            assert(!stamps.empty() && (stamps.front().id=="minecraft:bamboo_chest_raft")==raft);
            assert(ui.tint==(raft?0x338822u:0x556677u));
        }
        std::cout<<"PASS: 40 chest boat / bamboo raft title, icon and colour changes\n";
    }
    for(int n:{0,27,54})for(int mode=0;mode<5;++mode){
        Actor rabbit{"minecraft:rabbit"};Block box{"minecraft:chest"};
        Preview model{{},false,std::vector<Slot>(n)};
        if(!n){model.target=forEntity(1,23);model.info=animalStage(false);}
        Layout l;l.adaptiveColors=mode!=4;
        if(mode>=1)l.background=0x114466+1;
        auto i=types::index(n?"chest":"rabbit",!n,n==54);
        if(mode>=2)l.backgrounds[i]=0x117791+1;
        if(mode==3)l.backgrounds[types::lookup("last_seen")]=0x557799+1;
        auto g=panelFor(model,320,160,l);MinecraftUIRenderContext ctx;
        hud.draw(ctx,model,l,320,160,g,{},level,n?&box:nullptr,n?nullptr:&rabbit,true,nullptr,nullptr,{},mode==3 && n);
        assert(ctx.tint==(mode==0?tints[i].rgb:mode==1?0x114466u:mode==3 && n?0x557799u:mode==4?0u:0x117791u));
    }
    std::cout<<"PASS: coat variants, preview colors, 16 wool dyes, 15 automatic, default, individual, historical and disabled backgrounds\n";
    std::cout<<"PASS: 24 status panels, beacon and potion hover, resource pack panel path and dye switch\n";
    std::cout<<"PASS: inventory and chest hover, out-of-order leave, 36 placements, no list or stale icons, name/category/lore/ID, golems 2/6 x64\n";
}
"""
build.toolchain()
(build.BUILD/"inventory-test.cpp").write_text(code,encoding="utf8")
build.run("clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8","/I"+str(build.ROOT/"src"),"/I"+str(next((build.BUILD/"headers").glob("json-*/json-*/single_include"))),"inventory-test.cpp","/Fe:inventory-test.exe")
build.run(build.BUILD/"inventory-test.exe")

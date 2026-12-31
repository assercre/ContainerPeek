"""Windows smoke test of the real menu state and JSON I/O using synthetic input.
Run from the project root after a client build. No game or live config required.
"""
from pathlib import Path
import sys
import os
import subprocess
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build
b=Path(os.environ.get('PEEK_MENU_TEST_BUILD','.build'))
b.mkdir(exist_ok=True,parents=True)
headers=next((Path('.build/headers')).glob("json-*/json-*/single_include"))
settings=Path('src/Settings.h').read_text(encoding="utf8")
menu=Path('src/LamiumMenu.h').read_text(encoding="utf8")
# Native full-screen and unrelated option saves must see the player's setting
# even when they occur between renders or after the dialog has been open for hours.
assert all(marker not in menu for marker in ('OptionID::EcoMode', 'getEcoMode(', 'setEcoMode(', 'nativeOptionsUntil'))
client=Path('src/Client.h').read_text(encoding="utf8")
page=r"""
#define PEEK_LEGACY_INPUT_FIXTURE
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <cassert>
#include <iostream>
#include <mutex>
#include <functional>
#include "HudLayout.h"
#include "SettingHelp.h"
#include "ColorPicker.h"
#include "ToggleKey.h"
#include "VillagePins.h"
#include "PerfSections.h"
int mask=0;
int heldModifiers(){return mask;}
enum {VK_MENU=0x12,VK_SHIFT=0x10,VK_F6=0x75,VK_LBUTTON=1,VK_RBUTTON=2,VK_MBUTTON=4};
bool held=false;
unsigned sideKeys=0;
int mouseHeld=0;
unsigned GetDoubleClickTime(){return 500;}
int GetAsyncKeyState(int k) {return ((k==VK_LBUTTON && held) || (mouseHeld && mouseHeld==k) || ((k==5 || k==6) && (sideKeys&(1u<<k))))?0x8000:0;}
struct MouseAction { enum {ActionLeft=1,ActionMove=0,ActionMoveRelative=7,ActionWheel=4,ActionX1=5,ActionX2=6,DataDown=1,DataUp=0}; };
struct Font {};
struct RectangleArea {float x,x1,y,y1;};
struct HashedString {const char* s;};
#include "menu_batch_fixture.h"
namespace ui {enum class TextAlignment {Center,Left};}
struct TextMeasureData {float scale,b;bool c,d,e;ui::TextAlignment a;};
struct CaretMeasureData {int a;bool b;};
struct IClientInstance {
    float mInvGuiScale=.5f;
    std::string name="pause_screen";
    int clicks=0,screenQueries=0;
    void playUI(std::string const& sound,float volume,float pitch){
        assert(sound=="random.click" && volume>0 && volume<=1 && pitch==1);
        ++clicks;
    }
    IClientInstance* getGuiData(){return this;}
    std::string getScreenName(){++screenQueries;return name;}
};
struct MinecraftUIRenderContext {
    IClientInstance mClient;
    ScreenContext mScreenContext;
    std::vector<std::string> text;
    int rects=0,panels=0;
    std::vector<std::string> glyphs;
    bool capture=false,covered=false;
    std::vector<unsigned> under;
    void fillRectangle(RectangleArea r,mce::Color c,float alpha){
        if(mScreenContext.recording)mScreenContext.pixels.push_back({r.x,r.y,r.x1,r.y1,alpha,c.rgb});
        assert(r.x1>r.x && r.y1>r.y);++rects;
        if(capture && !covered){
            if(c.rgb==0x040609)covered=true;
            else under.push_back(c.rgb);
        }
    }
    int batches=0;
    void flushImages(mce::Color,float,HashedString){++batches;}
    int borrowed=0;
    std::vector<std::pair<size_t,std::string_view>> queued;
    void flushText(float,std::optional<float>){
        if(mScreenContext.recording)mScreenContext.textBoundaries.push_back(mScreenContext.pixels.size());
        for(auto [i,label]:queued)assert(i<text.size() && text[i]==label);
        queued.clear();
    }
    void drawText(Font&,RectangleArea,std::string_view s,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){
        ++borrowed;queued.emplace_back(text.size(),s);text.emplace_back(s);
    }
    void drawDebugText(RectangleArea,std::string s,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){text.push_back(s);}
    void drawText(Font&,RectangleArea,std::string s,mce::Color,float,ui::TextAlignment,TextMeasureData,CaretMeasureData){text.push_back(s);}
};
namespace peek {
struct Vanilla {
    MinecraftUIRenderContext& ui;
    Vanilla(MinecraftUIRenderContext& ui,float):ui(ui){}
    void theme(Style const*,unsigned,unsigned){}
    bool panel(Grid const&){++ui.panels;return true;}
    bool glyph(std::string_view id,float,float,float,float){ui.glyphs.emplace_back(id);return true;}
    bool slots(Grid const&,int,bool){return true;}
    bool gauges(Grid const&,Furnace){return true;}
};
}
namespace glm {struct vec2{float x,y;};}
namespace ll::event {
struct ListenerPtr { explicit operator bool() const {return true;} };
struct AfterUIRenderEvent {
    MinecraftUIRenderContext ctx;
    glm::vec2 mSize{638,333},mPointerLocationPrevious{100,50};
    bool mIsExiting=false,mIsTerminating=false;
    bool stopped=false;
    void cancel(){stopped=true;}
    std::string_view getScreenName()const{return "pause_screen";}
    bool isCancelled()const{return stopped;}
    auto& screenView(){return *this;}
    auto& uiRenderContext(){return ctx;}
};
using UIRenderEvent=AfterUIRenderEvent;
using BeforeUIRenderEvent=AfterUIRenderEvent;
struct MouseInputEvent {
    int id,data,px,py;
    bool stopped=false;
    int actionButtonId() const{return id;}
    int buttonData()const{return data;}
    int x()const{return px;}
    int y()const{return py;}
    int dx()const{return px;}
    int dy()const{return py;}
    void cancel(){stopped=true;}
};
struct KeyInputEvent {
    bool stopped=false;
    int code=27;
    int keyCode()const{return code;}
    bool down=true;
    bool isDown()const{return down;}
    void cancel(){stopped=true;}
};
}
"""
page+=settings[settings.index("namespace peek {"):]
page+='\n#include "PresetFiles.h"\n'
page+='\n#include "MenuBatch.h"\n'
page+='\n#include "LamiumCancel.h"\n'
body=menu[menu.index("namespace peek::menu"):menu.index("inline std::atomic<Integration*> active=")]
body=body.replace("inline std::optional<WindowPointer> windowPointer", "inline std::optional<WindowPointer> simulatedCursor;\ninline std::optional<WindowPointer> windowPointer")
body=body.replace("#else\n    return {};\n#endif","#else\n    return simulatedCursor;\n#endif")
body=body.replace("inline bool foregroundGame(){","inline bool simulatedForeground=true;\\ninline bool foregroundGame(){return simulatedForeground;".replace("\\\\n","\\n").replace("\\n","\n"))
# Synthetic clipboard for keyboard routes. Never read or replace the desktop clipboard.
body=body.replace("static std::string pasteSearch(){",'static std::string pasteSearch(){return "hopper";')
page+=body.replace('class Integration {','struct Integration {')
page+=r"""
inline std::atomic<Integration*> active=nullptr;
struct MenuText {
    static inline int result=0,attempts=0;
    static int hook(bool){++attempts;return result;}
};
"""
page+=menu[menu.index("inline void Integration::connect("):menu.index("inline void Integration::stop()")]
page+=r"""
struct Registry {
    bool present=false,enabled=false;
    static Registry& getInstance(){static Registry r;return r;}
    Registry* getMod(std::string_view name){
        if(name=="ModMenuBE"){static Registry menu;return &menu;}
        assert(name=="Lamium");return present?this:nullptr;
    }
    bool isEnabled() const {return enabled;}
    std::filesystem::path getConfigDir()const{return "fixture-lamium-config";}
};
struct HostTest {
    void connectIcons(bool) {}
    Integration& settingsMenu;
    LamiumKeys lamiumKeys;
    KeyCheck currentCheck;
    int lastInspect=2,activeInspect=164;
    Clock::time_point noticeUntil{};
"""
page+=client[client.index("    void syncHost("):client.index("    void keyEvent(")]
page+=r"""
};
}
int main(int argc,char** argv){
    using namespace peek::menu;
    using peek::Clock;
    namespace tr=peek::loc;
    using Lang=tr::Lang;
    assert(tr::parse("unknown")==Lang::Chinese);
    for(int i=0;i<5;++i){
        assert(tr::text("容器预览 3.0",Lang(i)).find("3.0")!=std::string::npos);
        auto tip=tipFor("容器预览 3.0");
        assert(tip && tip->get(Lang(i)).find("ContainerPeek 3.0.1")!=std::string_view::npos);
        assert(tip->get(Lang(i)).find("1.26.60.05")!=std::string_view::npos);
        assert(tip->get(Lang(i)).find("26.60.14")!=std::string_view::npos);
    }
    assert(tr::catalog().exact.size()==std::size(tr::phrases));
    assert(tr::text("镜头独立布局",Lang::Chinese)=="单独调自由摄像机的预览框");
    assert(tr::text("仅已开启的预览对象",Lang::Chinese)=="只给开了预览的方块描边");
    assert(tr::text("信号 15",Lang::English)=="Signal 15");
    assert(tr::text("§7耐久 8 / 20",Lang::English)=="§7Durability 8 / 20");
    for(auto k:{"显示预览","图标和名称","按住查看","格子大小","不透明度","水平位置","垂直位置","左右微调",
                "上下微调","水平对齐","垂直对齐","开关键","进度查询","界面配色","镜头独立布局","镜头提示",
                "方块描边","仅已开启的预览对象","距离（格）","线宽","描边颜色","固定预览","语言","装置详情",
                "容量与信号条","性能监视","进阶设置","预览对象","自由摄像机距离","调整布局",
                "灵魂出窍","镜头显示","自动（优先 Lamium）","内置摄像机","仅 Lamium","内置开关键","飞行速度"})assert(tipFor(k));
    assert(tipFor("不透明度")!=tipFor("不透明度",true));
    for(auto& p:tr::phrases)for(int i=0;i<5;++i)assert(!p.get(Lang(i)).empty());
    for(int i=0;i<5;++i)assert(tr::word("功能扩展",Lang(i)).find("57")!=std::string_view::npos);
    {
        for(int i=0;i<glyph::Total;++i){
            int n=0;
            optionGlyph(glyph::Icon(i),{0,0,7,7},0xffffff,[&](Rect r,unsigned){
                assert(r.w>0 && r.h>0 && r.x>=0 && r.y>=0 && r.x+r.w<=7 && r.y+r.h<=7);
                ++n;
            });
            assert(n>0);
        }
        // Empty storage is a closed bin, not an expandable list chevron.
        int bin[7]{};
        optionGlyph(glyph::tools[3],{0,0,7,7},0xffffff,[&](Rect r,unsigned){
            for(int y=int(r.y);y<r.y+r.h;++y)for(int x=int(r.x);x<r.x+r.w;++x)bin[y]|=64>>x;
        });
        assert(bin[0]==62 && bin[2]==127 && bin[4]==93 && bin[6]==127);
        for(auto i:glyph::tools)assert(i<glyph::Total);
        for(auto i:glyph::mainRows)assert(i<glyph::Total);
        for(auto i:glyph::category)assert(i<glyph::Total);
        for(auto i:ObjectPage::icons)assert(i<glyph::Total);
        for(auto c:ObjectPage::materialInks)assert(c && c<=0xffffff);
        for(auto a:AdvancedPage::fields)assert(AdvancedPage::numericIcon(a)!=glyph::NudgeX);
        static_assert(glyph::tools[0]==glyph::CountChange && glyph::tools[3]==glyph::StorageBin &&
                      glyph::tools[5]==glyph::Funnel && glyph::tools[10]==glyph::Comparator &&
                      glyph::tools[18]==glyph::Trade && glyph::tools[23]==glyph::ChiefBed && glyph::tools[28]==glyph::HealthBar && glyph::tools[29]==glyph::OverheadBar && glyph::tools[34]==glyph::Bee);
        static_assert(ObjectPage::icons[peek::types::buttonIndex]==glyph::Button &&
                      ObjectPage::icons[peek::types::plateIndex]==glyph::Plate);
        std::cout<<"PASS: "<<int(glyph::Total)<<" glyph bounds, 13 main rows, 11 groups, "
                 <<ObjectPage::icons.size()<<" objects, "<<ObjectPage::materialInks.size()<<" materials, 57 tools\n";
    }
    {
        auto text=tipFor("功能扩展")->get(Lang::Chinese);
        assert(text.find("保存")!=std::string_view::npos && text.find("保存并完成")==std::string_view::npos);
        std::string sample;
        for(int i=0;i<25;++i)sample+="行";
        sample+="」。";
        auto bubble=fitHelp(sample,{12,4,86,19},638,333,1);
        assert(bubble.count==2 && bubble.lines[1]=="行」。");
    }
    for(int i=0;i<5;++i){
        auto inspect=tipFor("按住查看")->get(Lang(i));
        auto route=tipFor("追踪漏斗路线")->get(Lang(i));
        auto hint=tr::word("详情键 + Home 或单按 End",Lang(i));
        for(auto text:{inspect,route,hint}){
            assert(text.find("End")!=text.npos && text.find("Home")!=text.npos);
        }
        assert(inspect.find("PgUp")!=inspect.npos && inspect.find("PgDn")!=inspect.npos);
        assert(route.find("31")!=route.npos && tr::width(hint)*.84f<167.f);
    }
    int bubbles=0;
    for(float w:{160.f,320.f,448.f,638.f,1152.f})for(float h:{96.f,180.f,247.f,333.f}){
        auto geo=*placePause(w,h);
        for(auto& p:hints)for(int i=0;i<5;++i)for(auto anchor:{Rect{12,4,86,19},Rect{207,37,83,17},
                Rect{12,142,60,17},Rect{207,163,86,17},Rect{306,217,86,20}}){
            auto area=geo.map(anchor);
            auto s=p.get(Lang(i));assert(!s.empty());
            auto b=fitHelp(s,area,w,h,geo.scale);
            auto r=b.box;
            assert(r.x>=0 && r.y>=0 && r.x+r.w<=w && r.y+r.h<=h && !overlaps(area,r));
            assert(b.count && b.count<=8 && b.lines[b.count-1].data()+b.lines[b.count-1].size()==s.data()+s.size());
            for(size_t j=0;j<b.count;++j)assert((uint8_t(b.lines[j][0])&0xc0)!=0x80 && tr::width(b.lines[j])*b.scale<r.w);
            for(size_t j=1;j<b.count;++j)assert(!b.lines[j].starts_with("。") && !b.lines[j].starts_with("，") && !b.lines[j].starts_with("」"));
            ++bubbles;
        }
    }
    std::cout<<"PASS: "<<bubbles<<" five-language tooltip placements and "<<std::size(tr::phrases)<<" translations\n";
    Integration test;
    auto path=std::filesystem::path("menu-fixture.json");
    std::string original=R"({"enabled":true,"inspectKey":164,"x":0.4,"opaqueCustom":42})";
    std::ofstream(path)<<original;
    test.reader.file=path;
    test.note=[](unsigned,char const*){};
    test.geo=*place(641,343,14,12,14);
    test.invScale=.5f; test.until=Clock::now()+std::chrono::seconds(3);
    auto hit=[&](Rect r,bool caught=true){
        ll::event::MouseInputEvent e{1,1,int((r.x+.5f*r.w)/test.invScale),int((r.y+.5f*r.h)/test.invScale)};
        test.mouse(e); assert(caught==e.stopped);test.process();
    };
    auto click=[&](Action a,int d=1){
        buttons([&](Button b){ if(b.action==a && b.step==d)hit(test.geo.map(b.box)); });
    };
    namespace ty=peek::types;
    auto objectClick=[&](Rect r){hit(test.geo.map(r));};
    auto objectItem=[&](std::string_view id){
        Rect r{};
        test.objects.each([&](size_t i,Rect cell){if(ty::all[i].id==id)r=cell;});
        assert(r.w>0);objectClick(r);
    };
    hit({1,1,1,1},false); assert(!test.opened);
    hit(test.geo.entry);assert(test.opened && test.draft.display.x==.4f);
    assert(test.homePage==0);
    assert(test.categoryCount==6);
    {
        auto saved=test.savedValues;auto keep=test.draft;
        auto stayPath=std::filesystem::path("stay-fixture.json");
        std::ofstream(stayPath)<<original;
        test.reader.file=stayPath;
        objectClick(test.categoryTile(1));objectClick(test.homeControl(2,2));objectClick(test.saveHere);
        assert(test.opened && test.homePage==2 && !test.closeOnRelease && !test.unsaved() && test.savedHere && !test.failed);
        auto disk=nlohmann::json::parse(std::ifstream(stayPath));
        assert(disk["showHeader"]==test.draft.display.showHeader && disk["opaqueCustom"]==42);
        objectClick(test.homeControl(2,0));assert(test.objects.active);
        objectClick(test.detailStay);assert(test.opened && test.objects.active && !test.failed);
        objectClick(ObjectPage::back);objectClick(test.homeBack);
        objectClick(test.categoryTile(3));objectClick(test.homeControl(4,3));objectClick(AdvancedPage::censusUnit(0));
        objectClick(test.detailStay);
        assert(test.advanced.active && test.advanced.tab==AdvancedPage::censusTab && !test.failed && !test.unsaved());
        assert(nlohmann::json::parse(std::ifstream(stayPath))["mobRateUnit"]==0);
        objectClick(AdvancedPage::censusUnit(1));objectClick(AdvancedPage::back);
        click(Cancel);assert(test.confirmingExit && test.unsaved());
        assert(nlohmann::json::parse(std::ifstream(stayPath))["mobRateUnit"]==0);
        test.exitChoice(2);objectClick(test.homeBack);
        test.reader.file=path;test.savedValues=saved;test.draft=keep;test.savedHere=false;
        test.nav.changes.clear();test.homeStatus.reset();test.advanced={};test.changedOnDisk.store(false);
        std::cout<<"PASS: Save and stay in preview, objects and census with cancel after another edit\n";
    }
    {
        auto keep=test.draft;auto& l=test.draft.display;using AP=AdvancedPage;
        objectClick(test.categoryTile(0));
        l.census.x=13;l.census.key='B';l.census.excluded.set(0);l.cameraHintX=31;l.viewMode=2;
        objectClick(test.homeReset);
        assert(l.census.x==98 && l.cameraHintX==50 && l.viewMode==0 && l.census.excluded[0] && l.census.key=='B');
        objectClick(test.homeUndo);assert(l.census.x==13 && l.cameraHintX==31 && l.viewMode==2);
        objectClick(test.homeBack);test.draft=keep;test.nav.changes.clear();
        objectClick(test.categoryTile(1));
        auto color=test.homeControl(2,5);auto rgb=l.background;
        objectClick({color.x+color.w-18,color.y,18,color.h});assert(l.background==rgb && test.picker.active);
        objectClick(ColorPicker::chip(4));objectClick(ColorPicker::apply);assert(!test.picker.active && l.background==ColorPicker::palette[4]+1);
        objectClick(test.homeUndo);assert(l.background==rgb);
        auto slider=test.geo.map(test.homeControl(2,7));auto oldOpacity=l.opacity;
        test.dialogLeft({slider.x+3,slider.y+5},true);assert(l.opacity==.2f);
        test.dialogLeft({slider.x+slider.w-3,slider.y+5},false);assert(l.opacity==1.f);
        objectClick(test.homeUndo);assert(l.opacity==oldOpacity);
        objectClick(test.homeControl(2,8));assert(test.advanced.tab==AP::mobInfoTab);objectClick(AP::back);objectClick(test.homeBack);
        objectClick(test.categoryTile(2));assert(test.advanced.tab==AP::effectsTab);objectClick(AP::fxRules);
        for(int col=0;col<3;++col){
            auto r=test.geo.map(AP::ruleMaster(col));
            test.dialogLeft({r.x+5,r.y+5},true);test.dialogLeft({r.x+r.w-5,r.y+5},false);
            assert(test.advanced.columnState(l,col)==AP::Column::On);
            test.dialogLeft({r.x+r.w-5,r.y+5},true);test.dialogLeft({r.x+5,r.y+5},false);
            assert(test.advanced.columnState(l,col)==AP::Column::Off);
        }
        objectClick(AP::back);objectClick(AP::back);
        objectClick(test.categoryTile(3));objectClick(test.homeControl(4,1));
        assert(test.advanced.tab==AP::focusTab && l.focus.linkPreview);
        objectClick(AP::focusCell(8));assert(!l.focus.linkPreview && l.focus.special);
        objectClick(AP::back);objectClick(test.homeControl(4,2));assert(test.advanced.tab==AP::areaTab);
        {
            using namespace peek;
            auto original=l.dropFilter;
            assert(l.itemStatsKey==('I'|768) && l.mobStatsKey==('N'|768) && l.hsaKey==('H'|768));
            assert(test.duplicateKey(19,Shortcut{'M',3})==15);
            objectClick({12,156,187,16});assert(test.advanced.recording<0);
            objectClick({12,174,187,16});assert(test.advanced.recording==17);test.cancelCapture();
            objectClick({205,174,187,16});assert(test.advanced.recording==18);test.cancelCapture();
            drops::catalog.label=[](std::string_view id,loc::Lang,bool){return id=="wheat"?std::string("小麦"):std::string(id);};
            objectClick(AP::dropEntry);assert(test.advanced.tab==AP::dropTab);
            auto& d=test.dropList;assert(d.rows.size()>=1600 && d.checked==d.rows.size());
            objectClick(d.none);assert(!d.checked && !l.dropFilter.allows("apple"));
            d.query="小麦";d.refresh(l.dropFilter);assert(d.hits.size()==1);
            objectClick(d.row(0));assert(d.checked==1 && l.dropFilter.allows("minecraft:wheat"));
            objectClick(d.clear);
            for(char k:std::string("IRON"))test.dropKey(k,0);
            test.dropKey(189,2);assert(d.query=="iron_" && d.hits.size()>1);
            objectClick(d.include);assert(l.dropFilter.allows("iron_ingot") && !l.dropFilter.allows("diamond"));
            objectClick(d.exclude);assert(!l.dropFilter.allows("minecraft:iron_ingot"));
            objectClick(d.clear);objectClick(d.only);assert(d.hits.size()==1);
            objectClick(d.all);assert(d.page==0 && d.checked==int(d.rows.size()));
            objectClick(d.next);assert(d.page==1);objectClick(d.prev);assert(!d.page);
            objectClick(AP::back);assert(test.advanced.tab==AP::areaTab);
            drops::catalog.label=nullptr;
            for(bool base:{true,false}){
                drops::Filter filter;filter.all=base;
                for(auto id:drops::dictionary)filter.set(id,!base);
                filter.set("custom:honey_crystal",!base);
                auto packed=filter.encode();assert(packed.size()<500);
                assert(drops::Filter::decode(packed,validId)==filter);
                l.dropFilter=filter;l.dropFilter.set("wheat",base);assert(filter.allows("wheat")==!base);
                Settings copy;copy.apply(test.values());assert(copy.layout.dropFilter==l.dropFilter);
            }
            l.dropFilter=original;
        }
        objectClick(AP::surveyMode(2));objectClick(AP::focusCell(5));objectClick(AP::rateMode(0));
        assert(l.focus.areaCorners && l.focus.areaBox && l.focus.areaLinked && !l.focus.dropUnit);
        objectClick(AP::focusCell(9));assert(test.advanced.recording==16);
        ll::event::KeyInputEvent e{false,'U'};test.keyboard(e);assert(l.resetStatsKey=='U');
        peek::Settings roundTrip;roundTrip.apply(test.values());
        assert(!roundTrip.layout.focus.linkPreview);
        assert(roundTrip.layout.focus.areaCorners && roundTrip.layout.focus.areaLinked && !roundTrip.layout.focus.dropUnit && roundTrip.layout.resetStatsKey=='U');
        objectClick(AP::back);objectClick(test.homeControl(4,3));assert(test.shortcutAt(16).key=='U');
        objectClick(AP::focusCell(5));assert(test.advanced.recording==16);
        ll::event::KeyInputEvent v{false,'V'};test.keyboard(v);assert(l.resetStatsKey=='V');
        objectClick(AP::back);objectClick(test.homeBack);
        objectClick(test.categoryTile(3));objectClick(test.homeControl(4,4));assert(test.advanced.tab==AP::hsaTab);
        objectClick({205,30,187,21});assert(test.advanced.recording==19);
        ll::event::KeyInputEvent hsaKey{false,'G'};test.keyboard(hsaKey);assert(l.hsaKey=='G');
        objectClick(AP::back);objectClick(test.homeBack);
        objectClick(test.categoryTile(4));assert(test.shortcutAt(16).key=='V');
        assert(test.shortcutAt(19).key=='G');
        objectClick(AP::keyClear(19));assert(!l.hsaKey);objectClick(AP::back);
        test.draft=keep;test.nav.changes.clear();test.advanced={};test.homeStatus.reset();
    }
    for(int i=0;i<test.categoryCount;++i){
        objectClick(test.categoryTile(i));
        if(i==4){
            assert(test.homePage==0 && test.advanced.tab==AdvancedPage::keyTab);
            objectClick(AdvancedPage::back);assert(!test.advanced.active);continue;
        }
        if(i==2){
            assert(test.homePage==0 && test.advanced.tab==AdvancedPage::effectsTab);
            objectClick(AdvancedPage::back);assert(!test.advanced.active);continue;
        }
        assert(test.homePage==i+1);
        if(i==0){
            for(int m:{1,2,0}){objectClick(test.gridMode(m));assert(test.draft.display.viewMode==m);}
            objectClick(test.placePreview);
            objectClick(test.placePreset(8));assert(test.draft.display.x==1 && test.draft.display.dx==0);
            objectClick(test.homeUndo);assert(test.draft.display.x==.4f);
            objectClick(test.homeBack);assert(!test.editingPlacement());
        }
        if(i==1){
            auto& l=test.draft.display;
            for(int j=2;j<=4;++j){
                bool& v=j==2?l.showHeader:j==3?l.showProgress:l.adaptiveColors;
                bool old=v;objectClick(test.homeControl(2,j));assert(v!=old);
                objectClick(test.homeControl(2,j));assert(v==old);
            }
            objectClick(test.homeControl(2,5));assert(test.picker.active);test.picker.active=false;
        }
        if(i==3){
            objectClick(test.homeTile(3));assert(test.advanced.tab==AdvancedPage::censusTab);
            objectClick(test.censusStep(0,true));assert(test.draft.display.census.radius==9);
            objectClick(AdvancedPage::focusCell(5));assert(test.advanced.tab==AdvancedPage::censusTab);
            objectClick(AdvancedPage::focusCell(2));assert(!test.draft.display.census.changes);
            objectClick(AdvancedPage::back);assert(!test.advanced.active);
            objectClick(test.homeUndo);objectClick(test.homeUndo);
            assert(test.draft.display.census.radius==8 && test.draft.display.census.excluded.none());
        }
        objectClick(test.homeBack);assert(test.homePage==0);
    }
    {
        using AP=AdvancedPage;
        auto saved=test.draft;
        auto& cfg=test.draft.display;
        auto changedBadge=[&]{return test.homeModified();};
        objectClick(test.homeToggle);assert(!cfg.enabled && test.unsaved() && changedBadge());
        objectClick(test.homeToggle);assert(cfg.enabled && !test.unsaved());
        assert(!changedBadge());
        objectClick(test.categoryTile(0));assert(test.homePage==1);objectClick(test.placePreview);
        for(int i=0;i<9;++i){
            objectClick(test.placePreset(i));
            assert(cfg.x==float(i%3)*.5f && cfg.y==float(i/3)*.5f && cfg.pivotX==cfg.x && cfg.pivotY==cfg.y && !cfg.dx && !cfg.dy);
        }
        objectClick(test.homeBack);objectClick(test.placeCamera);assert(test.placementRows()==5);
        for(int i=0;i<9;++i){
            objectClick(test.placePreset(i));
            assert(cfg.cameraSeparate && cfg.cameraX==float(i%3)*.5f && cfg.cameraY==float(i/3)*.5f);
        }
        objectClick(test.homeBack);objectClick(test.placeCensus);assert(!test.advanced.active && test.placementRows()==2);
        objectClick(test.placePreset(6));assert(cfg.census.x==0 && cfg.census.y==100 && cfg.x==1);
        objectClick(test.homeReset);objectClick(test.placeSpecies);assert(test.advanced.tab==AP::speciesTab);
        objectClick(AP::toolsButton);objectClick(AP::section(0));assert(test.advanced.tab==AP::speciesTab);
        objectClick(AP::back);assert(!test.advanced.active && test.homePage==1 && test.editingPlacement());
        objectClick(test.placePreset(8));
        objectClick(test.placeSpecies);assert(test.advanced.tab==AP::speciesTab);
        auto& ids=test.censusList();
        auto& o=cfg.census;
        for(int k=1;k<=3;++k){
            objectClick(test.censusGroup(k));objectClick(test.censusFooter(4));
            assert(o.other && o.excluded.count()==test.censusList(k).size());
            for(auto id:ids)assert(o.excluded[id]==(ty::all[id].group==ty::Friendly+k-1));
            objectClick(test.censusFooter(3));assert(o.excluded.none());
        }
        objectClick(test.censusGroup(0));
        objectClick(test.censusFooter(4));
        assert(o.excluded.count()==ids.size() && !o.other);
        int last=0;
        for(size_t i=0;i<ids.size();++i){
            if(i && i%8==0){objectClick(test.censusFooter(2));++last;assert(test.advanced.speciesPage==last);}
            objectClick(AP::focusCell(i%8+2));assert(!o.excluded[ids[i]] && o.excluded.count()==ids.size()-i-1);
        }
        objectClick(test.censusFooter(2));assert(!test.advanced.speciesPage);
        objectClick(test.censusFooter(0));assert(test.advanced.speciesPage==last);
        objectClick(test.censusFooter(3));assert(o.excluded.none() && o.other);
        objectClick(test.censusFooter(4));assert(o.excluded.count()==ids.size() && !o.other);
        objectClick(AP::back);assert(test.homePage==1 && !test.advanced.active);
        objectClick(test.homeBack);objectClick(test.homeBack);
        objectClick(test.categoryTile(3));objectClick(test.homeTile(3));
        for(int i:{1,2,0}){objectClick(AP::censusMode(i));assert(test.advanced.tab==AP::censusTab && o.mode==i);}
        for(int i:{0,2,1}){objectClick(AP::censusUnit(i));assert(o.unit==i);}
        objectClick(test.censusStep(8,true));assert(o.rows==8);
        objectClick(AP::focusCell(9));assert(test.advanced.tab==AP::speciesTab);
        objectClick(AP::back);assert(test.advanced.active && test.advanced.tab==AP::censusTab);
        for(int i=0;i<2;++i){
            auto r=AP::focusCell(i);
            for(int j=0;j<105;++j)test.clickCensus({r.x+21,r.y+10},1);
        }
        assert(o.x==100 && o.y==100 && o.radius==32 && o.vertical==16);
        peek::Settings back;back.apply(test.values());assert(back.layout.census==o);
        objectClick(AP::back);assert(!test.advanced.active && test.homePage==4);
        objectClick(test.homeBack);assert(!test.homePage);
        test.draft=saved;test.nav.changes.clear();
        std::cout<<"PASS: "<<ids.size()<<" species, all pages, all presets, settings round-trip\n";
        test.homeStatus.reset();test.advanced={};
    }
    {
        using AP=AdvancedPage;
        std::map<int,int> unique;
        for(int page=2;page<=test.categoryCount;++page)for(int i=0;i<test.homeSlots;++i){
            auto d=test.routeHome(page,i);
            if(!d.name)continue;
            assert(d.page!=AP::keyTab && unique.emplace(d.page,i).second);
        }
        assert(unique.count(AP::toolsTab)==1);
        assert(test.routeHome(2,6).page==AP::appearanceTab);
        assert(!test.routeHome(3,0).name && test.routeHome(4,1).page==AP::focusTab && test.routeHome(4,5).page==AP::villageTab);
        assert(test.routeHome(2,8).page==AP::mobInfoTab);
        for(int j=0;j<6;++j)assert(test.routeHome(4,j).name);
        objectClick(test.categoryTile(1));objectClick(test.homeTile(1));
        auto& a=test.advanced;assert(a.tab==AP::toolsTab && a.groupCount()==8);
        a.turn(-1);assert(a.page==7);a.turn(1);assert(a.page==0);
        auto& l=test.draft.display;auto old=l;
        int listed=0;
        a.visible([&](int idx,Rect){assert(a.listed(AP::toolIds[idx]));++listed;});
        assert(listed==9);
        for(int i=0;i<2;++i){
            auto r=AP::option(7+i,0);objectClick(r);
            assert(AP::toolOn(l,i+58)!=AP::toolOn(old,i+58));
            objectClick(AP::undoButton);assert(AP::toolOn(l,i+58)==AP::toolOn(old,i+58));
        }
        objectClick(AP::back);objectClick(test.homeBack);
        HudLayout e;e.selected=true;e.w=480;e.h=280;
        auto point=[](Rect r){return peek::Pointer{r.x+r.w/2,r.y+r.h/2};};
        for(int i:{1,2}){
            auto box=e.panel(l,i);auto p=point(e.bounds(box));
            assert(e.press(l,p) && e.target==i && e.moving());
            e.follow(l,{p.x-78,p.y+29},true);e.key(l,27,false);
            assert(e.panel(l).x==box.x && e.panel(l).y==box.y);
            assert(e.press(l,p));e.release(l,{p.x-78,p.y+29},true);
            assert(e.panel(l).x<box.x && l.x==old.x);
        }
        assert(l.census.x!=old.census.x && l.cameraHintY>=0);
        for(int i:{3,4}){
            auto g=e.panel(l,i);
            auto p=peek::Pointer{g.x+12,g.y+9};
            auto other=e.panel(l,7-i);
            assert(e.press(l,p) && e.target==i && e.moving());
            e.release(l,{p.x+96,p.y+45},true);
            assert(e.panel(l,i).x>g.x && e.panel(l,i).y>g.y);
            assert(e.panel(l,7-i).x==other.x && e.panel(l,7-i).y==other.y);
        }
        peek::Settings reload;reload.apply(test.values());
        assert(reload.layout.cameraHintY==l.cameraHintY && reload.layout.census.x==l.census.x && reload.layout.lockBar==l.lockBar && reload.layout.surveyPanel==l.surveyPanel);
        reload.apply({{"capacity",false}});assert(!reload.layout.highlightMatches);
        l=old;test.nav.changes.clear();
        test.viewportW=480;test.viewportH=280;
        objectClick(test.categoryTile(0));
        for(auto r:{test.placeSurvey,test.placeLock}){
            objectClick(r);assert(test.editingPlacement());objectClick(test.placePreset(8));
            auto& anchor=r.x==test.placeSurvey.x?l.surveyPanel:l.lockBar;
            assert(anchor.x==100 && anchor.y==100);
            objectClick(test.homeUndo);assert(anchor.y==-1);objectClick(test.homeBack);
        }
        objectClick(test.placeBoth);
        assert(test.inEditor && test.beforeArrange && !test.editor.camera);
        auto& hud=test.editor;
        for(int i:{1,2,0}){
            auto g=hud.panel(l,i);
            auto p=i?point(hud.bounds(g)):peek::Pointer{g.x+5,g.y+8};
            auto q=peek::Pointer{p.x-24,p.y+12};
            test.dialogLeft(p,true);assert(hud.target==i && hud.moving());
            test.dialogLeft(q,false);assert(!hud.moving() && hud.panel(l,i).x<g.x);
        }
        test.dialogLeft(point(hud.parts(l).done),true);assert(!test.inEditor);
        assert(l.census.x!=old.census.x && l.cameraHintY>=0 && l.x!=old.x);
        objectClick(test.homeUndo);assert(l.x==old.x && l.census.x==old.census.x && l.cameraHintY==old.cameraHintY);
        objectClick(test.placeCamera);objectClick(test.placeDrag);
        assert(test.inEditor && hud.camera);
        auto g=hud.panel(l);auto p=peek::Pointer{g.x+4,g.y+9};
        test.dialogLeft(p,true);hud.follow(l,{p.x+68,p.y+31},true);
        assert(hud.key(l,27,false) && !l.cameraSeparate && l.cameraX==old.cameraX);
        test.dialogLeft(p,true);test.dialogLeft({p.x+68,p.y+31},false);
        assert(l.cameraSeparate && l.x==old.x && l.y==old.y && l.scale==old.scale);
        assert(std::abs(hud.panel(l).x-g.x-68)<1);
        assert(hud.wheel(l,point(hud.parts(l).tag),1) && l.cameraScale>old.scale && l.scale==old.scale);
        auto projected=l;projected.useCameraPlacement();
        assert(hud.panel(l).x==e.panel(projected,0).x && hud.panel(l).y==e.panel(projected,0).y);
        test.dialogLeft(point(hud.parts(l).done),true);assert(!test.inEditor);
        objectClick(test.homeUndo);assert(!l.cameraSeparate && l.cameraScale==old.cameraScale);
        objectClick(test.homeBack);objectClick(test.homeBack);
        assert(test.homePage==0);
        auto searchFor=[&](const char* text){
            objectClick(test.homeSearch);assert(test.advanced.active);
            test.nav.query=text;test.nav.filter(l);
            assert(!test.nav.hits.empty());
            objectClick(Integration::Navigator::row(0));
        };
        searchFor("海底神殿");
        assert(test.homePage==4 && test.advanced.tab==AP::hsaTab);
        objectClick(AP::back);assert(test.homePage==4 && !test.advanced.active);
        objectClick(test.homeBack);
        searchFor("灵魂出窍距离提示");
        assert(test.homePage==1 && !test.inEditor && test.placement==Integration::Placement::Camera);
        auto hintX=test.editPosition(3);auto hintY=test.editPosition(4);
        for(auto r:{hintX,hintY})objectClick({r.x+183,r.y,22,r.h});
        assert(l.cameraHintX==old.cameraHintX+1 && l.cameraHintY==l.defaultHintPercent(test.viewportH)+1);
        assert(l.cameraX==old.cameraX && l.cameraSeparate==old.cameraSeparate);
        objectClick(test.homeUndo);objectClick(test.homeUndo);
        assert(l.cameraHintX==old.cameraHintX && l.cameraHintY==old.cameraHintY);
        objectClick(test.homeBack);objectClick(test.homeBack);assert(test.homePage==0);
        test.nav={};
    }
    // Replay legacy control events below without exposing a second menu in the game.
    test.homePage=-1;
    objectClick(ObjectPage::entry);
    assert(test.objects.active && test.objects.group==ty::Storage && test.draft.display.filters.disabled==ty::initialDisabled);
    assert(!test.draft.display.filters.needsTargetCheck());
    objectClick(ObjectPage::tab(ty::Status));
    objectClick(ObjectPage::on);
    assert(test.draft.display.filters.allows("mob_spawn"));
    // Hit each real cell and each group action. Verify that changing the
    // compact subpage never edits a field in the underlying main form.
    size_t rows=0;
    for(int group=0;group<ty::Count;++group){
        objectClick(ObjectPage::tab(group));
        assert(test.objects.group==group);
        auto& filters=test.draft.display.filters;
        std::bitset<ty::count> current;
        for(int sub=0;sub<test.objects.pages();++sub){
        if(sub)objectClick(ObjectPage::next);
        test.objects.each([&](size_t i,Rect r){
            assert(ty::all[i].group==group && !current[i]);
            assert(r.x>ObjectPage::tab(group).x+ObjectPage::tab(group).w);
            assert(r.x+r.w<404 && r.y+r.h<ObjectPage::back.y);
            current[i]=true;
            auto star=ObjectPage::star(r),name=ObjectPage::objectName(r);
            assert(star.w>=25 && star.h==r.h && star.x+star.w<name.x && name.x+name.w<r.x+109);
            auto& favorites=test.draft.display.favorites;
            objectClick({star.x+star.w-3,star.y+1,2,2});
            assert(favorites.count()==1 && favorites[i] && filters.disabled.none());
            objectClick({star.x+1,star.y+star.h-3,2,2});
            assert(favorites.none() && filters.disabled.none());
            objectClick(r);
            if(ty::family(i)){
                auto& page=test.objects;
                auto beforePage=page.page;
                assert(page.nested() && page.familyIndex==i && filters.disabled.none());
                int count=0;
                page.eachMaterial([&](size_t v,Rect cell){
                    ++count;
                    auto id=peek::controls::variants[v].id;
                    assert(cell.y>ObjectPage::up.y+ObjectPage::up.h && cell.y+cell.h<ObjectPage::back.y);
                    assert(ty::Filter::parent(v)==i && filters.allows(id));
                    objectClick(cell);
                    assert(!filters.allows(id) && filters.needsTargetCheck() && filters.materialOff.count()==1);
                    for(auto const& sibling:peek::controls::variants)assert(filters.allows(sibling.id)==(sibling.id!=id));
                    peek::Settings check;
                    check.apply(test.values());
                    assert(check.layout.filters.materialOff==filters.materialOff);
                    objectClick(cell);
                    assert(filters.allows(id) && filters.materialOff.none());
                });
                assert(count==(i==ty::buttonIndex?15:17));
                objectClick(ObjectPage::off);
                assert(filters.disabled[i] && filters.materialOff.none());
                peek::Settings legacy;legacy.apply(test.values());
                auto child=i==ty::buttonIndex?0u:unsigned(peek::controls::plates);
                legacy.layout.filters.setMaterial(child,false);
                assert(legacy.layout.filters.materialEnabled(child) && legacy.layout.filters.materialOff.count()==count-1);
                objectClick(ObjectPage::on);
                objectClick(ObjectPage::back);
                assert(page.active && !page.nested() && page.page==beforePage && filters.disabled.none());
                objectClick(r);page.key(27,test.draft.display);
                assert(page.active && !page.nested() && page.page==beforePage);
                return;
            }
            assert(filters.disabled.count()==1 && filters.disabled[i]);
            objectClick(r);assert(filters.disabled.none());
        });
        }
        assert(current.any());
        rows+=current.count();
        objectClick(ObjectPage::off);assert(filters.disabled==current);
        objectClick(ObjectPage::on);assert(filters.disabled.none());
    }
    assert(rows==ty::count);
    std::cout<<"PASS: 32 material switches, group defaults, settings persistence, back and Escape\n";
    assert(ObjectPage::starred.w==66 && ObjectPage::starred.h==20);
    assert(ObjectPage::clear.x+ObjectPage::clear.w<ObjectPage::starred.x);
    assert(ObjectPage::starred.x+ObjectPage::starred.w<ObjectPage::previous.x);
    for(float k:{.25f,.5f,.75f,1.f,1.5f}){
        float area[2]{};
        Rect bounds{12*k,17*k,25*k,23*k};
        for(int marked:{0,1})ObjectPage::drawStar(bounds,marked,[&](Rect pixel){
            assert(pixel.w>0 && pixel.h>0 && pixel.x>=bounds.x && pixel.y>=bounds.y);
            assert(pixel.x+pixel.w<=bounds.x+bounds.w && pixel.y+pixel.h<=bounds.y+bounds.h);
            area[marked]+=pixel.w*pixel.h;
        });
        assert(area[0]>0 && area[1]>area[0]);
    }
    objectClick({ObjectPage::starred.x+1,ObjectPage::starred.y+2,3,3});
    assert(test.objects.stars && !test.objects.searching);
    objectClick(ObjectPage::starred);
    assert(!test.objects.stars);
    std::cout<<"PASS: enlarged star hit edges on all objects, inactive and saved pixel art, favorites filter\n";
    objectClick(ObjectPage::tab(ty::Devices));
    ll::event::MouseInputEvent previous{4,1,0,0};
    test.mouse(previous);test.process();
    assert(previous.stopped && test.objects.group==ty::Storage);
    objectItem("double_chest");
    ll::event::KeyInputEvent back{};
    test.keyboard(back);test.process();
    assert(back.stopped && !test.objects.active && test.opened && !test.listening && !test.inEditor);
    assert(test.draft.display.filters.allows("minecraft:chest") && !test.draft.display.filters.allows("minecraft:chest",false,true));
    assert(test.draft.display.x==.4f && test.draft.display.enabled && test.draft.display.scale==peek::Layout{}.scale);
    click(Header);click(Key);click(Cancel);assert(test.opened && test.confirmingExit);
    test.keyboard(back);test.process();assert(test.opened && !test.confirmingExit);
    assert(test.unsaved());
    click(Cancel);objectClick(exitRow(2));assert(test.opened && !test.confirmingExit);
    click(Cancel);objectClick(exitRow(1));assert(!test.opened);
    std::string raw;std::getline(std::ifstream(path),raw);assert(original==raw);
    hit(test.geo.entry);click(Header);click(Key);click(Size);click(Progress);click(Colors);
    assert(!test.draft.display.showProgress && !test.draft.display.adaptiveColors);
    assert(test.draft.display.filters.disabled==ty::initialDisabled && !test.objects.active);
    objectClick(ObjectPage::entry);objectClick(ObjectPage::tab(ty::Status));
    for(int i=1;i<test.objects.pages();++i)objectClick(ObjectPage::next);
    objectItem("mob_spawn");
    assert(test.draft.display.filters.allows("mob_spawn"));
    objectClick(ObjectPage::tab(ty::Storage));objectItem("double_chest");
    assert(test.draft.value(Distance)==15);
    auto clickRange=[&]{
        objectClick(ObjectPage::range);
        auto r=test.geo.map(ObjectPage::range);
        ll::event::MouseInputEvent e{1,0,int((r.x+r.w*.5f)/test.invScale),int((r.y+r.h*.5f)/test.invScale)};
        test.mouse(e);assert(test.number.active() && !test.number.down);
    };
    auto typeRange=[&](int k){ll::event::KeyInputEvent e{false,k};test.keyboard(e);assert(e.stopped);};
    clickRange();typeRange('9');typeRange('9');typeRange(13);
    assert(test.objects.active && test.draft.value(Distance)==64);
    clickRange();typeRange('0');typeRange(13);assert(test.draft.value(Distance)==1);
    clickRange();typeRange('3');typeRange('1');typeRange(13);
    ll::event::MouseInputEvent farther{4,1,0,0};
    test.mouse(farther);assert(farther.stopped && test.draft.value(Distance)==32);
    objectClick(ObjectPage::minus);assert(test.draft.value(Distance)==31);
    objectClick(ObjectPage::plus);assert(test.draft.value(Distance)==32);
    test.number.begin(test.draft,Distance,0);test.number.release(test.draft,10,false);
    assert(test.draft.value(Distance)==37);
    test.number.begin(test.draft,Distance,0);test.number.release(test.draft,-10,false);
    assert(test.draft.value(Distance)==32);
    auto& objects=test.objects;
    auto& prefs=test.draft.display;
    auto starItem=[&](std::string_view id){
        Rect r{};
        objects.each([&](size_t i,Rect cell){if(ty::all[i].id==id)r=ObjectPage::star(cell);});
        assert(r.w>0);objectClick(r);
    };
    objectClick(ObjectPage::search);
    for(char c:std::string("REDSTONE_WIRE"))typeRange(c=='_'?189:c);
    assert(objects.query=="redstone_wire" && objects.total==1);
    starItem("redstone_wire");
    assert(prefs.favorites.count()==1 && prefs.filters.disabled.count()==1);
    objectClick(ObjectPage::clear);objectClick(ObjectPage::search);
    objects.insert("胡萝卜",prefs);
    assert(objects.total==1 && ty::all[objects.list[0]].id=="carrots");
    typeRange(8);assert(objects.query=="胡萝");
    typeRange(46);objects.insert("minecraft:powered_comparator",prefs);
    assert(objects.total==1 && ty::all[objects.list[0]].id=="unpowered_comparator");
    typeRange(46);objects.insert("minecraft:red_shulker_box",prefs);
    assert(objects.total==1 && ty::all[objects.list[0]].id=="shulker_box");
    typeRange(46);typeRange('E');
    assert(objects.total>ObjectPage::perPage && objects.page==0);
    objectClick(ObjectPage::next);assert(objects.page==1);
    objectClick(ObjectPage::previous);assert(objects.page==0);
    objectClick(ObjectPage::clear);objectClick(ObjectPage::starred);
    assert(objects.stars && objects.total==1);
    objectItem("redstone_wire");assert(!prefs.filters.allows("minecraft:redstone_wire"));
    objectItem("redstone_wire");objectClick(ObjectPage::starred);
    objectClick(ObjectPage::fold(ty::Plants));
    assert(prefs.collapsed[ty::Plants] && objects.total==0);
    objectClick(ObjectPage::tab(ty::Crops));
    objects.scroll(1,prefs);assert(objects.group==ty::Machinery);
    objects.scroll(-1,prefs);assert(objects.group==ty::Crops);
    objectClick(ObjectPage::tab(ty::Plants));assert(!prefs.collapsed[ty::Plants] && objects.total>0);
    objectClick(ObjectPage::fold(ty::Plants));
    objectClick(ObjectPage::tab(ty::Machinery));objectItem("unpowered_repeater");
    assert(!prefs.filters.allows("minecraft:powered_repeater") && prefs.filters.allows("minecraft:powered_comparator"));
    objectItem("unpowered_repeater");
    std::cout<<"PASS: Chinese and ID search, Unicode backspace, pagination, favorites and folding, powered device aliases\n";
    objectClick(ObjectPage::tab(ty::Crops));objectItem("carrots");
    objectClick(ObjectPage::tab(ty::Friendly));objectItem("cow");
    objectClick(ObjectPage::off);objectClick(ObjectPage::on);
    assert(test.draft.display.filters.disabled.count()==2);
    objectItem("cow");
    objectClick(ObjectPage::tab(ty::Status));objectItem("last_seen");
    objectClick(ObjectPage::back);
    assert(test.opened && !test.objects.active && !test.number.active());
    using Adv=AdvancedPage;
    objectClick(Adv::entry);
    assert(test.advanced.active && !test.inEditor && !test.objects.active);
    {
#include "menu_nav_fixture.inc"
#include "menu30_fixture.inc"
#include "menu_shortcuts_fixture.inc"
        auto orig=prefs;
        objectClick(Adv::toolsButton);
        assert(test.advanced.tab==Adv::toolsTab);
        static_assert(std::size(Adv::functions)==57);
        constexpr auto retired=peek::extra::bit(1)|peek::extra::bit(5);
        {
            auto t=prefs.tools;
            assert(!(t.flags&retired));
            t.flip(1);t.flip(5);
            assert(!(t.flags&retired));
            t.flags|=retired;
            assert(!t.on(1) && !t.on(5));
            assert(!(peek::Settings::toolkitValues(t)["flags"].get<uint64_t>()&retired));
        }
        static_assert(peek::extra::bit(53)==0);
        static_assert(peek::extra::bit(54)==0 && Adv::toolIds[28]==54 && Adv::start[4]-Adv::start[3]==7 && Adv::start[8]==57);
        static_assert(peek::extra::bit(55)==0 && Adv::toolIds[29]==55);
        {
            using T=peek::extra::Tools;
            auto fresh=T{};
            assert(fresh.overheadHealth && fresh.preferPreviewHealth && fresh.barAvoid && !fresh.barInjuredOnly);
            assert(fresh.barMode==1 && fresh.barRange==32 && fresh.barLimit==48 && fresh.barScale==60);
            assert(fresh.barFeatures==T::Numbers && fresh.barTint==5 && fresh.barGroups==15);
            peek::Settings check;
            check.apply(nlohmann::json::parse(R"cfg(FACTORY_CONFIG_JSON)cfg"));
            assert(check.layout.tools==fresh);
            check.apply({{"enabled",true}});
            assert(check.layout.tools==T::storageDefaults());
            nlohmann::json encoded;
            check.layout.tools=fresh;
            peek::Settings::writeValues(encoded,check.layout,164,75,0);
            check.apply(encoded);assert(check.layout.tools==fresh);
            check.layout.tools=T::storageDefaults();
            peek::Settings::writeValues(encoded,check.layout,164,75,0);
            assert(!encoded.contains("toolkit"));
            check.apply(encoded);assert(check.layout.tools==T::storageDefaults());
        }
        {
            // Check every pair of visible extensions in all four states.
            // Vary unrelated flags at the same time to catch bit collisions.
            peek::Settings check;
            unsigned cases=0;
            for(int i=0;i<57;++i)for(int j=i+1;j<57;++j)for(int state=0;state<4;++state){
                auto layout=prefs;
                auto& t=layout.tools;
                int a=Adv::toolIds[i],b=Adv::toolIds[j];
                if(Adv::toolOn(layout,a)!=bool(state&1))Adv::flipTool(layout,a);
                if(Adv::toolOn(layout,b)!=bool(state&2))Adv::flipTool(layout,b);
                assert(Adv::toolOn(layout,a)==bool(state&1) && Adv::toolOn(layout,b)==bool(state&2));
                for(int k=0;k<int(std::size(peek::FocusOptions::fields));++k)
                    layout.focus.*peek::FocusOptions::fields[k]=bool((cases>>(k%12))&1);
                nlohmann::json encoded;
                peek::Settings::writeValues(encoded,layout,164,75,0);
                check.apply(encoded);
                assert(check.layout.tools==t && check.layout.focus==layout.focus);
                assert(Adv::toolOn(check.layout,a)==bool(state&1) && Adv::toolOn(check.layout,b)==bool(state&2));
                ++cases;
            }
            assert(cases==6384);
            std::cout<<"PASS: 6384 extension-pair round trips, 4096 lock/area combinations and 1024 HSA combinations\n";
        }
        prefs.tools=peek::extra::Tools::storageDefaults();
        assert(!prefs.tools.on(53) && !prefs.tools.on(54) && !prefs.tools.on(55));
        for(int i=0;i<57;++i){
            int pg=test.advanced.page;
            if(i==Adv::start[pg+1]){objectClick(Adv::next);++pg;}
            auto mask=prefs.tools.flags;
            auto r=Adv::option(i-Adv::start[pg],pg);
            assert(r.y>=78 && r.y+r.h<=216);
            objectClick(r);
            int k=Adv::order[i];int id=k>=53?k+3:k<3?k+2:k<23?k+3:k==23?53:k<28?k+2:k==28?54:k==29?55:k;
            assert(Adv::toolIds[k]==id && prefs.tools.flags==(mask^peek::extra::bit(id)));
            assert(prefs.tools.on(53)==(i>=27));
            assert(prefs.tools.on(54)==(i>=55));
            assert(prefs.tools.on(55)==(i>=56));
            for(int j=Adv::start[pg];j<i;++j){
                auto other=Adv::option(j-Adv::start[pg],pg);
                assert(r.x+r.w<=other.x || other.x+other.w<=r.x || r.y+r.h<=other.y || other.y+other.h<=r.y);
            }
        }
        assert(test.advanced.page==7);
        objectClick(Adv::section(Adv::effectsTab));objectClick(Adv::tuneEntry);assert(test.advanced.tab==Adv::tuneTab);
        auto x=prefs.tools.places[0][0];objectClick(Adv::adjust(0));assert(prefs.tools.places[0][0]==x-1);
        auto fade=prefs.tools.times[0];objectClick(Adv::adjust(1));assert(prefs.tools.times[0]==fade-5);
        nlohmann::json saved;peek::Settings::writeValues(saved,prefs,164,75,0);
        peek::Settings reloaded;reloaded.apply(nlohmann::json::parse(saved.dump()));
        assert(reloaded.layout.tools==prefs.tools && !saved["toolkit"].contains("search"));
        assert(saved.at("toolkit").at("preferPreviewHealth")==true);
        assert(saved.at("toolkit").at("overheadHealth")==true);
        auto previous=saved;previous["toolkit"].erase("overheadHealth");
        reloaded.apply(previous);
        assert(!reloaded.layout.tools.on(55) && reloaded.layout.tools.on(54));
        previous["toolkit"].erase("preferPreviewHealth");
        reloaded.apply(previous);
        assert(!reloaded.layout.tools.on(54) && reloaded.layout.tools.on(53));
        saved["toolkit"]["search"]="dirt";
        saved["toolkit"]["flags"]=prefs.tools.flags|retired;
        reloaded.apply(nlohmann::json::parse(saved.dump()));
        assert(reloaded.layout.tools==prefs.tools);
        peek::Settings::writeValues(saved,reloaded.layout,164,75,0);
        assert(!saved["toolkit"].contains("search") && saved["toolkit"]["flags"]==prefs.tools.flags);
        prefs=orig;objectClick(Adv::section(0));
        {
            auto& a=test.advanced;
            auto previousTools=prefs.tools;
            objectClick(Adv::mobInfoEntry);assert(a.tab==Adv::mobInfoTab);
            for(int i=0;i<7;++i){
                objectClick(Adv::barChoice(i));
                if(i<5)assert(prefs.tools.mobInfo==(previousTools.mobInfo^(1<<i)));
                if(i==5)assert(prefs.filters.allows("mob_retention",true)!=orig.filters.allows("mob_retention",true));
                if(i==6)assert(prefs.tools.on(28)!=previousTools.on(28));

                objectClick(Adv::barChoice(i));
            }
            assert(previousTools==prefs.tools);
            objectClick(Adv::back);assert(a.tab==0);
            objectClick(Adv::barsEntry);assert(a.tab==Adv::barsTab);
            objectClick(Adv::barStyleEntry);assert(a.tab==Adv::barStyleTab);objectClick(Adv::priorityEntry);assert(prefs.tools.on(54)!=previousTools.on(54));objectClick(Adv::priorityEntry);
            typeRange(27);assert(a.tab==Adv::barsTab);
            if(prefs.tools.overheadHealth){objectClick(Adv::barsSwitch);assert(!prefs.tools.overheadHealth);}
            objectClick(Adv::barsSwitch);objectClick(Adv::injuredSwitch);assert(prefs.tools.barInjuredOnly);objectClick(Adv::injuredSwitch);assert(!prefs.tools.barInjuredOnly);objectClick(Adv::avoidSwitch);objectClick(Adv::displayMode(2));
            assert(prefs.tools.overheadHealth && !prefs.tools.barAvoid && prefs.tools.barMode==2);
            for(int i=0;i<4;++i){
                if(i==3){
                    objectClick(Adv::back);assert(a.tab==0);
                    objectClick(Adv::toolsButton);objectClick(Adv::groupButton);
                    assert(a.choosingGroup);objectClick(Adv::groupItem(0));assert(a.onGroup(0));
                }
                auto r=Adv::tweak(i);
                auto& value=Adv::parameter(prefs.tools,i);
                int before=value;
                objectClick({r.x+167,r.y,20,r.h});assert(value==before+Adv::step[i]);
                objectClick({r.x+99,r.y,20,r.h});assert(value==before);
                a.nudge(prefs.tools,i,-999);assert(value==Adv::low[i]);
                a.nudge(prefs.tools,i,999);assert(value==Adv::high[i]);
            }
            peek::Settings cfg;cfg.apply(test.values());assert(cfg.layout.tools==prefs.tools);
            objectClick(Adv::groupButton);objectClick(Adv::groupItem(7));assert(a.onGroup(7));
            objectClick(Adv::barsShortcut);assert(a.tab==Adv::barsTab);typeRange(27);assert(a.onGroup(7));
            objectClick(Adv::mobInfoShortcut);assert(a.tab==Adv::mobInfoTab);typeRange(27);assert(a.onGroup(7));
            assert(Adv::canReset(prefs.tools,55));
            auto barRow=Adv::option(56-Adv::start[7],7);
            auto changed=prefs.tools;
            objectClick(Adv::resetBox(barRow));assert(!Adv::canReset(prefs.tools,55));
            assert(prefs.tools.fullPercent==changed.fullPercent && prefs.tools.mobInfo==changed.mobInfo);
            objectClick(Adv::undoButton);assert(prefs.tools==changed);
            objectClick(Adv::resetCategory);assert(!Adv::canReset(prefs.tools,55));
            objectClick(Adv::undoButton);assert(prefs.tools==changed);
            mask=1;typeRange('F');mask=0;assert(a.typing);
            for(char c:std::string("XUETIAO"))typeRange(c);
            assert(a.matches==1 && Adv::toolIds[a.results[0]]==55);
            objectClick(Adv::option(0,0));assert(!prefs.tools.overheadHealth);
            typeRange(27);assert(a.query.empty() && !a.typing && a.active);
            objectClick(Adv::searchBox);a.search("村民",Lang::Chinese);assert(a.matches>=7);
            typeRange(8);assert(a.query=="村");typeRange(46);assert(a.query.empty());
            a.search("HEALTH",Lang::Chinese);assert(a.matches>=2);
            objectClick(Adv::searchClear);assert(a.query.empty());
            for(int n=0;n<5;++n)for(int i=0;i<57;++i){
                a.endSearch();
                a.search(tr::word(Adv::functions[i],Lang(n)),Lang(n));
                bool found=false;
                for(int j=0;j<a.pages();++j){
                    a.visible([&](int index,Rect r){found|=index==i;assert(r.y+r.h<217);});
                    a.turn(1);
                }
                if(!found)std::cerr<<"Unmatched tool "<<i<<" in "<<n<<" ["<<a.query<<"]\n";
                assert(found);
            }
            a.endSearch();a.page=0;
            prefs=orig;objectClick(Adv::section(0));
            std::cout<<"PASS: category jump, tool search in five languages, pinyin, HP modes, limits, capacity and persistence\n";
        }
        std::cout<<"PASS: 57 switch hitboxes, 10 groups, placement, timings, legacy flags migration\n";
    }
    for(int mode:{1,2,0,2}){
        objectClick(Adv::mode(mode));
        assert(prefs.viewMode==mode);
    }
    objectClick(Adv::toggle(0));objectClick(Adv::toggle(1));objectClick(Adv::toggle(2));
    assert(!prefs.capacity && !prefs.machineDetails && prefs.diagnostics);
    objectClick(Adv::pin);typeRange('K');
    assert(test.advanced.listenPin && !test.advanced.message.empty() && prefs.pinKey=='Y');
    auto menuCfg=std::filesystem::path{"modmenu-be-fixture.json"};
    std::ofstream(menuCfg)<<R"({"hotkey":119})";
    test.conflicts.connect({},menuCfg);
    typeRange(119);
    assert(test.advanced.listenPin && test.advanced.message.find("ModMenuBE")!=std::string::npos && prefs.pinKey=='Y');
    assert(test.duplicateKey(2,{'Y'})<0);
    test.conflicts.connect({});
    typeRange(27);assert(!test.advanced.listenPin && test.advanced.active);
    objectClick(Adv::unbind);assert(prefs.pinKey==0);
    objectClick(Adv::pin);typeRange('Z');
    assert(!test.advanced.listenPin && prefs.pinKey=='Z');
    objectClick(Adv::section(Adv::effectsTab));
    assert(test.advanced.tab==Adv::effectsTab && prefs.villageLine && prefs.transition==1);
    assert(prefs.villageKey=='J' && !test.linkStatus('J').blocked);
    objectClick(Adv::linkKey);
    for(int key:{75,90,115,87}){
        typeRange(key);assert(test.advanced.listenLink && !test.advanced.message.empty() && prefs.villageKey=='J');
    }
    typeRange(27);assert(!test.advanced.capturing() && test.advanced.active);
    objectClick(Adv::linkClear);assert(!prefs.villageKey);
    objectClick(Adv::linkKey);typeRange('B');assert(prefs.villageKey=='B');
    assert(test.pinStatus('B').blocked && test.flightStatus('B').blocked);
    objectClick(Adv::linkKey);typeRange('J');assert(prefs.villageKey=='J');
    assert(prefs.creakingLine);
    objectClick(Adv::heartLink);assert(!prefs.creakingLine && prefs.villageLine);
    objectClick(Adv::tracking);assert(!prefs.villageLine && !prefs.creakingLine);
    objectClick(Adv::heartLink);assert(prefs.creakingLine && !prefs.villageLine);
    {
        peek::Settings migrated;
        migrated.apply(nlohmann::json{{"villageLine",false}});
        assert(!migrated.layout.creakingLine);
        nlohmann::json cfg;
        peek::Settings::writeValues(cfg,prefs,164,'K',0);
        assert(cfg.at("creakingLine")==true && cfg.at("villageLine")==false);
        migrated.apply(cfg);
        assert(migrated.layout.creakingLine && !migrated.layout.villageLine);
    }
    objectClick(Adv::tracking);assert(prefs.villageLine);
    objectClick(Adv::colorPage);assert(test.advanced.tab==Adv::colorTab);
    for(int row=0;row<peek::Preferences::linkCount;++row)for(int i=0;i<int(std::size(Adv::links));++i){
        auto old=prefs;objectClick(Adv::swatch(row,i));assert(prefs.linkColor(row)==Adv::links[i]);
        for(int other=0;other<peek::Preferences::linkCount;++other)if(row!=other)assert(old.linkColor(other)==prefs.linkColor(other));
    }
    objectClick(Adv::resetColors);
    for(int row=0;row<peek::Preferences::linkCount;++row)assert(prefs.linkColor(row)==peek::Preferences{}.linkColor(row));
    assert(prefs.creakingColor==0xffcb70 && prefs.heartColor==0xffad45);
    for(int row=0;row<peek::Preferences::linkCount;++row){
        assert(!overlaps(Adv::colorRow(row),Adv::resetColors));
        for(int j=0;j<int(std::size(Adv::links));++j){
            auto sq=Adv::swatch(row,j);
            assert(sq.x+sq.w<=393 && sq.y+sq.h+2<=Adv::back.y && !overlaps(sq,Adv::colorRow(row)));
            if(row)assert(!overlaps(sq,Adv::swatch(row-1,j)));
        }
    }
    objectClick(Adv::back);assert(test.advanced.tab==Adv::effectsTab);
    assert(peek::linkWidthCount==4 && peek::firstLinkWidth==1 && peek::Preferences{}.villageWidth==2);
    objectClick(Adv::sightEntry);assert(test.advanced.tab==Adv::sightTab);
    for(int i=0;i<peek::linkWidthCount;++i){
        auto stroke=test.sightWidth(i);
        assert(stroke.x+stroke.w<=397 && (i==0 || !overlaps(stroke,test.sightWidth(i-1))));
        objectClick(stroke);assert(prefs.villageWidth==i+1);
    }
    objectClick(Adv::back);assert(test.advanced.tab==Adv::effectsTab);
    for(int i=1;i<=2;++i){objectClick(Adv::transition(i));assert(prefs.transition==i);
        objectClick(Adv::animations);assert(!prefs.transition);
        objectClick(Adv::transition(3-i));assert(!prefs.transition);
        objectClick(Adv::animations);assert(prefs.transition==i);
    }
    objectClick(Adv::section(Adv::flightTab));objectClick(Adv::cameraHUD);
    objectClick(Adv::row(0));objectClick(Adv::row(5));objectClick(Adv::row(7));
    assert(prefs.cameraSeparate && !prefs.cameraLabel && prefs.outlineOnlyKnown);
    assert(!prefs.shouldOutline("minecraft:dirt") && prefs.shouldOutline("minecraft:powered_repeater"));
    objectClick(Adv::row(6));assert(!prefs.shouldOutline("minecraft:chest"));objectClick(Adv::row(6));
    auto typeAdvanced=[&](Action action,std::string digits,int want){
        auto r=Adv::number(action);objectClick(r);
        r=test.geo.map(r);
        ll::event::MouseInputEvent up{1,0,int((r.x+r.w*.5f)/test.invScale),int((r.y+r.h*.5f)/test.invScale)};
        test.mouse(up);assert(test.number.field==action && !test.number.down);
        for(char c:digits)typeRange(c);
        typeRange(13);assert(test.draft.value(action)==want && !test.number.active());
    };
    typeAdvanced(CamX,"14",14);typeAdvanced(CamY,"69",69);typeAdvanced(CamSize,"24",35);
    typeAdvanced(LineWidth,"78",4);typeAdvanced(LineAlpha,"4",10);
    test.mouse(farther);assert(test.draft.value(LineAlpha)==11);
    typeAdvanced(Distance,"32",32);
    objectClick(Adv::paint(3));assert(prefs.outlineColor==Adv::paints[3]);
    assert(prefs.cameraMode==0 && prefs.flightKey==115 && prefs.flightSpeed==8);
    objectClick(Adv::section(Adv::flightTab));assert(test.advanced.tab==Adv::flightTab && !test.usesFlight());
    objectClick(Adv::source(2));assert(!test.usesFlight() && prefs.cameraMode==2);
    objectClick(Adv::source(1));assert(test.usesFlight() && prefs.cameraMode==1);
    objectClick(Adv::flightBind);
    for(int vk:{'W','A','S','D',' ','K','Z'}){
        typeRange(vk);
        assert(test.advanced.listenFlight && !test.advanced.message.empty() && prefs.flightKey==115);
    }
    mask=1;typeRange('F');mask=0;assert(test.advanced.listenFlight);
    typeRange(27);assert(test.advanced.active && !test.advanced.listenFlight);
    objectClick(Adv::flightClear);assert(prefs.flightKey==0);
    using peek::flightMouseVk;using peek::validFlightKey;using peek::Shortcut;
    static_assert(flightMouseVk(MouseAction::ActionX1)==5 && flightMouseVk(MouseAction::ActionX2)==6);
    assert(validFlightKey(5) && validFlightKey(6) && validFlightKey(114) && !validFlightKey(4) && !validFlightKey('W'));
    assert(!flightMouseVk(1) && !flightMouseVk(2) && !flightMouseVk(3) && !flightMouseVk(4) && !flightMouseVk(7));
    assert(!test.flightStatus(5).blocked && !test.flightStatus(6).blocked);
    auto sideEvent=[&](int id,int down){
        ll::event::MouseInputEvent e{id,down,10,10};test.mouse(e);return e.stopped;
    };
    objectClick(Adv::section(Adv::effectsTab));
    objectClick(Adv::linkKey);
    assert(sideEvent(5,1) && sideEvent(5,0) && prefs.villageKey==5 && !test.advanced.capturing());
    assert(test.flightStatus(5).blocked);
    objectClick(Adv::linkKey);typeRange('J');
    objectClick(Adv::section(Adv::flightTab));
    objectClick(Adv::flightBind);
    assert(sideEvent(4,1) && test.advanced.listenFlight && !prefs.flightKey);
    mask=1;assert(sideEvent(5,1) && sideEvent(5,0) && test.advanced.listenFlight && !prefs.flightKey);mask=0;
    assert(sideEvent(5,1) && !test.advanced.listenFlight && prefs.flightKey==5);
    assert(Shortcut(5,0).name()=="Mouse 4" && sideEvent(5,0));
    assert(sideEvent(6,1) && sideEvent(6,0) && prefs.flightKey==5);
    objectClick(Adv::flightBind);assert(sideEvent(6,1) && prefs.flightKey==6 && Shortcut(6,0).name()=="Mouse 5");
    auto sideUntil=test.until;test.opened=false;test.until={};
    assert(sideEvent(6,0) && !sideEvent(6,1) && !sideEvent(6,0));
    test.opened=true;test.until=sideUntil;
    objectClick(Adv::flightBind);typeRange(114);
    assert(prefs.flightKey==114 && !test.advanced.listenFlight && test.pinStatus(114).blocked);
    typeAdvanced(FlightSpeed,"987",40);typeAdvanced(FlightSpeed,"0",1);
    typeAdvanced(FlightSpeed,"14",14);test.mouse(farther);assert(prefs.flightSpeed==15);
    auto priorDy=prefs.dy;
    test.number.begin(test.draft,FlightSpeed,5);test.number.follow(test.draft,25,false);
    assert(prefs.flightSpeed==25);test.number.finish(test.draft,false);
    assert(prefs.flightSpeed==15 && prefs.dy==priorDy);
    assert(!test.advanced.listenPin);
    std::cout<<"PASS: camera provider priority, flight key validation, input, wheel, drag and cancel\n";
    auto live=test.reader.file;
    auto sandbox=std::filesystem::path("menu-advanced-fixture")/std::to_string(Clock::now().time_since_epoch().count());
    std::filesystem::create_directories(sandbox);
    test.reader.file=sandbox/"config.json";
    auto local=sandbox/"preview-profile.json";
    objectClick(Adv::section(Adv::filesTab));
    assert(test.advanced.slotsReady && test.advanced.tab==Adv::filesTab);
    auto importProfile=[&]{return test.files.importFrom(local,test.draft,test.binding);};
    auto exportProfile=[&]{return test.files.exportTo(local,test.draft,test.binding);};
    objectClick(Adv::exportFile);
    assert(test.advanced.dialogPending && test.files.busy());
    test.pollFileDialog();assert(test.advanced.dialogPending);
    test.files.testPick(local);test.pollFileDialog();
    assert(!test.advanced.dialogPending && test.advanced.message=="设置已导出");
    auto profile=nlohmann::json::parse(std::ifstream(local));
    assert(profile["format"]=="ContainerPeek.profile/1" && !profile.contains("opaqueCustom") &&
           !profile.contains("operatorsOnly") && !profile.contains("file") && profile["pinKey"]=='Z');
    {
        auto before=test.values();
        auto initial=prefs;
        typeRange('1');assert(!test.files.filled(0) && test.values()==before);
        for(int i=0;i<4;++i){
            assert(!test.files.filled(i));
            auto card=Adv::slot(i),pencil=Adv::pencil(i);
            assert(card.hit({pencil.x,pencil.y}) && pencil.x+pencil.w<=card.x+card.w);
            for(int j=0;j<i;++j)assert(!overlaps(card,Adv::slot(j)));
            prefs.flightSpeed=11+i;
            prefs.tools.preferPreviewHealth=(i%2)==1;
            prefs.tools.overheadHealth=i>=2;
            objectClick(card);
            assert(test.files.filled(i) && test.advanced.pendingSlot<0);
            assert(test.files.summary(i).find("/57")!=std::string::npos);
            for(int n=0;n<5;++n)assert(tr::text(test.files.summary(i),Lang(n)).find('%')!=std::string::npos);
        }
        prefs.flightSpeed=37;
        objectClick(Adv::pencil(0));
        assert(test.advanced.dialogPending && test.files.busy());
        objectClick(Adv::slot(1));assert(prefs.flightSpeed==37);
        test.files.testName("我的生存设置");test.pollFileDialog();
        assert(test.files.name(0)=="我的生存设置" && prefs.flightSpeed==37);
        objectClick(Adv::pencil(0));
        test.files.testCancel();test.pollFileDialog();
        assert(!test.advanced.dialogPending && test.files.name(0)=="我的生存设置");
        auto single=[&](int i){
            objectClick(Adv::slot(i));
            assert(test.advanced.pendingSlot==i);
            test.settleSlot(test.advanced.slotDue);
            assert(test.advanced.pendingSlot<0 && test.advanced.overwrite<0);
        };
        auto twice=[&](int i){
            auto speed=prefs.flightSpeed;
            objectClick(Adv::slot(i));assert(test.advanced.pendingSlot==i);
            test.settleSlot(test.advanced.slotDue-std::chrono::milliseconds(1));
            assert(prefs.flightSpeed==speed);
            objectClick(Adv::slot(i));
            assert(test.advanced.overwrite==i && test.advanced.pendingSlot<0 && prefs.flightSpeed==speed);
        };
        twice(0);
        objectClick(Adv::slot(1));assert(prefs.flightSpeed==37 && test.advanced.overwrite==0);
        typeRange(27);assert(test.advanced.overwrite==-1 && prefs.flightSpeed==37);
        single(0);assert(prefs.flightSpeed==11 && !prefs.tools.preferPreviewHealth);
        prefs.flightSpeed=37;
        twice(0);objectClick(Adv::cancelReplace);
        assert(prefs.flightSpeed==37 && test.advanced.overwrite==-1);
        objectClick(Adv::slot(0));objectClick(Adv::slot(1));
        assert(test.advanced.pendingSlot==1 && test.advanced.overwrite<0 && prefs.flightSpeed==37);
        test.releaseGestures();
        test.settleSlot(Clock::now()+std::chrono::seconds(2));
        assert(prefs.flightSpeed==37 && test.advanced.pendingSlot<0);
        for(int k=0;k<4;++k){twice(k);objectClick(Adv::cancelReplace);}
        prefs.tools.preferPreviewHealth=true;
        twice(0);objectClick(Adv::confirmReplace);
        assert(test.advanced.overwrite<0 && test.files.name(0)=="我的生存设置");
        for(int i=0;i<4;++i){
            typeRange('1'+i);assert(prefs.flightSpeed==(i?11+i:37));
        }
        typeRange(162);typeRange('1');typeRange(0x62);
        assert(prefs.flightSpeed==14); // No accidental slot load with a queued modifier.
        ll::event::KeyInputEvent ctrlRelease{false,162,false};test.keyboard(ctrlRelease);
        prefs.tools.flip(44);assert(!prefs.tools.on(44));
        typeRange('1');assert(prefs.flightSpeed==14);
        single(0);assert(prefs.flightSpeed==37 && prefs.tools.on(44));
        typeRange(0x62);assert(prefs.flightSpeed==12);
        objectClick(Adv::importFile);test.files.testCancel();test.pollFileDialog();
        assert(prefs.flightSpeed==12 && test.advanced.message=="已取消");
        PresetFiles fresh;
        assert(fresh.open(test.reader.file) && fresh.name(0)=="我的生存设置");
        for(int i=0;i<4;++i){
            assert(fresh.load(i,test.draft,test.binding));
            assert(prefs.tools.preferPreviewHealth==(i==0 || i%2==1));
            assert(prefs.tools.overheadHealth==(i>=2));
            assert(prefs.flightSpeed==(i?11+i:37));
        }
        auto current=test.values();
        assert(fresh.enabledCount(0)==test.files.enabledCount(0) && fresh.enabledCount(0)>0);
        objectClick(Adv::trash(1));assert(test.advanced.deleting && test.advanced.overwrite==1);
        typeRange(27);assert(test.files.filled(1) && !test.advanced.deleting && test.values()==current);
        objectClick(Adv::slot(1));objectClick(Adv::trash(1));objectClick(Adv::confirmReplace);
        assert(!test.files.filled(1) && test.values()==current);
        assert(!fresh.eraseSlot(0)); // Stale window cannot clobber the updated file.
        assert(fresh.open(test.reader.file) && !fresh.filled(1) && fresh.name(0)=="我的生存设置");
        assert(fresh.filled(2) && fresh.filled(3));
        fresh.stop();
        prefs=initial;
        assert(test.values()==before && !std::filesystem::exists(test.reader.file));
        std::cout<<"PASS: four independent slots, blank save, single load, double-click replace, Esc/cancel, rename, reload, shortcut 44, native dialog stubs\n";
    }
    for(int width:{1,2,3,4,0,5}){
        auto older=profile;older["villageWidth"]=width;
        std::ofstream(local)<<older.dump();
        if(width<1 || width>4){assert(!importProfile());continue;}
        assert(importProfile() && prefs.villageWidth==width);
        assert(exportProfile() && nlohmann::json::parse(std::ifstream(local))["villageWidth"]==width);
    }
    std::cout<<"PASS: four widths, restored 1 and preserved 2-4 round-trip; invalid widths rejected\n";
    assert(profile["flightKey"]==114 && profile["flightSpeed"]==15 && profile["cameraMode"]==1);
    for(int key:{5,6}){
        auto side=profile;side["flightKey"]=key;std::ofstream(local)<<side.dump();
        assert(importProfile() && prefs.flightKey==key && exportProfile());
        assert(nlohmann::json::parse(std::ifstream(local))["flightKey"]==key);
    }
    prefs.flightKey=114;
    for(bool enabled:{true,false}){
        auto v=profile;
        auto localTools=peek::extra::Tools::storageDefaults();
        v["toolkit"]=peek::Settings::toolkitValues(localTools);
        v["toolkit"]["preferPreviewHealth"]=enabled;
        std::ofstream(local)<<v.dump();
        assert(importProfile() && prefs.tools.on(54)==enabled && exportProfile());
        auto fresh=nlohmann::json::parse(std::ifstream(local));
        if(enabled)assert(fresh.at("toolkit").at("preferPreviewHealth")==true);
        else assert(!fresh.contains("toolkit"));
        v["toolkit"]["preferPreviewHealth"]="true";
        std::ofstream(local)<<v.dump();
        assert(!importProfile() && prefs.tools.on(54)==enabled);
    }
    for(bool enabled:{true,false}){
        auto v=profile;
        v["toolkit"]=peek::Settings::toolkitValues(peek::extra::Tools::storageDefaults());
        v["toolkit"]["overheadHealth"]=enabled;
        std::ofstream(local)<<v.dump();
        assert(importProfile() && prefs.tools.on(55)==enabled && !prefs.tools.on(54) && exportProfile());
        auto fresh=nlohmann::json::parse(std::ifstream(local));
        if(enabled)assert(fresh.at("toolkit").at("overheadHealth")==true);
        else assert(!fresh.contains("toolkit"));
        v["toolkit"]["overheadHealth"]=1;
        std::ofstream(local)<<v.dump();
        assert(!importProfile() && prefs.tools.on(55)==enabled);
    }
    {
        auto early=profile;
        early.erase("playbackRecord");early.erase("playbackPreview");
        early.erase("overlayRules");early.erase("overlayStyle");
        for(bool on:{false,true}){
            prefs.playbackRecord=on;prefs.playbackPreview=!on;
            std::ofstream(local)<<early.dump();
            assert(importProfile() && prefs.playbackRecord==on && prefs.playbackPreview!=on);
            auto good=test.values();
            for(auto name:{"playbackRecord","playbackPreview"}){
                auto incomplete=early;incomplete[name]=true;
                std::ofstream(local)<<incomplete.dump();assert(!importProfile() && test.values()==good);
                auto invalid=profile;invalid[name]=1;
                std::ofstream(local)<<invalid.dump();assert(!importProfile() && test.values()==good);
            }
        }
        auto folder=sandbox/"previous-format";
        std::filesystem::create_directories(folder);
        auto slotFile=folder/"preview-slots.json";
        auto cards=nlohmann::json::array({nlohmann::json{{"name",""},{"profile",early}},nullptr,nullptr,nullptr});
        std::ofstream(slotFile)<<nlohmann::json{{"format","ContainerPeek.slots/1"},{"slots",cards}}.dump();
        peek::menu::PresetFiles oldSlots;
        assert(oldSlots.open(folder/"config.json") && oldSlots.filled(0) && !oldSlots.filled(1));
        assert(oldSlots.load(0,test.draft,test.binding) && prefs.playbackRecord && !prefs.playbackPreview);
        assert(nlohmann::json::parse(std::ifstream(slotFile))["slots"]==cards);
        std::ofstream(local)<<profile.dump();assert(importProfile());
        std::cout<<"PASS: cards before Playback retain both switches, invalid pairs rejected without rewriting files\n";
    }
    {
        auto old=profile;
        for(auto key:{"bedLink","jobLink","residentBox","villagePanel","villageBounds","villageIron",
                      "villageStyle","villageFar","villagePins","villageNotes"})old.erase(key);
        old.erase("appearance");
        std::ofstream(local)<<old.dump();
        assert(importProfile() && prefs.village.bedLink && prefs.village.stationLimit==16 && !prefs.appearance.starred);
        old["bedLink"]=true;std::ofstream(local)<<old.dump();assert(!importProfile());
        auto revised=profile;
        prefs.appearance.starred=peek::MenuAppearance::star(55);
        prefs.appearance.theme=2; prefs.appearance.surface=3; prefs.appearance.edge=5;
        revised["appearance"]=test.values()["appearance"];
        std::ofstream(local)<<revised.dump();assert(importProfile() && prefs.appearance.favorite(55));
        auto safe=test.values();
        for(auto key:{"scale","font","theme","surface","edge","crisp","guided","starred"}){
            auto broken=revised;broken["appearance"][key]="invalid";
            std::ofstream(local)<<broken.dump();assert(!importProfile() && test.values()==safe);
        }
        std::ofstream(local)<<profile.dump();assert(importProfile());
        std::cout<<"PASS: 3.0 profile compatibility with pre-village cards, appearance type checks and atomic rejection\n";
    }
    {
        auto extended=profile;
        auto expected=peek::extra::Tools{};
        expected.barMode=2;expected.barScale=135;expected.barLimit=16;expected.barRange=48;
        expected.barInjuredOnly=true;expected.barAvoid=false;expected.overheadHealth=true;expected.fullPercent=75;
        extended["toolkit"]=peek::Settings::toolkitValues(expected);
        std::ofstream(local)<<extended.dump();
        assert(importProfile() && prefs.tools==expected && exportProfile());
        assert(nlohmann::json::parse(std::ifstream(local))["toolkit"]==extended["toolkit"]);
        for(auto key:{"barMode","barRange","barScale","barLimit","barAvoid","barInjuredOnly","fullPercent"}){
            auto invalid=extended;
            invalid["toolkit"][key]=999;
            std::ofstream(local)<<invalid.dump();
            assert(!importProfile() && prefs.tools==expected);
        }
        std::ofstream(local)<<profile.dump();assert(importProfile());
    }
    for(bool custom:{false,true}){
        auto legacy=profile;
        auto expected=peek::extra::Tools::storageDefaults();
        if(custom)expected.flip(2);
        legacy["toolkit"]=peek::Settings::toolkitValues(expected);
        legacy["toolkit"]["flags"]=expected.flags|peek::extra::bit(1)|peek::extra::bit(5);
        legacy["toolkit"]["search"]="dirt";
        std::ofstream(local)<<legacy.dump();
        assert(importProfile() && prefs.tools==expected && exportProfile());
        auto cleaned=nlohmann::json::parse(std::ifstream(local));
        assert(custom?(cleaned["toolkit"]==peek::Settings::toolkitValues(expected)):!cleaned.contains("toolkit"));
        legacy["toolkit"]["foreign"]=true;
        std::ofstream(local)<<legacy.dump();assert(!importProfile());
    }
    auto prevColors=profile;
    prevColors.erase("creakingColor");prevColors.erase("heartColor");
    std::ofstream(local)<<prevColors.dump();
    prefs.creakingColor=0x112233;prefs.heartColor=0x456789;
    assert(importProfile() && prefs.creakingColor==0x112233 && prefs.heartColor==0x456789);
    auto old=profile;old.erase("flightSpeed");old.erase("cameraMode");old.erase("flightKey");
    std::ofstream(local)<<old.dump();prefs.flightSpeed=19;
    assert(importProfile() && prefs.flightSpeed==19 && prefs.cameraMode==1 && prefs.flightKey==114);
    auto invalid=profile;invalid["flightSpeed"]=99;std::ofstream(local)<<invalid.dump();
    assert(!importProfile() && prefs.flightSpeed==19);
    invalid=profile;invalid["flightKey"]='D';std::ofstream(local)<<invalid.dump();assert(!importProfile());
    prefs.viewMode=1;
    auto bad=profile;bad["cameraX"]=999;
    std::ofstream(local)<<bad.dump();
    objectClick(Adv::importFile);test.files.testPick(local);test.pollFileDialog();assert(prefs.viewMode==1 && prefs.cameraX==.14f);
    assert(test.advanced.message=="导入失败，设置值或按键无效");
    {
        // Both direct and asynchronous imports must leave the whole draft,
        // including its shortcut, language and selected card, unchanged.
        auto before=test.values();
        auto previousSlot=test.advanced.selectedSlot;
        auto reject=[&](std::string const& bytes,std::string_view why){
            std::ofstream(local,std::ios::binary)<<bytes;
            assert(!importProfile() && test.values()==before);
            objectClick(Adv::importFile);test.files.testPick(local);test.pollFileDialog();
            assert(!test.advanced.dialogPending && !test.files.busy());
            assert(test.advanced.message==why && test.values()==before && test.advanced.selectedSlot==previousSlot);
            assert(!std::filesystem::exists(test.reader.file));
            assert(!exportProfile()); // malformed profiles cannot be replaced as known files
            std::ifstream in(local,std::ios::binary);
            assert(std::string(std::istreambuf_iterator<char>(in),{})==bytes);
        };
        objectClick(Adv::importFile);test.files.testPick(sandbox/"absent.json");test.pollFileDialog();
        assert(test.advanced.message=="导入失败，请选择可读取的 JSON 文件" && test.values()==before);
        auto const duplicate="导入失败，存在重复字段";
        auto const syntax="导入失败，JSON 格式有误";
        auto const type="导入失败，字段类型错误";
        auto const fields="导入失败，字段缺失或不受支持";
        auto const value="导入失败，设置值或按键无效";
        auto valid=profile.dump();
        reject(std::string(16385,' '),"导入失败，文件不能超过 16 KiB");
        reject("",syntax);reject(valid+"{}",syntax);reject(valid+char(0)+"{}",syntax);
        reject(std::string(35,'[')+"0"+std::string(35,']'),syntax);
        reject(std::string(R"({"enabled":false,)")+valid.substr(1),duplicate);
        reject(std::string(R"({"en\u0061bled":true,)")+valid.substr(1),duplicate);
        auto withTools=profile;
        withTools["toolkit"]=peek::Settings::toolkitValues(peek::extra::Tools{});
        auto nested=withTools.dump();
        auto pos=nested.find(R"("toolkit":{)");
        assert(pos!=std::string::npos);
        nested.insert(nested.find('{',pos)+1,R"("flags":0,)");
        reject(nested,duplicate);
        auto invalid=profile;
        invalid["format"]="ContainerPeek.profile/99";
        reject(invalid.dump(),"导入失败，设置格式或版本不支持");
        invalid=profile;invalid.erase("enabled");reject(invalid.dump(),fields);
        invalid=profile;invalid["operatorsOnly"]=false;reject(invalid.dump(),fields);
        invalid=profile;invalid["inspectKey"]=164.0;reject(invalid.dump(),type);
        invalid=profile;invalid["enabled"]=1;reject(invalid.dump(),type);
        invalid=profile;invalid["favoritePreviews"]={false};reject(invalid.dump(),type);
        invalid=profile;invalid["objectColors"]={{"chest",100.0}};reject(invalid.dump(),type);
        invalid=profile;invalid["opacity"]=nullptr;reject(invalid.dump(),type);
        invalid=profile;invalid["flightSpeed"]=99;reject(invalid.dump(),value);
        invalid=withTools;invalid["toolkit"]["flags"]=withTools["toolkit"]["flags"].get<double>();
        reject(invalid.dump(),type);
        invalid=withTools;invalid["toolkit"]["durations"][0]=withTools["toolkit"]["durations"][0].get<double>();
        reject(invalid.dump(),type);
        invalid=withTools;invalid["toolkit"]["layouts"][0][1]=withTools["toolkit"]["layouts"][0][1].get<double>();
        reject(invalid.dump(),type);
        invalid=withTools;invalid["toolkit"]["barRange"]=32.0;reject(invalid.dump(),type);
        invalid=withTools;invalid["toolkit"]["barAvoid"]=1;reject(invalid.dump(),type);
        invalid=withTools;invalid["toolkit"]["search"]=false;reject(invalid.dump(),type);
        // Accept integer syntax for a decimal field, UTF-8 BOM, explicit
        // optional defaults, and a valid file at the exact byte limit.
        withTools["scale"]=1;
        withTools["toolkit"]["barRange"]=32;
        withTools["toolkit"]["barAvoid"]=true;
        std::string bounded=std::string("\xef\xbb\xbf")+withTools.dump();
        bounded.resize(16384,' ');
        std::ofstream(local,std::ios::binary)<<bounded;
        auto trial=test.draft;auto key=test.binding;
        assert(test.files.importFrom(local,trial,key) && trial.display.scale==1.f);
        assert(test.values()==before);
        std::cout<<"PASS: strict profile imports, escaped duplicate fields, types, size, atomic rejection and legacy compatibility\n";
    }
    std::ofstream(local)<<"{}";
    assert(!exportProfile() && !importProfile()); // do not replace foreign files
    std::ofstream(local)<<profile.dump();
    prefs.language=Lang::Korean;
    objectClick(Adv::importFile);test.files.testPick(local);test.pollFileDialog();
    assert(prefs.language==Lang::Korean && !profile.contains("language"));
    prefs.language=Lang::Chinese;
    assert(prefs.viewMode==2 && prefs.filters.disabled.count()==4 && prefs.cameraScale==.35f);
    assert(!std::filesystem::exists(test.reader.file)); // import only changes the draft
    auto worst=prefs;
    worst.favorites.set();worst.collapsed.set();worst.filters.disabled.set();
    auto full=nlohmann::json::object();
    peek::Settings::writeValues(full,worst,164,'K',0);
    assert(peek::configBackup::encode(full).size()<=16384); // file limit used by both the reader and writer
    worst.filters.setMaterial(0,false);worst.filters.setMaterial(peek::controls::plates,false);
    worst.backgrounds.fill(0x1000000);worst.background=1;
    for(int row=0;row<peek::Preferences::linkCount;++row)worst.linkColor(row)=0x215476+row;
    worst.transition=2;worst.toggleAnimation();
    peek::Settings::writeValues(full,worst,164,'K',0);
    assert(peek::configBackup::encode(full).size()<=16384 && full["objectColors"].size()==peek::types::count);
    peek::Settings loaded;loaded.apply(nlohmann::json::parse(peek::configBackup::encode(full)));
    assert(loaded.layout.filters.materialOff.count()==30);
    assert(loaded.layout.backgrounds==worst.backgrounds && loaded.layout.background==1);
    for(int row=0;row<peek::Preferences::linkCount;++row)assert(loaded.layout.linkColor(row)==worst.linkColor(row));
    assert(!loaded.layout.transition);
    loaded.layout.toggleAnimation();assert(loaded.layout.transition==2);
    assert(loaded.layout.previewColor(0,0xff1122)==0xffffff);
    assert(loaded.layout.previewColor(ty::count,0xff1122)==0x010101);
    full["objectColors"]["chest"]=0x1000000;
    full["objectColors"]["cow"]=-5;
    full["backgroundColor"]="bad";
    loaded.apply(nlohmann::json::parse(peek::configBackup::encode(full)));
    assert(!loaded.layout.backgrounds[ty::lookup("cow")] && !loaded.layout.backgrounds[ty::lookup("chest")] && !loaded.layout.background);
    test.reader.file=live;
    objectClick(Adv::back);assert(test.opened && !test.advanced.active);
    std::cout<<"PASS: display modes, pin conflicts, camera controls, slot profiles, bounds, privacy and atomic import rejection\n";
    test.pointer={test.geo.left+240,test.geo.top+42};
    ll::event::MouseInputEvent wheel{4,1,0,0};
    test.mouse(wheel);test.process();assert(wheel.stopped);
    click(Save);assert(!test.opened && !test.failed);
    auto result=nlohmann::json::parse(std::ifstream(path));
    assert(result["showProgress"]==false && result["adaptiveColors"]==false);
    assert(result["opaqueCustom"]==42 && result["showHeader"]==false && result["inspectKey"]==162 && result["scale"]==.73 && result["x"]==.41);
    {
        peek::Settings game;
        game.file=path;
        game.refresh();
        assert(test.refreshSaved(game) && game.layout.enabled);
        assert(game.layout.freeCameraDistance==32 && result["freeCameraDistance"]==32);
        assert(game.layout.favorites==prefs.favorites && game.layout.collapsed==prefs.collapsed);
        assert(game.layout.cameraX==.14f && game.layout.cameraY==.69f && game.layout.cameraScale==.35f);
        assert(game.layout.pinKey=='Z' && game.layout.viewMode==2 && game.layout.diagnostics);
        assert(game.layout.cameraMode==1 && game.layout.flightKey==114 && game.layout.flightSpeed==15);
        assert(game.layout.outlineAlpha==.11f && game.layout.outlineWidth==4 && game.layout.outlineColor==Adv::paints[3]);
        auto savedTypes=game.layout.filters;
        assert(result["disabledPreviews"].size()==4 && savedTypes.disabled.count()==4);
        assert(result["showSpawnRules"] && savedTypes.allows("mob_spawn"));
        assert(!savedTypes.allows("last_seen") && savedTypes.allows("minecraft:beacon"));
        assert(savedTypes.allows("chest") && !savedTypes.allows("minecraft:chest",false,true));
        assert(!savedTypes.allows("minecraft:carrots") && savedTypes.allows("minecraft:potatoes"));
        assert(!savedTypes.allows("minecraft:cow",true) && savedTypes.allows("minecraft:chicken",true));
        assert(savedTypes.disabled==test.draft.display.filters.disabled);
        std::cout<<"PASS: "<<rows<<" object controls, group isolation, wheel, Esc, rollback and JSON round-trip\n";
        game.next=Clock::now()+std::chrono::hours(1);
        hit(test.geo.entry);objectClick(ObjectPage::entry);objectClick(ObjectPage::off);
        objectClick(ObjectPage::back);click(Enabled);click(Cancel);assert(test.confirmingExit);objectClick(exitRow(1));
        assert(game.layout.filters.disabled==savedTypes.disabled && nlohmann::json::parse(std::ifstream(path))==result);
        assert(!test.refreshSaved(game) && game.layout.enabled);
        hit(test.geo.entry);click(Enabled);click(Save);
        assert(test.refreshSaved(game) && !game.layout.enabled && !test.refreshSaved(game));
        game.next=Clock::now()+std::chrono::hours(1);
        hit(test.geo.entry);click(Enabled);click(Save);
        assert(test.refreshSaved(game) && game.layout.enabled);
        assert(game.layout.language==Lang::Chinese);
        for(int i:{1,2,3,4,0}){
            hit(test.geo.entry);objectClick(langButton);objectClick(langRow(i));
            assert(test.draft.display.language==Lang(i));
            click(Save);assert(!test.opened && test.refreshSaved(game));
            auto disk=nlohmann::json::parse(std::ifstream(path));
            assert(disk["language"]==std::string(tr::codes[i]) && disk["opaqueCustom"]==42 && game.layout.language==Lang(i));
            hit(test.geo.entry);assert(test.draft.display.language==Lang(i));
            objectClick(langButton);objectClick(langRow((i+1)%5));click(Cancel);assert(test.confirmingExit);objectClick(exitRow(1));
            assert(!test.opened && !test.refreshSaved(game) && game.layout.language==Lang(i));
            assert(nlohmann::json::parse(std::ifstream(path))==disk);
        }
        std::cout<<"PASS: all five languages saved, loaded, and rolled back after cancel\n";
        std::cout<<"PASS: immediate disable and re-enable on save, no change after cancel\n";
    }
    hit(test.geo.entry);assert(!test.draft.display.showHeader);
    ll::event::KeyInputEvent esc{};test.keyboard(esc);test.process();assert(!test.opened && esc.stopped);
    ll::event::KeyInputEvent f6{false,0x75},other{false,'W'};
    test.keyboard(other);test.process();assert(!other.stopped && !test.opened);
    {
        test.pending.push_back({{},Open,1});
        for(int k:{int('K'),9,17,int('F'),27,122}){
            ll::event::KeyInputEvent e{false,k};
            test.keyboard(e);
            assert(e.stopped==(k!=122) && !test.opened && test.pending.size()==1);
        }
        ll::event::KeyInputEvent release{false,'K',false};test.keyboard(release);
        assert(!release.stopped);test.pending.clear();
        std::cout<<"PASS: host entry gap consumes keys without swallowing F11 or key-up\n";
    }
    test.keyboard(f6);test.process();assert(!f6.stopped && !test.opened);
    hit(test.geo.entry);assert(test.opened);
    test.keyboard(f6);test.process();assert(!f6.stopped && test.opened);
    click(Cancel);assert(!test.opened);
    test.until={};hit(test.geo.entry,false);
    f6.stopped=false;test.keyboard(f6);test.process();assert(!test.opened && !f6.stopped);
    auto idle=editorPanel("HUD 布局",{230,78,181,14},641,343);
    assert(idle && editorPanel("点击选择，拖动移动",{230,89,181,14},641,343));
    assert(!editorPanel("HUD 布局",{12,78,98,14},641,343));
    test.enterEditor(*idle,641,343);
    test.until=Clock::now()+std::chrono::seconds(3);
    assert(test.inEditor && !test.opened);
    auto& l=test.draft.display;
    auto& editor=test.editor;
    auto send=[&](float x,float y,int state) {
        ll::event::MouseInputEvent e{1,state,int(x*2),int(y*2)};
        test.mouse(e); return e.stopped;
    };
    auto tag=editor.parts(l).tag;
    assert(!overlaps(tag,*idle));
    assert(!send(340,150,1) && !editor.moving());
    assert(!send(30,15,1) && !editor.moving());
    auto first=editor.panel(l);
    l.filters.disabled.flip(ty::lookup("last_seen")); // editor autosave must not commit a pending object change
    assert(send(tag.x+15,tag.y+6,1) && editor.moving());
    assert(!send(tag.x+15+88,tag.y+6+53,0) && !editor.moving() && !test.failed);
    auto moved=editor.panel(l);
    assert(std::abs(moved.x-first.x-88)<.1f && std::abs(moved.y-first.y-53)<.1f);
    auto changed=nlohmann::json::parse(std::ifstream(path));
    assert(changed["inspectKey"]==162 && changed["opaqueCustom"]==42 && !changed["showHeader"]);
    assert(changed["offsetX"]==0 && changed["offsetY"]==0);
    assert(changed["disabledPreviews"]==result["disabledPreviews"]);
    l.filters.disabled.flip(ty::lookup("last_seen"));
    test.pointer={moved.x+2,moved.y+5};
    wheel.stopped=false; test.mouse(wheel);
    assert(wheel.stopped && test.draft.label(Size)=="78%");
    auto handle=editor.parts(l).handle;
    assert(send(handle.x+4,handle.y+4,1) && editor.grab==HudLayout::Resize);
    send(handle.x+34,handle.y+12,0);
    assert(l.scale>.78f);
    auto scale=l.scale;
    auto before=editor.panel(l);
    assert(send(before.x+8,before.y+8,1));
    editor.follow(l,{110,100},false);
    test.keyboard(esc);
    assert(!editor.moving() && l.scale==scale && editor.panel(l).x==before.x);
    ll::event::KeyInputEvent right{false,0x27};
    test.keyboard(right); assert(right.stopped && editor.panel(l).x==before.x+1);
    auto kind=editor.parts(l).kind;
    assert(send(kind.x+3,kind.y+4,1) && editor.sample==1);
    assert(editor.panel(l).rows==6);
    auto sampleButtons=editor.parts(l);
    assert(send(sampleButtons.next.x+5,sampleButtons.next.y+5,1) && editor.current().oven);
    assert(send(sampleButtons.next.x+5,sampleButtons.next.y+5,1) && editor.current().slots==6);
    assert(editor.panel(l).rows==2 && editor.panel(l).columns==3);
    ll::event::KeyInputEvent downPage{false,0x22},upPage{false,0x21};
    test.keyboard(downPage);assert(downPage.stopped && editor.current().slots==1);
    test.keyboard(upPage);assert(upPage.stopped && editor.current().slots==6);
    assert(send(sampleButtons.prev.x+4,sampleButtons.prev.y+4,1) && editor.current().oven);
    test.pointer={sampleButtons.kind.x+4,sampleButtons.kind.y+4};
    wheel.stopped=false;test.mouse(wheel);
    assert(wheel.stopped && editor.sample==1 && l.scale==scale && !editor.dirty);
    test.trackSamplePointer({test.pointer,false});
    test.trackSamplePointer({test.pointer,true});
    test.trackSamplePointer({test.pointer,true});
    assert(editor.sample==2);
    assert(send(test.pointer.x,test.pointer.y,1) && editor.sample==2);
    test.trackSamplePointer({test.pointer,false});
    auto done=editor.parts(l).done;
    assert(send(done.x+3,done.y+4,1) && !editor.selected);
    assert(!editor.key(l,VK_F6,false) && !editor.selected);
    test.keyboard(f6);assert(!f6.stopped && !editor.selected && !test.opened);
    // Native host autosave must only touch the dragged widget. Do not serialize
    // an unsaved preference from another menu or capture the host's help box.
    auto hostFile=nlohmann::json::parse(std::ifstream(path));auto hostPreview=editor.panel(l,0);
    for(int which:{1,2}){
        auto g=editor.panel(l,which);
        int x=int(g.x+g.w*.5f),y=int(g.y+g.h*.5f);
        assert(send(x,y,1) && editor.target==which && editor.moving());
        send(x-65,y+40,0);
        assert(!editor.moving() && !test.failed && editor.panel(l,0).x==hostPreview.x);
        if(which==1){hostFile["mobPanelX"]=l.census.x;hostFile["mobPanelY"]=l.census.y;}
        else{hostFile["cameraHintX"]=l.cameraHintX;hostFile["cameraHintY"]=l.cameraHintY;}
        assert(hostFile==nlohmann::json::parse(std::ifstream(path)));
    }
    test.until={};test.enterEditor(*idle,641,343);
    assert(!editor.selected && l.scale==scale && editor.panel(l).x==before.x+1);
    assert(!send(tag.x+8,tag.y+4,1));
    test.inEditor=false;
    test.until=Clock::now()+std::chrono::seconds(8);
    using namespace peek;
    auto lam=std::filesystem::path("lamium-keys-fixture.json");
    {
        LamiumKeys read;
        auto expect=[&](std::string json,std::string_view label){
            std::ofstream(lam)<<json;
            if(!read.connected())read.connect(lam);else read.refresh(true);
            assert(read.cameraName()==label);
            std::ifstream file(lam);std::string line;std::getline(file,line);assert(line==json);
        };
        expect(R"({"bindings":{"freecamera":[{"device":"mouse","code":5}],"freelook":[{"device":"key","code":89}]}})","Mouse 5");
        assert(read.checkFlight(6,164).blocked && !read.checkFlight(5,164).blocked);
        expect(R"({"bindings":{"freecamera":[{"device":"mouse","code":4}]}})","Mouse 4");
        expect(R"({"bindings":{"freecamera":[{"device":"key","code":162},{"device":"key","code":72}]}})","Ctrl+H");
        expect(R"({"bindings":{"freecamera":[{"device":"key","code":16},{"device":"mouse","code":5}]}})","Shift+Mouse 5");
        expect(R"({"bindings":{"freecamera":[{"device":"key","code":115}]}})","F4");
        expect(R"({"bindings":{"freecamera":[]}})","未绑定");
        expect(R"({"bindings":{"freelook":[{"device":"key","code":66}]}})","未绑定");
        expect(R"({"bindings":{"freecamera":null}})","暂时无法读取");
        expect("{","暂时无法读取");
        assert(!read.showsHealth());
        for(int style=0;style<=2;++style){
            nlohmann::json config={{"information",{{"target",true},{"targetHealth",style},{"hud",false},{"targetStates",false}}}};
            expect(config.dump(),"未绑定");
            assert(read.showsHealth() && read.showsHealth(6.) && !read.showsHealth(6.01));
            auto tools=peek::extra::Tools::storageDefaults();
            auto oldFlags=tools.flags;
            for(bool priority:{false,true}){
                assert(tools.previewHealth(true,read.showsHealth(6.))==priority);
                assert(tools.previewHealth(true,read.showsHealth(6.01)));
                assert(!tools.previewHealth(false,read.showsHealth(6.)));
                assert(!tools.previewHealth(false,read.showsHealth(6.01)));
                tools.flip(54);
                assert(tools.flags==oldFlags);
            }
            assert(!tools.preferPreviewHealth);
        }
        expect(R"({"information":{"target":false,"targetHealth":1,"targetFullRange":true}})","未绑定");
        assert(!read.showsHealth());
        expect(R"({"information":{"target":true,"debug":true}})","未绑定");
        assert(!read.showsHealth());
        expect(R"({"information":{"target":true,"debug":true,"debugHideTarget":false,"targetDistance":8.6}})","未绑定");
        assert(read.showsHealth(9) && !read.showsHealth(9.1));
        expect(R"({"information":{"target":true,"targetDistance":1}})","未绑定");
        assert(read.showsHealth(2) && !read.showsHealth(3));
        expect(R"({"information":{"target":true,"targetDistance":85}})","未绑定");
        assert(read.showsHealth(64) && !read.showsHealth(65));
        expect(R"({"information":{"target":true,"targetDistance":"bad"}})","未绑定");
        assert(read.showsHealth(6) && !read.showsHealth(7));
        expect(R"({"information":{"target":"bad"}})","未绑定");
        assert(!read.showsHealth());
        expect(R"({"information":{"target":true,"targetFullRange":true}})","未绑定");
        assert(read.showsHealth(64));
        expect("{","暂时无法读取");assert(!read.showsHealth());
        expect("{}", "未绑定");assert(!read.showsHealth());
        expect(R"({"information":{"target":true}})","未绑定");
        assert(read.showsHealth());
        read.connect({});assert(!read.connected() && read.cameraName()=="未绑定");
        assert(!read.showsHealth());
        std::cout<<"PASS: Lamium target health priority, all styles, distance, debug hiding, reload and disconnect\n";
        assert(tipFor("Lamium 开关键") && tipFor("内置速度"));
        std::cout<<"PASS: Lamium camera read-only, device names, rebinding, modifiers, unbound, malformed and disconnect\n";
    }
    {
        LamiumKeys poll;
        std::ofstream(lam)<<R"({"bindings":{"zoom":[{"device":"key","code":75}]}})";
        auto stamp=std::filesystem::last_write_time(lam);
        poll.connect(lam);
        assert(poll.check({'K',0},164).blocked && !poll.check({'J',0},164).blocked);
        std::ofstream(lam)<<R"({"bindings":{"zoom":[{"device":"key","code":74}]}})";
        std::filesystem::last_write_time(lam,stamp);
        std::this_thread::sleep_for(std::chrono::milliseconds(510));
        assert(poll.refresh() && !poll.check({'K',0},164).blocked && poll.check({'J',0},164).blocked);
        std::this_thread::sleep_for(std::chrono::milliseconds(510));
        assert(!poll.refresh());
        std::cout<<"PASS: Lamium same-time equal-size binding replacement and stable confirmation\n";
    }
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[{"device":"key","code":78}],"zoom":[{"device":"mouse","code":4}],"row.toggle":[{"device":"key","code":162},{"device":"key","code":81}],"openworldmap":[],"settings":[]}})";
    test.conflicts.connect(lam);
    assert(test.flightStatus(5).blocked && !test.flightStatus(6).blocked);
    assert(test.conflicts.checkFlight(5,164).message.find("Lamium")!=std::string::npos);
    test.conflicts.connect({});assert(!test.flightStatus(5).blocked && !test.flightStatus(6).blocked);
    test.conflicts.connect(lam);
    assert(test.flightStatus('N').blocked && test.flightStatus('N').message.find("Lamium")!=std::string::npos);
    auto check=[&](int vk,int mods=0){return test.conflicts.check({vk,mods},164);};
    assert(check('N').blocked && check('N').message.find("夜视")!=std::string::npos);
    assert(check('L').blocked && check(114).blocked && check('F').blocked);
    assert(!check('R').blocked && !check('R').message.empty());
    assert(!check('C').blocked && !check('M').blocked && !check('K').blocked);
    assert(!check('Q').blocked && !check('Q').message.empty() && check('Q',1).blocked);
    assert(check('N',1).blocked && !check('Q',2).blocked);
    assert(test.conflicts.check({'V',0},86).blocked);
    hit(test.geo.entry);assert(test.opened);
    {
        auto before=test.draft.key;
        test.advanced.recording=1;
        for(int vk:{int('N'),int('L'),9,122}){
            test.changeShortcut(1,vk,0);
            assert(test.advanced.recording==1 && !test.advanced.message.empty() && test.draft.key==before);
        }
        test.changeShortcut(1,162,0);
        assert(test.advanced.recording==-1 && test.advanced.message.empty() && test.draft.key==162);
        test.draft.key=before;
        std::cout<<"PASS: detail hold key uses Lamium conflicts with explicit modifier support\n";
    }
    click(Bind);assert(test.listening);
    auto keypress=[&](int k){ll::event::KeyInputEvent e{false,k};test.keyboard(e);assert(e.stopped);};
    keypress('N');assert(test.listening && !test.rejected.empty() && test.binding.key=='K');
    keypress(27);assert(!test.listening && test.opened && test.binding.key=='K');
    click(Bind);keypress(17);keypress('K');
    ll::event::KeyInputEvent chordUp{false,17,false};test.keyboard(chordUp);
    assert(!test.listening && test.binding.name()=="Ctrl+K");
    click(Save);assert(!test.opened);
    hit(test.geo.entry);assert(test.binding.name()=="Ctrl+K");
    click(Unbind);assert(test.binding.key==0);
    click(Bind);keypress('K');assert(test.binding.name()=="K");
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[{"device":"key","code":75}]}})";
    click(Save);assert(test.opened && test.listening && check('K').blocked);
    std::ofstream(lam)<<R"({"bindings":{"nightvision":[]}})";
    keypress('K');click(Save);assert(!test.opened && !check('K').blocked);
    std::ofstream(lam)<<"{";
    test.conflicts.refresh(true);assert(check('K').blocked);
    std::ofstream(lam)<<"{}";test.conflicts.refresh(true);assert(!check('K').blocked && check('C').blocked);
    TogglePress gate,flyGate{true};
    for(int key:{5,6}){
        gate.bind({key,0});assert(!gate.matches(key));
        flyGate.bind({key,0});assert(flyGate.matches(key));
        flyGate.observe(key,true,0,true);assert(flyGate.take({key,0}));
        flyGate.observe(key,true,0,true);assert(!flyGate.take({key,0}));
        flyGate.observe(key,false,0,true);
    }
    gate.bind({'K',0});
    gate.observe('K',true,0,false);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,false);
    gate.observe('K',true,1,true);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,true);
    gate.observe('K',true,0,true);assert(gate.take({'K',0}));
    gate.observe('K',true,0,true);assert(!gate.take({'K',0}));
    gate.observe('K',false,0,true);
    gate.observe('K',true,0,true);assert(gate.take({'K',0}));
    gate.bind({0,0});gate.observe('K',true,0,true);assert(!gate.take({0,0}));
    assert(saveEnabled(path,{'K',0},false));
    auto saved=nlohmann::json::parse(std::ifstream(path));
    assert(!saved["enabled"] && saved["opaqueCustom"]==42 && saved["scale"].get<float>()==scale);
    assert(saveEnabled(path,{'K',0},true));
    assert(!saveEnabled(path,{'L',0},false));
    assert(saveVillageLine(path,{'J',0},false));
    auto links=nlohmann::json::parse(std::ifstream(path));
    assert(!links["villageLine"] && links["creakingLine"] && links["enabled"] && links["opaqueCustom"]==42);
    assert(!saveVillageLine(path,{'K',0},true));
    assert(saveVillageLine(path,{'J',0},true));
    // Pause view at the supplied screenshot's 4x GUI scale. Draw the
    // production settings and editor against a recording UI context.
    ll::event::AfterUIRenderEvent ev;
    auto& ctx=ev.ctx;
"""
# A late OreUI overlay has its own frame queue, independent of ScreenView.
# Never suppress its render pass, even if the modal owns pause input.
for source in Path("src").rglob("*"):
    if source.suffix in {".h", ".cpp", ".hpp", ".inl"}:
        text=source.read_text("utf8")
        assert "OreUI::Scene::$render" not in text and "PauseDialogLayer" not in text, source
page+=r"""
    size_t nativePasses=0;
    auto renderPause=[&]{
        ctx.text.clear();ctx.rects=ctx.panels=0;ctx.glyphs.clear();ev.stopped=false;
        if(test.standalone)test.beforePause(ev,"pause_screen");
        assert(bool(Integration::pauseOwner.load())==(test.standalone && test.opened));
        assert(ev.stopped==(test.standalone && test.opened && test.inEditor));
        // The normal native render may consume its own queues on every
        // non-editor frame. It must never paint over an already drawn modal.
        if(!ev.stopped){
            assert(ctx.text.empty() && !ctx.rects && !ctx.panels && ctx.glyphs.empty());
            ++nativePasses;
        }
        bool modalAfter=test.standalone && test.opened && !test.inEditor;
        if(modalAfter)assert(test.pausePass==Integration::PausePass::Overlay);
        test.pause(ev,"pause_screen");
        if(modalAfter){
            assert(!ctx.text.empty() && !test.still.fills.empty());
            auto const& cover=test.still.fills.front();
            assert(cover.alpha==1.f && cover.box.x==0 && cover.box.y==0 &&
                   cover.box.w==ev.mSize.x && cover.box.h==ev.mSize.y);
        }
        // An extra after callback must not draw, click or queue a second time.
        auto counters=[&]{return std::tuple{ctx.text.size(),ctx.glyphs.size(),ctx.rects,
                                             ctx.batches,ctx.mClient.clicks,test.pending.size()};};
        auto before=counters();
        test.pause(ev,"pause_screen");
        assert(counters()==before);
    };
    auto contains=[&](std::string_view word){
        for(auto const& s:ctx.text) if(s.find(word)!=std::string::npos)return true;
        return false;
    };
    test.selectHost(lam);
    renderPause();assert(!test.standalone && ctx.text.empty() && test.until==Clock::time_point{});
    for(auto name:{"settings_screen","options_screen","settings.settings_screen","video_settings_screen",
                   "options_screen - video","settings.keyboard_options_screen"})assert(!scanLamiumTitle(name));
    for(auto name:{"hud_screen","pause_screen","lamium_custom","custom.settings_panel",""})assert(scanLamiumTitle(name));
    for(float k:{.15f,.25f,.75f,1.f,1.01f})for(float width:{450.f,640.f,1080.f}){
        float x=std::round((width-std::min(640.f,width-16))*.5f)+6;
        assert(lamiumLabelArea({x*k,12*k,60,14*k},width*k,343*k));
    }
    assert(lamiumLabelArea({230,78,181,14},641,343));
    assert(!lamiumLabelArea({220,39,80,14},641,343));
    assert(!lamiumLabelArea({12,22,200,22},641,343));
    auto queries=ctx.mClient.screenQueries;
    assert(!test.drawPause(ev,"settings_screen") && ctx.mClient.screenQueries==queries);
    assert(!showPauseEntry(true,"pause_screen","pause_screen",false));
    assert(!showPauseEntry(false,"hud_screen","pause_screen",false));
    assert(!showPauseEntry(false,"pause_screen","settings_screen",false));
    assert(!showPauseEntry(false,"pause_screen","pause_screen",true));
    assert(showPauseEntry(false,"pause.pause_screen","pause_screen",false));
    assert(!placePause(0,0) && !placePause(1,127));
    test.selectHost({});
    assert(test.standalone && !test.conflicts.connected() && !check('C').blocked);
    ctx.mClient.mInvGuiScale=.25f;
    {
        auto snapshot=nlohmann::json::parse(std::ifstream(path));
        test.homePage=0;
        for(float w:{256.f,320.f,426.f,512.f,638.f,853.f,960.f,1280.f})
        for(float h:{144.f,180.f,240.f,333.f,480.f,720.f}){
            ev.mSize={w,h};renderPause();
            hit(test.geo.entry);renderPause();
            assert(test.opened && contains("位置与布局") && contains("预览内容") && contains("高级内容"));
            assert(contains("统一按键设置") && !contains("紧凑面板") && !contains("外观与动画"));
            assert(contains("连线与动画") && contains("兼容其他") && contains("恢复默认"));
            assert(ctx.glyphs.size()==2 && ctx.glyphs.front()=="textures/ui/settings_glyph_color_2x");
            auto pick=[&](Rect r){objectClick(r);renderPause();};
            assert(contains("保存") && contains("保存并退出"));
            pick(test.categoryTile(1));assert(contains("外观") && contains("背景颜色") && ctx.glyphs.size()>=2);
            assert(contains("功能扩展") && !contains("收起空箱"));
            for(auto const& text:ctx.text)assert(text!="+" && text!="-");
            pick(test.homeControl(2,6));assert(test.advanced.active && test.advanced.tab==Adv::appearanceTab);
            assert(contains("保存") && contains("保存并退出"));
            assert(test.geo.map(test.detailExit).y+test.geo.map(test.detailExit).h<=h);
            pick(Adv::back);assert(test.homePage==2 && !test.advanced.active);pick(test.homeBack);
            pick(test.categoryTile(2));assert(contains("连线与动画") && !contains("功能扩展"));
            assert(test.advanced.tab==Adv::effectsTab);
            auto oldWidth=test.draft.display.villageWidth;
            auto oldTint=test.draft.display.linkColor(0);
            for(int i=0;i<4;++i){pick(Adv::fxStroke(i));assert(test.draft.display.villageWidth==i+1);}
            pick(Adv::fxStroke(oldWidth-1));
            pick(Adv::fxColors);assert(test.advanced.tab==Adv::colorTab);
            pick(Adv::swatch(0,4));assert(test.draft.display.linkColor(0)==Adv::links[4]);
            pick(Adv::colorGroupTab(2));assert(contains("成熟作物"));
            pick(Adv::colorRow(2));assert(test.picker.active && test.picker.frame==Preferences::RipeFrame);
            pick(ColorPicker::chip(3));pick(ColorPicker::apply);
            assert(!test.picker.active && test.draft.display.frameColor(Preferences::RipeFrame)==ColorPicker::palette[3]);
            peek::Settings colorRoundTrip;colorRoundTrip.apply(test.values());
            assert(colorRoundTrip.layout.frameColor(Preferences::RipeFrame)==ColorPicker::palette[3]);
            auto& frameStyle=test.draft.display;
            assert(!frameStyle.customCrops() && frameStyle.frameColor(Preferences::WheatFrame)==ColorPicker::palette[3]);
            pick(Adv::colorGroupTab(4));assert(contains("小麦") && contains("胡萝卜"));
            pick(Adv::colorRow(0));assert(test.picker.frame==Preferences::WheatFrame);
            assert(contains("边框与标记颜色") && !contains("预览背景颜色"));
            test.picker.paste("#000000");pick(ColorPicker::apply);
            assert(frameStyle.customCrops() && frameStyle.frameColor(Preferences::WheatFrame)==0);
            assert(frameStyle.frameColor(Preferences::CarrotFrame)==ColorPicker::palette[3]);
            peek::Settings savedWheat;savedWheat.apply(test.values());
            assert(savedWheat.layout.frameColor(Preferences::WheatFrame)==0);
            pick(Adv::resetColors);assert(!frameStyle.customCrops() && frameStyle.frameColor(Preferences::WheatFrame)==ColorPicker::palette[3]);
            pick(Adv::colorGroupTab(2));pick(Adv::resetColors);
            assert(frameStyle.frameColor(Preferences::RipeFrame)==0x7cff68);
            if(w==426 && h==333){
                auto original=frameStyle;
                int n=0;
                for(int g=0;g<int(std::size(Preferences::frameGroups));++g){
                    auto group=Preferences::frameGroups[g];assert(n==group.begin && group.end-group.begin<=7);
                    if(g)assert(!overlaps(Adv::colorGroupTab(g-1),Adv::colorGroupTab(g)));
                    pick(Adv::colorGroupTab(g));
                    for(;n<group.end;++n){
                        auto row=n-group.begin;
                        pick(Adv::swatch(row,2));assert(frameStyle.frameColor(n)==Adv::links[2]);
                        pick(Adv::colorRow(row));assert(test.picker.active && test.picker.frame==n);
                        test.picker.paste(ColorPicker::hex(0x201000+n));pick(ColorPicker::apply);
                        assert(frameStyle.frameColor(n)==0x201000u+n);
                    }
                }
                assert(n==Preferences::FrameCount);
                std::cout<<"PASS: "<<n<<" colors, all tabs, swatches, RGB, inheritance and per-group reset\n";
                peek::Settings allSaved;allSaved.apply(test.values());
                for(int j=0;j<n;j++)assert(allSaved.layout.frameColor(j)==0x201000u+j);
                frameStyle=original;
            }
            pick(Adv::colorGroupTab(0));test.draft.display.linkColor(0)=oldTint;pick(Adv::back);
            pick(Adv::fxSample);assert(test.advanced.tab==Adv::colorTab);pick(Adv::back);
            pick(Adv::back);
            pick(test.categoryTile(3));assert(!contains("已固定村民") && contains("框选与锁定") && contains("生物检测") && contains("HSA"));
            assert(contains("边框设置"));pick(test.homeControl(4,5));assert(test.advanced.tab==Adv::villageTab);pick(Adv::back);
            if(w==426 && h==333){
                test.consumedButtons=0;
                auto hover=[&](Rect area,const char* key){
                    auto r=test.geo.map(area);
                    test.dialogCursor=peek::Pointer{r.x+5,r.y+r.h*.5f};renderPause();
                    assert(test.help.tip && test.help.tip==tipFor(key));
                };
                hover(test.homeControl(4,2),"范围统计");pick(test.homeControl(4,2));
                hover(Adv::focusCell(3),"地面掉落物");hover(Adv::rateMode(2),"统计速率单位");pick(Adv::back);
                hover(test.homeControl(4,3),"生物检测");pick(test.homeControl(4,3));hover(Adv::focusCell(2),"记录数量变化");
                hover(Adv::censusMode(0),"站位中心");hover(Adv::censusUnit(1),"到访速率");hover(Adv::focusCell(9),"选择生物");pick(Adv::back);
                hover(test.homeControl(4,4),"结构生成点 HSA");pick(test.homeControl(4,4));hover(Adv::focusCell(8),"@hsa8");pick(Adv::back);
                test.dialogCursor=peek::Pointer{1,1};
            }
            pick(test.homeBack);pick(test.categoryTile(0));assert(contains("调整布局") && contains("物品统计"));
            // Editor links must behave like the other navigation rows, including on cached frames.
            auto checkLayoutLink=[&](Rect local){
                auto r=test.geo.map(local);
                auto old=test.dialogCursor;
                for(bool hover:{false,true,false}){
                    test.dialogCursor=hover?peek::Pointer{r.x+.5f*r.w,r.y+.5f*r.h}:peek::Pointer{1,1};
                    renderPause();
                    bool found=false;
                    for(auto const& fill:test.still.fills){
                        auto b=fill.box;
                        if(b.x==r.x && b.y==r.y && b.w==r.w && b.h==r.h){
                            assert(fill.color==(hover?0x49565fu:0x36383du));
                            found=true;
                        }
                    }
                    assert(found && !test.inEditor && !test.unsaved());
                }
                test.dialogCursor=old;
            };
            checkLayoutLink(test.placeBoth);
            pick(test.placeBoth);
            assert(test.inEditor && contains("生物检测") && contains(".0 m") && contains("容器预览") && contains("范围统计") && contains("特殊锁定提示条"));
            auto done=test.editor.parts(l).done;
            assert(done.x>0 && done.x+done.w<=w && done.y+done.h<=h);
            hit(done);renderPause();assert(!test.inEditor && test.homePage==1);
            pick(test.placeCamera);assert(contains("拖动预览框") && contains("独立位置"));
            checkLayoutLink(test.placeDrag);
            pick(test.placeDrag);assert(test.editor.camera && contains("自由镜头预览"));
            hit(test.editor.parts(l).done);renderPause();assert(!test.inEditor);
            pick(test.homeBack);pick(test.homeBack);
            assert(!test.unsaved());click(Cancel);renderPause();assert(!test.opened);
        }
        assert(nlohmann::json::parse(std::ifstream(path))==snapshot);
        std::cout<<"PASS: unified menu and simultaneous HUD samples at 48 viewport sizes; free camera entry and exit\n";
        test.homePage=-1;
    }
    for(float w:{256.f,320.f,426.f,512.f,638.f,853.f,960.f,1280.f})
        for(float h:{144.f,180.f,240.f,333.f,480.f,720.f}) {
            ev.mSize={w,h};renderPause();
            auto g=test.geo;
            assert(ctx.rects>=4 && ctx.text.size()==1 && ctx.text.front()=="容器预览");
            assert(g.entry.x>w*.65f && g.entry.y>h*.77f && g.entry.x+g.entry.w<=w && g.entry.y+g.entry.h<=h);
            assert(g.left>=0 && g.top>=0 && g.left+404*g.scale<=w && g.top+247*g.scale<=h);
            ll::event::MouseInputEvent entry{1,1,int(4*(g.entry.x+g.entry.w/2)),int(4*(g.entry.y+g.entry.h/2))};
            test.mouse(entry);renderPause();
            assert(entry.stopped && test.opened && contains("调整布局") && !ev.stopped);
            assert(ctx.glyphs.size()==5 && ctx.glyphs[0]=="textures/ui/settings_glyph_color_2x");
            assert(!contains("Lamium") && !contains("F6") && !contains("ContainerPeek"));
            assert(contains("预览对象") && contains("进阶设置"));
            objectClick(Adv::entry);renderPause();
            assert(test.advanced.active && contains("容量和红石信号条") && contains("左上角性能信息") && !contains("调整布局"));
            assert(contains("生物信息"));
            objectClick(Adv::mobInfoEntry);renderPause();assert(contains("驯服信息"));
            objectClick(Adv::back);renderPause();assert(test.advanced.tab==0);
            objectClick(Adv::barsEntry);renderPause();
            assert(contains("血条防重叠") && contains("预览示例") && contains("分类与外观") && !contains("生物信息"));
            objectClick(Adv::barsSwitch);renderPause();objectClick(Adv::displayMode(2));renderPause();
            objectClick(Adv::barsSwitch);objectClick(Adv::displayMode(0));
            objectClick(Adv::back);renderPause();
            objectClick(Adv::section(Adv::flightTab));objectClick(Adv::cameraHUD);renderPause();assert(contains("描边颜色") && contains("格子大小"));
            objectClick(Adv::section(Adv::filesTab));renderPause();
            assert(contains("设置一") && contains("设置四") && !contains("保存此设置") && contains("双击确认覆盖") && contains("未保存"));
            assert(contains("导入") && contains("导出"));
            objectClick(Adv::back);renderPause();assert(!test.advanced.active && contains("调整布局"));
            auto prior=test.draft.display.filters.disabled;
            objectClick(ObjectPage::entry);renderPause();
            assert(test.objects.active && !ev.stopped && contains("本类全开") && contains("大箱子") && !contains("调整布局"));
            objectClick(ObjectPage::tab(ty::Status));renderPause();
            assert(test.objects.total==5 && !contains("音符盒") && !contains("信标") && !contains("大箱子"));
            objectClick(ObjectPage::tab(ty::Displays));renderPause();
            assert(contains("音符盒") && contains("信标") && contains("床") && contains("嘎枝之心"));
            objectItem("beacon");objectItem("beacon");objectClick(ObjectPage::next);renderPause();
            assert(contains("蜂巢") && contains("蜂箱") && contains("刷怪笼") && contains("耕地"));
            objectClick(ObjectPage::tab(ty::Machinery));objectClick(ObjectPage::next);
            objectItem("button");renderPause();assert(contains("按下时长（游戏刻）") && contains("橡木") && contains("磨制黑石"));
            objectClick(ObjectPage::up);objectItem("pressure_plate");renderPause();
            assert(contains("检测周期（游戏刻）") && contains("轻质测重板（金）") && contains("重质测重板（铁）"));
            objectClick(ObjectPage::back);objectClick(ObjectPage::back);renderPause();
            assert(!test.objects.active && test.opened && contains("调整布局") && test.draft.display.filters.disabled==prior);
            auto rect=g.map(arrangeButton);
            simulatedCursor=WindowPointer{{rect.x+rect.w*.5f,rect.y+rect.h*.5f},false};
            renderPause();assert(!test.inEditor);
            simulatedCursor->left=true;renderPause();
            assert(test.inEditor && test.editor.selected && contains("完成"));
            simulatedCursor->left=false;renderPause();
            test.keyboard(esc);renderPause();assert(test.opened && !test.inEditor);
            ll::event::MouseInputEvent staleClick{1,1,0,0};
            test.mouse(staleClick);assert(staleClick.stopped && test.inEditor);
            renderPause();assert(contains("完成"));
            test.keyboard(esc);renderPause();assert(test.opened && !test.inEditor);
            simulatedCursor.reset();
            test.keyboard(esc);renderPause();assert(!test.opened);
        }
    ev.mSize={638,333}; renderPause();
    auto box=test.geo.entry;
    assert(box.x*4>2145 && box.y*4>1054 && box.x*4+box.w*4<=2552 && (box.y+box.h)*4<=1332);
    auto clickPause=[&](Rect r,bool consume=true){
        ll::event::MouseInputEvent e{1,1,int(4*(r.x+r.w*.5f)),int(4*(r.y+r.h*.5f))};
        test.mouse(e);assert(e.stopped==consume);renderPause();
    };
    auto control=[&](Action a){
        Rect target{};
        buttons([&](Button b){if(b.action==a && b.step>0) target=test.geo.map(b.box);});
        assert(target.w>0);clickPause(target);
    };
    clickPause({200,100,10,10},false);
#include "menu_return_fixture.inc"
    f6.stopped=false;test.keyboard(f6);renderPause();assert(!f6.stopped && !test.opened);
    clickPause(box);assert(test.opened);
    {
        auto original=test.draft.display;
        renderPause();auto baseText=ctx.text.size();auto baseRects=ctx.rects;
        auto baseline=nativePasses;
        auto begin=Clock::now();
        for(int pass=0;pass<5000;++pass){
            if(pass%50==0){
                simulatedForeground=false;
                test.polledPress=true;
                for(int i=0;i<12;++i){
                    renderPause();
                    assert(!ev.stopped && test.outOfFocus && !test.polledPress);
                    assert(ctx.text.size()==baseText && ctx.rects==baseRects);
                    ll::event::MouseInputEvent wheel{4,120,480,360};
                    test.mouse(wheel);assert(wheel.stopped);
                    ll::event::KeyInputEvent escape{};test.keyboard(escape);assert(escape.stopped);
                    assert(test.pending.empty() && Integration::pauseOwner.load()==&test);
                }
                assert(test.opened && !test.drawingDialog.load());
                simulatedForeground=true;
            }
            renderPause();
            assert(test.opened && ctx.text.size()==baseText && ctx.rects==baseRects && test.pending.empty());
        }
        assert(nativePasses==baseline+6200);
        assert(original.scale==test.draft.display.scale && original.x==test.draft.display.x);
        std::cout<<"PASS: 5000 foreground + 1200 background frames, 100 focus returns, constant controls, "<<
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-begin).count()<<" ms simulated\n";
    }
    {
        auto oldLeft=test.leftWasDown;
        test.leftWasDown=false;
        auto motion=[&](int button=MouseAction::ActionMove,int data=0){
            ll::event::MouseInputEvent e{button,data,44,80};
            test.mouse(e);return e.stopped;
        };
        assert(!motion() && test.pointer.x==11 && test.pointer.y==20);
        assert(motion(7) && motion(0,1));
        {
            using namespace std::chrono;
            auto& cadence=test.cadence;
            cadence={};
            auto stamp=Clock::now();
            auto advance=[&](int ms){return cadence.frame(stamp+=milliseconds(ms));};
            for(int i=0;i<30;++i)advance(109);
            assert(!cadence.slow); // no preceding normal pace
            for(int i=0;i<12;++i)advance(16);
            advance(111);advance(16);
            for(int i=0;i<3;++i)advance(109);
            assert(!cadence.slow && motion(7));
            advance(108);
            assert(cadence.slow && !motion(7) && motion(7,1));
            test.leftWasDown=true;assert(motion(7));test.leftWasDown=false;
            test.standalone=false;assert(motion(7));test.standalone=true;
            simulatedForeground=false;assert(motion(7));simulatedForeground=true;
            auto restored=timing::events[timing::CadenceRestored].load();
            assert(!advance(17) && cadence.slow);
            assert(advance(14) && !cadence.slow && motion(7));
            assert(timing::events[timing::CadenceRestored].load()==restored+1);
            for(int i=0;i<12;++i)advance(16);
            for(int i=0;i<5;++i)advance(110);
            assert(cadence.slow && !advance(850) && !cadence.slow);
            assert(timing::events[timing::CadenceRestored].load()==restored+1);
            cadence={};
            std::cout<<"PASS: foreground idle transition, real relative wake motion, capture guards and recovery\n";
        }
        for(int key:{1,2,4,5,6}){mouseHeld=key;assert(motion());mouseHeld=0;}
        for(auto block:{&test.listening,&test.advanced.listenPin,&test.advanced.listenFlight,&test.advanced.listenLink,
                        &test.objects.searching,&test.picker.active,&test.confirmingExit,&test.choosingLanguage,
                        &test.polledPress,&test.leftWasDown,&test.closeOnRelease,&test.outOfFocus}){
            assert(!*block);*block=true;assert(motion());*block=false;
        }
        for(auto bits:{&test.consumedButtons,&test.sideReleases,&test.flightHeld}){
            *bits=2;assert(motion());*bits=0;
        }
        test.number.begin(test.draft,Size,test.geo.local(test.pointer).x);
        assert(test.number.down && motion());
        test.number.down=false;assert(motion());test.number.finish(test.draft,false);
        mask=1;assert(motion());mask=0;
        simulatedForeground=false;assert(motion());simulatedForeground=true;
        test.standalone=false;assert(motion());test.standalone=true;
        Integration::pauseOwner.store(nullptr);assert(motion());Integration::pauseOwner.store(&test);
        test.drawingDialog=true;
        for(int i=0;i<8000;++i)assert(motion());
        test.drawingDialog=false;
        assert(!motion() && test.pending.empty());
        test.leftWasDown=oldLeft;
        std::cout<<"PASS: real foreground pause idle motion only, modal capture, five mouse buttons, background, Lamium and 8000 busy moves\n";
    }
    auto moveCursor=[&](float x,float y) {
        ll::event::MouseInputEvent e{0,0,int(x*4),int(y*4)};
        test.mouse(e);assert(e.stopped==test.inEditor);
        renderPause();
        assert(test.pointer.x==e.px*.25f && test.pointer.y==e.py*.25f);
    };
    auto checkMouseCapture=[&]() {
        for(int b:{0,1,2,3,4,5,6,7}) for(int data:{1,0}) {
            ll::event::MouseInputEvent e{b,data,4,4};
            // A missing OS cursor no longer invents a held left button.
            // Only an unmodified idle move may reach the pause screen.
            bool hover=b==0 && !data && test.standalone && !test.inEditor;
            test.mouse(e);assert(e.stopped==!hover);
        }
    };
    checkMouseCapture();
    moveCursor(50,120);
    ll::event::MouseInputEvent relative{7,0,-12,20};
    test.mouse(relative);renderPause();
    assert(relative.stopped && test.pointer.x==47 && test.pointer.y==125);
    auto baseline=nlohmann::json::parse(std::ifstream(path));
    clickPause({2,2,10,10});assert(test.opened);
    control(Bind);keypress('C');renderPause();
    assert(!test.listening && test.binding.key=='C' && !contains("Lamium"));
    clickPause(test.geo.map(arrangeButton));
    assert(test.inEditor && editor.selected && contains("完成") && !contains("F6") && contains("自动保存"));
    clickPause({0,0,1,1});assert(editor.selected);
    auto tag2=editor.parts(l).tag;
    auto start2=editor.panel(l);
    clickPause(tag2);assert(editor.moving());
    moveCursor(tag2.x+tag2.w*.5f-65,tag2.y+tag2.h*.5f-25);
    ll::event::MouseInputEvent release{1,0,int(test.pointer.x*4),int(test.pointer.y*4)};
    test.mouse(release);renderPause();
    assert(release.stopped && !editor.moving() && std::abs(editor.panel(l).x-start2.x)>20);
    auto movedLayout=nlohmann::json::parse(std::ifstream(path));
    assert(contains("已保存") && movedLayout["x"]!=baseline["x"]);
    assert(movedLayout["toggleKey"]==baseline["toggleKey"] && movedLayout["opaqueCustom"]==42);
    clickPause(editor.parts(l).done);assert(!test.inEditor && test.opened);
    control(Cancel);assert(test.opened && test.confirmingExit && contains("更改还没保存"));
    assert(contains("保存并退出") && contains("不保存退出") && contains("继续修改"));
    clickPause(test.geo.map(exitRow(1)));renderPause();
    assert(!test.opened && nlohmann::json::parse(std::ifstream(path))==movedLayout);
    clickPause(box);assert(test.binding.key=='K');
    assert(std::abs(l.x-movedLayout["x"].get<float>())<.0001f);
    clickPause(test.geo.map(arrangeButton));
    moveCursor(editor.parts(l).tag.x+4,editor.parts(l).tag.y+4);
    wheel.stopped=false;test.mouse(wheel);renderPause();
    assert(wheel.stopped && l.scale>scale);
    test.keyboard(esc);renderPause();assert(!test.inEditor && test.opened);
    assert(nlohmann::json::parse(std::ifstream(path))["scale"]>baseline["scale"]);
    held=true;control(Save);
    assert(test.opened && test.closeOnRelease && contains("保存并完成") && contains("返回") && !ev.stopped);
    renderPause();assert(test.opened && !ev.stopped && ctx.mClient.name=="pause_screen");
    ll::event::MouseInputEvent up{1,0,100,100},outsideMove{0,0,32,10};
    held=false; test.mouse(up);renderPause();assert(up.stopped);
    auto stayedPaused=[&] {
        for(int i=0;i<12;i++){
            assert(!ev.stopped && !test.opened && !test.modal() && !test.closeOnRelease);
            assert(ctx.text.size()==1 && ctx.text.front()=="容器预览" && !ctx.panels);
            assert(ctx.mClient.name=="pause_screen" && ctx.glyphs.empty());
            renderPause();
        }
        test.mouse(outsideMove);
        assert(!outsideMove.stopped);
    };
    stayedPaused();
    auto updated=nlohmann::json::parse(std::ifstream(path));
    assert(!test.opened && updated["scale"]>baseline["scale"] && updated["opaqueCustom"]==42);
    // A native pause screen can throttle before the standalone dialog opens.
    {
        auto& tap=test.cancelPress;
        auto point=Pointer{box.x+4,box.y+4};
        auto fast=timing::events[timing::FastTap].load();
        std::this_thread::sleep_for(std::chrono::milliseconds(101));
        tap.record(point);tap.released(point);
        renderPause();
        assert(test.opened && !test.cadence.slow && timing::events[timing::FastTap].load()==fast+1);
        auto downs=timing::events[timing::Down].load();
        ll::event::MouseInputEvent delayed{1,1,8,8};
        test.mouse(delayed);
        assert(delayed.stopped && timing::events[timing::Down].load()==downs);
        keypress(27);renderPause();stayedPaused();
        std::cout<<"PASS: already slow native pause entry opens first frame and rejects delayed duplicate\n";
    }
    test.cancelPress.record({1,1});
    renderPause();assert(!test.opened);
    test.cancelPress.record({box.x+4,box.y+4});
    std::this_thread::sleep_for(std::chrono::milliseconds(42));
    renderPause();assert(test.opened && !ev.stopped);
    renderPause();assert(test.opened && test.pending.empty());
    keypress(27);renderPause();stayedPaused();
    // No game button events after opening. Simulate Windows down, motion,
    // release, completion, closing the dialog and reloading the configuration.
    clickPause(box);
    auto physical=[&](Pointer point,bool down) {
        simulatedCursor=WindowPointer{point,down}; renderPause();
    };
    auto tapPhysical=[&](Rect rect) {
        Pointer mid{rect.x+rect.w/2,rect.y+rect.h/2};
        physical(mid,false);physical(mid,true);physical(mid,false);
    };
    // A short press can finish before the next foreground render.
    physical({1,1},false);
    auto quick=test.geo.map(Adv::entry);
    {
        auto& tap=test.cancelPress;
        auto p=Pointer{quick.x+5,quick.y+5};
        Rect surface{0,0,test.viewportW,test.viewportH};
        Pointer point{};
        auto recover=[&](bool slow){return tap.take(surface,surface.w,surface.h,&point,true,slow);};
        tap.record(p);
        assert(!recover(true)); // no release
        tap.released({p.x+10,p.y});assert(!recover(true)); // dragged away
        tap.record(p);tap.released(p);
        assert(!recover(false) && recover(true) && !recover(true));
        assert(tap.duplicateTap() && !tap.duplicateTap());
        tap.record(p);tap.released(p);assert(recover(true));
        tap.record(p);assert(!tap.duplicateTap()); // a new down supersedes the old pair
        tap.clear();renderPause();test.cadence={};
        auto fast=timing::events[timing::FastTap].load();
        std::this_thread::sleep_for(std::chrono::milliseconds(101));
        tap.record(p);
        assert(!recover(false)); // a long frame still needs a real up
        tap.released(p);
        physical({1,1},false);
        assert(test.advanced.active && !test.cadence.slow && timing::events[timing::FastTap].load()==fast+1);
        auto edges=timing::events[timing::Down].load();
        ll::event::MouseInputEvent delayed{1,1,8,8};
        test.mouse(delayed);
        assert(delayed.stopped && timing::events[timing::Down].load()==edges);
        test.cadence={};
        tapPhysical(test.geo.map(Adv::back));assert(!test.advanced.active);
        std::cout<<"PASS: first slow frame consumes completed tap once, skips drag and delayed duplicate\n";
    }
    {
        auto& tap=test.cancelPress;
        Pointer p{quick.x+5,quick.y+5};
        simulatedCursor.reset();
        renderPause();assert(!test.leftWasDown);
        tap.record(p,false);held=true;renderPause();
        assert(tap.waitingForRelease() && !test.advanced.active);
        held=false;
        std::this_thread::sleep_for(std::chrono::milliseconds(42));
        renderPause();assert(!test.advanced.active); // hidden down alone
        tap.released({p.x+12,p.y});renderPause();
        assert(!test.advanced.active && !tap.waitingForRelease());
        tap.record(p,false);tap.released(p);
        std::this_thread::sleep_for(std::chrono::milliseconds(42));
        renderPause();assert(test.advanced.active);
        auto count=timing::events[timing::Down].load();
        ll::event::MouseInputEvent duplicate{1,1,8,8};
        test.mouse(duplicate);renderPause();
        assert(duplicate.stopped && timing::events[timing::Down].load()==count);
        tapPhysical(test.geo.map(Adv::back));assert(!test.advanced.active);
        tap.record(p,false);tap.released(p);
        simulatedForeground=false;renderPause();
        simulatedForeground=true;renderPause();assert(!test.advanced.active);
        LamiumCancel host;
        Rect r{0,0,100,100};host.arm(r,100,100);
        host.record({5,5},false);host.released({5,5});
        assert(!host.take(r,100,100));
        std::cout<<"PASS: hidden cursor first click, split messages, no down-only, drag, late duplicate, blur or host leak\n";
    }
    test.cancelPress.record({quick.x+5,quick.y+5});
    std::this_thread::sleep_for(std::chrono::milliseconds(42));
    physical({1,1},false);
    assert(test.advanced.active);
    renderPause();assert(test.advanced.active);
    tapPhysical(test.geo.map(Adv::back));
    assert(!test.advanced.active);
    auto hoverTest=[&](Rect area,std::string_view key,bool camera=false){
        auto r=test.geo.map(area);
        physical({r.x+5,r.y+r.h/2},false);
        if(test.help.tip!=tipFor(key,camera))std::cerr<<"Hover failed at "<<key<<" tab "<<test.advanced.tab<<" page "<<test.advanced.page<<" filtered "<<test.advanced.query<<" active "<<test.advanced.active<<"\n";
        assert(test.help.tip==tipFor(key,camera));
        auto before=ctx.text.size();
        test.help.since-=std::chrono::seconds(1);renderPause();
        assert(ctx.text.size()>before);
        auto b=fitHelp(test.help.tip->get(l.language),test.help.anchor,638,333,test.geo.scale);
        assert(contains(b.lines[0]));
        physical({1,1},false);
        assert(ctx.text.size()==before && !test.help.tip);
    };
    auto stress=[&](char const* page){
        physical({1,1},false);
        auto values=test.values();auto queue=test.pending.capacity();auto count=ctx.rects;
        auto& sample=ctx.mScreenContext;
        sample.recording=true;sample.reset();renderPause();
        auto baseline=sample.pixels;auto order=sample.textBoundaries;
        auto nativeText=ctx.text;auto icons=ctx.glyphs;
        assert(!sample.meshes && !baseline.empty());
        mce::MaterialPtr::present=true;
        for(int frame=0;frame<6;++frame){
            sample.reset();
            if(!frame)test.still.invalidate();
            mce::MaterialPtr::placeholder=frame==4;
            sample.projection.matrix[2][3]=frame==5?1.f:0.f;
            renderPause();
            assert(sample.pixels==baseline && sample.textBoundaries==order);
            assert(ctx.text==nativeText && ctx.glyphs==icons && !sample.currentShaderColor);
            if(frame<4){
                assert(sample.meshes && sample.meshes<=test.still.layers.size() && ctx.rects<count);
                if(!frame)std::cout<<"MESH "<<page<<" fills "<<count<<" -> mesh submissions "<<sample.meshes
                                   <<", remaining fills "<<ctx.rects<<", identical colors, alpha and layer order\n";
            }else assert(!sample.meshes && ctx.rects==count);
        }
        mce::MaterialPtr::present=false;
        sample.projection.matrix[2][3]=0;sample.recording=false;sample.reset();
        auto size=ctx.text.size();auto capacity=ctx.text.capacity();
        auto start=peek::Clock::now();
        auto fills=test.still.fills.capacity(),lines=test.still.lines.capacity(),layers=test.still.layers.capacity();
        auto retained=ctx.text;
        auto passes=nativePasses;
        for(int i=0;i<30000;++i){
            if(i%37==0)test.still.invalidate();
            ctx.batches=0;renderPause();
            assert(test.still.fills.capacity()==fills && test.still.lines.capacity()==lines && test.still.layers.capacity()==layers);
            assert(ctx.text==retained);
            assert(test.opened && ctx.rects==count && ctx.text.size()==size && ctx.text.capacity()==capacity && ctx.batches>0 && ctx.batches<=7);
            assert(test.pending.empty() && test.pending.capacity()==queue && !test.help.tip);
        }
        assert(test.values()==values && nativePasses-passes==30000);
        std::cout<<"STRESS "<<page<<" 30000 frames, rects "<<count<<" flushes/frame "<<ctx.batches<<" mocked CPU us/frame "
                 <<std::chrono::duration<double,std::micro>(peek::Clock::now()-start).count()/30000<<"\n";
    };
    // Optional accelerated soak. This checks the number of frame calls,
    // not wall time, real GPU presentation or native input latency.
    auto longFrames=[]{
        char* value=nullptr;size_t len=0;
        bool on=_dupenv_s(&value,&len,"PEEK_MENU_LONG_FRAMES")==0 && len>1;
        std::free(value);return on;
    }();
    auto soak=[&](char const* page,auto draw){
        if(!longFrames)return;
        auto pass=[&]{
            ctx.glyphs.clear();ctx.batches=ctx.rects=0;
            draw();
        };
        pass();
        auto values=test.values();
        auto capacities=[&]{
            return std::array{test.still.fills.capacity(),test.still.lines.capacity(),
                test.still.layers.capacity(),test.pending.capacity(),ctx.glyphs.capacity(),
                ctx.text.capacity(),ctx.queued.capacity()};
        };
        auto cap=capacities();
        auto names=ctx.text;
        auto icons=ctx.glyphs;
        auto passes=nativePasses;
        for(int i=1;i<=216000;++i){
            pass();
            if(test.standalone)assert(nativePasses-passes==size_t(i));
            assert(test.opened && test.pending.empty() && ctx.queued.empty());
            assert(cap==capacities() && names==ctx.text && icons==ctx.glyphs);
            if(i%108000==0){
                assert(test.values()==values);
                std::cout<<"SOAK "<<page<<" "<<i<<" simulated frames, stable buffers and draft\n";
            }
        }
    };
    stress("settings");
    soak("settings",renderPause);
    if(longFrames){
        tapPhysical(test.geo.map(Adv::entry));
        tapPhysical(test.geo.map(Adv::section(Adv::filesTab)));
        physical({1,1},false);assert(test.advanced.tab==Adv::filesTab);
        soak("presets",renderPause);
        tapPhysical(test.geo.map(Adv::back));
        assert(!test.advanced.active && !test.unsaved());
    }
    test.listening=true;
    renderPause();assert(contains(tr::word("请按新键",l.language)));
    stress("waiting-for-key");
    assert(test.still.expires==Clock::time_point::max());
    {
        ll::event::KeyInputEvent escape{};
        test.keyboard(escape);renderPause();
        assert(escape.stopped && !test.listening && test.opened && !test.confirmingExit);
        assert(!contains(tr::word("请按新键",l.language)));
    }
    auto checkOverlay=[&]{
        auto previous=test.values();
        auto colorsAt=[&](Pointer p){
            ctx.capture=true;ctx.covered=false;ctx.under.clear();
            physical(p,false);
            ctx.capture=false;
            assert(ctx.covered && !ctx.under.empty() && !test.help.tip);
            return ctx.under;
        };
        auto still=colorsAt({1,1});
        for(int y=8;y<244;y+=15)for(int x=12;x<402;x+=27){
            auto r=test.geo.map({float(x),float(y),1,1});
            assert(colorsAt({r.x,r.y})==still);
        }
        assert(previous==test.values());
    };
    // The old shortcut is gone. HUD timing lives in Advanced only. Dismissing
    // the color picker cannot change the switch or the object under it.
    assert(!test.unsaved());
    auto priorTiming=l.diagnostics;
    constexpr Rect timingBox{292,186,100,18};
    tapPhysical(test.geo.map(timingBox));
    assert(l.diagnostics==priorTiming && !test.unsaved() && !contains("左上角性能信息"));
    tapPhysical(test.geo.map(Adv::entry));
    tapPhysical(test.geo.map(Adv::section(0)));
    tapPhysical(test.geo.map(Adv::toggle(2)));
    assert(l.diagnostics!=priorTiming && test.unsaved() && contains("左上角性能信息"));
    tapPhysical(test.geo.map(Adv::toggle(2)));tapPhysical(test.geo.map(Adv::back));
    assert(l.diagnostics==priorTiming && !test.unsaved());
    auto beforeColors=l;
    tapPhysical(test.geo.map(ColorPicker::entry));assert(test.picker.active && contains("预览背景颜色"));checkOverlay();stress("picker");
    tapPhysical(test.geo.map(ColorPicker::field));keypress('F');keypress(13);renderPause();
    assert(test.picker.active && !test.picker.valid() && contains("请输入六位色号"));
    test.picker.paste("#08a2Cf");assert(test.picker.code=="08A2CF");
    tapPhysical(test.geo.map(ColorPicker::apply));assert(!test.picker.active && l.adaptiveColors && l.background==0x08a2d0);
    tapPhysical(test.geo.map(ObjectPage::entry));tapPhysical(test.geo.map(ObjectPage::tab(ty::Friendly)));
    Rect rabbit{};auto rid=ty::lookup("rabbit");
    test.objects.each([&](size_t i,Rect r){if(i==rid)rabbit=r;});
    assert(rabbit.w && ObjectPage::paintBox(rabbit).x>ObjectPage::objectName(rabbit).x+ObjectPage::objectName(rabbit).w);
    tapPhysical(test.geo.map(ObjectPage::paintBox(rabbit)));assert(test.picker.active && test.picker.index==rid);checkOverlay();stress("object-picker");
    tapPhysical(test.geo.map(ColorPicker::chip(12)));tapPhysical(test.geo.map(ColorPicker::apply));
    assert(l.backgrounds[rid]==ColorPicker::palette[12]+1 && l.filters.disabled==beforeColors.filters.disabled);
    assert(l.previewColor(rid,0)==ColorPicker::palette[12] && l.previewColor(ty::lookup("pig"),1)==0x08a2cf);
    tapPhysical(test.geo.map(ObjectPage::paintBox(rabbit)));tapPhysical(test.geo.map(ColorPicker::inherit));keypress(27);renderPause();
    assert(!test.picker.active && l.backgrounds[rid] && test.objects.active);
    tapPhysical(test.geo.map(ObjectPage::back));keypress(27);renderPause();
    assert(test.confirmingExit && contains("更改还没保存") && test.opened);checkOverlay();stress("unsaved");
    auto initialExit=test.exitIndex;
    keypress(9);assert(test.exitIndex==(initialExit+1)%3);
    mask=2;keypress(9);mask=0;assert(test.exitIndex==initialExit);
    keypress(39);keypress(37);assert(test.exitIndex==initialExit);
    auto oldScale=l.scale;
    ll::event::MouseInputEvent overModal{4,1,10,10};test.mouse(overModal);renderPause();assert(overModal.stopped && l.scale==oldScale);
    tapPhysical(test.geo.map(timingBox));assert(test.confirmingExit && l.diagnostics==priorTiming);
    keypress(27);renderPause();assert(!test.confirmingExit && test.unsaved());
    keypress(27);renderPause();keypress(40);keypress(40);keypress(13);renderPause();
    assert(!test.confirmingExit && test.opened && test.unsaved());
    // Verify failed Save leaves all edits in place. Retry from the prompt.
    auto realPath=test.reader.file;test.reader.file="missing-prompt-folder/config.json";
    keypress(27);renderPause();tapPhysical(test.geo.map(exitRow(0)));
    assert(test.failed && test.opened && test.unsaved() && !test.confirmingExit);
    test.reader.file=realPath;keypress(27);renderPause();tapPhysical(test.geo.map(exitRow(0)));
    assert(!test.opened && !test.failed);
    simulatedCursor.reset();clickPause(box);assert(test.opened && !test.unsaved() && l.backgrounds[rid]==ColorPicker::palette[12]+1);
    auto savedColors=nlohmann::json::parse(std::ifstream(path));
    assert(savedColors["objectColors"]["rabbit"]==ColorPicker::palette[12] && savedColors["backgroundColor"]==0x08a2cf);
    l=beforeColors;
    keypress(27);renderPause();keypress(13);renderPause();assert(!test.opened);
    simulatedCursor.reset();clickPause(box);assert(test.opened && !test.unsaved() && !l.background && !l.backgrounds[rid]);
    std::cout<<"PASS: unsaved prompt save, retry, resume, discard, advanced-only timing control, global and per-object RGB, all colors and settings reload\n";
    auto oldPreview=l.enabled;auto priorScale=l.scale;
    for(int i:{1,2,3,4,0}){
        auto lang=Lang(i);
        tapPhysical(test.geo.map(langButton));assert(test.choosingLanguage && contains("Language"));
        assert(contains("Language  "+std::string(tr::native[size_t(l.language)])));
        if(i==0){stress("language");checkOverlay();}
        for(auto name:tr::native)assert(contains(name));
        tapPhysical(test.geo.map(langRow(i)));assert(!test.choosingLanguage && l.language==lang);
        assert(contains(tr::word("水平位置",lang)) && contains(tr::word("保存并完成",lang)));
        hoverTest({207,37,83,17},"水平位置");
        hoverTest({12,121,83,17},"不透明度");
        int sounds=ctx.mClient.clicks;
        tapPhysical(test.geo.map(Adv::entry));
        assert(ctx.mClient.clicks==sounds+1);
        tapPhysical(test.geo.map(Adv::appearanceEntry));
        assert(contains(tr::word("预览字号",lang)) && contains(tr::word("使用引导",lang)));
        if(i==0)stress("appearance");
        tapPhysical(test.geo.map(Adv::guideButton));
        assert(contains(tr::word("知道了",lang)));
        if(i==0)stress("guide");
        tapPhysical(test.geo.map(Adv::back));tapPhysical(test.geo.map(Adv::conflictsButton));
        assert(test.advanced.tab==Adv::appearanceTab);
        test.homeOpen(Adv::keyTab);test.still.invalidate();renderPause();
        assert(contains(tr::word("预览开关",lang)));
        if(i==0)stress("conflicts");
        tapPhysical(test.geo.map(Adv::section(0)));
        sounds=ctx.mClient.clicks-1;
        if(i==0){
            stress("advanced");
            auto visit=[&](auto entry,int tab,char const* name){
                tapPhysical(test.geo.map(entry));assert(test.advanced.tab==tab);
                stress(name);soak(name,renderPause);
            };
            visit(Adv::focusEntry,Adv::focusTab,"lock");tapPhysical(test.geo.map(Adv::back));
            visit(Adv::areaEntry,Adv::areaTab,"area");
            tapPhysical(test.geo.map(Adv::back));
            visit(Adv::hsaEntry,Adv::hsaTab,"hsa");
            tapPhysical(test.geo.map(Adv::back));
            tapPhysical(test.geo.map(Adv::keysEntry));assert(test.advanced.tab==0);
            test.homeOpen(Adv::keyTab);renderPause();stress("key-bindings");
            tapPhysical(test.geo.map(Adv::back));
            visit(Adv::villageEntry,Adv::villageTab,"village");
            visit(Adv::villageRules,Adv::rulesTab,"visibility");
            visit(Adv::diagnosticsEntry,Adv::diagnosticsTab,"diagnostics");
            tapPhysical(test.geo.map(Adv::section(0)));
            auto original=l.tools;
            bool before=l.tools.on(51);
            if(!before)l.tools.flip(51);
            auto count=peek::perf209::buckets[peek::perf209::Menu].count.load();
            tapPhysical(test.geo.map(Adv::section(0)));
            tapPhysical(test.geo.map(Adv::barsEntry));assert(test.advanced.tab==Adv::barsTab);
            stress("bar-settings");
            soak("bar-settings",renderPause);
            assert(peek::perf209::buckets[peek::perf209::Menu].count.load()>=count+30000);
            l.tools=original;
            tapPhysical(test.geo.map(Adv::back));
            sounds=ctx.mClient.clicks-1;
        }
        hoverTest(Adv::toolsButton,"功能扩展");
        assert(ctx.mClient.clicks==sounds+1);
        tapPhysical(test.geo.map(Adv::toolsButton));
        assert(ctx.mClient.clicks==sounds+2);
        if(i==0){
            stress("tools");
            // A render may split the modifier and digit events while the
            // physical keys are already up. Check the resulting visible label.
            for(int n:{8,9,10,6,3,5,7,2,4,1}){
                typeRange(162);renderPause();
                typeRange((n%2?48:96)+n%10);
                ll::event::KeyInputEvent up{false,162,false};test.keyboard(up);
                renderPause();
                assert(test.advanced.page==n-1 && contains(std::to_string(n)+"/10"));
            }
            std::cout<<"PASS: all ten visible category labels after delayed Ctrl shortcuts across render frames\n";
            tapPhysical(test.geo.map(Adv::groupButton));stress("categories");
            tapPhysical(test.geo.map(Adv::groupItem(0)));
            tapPhysical(test.geo.map(Adv::searchBox));typeRange('H');stress("tool-search");
            soak("tool-search",renderPause);typeRange(27);
            renderPause();
            sounds=ctx.mClient.clicks-2;
            assert(test.still.expires==Clock::time_point::max());
            auto cell=test.geo.map(Adv::option(0,0));
            Pointer pt{cell.x+25,cell.y+9};
            physical(pt,false);
            assert(test.still.retains({pt.x+10,pt.y}) && !test.still.retains({pt.x,pt.y+25}));
            physical({1,1},false);
        }
        auto flags=l.tools.flags;
        for(int page=0;page<10;++page){
            assert(test.advanced.page==page);
            hoverTest(Adv::prev,"@toolPrev");hoverTest(Adv::next,"@toolNext");
            if(page<8){
                for(int x=Adv::start[page];x<Adv::start[page+1];++x){
                    auto r=Adv::option(x-Adv::start[page],page);
                    auto name=Adv::functions[Adv::order[x]];
                    assert(tipFor(name));
                    hoverTest(r,name);
                    auto box=test.geo.map(r);
                    physical({box.x+4,box.y+box.h/2},false);
                    auto since=test.help.since;
                    for(float u:{.25f,.91f}){
                        physical({box.x+box.w*u,box.y+box.h/2},false);
                        assert(test.help.tip==tipFor(name) && since==test.help.since);
                    }
                    physical({1,1},false);
                }
            }else if(page==8){
                test.advanced.tab=Adv::tuneTab;test.still.invalidate();renderPause();
                for(int a=0;a<4;++a)hoverTest(Adv::toolCategory(a),"@toolGroup");
                char const* labels[]={"@toolX","@toolEnter","@toolY","@toolResize","@toolSize","@toolHold"};
                for(int a=0;a<6;++a)hoverTest(Adv::adjust(a),labels[a]);
                test.advanced.tab=Adv::toolsTab;test.still.invalidate();renderPause();
            }
            assert(flags==l.tools.flags && ctx.mClient.clicks==sounds+2+page);
            tapPhysical(test.geo.map(Adv::next));
        }
        assert(ctx.mClient.clicks==sounds+12 && test.advanced.page==0);
        test.lastClick=peek::Clock::now();test.requestClick(true);renderPause();
        assert(ctx.mClient.clicks==sounds+12);
        test.lastClick-=std::chrono::seconds(1);test.requestClick(true);test.requestClick(true);renderPause();
        assert(ctx.mClient.clicks==sounds+13);
        tapPhysical(test.geo.map(Adv::section(Adv::flightTab)));tapPhysical(test.geo.map(Adv::cameraHUD));
        assert(contains(tr::word("镜头独立布局",lang)) && contains(tr::word("仅已开启的预览对象",lang)));
        hoverTest({18,61,143,20},"镜头独立布局",true);
        hoverTest({211,85,143,20},"仅已开启的预览对象",true);
        hoverTest({209,133,78,20},"不透明度",true);
        tapPhysical(test.geo.map(Adv::section(Adv::effectsTab)));renderPause();
        hoverTest(Adv::heartLink,"嘎枝与嘎枝之心连线");
        hoverTest(Adv::colorPage,"颜色设置");
        for(int i=0;i<peek::linkWidthCount;++i)hoverTest(Adv::stroke(i),"连线粗细");
        tapPhysical(test.geo.map(Adv::colorPage));
        assert(contains(tr::word("嘎枝框",lang)) && contains(tr::word("树心框与连线",lang)));
        tapPhysical(test.geo.map(Adv::back));
        assert(contains(tr::word("嘎枝与嘎枝之心连线",lang)));
        assert(test.advanced.tab==Adv::effectsTab && contains(tr::word("村民连线",lang)) && contains(tr::word("连线开关键",lang)));
        if(lang==Lang::Chinese)assert(contains("连接键") && !contains("村民连线键"));
        tapPhysical(test.geo.map(Adv::section(Adv::flightTab)));
        assert(test.advanced.tab==Adv::flightTab && contains(tr::word("内置摄像机",lang)));
        assert(contains(tr::word("飞行速度",lang)) && contains(tr::word("内置开关键",lang)));
        auto savedFlight=l.flightKey;
        sideKeys=1u<<5;tapPhysical(test.geo.map(Adv::flightBind));renderPause();
        assert(test.advanced.listenFlight && contains(tr::word("按键或侧键",lang)));
        sideKeys=0;renderPause();sideKeys=1u<<6;renderPause();
        assert(!test.advanced.listenFlight && l.flightKey==6 && contains("Mouse 5"));
        sideKeys=0;renderPause();
        assert(sideEvent(6,0));l.flightKey=savedFlight;
        hoverTest({14,105,84,20},"内置开关键");
        hoverTest({209,105,78,20},"飞行速度");
        hoverTest(Adv::source(0),"自动（优先 Lamium）");
        auto modeBefore=l.cameraMode;
        tapPhysical(test.geo.map(Adv::source(0)));assert(test.usesFlight() && contains(tr::word("将使用内置摄像机",lang)));
        tapPhysical(test.geo.map(Adv::source(2)));assert(!test.usesFlight() && contains(tr::word("未启用 Lamium，摄像机暂不可用",lang)));
        tapPhysical(test.geo.map(Adv::source(modeBefore)));
        tapPhysical(test.geo.map(Adv::back));
        tapPhysical(test.geo.map(ObjectPage::entry));
        if(i==0){
            stress("objects");
            for(auto idx:{ty::buttonIndex,ty::plateIndex}){
                tapPhysical(test.geo.map(ObjectPage::tab(ty::Machinery)));
                Rect target{};
                for(int page=0;page<test.objects.pages();++page){
                    if(page)tapPhysical(test.geo.map(ObjectPage::next));
                    test.objects.each([&](size_t which,Rect r){if(idx==which)target=r;});
                    if(target.w)break;
                }
                assert(target.w>0);
                tapPhysical(test.geo.map(target));
                assert(test.objects.nested());
                stress(idx==ty::plateIndex?"plates":"buttons");
                tapPhysical(test.geo.map(ObjectPage::up));
                assert(!test.objects.nested());
            }
        }
        auto beforeBrowsing=l.collapsed;
        tapPhysical(test.geo.map(ObjectPage::tab(ty::Cargo)));
        assert(contains(tr::word("其他实体物品说明",lang)));
        for(int group=0;group<ty::Count;++group){
            tapPhysical(test.geo.map(ObjectPage::tab(group)));
            for(int page=0;page<test.objects.pages();++page){
                if(page)tapPhysical(test.geo.map(ObjectPage::next));
                test.objects.each([&](size_t,Rect b){
                    auto r=test.geo.map(b);
                    for(float f:{.06f,.32f,.69f,.89f}){
                        physical({r.x+f*r.w,r.y+.5f*r.h},false);
                        assert(!test.help.tip);
                    }
                });
            }
        }
        tapPhysical(test.geo.map(ObjectPage::tab(ty::Storage)));
        assert(contains(tr::word("箱子",lang)));
        test.objects.insert(tr::word("大箱子",lang),l);
        assert(test.objects.total>0 && std::find(test.objects.list.begin(),test.objects.list.begin()+test.objects.total,
                    ty::lookup("double_chest"))!=test.objects.list.begin()+test.objects.total);
        tapPhysical(test.geo.map(ObjectPage::clear));
        for(int g=0;g<ty::Count;++g)if(l.collapsed[g]!=beforeBrowsing[g])tapPhysical(test.geo.map(ObjectPage::fold(g)));
        tapPhysical(test.geo.map(ObjectPage::back));
        assert(l.collapsed==beforeBrowsing);
        assert(l.enabled==oldPreview && l.scale==priorScale);
    }
    std::cout<<"PASS: 5 languages x 57 tools + all page 8 controls, silent hover, native clicks, independent heart links, no object hints\n";
    tapPhysical(test.geo.map(langButton));keypress(40);keypress(13);renderPause();
    assert(l.language==Lang::English && !test.choosingLanguage);
    tapPhysical(test.geo.map(langButton));keypress(27);assert(!test.choosingLanguage && test.opened);
    tapPhysical(test.geo.map(langButton));tapPhysical(test.geo.map({12,37,80,17}));
    assert(!test.choosingLanguage && l.enabled==oldPreview);
    tapPhysical(test.geo.map(langButton));tapPhysical(test.geo.map(langRow(0)));
    assert(!test.unsaved());
    std::cout<<"PASS: real menu hover delay, leave, modal isolation, five language switches, search and keyboard\n";
    tapPhysical(test.geo.map(arrangeButton));
    assert(test.inEditor && editor.selected);
    {auto initial=editor.sample;keypress(34);assert(editor.sample!=initial);
     keypress(33);assert(editor.sample==initial);}
    auto oldPos=editor.panel(l);
    Pointer origin{oldPos.x+10,oldPos.y+10};
    Pointer finish{origin.x+42,origin.y+14};
    physical(origin,true);assert(editor.moving());
    ll::event::MouseInputEvent latePress{1,1,0,0};
    test.mouse(latePress);assert(latePress.stopped && editor.moving());
    physical(finish,true);assert(editor.moving());
    assert(nlohmann::json::parse(std::ifstream(path))==updated);
    physical(finish,false);assert(!editor.moving() && contains("已保存"));
    auto newPos=editor.panel(l);
    assert(std::abs(newPos.x-oldPos.x-42)<1.1f && std::abs(newPos.y-oldPos.y-14)<1.1f);
    auto dragged=nlohmann::json::parse(std::ifstream(path));
    assert(dragged["x"]!=updated["x"] && dragged["y"]!=updated["y"] && dragged["opaqueCustom"]==42);
    tapPhysical(editor.parts(l).done);assert(!test.inEditor && test.opened);
    test.keyboard(esc);renderPause();assert(!test.opened);
    simulatedCursor.reset();clickPause(box);clickPause(test.geo.map(arrangeButton));
    assert(test.inEditor && std::abs(editor.panel(l).x-newPos.x)<1.1f);
    auto handle2=editor.parts(l).handle;
    physical({handle2.x+3,handle2.y+3},false);physical({handle2.x+3,handle2.y+3},true);
    assert(editor.grab==HudLayout::Resize);
    physical({handle2.x+24,handle2.y+16},false);
    assert(nlohmann::json::parse(std::ifstream(path))["scale"]>dragged["scale"]);
    test.keyboard(esc);renderPause();test.keyboard(esc);renderPause();assert(!test.opened);
    simulatedCursor.reset();
    std::cout<<"PASS: OS-only drag, late event, release autosave, Done, reload and resize; unsaved shortcut not committed\n";
    clickPause(box);
    test.until=Clock::now()-std::chrono::seconds(1);
    renderPause();assert(test.opened && !ev.stopped && contains("调整布局"));
    Rect saveButton{};
    buttons([&](Button b){if(b.action==Save)saveButton=test.geo.map(b.box);});
    {
        for(bool closing : {false,true}){
            test.closeOnRelease=closing;
            ll::event::KeyInputEvent f11{false,0x7a},releaseF11{false,0x7a,false};
            test.keyboard(f11);test.keyboard(releaseF11);
            assert(test.opened && test.closeOnRelease==closing && !f11.stopped && !releaseF11.stopped);
        }
        test.closeOnRelease=false;
    }
    tapPhysical(saveButton);assert(!test.opened && !ev.stopped);
    simulatedCursor.reset();
    stayedPaused();
    clickPause(box);test.reader.file="nonexistent-folder/missing-config.json";
    control(Save);assert(test.opened && test.failed && !test.closeOnRelease);
    test.reader.file=path;control(Cancel);
    assert(!test.opened && !ev.stopped && ctx.text.size()==1);
    std::cout<<"PASS: Save and finish, wait for release, OS-only save, same pause menu for 12 frames, no stale dialog, failed write and return\n";
    clickPause(box);
    auto valueBox=[&](Action a) {return test.geo.map(numberBox(a));};
    auto typeNumber=[&](Action a,std::string s) {
        tapPhysical(valueBox(a));assert(test.number.field==a && !test.number.down);
        for(auto c:s) keypress(c=='-'?0xbd:c);
        renderPause();
        assert(!contains("|") && contains(s+(Draft::percentValue(a)?"%":"")));
        keypress(13);renderPause();assert(!test.number.active() && test.opened);
    };
    typeNumber(Size,"85");typeNumber(Opacity,"41");
    typeNumber(Horizontal,"0");typeNumber(Vertical,"100");typeNumber(OffsetX,"-237");
    typeNumber(OffsetY,"9999");
    assert(l.scale==.85f && l.opacity==.41f && l.x==0 && l.y==1 && l.dx==-237 && l.dy==4096);
    tapPhysical(valueBox(OffsetY));keypress(0x6d);keypress(0x67);keypress(13);
    assert(l.dy==-7);
    tapPhysical(valueBox(Vertical));keypress('3');keypress(27);renderPause();
    assert(l.y==1 && test.opened && !test.number.active());
    auto value=valueBox(Size);
    Pointer startDrag{value.x+20,value.y+8},midDrag{value.x+40,value.y+8};
    physical(startDrag,true);physical(midDrag,true);assert(test.number.dragging && l.scale==.95f);
    physical(midDrag,false);assert(!test.number.active());
    wheel.stopped=false;test.mouse(wheel);renderPause();assert(wheel.stopped && l.scale==.96f);
    mask=2;test.mouse(wheel);renderPause();assert(l.scale==1.06f);
    physical(startDrag,true);physical(midDrag,true);assert(l.scale==1.50f);
    keypress(27);physical(midDrag,false);mask=0;
    assert(!test.number.active() && test.opened && l.scale==1.06f);
    tapPhysical(valueBox(OffsetY));keypress('3');keypress('4');
    tapPhysical(saveButton);assert(!test.opened && !ev.stopped);
    auto edited=nlohmann::json::parse(std::ifstream(path));
    assert(edited["scale"]==1.06 && edited["offsetX"]==-237 && edited["offsetY"]==34 &&
        edited["opacity"]==.41 && edited["x"]==0 && edited["y"]==1);
    simulatedCursor.reset();stayedPaused();
    std::cout<<"PASS: six numeric fields, typed and keypad negatives, mouse drag, wheel, Shift, clamp, cancel, save while typing\n";
    clickPause(box);control(Bind);
    ctx.mClient.name="settings_screen";renderPause();
    assert(ctx.text.empty() && !test.opened && !test.listening && !test.inEditor);
    clickPause(box,false);
    ctx.mClient.name="pause_screen";renderPause();clickPause(box);control(Bind);
    {
        auto host=nlohmann::json::parse(std::ifstream(lam));
        host["bindings"]["freecamera"]=nlohmann::json::parse(R"([{"device":"mouse","code":5}])");
        std::ofstream(lam)<<host.dump();
    }
    test.selectHost(lam);renderPause();
    assert(ctx.text.empty() && !test.opened && !test.listening && test.conflicts.connected() && check('C').blocked);
    clickPause(box,false);
    Font font;Frame scene{&ctx,641,343,{1,1},false};
    auto renderLinked=[&]{
        ctx.text.clear();ctx.glyphs.clear();
        test.paint(ctx,*place(641,343,14,12,14),&font,std::nullopt,scene);
    };
    renderLinked();assert(ctx.text.size()==1 && ctx.text.front()=="容器预览" && ctx.glyphs.empty());
    {
        test.homePage=0;
        hit(test.geo.entry);renderLinked();assert(contains("预览内容") && !contains("紧凑面板"));
        objectClick(test.categoryTile(0));renderLinked();
        objectClick(test.placeBoth);renderLinked();
        assert(test.opened && test.inEditor && contains(".0 m") && contains("生物检测"));
        hit(test.editor.parts(l).done);renderLinked();assert(!test.inEditor && test.opened);
        click(Cancel);renderLinked();assert(!test.opened);
        test.homePage=-1;
    }
    f6.stopped=false;test.keyboard(f6);renderLinked();
    assert(!test.opened && !f6.stopped && !contains("F6"));
    hit(test.geo.entry);renderLinked();
    assert(test.opened && !contains("调整布局") && contains("开关键") && !contains("F6"));
    assert(test.watchesHostKeys() && ctx.queued.empty() && ctx.borrowed>0);
    {
        auto saved=l;
        Frame small{&ctx,1284,858,{1,1},false};
        auto placement=place(1284,858,328,245,14);assert(placement);
        for(int i=0;i<5;++i){
            l.language=Lang(i);l.appearance.scale=75;l.scale=.75f;
            test.still.invalidate();ctx.text.clear();
            test.paint(ctx,*placement,&font,std::nullopt,small);
            for(auto a:{Header,Bind}){
                auto name=tr::word(a==Header?"图标和名称":"开关键",l.language);
                auto line=std::find_if(test.still.lines.begin(),test.still.lines.end(),[&](auto& v){return v.value==name;});
                assert(line!=test.still.lines.end() && line->size>=.85f*test.geo.scale);
                Rect target{};
                buttons([&](Button b){if(b.action==a)target=test.geo.map(b.box);},l.language);
                assert(line->box.x+line->box.w<target.x && target.w>=60*test.geo.scale);
                assert(std::abs(target.x+target.w-test.geo.map({a==Header?197.f:167.f,0,0,0}).x)<.01f);
                std::cout<<"home "<<name<<" size="<<line->size/test.geo.scale<<"\n";
            }
        }
        l=saved;test.still.invalidate();renderLinked();
        std::cout<<"PASS: Lamium 1284x858 at 75%, header and toggle labels in five languages, aligned controls\n";
    }
    auto linkedText=ctx.text;
    for(int i=0;i<256;++i){
        ctx.borrowed=0;renderLinked();
        assert(ctx.text==linkedText && ctx.queued.empty() && size_t(ctx.borrowed)==ctx.text.size());
    }
    test.objects.active=true;assert(!test.watchesHostKeys());test.objects.active=false;
    test.choosingLanguage=true;assert(!test.watchesHostKeys());test.choosingLanguage=false;
    test.outOfFocus=true;assert(!test.watchesHostKeys());test.outOfFocus=false;
    test.advanced.active=true;
    for(int tab:{0,Adv::flightTab,Adv::effectsTab}){test.advanced.tab=tab;assert(test.watchesHostKeys());}
    for(int tab:{1,Adv::toolsTab,Adv::filesTab,Adv::barsTab,Adv::colorTab,Adv::hudTab}){
        test.advanced.tab=tab;assert(!test.watchesHostKeys());
    }
    test.advanced={};
    std::cout<<"PASS: native settings bypass, host key checks scoped to visible pages, cached font labels valid to flush\n";
    checkMouseCapture();
    test.keyboard(esc);renderLinked();
    assert(!test.opened);
    auto pick=[&](Action a) {
        Rect target{};
        buttons([&](Button b){if(b.action==a && b.step>0) target=test.geo.map(b.box);});
        assert(target.w>0);return peek::Pointer{target.x+target.w*.5f,target.y+target.h*.5f};
    };
    {
        auto before=nlohmann::json::parse(std::ifstream(path));
        auto cancel=pick(Cancel),saveAt=pick(Save);
        auto press=[&](bool down){
            ll::event::MouseInputEvent e{1,down?1:0,0,0};test.mouse(e);
            assert(e.stopped);
        };
        auto reopen=[&]{
            assert(!test.opened);
            simulatedCursor.reset();renderLinked();hit(test.geo.entry);
            simulatedCursor=WindowPointer{cancel,false};renderLinked();
            assert(test.opened && !test.unsaved() && !test.leftWasDown && test.cancelVisible());
        };
        reopen();
        // The first foreground key can be dispatched before the first
        // foreground paint. Only Escape may cancel an existing capture.
        {
            auto original=test.binding;
            test.draft.display.showHeader=!test.draft.display.showHeader;
            auto draft=test.values();
            for(int kind=0;kind<4;++kind){
                test.listening=kind==0;
                auto& page=test.advanced;
                page.active=kind!=0;
                page.tab=kind==2?Adv::flightTab:kind==3?Adv::effectsTab:0;
                page.listenPin=kind==1;page.listenFlight=kind==2;page.listenLink=kind==3;
                auto capturing=[&]{return test.listening || page.capturing();};
                renderLinked();
                if(!kind)assert(contains(tr::word("请按新键",l.language)));
                simulatedForeground=false;renderLinked();
                assert(test.outOfFocus && capturing());
                auto dispatch=[&](int key){
                    ll::event::KeyInputEvent e{false,key};test.keyboard(e);
                    assert(e.stopped && test.outOfFocus && test.pending.empty() && test.opened);
                };
                dispatch(27);assert(capturing());
                simulatedForeground=true;
                dispatch('P');assert(capturing());
                mask=2;dispatch(27);mask=0;assert(capturing());
                test.until=Clock::now()-std::chrono::seconds(1);
                dispatch(27);assert(capturing());
                test.until=Clock::now()+std::chrono::milliseconds(220);
                dispatch(27);assert(!capturing());
                dispatch(27);renderLinked();
                assert(!test.outOfFocus && test.opened && !test.confirmingExit && !capturing());
                assert(test.binding==original && test.values()==draft && test.unsaved());
                if(!kind)assert(!contains(tr::word("请按新键",l.language)));
                page={};test.still.invalidate();
            }
            test.draft.display.showHeader=!test.draft.display.showHeader;
            renderLinked();
            assert(test.cancelVisible() && !test.unsaved() && nlohmann::json::parse(std::ifstream(path))==before);
            std::cout<<"PASS: first foreground Escape before paint cancels only active key capture, preserving draft and bindings\n";
        }
        // The short grace period must not extend to combinations or
        // temporary prompts that have their own Escape handling.
        auto ignoreLateEscape=[&]{
            test.until=Clock::now()-std::chrono::milliseconds(240);
            ll::event::KeyInputEvent e{};
            test.keyboard(e);assert(!e.stopped && test.pending.empty() && test.opened);
        };
        mask=2;ignoreLateEscape();mask=0;
        test.listening=true;ignoreLateEscape();assert(test.listening);test.listening=false;
        test.choosingLanguage=true;ignoreLateEscape();assert(test.choosingLanguage);test.choosingLanguage=false;
        // Escape in a delayed frame must go through Cancel exactly once.
        test.draft.display.showHeader=!test.draft.display.showHeader;
        test.until=Clock::now()-std::chrono::milliseconds(240);
        for(int i=0;i<2;++i){
            ll::event::KeyInputEvent lateEscape{};
            test.keyboard(lateEscape);
            assert(lateEscape.stopped && test.pending.size()==1 && test.pending.front().action==Cancel);
        }
        renderLinked();assert(test.opened && test.confirmingExit && test.unsaved());
        test.exitChoice(1);renderLinked();
        assert(!test.opened && nlohmann::json::parse(std::ifstream(path))==before);
        reopen();
        test.until=Clock::now()-std::chrono::seconds(1);
        ll::event::KeyInputEvent expired{};
        test.keyboard(expired);assert(!expired.stopped && test.pending.empty());
        renderLinked();
        std::cout<<"PASS: delayed Lamium Escape, duplicate suppression, modal, capture, modifier, unsaved draft, timeout\n";
        // Hover and an unmatched release never constitute a click, even
        // during a 220–720 ms frame stall.
        for(int j=0;j<6;++j){
            test.until=Clock::now()-std::chrono::milliseconds(250);
            renderLinked();press(false);renderLinked();assert(test.opened);
        }
        test.cancelPress.record(saveAt);renderLinked();assert(test.opened);
        // Both edges fell between UI frames. The original click was on
        // Cancel, even when the current cursor has moved to Save.
        test.cancelPress.record(cancel);
        simulatedCursor=WindowPointer{saveAt,false};renderLinked();
        assert(!test.opened && test.pending.empty());
        reopen();
        test.until=Clock::now()-std::chrono::milliseconds(240);
        press(true);press(false);renderLinked();
        assert(!test.opened);
        reopen();
        // A genuine down can arrive through all three paths. Consume it
        // once. An unmatched release in the modal cannot trigger a choice.
        test.draft.display.showHeader=!test.draft.display.showHeader;
        test.cancelPress.record(cancel);simulatedCursor->left=true;
        renderLinked();assert(test.opened && test.confirmingExit && test.polledPress);
        press(true);renderLinked();assert(test.opened && test.confirmingExit && test.pending.empty());
        simulatedCursor->left=false;press(false);renderLinked();
        test.cancelPress.record(cancel);renderLinked();
        assert(test.opened && test.confirmingExit && test.unsaved());
        test.exitChoice(2);renderLinked();
        assert(test.opened && !test.confirmingExit && test.unsaved());
        test.cancelPress.record(cancel);simulatedForeground=false;
        renderLinked();assert(test.outOfFocus && test.opened && !test.confirmingExit);
        press(true);press(false);simulatedForeground=true;renderLinked();
        assert(test.opened && test.unsaved() && !test.confirmingExit);
        // Queued save cannot commit while focus is away or on return.
        simulatedCursor->pos=saveAt;press(true);assert(!test.pending.empty());
        simulatedForeground=false;renderLinked();simulatedForeground=true;renderLinked();
        assert(test.opened && test.unsaved() && test.pending.empty());
        for(auto flag:{&test.picker.active,&test.choosingLanguage,&test.objects.active,&test.advanced.active}){
            test.cancelPress.record(cancel);*flag=true;test.still.invalidate();renderLinked();
            *flag=false;test.still.invalidate();renderLinked();
            assert(test.opened && test.unsaved() && !test.confirmingExit);
        }
        // A down outside the button followed by mouse-up over it is inert.
        simulatedCursor=WindowPointer{{1,1},true};renderLinked();
        simulatedCursor=WindowPointer{cancel,false};renderLinked();
        assert(test.opened && test.unsaved() && !test.confirmingExit);
        test.cancelPress.record(cancel);press(true);press(false);renderLinked();
        assert(test.confirmingExit && test.opened && test.unsaved() && test.pending.empty());
        test.exitChoice(1);simulatedCursor.reset();renderLinked();
        assert(!test.opened && nlohmann::json::parse(std::ifstream(path))==before);
        auto entry=peek::Pointer{test.geo.entry.x+test.geo.entry.w*.5f,test.geo.entry.y+test.geo.entry.h*.5f};
        auto staleDown=[&](bool caught){
            // MouseDevice still reports the launch-button position from before
            // the dialog swallowed pointer motion. The game dispatches late.
            hit(test.geo.entry,caught);renderLinked();
            assert(!test.opened && test.pending.empty());
        };
        for(bool discard:{false,true}){
            reopen();
            if(discard){
                test.draft.display.showHeader=!test.draft.display.showHeader;
                test.still.invalidate();renderLinked();
                simulatedCursor->left=true;renderLinked();assert(test.confirmingExit);
                simulatedCursor->left=false;renderLinked();
                auto box=test.geo.map(exitRow(1));
                simulatedCursor->pos={box.x+box.w*.5f,box.y+box.h*.5f};
            }
            simulatedCursor->left=true;renderLinked();
            assert(!test.opened && test.closingPress);
            staleDown(true);
            simulatedCursor->pos=entry;staleDown(true); // drag back before up
            simulatedCursor->left=false;press(false);renderLinked();
            assert(!test.closingPress && !test.opened);
            simulatedCursor=WindowPointer{cancel,false};staleDown(false);
            // Genuine next click on the visible entry works immediately,
            // including the opposite coordinate mismatch (raw event at 0,0).
            simulatedCursor=WindowPointer{entry,true};press(true);renderLinked();
            assert(test.opened && !test.unsaved());
            simulatedCursor->left=false;press(false);renderLinked();
            simulatedCursor->pos=cancel;simulatedCursor->left=true;renderLinked();
            assert(!test.opened && test.closingPress);
            simulatedCursor->left=false;renderLinked();assert(!test.closingPress);
            simulatedCursor.reset();
        }
        assert(nlohmann::json::parse(std::ifstream(path))==before);
        std::cout<<"PASS: Lamium Cancel and discard reject late stale entry clicks until release and permit immediate reopen\n";
        std::cout<<"PASS: Lamium Cancel short tap, delayed press, duplicate press, overlays, focus, release-only, pending Save and unsaved confirmation\n";
    }
    for(float layoutScale:{.45f,.6f,.8f,1.f}) for(float inv:{.25f,.5f,1.f}) {
        ctx.mClient.mInvGuiScale=inv;
        Frame scaled{&ctx,641*layoutScale,343*layoutScale,{1,1},false};
        auto layout=*place(scaled.w,scaled.h,layoutScale*14,layoutScale*12,layoutScale*14);
        auto draw=[&]{
            ctx.text.clear();
            test.paint(ctx,layout,&font,std::nullopt,scaled);
        };
        auto physicalClick=[&](Action action,bool omitEvent){
            auto at=pick(action);
            simulatedCursor=WindowPointer{at,false};draw();
            simulatedCursor->left=true;
            ll::event::MouseInputEvent btn{1,1,0,0};
            if(omitEvent){
                draw();draw();
                if(test.opened) {test.mouse(btn);assert(btn.stopped);}
            } else {test.mouse(btn);assert(btn.stopped);draw();}
            draw();
            simulatedCursor->left=false;draw();
            simulatedCursor.reset();
        };
        draw();hit(test.geo.entry);draw();
        assert(test.opened);
        // Exercise the separate Lamium entry point with its borrowed title
        // font at all 12 viewport/GUI-scale combinations, then keep the native
        // path enabled throughout the actual interaction sequence.
        auto& view=ctx.mScreenContext;
        view.recording=true;view.reset();draw();
        auto expected=view.pixels;auto order=view.textBoundaries;auto visibleText=ctx.text;
        assert(!expected.empty() && !view.meshes);
        mce::MaterialPtr::present=true;
        for(int frame=0;frame<4;++frame){
            if(!frame)test.still.invalidate();
            view.reset();draw();
            assert(view.meshes==1 && expected==view.pixels && order==view.textBoundaries && visibleText==ctx.text);
        }
        if(inv==1.f && layoutScale==1.f)std::cout<<"MESH Lamium settings fills "<<expected.size()<<" -> 1 mesh, 12 scales checked\n";
        view.reset();view.recording=false;
        if(inv==.25f && layoutScale==1.f)soak("Lamium",draw);
        // Exercise the actual language picker and return path at every GUI scale.
        // Expected labels are independent of the translation lookup under test.
        constexpr const char* advancedTitles[]={"进阶设置","Advanced","詳細設定","고급 설정","Nâng cao"};
        constexpr const char* fixedLabels[]={"固定预览","Pin preview","表示を固定","미리보기 고정","Ghim xem trước"};
        for(int lang:{2,3,4,1,0}){
            objectClick(langButton);draw();assert(test.choosingLanguage);
            objectClick(langRow(lang));draw();
            assert(!test.choosingLanguage && contains(advancedTitles[lang]));
            objectClick(Adv::entry);draw();
            assert(test.advanced.active && contains(fixedLabels[lang]));
            objectClick(Adv::back);draw();
            assert(!test.advanced.active && contains(advancedTitles[lang]));
        }
        objectClick(langButton);draw();assert(test.choosingLanguage && contains("Tiếng Việt"));
        objectClick(langRow(1));draw();assert(contains("Advanced") && !test.choosingLanguage);
        auto rowBox=layout.map({207,37,83,17});
        simulatedCursor=WindowPointer{Pointer{rowBox.x+10*layoutScale,rowBox.y+8*layoutScale},false};draw();
        assert(test.help.tip==tipFor("水平位置"));
        test.help.since-=std::chrono::seconds(1);draw();assert(contains("Move the preview"));
        simulatedCursor.reset();objectClick(langButton);objectClick(langRow(0));draw();
        auto prev=test.draft.display.showHeader;
        auto prior=test.draft.display.filters.disabled;
        assert(contains("预览对象") && contains("进阶设置"));
        objectClick(Adv::entry);draw();assert(contains("固定预览") && !contains("开关键"));
        assert(!contains("镜头显示") && contains("灵魂出窍"));
        objectClick(Adv::section(Adv::flightTab));draw();assert(contains("镜头显示"));
        objectClick(Adv::cameraHUD);draw();assert(contains("描边颜色"));
        objectClick(Adv::back);draw();assert(test.advanced.tab==Adv::flightTab && test.advanced.active);
        objectClick(Adv::cameraHUD);typeRange(27);draw();assert(test.advanced.tab==Adv::flightTab && test.advanced.active);
        objectClick(Adv::section(Adv::flightTab));draw();assert(contains("内置速度") && contains("Lamium 开关键"));
        auto savedMode=test.draft.display.cameraMode;
        objectClick(Adv::source(0));draw();assert(contains("将使用 Lamium 的自由摄像机") && !test.usesFlight());
        int ownKey=test.draft.display.flightKey,oldSpeed=test.draft.display.flightSpeed;
        test.draft.display.flightKey=220;draw();
        assert(contains("Mouse 5") && contains(Shortcut(220,0).name()) && contains("内置开关键"));
        objectClick(Adv::lamiumKey);draw();
        assert(test.draft.display.flightKey==220 && !test.advanced.listenFlight &&
               !test.number.active() && test.draft.display.flightSpeed==oldSpeed);
        auto speedBox=Adv::number(FlightSpeed,true);
        assert(speedBox.y>=Adv::lamiumKey.y+Adv::lamiumKey.h);
        assert(Adv::numericAt({speedBox.x+1,speedBox.y+1},Adv::flightTab,true)==FlightSpeed);
        test.draft.display.flightKey=ownKey;
        objectClick(Adv::source(1));draw();assert(contains("将使用内置摄像机") && test.usesFlight());
        objectClick(Adv::source(savedMode));draw();
        objectClick(Adv::back);draw();assert(!test.advanced.active && contains("开关键"));
        objectClick(ObjectPage::entry);objectClick(ObjectPage::tab(ty::Friendly));draw();
        assert(test.objects.active && contains("返回设置") && contains("鸡") && !contains("开关键"));
        objectItem("chicken");
        assert(test.draft.display.filters.disabled==(prior ^ std::bitset<ty::count>().set(ty::lookup("chicken"))));
        objectItem("chicken");objectClick(ObjectPage::back);draw();
        assert(!test.objects.active && test.opened && contains("开关键") && test.draft.display.filters.disabled==prior);
        physicalClick(Progress,true);physicalClick(Colors,false);
        auto progress=test.draft.display.showProgress,adaptive=test.draft.display.adaptiveColors;
        physicalClick(Progress,false);physicalClick(Colors,true);
        assert(test.draft.display.showProgress!=progress && test.draft.display.adaptiveColors!=adaptive);
        physicalClick(Header,true);assert(test.draft.display.showHeader!=prev);
        physicalClick(Header,false);assert(test.draft.display.showHeader==prev);
        auto opacity=test.draft.display.opacity;
        physicalClick(Opacity,true);
        assert(std::abs(test.draft.display.opacity-std::min(1.f,opacity+.05f))<.001f);
        physicalClick(Header,true);
        physicalClick(Save,true);
        assert(!test.opened && !test.failed);
        auto file=nlohmann::json::parse(std::ifstream(path));
        assert(file["showHeader"]!=prev && file["opaqueCustom"]==42);
        hit(test.geo.entry);draw();
        assert(test.opened && test.draft.display.showHeader!=prev);
        physicalClick(Header,false);physicalClick(Cancel,false);assert(test.opened && test.confirmingExit);
        objectClick(exitRow(1));draw();assert(!test.opened);
        assert(nlohmann::json::parse(std::ifstream(path))==file);
        mce::MaterialPtr::present=false;
    }
    ctx.mClient.mInvGuiScale=.25f;
    std::cout<<"PASS: Lamium missed press, delayed press, stale coordinates, save, reload and cancel at 12 scale combinations\n";
    ctx.text.clear();test.paint(ctx,{},&font,idle,scene);
    assert(test.inEditor && !test.editor.selected && contains("容器预览") && !contains("F6"));
    test.editor.selected=true;
    ctx.text.clear();test.paint(ctx,{},&font,idle,scene);
    assert(contains("生物检测") && contains(".0 m") && contains("容器预览"));
    test.editor.selected=false;
    test.keyboard(f6);assert(!f6.stopped && !test.editor.selected);
    test.selectHost({});renderLinked();assert(!test.opened && ctx.text.empty());
    HostTest host{test};auto& registry=Registry::getInstance();
    auto* modMenu=registry.getMod("ModMenuBE");
    std::filesystem::create_directories(modMenu->getConfigDir());
    std::ofstream(modMenu->getConfigDir()/"config.json")<<R"({"hotkey":119})";
    {
        peek::Settings settings;
        settings.apply(nlohmann::json::object());assert(settings.layout.pinKey=='Y');
        settings.apply({{"villageKey",89}});assert(settings.layout.pinKey==0 && settings.layout.villageKey=='Y');
        settings.apply({{"pinKey",119}});assert(settings.layout.pinKey==119);
        settings.apply({{"pinKey",0}});assert(settings.layout.pinKey==0);
    }
    auto verifyHost=[&](bool standalone,bool connected) {
        host.syncHost();renderPause();
        assert(test.standalone==standalone && bool(active.load())!=standalone);
        assert(host.lamiumKeys.connected()==connected && host.lastInspect==-1 && !host.activeInspect);
        assert(contains("容器预览")==standalone);
        assert(host.lamiumKeys.check({'C',0},164).blocked==connected);
        assert(host.lamiumKeys.check({119},164).blocked==modMenu->enabled);
        assert(test.conflicts.check({119},164).blocked==modMenu->enabled);
        renderLinked();assert(contains("容器预览")!=standalone && !contains("F6"));
    };
    verifyHost(true,false);
    modMenu->enabled=true;verifyHost(true,false);
    registry.present=true;
    verifyHost(true,false);assert(MenuText::attempts==0);
    registry.enabled=true;MenuText::result=1;
    verifyHost(true,true);
    MenuText::result=0;verifyHost(false,true);
    modMenu->enabled=false;verifyHost(false,true);
    registry.enabled=false;verifyHost(true,false);
    registry.enabled=true;verifyHost(false,true);
    assert(MenuText::attempts==2);
    std::cout<<"PASS: absent, disabled, unavailable integration, enabled, disabled again, re-enabled\n";
    std::cout<<"PASS: modal render, toggle assets, absolute and relative cursor, buttons, wheel, trailing release, restored input\n";
    std::cout<<"PASS: 48 pause sizes, visual mode, top view, 4x clicks, drag, cancel/save, switching hosts\n";
    std::cout<<"PASS: layout entry with missing mouse event and stale event coordinates at all 48 sizes\n";
    if(argc>1) {
        test.conflicts.connect(argv[1]);
        std::cout<<"Detected camera key "<<test.conflicts.cameraName()<<"\n";
        for(int vk:{'K','L','C','H','N','P','U','G','V','F','M'}) {
            auto status=check(vk);std::cout<<char(vk)<<" "<<(status.blocked?"blocked ":"ok ")<<status.message<<"\n";
        }
    }
    std::cout<<"PASS: shortcut capture, conflicts, overrides, layers, recheck, activation and persistence\n";
    std::cout<<"PASS: HUD editor recognition, scaled drag/release, automatic save and reload, wheel, resize, nudge, sample, Esc and pass-through\n";
    std::cout<<"PASS: no F6 label or automatic action, scaled clicks, cancel, wheel, save, reload, unknown key preservation, Escape, timeout\n";
}
"""
page=page.replace('FACTORY_CONFIG_JSON',Path('client/config/config.json').read_text(encoding="utf8"))
(b/"menu-fixture.cpp").write_text(page,encoding="utf8")
build.toolchain()
subprocess.run(["clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8",f"/I{headers.resolve()}", "/I"+str(Path('src').resolve()),"/I"+str(Path('tests').resolve()),"menu-fixture.cpp","/Fe:menu-fixture.exe"],cwd=b,check=True)
live=os.environ.get("PEEK_CHECK_LAMIUM")
subprocess.run([str((b/"menu-fixture.exe").resolve())]+([live] if live else []),cwd=b,check=True)

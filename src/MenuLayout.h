#pragma once
#include "Panel.h"
#include "ResidentKey.h"
#include "Localize.h"
#include "OptionGlyph.h"
#include "HomeGlyph.h"
#include <vector>

namespace peek::menu {
struct Rect {
    float x,y,w,h;
    bool hit(Pointer p) const {return p.x>=x && p.y>=y && p.x<x+w && p.y<y+h;}
};
template<class Fill>
inline void optionGlyph(glyph::Icon symbol,Rect area,unsigned ink,Fill&& fill){
    float unit=std::min(area.w,area.h)/7;
    glyph::paint(symbol,area.x,area.y+(area.h-unit*7)*.5f,unit,ink,
        [&](float x,float y,float w,float h,unsigned c){fill(Rect{x,y,w,h},c);});
}
struct Geometry {
    float scale{},left{},top{};
    Rect entry{};
    Rect map(Rect r) const {return {left+r.x*scale,top+r.y*scale,r.w*scale,r.h*scale};}
    Pointer local(Pointer p) const {return {(p.x-left)/scale,(p.y-top)/scale};}
};
inline void fitDialog(Geometry& g,float w,float h,int percent,float height=247.f){
    if((percent==100 && height==247.f) || g.scale<=0 || w<4 || h<4)return;
    auto k=std::min({g.scale*std::clamp(percent,75,150)/100.f,(w-2)/404.f,(h-2)/height});
    g.scale=k;g.left=std::round((w-404*k)*.5f);g.top=std::round((h-height*k)*.5f);
}
inline bool pauseScreen(std::string_view name) {
    return name=="pause_screen" || name=="pause.pause_screen" || name=="pause";
}
// Native settings and closing views cannot host our Lamium entry. Keep
// unknown/custom screen names eligible, including Lamium's HUD editor.
inline bool scanLamiumTitle(std::string_view name) {
    auto base=name.substr(0,name.find(" - "));
    if(auto dot=base.rfind('.');dot!=std::string_view::npos)base.remove_prefix(dot+1);
    return base!="settings_screen" && base!="options_screen" &&
           !base.ends_with("_settings_screen") && !base.ends_with("_options_screen");
}
// Cheap bounds shared by the title and HUD-editor matchers. Only inspect a
// text variant if one of these labels could actually be drawn there.
inline bool lamiumLabelArea(Rect r,float w,float h) {
    if(r.w<15 || r.x>w*.5f || r.y>h*.5f || r.h<2 || r.h>17)return false;
    if(r.h<=15 && r.x<=w*.5f-180.f*(r.h/14.f))return true;
    return r.w>=65 && r.h>=10 && std::abs(r.x+r.w*.5f-w*.5f)<=3;
}
// The view can stay in the render stack under a child menu. Only its
// foreground instance may take mouse input.
inline bool showPauseEntry(bool linked,std::string_view view,std::string_view top,bool closing) {
    return !linked && !closing && pauseScreen(view) &&
           (top.empty() || pauseScreen(top) || top.starts_with("pause_screen - "));
}
inline std::optional<Geometry> placePause(float w,float h) {
    if (!(w>=160 && h>=96 && std::isfinite(w) && std::isfinite(h))) return {};
    // With a 1x Minecraft GUI, a 404px dialog loses CJK strokes. Enlarge
    // only the panel, using whole steps when the logical viewport has room.
    float available=std::min((w-12)/404.f,(h-12)/247.f);
    float k=std::min(available,(w>=960 && h>=568)?2.f:1.f);
    float b=std::min({1.f,w/330.f,h/178.f});
    float width=std::round(82*b),height=std::round(23*b);
    return Geometry{k,std::round((w-404*k)*.5f),std::round((h-247*k)*.5f),
                    {std::floor(w-width-9*b),std::floor(h-height-7*b),width,height}};
}
// Lamium 0.11 draws its title at the table's top-left and leaves room
// between the version and its search box. Match the title and its position.
inline std::optional<Geometry> place(float w,float h,float titleX,float titleY,float lineHeight) {
    float k=lineHeight/14.f;
    if (!(k>=.15f && k<=1.01f && w>=450*k && h>=235*k)) return {};
    float width=std::min(640.f,w/k-16),height=std::min(380.f,h/k-12);
    float x=std::round((w/k-width)*.5f),y=std::round((h/k-height)*.5f);
    if (std::abs(titleX/k-x-6)>3 || std::abs(titleY/k-y-6)>4) return {};
    float search=x+width-70-std::min(170.f,width*.4f);
    // Move about 4.5 CJK characters away from Lamium's graphics controls.
    // Keep the host's title clear on narrow windows. Hit testing uses this same rect.
    float buttonX=std::max(x+115.f,search-69.f-45.f);
    float panel=std::min(k,(h-6*k)/247.f);
    return Geometry{panel,std::round((w-404*panel)*.5f),std::round((h-247*panel)*.5f),
                    {buttonX*k,(y+2)*k,64*k,16*k}};
}
enum Action { Open,Enabled,Header,Key,Size,Opacity,Horizontal,Vertical,OffsetX,OffsetY,PivotX,PivotY,
              Reset,Cancel,Save,Bind,Unbind,Progress,Colors,Distance,CamX,CamY,CamSize,LineWidth,LineAlpha,FlightSpeed,CensusX,CensusY,HintX,HintY,SurveyX,SurveyY,LockX,LockY,Nothing };
inline constexpr Rect arrangeButton={99,217,87,19};
struct ObjectPage {
    // Resolve object-specific silhouettes once, including the searchable
    // aliases that live outside their original browsing category.
    static constexpr auto icons=[]{
        std::array<glyph::Icon,types::count> result{};
        for(size_t i=0;i<types::count;++i)result[i]=glyph::category[types::all[i].group];
        auto set=[&](glyph::Icon icon,std::initializer_list<std::string_view> ids){
            for(auto id:ids)result[types::lookup(id)]=icon;
        };
        set(glyph::Boxes,{"double_chest","double_trapped_chest","double_copper_chest"});
        set(glyph::Lock,{"trapped_chest"});
        set(glyph::PlantPot,{"decorated_pot","flower_pot"});
        set(glyph::List,{"chiseled_bookshelf","shelf","lectern"});
        set(glyph::Brewing,{"brewing_stand","chemistry_table"});
        set(glyph::Funnel,{"hopper","hopper_minecart"});
        set(glyph::Arrow,{"dispenser","dropper"});
        set(glyph::Grid,{"crafter","crafting_table"});
        set(glyph::Frame,{"frame","glow_frame"});
        set(glyph::Notes,{"jukebox","noteblock"});
        set(glyph::Lamp,{"beacon","redstone_lamp"});
        set(glyph::Drop,{"cauldron","farmland"});
        set(glyph::Leaf,{"composter"});
        set(glyph::Clock,{"last_seen"});
        set(glyph::Bed,{"bed"});
        set(glyph::Wrench,{"job_site"});
        set(glyph::Rail,{"activator_rail","golden_rail","detector_rail"});
        set(glyph::Clock,{"unpowered_repeater"});
        set(glyph::Comparator,{"unpowered_comparator"});
        set(glyph::Bee,{"bee_nest","beehive","bee"});
        set(glyph::Push,{"piston","sticky_piston"});
        set(glyph::Sight,{"observer"});
        set(glyph::ChestBoat,{"chest_boat","chest_raft"});
        set(glyph::Armor,{"armor_stand"});
        set(glyph::Loot,{"other_actor"});
        set(glyph::People,{"villager_v2"});
        set(glyph::Trade,{"wandering_trader"});
        set(glyph::Link,{"creaking_heart"});
        set(glyph::Gone,{"mob_retention"});
        set(glyph::Heart,{"mob_health"});
        set(glyph::Sprout,{"mob_spawn","mob_spawner","sapling","mangrove_propagule"});
        set(glyph::Lever,{"lever"});
        set(glyph::Sun,{"daylight_detector"});
        set(glyph::Torch,{"redstone_torch"});
        set(glyph::Button,{"button"});
        set(glyph::Plate,{"pressure_plate"});
        return result;
    }();
    static constexpr auto materialInks=[]{
        // Keep a shared palette for buttons and plates made of the same wood.
        constexpr unsigned palette[]={0xb5b5b5,0x9e8eae,0xe0b572,0xb68857,0xf8e3a6,0xca916e,0xf0834c,
            0xb58a63,0xca7060,0xffb5c5,0xf6ecda,0xf0d98e,0xdddd68,0xc56189,0x42c5b7,0xffdc53,0xe5ecf1};
        static_assert(std::size(palette)==controls::count-controls::plates);
        std::array<unsigned,controls::count> result{};
        for(size_t i=0;i<controls::count;++i)result[i]=palette[i<controls::plates?i:i-controls::plates];
        return result;
    }();
    bool active=false,searching=false,stars=false;
    int group=0,page=0,total=0;
    size_t familyIndex=types::count;
    bool nested() const{return types::family(familyIndex);}
    static constexpr Rect up{104,30,86,19};
    template<class Fn> void eachMaterial(Fn fn)const{
        if(!nested())return;
        size_t first=familyIndex==types::buttonIndex?0:controls::plates;
        size_t end=first?controls::count:controls::plates;
        for(size_t i=first;i<end;++i){
            int n=int(i-first);
            fn(i,Rect{104.f+146*(n%2),53.f+18*(n/2),142,16});
        }
    }
    std::string query;
    std::array<size_t,types::count> list{};
    static constexpr int perPage=12;
    static constexpr Rect minus{249,5,17,17},range{266,5,58,17},plus{324,5,17,17};
    static constexpr Rect entry{312,5,80,18},back{306,217,86,20},on{104,217,68,20},off{178,217,68,20};
    static constexpr Rect search{104,31,127,18},clear{232,31,16,18},starred{252,30,66,20},
                          previous{322,31,16,18},next{376,31,16,18};
    static Rect tab(int i){return {9,31.f+19*i,84,17};}
    static Rect fold(int i){auto t=tab(i);return {t.x+t.w-17,t.y,17,t.h};}
    static Rect star(Rect r){return {r.x,r.y,25,r.h};}
    static Rect objectName(Rect r){return {r.x+27,r.y,61,r.h};}
    static Rect paintBox(Rect r){return {r.x+90,r.y+3,16,17};}
    static Rect swatch(Rect r){auto box=paintBox(r);return {box.x+2.5f,box.y+3,11,11};}
    // Fixed pixel silhouette, independent of how the active font draws U+2605.
    template<class Paint> static void drawStar(Rect hit,bool selected,Paint paint){
        static constexpr std::string_view shape[]={
            ".....#.....",
            "....###....",
            "....#+#....",
            "####+++####",
            ".#+++++++#.",
            "..#+++++#..",
            "...#+++#...",
            "..#+++++#..",
            "..#++#++#..",
            ".#+##.##+#.",
            ".##.....##."
        };
        float unit=std::min(hit.w/25.f,hit.h/23.f);
        float x=hit.x+(hit.w-11*unit)*.5f,y=hit.y+(hit.h-11*unit)*.5f;
        for(int row=0;row<11;++row){
            auto pixel=[&](int i){char c=shape[row][i];return c=='#' || (selected && c=='+');};
            for(int i=0;i<11;){
                if(!pixel(i)){++i;continue;}
                int start=i++;
                while(i<11 && pixel(i))++i;
                paint(Rect{x+start*unit,y+row*unit,(i-start)*unit,unit});
            }
        }
    }
    bool filtered()const{return stars || !query.empty();}
    int pages()const{return std::max(1,(total+perPage-1)/perPage);}
    void collect(Layout const& l){
        total=0;
        auto match=types::base(query);
        auto blockKey=types::key(match);
        auto entityKey=types::key(match,true);
        for(size_t i=0;i<types::count;++i) {
            auto const& e=types::all[i];
            if(!filtered() && (e.group!=group || l.collapsed[group]))continue;
            if(stars && !l.favorites[i])continue;
            if(e.id!=blockKey && e.id!=entityKey && e.id.find(match)==std::string_view::npos &&
               e.label.find(match)==std::string_view::npos &&
               !loc::contains(loc::word(e.label,l.language),match) &&
               !loc::contains(loc::word(e.label,loc::Lang::English),match)){
                if(!types::family(i))continue;
                bool found=false;
                for(auto const& part:controls::variants)if(part.plate()==(i==types::plateIndex) &&
                   (part.id.find(match)!=std::string_view::npos || loc::contains(part.name.get(l.language),match) ||
                    loc::contains(part.name.en,match) || part.name.zh.find(match)!=std::string_view::npos)){
                    found=true;break;
                }
                if(!found)continue;
            }
            list[total++]=i;
        }
        // Preserve the first page and the stable config indices. Keep new entries together.
        if(!filtered() && group==types::Displays && total>0){
            std::stable_partition(list.begin(),list.begin()+total,[](size_t i){
                auto id=types::all[i].id;
                return id!="bee_nest" && id!="beehive" && id!="farmland" && id!="mob_spawner";
            });
        }
        page=std::clamp(page,0,pages()-1);
    }
    void open(Layout const& l){active=true;searching=false;familyIndex=types::count;collect(l);}
    template<class Fn> void each(Fn fn)const{
        if(nested())return;
        int first=page*perPage;
        for(int n=0;n<perPage && first+n<total;++n)
            fn(list[first+n],Rect{104.f+146*(n%2),54.f+26*(n/2),142,23});
    }
    void scroll(int direction,Layout const& l){
        if(nested())return;
        if(filtered())page=std::clamp(page+direction,0,pages()-1);
        else if(direction){
            // Folded groups remain accessible by click but can be skipped
            // when navigating a long list with the mouse wheel.
            for(int i=group+direction;i>=0 && i<int(types::Count);i+=direction)
                if(!l.collapsed[i]){group=i;break;}
        }
        collect(l);
    }
    void insert(std::string_view s,Layout const& l){
        // Count byte widths, but never split a UTF-8 code point on paste or backspace.
        for(size_t i=0;i<s.size();){
            auto c=uint8_t(s[i]);
            size_t bytes=c<128?1:c>=240?4:c>=224?3:2;
            if(i+bytes>s.size() || query.size()+bytes>48)break;
            if(c>=128)query.append(s.substr(i,bytes));
            else if(c>='A' && c<='Z')query+=char(c-'A'+'a');
            else if((c>='a' && c<='z') || (c>='0' && c<='9') || c=='_' || c==':')query+=char(c);
            else if((c==' ' || c=='-') && !query.empty())query+='_';
            i+=bytes;
        }
        page=0;collect(l);
    }
    void key(int vk,Layout const& l){
        if(nested()){
            if(vk==27 || vk==8 || vk==37)familyIndex=types::count;
            return;
        }
        if(vk==27 || vk==13) {
            if(searching)searching=false;
            else if(vk==27 && filtered()){query.clear();stars=false;page=0;collect(l);}
            else active=false;
        } else if(vk==38 || vk==40 || vk==33 || vk==34)scroll(vk==38||vk==33?-1:1,l);
        else if(searching){
            if(vk==8 && !query.empty()){
                size_t n=query.size()-1;
                while(n && (uint8_t(query[n])&0xc0)==0x80)--n;
                query.resize(n);
            } else if(vk==46)query.clear();
            else if((vk>='A' && vk<='Z') || (vk>='0' && vk<='9')){char c=char(vk);insert({&c,1},l);return;}
            else if(vk==189 || vk==32 || vk==109){insert("_",l);return;}
            page=0;collect(l);
        }
    }
    bool click(Pointer p,Layout& l){
        if(nested()){
            if(back.hit(p) || up.hit(p)){familyIndex=types::count;return true;}
            if(on.hit(p) || off.hit(p)){l.filters.setGroup(familyIndex,off.hit(p));return true;}
            bool hit=false;
            eachMaterial([&](size_t v,Rect r){
                if(!r.hit(p))return;
                hit=true;l.filters.setMaterial(v,l.filters.materialEnabled(v));
            });
            if(hit)return true;
            bool hitTab=false;
            for(int i=0;i<types::Count;++i)if(tab(i).hit(p))hitTab=true;
            if(!hitTab)return false;
            familyIndex=types::count;
        }
        searching=search.hit(p);
        if(searching)return true;
        if(back.hit(p)){active=false;return true;}
        if(clear.hit(p)){query.clear();page=0;collect(l);return true;}
        if(starred.hit(p)){stars=!stars;page=0;collect(l);return true;}
        if(previous.hit(p) || next.hit(p)){page=std::clamp(page+(previous.hit(p)?-1:1),0,pages()-1);return true;}
        for(int i=0;i<types::Count;++i)if(tab(i).hit(p)){
            group=i;query.clear();stars=false;page=0;
            if(fold(i).hit(p))l.collapsed.flip(i);
            else l.collapsed.reset(i);
            collect(l);return true;
        }
        if(on.hit(p) || off.hit(p)){
            for(int i=0;i<total;++i)l.filters.setGroup(list[i],off.hit(p));
            return true;
        }
        bool matched=false;
        each([&](size_t i,Rect r){
            if(!r.hit(p))return;
            matched=true;
            if(star(r).hit(p))l.favorites.flip(i);
            else if(types::family(i))familyIndex=i;
            else l.filters.disabled.flip(i);
        });
        if(stars)collect(l);
        return matched;
    }
};
struct Draft {
    bool operator==(Draft const&)const=default;
    Layout display{};
    int key=164;
    static bool numeric(Action a) { return (a>=Size && a<=OffsetY) || (a>=Distance && a<=LockY); }
    static bool percentValue(Action a) {return (a>=Size && a<=Vertical) || (a>=CamX && a<=CamSize) || a==LineAlpha || (a>=CensusX && a<=LockY);}
    static int lower(Action a) {return a==Distance || a==LineWidth || a==FlightSpeed?1:a==LineAlpha?10:a==Size || a==CamSize?35:a==Opacity?20:percentValue(a)?0:-4096;}
    static int upper(Action a) {return a==FlightSpeed?40:a==Distance?maxViewDistance:a==LineWidth?4:a==Size || a==CamSize?150:percentValue(a)?100:4096;}
    float& field(Action a) {
        switch(a) {
        case Distance:return display.freeCameraDistance;
        case CamX:return display.cameraX;
        case CamY:return display.cameraY;
        case CamSize:return display.cameraScale;
        case LineWidth:return display.outlineWidth;
        case LineAlpha:return display.outlineAlpha;
        case Size:return display.scale;
        case Opacity:return display.opacity;
        case Horizontal:return display.x;
        case Vertical:return display.y;
        case OffsetX:return display.dx;
        default:return display.dy;
        }
    }
    float raw(Action a){
        if(a==SurveyX || a==SurveyY)return (a==SurveyX?display.surveyPanel.x:display.surveyPanel.y)/100.f;
        if(a==LockX || a==LockY)return (a==LockX?display.lockBar.x:display.lockBar.y)/100.f;
        if(a==HintX || a==HintY)return (a==HintX?display.cameraHintX:display.cameraHintY)/100.f;
        if(a==CensusX || a==CensusY)return (a==CensusX?display.census.x:display.census.y)/100.f;
        return a==FlightSpeed?float(display.flightSpeed):field(a);
    }
    void restore(Action a,float v){
        if(a==HintX || a==HintY){
            (a==HintX?display.cameraHintX:display.cameraHintY)=int(std::round(v*100.f));
        }else if(a==SurveyX || a==SurveyY){
            (a==SurveyX?display.surveyPanel.x:display.surveyPanel.y)=int(std::round(v*100.f));
        }else if(a==LockX || a==LockY){
            (a==LockX?display.lockBar.x:display.lockBar.y)=int(std::round(v*100.f));
        }else if(a==CensusX || a==CensusY){
            (a==CensusX?display.census.x:display.census.y)=int(std::round(v*100.f));
        }else if(a==FlightSpeed)display.flightSpeed=int(v);else field(a)=v;
    }
    int value(Action a) {
        return int(std::round(raw(a)*(percentValue(a)?100.f:1.f)));
    }
    void setValue(Action a,int v) {
        if(numeric(a)) restore(a,float(std::clamp(v,lower(a),upper(a)))/(percentValue(a)?100.f:1.f));
    }
    void change(Action a,int direction) {
        if(numeric(a)) {setValue(a,value(a)+direction*(a==Opacity?5:1));return;}
        auto cycle=[&](float& v){v=((int(std::round(v*2))+3+direction)%3)*.5f;};
        switch(a) {
        case Enabled: display.enabled=!display.enabled; break;
        case Progress: display.showProgress=!display.showProgress; break;
        case Colors: display.adaptiveColors=!display.adaptiveColors; break;
        case Header: display.showHeader=!display.showHeader; break;
        case Key: {
            constexpr int choices[]={164,162,86,0};
            int i=0;
            while(i<4 && choices[i]!=key) ++i;
            key=choices[i==4?0:(i+direction+4)%4]; break;
        }
        case PivotX: cycle(display.pivotX); break;
        case PivotY: cycle(display.pivotY); break;
        case Reset: {auto lang=display.language;*this=Draft{};display.language=lang;break;}
        default: break;
        }
    }
    std::string label(Action a) const {
        auto percent=[](float v){return std::to_string(int(std::round(v*100)))+"%";};
        auto const& l=display;
        switch(a) {
        case Enabled: return l.enabled?"开启":"关闭";
        case Progress: return l.showProgress?"开启":"关闭";
        case Colors: return l.adaptiveColors?"开启":"关闭";
        case Header: return l.showHeader?"显示":"隐藏";
        case Key: return key==164?"左 Alt":key==162?"左 Ctrl":key==86?"V":!key?"关闭":"VK "+std::to_string(key);
        case Distance:return std::to_string(int(l.freeCameraDistance));
        case FlightSpeed:return std::to_string(l.flightSpeed);
        case CensusX:return std::to_string(l.census.x)+"%";
        case CensusY:return std::to_string(l.census.y)+"%";
        case SurveyX:return std::to_string(l.surveyPanel.x)+"%";
        case SurveyY:return l.surveyPanel.y<0?"自动":std::to_string(l.surveyPanel.y)+"%";
        case LockX:return std::to_string(l.lockBar.x)+"%";
        case LockY:return l.lockBar.y<0?"自动":std::to_string(l.lockBar.y)+"%";
        case HintX:return std::to_string(l.cameraHintX)+"%";
        case HintY:return l.cameraHintY<0?"自动":std::to_string(l.cameraHintY)+"%";
        case CamX:return percent(l.cameraX);
        case CamY:return percent(l.cameraY);
        case CamSize:return percent(l.cameraScale);
        case LineWidth:return std::to_string(int(l.outlineWidth));
        case LineAlpha:return percent(l.outlineAlpha);
        case Size: return percent(l.scale);
        case Opacity: return percent(l.opacity);
        case Horizontal: return percent(l.x);
        case Vertical: return percent(l.y);
        case OffsetX: return std::to_string(int(l.dx));
        case OffsetY: return std::to_string(int(l.dy));
        case PivotX: return l.pivotX==0?"靠左":l.pivotX==1?"靠右":l.pivotX==.5f?"居中":percent(l.pivotX);
        case PivotY: return l.pivotY==0?"顶部":l.pivotY==1?"底部":l.pivotY==.5f?"居中":percent(l.pivotY);
        default: return {};
        }
    }
};
struct AdvancedPage {
    bool categorized=false;
    int groupCount()const{return categorized?8:int(std::size(groups));}
    bool active=false,listenPin=false,listenFlight=false,listenLink=false;
    int recording=-1,keyParent=0;
    bool capturing()const{return recording>=0 || listenPin || listenFlight || listenLink;}
    int tab=0;
    std::string message;
    static constexpr Rect entry{218,5,86,18},back{306,217,86,20};
    static constexpr int toolsTab=5,keyTab=22,focusTab=24,areaTab=25,hsaTab=26,rulesTab=27,sightTab=28,playbackTab=29,tuneTab=30;
    static constexpr int navigatorTab=31,censusTab=32,speciesTab=33,dropTab=34;
    static constexpr Rect dropEntry{205,30,187,21},hsaBinding{205,30,187,21};
    int speciesPage=0,speciesGroup=0;
    static constexpr Rect followKeys{12,217,140,20};
    static constexpr char const* ruleNames[]={
        "容器与方块框","一般生物框","头顶血条与名称","嘎枝描边","树心描边","树心连接线","统计范围框",
        "村民位置描边","床位与村长标记","工作站描边","床位连接线","工作站连接线","村庄中心标记","村庄范围框",
        "刷铁机范围框","漏斗节点框","漏斗流向箭头","红石路线引导","成熟作物与农田框","HSA 生成点与角标","HSA 结构边界"
    };
    int sightParent=villageTab,playbackParent=flightTab,tuneParent=effectsTab,areaParent=0,hsaParent=0,flightParent=-1;
    static constexpr Rect sightEntry{210,61,182,20},playbackEntry{110,217,91,20},tuneEntry{205,184,187,21};
    // The category tile opens this editor directly. All geometry is also used for hit-testing.
    static constexpr Rect fxRules{205,31,187,22},fxColors{12,31,187,22};
    static constexpr Rect fxHeart{12,86,187,20},fxSample{205,86,187,20};
    static constexpr Rect fxAnimation{12,136,187,20},fxCustom{12,161,187,20},fxLayout{205,161,187,20};
    static constexpr Rect fxReset{12,243,94,19},fxUndo{110,243,44,19};
    static constexpr Rect fxStyle(int i){return {12.f+63*i,111,61,20};}
    static constexpr Rect fxStroke(int i){return {257.f+34*i,111,33,20};}
    static constexpr Rect fxMotion(int i){return {205.f+95*i,136,92,20};}
    static constexpr Rect fxTime(int i){return {12.f+128*i,186,124,22};}
    static constexpr Rect conflictEntry{12,217,140,20},priorityEntry{205,164,187,21};
    static constexpr Rect homeCensus{206,174,80,20},homeRules{290,174,102,20};
    int colorParent=effectsTab,colorGroup=0;
    static constexpr Rect shortcut(int i){return {12.f+193*(i%2),87.f+29*(i/2),187,23};}
    static constexpr Rect helpAction{135,217,166,20};
    struct RuleUndo {OverlayRules rules;bool aim,locked;};
    std::optional<RuleUndo> ruleUndo;
    // Keep the serialized bit order. Only the group boundaries change.
    static constexpr int ruleStart(int page){return page==0?0:page==1?int(OverlayKind::Villager):int(OverlayKind::Hopper);}
    static constexpr int ruleGroup(int i){return i<ruleStart(1)?0:i<ruleStart(2)?1:2;}
    static constexpr int ruleCount(int page){return (page<2?ruleStart(page+1):int(OverlayKind::Count))-ruleStart(page);}
    static constexpr int ruleRow(int i){return i-ruleStart(ruleGroup(i));}
    enum class Column {Off,Partial,On};
    static bool editable(OverlayKind k,int col){return col!=0 || k!=OverlayKind::Survey;}
    Column columnState(Preferences const& l,int col)const{
        bool enabled=false,disabled=false;
        for(int row=0;row<ruleCount(rulesPage);++row){
            auto k=OverlayKind(ruleStart(rulesPage)+row);
            if(!editable(k,col))continue;
            if(l.overlays.shown(k,col,l.focus))enabled=true;
            else disabled=true;
        }
        return !enabled?Column::Off:disabled?Column::Partial:Column::On;
    }
    void setColumn(Preferences& l,int col,bool value)const{
        for(int row=0;row<ruleCount(rulesPage);++row){
            auto k=OverlayKind(ruleStart(rulesPage)+row);
            if(editable(k,col) && l.overlays.shown(k,col,l.focus)!=value)
                l.overlays.toggle(k,col,l.focus);
        }
    }
    int rulesPage=0,rulesParent=villageTab,focusParent=0;
    static constexpr Rect areaEntry{140,143,124,22},hsaEntry{268,143,124,22},focusRules{12,185,380,20};
    static constexpr Rect villageRules{12,184,121,26},villageFocus{141,184,122,26};
    static constexpr Rect ruleCell(int row,int col){return {154.f+80*col,73.f+15*row,78,14};}
    static constexpr Rect ruleHeader(int col){return {154.f+80*col,30,78,21};}
    static constexpr Rect ruleMaster(int col){return ruleCell(-1,col);}
    static constexpr Rect rulePage(int page){return {12.f+128*page,197,124,16};}
    static constexpr Rect ruleReset{156,217,145,20};
    static constexpr Rect focusEntry{12,143,124,22};
    static constexpr Rect focusCell(int i){return {12.f+193*(i%2),58.f+25*(i/2),187,21};}
    static constexpr Rect farmSize(int i){return {205.f+96*i,159,91,21};}
    static constexpr Rect keysEntry{268,116,124,22},villageKeys{271,184,121,26};
    static constexpr Rect surveyMode(int i){return {12.f+62*i,108,i==2?63.f:60.f,21};}
    static constexpr Rect censusMode(int i){return {12.f+128*i,141,124,16};}
    static constexpr Rect censusUnit(int i){return {205.f+63*i,183,61,21};}
    static constexpr Rect rateMode(int i){return {205.f+63*i,133,61,21};}
    static constexpr Rect keyCell(int i){
        // Keep stable binding IDs. Group survey actions immediately above reset.
        int row=i<9?i:(i==16 || i==19)?9:i>=17?i-10:i-9;
        return {(i<9 || i==19)?12.f:205.f,55.f+16*row,187,15};
    }
    static constexpr Rect keyBind(int i){auto r=keyCell(i);return {r.x+81,r.y,84,r.h};}
    static constexpr Rect keyClear(int i){auto r=keyCell(i);return {r.x+167,r.y,20,r.h};}
    static constexpr Rect villageCell(int i){return {12.f+(i%2)*192.f,56.f+(i/2)*21.f,188.f,19.f};}
    static constexpr int appearanceTab=8,diagnosticsTab=10,villageTab=11,guideTab=12;
    static constexpr Rect appearanceEntry{73,4,68,19},villageEntry{144,4,64,19},diagnosticsEntry{211,4,80,19};
    static constexpr Rect favoritesButton{12,4,58,19},resetCategory{12,217,66,20},undoButton{81,217,49,20};
    static constexpr Rect starBox(Rect r){return {r.x,r.y,17,r.h};}
    static constexpr Rect resetBox(Rect r){return {r.x+r.w-55,r.y,17,r.h};}
    static constexpr char const* appearanceFields[]={"设置缩放","预览字号","设置主题","像素对齐","边框颜色","背景样式"};
    static constexpr Rect personalize(int i){return {12.f+i%2*193,59.f+i/2*26,187,22};}
    static constexpr Rect conflictsButton{12,190,122,21},guideButton{140,190,122,21},restoreLook{268,190,124,21};
    static constexpr Rect guideDone{104,184,196,24};
    // Only presentation order changes. IDs, search aliases, settings and glyphs stay stable.
    static constexpr int start[]={0,9,13,21,28,34,43,51,57};
    static constexpr int order[]={0,1,2,3,4,53,54,55,56,5,6,7,16,8,9,10,11,12,13,14,15,
        17,18,19,20,21,22,23,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,
        45,46,47,48,49,50,51,52,24,25,26,27,28,29};
    static constexpr auto toolIds=[]{
        std::array<int,57> ids{};
        size_t n=0;
        for(int id=1;extra::bit(id);++id){
            if(extra::enabled(extra::activeToolMask,id))ids[n++]=id;
            if(id==25)ids[n++]=53;
            if(id==29){ids[n++]=54;ids[n++]=55;}
        }
        for(int id=56;id<=59;++id)ids[n++]=id;
        return ids;
    }();
    // These options are local preferences, never add bits to the server protocol.
    static constexpr bool Preferences::* localFields[]={
        &Preferences::capacity,&Preferences::highlightMatches,&Preferences::machineDetails,&Preferences::diagnostics
    };
    static bool toolOn(Preferences const& l,int id){
        return id>=56?l.*localFields[id-56]:l.tools.on(id);
    }
    static void flipTool(Preferences& l,int id){
        if(id<56)l.tools.flip(id);
        else l.*localFields[id-56]=!toolOn(l,id);
    }
    static constexpr char const* functions[]={"数量变化","还能放多少","多层收纳","收起空箱","快满提醒","漏斗方向","堵塞原因","漏斗收支与速率","信号曲线","脉冲周期","比较器输入输出","活塞推送","侦测器方向","合成材料","燃料与烧制","探测铁轨信号","追踪漏斗路线","村民补货","交易列表","村庄中心","村庄统计","认领异常","床与工作方向","旁看村长床","繁殖条件","生物效果","生物装备","掉落物参考","优先显示血量","生物头顶血条","成熟高亮","生长条件","耕地水分","骨粉提示","蜂巢采收","附近作物统计","避开常用界面","数字缓动","进度条缓动","变化格闪光","自动调透明度","按住才看详情","分类布局","自定动画时间","自定义设置快捷恢复","智能刷新","复用图标","低帧率减动效","联机增量同步","共享公共容器读取","切换世界清缓存","长时性能检测","异常冷却","容量与信号条","同类高亮与合计","装置详情","性能监视"};
    static_assert(std::size(functions)==std::size(glyph::tools) && std::size(functions)==toolIds.size());
    static_assert(start[8]==toolIds.size() && std::size(order)==toolIds.size() && toolIds.back()!=0);
    void tune(extra::Tools& t,int i,int step){
        if(i%2==0){
            auto& n=t.places[category][i/2];
            n=std::clamp(n+step,i==4?35:0,i==4?150:100);
        }else{
            auto& n=t.times[i/2];n=std::clamp(n+step*5,0,i==5?240:500);
        }
    }
    static constexpr Rect toolsButton{294,4,98,19},prev{12,59,26,19},next{366,59,26,19};
    int page=0,category=0;
    // The category selector and search are transient. Never serialize search
    // terms into the preferences or pass them to the gameplay inventory.
    static constexpr char const* groups[]={"储物与容器","漏斗与运输","红石与装置","村民与村庄","农场与植物","外观与动画","性能与联机","生物与动物","范围与统计","镜头与回放"};
    static constexpr Rect groupButton{42,59,158,19},searchBox{205,59,137,19},searchClear{344,59,18,19};
    static constexpr Rect groupItem(int i){return {12.f+i%2*193,84.f+i/2*26,187,23};}
    bool choosingGroup=false,typing=false;
    std::string query;
    static constexpr int perPage=10;
    std::array<int,std::size(functions)> results{};
    int matches=0,resultPage=0;
    bool favoritesOnly=false;
    void favorites(MenuAppearance const& a,int first=0){
        endSearch();query="*";favoritesOnly=true;
        for(int i=0;i<int(toolIds.size());++i)if(a.favorite(toolIds[i]))results[matches++]=i;
        resultPage=std::clamp(first,0,pages()-1);
    }
    // Undo only extension controls. Importing or loading a different draft clears it.
    // Limit an undo to the controls that were edited. A visit to e.g. the
    // health bar or diagnostics page must not rewind unrelated preferences.
    struct ToolSnapshot {extra::Tools tools;uint64_t starred,mask;bool tuning,restoreBars;std::array<bool,4> local;};
    std::vector<ToolSnapshot> history;
    void remember(Preferences const& l,uint64_t mask=0,bool tuning=false,bool restoreBars=false){
        if(history.size()==16)history.erase(history.begin());
        history.push_back({l.tools,l.appearance.starred,mask,tuning,restoreBars,{l.capacity,l.highlightMatches,l.machineDetails,l.diagnostics}});
    }
    void undo(Preferences& l){
        if(history.empty()){message="暂无可撤销的操作";return;}
        auto& state=history.back();
        if(state.tuning){l.tools.times=state.tools.times;l.tools.places=state.tools.places;}
        else if(!state.mask)l.appearance.starred=state.starred;
        else{
            for(int id:toolIds)if(state.mask&MenuAppearance::star(id)){
                if(id>=56)l.*localFields[id-56]=state.local[id-56];
                else if(l.tools.on(id)!=state.tools.on(id))l.tools.flip(id);
            }
            if(state.mask&MenuAppearance::star(7))l.tools.fullPercent=state.tools.fullPercent;
            if(state.restoreBars)static_cast<extra::BarOptions&>(l.tools)=state.tools;
        }
        history.pop_back();
        if(favoritesOnly)favorites(l.appearance,resultPage);
        message="已撤销上次扩展修改";
    }
    static bool canReset(extra::Tools const& t,int id){
        constexpr extra::Tools defaults;
        if(id==55)return static_cast<extra::BarOptions const&>(t)!=static_cast<extra::BarOptions const&>(defaults);
        return t.on(id)!=defaults.on(id) || (id==7 && t.fullPercent!=defaults.fullPercent);
    }
    static void resetTool(extra::Tools& t,int id){
        constexpr extra::Tools defaults;
        if(id==55)static_cast<extra::BarOptions&>(t)=defaults;
        if(t.on(id)!=defaults.on(id))t.flip(id);
        if(id==7)t.fullPercent=defaults.fullPercent;
    }
    static bool canReset(Preferences const& l,int id){
        return id>=56?toolOn(l,id)!=(id!=59):canReset(l.tools,id);
    }
    static void resetTool(Preferences& l,int id){
        if(id>=56)l.*localFields[id-56]=id!=59;
        else resetTool(l.tools,id);
    }
    bool listed(int id)const{
        // These have dedicated pages in the categorized UI. Explicit search and
        // saved favorites still resolve their original stable identifiers.
        return !categorized || (id!=54 && id!=55 && id!=28);
    }
    void restoreCategory(Preferences& l){
        if(!query.empty() || choosingGroup){message="请先选择一个分类";return;}
        uint64_t mask=0;
        if(page>=8)return;
        for(int i=start[page];i<start[page+1];++i)if(listed(toolIds[order[i]]))mask|=MenuAppearance::star(toolIds[order[i]]);
        remember(l,mask,false,page==7);
        for(int i=start[page];i<start[page+1];++i)if(listed(toolIds[order[i]]))resetTool(l,toolIds[order[i]]);
        message="已恢复本类，可撤销";
    }
    static std::string_view dependency(int id,Layout const& l){
        if(!l.enabled)return "请先开启容器预览";
        if(id==19 && !l.machineDetails)return "需要开启装置详情";
        if(id==54 && l.tools.overheadHealth && l.tools.barMode==1)return "仅头顶模式会隐藏框内血量";
        if(id==55 && !l.tools.barGroups)return "未选中任何生物类别";
        if((id==7 || id==3) && !l.capacity)return "请开启容量与信号条";
        if(id==53 && !l.villageLine)return "请先开启村民连线";
        if(id==53 && (!l.village.bedLink || !l.filters.allows("bed")))return "需开启床的预览和连线";
        if(id==54 && !l.filters.allows("mob_health"))return "请先开启生物血条";
        if((id==37 || id==38 || id==39 || id==43) && !l.transition)return "请先开启动画";
        return {};
    }
    int pages()const{return query.empty()?groupCount():std::max(1,(matches+perPage-1)/perPage);}
    void turn(int d){
        int& current=query.empty()?page:resultPage;
        current=(current+d+pages())%pages();
    }
    void endSearch(){query.clear();typing=choosingGroup=favoritesOnly=false;matches=resultPage=0;}
    void beginSearch(){if(favoritesOnly)endSearch();typing=true;choosingGroup=false;}
    void search(std::string_view add,loc::Lang lang){
        if(favoritesOnly)beginSearch();
        // Physical key input covers roman letters. Paste also accepts CJK,
        // treating an entire UTF-8 code point as a single edit.
        for(size_t k=0;k<add.size();){
            auto c=uint8_t(add[k]);
            size_t n=c<128?1:c>=240?4:c>=224?3:2;
            if(k+n>add.size() || query.size()+n>96)break;
            if(add.substr(k,n)=="§"){k+=n;continue;}
            if(c>=128)query.append(add.substr(k,n));
            else if(c>='A' && c<='Z')query+=char(c-'A'+'a');
            else if(c>32 && c<127)query+=char(c);
            else if(c==' ' && !query.empty())query+=' ';
            k+=n;
        }
        matches=resultPage=0;
        if(query.empty())return;
        // Romanized names provide a keyboard-only path even without an IME.
        static constexpr std::string_view roman[]={
            "shuliangbianhua","hainengfangduoshao rongliang","duocengshouna","shouqikongxiang","kuaimantixing rongliang 阈值",
            "loudoufangxiang","duseyuanyin loudou","loudoushouzhiyusulv","xinhaoquxian","maichongzhouqi","bijiaoqishurushuchu",
            "huosaituisong","zhenceqifangxiang","hechengcailiao","ranliaoyushaozhi","tancetieguixinhao","zhuizongloudouluxian",
            "cunminbuhuo","jiaoyiliebiao cunmin","cunzhuangzhongxin","cunzhuangtongji","renlingyichang cunmin",
            "chuangyugongzuofangxiang cunmin 连线 lianxian","pangkancunzhangchuang cunmin","fanzhitiaojian","shengwuxiaoguo","shengwuzhuangbei",
            "diaoluowucankao","youxianxianshixueliang lamium","shengwutoudingxuetiao xueliang 血量 hp 村庄",
            "chengshugaoliang","shengzhangtiaojian","gengdishuifen","gufentishi","fengchaocaishou","fujinzuowutongji",
            "bikaichangyongjiemian","shuzihuandong","jindutiaohuandong","bianhuageshanguang","zidongtiaotoumingdu","anzhucaikanxiangqing",
            "fenleibuju","zidingyidonghuashijian","zidingyishezhikuaijiehuifu","zhinengshuaxin","fuyongtubiao","dizhenlvjiandongxiao",
            "lianjizengliangtongbu","gongxianggonggongrongqiduqu","qiehuanshijieqinghuancun","changshixingnengjiance","yichanglengque",
            "rongliang hongshi xinhao 红石 信号强度","tonglei gaoliang heji 同类物品 合计","zhuangzhixiangqing","xingnengjianshi 性能信息"
        };
        static_assert(std::size(roman)==std::size(functions));
        // All terms may independently match the category, display name,
        // English label or phonetic alias. Rebuild only on edited queries.
        auto has=[&](std::string_view text,std::string_view term){
            return loc::contains(text,term) || loc::contains(loc::word(text,lang),term) ||
                   loc::contains(loc::word(text,loc::Lang::English),term);
        };
        for(int g=0;g<8;++g)for(int pos=start[g];pos<start[g+1];++pos){
            int i=order[pos];
            bool ok=true;
            for(std::string_view rest=query;!rest.empty();){
                auto end=rest.find(' ');
                auto term=rest.substr(0,end);
                if(!term.empty() && !has(groups[g],term) && !has(functions[i],term) && !loc::contains(roman[i],term)
                   && !(i>=17 && i<=23 && term=="村民")){ok=false;break;}
                if(end==std::string_view::npos)break;
                rest.remove_prefix(end+1);
            }
            if(ok)results[matches++]=i;
        }
    }
    template<class F> void visible(F emit)const{
        if(choosingGroup)return;
        if(query.empty()){
            int slot=0;
            if(page<8)for(int i=start[page];i<start[page+1];++i)
                if(listed(toolIds[order[i]]))emit(order[i],option(slot++,page));
        }else{
            int first=resultPage*perPage;
            for(int i=0;i<perPage && first+i<matches;++i)emit(results[first+i],option(i,0));
        }
    }
    bool editSearch(int key,loc::Lang lang){
        if(key==27 && (typing || choosingGroup || !query.empty())){endSearch();return true;}
        if(!typing)return false;
        if(key==13){typing=false;return true;}
        if(key==8 && !query.empty()){
            size_t cut=query.size()-1;
            while(cut && (uint8_t(query[cut])&0xc0)==0x80)--cut;
            query.resize(cut);
        }else if(key==46)query.clear();
        else if((key>='A' && key<='Z') || (key>='0' && key<='9') || key==32 || key==189){
            char c=key==189?'-':char(key);search({&c,1},lang);return true;
        }else return true;
        search({},lang);return true;
    }
    // Two sibling pages reachable from both Display and the Villages & mobs group.
    static constexpr int barsTab=7;
    static constexpr int barStyleTab=20,mobInfoTab=21;
    bool isMobPage()const{return tab==barsTab || tab==mobInfoTab;}
    static constexpr Rect barStyleEntry{205,192,187,21};
    static constexpr Rect barChoice(int i){return {12.f+193*(i%2),60.f+26*(i/2),187,21};}
    static constexpr Rect barPaint(int i){return {12.f+64*i,191,60,22};}
    static constexpr char const* barTitles[]={"敌对","友好、中立及其他","村民与商人","特殊生物",
        "血量数字","显示生物名称","受伤动画","放大特殊血条"};
    static constexpr char const* mobTitles[]={"转化条件","驯服信息","生物属性","装备耐久",
        "特殊冷却","生物防刷掉提示","生物装备","优先显示血量"};
    int mobParent=0;
    static constexpr Rect barsEntry{12,116,124,22},mobInfoEntry{140,116,124,22};
    static constexpr Rect barsShortcut{205,196,91,17},mobInfoShortcut{301,196,91,17};
    static constexpr Rect barsSwitch{12,60,187,21},avoidSwitch{205,60,187,21};
    static constexpr Rect injuredSwitch{12,192,187,21};
    static constexpr Rect displayMode(int i){return {12.f+i*128,87,124,20};}
    static constexpr Rect tweak(int i){
        return i==4?barChoice(8):i==3?Rect{205,184,187,21}:Rect{12,114.f+i*26,187,21};
    }
    static constexpr int low[]={8,4,50,50,10},high[]={64,128,200,100,100},step[]={1,4,5,1,5};
    static int& parameter(extra::Tools& t,int i){
        return i==0?t.barRange:i==1?t.barLimit:i==2?t.barScale:i==4?t.barOpacity:t.fullPercent;
    }
    static void nudge(extra::Tools& t,int i,int d){
        auto& v=parameter(t,i);
        v=std::clamp(v+d*step[i],low[i],high[i]);
    }
    bool onGroup(int id)const{return tab==toolsTab && !choosingGroup && query.empty() && page==id;}
    int tweakAt(Pointer p)const{
        if(onGroup(0) && tweak(3).hit(p))return 3;
        if(tab==barStyleTab && tweak(4).hit(p))return 4;
        if(tab==barsTab)for(int i=0;i<3;++i)if(tweak(i).hit(p))return i;
        return -1;
    }
    static Rect option(int i,int page){
        if(page==5)return {12.f+(i%2)*193,82.f+i/2*22,187,19};
        return {12.f+(i%2)*193,84.f+(i/2)*25,187,21};
    }
    static Rect toolCategory(int i){return {12.f+i*96,88,92,20};}
    static Rect adjust(int i){return {12.f+(i%2)*193,117.f+(i/2)*30,187,20};}
    static constexpr Rect pin{100,174,77,20},unbind{179,174,24,20};
    static constexpr int filesTab=2;
    static constexpr Rect confirmReplace{205,158,99,23},cancelReplace{100,158,99,23};
    static constexpr Rect exportFile{12,177,187,23},importFile{205,177,187,23};
    static constexpr char const* slotNames[]={"设置一","设置二","设置三","设置四"};
    bool slotsReady=false,dialogPending=false;
    int overwrite=-1,selectedSlot=-1,pendingSlot=-1;
    Clock::time_point slotDue{};
    static constexpr Rect slot(int i){return {12.f+193*(i%2),85.f+45*(i/2),187,40};}
    static constexpr Rect pencil(int i){auto b=slot(i);return {b.x+155,b.y+6,26,28};}
    static constexpr Rect trash(int i){auto b=slot(i);return {b.x+126,b.y+6,25,28};}
    bool deleting=false;
    void resetSlots(){deleting=false;pendingSlot=overwrite=-1;slotDue={};message.clear();}
    static constexpr unsigned paints[]={0xffffff,0x1e2025,0x8cf069,0x43e7ff,0x58aaff,0xffc94d,0xff6d5a,0xea93ff};
    // The camera HUD is a child, never an independent top-level tab.
    static constexpr int hudTab=1,flightTab=3,effectsTab=4,colorTab=6;
    static constexpr Rect heartLink{12,117,187,20};
    static constexpr Rect colorPage{12,89,187,20},animations{12,148,187,22};
    static constexpr Rect resetColors{12,217,91,20};
    static constexpr int mainTabs[]={0,flightTab,effectsTab,2};
    static constexpr Rect cameraHUD{12,217,92,20};
    void backOne(){resetSlots();if(tab==dropTab){tab=areaTab;return;}if(tab==speciesTab){tab=censusTab;return;}if(tab==censusTab){tab=areaTab;return;}if(tab==rulesTab){tab=rulesParent;return;}if(tab==areaTab){tab=areaParent;return;}if(tab==hsaTab){tab=hsaParent;return;}if(tab==sightTab){tab=sightParent;return;}if(tab==playbackTab){tab=playbackParent;return;}if(tab==tuneTab){tab=tuneParent;return;}if(tab==flightTab && flightParent>=0){tab=flightParent;flightParent=-1;return;}if(tab==focusTab){tab=focusParent;return;}if(tab==keyTab){tab=keyParent;return;}if(tab==guideTab){tab=appearanceTab;return;}if(tab==barStyleTab)tab=barsTab;else if(isMobPage())tab=mobParent;else if(tab==hudTab)tab=flightTab;else if(tab==colorTab)tab=colorParent;else{endSearch();active=false;}}
    static constexpr unsigned links[]={0x3897ff,0x43d6ff,0x3dff70,0xffdf15,0xffab12,0xff4f4f,0xee85ff,0x9f89ff,0xffffff,0x292933,0xffcb70,0xffad45};
    static constexpr Rect tracking{12,61,187,20},linkKey{91,185,66,20},linkClear{161,185,38,20};
    static Rect stroke(int i){return {291.f+i*27,61,24,20};}
    static Rect colorGroupTab(int i){
        constexpr float stride=384.f/std::size(Preferences::frameGroups);
        return {12.f+stride*i,56,stride-2,18};
    }
    static Rect colorRow(int row){return {12,76.f+row*20,129,18};}
    static Rect swatch(int row,int i){return {145.f+i*20.75f,colorRow(row).y,18.75f,18};}
    static Rect transition(int i){return {208.f+94*(i-1),148,90,22};}
    static Rect section(int i){
        constexpr int slot[]={0,-1,3,1,2};
        return {12.f+96*slot[i],33,92,20};
    }
    static constexpr Rect flightBind{101,105,74,20},flightClear{177,105,22,20};
    static constexpr Rect speed{309,105,64,20},lamiumKey{290,105,102,20};
    static Rect source(int i){return {12.f+128*i,70,124,22};}
    static Rect mode(int i){return {12.f+128*i,60,124,22};}
    static Rect row(int i){return {12.f+193*(i/6),61.f+24*(i%6),187,20};}
    static Rect toggle(int i){return {12.f+128*i,88,124,21};}
    static Rect paint(int i){return {208.f+i*23,182,20,17};}
    static Rect number(Action a,bool linked=false){
        if(a==FlightSpeed)return linked?Rect{speed.x,166,speed.w,speed.h}:speed;
        auto r=row(a==CamX?1:a==CamY?2:a==CamSize?3:a==Distance?4:a==LineWidth?8:9);
        return {r.x+104,r.y,64,r.h};
    }
    static constexpr glyph::Icon numericIcon(Action field){
        switch(field){
        case CamX:return glyph::Across;
        case CamY:return glyph::Vertical;
        case CamSize:return glyph::Grid;
        case Distance:return glyph::Ruler;
        case LineWidth:return glyph::Stroke;
        case LineAlpha:return glyph::Drop;
        case FlightSpeed:return glyph::Speed;
        default:return glyph::NudgeX;
        }
    }
    static constexpr Action fields[]={CamX,CamY,CamSize,Distance,LineWidth,LineAlpha};
    static Action numericAt(Pointer p,int tab=1,bool linked=false){
        if(tab==flightTab){
            auto r=number(FlightSpeed,linked);
            return Rect{r.x-19,r.y,r.w+38,r.h}.hit(p)?FlightSpeed:Nothing;
        }
        if(tab!=1)return Nothing;
        for(auto a:fields){
            auto r=number(a);
            if(Rect{r.x-19,r.y,102,r.h}.hit(p))return a;
        }
        return Nothing;
    }
};
struct Button { Rect box; Action action; int step; };
inline Rect row(int i) { return {i<5?12.f:207.f,37.f+21.f*(i<5?i:i-5),185,17}; }
inline Rect numberBox(Action a) {
    auto r=row(int(a)-1);
    return {r.x+104,r.y,63,r.h};
}
// Input is in displayed units (whole percentages or GUI pixels). While
// typing we keep the text separate, so '-' and '1' are valid partial edits.
struct NumberInput {
    Action field=Nothing;
    bool down=false,dragging=false,fresh=false;
    float start=0,previous=0,remainder=0,original=0;
    std::string text;
    bool active() const {return Draft::numeric(field);}
    void finish(Draft& d,bool accept=true) {
        if(!active()) return;
        if(!accept) d.restore(field,original);
        else if(!dragging && !fresh && !text.empty() && text!="-") {
            int n=0;
            for(char ch:text) if(ch>='0' && ch<='9') n=n*10+ch-'0';
            d.setValue(field,text[0]=='-'?-n:n);
        }
        *this={};
    }
    void begin(Draft& d,Action a,float x) {
        finish(d);
        field=a;original=d.raw(a);start=previous=x;
        fresh=down=true;text=std::to_string(d.value(a));
    }
    void follow(Draft& d,float x,bool fast) {
        if(!down || !std::isfinite(x) || (!dragging && std::abs(x-start)<2.f)) return;
        dragging=true;
        remainder+=(x-previous)*(fast?5.f:.5f);
        previous=x;
        int step=int(std::clamp(remainder,-8192.f,8192.f));
        if(step) {d.setValue(field,d.value(field)+step);remainder-=step;}
    }
    void release(Draft& d,float x,bool fast) {
        if(!down) return;
        follow(d,x,fast);
        down=false;
        if(dragging) finish(d);
    }
    void key(Draft& d,int vk,bool fast) {
        if(vk==27 || vk==13) {finish(d,vk==13);return;}
        if(dragging) return;
        if(vk>=0x60 && vk<=0x69) vk='0'+vk-0x60;
        if(vk>='0' && vk<='9') {
            if(fresh) text.clear();
            fresh=false;
            if(text.size()<(text.starts_with("-")?5u:4u)) text+=char(vk);
        } else if((vk==0xbd || vk==0x6d) && Draft::lower(field)<0) {
            if(fresh) text.clear();
            fresh=false;
            if(text.starts_with("-")) text.erase(0,1); else text.insert(text.begin(),'-');
        } else if(vk==8 || vk==46) {
            if(fresh || vk==46) text.clear();else if(!text.empty()) text.pop_back();
            fresh=false;
        } else if(vk>=0x25 && vk<=0x28) {
            auto a=field;
            auto saved=original;
            finish(d);d.setValue(a,d.value(a)+((vk==0x26 || vk==0x27)?1:-1)*(fast?10:1));
            field=a;original=saved;fresh=true;text=std::to_string(d.value(a));
        }
    }
};
// Share the extra caption space with both drawing and hit testing. Keep the
// right edges fixed so the switch and the clear button stay in place.
inline float homeCaptionExtra(Action action,loc::Lang lang) {
    if(action==Header && lang==loc::Lang::Vietnamese)return 36;
    if(action==Bind)return lang==loc::Lang::Vietnamese?32:lang==loc::Lang::English?12:0;
    return 0;
}
template<class Fn>
inline void buttons(Fn visit,loc::Lang lang=loc::Lang::Chinese) {
    for(int i=0;i<11;++i) {
        auto r=row(i);
        auto a=Action(i+1);
        if (i<3) {
            float extra=homeCaptionExtra(a,lang);
            visit(Button{{r.x+86+extra,r.y,99-extra,17},a,1});
        }
        else {
            visit(Button{{r.x+86,r.y,18,17},a,-1});
            visit(Button{{r.x+167,r.y,18,17},a,1});
        }
    }
    float extra=homeCaptionExtra(Bind,lang);
    visit(Button{{75+extra,142,92-extra,17},Bind,1});
    visit(Button{{169,142,28,17},Unbind,1});
    visit(Button{{98,163,99,17},Progress,1});
    visit(Button{{293,163,99,17},Colors,1});
    visit(Button{{12,217,80,19},Reset,1});
    visit(Button{{248,217,66,19},Cancel,1});
    visit(Button{{321,217,71,19},Save,1});
}
} // namespace peek::menu

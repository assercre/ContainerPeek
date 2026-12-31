#pragma once
#include "AreaRead.h"
#include "EquipmentLabels.h"
#include "SpecialFocus.h"
#include <atomic>

namespace peek::area {
struct Panel {
    std::mutex guard;
    std::atomic_bool running=false;
    bool offered{},boxCapable{},dirty{};
    int rateUnit=-1,visible=0;
    std::string dropTotals;
    void resetStats(){
        std::lock_guard hold(guard);
        if(!current)return;
        // Start a fresh request epoch. Don't seed the new run with an in-flight old sample.
        if(serial==INT_MAX)serial=0;
        current->serial=++serial;
        started=Clock::now();renew={};nextLocal={};
        history.reset();dirty=true;page=0;turn=started+6s;
    }
    int serial{},page{},previousPer{};
    int64_t owner{};
    std::optional<Query> current;
    Clock::time_point requested{},nextLocal{},renew{},turn{},started{};
    History history;
    // Keep the existing combined-items wire format compatible with 3.0 servers.
    bool stock=true,drops=true;
    drops::Filter filter;
    void filterItems(Sample& s)const{
        if(drops)drops::catalog.observe(s.items);
        if(stock && drops && filter.all && !filter.count())return;
        for(auto i=s.items.begin();i!=s.items.end();){
            if(!stock)i->second.stored=0;
            if(!drops || !filter.allows(i->first))i->second.loose=0;
            if(!i->second.sum())i=s.items.erase(i);else ++i;
        }
    }
    std::vector<std::array<std::string,4>> rows;
    std::array<std::string,4> heading,compactHeading;
    std::string summary,itemTotals,rateLine,advice;
    loc::Lang language{};
    void stop(bool leaving=false,bool release=false){
        if(!leaving && !running.load(std::memory_order_relaxed))return;
        std::unique_lock hold(guard);
        if(leaving)offered=boxCapable=false;
        if(!current)return;
        bool send=release && offered;
        current.reset();history.reset();running=false;
        hold.unlock();
        if(send)script::sendInterest("A 0");
    }
    // The screen hides this HUD, not the active measurement. Keep one
    // validated subscription, without creating another sample or changing its id.
    void maintain(Clock::time_point now){
        if(!running.load(std::memory_order_relaxed))return;
        std::unique_lock hold(guard);
        if(!current)return;
        requested=now;
        if(!offered || now<renew)return;
        renew=now+1s;
        auto wire=current->request();
        hold.unlock();script::sendInterest(wire);
    }
    void receive(std::string_view data){
        std::unique_lock hold(guard);
        if(data=="?a" || data=="?a2"){
            if(data=="?a2")boxCapable=true;
            if(!offered){offered=true;history.reset();renew={};}
            return;
        }
        if(!offered || !current)return;
        auto q=*current;
        hold.unlock();
        auto sample=Sample::unpack(data,q.serial);
        if(!sample || (!(q.mask&1) && !sample->items.empty()) || (!(q.mask&2) && !sample->mobs.empty()))return;
        hold.lock();
        if(!offered || current!=q)return;
        filterItems(*sample);history.record(Clock::now(),std::move(*sample));dirty=true;
    }
    void local(Level& level){
        if(!running.load(std::memory_order_relaxed))return;
        auto now=Clock::now();
        Query q;int64_t id;
        {
            std::lock_guard hold(guard);
            if(!current || offered || now<nextLocal || now-requested>2s)return;
            nextLocal=now+1s;q=*current;id=owner;
        }
        auto* player=level.getPlayer(ActorUniqueID{id});
        if(!player)level.forEachPlayer([&](Player& candidate){
            if(candidate.mIsHostingPlayer)player=&candidate;
            return !player;
        });
        if(!player || !nearby(*player,q.at) || (q.corner && !nearby(*player,*q.corner)))return;
        auto data=collect(*player,q);
        std::lock_guard hold(guard);
        if(current!=q || offered)return;
        filterItems(data);history.record(now,std::move(data));dirty=true;
    }
    void format(loc::Lang lang){
        language=lang;dirty=false;rows.clear();
        auto tr=[&](char const* s){return loc::text(s,lang);};
        auto const& s=history.log.back().data;
        auto total=s.totals();
        summary=current->size();
        if(s.partial)summary+=" · "+tr("局部");
        if(visible&2){
            summary+=" · "+tr("生物数")+" "+std::to_string(s.population());
            for(auto& [id,n]:s.mobs){
                auto i=types::lookup(types::key(id,true));
                auto name=i<types::count?loc::text(types::all[i].label,lang):std::string(types::base(id));
                rows.push_back({name+"  × "+std::to_string(n),"","",""});
            }
        }
        if(visible&1){
            heading={tr("名称"),tr("库存"),tr("掉落物"),History::column(lang,rateUnit)};
            compactHeading=heading;
            compactHeading[1]+=" "+std::to_string(total.stored);
            compactHeading[2]+=" "+std::to_string(total.loose);
            if(!stock)heading[1]=compactHeading[1]="";
            if(!drops)heading[2]=compactHeading[2]="";
            itemTotals=stock && drops?compactHeading[1]+"    "+compactHeading[2]:compactHeading[stock?1:2];
            rateLine=history.rateLine(lang,rateUnit,stock,drops);
            dropTotals=drops?history.dropLine(lang,rateUnit):"";
            advice=history.advice(lang);
            auto list=s.items;
            for(auto& [id,_]:history.log.front().data.items)list.try_emplace(id);
            for(auto& [id,v]:list)
                rows.push_back({extra::gear::item(id,lang),stock?std::to_string(v.stored):"",drops?std::to_string(v.loose):"",history.speed(id,rateUnit)});
        }
    }
    bool frame(MinecraftUIRenderContext& ui,Player& player,Target t,std::string_view lockedType,Layout const& l,float w,float h,
               Clock::time_point now,int offset,unsigned down,std::array<float,4>* bounds=nullptr,bool ownsPages=true,std::optional<Target> corner={},int shown=-1){
        if(bounds)*bounds={};
        auto const& f=l.focus;
        if(shown<0)shown=f.surveyMask();
        // Hiding rows should not restart the server subscription or the rate timer.
        int mask=shown?(shown | f.surveyMask()):0;
        bool items=(shown&1)!=0;
        bool withStock=f.areaItems || (items && !f.areaDrops);
        if(!mask || entityTarget(t) || !nearby(player,t) || (corner && (!Query::fits(t,*corner) || !nearby(player,*corner)))){stop(false,true);return false;}
        auto id=player.getOrCreateUniqueID().rawID;
        std::unique_lock hold(guard);
        if(corner && offered && !boxCapable){
            hold.unlock();stop(false,true);
            if(w>=120 && h>=120){
                std::array<std::string,5> wait{loc::text("两点框选需要新版配套服务端",l.language)};
                village::Watch::show(ui,w,h,wait,1,offset+2,bounds,&l.surveyPanel);
            }
            return false;
        }
        if(visible!=shown){visible=shown;dirty=true;page=previousPer=0;turn=now+6s;}
        Query q{serial,t,corner?0:f.areaSmall?2:4,mask,corner,lockedType=="@feet"};
        if(current!=q || owner!=id || stock!=withStock || drops!=f.areaDrops){
            stock=withStock;drops=f.areaDrops;
            if(serial==INT_MAX)serial=0;
            q.serial=++serial;current=q;owner=id;running=true;previousPer=0;
            history.reset();rows.clear();page=0;started=now;turn=now+6s;renew={};nextLocal={};
        }
        if(filter!=l.dropFilter){
            filter=l.dropFilter;
            // The query remains valid even if the player has looked away.
            // A filter edit is not an arrival or a negative inventory delta.
            if(drops){
                history.reset();rows.clear();page=previousPer=0;started=now;turn=now+6s;renew={};nextLocal={};
            }
        }
        requested=now;
        if(offered && now>=renew){
            renew=now+1s;
            hold.unlock();script::sendInterest(q.request());hold.lock();
            if(current!=q)return false;
        }
        auto tr=[&](char const* s){return loc::text(s,l.language);};
        // HSA may temporarily borrow this lane. Keep heartbeat and history
        // active without drawing or consuming a page action in the background.
        if(w<120 || h<120)return false;
        if(history.log.empty() || now-history.log.back().time>3500ms){
            bool firstHopper=history.log.empty() && (lockedType=="minecraft:hopper" || lockedType=="hopper");
            std::array<std::string,5> wait{tr(now-started<3s?"正在统计":
                !offered?"等待世界数据或配套服务端":firstHopper?"请对准漏斗上沿":"请重新对准统计中心")};
            if(!history.log.empty()){
                constexpr loc::Phrase interrupted{"","数据中断 · 测速暂停","Data interrupted · rate paused",
                    "データ中断 · 計測停止","데이터 중단 · 측정 일시 정지","Dữ liệu gián đoạn · tạm dừng đo"};
                if(items)wait[0]=std::string(interrupted.get(l.language))+" · "+wait[0];
            }
            hold.unlock();
            village::Watch::show(ui,w,h,wait,1,offset+2,bounds,&l.surveyPanel);return false;
        }
        if(dirty || language!=l.language || rateUnit!=f.dropUnit){rateUnit=f.dropUnit;format(l.language);}
        float width=std::min(246.f,w*.49f);
        float x=l.surveyPanel.left(w,width),y=l.surveyPanel.y<0?66+14.f*offset:4.f;
        // Preserve the previous minimum height. On a short screen the values
        // and item headings share a row; the net rate remains on every page.
        int available=int((h-y-5)/13);
        bool separate=available>=5;
        bool guide=available>=8 && !drops;
        bool dropRow=drops && available>=6;
        int header=items?3+int(separate)+int(guide)+int(dropRow):1;
        int per=std::clamp(available-header,1,7);
        int pages=std::max(1,(int(rows.size())+per-1)/per);
        if(width<96 || y+13.f*(header+int(!rows.empty()))+5>h)return false;
        if(previousPer!=per){
            page=page*previousPer/per;previousPer=per;
        }
        page=std::min(page,pages-1);
        if(ownsPages && pages>1 && (down&6)){page+=down&2?-1:1;turn=now+15s;}
        else if(ownsPages && now>=turn){++page;turn=now+6s;}
        page=(page+pages)%pages;
        int first=page*per,n=std::min(per,int(rows.size())-first);
        float height=13.f*(header+n)+5;
        // Anchor the full page, so short final pages never bounce.
        if(l.surveyPanel.y>=0)y=l.surveyPanel.top(h,13.f*(header+std::min(per,int(rows.size())))+5,66);
        // Only HUD code rebuilds formatted rows. Never hold the receiver lock while rendering.
        hold.unlock();
        if(bounds)*bounds={x,x+width,y,y+height};
        panelStyle::draw<mce::Color>(ui,x,y,width,height,panelStyle::area);
        ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
        auto align=ui::TextAlignment::Left;
        CaretMeasureData caret{-1,false};
        auto text=[&](std::string const& line,float left,float right,unsigned color){
            if(line.empty())return;
            float size=std::min(.88f,((right-left)*width-5)/std::max(1.f,loc::width(line)));
            TextMeasureData style{size,0.f,false,false,true,align};
            ui.drawDebugText({x+3+left*width,x+right*width,y+3,y+16},std::string(line),mce::Color(color),1.f,align,style,caret);
        };
        auto line=[&](std::array<std::string,4> const& cells,unsigned color){
            text(cells[0],0,cells[1].empty() && cells[2].empty()?1:.4f,color);
            text(cells[1],.4f,.58f,color);text(cells[2],.58f,.76f,color);text(cells[3],.76f,1,color);
            y+=13;
        };
        constexpr loc::Phrase focus{"","统计","Survey","集計","집계","Thống kê"};
        std::string caption=std::string(focus.get(l.language))+"  "+summary;
        text(caption,0,.78f,panelStyle::green);
        text((ownsPages && pages>1?"> ":"")+std::to_string(page+1)+"/"+std::to_string(pages),.78f,1,
             ownsPages && pages>1?panelStyle::ochre:panelStyle::muted);y+=13;
        if(items){
            if(separate){text(itemTotals,0,1,panelStyle::ochre);y+=13;}
            if(dropRow){text(dropTotals,0,1,panelStyle::green);y+=13;}
            text(drops && !dropRow?dropTotals:rateLine,0,1,panelStyle::ochre);y+=13;
            if(guide){text(advice,0,1,panelStyle::muted);y+=13;}
            line(separate?heading:compactHeading,panelStyle::muted);
        }
        for(int i=0;i<n;i++)line(rows[first+i],rows[first+i][1].empty() && rows[first+i][2].empty()?panelStyle::blue:panelStyle::ink);
        ui.flushText(0,std::nullopt);
        return pages>1;
    }
};
}

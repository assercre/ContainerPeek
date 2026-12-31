#pragma once
#include "Preferences.h"
#include <map>
#include <unordered_set>
#include <cstdint>
#include <vector>
#include <deque>
#include <chrono>
#include <cmath>

namespace peek::area {
// The visitor ledger contains only in-memory mob IDs for the active volume.
// Never keep actor pointers, player names or inventories between samples.
struct Census {
    using T=std::chrono::steady_clock::time_point;
    using Counts=std::map<std::string,int>;
    struct Event {std::string species;int delta;int seconds;};
    struct Cell {int x,y,z;bool operator==(Cell const&)const=default;};
    Cell first{},lo{},hi{};
    bool selecting=false,boxed=false,linked=false;
    Counts counts,arrivals,measured,pending;
    double seconds=0;
    bool visible(std::string_view k)const{
        auto i=types::lookup(k);
        return i<types::count?!options.excluded[i]:options.other;
    }
    std::string rate(std::string const& k)const{
        if(partial || capped || seconds<1)return "–";
        auto it=measured.find(k);
        if(it==measured.end())return "0";
        constexpr int factor[]={1,60,3600};
        double value=it->second*double(factor[std::clamp(options.unit,0,2)])/seconds;
        if(value<.01)return "<0.01";
        auto n=std::llround(value*100);
        std::string result=std::to_string(n/100);
        if(n%100){
            result+='.';
            result+=char('0'+n/10%10);
            if(n%10)result+=char('0'+n%10);
        }
        return result;
    }
    // Standing mode deliberately ignores what the crosshair is pointing at.
    enum class Step {Stop,Start,Mark,NeedBlock};
    Step step(int mode,bool hit)const{
        if(active)return selecting && hit?Step::Mark:Step::Stop;
        if(mode==CensusOptions::standing)return Step::Start;
        if(hit)return Step::Mark;
        return mode==CensusOptions::corners?Step::NeedBlock:Step::Start;
    }
    static constexpr size_t maxRemembered=131072;
    std::unordered_set<uint64_t> seen,transient;
    bool capped=false;
    std::string newSpecies;
    size_t visitors()const{
        size_t n=0;
        for(auto const& [k,total]:arrivals)if(visible(k))n+=total;
        return n;
    }
    std::deque<Event> events;
    CensusOptions options;
    T start{},last{},next{},turn{};
    int x{},y{},z{},dim{},page{},total{},initial{};
    bool active=false,ready=false,partial=false;
    struct Line {std::string name,past,present,speed;};
    std::array<std::string,4> headings;
    std::array<std::string,2> notices;
    int noticeCount=0;
    loc::Lang language{};
    bool distant=false;
    std::vector<Line> lines;
    std::string title,recent,pastTitle,presentTitle;
    void begin(int dimension,double a,double b,double c,CensusOptions const& o,T now){
        *this={};active=true;dim=dimension;x=int(std::floor(a));y=int(std::floor(b));z=int(std::floor(c));
        baseline(o,now);
    }
    void corner(Cell b){
        lo={std::min(first.x,b.x),std::min(first.y,b.y),std::min(first.z,b.z)};
        hi={std::max(first.x,b.x),std::max(first.y,b.y),std::max(first.z,b.z)};
    }
    void mark(int dimension,Cell cell,CensusOptions const& o,T now){
        if(!selecting || dim!=dimension){
            begin(dimension,cell.x,cell.y,cell.z,o,now);
            first=cell;corner(cell);selecting=true;
            return;
        }
        corner(cell);selecting=false;boxed=true;
        x=lo.x+(hi.x-lo.x)/2;y=lo.y+(hi.y-lo.y)/2;z=lo.z+(hi.z-lo.z)/2;
        baseline(o,now);
    }
    void followArea(int dimension,Cell low,Cell high,CensusOptions const& o,T now){
        // Re-evaluating the same box must not restart its visitor ledger.
        if(linked && dim==dimension && lo==low && hi==high)return;
        selecting=false;
        mark(dimension,low,o,now);
        mark(dimension,high,o,now);
        linked=true;
    }
    std::string dimensions()const{
        return std::to_string(hi.x-lo.x+1)+"×"+std::to_string(hi.y-lo.y+1)+"×"+std::to_string(hi.z-lo.z+1);
    }
    void baseline(CensusOptions const& o,T now){
        options=o;
        if(!boxed && !selecting){
            lo={x-o.radius,y-o.vertical,z-o.radius};
            hi={x+o.radius,y+o.vertical,z+o.radius};
        }
        seen.clear();transient.clear();arrivals.clear();capped=false;zeroOnNextSample=false;
        measured.clear();pending.clear();seconds=0;noticeCount=0;distant=false;
        resetChanges(now);
    }
    // Existing occupants establish a fresh zero point without changing the region.
    bool zeroOnNextSample=false;
    void zero(T now){
        if(!active || selecting)return;
        baseline(options,now);zeroOnNextSample=true;
    }
    void resetChanges(T now){
        start=now;last={};next={};turn=now+std::chrono::seconds(5);
        newSpecies.clear();counts.clear();events.clear();ready=false;page=0;initial=total=0;lines.clear();recent.clear();
    }
    bool inside(double a,double b,double c)const{
        return a>=lo.x && a<hi.x+1 && b>=lo.y && b<hi.y+1 && c>=lo.z && c<hi.z+1;
    }
    void count(Counts& result,std::string_view id,uint64_t identity=0,bool stable=true){
        auto k=types::key(id,true);
        if(k=="armor_stand" || k=="player" || k=="item" || k.empty())return;
        auto i=types::lookup(k);
        if(i<types::count && !CensusOptions::selectable(i))return;
        // Filtering is a view over the active session, including species that have left.
        std::string species(k);
        if(visible(k))++result[species];
        if(!identity)return;
        auto& ledger=stable?seen:transient;
        if(seen.size()+transient.size()>=maxRemembered){
            if(!ledger.contains(identity))capped=true;
            return;
        }
        if(ledger.insert(identity).second){
            if(ready && newSpecies.empty() && !arrivals.contains(species) && visible(k))newSpecies=species;
            auto& visits=arrivals[species];
            if(!zeroOnNextSample){++visits;++pending[species];}
        }
    }
    static std::string sign(int n){return (n>0?"+":"")+std::to_string(n);}
    void record(Counts values,T now,bool incomplete){
        // The first complete sample is a stock count, not a burst of arrivals.
        // Skip the interval on either side of a partial read or a sampling gap.
        if(ready){
            if(now<last || now-last>std::chrono::milliseconds(3500) || partial || incomplete)
                resetChanges(now);
            else{
                seconds+=std::chrono::duration<double>(now-last).count();
                for(auto const& [k,n]:pending)measured[k]+=n;
            }
        }
        pending.clear();
        if(!incomplete)zeroOnNextSample=false;
        total=0;
        for(auto const& [k,n]:values)total+=n;
        if(ready && options.changes){
            auto change=[&](std::string const& k,int diff){
                if(!diff)return;
                events.push_front({k,diff,int(std::chrono::duration_cast<std::chrono::seconds>(now-start).count())});
                if(events.size()>32)events.pop_back();
            };
            for(auto const& [k,n]:values){
                auto it=counts.find(k);change(k,n-(it==counts.end()?0:it->second));
            }
            for(auto const& [k,n]:counts)if(!values.contains(k))change(k,-n);
        }else initial=total;
        counts=std::move(values);last=now;ready=true;partial=incomplete;next=now+std::chrono::seconds(1);
    }
#ifndef PEEK_CENSUS_TEST
    void draw(MinecraftUIRenderContext& ui,Player& player,Layout const& l,float w,float h,T now){
        if(!active)return;
        auto pos=player.getPosition();
        if(dim!=int(player.getDimensionId()) || !l.enabled || (!linked && !l.census.key)){*this={};return;}
        if(selecting)return;
        bool redraw=options!=l.census || language!=l.language;
        language=l.language;
        if(options!=l.census){
            if(!boxed && (options.radius!=l.census.radius || options.vertical!=l.census.vertical))baseline(l.census,now);
            else{
                if(options.excluded!=l.census.excluded || options.other!=l.census.other){
                    // Refresh the visible subset immediately. Don't invent mass exits.
                    events.clear();counts.clear();ready=false;next={};page=0;
                }
                if(options.changes!=l.census.changes)events.clear();
                options=l.census;
            }
        }
        auto tr=[&](char const* s){return loc::text(s,l.language);};
        if(now>=next){
            distant=std::abs(pos.x-x-.5)>48 || std::abs(pos.z-z-.5)>48 || std::abs(pos.y-y-.5)>48;
            bool clipped=false;
            if(boxed){
                auto beyond=[](double p,int a,int b){return p<a-48 || p>b+49;};
                distant=beyond(pos.x,lo.x,hi.x)||beyond(pos.y,lo.y,hi.y)||beyond(pos.z,lo.z,hi.z);
                auto edge=[](double p,int a,int b){return p-a>48 || b+1-p>48;};
                clipped=edge(pos.x,lo.x,hi.x)||edge(pos.y,lo.y,hi.y)||edge(pos.z,lo.z,hi.z);
            }
            Counts snapshot;int visited=0;
            if(!distant)for(auto* a:player.getLevel().getRuntimeActorList()){
                if(++visited>4096)break;
                if(!a || a->mRemoved || !a->hasRuntimeID() || !a->isInWorld() || a->isPlayer() ||
                   !a->hasType(ActorType::Mob) || !a->isAlive() || a->isInvisible() || int(a->getDimensionId())!=dim)continue;
                auto at=a->getPosition();
                if(!inside(at.x,at.y,at.z))continue;
                uint64_t uid=a->hasUniqueID()?uint64_t(a->getOrCreateUniqueID().rawID):0;
                count(snapshot,a->getTypeName(),uid?uid:uint64_t(a->getRuntimeID().rawID),uid!=0);
            }
            record(std::move(snapshot),now,distant || clipped || visited>4096);
            // Short visits are easier to catch in small, loaded scenes. Bound work in farms.
            if(!partial && visited<=1024)next=now+std::chrono::milliseconds(visited<=256?250:500);
            redraw=true;
        }
        int reveal=-1;
        if(redraw){
            auto name=[&](std::string const& k){
                auto i=types::lookup(k);return i<types::count?loc::text(types::all[i].label,l.language):k;
            };
            lines.clear();
            auto addSpecies=[&](std::string const& k,int past,int current){
                if(!newSpecies.empty() && newSpecies==k)reveal=int(lines.size());
                lines.push_back({name(k),std::to_string(past),distant?"–":std::to_string(current),rate(k)});
            };
            for(auto const& [k,n]:arrivals)if(visible(k)){
                auto it=counts.find(k);
                addSpecies(k,n,it==counts.end()?0:it->second);
            }
            for(auto const& [k,n]:counts)if(!arrivals.contains(k))addSpecies(k,0,n);
            title=tr("生物检测")+"  ·  "+tr(boxed?"两点框选":"站位中心");
            if(partial)title+="  ·  "+tr(distant?"统计暂停":"局部");
            pastTitle=tr("累计来过")+"  "+std::to_string(visitors())+(capped?"+":"");
            presentTitle=tr("当前在场")+"  "+(distant?"–":std::to_string(total));
            recent=(boxed?std::string{}:tr("中心格")+"  ")+std::to_string(boxed?lo.x:x)+" "+std::to_string(boxed?lo.y:y)+" "+
                   std::to_string(boxed?lo.z:z)+"  ·  "+dimensions();
            for(int i=0;i<4;++i)headings[i]=options.heading(i,l.language);
            noticeCount=0;
            for(auto const& event:events){
                notices[noticeCount++]=std::to_string(event.seconds)+"s  "+name(event.species)+"  "+sign(event.delta);
                if(noticeCount==int(notices.size()))break;
            }
        }
        if(w<120 || h<68)return;
        constexpr auto step=CensusOptions::lineHeight;
        bool coordinates=h>=CensusOptions::headerHeight+step+8;
        float header=CensusOptions::headerHeight-(coordinates?0:step);
        int space=std::max(1,int((h-8-header)/step));
        int per=std::clamp(options.rows,1,space);
        int pages=std::max(1,(int(lines.size())+per-1)/per);
        if(reveal>=0){page=reveal/per;newSpecies.clear();turn=now+std::chrono::seconds(5);}
        else if(now>=turn){++page;turn=now+std::chrono::seconds(5);}
        page%=pages;
        int first=page*per,n=std::min(per,int(lines.size())-first);
        int notes=std::min(noticeCount,space-n);
        float width=std::min(CensusOptions::panelWidth,w-8),height=header+step*(n+notes);
        float left=4+(w-width-8)*options.x/100.f,top=4+(h-height-8)*options.y/100.f;
        panelStyle::draw<mce::Color>(ui,left,top,width,height,panelStyle::mobs);
        ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
        float span=width-8;
        auto cell=[&](float offset,float length,std::string const& text,unsigned rgb,bool center=false){
            auto align=center?ui::TextAlignment::Center:ui::TextAlignment::Left;
            TextMeasureData style{std::min(1.f,length/std::max(1.f,loc::width(text))),0.f,false,false,true,align};
            CaretMeasureData caret{-1,false};
            ui.drawDebugText({left+4+offset,left+4+offset+length,top+2,top+15},std::string(text),mce::Color(rgb),1.f,align,style,caret);
        };
        if(pages>1)cell(0,span,title+"   "+std::to_string(page+1)+"/"+std::to_string(pages),panelStyle::ink);
        else cell(0,span,title,panelStyle::ink);
        if(coordinates){top+=step;cell(0,span,recent,panelStyle::muted);}
        top+=13;
        cell(0,span*.5f-2,pastTitle,panelStyle::ochre,true);
        cell(span*.5f+2,span*.5f-2,presentTitle,panelStyle::green,true);
        auto field=[&](int i,std::string const& text){
            auto v=CensusOptions::column;
            cell(v[i]*span+1,(v[i+1]-v[i])*span-2,text,CensusOptions::ink[i],true);
        };
        top+=step;
        for(int j=0;j<4;++j)field(j,headings[j]);
        for(int i=0;i<n;++i){
            top+=step;
            auto const& line=lines[first+i];
            field(0,line.past);field(1,line.name);field(2,line.speed);field(3,line.present);
        }
        for(int i=0;i<notes;++i){top+=step;cell(0,span,notices[i],panelStyle::ochre,true);}
        ui.flushText(0,std::nullopt);
    }
#endif
};
}

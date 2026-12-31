#pragma once
#include "ToolOptions.h"
#include "Localize.h"
#include <algorithm>
#include <array>
#include <functional>
#include <unordered_map>
#include <vector>

// Called on the gameplay HUD, before the first crosshair-target early return.
// Only runtime IDs, visibility and value snapshots survive a frame.
namespace peek::camera {
class MobBars {
    using Time=Clock::time_point;
    using Tools=extra::Tools;
    struct Entry {
        Vec3 eye{},head{},lastPosition{};
        float height=0;
        Time recheck{};
        bool named=false,visible=false,torsoFirst=false;
        uint64_t drawn=0;
        unsigned seen=0;
        size_t kind=types::count;
        bool special=false;
        Health previous{};
        Time hurt{},nextHealth{};
        float trail=0;
        std::string caption;
        loc::Lang language{};
        int captionFlags=-1;
        Health printed{};
        float width=0;
    };
    struct Candidate {uint64_t id;float range2;};
    struct Area {
        float x,y,unit,margin,labelHeight;
        bool overlaps(Area other,float gap)const{
            return x-margin<other.x+32*other.unit+other.margin+gap && other.x-other.margin<x+32*unit+margin+gap &&
                   y-labelHeight<other.y+5*other.unit+gap && other.y-other.labelHeight<y+5*unit+gap;
        }
    };
    struct Projected {Entry* body;Vec3 head;float torsoY;Area area;Health hp;size_t rank;};
    std::unordered_map<uint64_t,Entry> bodies;
    std::vector<Candidate> order;
    unsigned epoch=0,world=0;
    bool lastThrough=false;
    uint64_t serial=0;
    int dimension=0,lastRadius=0,lastGroups=-1;
    Vec3 lastEye{};
    Time nextScan{};
    size_t cursor=0,retryCursor=0;

    static bool living(Actor const& a,int dim){
        return !a.mRemoved && a.hasRuntimeID() && a.isInWorld() && !a.isPlayer() &&
               a.hasType(ActorType::Mob) && int(a.getDimensionId())==dim && a.isAlive() &&
               !a.isInvisible();
    }
    static int group(std::string_view id,size_t kind){
        if(id=="ender_dragon" || id=="wither" || id=="warden" || id=="elder_guardian")return Tools::Special;
        if(village::villager(id) || id=="wandering_trader")return Tools::Villagers;
        return kind<types::count && types::all[kind].group==types::Hostile ? Tools::Monster:Tools::Other;
    }
    void scan(LocalPlayer& player,Time now,Vec3 eye,int radius,int groups){
        ++epoch;
        order.clear();
        lastEye=eye;lastRadius=radius;lastGroups=groups;
        // A small margin covers motion between scans. Apply the exact
        // distance again to the interpolated head before projecting it.
        float outer=float(radius+5);
        for(auto* a:player.getLevel().getRuntimeActorList()){
            if(!a || a==&player || !living(*a,dimension))continue;
            auto pos=a->getPosition();
            float d=squared(eye,pos);
            if(!(d<=outer*outer))continue;
            auto species=types::key(a->getTypeName(),true);
            if(species=="armor_stand")continue;
            auto kind=types::lookup(species);
            auto category=group(species,kind);
            if(!(groups&category))continue;
            auto key=a->getRuntimeID().rawID;
            auto& b=bodies[key];
            if(b.seen==epoch)continue;
            if(b.kind!=kind)b={};
            b.kind=kind;b.special=category==Tools::Special;
            b.seen=epoch;
            b.lastPosition=pos;
            b.named=!a->getNameTag().empty();
            order.push_back({key,d});
        }
        std::sort(order.begin(),order.end(),[](Candidate a,Candidate b){
            return a.range2==b.range2?a.id<b.id:a.range2<b.range2;
        });
        std::erase_if(bodies,[this](auto const& x){return x.second.seen!=epoch;});
        if(cursor>=order.size())cursor=0;
        nextScan=now+std::chrono::milliseconds(125);
    }
    static float squared(Vec3 const& a,Vec3 const& b){
        float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
        return x*x+y*y+z*z;
    }
    static bool clearPath(BlockSource& region,LocalPlayer& player,Vec3 eye,Vec3 head){
        // Clip from the actual camera, including third person and detached views.
        float range=std::sqrt(squared(eye,head));
        if(!(range>.05f && range<1024.f))return false;
        // Bedrock calls shouldCheckBlock when a ray reaches a candidate block.
        // An empty std::function throws before the rest of the HUD can render.
        // Accept every candidate and leave occlusion to the camera shape test.
        static const std::function<bool(BlockSource const&,Block const&,bool)> checkBlock =
            [](BlockSource const&,Block const&,bool){return true;};
        auto hit=region.clip(eye,head,false,ShapeType::CollisionForCamera,int(range*2)+4,
                             false,false,&player,checkBlock,false);
        return hit.mType!=HitResultType::Tile;
    }
    static void paint(VillageCanvas& c,Projected const& p,Tools const& t,Time now,float opacity){
        auto [left,y,unit,margin,labelHeight]=p.area;
        auto& b=*p.body;
        float fraction=p.hp.fraction();
        float life=std::clamp(std::round(30.f*unit*fraction/c.pixel)*c.pixel,c.pixel,30.f*unit);
        auto box=[&](float l,float t,float w,float h,unsigned color){
            c.ui.fillRectangle(RectangleArea{l,l+w,t,t+h},mce::Color(color),opacity);
        };
        box(left,y,32*unit,5*unit,0x241b20);
        if(life<30*unit)box(left+unit,y+unit,30*unit,3*unit,0x583940);
        if(t.barFeatures&Tools::Damage){
            // A trailing segment marks a real loss. Never animate a newly
            // visible actor or an attribute change as if it had just been hit.
            if(p.hp.maximum!=b.previous.maximum || p.hp.current>b.previous.current)b.trail=0;
            else if(p.hp.current<b.previous.current){b.trail=b.previous.fraction();b.hurt=now;}
            float elapsed=std::chrono::duration<float>(now-b.hurt).count();
            float extra=(b.trail*30*unit-life)*std::clamp((.38f-elapsed)/.28f,0.f,1.f);
            if(extra>=c.pixel)box(left+unit+life,y+unit,extra,3*unit,0xffdf9a);
        }
        b.previous=p.hp;
        int hue=t.tint(fraction);
        box(left+unit,y+unit,life,3*unit,t.barColors[hue]);
        box(left+unit,y+unit,life,unit,t.barShine[hue]);
    }
    static bool label(VillageCanvas& c,Projected const& p,int flags,loc::Lang lang,float opacity){
        auto& b=*p.body;
        if(b.captionFlags!=flags || b.language!=lang || ((flags&Tools::Numbers) && b.printed!=p.hp)){
            b.caption.clear();
            if((flags&Tools::Species) && b.kind<types::count)b.caption=loc::text(types::all[b.kind].label,lang);
            if(flags&Tools::Numbers){
                if(!b.caption.empty())b.caption+=" ";
                b.caption+=std::to_string(p.hp.current)+"/"+std::to_string(p.hp.maximum);
            }
            b.width=loc::width(b.caption);
            b.captionFlags=flags;b.language=lang;b.printed=p.hp;
        }
        if(b.caption.empty())return false;
        auto [left,y,unit,margin,height]=p.area;
        float width=32*unit+2*margin;
        float scale=std::min(height/12.f,width/std::max(1.f,b.width));
        auto align=ui::TextAlignment::Center;
        TextMeasureData style{scale,0.f,true,false,true,align};
        CaretMeasureData caret{-1,false};
        c.ui.drawDebugText({left-margin,left-margin+width,y-12*scale,y},std::string(b.caption),
                           mce::Color(0xffffffu),opacity,align,style,caret);
        return true;
    }
public:
    // HUD rectangles use GUI points in left, right, top, bottom order.
    struct Cards {std::array<float,4> roster,info,diagnostics,lockTitle,survey,hsa,preview;};
    void reset(){
        if(barTracking.load(std::memory_order_relaxed))barTracking=false;
        if(!bodies.empty()){bodies.clear();order.clear();}
        cursor=retryCursor=0;nextScan={};
    }
    bool shown(uint64_t id)const{
        auto it=bodies.find(id);
        return it!=bodies.end() && it->second.drawn==serial;
    }
    void draw(MinecraftUIRenderContext& ui,LocalPlayer& player,Sight const& sight,
              float w,float h,float pixel,Time now,unsigned generation,extra::Tools const& tools,
              loc::Lang lang=loc::Lang::Chinese,Cards cards={}){
        ++serial; // no walk through the full map to clear last frame's flags
        bool through=OverlaySight::through(OverlayKind::Health);
        if(generation!=world || sight.dim!=dimension || through!=lastThrough){
            lastThrough=through;
            reset();world=generation;dimension=sight.dim;
        }
        if(!barTracking.load(std::memory_order_relaxed)){
            reset();barTracking=true;return;
        }
        Rendered shot;
        {std::lock_guard guard(frameMutex);shot=frame;}
        if(!(w>32 && h>32 && shot.owner==&ui.mClient &&
             now-shot.when<std::chrono::milliseconds(200) && distance(shot.eye,sight.eye)<12. &&
             std::abs(length(shot.forward)-1)<.001 && std::abs(length(shot.right)-1)<.02 &&
             std::abs(length(shot.up)-1)<.02 && shot.zoom>.1f && shot.zoom<20.f)){
            return;
        }
        auto c=VillageCanvas::create(ui,sight,w,h,pixel,shot);
        int radius=std::clamp(tools.barRange,8,64);
        int limit=std::clamp(tools.barLimit,4,128);
        float size=std::clamp(tools.barScale,50,200)*.01f;
        if(!tools.barGroups){if(!order.empty()){order.clear();bodies.clear();nextScan={};}return;}
        int captions=tools.barFeatures&(Tools::Numbers|Tools::Species);
        if(now>=nextScan || radius!=lastRadius || lastGroups!=tools.barGroups || squared(lastEye,c.eye)>16.f)
            scan(player,now,c.eye,radius,tools.barGroups);
        auto& level=player.getLevel();
        auto& region=player.getDimensionBlockSource();
        // Reserve a screen location only after projecting a real entity. The
        // targeted mob wins collisions, then nearer ones in stable ID order.
        // No raw actor pointer survives this pass.
        std::array<Projected,128> pending;
        int count=0,probes=10,secondChances=2;
        auto probe=[&](Projected const& p,int reserve=0){
            auto& b=*p.body;
            if(through || now<b.recheck || probes<=reserve)return false;
            b.eye=c.eye;b.head=p.head;
            // A lintel or a low ceiling can cover the head while the body is
            // plainly visible. Keep the successful sample first next time.
            auto sample=[&]{
                Vec3 point=p.head;
                if(b.torsoFirst)point.y=p.torsoY;
                --probes;
                return clearPath(region,player,c.eye,point);
            };
            b.visible=sample();
            if(!b.visible && p.head.y-p.torsoY>.04f){
                b.torsoFirst=!b.torsoFirst;
                // Leave at least eight first probes for crowded scenes.
                if(probes>reserve && secondChances>0){
                    --secondChances;
                    b.visible=sample();
                }
            }
            b.recheck=now+std::chrono::milliseconds(100);
            return true;
        };
        auto focus=sight.direct && entityTarget(*sight.direct)?runtimeId(*sight.direct):uint64_t{};
        if(focus && !bodies.contains(focus))focus=0;
        // Keep the nearer bar fixed. Allow a small horizontal correction
        // for a grazing overlap without stacking bars over unrelated mobs.
        bool panels=tools.barAvoid && (cards.survey[1]>0 || cards.hsa[1]>0 || cards.lockTitle[1]>0 || cards.preview[1]>0);
        auto clearOfHud=[&](Area const& a){
            auto hits=[&](auto const& box){
                return box[1]>box[0] && a.x-a.margin<box[1] && a.x+32*a.unit+a.margin>box[0] &&
                       a.y-a.labelHeight<box[3] && a.y+5*a.unit>box[2];
            };
            return !hits(cards.roster) && !hits(cards.info) && !hits(cards.diagnostics) &&
                   (!panels || (!hits(cards.lockTitle) && !hits(cards.survey) && !hits(cards.hsa) && !hits(cards.preview)));
        };
        auto fit=[&](Area& area){
            if(!tools.barAvoid)return true;
            if(!clearOfHud(area))return false;
            for(int i=0;i<count;++i){
                auto const& other=pending[i].area;
                if(!area.overlaps(other,c.pixel))continue;
                float gap=area.margin+other.margin+c.pixel;
                float left=other.x-32*area.unit-gap,right=other.x+32*other.unit+gap;
                float edge=area.x-left<right-area.x?std::floor(left/c.pixel):std::ceil(right/c.pixel);
                float x=edge*c.pixel;
                if(std::abs(x-area.x)>4*area.unit || x<area.margin || x+32*area.unit+area.margin>w)return false;
                area.x=x;
                return clearOfHud(area) && std::none_of(pending.begin(),pending.begin()+count,
                    [&](Projected const& p){return area.overlaps(p.area,c.pixel);});
            }
            return true;
        };
        auto project=[&](Vec3 relative,Entry const& b,Area& area){
            float depth=VillageStroke::dot(relative,c.mesh.forward);
            if(!(depth>.055f && VillageStroke::dot(relative,relative)<=radius*radius))return false;
            float proj=c.focal/depth;
            float x=w*.5f+VillageStroke::dot(relative,c.mesh.right)*proj;
            float top=h*.5f-VillageStroke::dot(relative,c.mesh.up)*proj;
            if(b.named)top-=std::clamp(.32f*proj,6.f,16.f);
            float scale=std::clamp(h/320.f,.65f,1.5f)*std::clamp(11.f/depth,.5f,1.f);
            float pixels=std::max(1.f,std::round(scale*size/c.pixel));
            // Enlarge the visible bar, not the unrounded estimate. At GUI
            // scale 1, for example, 1.65 and 2.475 both round to two pixels.
            if(b.special && (tools.barFeatures&Tools::LargeSpecial))pixels=std::round(pixels*1.5f);
            float unit=c.pixel*pixels;
            float text=captions?std::clamp(unit*.75f,.52f,1.25f):0.f;
            float margin=std::max(0.f,(text*((captions&Tools::Species)?100.f:40.f)-32*unit)*.5f);
            float y=c.pixel*std::floor((top-8.f*unit)/c.pixel);
            if(!(x>=0 && x<=w && w>32*unit+2*margin && top>=0 && top<=h))return false;
            // A visible head at the top of the screen still gets a label.
            y=std::max(y,c.pixel*std::ceil(12*text/c.pixel));
            if(y+5*unit>h)return false;
            area={std::clamp(c.pixel*std::round((x-16.f*unit)/c.pixel),margin,w-32.f*unit-margin),
                  y,unit,margin,12*text};
            return true;
        };
        for(size_t j=0;j<order.size()+bool(focus) && count<limit;++j){
            auto id=focus && !j?focus:order[j-bool(focus)].id;
            if(j && focus && id==focus)continue;
            if(!OverlaySight::health(id))continue;
            auto& b=bodies.find(id)->second;
            // Cull distant, off-screen bodies before touching the live actor.
            // The scan refreshes positions even if the camera has not moved.
            Vec3 approx{b.lastPosition.x-c.eye.x,b.lastPosition.y-c.eye.y,b.lastPosition.z-c.eye.z};
            if(approx.x*approx.x+approx.z*approx.z>(radius+1.5f)*(radius+1.5f))continue;
            float z=VillageStroke::dot(approx,c.mesh.forward);
            float pad=4.f;
            float extent=(std::max(z,0.f)+pad)/(2*c.focal);
            if(z < -pad || std::abs(VillageStroke::dot(approx,c.mesh.right)) > extent*w+pad ||
               std::abs(VillageStroke::dot(approx,c.mesh.up)) > extent*h+pad)continue;
            // A wall hit cannot paint until the next probe. Do not refetch
            // that mob or its bounding box on each intervening frame.
            if(!b.visible && now<b.recheck && squared(b.eye,c.eye)<=1.f && id!=focus)continue;
            if(tools.barInjuredOnly && id!=focus && now<b.nextHealth)continue;
            // If the previous position still projects into a reserved area,
            // skip the SDK entirely until the next scan refreshes position.
            Area area;
            if((count || panels) && tools.barAvoid && b.height>0 && id!=focus){
                approx.y+=b.height;
                if(project(approx,b,area) && !fit(area))continue;
            }
            auto* a=level.getRuntimeEntity(ActorRuntimeID{id},false);
            if(!a || !living(*a,dimension) || a->getRuntimeID().rawID!=id){
                b.visible=false;b.recheck={};continue;
            }
            // Use live health so healing and damage both take effect on the
            // next draw. A filtered target reserves neither a bar nor a ray.
            Health hp{a->getHealth(),a->getMaxHealth()};
            if(!hp.valid() || !hp.current)continue;
            if(tools.barInjuredOnly && hp.current==hp.maximum){
                // One simulation tick at most for healthy background actors in
                // a dense crowd. The focus and small scenes always sample live.
                if(order.size()>64)b.nextHealth=now+std::chrono::milliseconds(50);
                continue;
            }
            b.nextHealth={};
            auto const& bounds=a->getAABB();
            auto current=a->getPosition(),smooth=a->getInterpolatedPosition(c.alpha);
            b.lastPosition=current;
            b.height=bounds.max.y-current.y;
            Vec3 shift{smooth.x-current.x,smooth.y-current.y,smooth.z-current.z};
            if(!(VillageStroke::dot(shift,shift)<=4.f))shift=Vec3{0,0,0};
            Vec3 head{(bounds.min.x+bounds.max.x)*.5f+shift.x,bounds.max.y+shift.y,
                      (bounds.min.z+bounds.max.z)*.5f+shift.z};
            Vec3 relative{head.x-c.eye.x,head.y-c.eye.y,head.z-c.eye.z};
            if(!project(relative,b,area) || !fit(area))continue;
            float height=bounds.max.y-bounds.min.y;
            if(!(height>0 && std::isfinite(height)))continue;
            float torsoY=head.y-height*.45f;
            head.y-=std::clamp(height*.12f,.01f,.24f);
            if(squared(c.eye,b.eye)>1.f || squared(head,b.head)>1.f){
                b.visible=false;b.recheck={};
            }
            // Recheck the obscured state after a long gap, including when
            // returning from a menu or turning back toward an old target.
            if(now>b.recheck+std::chrono::milliseconds(400))b.visible=false;
            if(through)b.visible=true;
            Projected entry{&b,head,torsoY,area,hp,j};
            if(tools.barAvoid && !b.visible && b.recheck!=Time{}){
                // A known wall hit must not evict the visible bar behind
                // the same screen position on every retry. Spend at most
                // two of this frame's rays on these retries before packing.
                if(probes<=8 || (id!=focus && j<retryCursor) || !probe(entry,8))continue;
                retryCursor=j+1;
                if(!b.visible)continue;
            }
            pending[count++]=entry;
        }
        if(probes>8)retryCursor=0;
        // Rotate probes independently of paint order so the nearest bars
        // never flicker behind their neighbours when the probe budget wraps.
        if(count && focus && pending[0].body==&bodies.at(focus))probe(pending[0]);
        // Resume at the distance rank, not the compacted index. Entries
        // clipped on the last frame may be absent from this frame's queue.
        int start=0;
        while(start<count && pending[start].rank<cursor)++start;
        for(int j=0;j<count && probes;++j){
            auto const& candidate=pending[(start+j)%count];
            if(probe(candidate))cursor=candidate.rank+1;
        }
        float opacity=std::clamp(tools.barOpacity,10,100)*.01f;
        for(int i=0;i<count;++i){
            auto& p=pending[i];
            if(!p.body->visible)continue;
            if(p.body->drawn+1!=serial || !(tools.barFeatures&Tools::Damage)){
                p.body->previous={};p.body->trail=0;
            }
            paint(c,p,tools,now,opacity);
            c.marks|=4u;
            p.body->drawn=serial;
        }
        c.flush();
        if(captions){
            bool any=false;
            for(int i=0;i<count;++i)if(pending[i].body->visible)
                any|=label(c,pending[i],captions,lang,opacity);
            if(any)ui.flushText(0.f,std::nullopt);
        }
    }
};
} // namespace peek::camera

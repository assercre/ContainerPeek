#pragma once
#include "ExtraSignals.h"
#include "AreaLedger.h"
#include "HarvestOverlay.h"
#include "WireOverlay.h"
#include "ExtraNature.h"
#include "SignalLabels.h"

namespace peek::camera {
inline VillageCanvas focusCanvas(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel){
    Rendered shot;
    {std::lock_guard guard(frameMutex);shot=frame;}
    return VillageCanvas::create(ui,sight,w,h,pixel,shot);
}
// No inventory pointers, entities or client-side block actors survive the frame.
inline void targetBox(VillageCanvas& c,Target t,std::optional<Target> mate,Actor const* actor,
                      Layout const& l,unsigned tint){
    Vec3 lo{},hi{};
    auto relative=[&](Vec3 p){return Vec3{p.x-c.eye.x,p.y-c.eye.y,p.z-c.eye.z};};
    if(actor){
        if(actor->isInvisible())return;
        auto const& a=actor->getAABB();
        auto s=actor->getInterpolatedPosition(c.alpha),p=actor->getPosition();
        Vec3 delta=s-p;
        if(!VillageStroke::finite(delta) || VillageStroke::dot(delta,delta)>4.f)delta={0,0,0};
        lo=relative(a.min+delta);hi=relative(a.max+delta);
    }else{
        if(entityTarget(t))return;
        auto b=mate.value_or(t);
        lo=relative({float(std::min(t.x,b.x)),float(t.y),float(std::min(t.z,b.z))});
        hi=relative({float(std::max(t.x,b.x))+1,float(t.y)+1,float(std::max(t.z,b.z))+1});
    }
    auto kind=OverlayKind::Actor;
    if(actor){
        auto name=types::base(actor->getTypeName());
        if(village::villager(name))kind=OverlayKind::Villager;
        else if(name=="creaking")kind=OverlayKind::Creaking;
        if(kind!=OverlayKind::Actor && !l.village.residentBox)return;
    }
    bool visible=actor?OverlaySight::body(kind,c.eye,lo,hi):
        OverlaySight::point(OverlayKind::Block,c.eye,{t.x-c.eye.x+.5f,t.y-c.eye.y+.5f,t.z-c.eye.z+.5f},true);
    if(!visible && !actor && mate)
        visible=OverlaySight::point(OverlayKind::Block,c.eye,{mate->x-c.eye.x+.5f,mate->y-c.eye.y+.5f,mate->z-c.eye.z+.5f},true);
    if(!visible)return;
    Vec3 gap{.025f,.025f,.025f};
    c.mesh.box(lo-gap,hi+gap,linkWeight(l.villageWidth).frame);
    c.submit(tint,c.mesh.count);
    if(auto* pass=OverlaySight::current)pass->framed=t;
}
// A successful special action may request one normal preview. Never acquire
// on a later, unrelated aim, and never take ownership of a manual pin.
struct SpecialFocusLink {
    std::optional<Target> owner;
    bool resident=false;
    Clock::time_point until{};
    void request(Target t,bool person,Clock::time_point now){
        owner=t;resident=person;until=now+std::chrono::seconds(2);
    }
    bool active(int dim,auto const& special,auto const& roster)const{
        if(!owner || owner->dim!=dim)return false;
        if(!resident)return special.covers(*owner);
        if(roster.dim!=dim || !entityTarget(*owner))return false;
        for(size_t i=0;i<roster.count;++i)
            if(roster.entries[i].runtime==runtimeId(*owner))return true;
        return false;
    }
    bool matches(Target t,std::optional<Target> mate)const{
        return owner && (owner==t || owner==mate);
    }
    bool pending(Sight const& sight,auto const& special,Clock::time_point now)const{
        return owner && now<=until && sight.direct && (owner==sight.direct ||
            (!resident && special.covers(*sight.direct)));
    }
};
inline bool withinView(Sight const& sight,Target t){
    if(t.dim!=sight.dim)return false;
    if(sight.limit<=0)return true;
    auto gap=[](double eye,int block){return std::max(0.,std::abs(eye-(block+.5))-.5);};
    double dx=gap(sight.eye[0],t.x),dy=gap(sight.eye[1],t.y),dz=gap(sight.eye[2],t.z);
    return dx*dx+dy*dy+dz*dz<=maxViewDistance*maxViewDistance;
}
// Only the two survey shortcuts can start a selection or set a corner.
// Its lifetime is independent of the current preview, special lock and villager.
struct SurveySelection {
    std::optional<Target> target,firstCorner,opposite;
    std::string type;
    int shown=0;
    area::Query volume(Layout const& l)const{
        return {0,target.value_or(Target{}),opposite?0:l.focus.areaSmall?2:4,shown,opposite,type=="@feet"};
    }
    void validate(Sight const& sight,BlockSource& region,Layout const& l){
        if(firstCorner && (!l.focus.areaCorners || !withinView(sight,*firstCorner))){*this={};return;}
        if(!target && !firstCorner)return;
        shown&=(l.itemStatsKey?1:0)|(l.mobStatsKey?2:0);
        if(!shown || (opposite && !l.focus.areaCorners)){*this={};return;}
        if(!target)return;
        auto t=*target;
        BlockPos pos{t.x,t.y,t.z};
        if(!withinView(sight,t) || !extra::natural::inRange(region,pos) ||
           (type!="@feet" && types::key(region.getBlock(pos).getTypeName())!=types::key(type)))*this={};
    }
    bool press(int bit,Sight const& sight,BlockSource& region,Layout const& l,Target feet,auto notify){
        auto say=[&](char const* key){notify(loc::text(key,l.language));};
        if(target){
            shown^=bit;
            if(!shown){*this={};say("已取消目标");}
            return false;
        }
        if(!sight.direct){
            if(firstCorner){*this={};say("已取消目标");return false;}
            target=feet;type="@feet";
        }else{
            auto t=*sight.direct;
            if(entityTarget(t) || t.dim!=sight.dim){say("请对准方块或对空");return false;}
            BlockPos pos{t.x,t.y,t.z};
            if(!extra::natural::inRange(region,pos))return false;
            auto const& block=region.getBlock(pos);
            if(block.isAir())return false;
            if(l.focus.areaCorners){
                if(!firstCorner || shown!=bit){
                    firstCorner=t;shown=bit;say("选择第二点");return false;
                }
                if(!area::Query::fits(*firstCorner,t)){say("超出 9×5×9，请重选第二点");return false;}
                opposite=firstCorner;firstCorner.reset();
            }
            target=t;type=block.getTypeName();
        }
        shown=bit;say("范围统计");return true;
    }
};
struct SpecialFocus {
    std::optional<Target> target,mate;
    std::string type;
    int64_t identity{};
    ExtraData route,branch;
    wire::Guide circuit;
    extra::natural::Survey field;
    std::array<uint8_t,81> cropFrames{};
    int layer{},radius{};
    std::array<std::string,5> labels{};
    Clock::time_point next{};
    bool covers(Target t)const{return target==t || mate==t;}
    static Actor* live(Level& level,Target t){
        auto* a=level.getRuntimeEntity(ActorRuntimeID{runtimeId(t)},false);
        if(!a || !a->isInWorld() || !a->isAlive() || a->isInvisible() || !a->hasUniqueID() ||
           a->getRuntimeID().rawID!=runtimeId(t) || int(a->getDimensionId())!=t.dim)return nullptr;
        return a;
    }
    void toggle(Sight const& sight,Level& level,BlockSource& region,Layout const& l,auto notify){
        auto say=[&](char const* key){notify(loc::text(key,l.language));};
        if(!sight.direct){*this={};say("已取消目标");return;}
        Target t=*sight.direct;
        if(t.dim!=sight.dim)return;
        if(covers(t)){*this={};say("已取消固定");return;}
        SpecialFocus replacement;
        replacement.target=t;
        if(entityTarget(t)){
            auto* a=live(level,t);
            if(!a || !l.filters.allows(types::actorDisplayId(*a),true) ||
               village::villager(types::base(a->getTypeName()))){say("请对准预览对象");return;}
            replacement.identity=a->getOrCreateUniqueID().rawID;
            replacement.type=types::actorDisplayId(*a);
        }else{
            BlockPos pos{t.x,t.y,t.z};
            if(!extra::natural::inRange(region,pos))return;
            auto const& b=region.getBlock(pos);
            auto name=b.getTypeName();
            if(name.ends_with("chest"))replacement.mate=chestMate(region,t);
            if(b.isAir() || !l.filters.allows(name,false,replacement.mate.has_value())){say("请对准预览对象");return;}
            replacement.type=name;
        }
        *this=std::move(replacement);say("已特殊锁定");
    }
    void scan(BlockSource& region,Layout const& l){
        auto t=*target;
        auto name=types::base(type);
        route={};branch={};circuit={};radius=0;field={};
        auto index=types::index(type,entityTarget(t),mate.has_value());
        labels[0]=loc::text("特殊锁定",l.language)+" · "+loc::text(types::all[index].label,l.language);
        if(entityTarget(t))return;
        BlockPos pos{t.x,t.y,t.z};
        if(wire::classify(name)>=wire::Dust && l.focus.locked && l.overlays.get(OverlayKind::Dust,1)){
            using namespace extra::circuitry;
            circuit.trace({t.x,t.y,t.z},[&](wire::Pos p)->wire::Part{
                BlockPos at{p.x,p.y,p.z};
                if(!loaded(region,at))return {};
                auto const& b=region.getBlock(at);
                if(b.isAir())return {wire::Space};
                auto id=types::base(b.getTypeName());
                auto kind=wire::classify(id);
                if(kind==wire::Support)return {kind};
                if(kind==wire::Dust){
                    int v=prop(b,"redstone_signal");
                    return {kind,v>=0 && v<=15?v:-1};
                }
                // Bedrock cardinal_direction points toward the input. Only
                // use a replicated horizontal state for the output port.
                int facing=hopperFacing(b);
                int value=prop(b,kind==wire::Repeat?"repeater_delay":"output_subtract_bit");
                return {kind,id.starts_with("powered_")?15:id.starts_with("unpowered_")?0:-1,
                        facing>=2 && facing<=5?(facing^1):-1,value};
            });
            labels[0]=loc::text("红石路线",l.language)+" · "+std::to_string(circuit.nodes.size())+loc::text("格",l.language);
            if(circuit.forks)labels[0]+=" · "+loc::text("分叉",l.language)+" "+std::to_string(circuit.forks);
            if(circuit.repeaters)labels[0]+=" · "+loc::text("中继器",l.language)+" "+std::to_string(circuit.repeaters);
            if(circuit.partial)labels[0]+=" · "+loc::text("局部",l.language);
            return;
        }
        if(name=="hopper" && l.focus.flow){
            using namespace extra::circuitry;
            // Trace outlet and downward intake geometry. Never inspect remote inventories here.
            path(pos,route,[&](BlockPos p)->Hop{
                if(!loaded(region,p))return {};
                auto const& block=region.getBlock(p);
                auto id=types::base(block.getTypeName());
                if(id=="hopper")return {Hop::Hopper,hopperFacing(block),prop(block,"toggle_bit")==1};
                auto i=types::lookup(types::key(id));
                bool receiver=i<types::count && id!="ender_chest" &&
                    (types::all[i].group==types::Storage || types::key(id)=="furnace" ||
                     types::key(id)=="smoker" || types::key(id)=="blast_furnace" || id=="brewing_stand" ||
                     id=="dispenser" || id=="dropper" || id=="crafter" || id=="composter" || id=="jukebox");
                return {receiver?Hop::Container:Hop::Blocked,-1,false,receiver && (types::key(id)=="chest" || id=="barrel")};
            },&branch);
            if(!branch.marks.empty()){
                labels[0]+=" · "+loc::text("A 下抽优先 · B 直行备选",l.language);
                return;
            }
            if(!route.lines.empty())labels[0]+=" · "+extra::translateSignals(route.lines.front().text,l.language);
            return;
        }
        if(!l.focus.harvest || !(name=="farmland" || extra::natural::crop(name)))return;
        radius=l.tools.farmRange?2:4;
        layer=t.y+(name=="farmland");
        if(name.starts_with("pitcher_") && extra::natural::value(region.getBlock(pos),"upper_block_bit")==1)--layer;
        SurveyChunks chunks(t.x,t.z,radius,[&](int x,int z){return extra::natural::inRange(region,{x,layer,z});});
        field.partial=chunks.partial;
        for(int x=-radius;x<=radius;++x)for(int z=-radius;z<=radius;++z){
            BlockPos q{t.x+x,layer,t.z+z};
            if(!chunks.loaded(q.x,q.z))continue;
            auto const& b=region.getBlock(q);
            auto id=types::base(b.getTypeName());
            if(!extra::natural::crop(id) || !l.filters.allows(id) ||
               (l.focus.sameCrop && name!="farmland" && types::key(id)!=types::key(name)) ||
               (id.starts_with("pitcher_") && extra::natural::value(b,"upper_block_bit")==1))continue;
            auto stage=plantStatus(id,[&](std::string_view k){return extra::natural::value(b,k);});
            if(stage){
                int before=field.ready;
                field.plant(x,z,stage->level,stage->a);
                if(field.ready>before)cropFrames[before]=uint8_t(Preferences::cropFrame(id));
            }
        }
        labels[0]+=radius==2?" · 5×5 ":" · 9×9 ";
        labels[0]+=loc::text("成熟",l.language)+" "+std::to_string(field.ready)+"/"+std::to_string(field.total);
        if(field.partial)labels[0]+=" · "+loc::text("局部",l.language);
    }
    void draw(MinecraftUIRenderContext& ui,Sight const& sight,float w,float h,float pixel,Level& level,
              BlockSource& region,Layout const& l,Clock::time_point now){
        if(!target)return;
        auto t=*target;
        if(t.dim!=sight.dim || !l.focus.special || !l.filters.allows(type,entityTarget(t),mate.has_value())){
            *this={};return;
        }
        Actor* actor=nullptr;
        if(entityTarget(t)){
            actor=live(level,t);
            if(!actor || actor->getOrCreateUniqueID().rawID!=identity || types::actorDisplayId(*actor)!=type){
                *this={};return;
            }
        }else{
            BlockPos pos{t.x,t.y,t.z};
            // A cached chunk can survive a long teleport. Release the old
            // block before reading it or reserving the HSA title row.
            if(!withinView(sight,t) || !extra::natural::inRange(region,pos) ||
               types::key(region.getBlock(pos).getTypeName())!=types::key(type) ||
               (type.ends_with("chest") && chestMate(region,t)!=mate)){*this={};return;}
        }
        if(now>=next){
            scan(region,l);
            next=now+std::chrono::milliseconds(circuit.nodes.empty()?400:150);
        }
        if(!l.focus.locked || !(w>0 && h>0))return;
        auto c=focusCanvas(ui,sight,w,h,pixel);
        if(!circuit.nodes.empty()){
            VillageBatch batch(ui,std::max(VillageBatch::capacity,WireOverlay::reserve(circuit)));
            if(batch.usable())c.batch=&batch;
            WireOverlay{}.draw(c,circuit,l);
            return;
        }
        VillageBatch batch(ui,std::max(VillageBatch::capacity,144u*(2+2*unsigned(route.marks.size()+branch.marks.size()))+HarvestOverlay::verticesPerPlant*unsigned(field.ready)));
        if(batch.usable())c.batch=&batch;
        if(!route.marks.empty()){
            paintRoute(c,route,extra::bit(19),l.villageWidth,&l);
            if(!branch.marks.empty())paintRoute(c,branch,extra::bit(19),l.villageWidth,&l,true);
            return;
        }
        if(radius){
            float x=t.x-c.eye.x+.5f,y=layer-c.eye.y,z=t.z-c.eye.z+.5f;
            HarvestOverlay harvest(c);
            harvest.boundary({x,y,z},radius,l.frameColor(Preferences::FarmFrame),linkWeight(l.villageWidth).frame);
            for(int i=0;i<field.ready;++i){
                auto p=field.mature[i];
                harvest.plant({x+p.x,y+.5f,z+p.z},l.frameColor(cropFrames[i]));
            }
            harvest.draw();
        }else if(!actor && (village::bed(types::base(type)) || village::work(types::base(type)) ||
                           types::base(type)=="creaking_heart")){
            // Share one resolved frame with any later village/heart link in this pass.
            auto kind=types::base(type)=="creaking_heart"?OverlayKind::Heart:
                      village::bed(types::base(type))?OverlayKind::Bed:OverlayKind::Job;
            BlockPos at{t.x,t.y,t.z};
            Block const* b=&region.getBlock(at);
            if(kind==OverlayKind::Bed){
                auto head=village::resolveBed(region,at,b);
                if(head)at=*head;
                else b=&region.getBlock(at);
            }
            auto box=siteOutline(region,at,*b,kind==OverlayKind::Bed,c.eye);
            if(OverlaySight::point(kind,c.eye,OverlaySight::middle(box.min,box.max),true)){
                c.mesh.box(box.min,box.max,linkWeight(l.villageWidth).frame);
                c.submit(kind==OverlayKind::Heart?l.heartColor:kind==OverlayKind::Bed?l.villageColor:l.jobColor,c.mesh.count);
                if(auto* pass=OverlaySight::current)pass->framed=Target{t.dim,at.x,at.y,at.z};
            }
        }else targetBox(c,t,mate,actor,l,actor && types::base(type)=="creaking"?l.creakingColor:l.frameColor(Preferences::SpecialFrame));
        c.flush();
    }
};
}

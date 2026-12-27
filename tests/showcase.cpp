#include "../src/Presentation.h"
#include <iostream>
#include <iomanip>
#include <cassert>
using namespace peek;

namespace {
// Examples for the offline diagram. The HUD asks the engine at runtime.
struct Instrument { const char* base; unsigned color; };
constexpr Instrument sound[]={
    {"泥土",0x95664c},{"石头",0x8f959c},{"沙子",0xe8d485},{"玻璃",0xb9e5ea},
    {"橡木木板",0xc99152},{"黏土",0x95a4c2},{"金块",0xffc62e},{"白色羊毛",0xf9f6ed},
    {"浮冰",0x70adde},{"骨块",0xebe2ca},{"铁块",0xd7dbe0},{"灵魂沙",0x795246},
    {"南瓜",0xf4811e},{"绿宝石块",0x25dd8e},{"干草捆",0xd8b232},{"荧石",0xffc968},
    {"铜块",0xe88446},{"斑驳的铜块",0xc18a58},{"锈蚀的铜块",0x59aa88},{"氧化的铜块",0x33978e}
};
void color(unsigned c){std::cout<<"#"<<std::hex<<std::setfill('0')<<std::setw(6)<<c<<std::dec;}
void fill(float x,float y,float w,float h,unsigned c){
    std::cout<<"<rect x='"<<x<<"' y='"<<y<<"' width='"<<w<<"' height='"<<h<<"' fill='";
    color(c);std::cout<<"'/>";
}
// Small, original isometric material swatches in place of game assets.
void cube(float x,float y,unsigned c){
    auto shade=[&](unsigned factor){
        unsigned result=0;
        for(unsigned shift:{16,8,0})result|=((((c>>shift)&255)*factor)/100)<<shift;
        return result;
    };
    auto face=[&](char const* d,unsigned pct){
        std::cout<<"<path d='"<<d<<"' fill='";color(shade(pct));std::cout<<"'/>";
    };
    std::cout<<"<g transform='translate("<<x<<" "<<y<<")'>";
    face("M1 4L8 1L15 4L8 7Z",100);face("M1 4L8 7V15L1 12Z",83);face("M8 7L15 4V12L8 15Z",61);
    std::cout<<"</g>";
}
void sample(std::string type,BlockInfo info,std::string caption,std::string_view name,unsigned tint) {
    Layout l;l.scale=1.f;
    bool ready=type=="age4",cooling=type=="age5";
    auto g=infoPanel(info,300,200,l);
    g.x=g.y=0;
    std::cout<<"<template data-key='"<<type<<"'><svg role='img' aria-label='"<<name<<"' viewBox='0 0 "<<g.w<<" "<<g.h<<"'>";
    auto label=[&](float x,float y,float w,float h,std::string_view line,unsigned c){
        auto extra=info.note() && line==noteLabel(info.level)?" class='pitch'":info.animal() && line==caption?" class='age'":"";
        std::cout<<"<text"<<extra<<(info.animal() && !info.level && line==caption?" font-weight='bold'":"")<<" x='"<<x<<"' y='"<<y+h*.76<<"' font-size='8.6' fill='";
        color(c);std::cout<<"'>"<<line<<"</text>";
    };
    fill(0,0,g.w,g.h,0x141414);fill(1,1,g.w-2,g.h-2,0x636363);fill(1,1,g.w-4,g.h-4,0xf7f7f7);fill(3,3,g.w-6,g.h-6,mix(0xc6c6c6,tint,25));
    drawInset(fill,4,g.head+2,g.w-8,g.h-g.head-6,1,tint);
    if(info.animal()){
        struct PreviewSkin {bool glyph(std::string_view,float,float,float,float){return false;}} skin;
        if(ready)drawReady(skin,fill,8,g.head+7,1);
        else drawStage(fill,9,g.head+7,1,false,info.a!=0);
        if(ready || cooling)caption=ready?"可繁殖":"不可繁殖 · 冷却 1:04";
    }
    cube(5,3,tint);label(22,6,g.w-32,11,name,0x353535);
    drawInfo(g,info,caption,fill,label);
    if(info.potion()) {
        auto a=bottleCell(g);
        fill(a.x+6,a.y+1,5,5,0x825635);fill(a.x+3,a.y+5,11,9,0x56536c);fill(a.x+4,a.y+6,9,7,0xc79af4);
    } else if(info.note()){
        auto a=supportCell(g);
        cube(a.x,a.y,sound[info.a].color);
    } else if(info.beacon()){
        for(bool second:{false,true}){
            if(rowSprite(info,second).hud.empty()) continue;
            auto icon=effectCell(g,second);
            fill(icon.x,icon.y,icon.size,icon.size,second?0xbe486c:0xb48027);
            label(icon.x+2,icon.y,icon.size,icon.size,second?"恢":"急",0xffffff);
        }
        auto a=slotCell(g,0,false);
        fill(a.x,a.y,18,18,0x373737);fill(a.x+1,a.y+1,17,17,0xfafafa);fill(a.x+1,a.y+1,16,16,0x888888);
    }
    std::cout<<"</svg></template>\n";
}
// Build the actual Plan and Card for each scene so the bar and redstone
// signal always describe the original inventory even in compact modes.
struct Material {char const* id;char const* label;unsigned tint;};
constexpr Material loot[]{
    {"gold_block","金块",0xffd03e},{"emerald_block","绿宝石块",0x53e39f},
    {"diamond_block","钻石块",0x5be7ed},{"copper_block","铜块",0xdf8d62},
    {"raw_iron","粗铁",0xdaa778},{"coal","煤炭",0x4f5257},{"iron_ingot","铁锭",0xe3e8ee},
    {"nether_wart","下界疣",0xb53445},{"potion","药水",0x8da2fd},{"blaze_powder","烈焰粉",0xffbf38},
};
void card(std::string key,Preview const& p,std::string_view id,int mode=0,bool capacity=true){
    Layout l;l.scale=1;l.viewMode=mode;l.capacity=capacity;
    Plan plan;plan.build(p,id,l);
    auto card=cardFor(p,500,400,l,plan);
    auto& f=card.frame;auto& grid=card.content;
    auto const& m=p.machine;
    auto label=[&](float x,float y,std::string_view name,unsigned c=0x293539,bool right=false,float size=8.4f){
        std::cout<<"<text x='"<<x<<"' y='"<<y<<"' font-size='"<<size<<"' text-anchor='"<<(right?"end":"start")<<"' fill='";
        color(c);std::cout<<"'>"<<name<<"</text>";
    };
    std::cout<<"<template data-key='"<<key<<"'><svg role='img' aria-label='"<<m.title<<"' viewBox='"<<f.x<<" "<<f.y<<" "<<f.w<<" "<<f.h<<"'>";
    fill(f.x,f.y,f.w,f.h,0x141414);fill(f.x+1,f.y+1,f.w-2,f.h-2,0x636363);
    unsigned accent=autoTint(m.icon.empty()?id:std::string_view(m.icon));
    fill(f.x+1,f.y+1,f.w-4,f.h-4,0xf7f7f7);fill(f.x+3,f.y+3,f.w-6,f.h-6,mix(0xc6c6c6,accent,25));
    cube(f.x+4,f.y+3,id=="chest"?0xe9a04e:0xe4665b);
    label(f.x+22,f.y+(id=="minecraft:jukebox"?16:14),m.title);
    if(mode && !plan.used)label(grid.x+8,grid.y+grid.head+16,"空");
    for(int j=0;j<(mode?plan.used:int(p.slots.size()));j++){
        int i=mode?plan.index[j]:j;
        auto cell=mode?card.entry(j):slotCell(grid,i,p.furnace.has_value());
        float x=cell.x,y=cell.y,size=cell.size;
        if(mode==2)fill(x,y,119,17,j%2?0xbababa:0xb2b2b2);
        else{
            fill(x,y,size,size,0x3a383a);fill(x+1,y+1,size-1,size-1,0xfafafa);fill(x+1,y+1,size-2,size-2,0x888888);
            if((m.disabled>>i)&1){
                fill(x+1,y+1,16,16,0x4b4846);
                for(int k=4;k<14;k++)fill(x+k,y+17-k,2,1,0xd5a39c);
            }
        }
        auto& s=p.slots[i];
        if(!s.count)continue;
        auto const& item=loot[s.aux];
        cube(x+(size-16)/2,y+(size-16)/2,item.tint);
        if(mode==2){
            label(x+20,y+12,item.label);
            label(x+117,y+12,"×"+std::to_string(plan.counts[j]),0x244633,true);
        }else if(s.count>1){
            label(x+size,y+size,std::to_string(s.count),0x202122,true,7.8f);
            label(x+size-1,y+size-1,std::to_string(s.count),0xffffff,true,7.8f);
        }
    }
    if(p.furnace)drawGauges(grid,*p.furnace,fill);
    if(card.details){
        float top=card.detailTop-4,end=(card.meter?card.meterTop:f.y+f.h)-4;
        drawInset(fill,f.x+4,top,f.w-8,end-top,1,accent);
        device::draw(device::rows(m),f.x,card.detailTop,f.w,1.f,fill,
            [&](float x,float y,float w,float k,std::string_view text,unsigned color){label(x,y+8,text,color);});
    }
    if(card.meter){
        auto gauge=fullness(p,plan,[](int){return 64;});
        label(f.x+6,card.meterTop+7,std::to_string(plan.occupied)+"/"+std::to_string(plan.size)+" 格",0x293539,false,7.5f);
        label(f.x+f.w-6,card.meterTop+7,"信号 "+std::to_string(gauge.output),0x4a2827,true,7.5f);
        drawInset(fill,f.x+6,card.meterTop+9,f.w-12,5,1,0);
        fill(f.x+7,card.meterTop+10,f.w-14,3,0x4a4846);
        if(gauge.ratio)fill(f.x+7,card.meterTop+10,(f.w-14)*gauge.ratio,3,gauge.color());
    }
    std::cout<<"</svg></template>\n";
}
void inventory(){
    for(int n:{0,6,14,22,27}){
        Preview v{};v.slots.resize(27);v.machine.title="箱子";
        for(int j=0;j<n;j++){
            int i=(j*11)%27;auto& s=v.slots[i];
            s.id="minecraft:"+std::string(loot[j%4].id);s.count=(n<27 && j%5==0)?48:64;
            s.aux=j%4; s.maxStack=64;
        }
        for(int mode=0;mode<3;++mode)for(int bar:{0,1})
            card("storage"+std::to_string(mode)+"-"+std::to_string(bar)+"-"+std::to_string(n),v,"chest",mode,bar);
    }
}
void machine(std::string key,MachineInfo m,std::string name={},int size=0){
    Preview p{};
    p.slots.resize(size);
    auto item=[&](int i,int kind,int count){
        auto& s=p.slots.at(i);s.id="minecraft:"+std::string(loot[kind].id);
        s.aux=kind;s.count=uint8_t(count);s.maxStack=64;
    };
    if(name=="熔炉"){
        p.furnace=furnaceState(280,400,140,200);
        item(0,4,18);item(1,5,4);item(2,6,5);
    }else if(name=="酿造台"){
        item(0,7,1);item(1,8,1);item(2,8,1);item(3,8,1);item(4,9,1);
    }else if(key=="hopper"){
        item(0,0,24);item(1,0,40);item(2,3,16);
    }else if(key=="crafter"){
        for(int i:{1,3,4,5,7})item(i,3,12);
    }
    if(!name.empty())m.title=name;
    p.machine=std::move(m);
    card(key,p,key);
}
void machinesGallery(){
    using namespace machines;
    for(int n=0;n<=15;n++)machine("wire"+std::to_string(n),wire(n));
    machine("repeater",repeater(2,true,0));
    machine("comparator",comparator(1,7,12,5));
    machine("hopper",hopper(0,2,0),"漏斗",5);
    machine("crafter",crafter(1,0,0b101000101),"合成器",9);
    machine("hive",hive(false,5,2));
    machine("nest",hive(true,3,1));
    machine("spawn",spawner("zombie",115,true));
    machine("oven",machines::furnace(280,400,140,200),"熔炉",3);
    machine("brew",machines::brew(165,12,20),"酿造台",5);
}
}
int main(){
    Preview jukebox{{},false,std::vector<Slot>(1)};
    jukebox.machine.title="唱片机";
    card("jukebox",jukebox,"minecraft:jukebox",0,false);
    inventory();
    machinesGallery();
    // The image gallery and cards use the same sprite runs as Panel.h.
    for(int i=0;i<int(std::size(sound));++i) {
        sample("note"+std::to_string(i),BlockInfo{InfoKind::Note,6,uint8_t(i)},sound[i].base,"音符盒",0xcd784a);
        std::cout<<"<button data-inst='"<<i<<"' aria-pressed='false' title='"<<sound[i].base<<"'><svg viewBox='0 0 16 16' aria-hidden='true'>";
        art::draw(i,0,0,1,fill);
        std::cout<<"</svg>"<<instrumentName(i)<<"</button>\n";
    }
    for(int i=0;i<=24;++i)std::cout<<"<option data-note>"<<noteLabel(i)<<"</option>\n";
    for(int i=0;i<=8;++i) {
        auto s=BlockInfo{InfoKind::Compost,uint8_t(i)};
        sample("compost"+std::to_string(i),s,infoName(s),"堆肥桶",0xd69d53);
    }
    for(int i=0;i<=6;++i)for(std::string type:{"potion","dye","water","lava","powder_snow"}) {
        auto s=cauldron(i,type,type=="potion"?14:-1,0,type=="dye",0xff178872);
        sample(type+std::to_string(i),s,s.potion()?"迅捷药水":infoName(s),"炼药锅",0x8892a2);
    }
    for(int i=0;i<=4;++i)for(int effect:{3,10}){
        auto s=beaconInfo(i,3,effect);
        sample("beacon"+std::to_string(effect)+"-"+std::to_string(i),s,infoName(s),"信标",0x52e0e0);
    }
    int mode=0;
    for(auto age:{animalStage(true,-167*20),animalStage(true,-167*20,true),animalStage(true),animalStage(false),animalStage(false),animalStage(false)})
        sample("age"+std::to_string(mode++),age,infoName(age),"鸡",autoTint("chicken",true));
    for(auto [group,id,label]:types::all){
        std::cout<<"<button data-type='"<<id<<"' data-group='"<<types::groups[group]<<"' role='switch' aria-checked='true'>"<<label<<"</button>\n";
        if(group!=types::Crops && group!=types::Plants)continue;
        for(int i=0;i<=15;++i){
            auto block=id;
            if(id=="cave_vines" && i)block="cave_vines_head_with_berries";
            auto info=plantStatus(block,[&](std::string_view key){return key=="hanging"?1:i;});
            if(!info)break;
            assert(info->level==i);
            if(i==0)std::cout<<"<option data-stage='"<<int(info->a)<<"' value='"<<id<<"'>"<<label<<"</option>\n";
            sample(std::string(id)+std::to_string(i),*info,infoName(*info),label,0xa4db6a);
            if(i==info->a)break;
        }
    }
}

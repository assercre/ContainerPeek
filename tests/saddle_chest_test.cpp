#include "../src/Presentation.h"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace peek;

namespace {
bool closeTo(float a,float b){return std::abs(a-b)<.001f;}
Pointer center(Cell c){return {c.x+c.size*.5f,c.y+c.size*.5f};}

void checkSlots(Preview const& p,Grid const& g){
    assert(g.saddleChest && g.columns==5 && g.rows==3);
    auto body=g.body();
    assert(body.saddleChest && !body.head);
    float k=g.k;
    auto saddle=slotCell(g,0,false),first=slotCell(g,1,false),last=slotCell(g,15,false);
    assert(closeTo(first.x-saddle.x-saddle.size,10*k));
    assert(closeTo(saddle.y,first.y+18*k));
    assert(closeTo(saddle.x-g.x,g.x+g.w-last.x-last.size));
    assert(closeTo(first.y-body.y,4*k) && closeTo(body.y+body.h-last.y-last.size,4*k));
    for(int i=0;i<=15;++i){
        auto c=slotCell(g,i,false);
        assert(closeTo(c.size,18*k));
        if(i){
            assert(closeTo(c.x,first.x+18*((i-1)%5)*k));
            assert(closeTo(c.y,first.y+18*((i-1)/5)*k));
        }
        assert(slotCell(body,i,false).contains(center(c)));
        assert(hoverIndex(p,g,{c.x,c.y})==i);
        assert(hoverIndex(p,g,center(c))==i);
    }
    assert(hoverIndex(p,g,initialPointer(g))==8);
    for(int row=0;row<3;++row){
        float y=first.y+(9+18*row)*k;
        assert(hoverIndex(p,g,{first.x-5*k,y})==-1);
        if(row!=1)assert(hoverIndex(p,g,{center(saddle).x,y})==-1);
    }
    assert(hoverIndex(p,g,{last.x+last.size,center(last).y})==-1);
}
}

int main(){
    Preview p{forEntity(0,99)};
    p.slots.resize(16);
    p.slots[15]={"minecraft:carrot",12};
    Layout l;
    Plan plan;
    for(auto id:{"donkey","minecraft:donkey","mule","minecraft:mule"})
    for(bool title:{true,false})for(float scale:{.35f,.72f,1.f,1.5f})
    for(float w:{72.f,360.f,1920.f}){
        l.showHeader=title;l.scale=scale;l.viewMode=2;l.capacity=true;
        float h=w*.6f;
        plan.build(p,id,l);
        assert(plan.saddleChest && !plan.mode && !plan.meter);
        checkSlots(p,saddleChestPanel(w,h,l));
        auto base=cardFor(p,w,h,l,plan);
        assert((base.content.head>0)==title);
        checkSlots(p,base.content);
        p.slots[0]={"minecraft:saddle",1};
        p.localAge=animalStage(false);
        auto full=cardFor(p,w,h,l,plan,true,Health{26,26},4);
        auto const& f=full.frame;
        assert(f.saddleChest && full.wellCount==16 && !full.wells().regular());
        assert(f.x>=2 && f.y>=2 && f.x+f.w<=w-1.999f && f.y+f.h<=h-1.999f);
        assert(closeTo(full.content.x+.5f*full.content.w,f.x+.5f*f.w));
        checkSlots(p,full.content);
        p.localAge.reset();
        p.slots[0]={};
    }
    for(auto id:{"minecraft:llama","horse","other:donkey","custom"}){
        plan.build(p,id,l);
        auto g=cardFor(p,360,240,l,plan).content;
        assert(!plan.saddleChest && !g.saddleChest && g.columns==8 && g.rows==2);
    }
    p.pendingLoot=true;
    assert(!saddleChestFor(p,"donkey"));
    p.pendingLoot=false;
    p.target={};
    assert(!saddleChestFor(p,"donkey"));
    p.target=forEntity(0,99);
    for(int n:{1,15,17,27}){
        p.slots.resize(n);
        assert(!saddleChestFor(p,"mule"));
    }
    std::cout<<"Saddle and 5x3 cargo layout tests passed.\n";
}

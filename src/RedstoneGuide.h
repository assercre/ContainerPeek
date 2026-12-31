#pragma once
#include <algorithm>
#include <array>
#include <map>
#include <compare>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace peek::wire {
// A snapshot of adjacent components, never a prediction of the next game tick.
enum Kind { Missing, Space, Support, Dust, Repeat, Compare };
struct Part {
    Kind kind=Missing;
    int signal=-1,output=-1,setting=-1;
    bool device()const{return kind==Repeat || kind==Compare;}
    bool traceable()const{return kind>=Dust;}
};
inline Kind classify(std::string_view id){
    if(id=="redstone_wire")return Dust;
    if(id=="unpowered_repeater" || id=="powered_repeater" || id=="repeater")return Repeat;
    if(id=="unpowered_comparator" || id=="powered_comparator" || id=="comparator")return Compare;
    return Support;
}
struct Pos {
    int x,y,z;
    auto operator<=>(Pos const&)const=default;
};
struct Node {
    Pos at;
    Part part;
    std::array<int,4> edges{};
    int degree=0;
    bool stop()const{return part.device() || degree!=2;}
};
struct Edge {
    int a,b,arrow;
    bool live,fade;
};
struct Span {int middle,length;};
struct Guide {
    static constexpr int limit=96;
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<Span> spans;
    int forks=0,repeaters=0;
    bool partial=false;

    // An adjacent line does not feed a repeater through its side.
    // Comparators accept side input, but never send output to that side.
    static bool connects(Part a,int d){
        if(!a.device())return true;
        return a.output>=2 && (a.kind==Compare || a.output==d || a.output==(d^1));
    }
    static Edge edge(int i,int j,int d,Part a,Part b){
        int dir=0;
        if(a.device() || b.device()){
            int left=a.output==d?1:-1,right=b.output==(d^1)?-1:1;
            if(!a.device())dir=right;
            else if(!b.device() || left==right)dir=left;
        }else if(a.signal>=0 && b.signal>=0 && std::abs(a.signal-b.signal)==1)
            dir=a.signal>b.signal?1:-1;
        bool fade=!a.device() && !b.device() && dir && (a.signal==0 || b.signal==0);
        bool live=(a.device() || b.device())?
            (dir>0?a.signal>0:dir<0 && b.signal>0):(a.signal>0 && b.signal>0);
        return {i,j,dir,live,fade};
    }
    void measure(){
        // Split at every junction and diode. A closed ring has no natural
        // endpoint, so make one final pass for unvisited edges.
        std::vector<bool> walked(edges.size());
        auto walk=[&](int start,int e){
            std::array<int,limit+1> path{};
            int n=0,at=start;
            path[0]=start;
            while(!walked[e]){
                walked[e]=true;
                auto& segment=edges[e];
                at=segment.a==at?segment.b:segment.a;
                path[++n]=at;
                auto& node=nodes[at];
                if(node.stop())break;
                e=node.edges[node.edges[0]==e?1:0];
            }
            if(n)spans.push_back({path[n/2],n});
        };
        for(int i=0;i<int(nodes.size());++i){
            auto& node=nodes[i];
            if(node.degree>2 && !node.part.device())++forks;
            if(node.part.kind==Repeat)++repeaters;
            if(node.stop())for(int k=0;k<node.degree;++k)walk(i,node.edges[k]);
        }
        for(int i=0;i<int(edges.size());++i)if(!walked[i])walk(edges[i].a,i);
    }
    void trace(Pos origin,auto read){
        *this={};
        struct Entry {Part part;int index=-1;};
        std::map<Pos,Entry> cache;
        auto sample=[&](Pos p)->Entry&{
            auto [it,fresh]=cache.try_emplace(p);
            if(fresh)it->second.part=read(p);
            if(it->second.part.kind==Missing)partial=true;
            return it->second;
        };
        auto& first=sample(origin);
        if(!first.part.traceable())return;
        first.index=0;
        nodes.reserve(limit);
        nodes.push_back({origin,first.part});
        for(int i=0;i<int(nodes.size());++i){
            auto& node=nodes[i];
            auto a=node.part;
            if(a.device() && a.output<2){partial=true;continue;}
            for(int d=2;d<=5;++d){
                if(!connects(a,d))continue;
                Pos p=node.at;
                p.x+=(d==5)-(d==4);
                p.z+=(d==3)-(d==2);
                auto* next=&sample(p);
                if(!next->part.traceable()){
                    // Only dust can climb or descend a step. Require free
                    // headroom on the lower side, even when scanning downhill.
                    if(a.kind!=Dust || next->part.kind==Missing)continue;
                    if(next->part.kind==Space)--p.y;
                    else {
                        if(sample({node.at.x,node.at.y+1,node.at.z}).part.kind!=Space)continue;
                        ++p.y;
                    }
                    next=&sample(p);
                    if(next->part.kind!=Dust)continue;
                }
                auto b=next->part;
                if(b.device() && b.output<2){partial=true;continue;}
                if(!connects(b,d^1))continue;
                auto link=edge(i,-1,d,a,b);
                if(a.device() && b.device() && !link.arrow)continue;
                auto& j=next->index;
                if(j<0){
                    if(nodes.size()==limit){partial=true;continue;}
                    j=int(nodes.size());nodes.push_back({p,b});
                }else if(j<=i)continue;
                auto& dest=nodes[j];
                if(node.degree==4 || dest.degree==4){partial=true;continue;}
                link.b=j;
                node.edges[node.degree++]=int(edges.size());
                dest.edges[dest.degree++]=int(edges.size());
                edges.push_back(link);
            }
        }
        measure();
    }
};
} // namespace peek::wire

#pragma once
#include "HsaMap.h"
#include <map>
#include <mc/world/level/chunk/LevelChunk.h>
#include <mc/world/level/chunk/LevelChunkVolumeData.h>
#include <mc/world/level/levelgen/v2/SpawnerData.h>
#include <mc/world/level/levelgen/v2/StructureSpawnOverride.h>
#include <mc/world/level/levelgen/v2/Structure.h>
#include <mc/world/level/levelgen/v2/StructureInstance.h>

namespace peek::hsa {
inline Kind legacyType(HardcodedSpawnAreaType t){
    using T=HardcodedSpawnAreaType;
    switch(t){
    case T::NetherFortress:return Kind::Fortress;
    case T::OceanMonument:return Kind::Monument;
    case T::WitchHut:return Kind::Hut;
    case T::PillagerOutpost:return Kind::Outpost;
    default:return Kind::Other;
    }
}
inline Pos position(BlockPos const& p){return {p.x,p.y,p.z};}
inline std::optional<Center> playerCenter(Player& p){
    auto const& pos=p.getPosition();
    return center(int(p.getDimensionId()),pos.x,pos.z);
}
// Only called on the level's own simulation tick. Never retain an engine
// pointer or inspect blocks to guess where a structure might have generated.
inline void readChunk(LevelChunk const& chunk,Center here,bool bounds,Snapshot& out){
    auto const& volume=chunk.mLevelChunkVolumeData.get();
    auto locations=volume.structureSpawnPos();
    if(locations.empty() && !bounds)return;
    std::vector<Pos> raw;
    raw.reserve(std::min<size_t>(locations.size(),512));
    for(auto const& pos:locations){
        if(raw.size()==512){out.partial=true;break;}
        raw.push_back(position(pos));
    }
    std::vector<Box> parts,owners;
    auto add=[&](BoundingBox const& bb,Kind type,bool full=false){
        Box b{position(bb.min),position(bb.max),type};
        if(!b.valid())return;
        // FullStructureBoundingBox spans unrelated space and may reach
        // build height. Use it to identify points, never as a spawn piece.
        if(full){
            if(type!=Kind::Other){
                if(owners.size()<128)owners.push_back(b);
                else out.partial=true;
            }
            return;
        }
        if(parts.size()>=256){out.partial=true;return;}
        parts.push_back(b);
    };
    auto const& stores=volume.mDataRegistry->mData.get();
    auto const& types=std::get<0>(stores);
    auto const& links=std::get<2>(stores);
    auto identify=[&](br::ChunkEntity id){
        return types.contains(id)?structure(types.get(id).type.get()):Kind::Other;
    };
    for(auto [id,boundsInChunk]:std::get<1>(stores).each()){
        auto name=identify(id);
        if(name==Kind::Other && links.contains(id))name=identify(links.get(id).id);
        add(boundsInChunk.box.get(),name,std::get<3>(stores).contains(id));
        if(parts.size()>=256){out.partial=true;break;}
    }
    for(auto const& entry:chunk.mSpawningAreas.get()){
        auto name=legacyType(entry.type);
        if(name!=Kind::Other)add(entry.aabb.get(),name);
    }
    // Some structure pieces only have a generic name. Resolve their owning
    // instance's actual registry key before leaving an ambiguous point gray.
    auto append=[&](auto const& instances){
        for(auto const& instance:instances){
            if(owners.size()>=128){out.partial=true;break;}
            if(!instance || !instance->mStructure)continue;
            auto type=structure(instance->mStructure->mKey.get());
            if(type==Kind::Other)continue;
            auto const& b=instance->mBox.get();
            Box box{position(b.min),position(b.max),type};
            if(box.valid())owners.push_back(box);
        }
    };
    append(volume.mStructures.get());append(volume.mStructureReferences.get());
    for(auto& piece:parts)if(piece.kind==Kind::Other){
        Kind match{};
        for(auto const& box:owners)if(box.contains(piece.lo) && box.contains(piece.hi)){
            if(match!=Kind::Other && match!=box.kind){match=Kind::Other;break;}
            match=box.kind;
        }
        piece.kind=match;
    }
    recordChunk(out,here,bounds,raw,parts,owners);
}
// Never shared across simulation ticks. The source is an identity key
// only. Cached slices contain ordinary coordinates, never engine objects.
struct TickChunks {
    std::map<std::tuple<void const*,int,int,int,bool>,Snapshot> slices;
    void append(Snapshot& data,Snapshot const& slice){
        if(slice.partial)data.partial=true;
        auto copy=[&](auto& dest,auto const& src,size_t limit){
            size_t n=std::min(src.size(),limit-dest.size());
            if(n<src.size())data.partial=true;
            dest.insert(dest.end(),src.begin(),src.begin()+n);
        };
        // Each slice is already deduplicated and clipped to its own chunk.
        copy(data.points,slice.points,Snapshot::pointLimit);
        copy(data.boxes,slice.boxes,Snapshot::boxLimit);
    }
};
inline Snapshot collect(Player& p,Center at,Request q,TickChunks* shared=nullptr){
    auto& region=p.getDimensionBlockSource();
    Snapshot data{at};
    for(int r=0;r<=q.radius;++r)for(int dx=-r;dx<=r;++dx)for(int dz=-r;dz<=r;++dz){
        if(std::max(std::abs(dx),std::abs(dz))!=r)continue;
        Center here{at.dim,at.x+dx,at.z+dz};
        auto read=[&](Snapshot& dest){
            try{
                auto* current=region.getChunk(ChunkPos{here.x,here.z});
                if(!current || current->mLoadState->load()!=ChunkState::Loaded){dest.partial=true;return;}
                readChunk(*current,here,q.boxes,dest);
            }catch(...){dest.partial=true;}
        };
        if(shared){
            auto key=std::make_tuple(static_cast<void const*>(&region),here.dim,here.x,here.z,q.boxes);
            auto& slices=shared->slices;
            if(auto it=slices.find(key);it!=slices.end()){shared->append(data,it->second);continue;}
            if(slices.size()<256){
                Snapshot slice{here};
                read(slice);
                shared->append(data,slice);
                slices.emplace(key,std::move(slice));
                continue;
            }
        }
        read(data);
    }
    return data;
}
#ifndef LL_PLAT_C
struct TickSamples {
    struct Cached {void const* source;int radius;bool bounds;Snapshot data;};
    std::vector<Cached> cache;
    std::optional<TickChunks> chunks;
    void send(Player& p,Lease& lease,Clock::time_point now,bool share=true){
        if(!lease.due(now))return;
        auto q=lease.request;
        auto body=playerCenter(p);
        if(!body)return;
        if(!share){
            script::send(p,script::interest,collect(p,*body,q).pack(q.serial,q.extended));return;
        }
        auto* source=&p.getDimensionBlockSource();
        for(auto const& entry:cache)
            if(source==entry.source && q.radius==entry.radius && q.boxes==entry.bounds && *body==entry.data.origin){
                script::send(p,script::interest,entry.data.pack(q.serial,q.extended));return;
            }
        if(!chunks)chunks.emplace();
        auto result=collect(p,*body,q,&*chunks);
        script::send(p,script::interest,result.pack(q.serial,q.extended));
        if(cache.size()<32)cache.push_back({source,q.radius,q.boxes,std::move(result)});
    }
};
#endif
}

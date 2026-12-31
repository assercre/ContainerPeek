"""Optional offline interoperability test against the upstream v0.4.4-mc26.60 source tree."""
from pathlib import Path
import sys,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
import build
pb=Path(sys.argv[1]).resolve(strict=True)
assert (pb/'include/playback/CompatApi.h').read_text()==(root/'src/playback/abi.h').read_text()
code=r"""
#include "PlaybackTrack.h"
#include "playback/integration/ModDataRegistry.h"
#include "playback/integration/ModDataCodec.h"
#include <cassert>
#include <iostream>
using namespace peek;
using namespace peek::movie;
using namespace playback::integration;
ModDataRegistry reg;
std::vector<ModChannelDictEntry> dict;
std::vector<ModDataEntry> rows;
bool store(uint32_t handle,int64_t actor,void const* src,uint32_t n){
    auto ch=reg.lookupChannel(handle);
    assert(ch && actor==0);
    auto p=static_cast<uint8_t const*>(src);
    auto index=uint16_t(dict.size()+1);
    dict.push_back({index,uint8_t(ch->kind),ch->version,ch->name});
    rows.push_back({index,false,actor,{p,p+n}});
    return true;
}
int main(){
    PlaybackApiV1 abi{sizeof(PlaybackApiV1),1,nullptr,
        [](PlaybackChannelDesc const* d){return reg.registerChannel(*d);},
        [](uint32_t h){reg.unregisterChannel(h);},store};
    Bridge b;b.bind(abi);
    assert(b.registered);
    PlaybackState s{sizeof(PlaybackState),1,PLAYBACK_STATE_RECORDING};
    for(int i=0;i<24;++i){
        s.currentTick=i+1;
        Preview p{{0,2*i,64,8},false,std::vector<Slot>(54),Target{0,2*i+1,64,8}};
        p.slots.back()={"minecraft:diamond",uint8_t(i+1)};
        b.submit(s,p,"minecraft:chest");
        assert(b.tick(abi,s));
    }
    b.unbind(&abi);
    std::vector<uint8_t> bytes;
    writeModChannelDict(bytes,dict);
    writeModStateBaseline(bytes,rows);
    for(auto const& row:rows)writeModData(bytes,row);
    size_t pos=0;
    auto names=readModChannelDict(bytes,pos);assert(names && *names==dict);
    auto saved=readModStateBaseline(bytes,pos);assert(saved && *saved==rows);
    auto send=[&](ModDataEntry const& e,unsigned flags){
        auto& key=names->at(e.channelId-1);
        reg.deliverModRecord(key.name,key.kind,key.version,100,0,flags,e.payload);
    };
    reg.beginReplaySession();
    for(auto const& e:*saved)send(e,PLAYBACK_RECORD_BASELINE);
    b.bind(abi);
    for(int i=0;i<24;++i){
        auto p=b.read({0,2*i+1,64,8},"chest",100);
        assert(p.value && p.value->slots.back().count==i+1 && p.tick==i+1);
    }
    reg.resetReplayChannels();
    assert(!b.read({0,1,64,8},"chest",100).value);
    for(int i=0;i<24;++i){
        auto entry=readModData(bytes,pos);assert(entry && *entry==rows[i]);
        send(*entry,PLAYBACK_RECORD_CATCH_UP);
        auto p=b.read({0,2*i,64,8},"chest",100);
        assert(p.value && p.value->slots.back().count==i+1);
    }
    assert(pos==bytes.size());
    reg.endReplaySession();
    assert(!b.read({0,1,64,8},"chest",100).value);
    b.unbind(&abi);
    std::cout<<"PASS Playback 0.4.4 native channel registry + codec, 24 double chests, both halves, baselines, seek, late join and shutdown. Bytes: "<<bytes.size()<<"\n";
}
"""
build.toolchain()
with tempfile.TemporaryDirectory(prefix="cp_playback_") as temp:
    tmp=Path(temp)
    source=tmp/"playback.cpp"
    source.write_text(code,encoding="utf8")
    modules=pb/"src/playback/integration"
    subprocess.run(["clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8","/O2",
                    f"/I{root/'src'}",f"/I{pb/'src'}",f"/I{pb/'include'}",
                    source,modules/"ModDataRegistry.cpp",modules/"ModDataCodec.cpp","/Fe:check.exe"],cwd=tmp,check=True)
    subprocess.run([tmp/"check.exe"],cwd=tmp,check=True)

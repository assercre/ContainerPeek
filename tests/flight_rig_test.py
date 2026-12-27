"""Exercise the real ownership/restore code on a minimal client ECS."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build
read=lambda name: (build.ROOT/'src'/name).read_text(encoding='utf8')
rig=read('FlightRig.h')
capture=read('FreeCamera.h')
assert not any(term in capture for term in ('renderFlight(', 'updateViewMatrixDependencies(', 'mWorldOrigin.get()=', 'mCameraPos.get()='))
headers=next((build.BUILD/'headers').glob("json-*/json-*/single_include"))
fixture=r"""
#include "Flight.h"
#include "ToggleKey.h"
#include <cassert>
#include <tuple>
#include <iostream>
#include <stdexcept>
using namespace peek;
using namespace peek::camera;
namespace SharedTypes::v1_21_100 { enum class PlayerViewMode {FirstPerson}; }
namespace glm {struct vec3 {
    float x,y,z;
    explicit vec3(float s=0):x(s),y(s),z(s){}
    vec3& get(){return *this;}
};}
namespace MinecraftCamera {
    struct ActiveCameraComponent{};
    struct CameraDirectLookComponent{float mYaw=49,mPitch=-13,mYawDelta=.4f;};
    struct CameraOffsetComponent{glm::vec3 mEntityOffset;};
    struct CameraRenderPlayerModelComponent{};
    struct AllowInsideBlockRenderComponent{};
}
namespace VanillaCamera {
    struct UpdatePlayerFromCameraComponent{using LookMode=int;int mLookMode=-1;};
}
using namespace MinecraftCamera;
using EntityId=int;
using A=ActiveCameraComponent;
using B=CameraRenderPlayerModelComponent;
using I=AllowInsideBlockRenderComponent;
using O=CameraOffsetComponent;
using L=CameraDirectLookComponent;
using U=VanillaCamera::UpdatePlayerFromCameraComponent;
struct FakeRegistry {
    EntityId id=12;
    bool fail=false;
    std::tuple<std::optional<A>,std::optional<B>,std::optional<I>,std::optional<O>,std::optional<L>,std::optional<U>> pools;
    bool valid(int i){return i==id;}
    template<class T>T* try_get(int i){assert(valid(i));auto& t=std::get<std::optional<T>>(pools);return t?&*t:nullptr;}
    template<class...T>bool all_of(int i){return (... && (try_get<T>(i)!=nullptr));}
    template<class T>T& get(int i){assert(try_get<T>(i));return *try_get<T>(i);}
    template<class T>T& emplace(int i){
        assert(valid(i) && !try_get<T>(i));
        if(std::is_same_v<T,I> && fail)throw std::runtime_error("fail insert");
        return std::get<std::optional<T>>(pools).emplace();
    }
    template<class T>void remove(int i){assert(valid(i));std::get<std::optional<T>>(pools).reset();}
    template<class T>std::vector<int> view(){return all_of<T>(id)?std::vector<int>{id}:std::vector<int>{};}
    FakeRegistry& getRegistry(){return *this;}
};
struct LocalPlayer {
    FakeRegistry registry;
    uint64_t rawID=1;
    int dim=0;
    FakeRegistry& getEntityContext(){return registry;}
    bool hasRuntimeID(){return rawID!=0;}
    LocalPlayer& getRuntimeID(){return *this;}
    int getDimensionId(){return dim;}
};
class IClientInstance {
public:
    LocalPlayer player;
    int opt=0;
    IClientInstance& getOptions(){return *this;}
    LocalPlayer* getLocalPlayer(){return &player;}
    int getPlayerViewPerspective(){return opt;}
    void setPlayerViewPerspective(int v){opt=v;}
};
""" + rig[rig.index('namespace peek::camera'):]+ r"""
int main(){
    auto now=Clock::now();
    using namespace std::chrono_literals;
    using S=FlightRig::Status;
    for(int perspective:{0,1,2})for(int flags=0;flags<8;flags++){
        IClientInstance c;
        c.opt=perspective;
        LocalPlayer& p=c.player;
        auto& r=p.registry;auto id=r.id;
        r.emplace<A>(id);r.emplace<U>(id).mLookMode=67;
        if(flags&1)r.emplace<B>(id);
        if(flags&2)r.emplace<O>(id).mEntityOffset.x=4;
        if(flags&4)r.emplace<I>(id);
        FlightRig rig;
        assert(rig.start(c,p,now) && rig.pending() && c.opt==0);
        assert(rig.acquire(c,p,now)==S::Wait);
        auto& look=r.emplace<L>(id);
        assert(rig.acquire(c,p,now+50ms)==S::Ready && !rig.pending());
        assert((r.all_of<B,O,I>(id)) && !r.all_of<U>(id));
        look.mYaw=19;look.mPitch=67;
        for(int i=0;i<250;++i){
            if(i==52)r.emplace<U>(id);
            assert(rig.move(c,p,{1.,double(i),-2.}) && !r.all_of<U>(id));
            auto& o=r.get<O>(id).mEntityOffset;
            assert(o.x==((flags&2)?5:1) && o.y==i && o.z==-2);
        }
        assert(!rig.move(c,p,{0,NAN,1}));
        p.dim=2;
        assert(!rig.move(c,p,{1,1,1}));
        rig.release(&c);rig.release(&c);
        assert(c.opt==perspective && !rig.engaged());
        assert(look.mYaw==49 && look.mPitch==-13 && look.mYawDelta==0);
        assert(r.get<U>(id).mLookMode==67);
        assert(r.all_of<B>(id)==bool(flags&1) && r.all_of<O>(id)==bool(flags&2) && r.all_of<I>(id)==bool(flags&4));
        if(flags&2)assert(r.get<O>(id).mEntityOffset.x==4 && r.get<O>(id).mEntityOffset.y==0);
    }
    for(int cause=0;cause<7;++cause){
        IClientInstance c;c.opt=2;
        auto& p=c.player;
        auto& r=p.registry;auto id=r.id;
        r.emplace<A>(id);r.emplace<L>(id);
        if(cause!=1)r.emplace<U>(id).mLookMode=3;
        FlightRig rig;
        assert(rig.start(c,p,now));
        if(cause==0 || cause==1){
            assert(rig.acquire(c,p,now+(cause?100ms:1300ms))==S::Failed);
            rig.release(&c);
            assert(c.opt==2 && !r.all_of<B>(id) && !r.all_of<O>(id) && r.all_of<U>(id)==(cause==0));
        }else if(cause==2){
            r.fail=true;
            try{rig.acquire(c,p,now);assert(false);}catch(std::runtime_error const&){}
            rig.release(&c);
            assert(c.opt==2 && r.all_of<U>(id) && !r.all_of<B>(id) && !r.all_of<O>(id));
        }else{
            assert(rig.acquire(c,p,now)==S::Ready);
            if(cause==3)r.id++;
            if(cause==4)p.rawID++;
            if(cause==6)r.remove<A>(id);
            if(cause!=5)assert(!rig.move(c,p,{}));
            rig.release(&c,cause==5);
            assert(!rig.engaged() && c.opt==2 && r.all_of<U>(r.id)==(cause==6));
        }
    }
    std::cout<<"PASS: 24 native camera combinations, 6000 offset updates, restore, external ownership, stale entity, timeout, rollback\n";
    for(int vk:{5,6,115,220}){
        TogglePress key{true};
        Shortcut s{vk,0};
        key.bind(s);
        key.observe(vk,true,0,false); // already held when leaving settings
        key.observe(vk,true,0,true);assert(!key.take(s));
        key.observe(vk,false,0,true);
        for(int i=0;i<200;i++){
            key.observe(vk,true,0,true);
            key.observe(vk,true,0,true);
            assert(key.take(s));
            for(int j=0;j<7;j++){key.observe(vk,true,0,true);assert(!key.take(s));}
            key.observe(vk,false,0,true);
        }
        key.clear();key.observe(vk,true,0,true);assert(!key.take(s));
    }
    std::cout<<"PASS: X1, X2, F4 and OEM keyboard bindings, held key suppression and 800 deduplicated presses\n";
}
"""
# Run the exact movement handler using the SDK's input flag enum. Other
# players and ordinary gameplay must keep their full input.
input_code=read('SpectatorView.h')
body=input_code[input_code.index("    if(!flight.enabled())return;",input_code.index("FlightInput,")):]
body=body[:body.index("\n}")]
sdk=next((build.BUILD/"headers").glob("LeviLamina-26.60.14-*/LeviLamina-26.60.14/src/common/common/mc/input/MoveInputState.h"))
definition=sdk.read_text(encoding="utf8")
flags=definition[definition.index("enum class Flag"):].split("};")[0]+"};"
simulate=r"""
#include <bitset>
struct MoveInputState{
""" + flags + r"""
};
using Key=MoveInputState::Flag;
struct Vec2{float x{},z{};};
template<class T>struct Box:T{
    T& get(){return *this;}
    T* operator->(){return this;}
};
struct Input {
    Box<std::bitset<size_t(Key::Count)>> mFlagValues;
    Box<Vec2> mAnalogMoveVector;
};
struct Raw {Box<Vec2> mRawMove;Box<Input> mRawInput;};
IClientInstance local;
int controller=0;
namespace ll::service{auto getClientInstance(){return &local;}}
struct ClientMoveInputHandler{static int* getMoveInput(IClientInstance&){return &controller;}};
void extract(int const& input,Raw& raw){
""" + body + r"""
}
void checkMovement(){
    Raw raw{};
    auto& mask=raw.mRawInput->mFlagValues;
    mask.set();
    raw.mRawInput->mAnalogMoveVector.x=4;raw.mRawMove.z=1;
    extract(controller,raw);assert(mask.all());
    assert(flight.begin(&local,{0,{1,2,3},{0,0,1}},Clock::now()-50ms));
    int other=0;extract(other,raw);assert(mask.all());
    extract(controller,raw);
    assert(mask.count()==2 && mask.test(size_t(Key::LookCenter)) && mask.test(size_t(Key::BlockSelectDown)));
    assert(raw.mRawInput->mAnalogMoveVector.x==0 && raw.mRawMove.z==0);
    mask.set(size_t(Key::Up));mask.set(size_t(Key::JumpDown));
    extract(controller,raw);
    auto delta=flight.update(&local,0,8,false,Clock::now());
    assert(delta && (*delta)[1]>0 && (*delta)[1]==(*delta)[2] && (*delta)[0]==0);
    flight.stop();
    mask.set();extract(controller,raw);assert(mask.all());
    std::cout<<"PASS: native controls, local owner only, jump, look flags, gamepad axes and release\n";
}
"""
fixture=fixture.replace("int main(){","using namespace std::chrono_literals;\n"+simulate+"\nint main(){checkMovement();")
(build.BUILD/'rig-fixture.cpp').write_text(fixture,encoding='utf8')
build.toolchain()
build.run('clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/utf-8',
          '/I'+str(build.ROOT/'src'),'/I'+str(headers),'rig-fixture.cpp','/Fe:rig-fixture.exe')
build.run(build.BUILD/'rig-fixture.exe')

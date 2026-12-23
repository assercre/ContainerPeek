"""Check the real HUD's texture batching and clipping, without a running game."""
import sys
import subprocess
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build

b = Path('.build')
source = Path("src/Vanilla.h").read_text(encoding="utf8")
test = r"""
#include <cassert>
#include <iostream>
#include "Panel.h"
using namespace peek;
struct GaugeTest {
    using Texture=std::string;
    std::string load(std::string_view id) {return std::string(id);}
    struct Call {std::string t;float x,y,w,h,u,v,du,dv;};
    std::vector<Call> submitted,queued;
    void image(Texture t,float x,float y,float w,float h,float u=0,float v=0,float du=1,float dv=1) {
        assert(w>0 && h>0);
        queued.push_back({t,x,y,w,h,u,v,du,dv});
    }
    void flush() {
        // All quads in one draw use the same bound texture.
        assert(!queued.empty());
        for(auto q:queued) {
            assert(q.t==queued.back().t);
            submitted.push_back(q);
        }
        queued.clear();
    }
"""
test+=source[source.index("    static constexpr std::array"):source.index("    Texture load(")]
test+=source[source.index("    bool gauges("):source.index("};\n} // namespace peek")].replace(
    "if (!base || !hot || !off || !on) return false;", "")
test+=r"""
};
int main() {
    for(int f=0;f<=flameHeight;++f) for(int a=0;a<=arrowWidth;++a) {
        GaugeTest t;
        auto g=arrange(3,650,360,{},true);
        assert(t.gauges(g,{uint8_t(f),uint8_t(a)}) && t.queued.empty());
        assert(t.submitted.size()==2u+bool(f)+bool(a));
        for(auto const& q:t.submitted){
            if (q.x<g.x+25*g.k) {
                assert(q.t.find("flame_")!=std::string::npos);
                assert(std::abs(q.y+q.h-(g.y+g.head+39*g.k))<.001f);
                if (q.t.ends_with("full_image")) {
                    assert(std::abs(q.h-f*g.k)<.001f);
                    assert(std::abs(q.v+q.dv-1)<.001f);
                }
            } else {
                assert(q.t.find("arrow_")!=std::string::npos);
                if(q.t.ends_with("arrow_active")) assert(std::abs(q.w-a*g.k)<.001f);
            }
        }
    }
    std::cout<<"PASS: 345 furnace states, one texture per batch, vertical flame and horizontal arrow\n";
}
"""
(b/"gauge-fixture.cpp").write_text(test,encoding="utf8")
build.toolchain()
subprocess.run(["clang-cl.exe","/nologo","/std:c++20","/EHsc","/MD","/utf-8",
                "/I"+str(Path('src').resolve()),"gauge-fixture.cpp","/Fe:gauge-fixture.exe"],cwd=b,check=True)
subprocess.run([str((b/"gauge-fixture.exe").resolve())],cwd=b,check=True)

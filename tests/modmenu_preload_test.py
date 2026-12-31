"""Exercise the actual client host and pin checks with a temporary empty DLL."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root))
import build

build.toolchain()
out = root / ".build/recheck-live"
out.mkdir(parents=True, exist_ok=True)
json = next((root / ".build/headers").glob("json-*/json-*/single_include"))
client = (root / "src/Client.h").read_text(encoding="utf8")
menu = (root / "src/LamiumMenu.h").read_text(encoding="utf8")
code = r"""
#define NOMINMAX
#define LL_PLAT_C
#include "ToggleKey.h"
#include "ModMenuHost.h"
#include <iostream>
#include <cassert>
using namespace peek;
namespace fs=std::filesystem;
struct Registry {
    bool present=false,enabled=false;
    static Registry& getInstance(){static Registry r;return r;}
    Registry* getMod(std::string_view name){return name=="ModMenuBE"&&present?this:nullptr;}
    bool isEnabled() const {return enabled;}
    fs::path getConfigDir()const{return "registry";}
};
struct Menu {
    LamiumKeys conflicts;
    struct { Layout display;int key=164;} draft;
    Shortcut binding{0,0};
    bool usesFlight()const{return false;}
    void connect(fs::path a,fs::path b){conflicts.connect(a,b);}
"""
code += menu[menu.index("    KeyCheck pinStatus("):menu.index("    void profileApplied(")]
code += r"""
};
struct Host {
    Menu settingsMenu;
    LamiumKeys lamiumKeys;
    KeyCheck currentCheck;
    int lastInspect=-1,activeInspect=0;
    Clock::time_point noticeUntil{};
    void connectIcons(bool){}
"""
code += client[client.index("    void syncHost("):client.index("    void keyEvent(")]
code += r"""
};
int main(){
    auto image=fs::absolute(L"fixture/ModMenuBE.dll");
    auto config=image.parent_path()/"config/config.json";
    Host h;
    auto verify=[&](int key,bool expected) {
        h.syncHost();
        auto pin=h.settingsMenu.pinStatus(key);
        assert(pin.blocked==expected&&h.lamiumKeys.modMenuUses(key)==expected);
        if(expected)assert(pin.message.find("ModMenuBE")!=std::string::npos);
    };
    verify(119,false);
    auto module=LoadLibraryW(image.c_str());
    assert(module&&preloadedModMenuConfig()==config);
    verify(119,true);
    std::ofstream(config)<<R"({"hotkey":119})";
    verify(119,true);verify('Y',false);
    std::ofstream(config)<<R"({"hotkey":120})";
    verify(119,false);verify(120,true);
    auto& registry=Registry::getInstance();
    registry.present=true;
    verify(120,false);
    registry.enabled=true;
    std::ofstream("registry/config.json")<<R"({"hotkey":121})";
    verify(121,true);verify(120,false);
    registry.present=false;
    assert(FreeLibrary(module));
    verify(120,false);verify(119,false);
    std::cout<<"PASS: unloaded, preload default F8, explicit F8, rebind F9, registry disabled/priority, unload, pinStatus + gameplay\n";
}
"""
with tempfile.TemporaryDirectory(dir=out) as tmp:
    work = Path(tmp)
    (work / "fixture/config").mkdir(parents=True)
    (work / "registry").mkdir()
    (work / "stub.cpp").write_text("int fixture=0;\n", encoding="utf8")
    (work / "case.cpp").write_text(code, encoding="utf8")
    env = dict(os.environ, TMP=tmp, TEMP=tmp)
    flags = ["clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/utf-8"]
    subprocess.run([*flags, "/LD", "stub.cpp", "/Fe:fixture/ModMenuBE.dll"], cwd=tmp, env=env, check=True)
    subprocess.run([*flags, f"/I{root / 'src'}", f"/I{json}", "case.cpp", "user32.lib"], cwd=tmp, env=env, check=True)
    subprocess.run([work / "case.exe"], cwd=tmp, env=env, check=True)

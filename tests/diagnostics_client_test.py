"""Offline diagnostics in an isolated directory. Link routes are checked as text only."""
from pathlib import Path
import sys, subprocess, tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import build
src=build.ROOT/'src'
diag=(src/'Diagnostics30.h').read_text(encoding='utf8')
menu=(src/'MenuDiagnostics.inc').read_text(encoding='utf8')
client=(src/'Client.h').read_text(encoding='utf8')
start=client.index('        if(!extra::enabled(a->features,52)')
guard=client[start:client.index('        std::lock_guard lock(mutex);',start)]
assert 'if(i==3 || i==4)ok=diag30::open(i-2)' in menu
for number,suffix in [(1,'issues/new'),(2,'releases')]:
    assert f'action=={number}?L"https://github.com/assercre/ContainerPeek/{suffix}"' in diag
print('PASS: offline checks of issue and release menu destinations',flush=True)
code=r"""
#define NOMINMAX
#define LL_PLAT_C
#include <cassert>
#include <iostream>
#include "Diagnostics30.h"
#include "ExtraWire.h"
using namespace peek;
using namespace std::chrono_literals;
namespace fs=std::filesystem;
namespace peek::extra {
int attempts=0;
void enrich(int,Target,std::optional<Preview>& result,uint64_t,bool){
    if(++attempts>1)return;
    result->extra.add(11,"incomplete");
    result->extra.mark(11,1,2,3,0xff0000);
    result->extra.signal=15;
    throw std::runtime_error("optional reader fixture");
}
}
void readerFailure(){
    int dummy=0;
    auto player=&dummy;
    struct Request {uint64_t features;bool otherChiefBed;} request{extra::bit(52)|extra::bit(11),false};
    auto a=&request;
    std::optional<Target> target=Target{0,1,2,3};
    std::optional<Preview> result=Preview{*target,false,{}};
    result->slots.resize(27);
    auto original=*result;
    wire52::Backoff extraFailures;
    auto sample=[&]{
""" + guard + r"""
    };
    sample();
    assert(extra::attempts==1 && diag30::faults==1 && result && *result==original);
    assert(extraFailures.skip(*target,extraFailures.expires-1ms));
    assert(!extraFailures.skip(*target,extraFailures.expires));
    extraFailures.expires=Clock::time_point::max();
    sample();
    assert(extra::attempts==1);
    extraFailures.expires=Clock::time_point::min();
    sample();
    assert(extra::attempts==2 && diag30::faults==1 && *result==original);
    std::cout<<"PASS: failed optional read retained 27 slots, discarded partial rows, marks and signal, retried after backoff\n";
}
int main(){
    namespace d=diag30;
    auto dir=fs::current_path();
    d::begin(dir);assert(!d::safe && !d::queued && !d::previous);
    readerFailure();
    assert(d::schedule(true) && d::queued && d::schedule(false) && !d::queued);
    assert(d::schedule(true));
    std::ofstream(dir/"status.log")<<"previous-sensitive-example";
    d::begin(dir);
    assert(d::safe && !d::queued && d::previous && !fs::exists(dir/"safe-next.flag"));
    assert(fs::exists(dir/"previous-status.log"));
    auto start=Clock::now();
    menu::timing::hit(menu::timing::Recovery);
    menu::timing::measure(menu::timing::CancelSettings,start,start+125ms);
    for(int i=1;i<=4;++i)for(int j=0;j<3;++j)d::linkSubmitted(i,j,3,true,false);
    for(unsigned i=0;i<perf209::Count;++i){
        perf209::Timer measure{perf209::Section(i),true};
    }
    d::faults=2;
    assert(d::report());
    std::ifstream f(dir/"ContainerPeek-diagnostics.txt");
    std::string report((std::istreambuf_iterator<char>(f)),{});
    f.close();
    for(auto token:{"client LL 26.60.14","ContainerPeek 3.0.0","MC 1.26.60",
                    "safe=1 prior_shutdown_unconfirmed=1 reader_errors=2","CancelCheck 1 125 125 1",
                    "recovered=1","width=4 style=2 mesh=1","UI  1","Box  1","Link  1","HP  1","Mob  1"})
        assert(report.find(token)!=report.npos);
    assert(report.find("previous-sensitive-example")==report.npos && report.find("diag-client-")==report.npos);
    std::cout<<"PASS: isolated client report, privacy, transition counters and 4x3 line styles\n"<<std::flush;
    d::end();d::begin(dir);
    assert(!d::safe && !d::queued && !d::previous && !d::faults);
    for(auto& bucket:perf209::totals)assert(!bucket.count && !bucket.nanos && !bucket.peak);
    assert(perf209::drain().empty());
    d::end();
    assert(!fs::exists(dir/"session.running"));
    {perf209::Timer t{perf209::Menu,true};}
    d::begin({});
    assert(!d::report() && !d::schedule(true) && perf209::drain().empty());
    assert(!perf209::totals[perf209::Menu].count);
    std::cout<<"PASS: one-shot client safe mode, clean shutdown and no stale performance samples\n";
}
"""
build.toolchain()
with tempfile.TemporaryDirectory(prefix="diag-client-",dir=build.BUILD) as tmp:
    out=Path(tmp)
    (out/'check.cpp').write_text(code,encoding='utf8')
    subprocess.run(['clang-cl.exe','/nologo','/std:c++20','/EHsc','/MD','/O2','/utf-8','/I'+str(src),'check.cpp','/Fe:check.exe'],cwd=out,check=True)
    subprocess.run([str(out/'check.exe')],cwd=out,check=True)

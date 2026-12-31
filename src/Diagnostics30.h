#pragma once
#include "PerfSections.h"
#ifdef LL_PLAT_C
#include "MenuTiming.h"
#include "ChestDiagnostics.h"
#endif
#include <filesystem>
#include <fstream>
#ifdef LL_PLAT_C
#include <Windows.h>
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
#endif
namespace peek::diag30 {
namespace fs=std::filesystem;
inline fs::path dir;
inline bool previous=false,queued=false;
inline std::atomic<bool> safe{};
inline std::atomic<unsigned> faults{};
#ifdef LL_PLAT_C
// Count submitted site geometry only, without collecting identifiers or positions.
struct LinkDraws {
    std::atomic<uint64_t> mesh{},rectangles{},both{},solid{};
};
inline std::array<LinkDraws,12> linkDraws{};
inline void linkSubmitted(int width,int style,unsigned marks,bool batched,bool solid)noexcept{
    if(width<1 || width>4 || style<0 || style>2 || !(marks&2))return;
    auto& cell=linkDraws[(width-1)*3+style];
    (solid?cell.solid:batched?cell.mesh:cell.rectangles).fetch_add(1,std::memory_order_relaxed);
    if(marks&1)cell.both.fetch_add(1,std::memory_order_relaxed);
}
#endif
inline bool schedule(bool on)noexcept{
    if(dir.empty())return false;
    try{
        auto flag=dir/"safe-next.flag";
        if(on){
            std::ofstream f(flag);f<<"once\n";f.close();if(!f)return false;
        }else{
            std::error_code ec;fs::remove(flag,ec);if(ec)return false;
        }
        queued=on;return true;
    }catch(...){return false;}
}
// A missing shutdown event is a clue, never proof of a crash. No per-frame I/O.
inline void begin(fs::path const& path)noexcept{
#ifdef LL_PLAT_C
    menu::timing::reset();
    chestdiag::reset();
    for(auto& cell:linkDraws){cell.mesh=0;cell.rectangles=0;cell.both=0;cell.solid=0;}
#endif
    previous=queued=false;safe=false;faults=0;
    // A reload starts a fresh reporting window, including when no writable
    // diagnostic directory is available. Do not carry the last HUD peak over.
    for(auto* group:{&perf209::buckets,&perf209::totals})
        for(auto& b:*group){b.count=0;b.nanos=0;b.peak=0;}
    try{
        dir=path;if(path.empty())return;
        std::error_code ec;
        previous=fs::exists(dir/"session.running",ec);
        auto log=dir/"status.log";
        if(fs::exists(log,ec) && fs::file_size(log,ec)<262144)
            fs::copy_file(log,dir/"previous-status.log",fs::copy_options::overwrite_existing,ec);
        safe=fs::is_regular_file(dir/"safe-next.flag",ec);
        if(safe.load())schedule(false);
        std::ofstream f(dir/"session.running");f<<"ContainerPeek 3.0.1\n";
    }catch(...){dir.clear();}
}
inline std::string metric(unsigned i){
    constexpr char const* names[]={"UI","Box","Link","HP","Mob"};
    if(i>=perf209::Count)return {};
    auto& b=perf209::totals[i];auto n=b.count.load();
    char tmp[110];std::snprintf(tmp,sizeof tmp,"%s  %llu   %.3f / %.3f ms",names[i],
        static_cast<unsigned long long>(n),n?double(b.nanos.load())/n/1e6:0.,double(b.peak.load())/1e6);
    return tmp;
}
inline bool report()noexcept{
    if(dir.empty())return false;
    try{
        std::ofstream f(dir/"ContainerPeek-diagnostics.txt",std::ios::trunc);
        f<<"ContainerPeek 3.0.1 | MC 1.26.60 | win-x64 | "
#ifdef LL_PLAT_C
         <<"client LL 26.60.14\n"
#else
         <<"server LL 26.60.7\n"
#endif
         <<"safe="<<safe.load()<<" prior_shutdown_unconfirmed="<<previous<<" reader_errors="<<faults.load()
         <<"\nsection  samples  mean / peak (ms)\n";
        for(unsigned i=0;i<perf209::Count;++i)f<<metric(i)<<'\n';
#ifdef LL_PLAT_C
        menu::timing::write(f);
        chestdiag::write(f);
        for(size_t i=0;i<linkDraws.size();++i){
            auto& cell=linkDraws[i];
            auto batch=cell.mesh.load(),fallback=cell.rectangles.load();
            auto solid=cell.solid.load();
            if(batch || fallback || solid)
                f<<"village site HUD width="<<i/3+1<<" style="<<i%3<<" mesh="<<batch
                 <<" rectangles="<<fallback<<" solid="<<solid<<" with_outline="<<cell.both.load()<<'\n';
        }
#endif
        // Do not include account names, coordinates, chat, inventories or paths.
        f.close();return bool(f);
    }catch(...){return false;}
}
inline void end()noexcept{
    if(dir.empty())return;
    try{report();std::error_code ec;fs::remove(dir/"session.running",ec);}catch(...){}
}
#ifdef LL_PLAT_C
inline bool open(int action){
    if(action==0 && dir.empty())return false;
    wchar_t const* url=action==1?L"https://github.com/assercre/ContainerPeek/issues/new":
        action==2?L"https://github.com/assercre/ContainerPeek/releases":dir.c_str();
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",url,nullptr,nullptr,SW_SHOWNORMAL))>32;
}
#endif
}

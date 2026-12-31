#pragma once
#include <ll/api/memory/Hook.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>

namespace peek {
// LL's normal HookRegistrar batches the process pause but ignores individual
// failures. Optional integrations must also roll back a partial installation.
template<class... Hooks>
struct OptionalHooks {
    struct Entry {int(*attach)(bool); bool(*detach)(bool);};
    static constexpr Entry entries[]={{Hooks::hook,Hooks::unhook}...};
    static bool change(bool install) {
        std::optional<ll::thread::GlobalThreadPauser> pause;
        if(ll::memory::shouldHookSuspendThreads())pause.emplace();
        size_t n=sizeof...(Hooks);
        if(install) {
            for(n=0;n<sizeof...(Hooks);++n)
                if(entries[n].attach(false)!=0)break;
            if(n==sizeof...(Hooks))return true;
        }
        while(n)entries[--n].detach(false);
        return !install;
    }
};

// The loader log can end at a buffer boundary on a stalled launch. Flush
// short local stage markers outside hook installation, never in a paused scope.
class ClientStartup {
    using Clock=std::chrono::steady_clock;
    Clock::time_point start;
    std::ofstream log;
public:
    void begin(std::filesystem::path const& dir) noexcept {
        try {
            if(dir.empty())return;
            std::error_code ec;
            std::filesystem::create_directories(dir,ec);
            if(ec)return;
            auto path=dir/"startup.log";
            auto size=std::filesystem::file_size(path,ec);
            log.open(path,!ec && size>16384 ? std::ios::trunc : std::ios::app);
            start=Clock::now();
            mark("load");
        }catch(...){}
    }
    void mark(char const* stage,bool last=false) noexcept {
        try {
            if(!log.is_open())return;
            log<<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count()
               <<" ms "<<stage<<'\n'<<std::flush;
            if(last)log.close();
        }catch(...){}
    }
};
} // namespace peek

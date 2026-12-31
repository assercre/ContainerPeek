#include "../src/ConfigBackup.h"
#include <cassert>
#include <iostream>
#include <thread>
#if __has_include(<nlohmann/json.hpp>)
#include "../src/ToggleKey.h"
#endif
#ifdef _WIN32
#include <Windows.h>
#endif

namespace fs=std::filesystem;
namespace backup=peek::configBackup;

static bool removeEmptyFixture(fs::path const& dir){
#ifdef _WIN32
    // A shared handle can keep a deleted file pending, even after an empty
    // enumeration. Retry the atomic empty-directory operation itself. Never
    // delete entries here: a leaked staging file must still fail this test.
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(!RemoveDirectoryW(dir.c_str())){
        auto error=GetLastError();
        bool transient=error==ERROR_DIR_NOT_EMPTY || error==ERROR_SHARING_VIOLATION ||
                       error==ERROR_ACCESS_DENIED || error==ERROR_LOCK_VIOLATION;
        if(!transient || std::chrono::steady_clock::now()>=deadline){
            std::cerr<<"Cannot remove empty fixture "<<dir<<" (Win32 "<<error<<")\n";
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return true;
#else
    return fs::is_empty(dir) && fs::remove(dir);
#endif
}

int main(){
    // Create an isolated, exclusively owned test folder in the test runner's
    // working directory. Do not use the installed mod's config directory.
    fs::path dir="backup-fixture-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if(!fs::create_directory(dir))return 1;
    auto path=dir/"config.json",bak=dir/"config.json.bak";
    auto slots=dir/"preview-slots.json",slotsBak=dir/"preview-slots.json.bak";
    auto bytes=[](fs::path const& file){
        std::string data;
        assert(backup::read(file,data,70000));
        return data;
    };
    std::string first="\xef\xbb\xbf{\r\n  // retained 界面\r\n  \"unknown\":7\r\n}\r\n";
    std::string second="{\"unknown\":7,\"enabled\":false}\n";
    std::string third="{\"unknown\":7,\"enabled\":true}\n";
    assert(backup::replace(path,first,"") && !fs::exists(bak));
    assert(!backup::replace(path,second,"") && !fs::exists(bak));
    assert(backup::replace(path,second,first));
    assert(bytes(path)==second && bytes(bak)==first);
    assert(backup::replace(path,second,second) && bytes(bak)==first);
    assert(!backup::replace(path,third,first)); // external edit since read
    assert(!backup::replace(path,"",second));
    assert(!backup::replace(path,std::string(backup::mainLimit+1,'x'),second));
    assert(bytes(path)==second && bytes(bak)==first);
    assert(backup::replace(path,third,second));
    assert(bytes(path)==third && bytes(bak)==second);
    // The same path cannot be committed twice from one stale snapshot.
    bool a=false,b=false;
    std::thread writer([&]{a=backup::replace(path,first,third);});
    b=backup::replace(path,second,third);
    writer.join();
    assert(a!=b && bytes(bak)==third && bytes(path)==(a?first:second));
    auto current=bytes(path);
    // A blocked backup destination must not cause a fallback in-place write.
    assert(fs::remove(bak) && fs::create_directory(bak));
    assert(!backup::replace(path,third,current) && bytes(path)==current && fs::is_directory(bak));
    assert(fs::remove(bak));
#ifdef _WIN32
    // Reproduce a locked destination at the final replacement, after staging.
    auto lock=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                          nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(lock!=INVALID_HANDLE_VALUE);
    assert(!backup::replace(path,third,current) && bytes(path)==current);
    CloseHandle(lock);
#endif
    assert(backup::replace(path,third,current) && bytes(bak)==current);
    // A damaged empty file is never interpreted as a new, free slot.
    std::ofstream(slots,std::ios::binary).close();
    assert(!backup::replace(slots,first,"") && !fs::exists(slotsBak) && fs::file_size(slots)==0);
    assert(fs::remove(slots));
    auto large=std::string(25000,' ')+"{}\n";
    assert(backup::replace(slots,large,"",70000) && !fs::exists(slotsBak));
    assert(backup::replace(slots,second,large,70000));
    assert(bytes(slotsBak)==large && bytes(slots)==second);
    assert(bytes(path)==third && bytes(bak)==current);
#if __has_include(<nlohmann/json.hpp>)
    // With the client JSON headers available also exercise the real writers.
    assert(!peek::saveVillageLine(path,{'K',0},true));
    assert(bytes(path)==third && bytes(bak)==current);
    assert(peek::saveEnabled(path,{'K',0},false) && bytes(bak)==third);
    auto disabled=bytes(path);
    assert(peek::saveVillageLine(path,{'J',0},false) && bytes(bak)==disabled);
    auto document=nlohmann::json::parse(bytes(path));
    assert(document["enabled"]==false && document["villageLine"]==false &&
           document["creakingLine"]==true && document["unknown"]==7);
    auto hsaKey='H'|(3<<8);
    assert(!peek::saveHsaSwitch(path,'K',true));
    assert(peek::saveHsaSwitch(path,hsaKey,true));
    assert(!peek::saveHsaSwitch(path,hsaKey,true));
    disabled=bytes(path);
    assert(peek::saveHsaSwitch(path,hsaKey,false));
    document=nlohmann::json::parse(bytes(path));
    assert(document["hsa"]==false && document["unknown"]==7 && document["villageLine"]==false);
    std::ofstream(path,std::ios::binary)<<"{broken";
    assert(!peek::saveEnabled(path,{'K',0},true));
    assert(bytes(path)=="{broken" && bytes(bak)==disabled);
    std::cout<<"PASS: shortcut saves, unknown keys and malformed config protection\n";
#endif
    for(auto const& p:{path,bak,slots,slotsBak})assert(fs::remove(p));
    assert(removeEmptyFixture(dir)); // no partials or extra generations
    std::cout<<"PASS: config and slot backups, exact bytes, stale writers, no-op saves, size, lock and cleanup\n";
}

"""Check batching and rollback without installing any real hooks."""
import subprocess
import tempfile
from pathlib import Path

src = Path(__file__).resolve().parents[1] / 'src'
hook = r"""
#pragma once
#include <cassert>
namespace ll {
inline int pauses=0, active=0;
inline bool suspend=true;
namespace thread {
struct GlobalThreadPauser {
 GlobalThreadPauser(){++pauses;assert(!active);++active;}
 ~GlobalThreadPauser(){assert(active==1);--active;}
};
}
namespace memory { inline bool shouldHookSuspendThreads(){return suspend;} }
}
"""
test = r"""
#include "ClientStartup.h"
#include <cassert>
#include <iostream>
#include <vector>
static int failAt=-1;
static std::vector<int> calls;
template<int I> struct TestHook {
 static int hook(bool own) {assert(!own && ll::active==int(ll::suspend));calls.push_back(I);return failAt==I?-1:0;}
 static bool unhook(bool own) {assert(!own && ll::active==int(ll::suspend));calls.push_back(-I);return true;}
};
using Hooks=peek::OptionalHooks<TestHook<1>,TestHook<2>,TestHook<3>,TestHook<4>,TestHook<5>>;
int main(){
 for(bool pause:{true,false}){
  ll::suspend=pause;
  for(int fail=0; fail<=5; ++fail){
   ll::pauses=0; calls.clear();failAt=fail;
   assert(Hooks::change(true)==!fail);
   assert(ll::active==0 && ll::pauses==pause);
   std::vector<int> expect;
   for(int i=1;i<=(fail?fail:5);++i)expect.push_back(i);
   if(!fail){assert(expect==calls);assert(Hooks::change(false));assert(!ll::active && ll::pauses==2*pause);}
   for(int i=fail?fail-1:5; i>0;--i)expect.push_back(-i);
   assert(expect==calls);
  }
 }
 namespace fs=std::filesystem;
 auto path=fs::current_path()/"fake"/"startup.log";
 for(int i=0;i<3;++i){
  peek::ClientStartup trace;
  if(i==1){std::ofstream(path)<<std::string(20000,'x');}
  trace.begin(path.parent_path());trace.mark("waiting");
  std::ifstream f(path);std::string log((std::istreambuf_iterator<char>(f)),{});f.close();
  assert(log.ends_with(" waiting\n") && log.size()<256);
  if(i==2)assert(log.find(" enabled")!=std::string::npos);
  trace.mark("enabled",true);
  auto before=fs::file_size(path);trace.mark("extra");assert(fs::file_size(path)==before);
 }
 peek::ClientStartup bad;bad.begin(path);bad.mark("failed",true);
 std::cout<<"PASS 12 pause and rollback paths, startup marker flush, rotation, retry, close and invalid directory\n";
}
"""
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    header = folder / 'll/api/memory/Hook.h'
    header.parent.mkdir(parents=True)
    header.write_text(hook, encoding='utf-8')
    (folder / 'test.cpp').write_text(test, encoding='utf-8')
    subprocess.run(['clang-cl.exe', '/nologo', '/std:c++20', '/MD', '/O2', '/EHsc',
                    '/utf-8', '/I.', '/I'+str(src), 'test.cpp', '/Fe:test.exe'],
                   cwd=folder, check=True)
    subprocess.run([folder / 'test.exe'], cwd=folder, check=True)

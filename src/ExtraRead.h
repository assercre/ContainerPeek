#pragma once
#include "ScriptChannel.h"
#include "CameraPick.h"
#include "ExtraSignals.h"
#include "ExtraNature.h"
namespace peek::extra {
// The two providers operate only on the owning simulation thread. Keep the
// ordinary preview even if an optional component is absent or throws.
inline void enrich(Player& player,Target t,std::optional<Preview>& p,uint64_t flags,bool showChief=true,bool wide=false){
    if(!flags)return;
    if(flags&((bit(20)-1)&~(bit(8)-1)))try{signals(player,t,p,flags);}catch(...){if(enabled(flags,52))throw;}
    if(flags&((bit(36)-1)&~(bit(20)-1)))try{nature(player,t,p,flags,showChief,wide);}catch(...){if(enabled(flags,52))throw;}
}
}

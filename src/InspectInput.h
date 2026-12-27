#pragma once
#include "Panel.h"
#include <ll/api/event/input/MouseInputEvent.h>
#include <Windows.h>

namespace peek {
// A HUD-local pointer. No OS cursor repositioning, input injection, or changes
// to the game's mouse capture state. The lease expires if rendering stops.
class InspectInput {
    std::mutex lock;
    Pointer point{};
    float invScale=1;
    float width=0,height=0;
    int key=0;
    Clock::time_point until{};
    static bool holding(int vk) {
        if (!vk || !(GetAsyncKeyState(vk)&0x8000) || (GetAsyncKeyState(VK_ESCAPE)&0x8000)) return false;
        DWORD pid=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        return pid==GetCurrentProcessId();
    }
public:
    void reset() {
        std::lock_guard guard(lock);
        key=0;
    }
    std::optional<Pointer> frame(int vk,Grid const& g,float w,float h,float scale,std::optional<Pointer> focus={}) {
        std::lock_guard guard(lock);
        if (!holding(vk)) { key=0; return {}; }
        auto now=Clock::now();
        if (key!=vk || now>=until || w!=width || h!=height) {
            point=focus.value_or(initialPointer(g));
        }
        key=vk; width=w; height=h;
        invScale=std::clamp(scale,.05f,1.f);
        until=now+std::chrono::milliseconds(180);
        return point;
    }
    template<class Active>
    bool feed(ll::event::MouseInputEvent& ev,Active&& active) {
        std::lock_guard guard(lock);
        if (!key || Clock::now()>=until || !holding(key) || !active()) { key=0; return false; }
        int dx=ev.dx(), dy=ev.dy();
        point.x=std::clamp(point.x+dx*invScale,0.f,width-1);
        point.y=std::clamp(point.y+dy*invScale,0.f,height-1);
        // Pass releases through so a button held before inspection cannot stick.
        if (ev.actionButtonId()!=0 && ev.buttonData()==0) { ev.dx()=0; ev.dy()=0; }
        else ev.cancel();
        return dx!=0 || dy!=0;
    }
};
} // namespace peek

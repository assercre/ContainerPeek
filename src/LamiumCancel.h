#pragma once
#include "MenuTiming.h"
namespace peek::menu {
// A foreground Lamium window can finish both edges between two HUD passes
// and consume the game event. Remember real downs on Lamium Cancel or
// inside our standalone modal. Never infer a click from an up alone.
class LamiumCancel {
    Rect target{};
    float width{},height{};
    Clock::time_point armed{},expires{};
    bool pending=false,completed=false,earlyTap=false;
    bool allowHidden=false,needsPair=false;
    Pointer position{};
    Clock::time_point pressed{};
    inline static std::mutex gate;
#ifdef LL_PLAT_C
    inline static HWND window=nullptr;
    inline static HHOOK listener=nullptr;
    inline static LamiumCancel* owner=nullptr;
    static LRESULT CALLBACK observe(int code,WPARAM removed,LPARAM data){
        if(code==HC_ACTION && removed==PM_REMOVE && data){
            auto const& m=*reinterpret_cast<MSG const*>(data);
            if(m.message==WM_LBUTTONDOWN || m.message==WM_LBUTTONDBLCLK || m.message==WM_LBUTTONUP){
                RECT client{};CURSORINFO cursor{sizeof(CURSORINFO)};
                if(m.hwnd && m.hwnd==GetForegroundWindow() && !IsIconic(m.hwnd) &&
                   GetClientRect(m.hwnd,&client) && client.right>0 && client.bottom>0 &&
                   GetTickCount()-m.time<250){
                    bool visible=GetCursorInfo(&cursor) && (cursor.flags&CURSOR_SHOWING);
                    std::lock_guard hold(gate);
                    if(owner && m.hwnd==window){
                        Pointer p{float(short(LOWORD(m.lParam)))*owner->width/client.right,
                                  float(short(HIWORD(m.lParam)))*owner->height/client.bottom};
                        if(m.message==WM_LBUTTONUP){
                            if(visible || owner->allowHidden)owner->released(p);
                        }else owner->record(p,visible);
                    }
                }
            }
        }
        return CallNextHookEx(nullptr,code,removed,data);
    }
#endif
public:
    // The callback holds gate only around this tiny state change. Never
    // access settings, game objects or the render mutex on the window thread.
    void record(Pointer p,bool visible=true){
        completed=earlyTap=false;
        pressed=Clock::now();
        needsPair=!visible;
        pending=(visible || allowHidden) && pressed<expires && target.hit(p);
        if(pending)position=p;
    }
    // Only a missed click is eligible for recovery. Replaying a completed
    // drag as a tap can activate a button after the user has pulled away.
    // A real event or a live drag has already consumed the pending down.
    void released(Pointer p){
        if(!pending)return;
        float dx=p.x-position.x,dy=p.y-position.y;
        if(!target.hit(p) || dx*dx+dy*dy>36.f){
            pending=false;
            timing::hit(timing::DragRejected);
        }else completed=true;
    }
    // An input event for the same physical down can arrive after a tap
    // was recovered. The next native down always starts a new gesture.
    bool duplicateTap(){
        std::lock_guard hold(gate);
        bool duplicate=earlyTap && Clock::now()-pressed<std::chrono::milliseconds(180);
        earlyTap=false;
        return duplicate;
    }
    void clear(){
        std::lock_guard hold(gate);
        // Opening the dialog replaces the entry hitbox before the game
        // necessarily delivers that same click. Preserve its one-shot guard
        // until the next native press, a matching late event or stop().
        expires={};pending=false;
    }
    void stop(){
#ifdef LL_PLAT_C
        HHOOK old=nullptr;
#endif
        {
            std::lock_guard hold(gate);
            expires={};pending=earlyTap=false;
#ifdef LL_PLAT_C
            if(owner==this){owner=nullptr;window=nullptr;old=listener;listener=nullptr;}
#endif
        }
#ifdef LL_PLAT_C
        if(old)UnhookWindowsHookEx(old);
#endif
    }
    void arm(Rect r,float w,float h,bool standalone=false){
#ifdef LL_PLAT_C
        HWND hwnd=GetForegroundWindow();
        // A nonzero, process-owned thread is mandatory. Do not replace the
        // window procedure or intercept/modify any delivered message.
        if(!hwnd || window!=hwnd || owner!=this){
            stop();
            DWORD pid=0;
            auto thread=hwnd?GetWindowThreadProcessId(hwnd,&pid):0;
            if(!thread || pid!=GetCurrentProcessId())return;
            auto next=SetWindowsHookExW(WH_GETMESSAGE,observe,nullptr,thread);
            if(!next)return;
            std::lock_guard hold(gate);
            window=hwnd;listener=next;owner=this;
        }
#endif
        std::lock_guard hold(gate);
        auto now=Clock::now();
        if(now>=expires || allowHidden!=standalone || width!=w || height!=h ||
           target.x!=r.x || target.y!=r.y || target.w!=r.w || target.h!=r.h)
            pending=false;
        allowHidden=standalone;
        target=r;width=w;height=h;armed=now;
        expires=now+std::chrono::milliseconds(720);
    }
    bool waitingForRelease(){
        std::lock_guard hold(gate);
        return pending && !completed && Clock::now()<expires;
    }
    bool take(Rect r,float w,float h,Pointer* actual=nullptr,bool waitForInput=false,bool slowFrame=false,bool requirePair=false){
        std::lock_guard hold(gate);
        bool hit=pending && Clock::now()<expires && width==w && height==h &&
            target.x==r.x && target.y==r.y && target.w==r.w && target.h==r.h;
        if(hit && actual){
            auto age=Clock::now()-pressed;
            // Windows may hide the cursor as Bedrock wakes. Use only a
            // matching native pair in that case, never a stale down alone.
            if(waitForInput && (needsPair || requirePair) && !completed)return false;
            if(waitForInput && age<std::chrono::milliseconds(35)){
                // The native pause screen can already be idle when the
                // dialog opens. Do not require a normal-rate baseline to
                // recover a completed tap across a single slow frame.
                if(!completed || (!slowFrame && Clock::now()-armed<std::chrono::milliseconds(80)))return false;
                // A confirmed down and up would otherwise have to wait a
                // further 100+ ms. Incomplete gestures retain the grace period.
                earlyTap=true;
                timing::hit(timing::FastTap);
            }
            hit=age<std::chrono::milliseconds(350);
            if(hit && waitForInput && completed && (needsPair || requirePair))earlyTap=true;
            if(hit)*actual=position;
        }
        pending=false;
        return hit;
    }
};
} // namespace peek::menu

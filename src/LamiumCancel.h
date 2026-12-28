#pragma once
namespace peek::menu {
// A foreground Lamium window can finish both edges between two HUD passes
// and consume the game event. Remember only a down on the visible Cancel
// button, never infer a click from a release or the async key history bit.
class LamiumCancel {
    Rect target{};
    float width{},height{};
    Clock::time_point expires{};
    bool pending=false;
    inline static std::mutex gate;
#ifdef LL_PLAT_C
    inline static HWND window=nullptr;
    inline static HHOOK listener=nullptr;
    inline static LamiumCancel* owner=nullptr;
    static LRESULT CALLBACK observe(int code,WPARAM removed,LPARAM data){
        if(code==HC_ACTION && removed==PM_REMOVE && data){
            auto const& m=*reinterpret_cast<MSG const*>(data);
            if(m.message==WM_LBUTTONDOWN || m.message==WM_LBUTTONDBLCLK){
                RECT client{};CURSORINFO cursor{sizeof(CURSORINFO)};
                if(m.hwnd && m.hwnd==GetForegroundWindow() && !IsIconic(m.hwnd) &&
                   GetCursorInfo(&cursor) && (cursor.flags&CURSOR_SHOWING) &&
                   GetClientRect(m.hwnd,&client) && client.right>0 && client.bottom>0 &&
                   GetTickCount()-m.time<250){
                    std::lock_guard hold(gate);
                    if(owner && m.hwnd==window){
                        Pointer p{float(short(LOWORD(m.lParam)))*owner->width/client.right,
                                  float(short(HIWORD(m.lParam)))*owner->height/client.bottom};
                        owner->record(p);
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
    void record(Pointer p){
        pending=Clock::now()<expires && target.hit(p);
    }
    void clear(){
        std::lock_guard hold(gate);
        expires={};pending=false;
    }
    void stop(){
#ifdef LL_PLAT_C
        HHOOK old=nullptr;
#endif
        {
            std::lock_guard hold(gate);
            expires={};pending=false;
#ifdef LL_PLAT_C
            if(owner==this){owner=nullptr;window=nullptr;old=listener;listener=nullptr;}
#endif
        }
#ifdef LL_PLAT_C
        if(old)UnhookWindowsHookEx(old);
#endif
    }
    void arm(Rect r,float w,float h){
#ifdef LL_PLAT_C
        HWND hwnd=GetForegroundWindow();
        DWORD pid=0;
        auto thread=hwnd?GetWindowThreadProcessId(hwnd,&pid):0;
        if(!thread || pid!=GetCurrentProcessId()){stop();return;}
        // A nonzero, process-owned thread is mandatory. Do not replace the
        // window procedure or intercept/modify any delivered message.
        if(window!=hwnd || owner!=this){
            stop();
            auto next=SetWindowsHookExW(WH_GETMESSAGE,observe,nullptr,thread);
            if(!next)return;
            std::lock_guard hold(gate);
            window=hwnd;listener=next;owner=this;
        }
#endif
        std::lock_guard hold(gate);
        target=r;width=w;height=h;
        expires=Clock::now()+std::chrono::milliseconds(720);
    }
    bool take(Rect r,float w,float h){
        std::lock_guard hold(gate);
        bool hit=pending && Clock::now()<expires && width==w && height==h &&
            target.x==r.x && target.y==r.y && target.w==r.w && target.h==r.h;
        pending=false;
        return hit;
    }
};
} // namespace peek::menu

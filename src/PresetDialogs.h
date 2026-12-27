#pragma once
#include "Language.h"
#include <Windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <atomic>
#include <array>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"ole32.lib")

namespace peek::menu::presetDialogs {
inline HWND ownerWindow(){
    auto w=GetForegroundWindow();
    DWORD pid{};
    return w && GetWindowThreadProcessId(w,&pid) && pid==GetCurrentProcessId() &&
        !IsIconic(w) && IsWindowEnabled(w)?w:nullptr;
}
// Only shutdown waits. The native dialog may synchronously re-enable its
// owner while closing, so service sent messages without draining input.
inline void waitForClose(HANDLE worker){
    while(MsgWaitForMultipleObjects(1,&worker,FALSE,INFINITE,QS_SENDMESSAGE)==WAIT_OBJECT_0+1){
        MSG msg{};
        PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE|PM_QS_SENDMESSAGE);
    }
}
inline void closeOwnedPopup(HWND root){
    auto popup=GetLastActivePopup(root);
    if(!popup || !IsWindowEnabled(popup))popup=root;
    if(GetWindowThreadProcessId(popup,nullptr)==GetCurrentThreadId())PostMessageW(popup,WM_CLOSE,0,0);
}
inline UINT_PTR CALLBACK fileHook(HWND child,UINT msg,WPARAM,LPARAM data){
    if(msg==WM_INITDIALOG){
        auto ofn=reinterpret_cast<OPENFILENAMEW const*>(data);
        SetWindowLongPtrW(child,GWLP_USERDATA,ofn->lCustData);
        if(!SetTimer(child,1,80,nullptr))PostMessageW(GetParent(child),WM_CLOSE,0,0);
    }else if(msg==WM_TIMER){
        auto flag=reinterpret_cast<std::atomic_bool const*>(GetWindowLongPtrW(child,GWLP_USERDATA));
        if(flag && flag->load())closeOwnedPopup(GetParent(child));
    }else if(msg==WM_DESTROY)KillTimer(child,1);
    return 0;
}
inline std::filesystem::path choose(HWND owner,bool saving,std::atomic_bool const& cancelled){
    if(cancelled || owner!=ownerWindow())return {};
    struct Apartment {
        HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
        ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
    } apartment;
    if(FAILED(apartment.hr))throw std::runtime_error("File dialog initialization");
    std::array<wchar_t,32768> path{};
    if(saving)wcscpy_s(path.data(),path.size(),L"preview-profile.json");
    OPENFILENAMEW ofn{sizeof(OPENFILENAMEW)};
    ofn.hwndOwner=owner;
    ofn.lpstrFile=path.data();
    ofn.nMaxFile=DWORD(path.size());
    ofn.lpstrDefExt=L"json";
    ofn.lpstrFilter=L"ContainerPeek (*.json)\0*.json\0";
    ofn.Flags=OFN_EXPLORER|OFN_ENABLEHOOK|OFN_DONTADDTORECENT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|
        OFN_HIDEREADONLY|(saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    ofn.lpfnHook=fileHook;
    ofn.lCustData=reinterpret_cast<LPARAM>(&cancelled);
    if(cancelled || owner!=ownerWindow())return {};
    if(!(saving?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn))){
        if(CommDlgExtendedError())throw std::runtime_error("File dialog");
        return {};
    }
    return std::filesystem::path(path.data());
}

struct NameBox {
    std::atomic_bool const& cancelled;
    size_t lang;
    wchar_t text[65]{};
    static constexpr int field=101;
    static INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM command,LPARAM param){
        auto* box=reinterpret_cast<NameBox*>(GetWindowLongPtrW(w,DWLP_USER));
        if(msg==WM_INITDIALOG){
            box=reinterpret_cast<NameBox*>(param);
            SetWindowLongPtrW(w,DWLP_USER,param);
            static constexpr wchar_t const* titles[]={L"重命名设置",L"Rename settings",L"設定名の変更",L"설정 이름 변경",L"Đổi tên cài đặt"};
            static constexpr wchar_t const* labels[]={L"设置名称（1–32 个字符）",L"Name (1–32 characters)",L"名前（1～32文字）",L"이름 (1~32자)",L"Tên (1–32 ký tự)"};
            static constexpr wchar_t const* save[]={L"保存",L"Save",L"保存",L"저장",L"Lưu"};
            static constexpr wchar_t const* cancel[]={L"取消",L"Cancel",L"キャンセル",L"취소",L"Hủy"};
            size_t lang=box->lang;
            SetWindowTextW(w,titles[lang]);
            auto control=[w](LPCWSTR cls,LPCWSTR title,int id,DWORD style,int x,int y,int width,int height){
                RECT b{x,y,x+width,y+height};
                MapDialogRect(w,&b);
                auto child=CreateWindowExW(id==field?WS_EX_CLIENTEDGE:0,cls,title,WS_CHILD|WS_VISIBLE|style,
                    b.left,b.top,b.right-b.left,b.bottom-b.top,w,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
                if(child)SendMessageW(child,WM_SETFONT,SendMessageW(w,WM_GETFONT,0,0),TRUE);
                return child;
            };
            if(!control(L"STATIC",labels[lang],-1,SS_LEFT,10,8,200,12) ||
               !control(L"EDIT",box->text,field,WS_TABSTOP|ES_AUTOHSCROLL,10,22,200,17) ||
               !control(L"BUTTON",save[lang],IDOK,WS_TABSTOP|BS_DEFPUSHBUTTON,100,49,52,16) ||
               !control(L"BUTTON",cancel[lang],IDCANCEL,WS_TABSTOP,158,49,52,16) ||
               !SetTimer(w,1,80,nullptr)){
                EndDialog(w,-1);return TRUE;
            }
            SendDlgItemMessageW(w,field,EM_SETLIMITTEXT,64,0);
            SendDlgItemMessageW(w,field,EM_SETSEL,0,-1);
            SendMessageW(w,WM_COMMAND,MAKEWPARAM(field,EN_CHANGE),0);
            SetFocus(GetDlgItem(w,field));
            return FALSE;
        }
        if(!box)return FALSE;
        if(msg==WM_TIMER && box->cancelled){EndDialog(w,IDCANCEL);return TRUE;}
        if(msg==WM_DESTROY){KillTimer(w,1);return FALSE;}
        if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(command)==IDCANCEL)){
            EndDialog(w,IDCANCEL);return TRUE;
        }
        if(msg==WM_COMMAND && (LOWORD(command)==IDOK || (LOWORD(command)==field && HIWORD(command)==EN_CHANGE))){
            int len=GetDlgItemTextW(w,field,box->text,65),chars=0;
            bool visible=false;
            for(int i=0;i<len;++i){
                auto ch=box->text[i];
                if(ch!=L' ' && ch!=L'　')visible=true;
                if(ch<0xdc00 || ch>0xdfff)++chars;
            }
            bool ok=visible && chars<=32 && WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,box->text,len,nullptr,0,nullptr,nullptr)>0;
            EnableWindow(GetDlgItem(w,IDOK),ok);
            if(ok && LOWORD(command)==IDOK)EndDialog(w,IDOK);
            return TRUE;
        }
        return FALSE;
    }
};
inline std::optional<std::string> edit(HWND owner,loc::Lang lang,std::string const& name,std::atomic_bool const& cancelled){
    if(cancelled || owner!=ownerWindow())return {};
    NameBox box{cancelled,size_t(lang)<5?size_t(lang):0};
    if(!name.empty() && !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.c_str(),-1,box.text,65))
        throw std::runtime_error("Profile name");
    // The standard Unicode edit control supports the user's input method.
    struct alignas(DWORD) Template {
        DLGTEMPLATE d{WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_SETFONT|DS_CENTER,0,0,0,0,220,75};
        WORD menu=0,windowClass=0,title=0,points=10;
        wchar_t font[9]=L"Segoe UI";
    } form;
    auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&form.d,owner,NameBox::dialog,reinterpret_cast<LPARAM>(&box));
    if(result==-1)throw std::runtime_error("Rename dialog");
    if(cancelled || result!=IDOK)return {};
    char utf8[129]{};
    if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,box.text,-1,utf8,129,nullptr,nullptr))throw std::runtime_error("Profile name");
    return std::string(utf8);
}
}

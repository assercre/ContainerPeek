#pragma once
// Included after Settings and the menu's Draft. The menu fixture supplies the
// real Settings implementation without linking the game or opening windows.
#include "ToggleKey.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>
#ifdef LL_PLAT_C
#include "PresetDialogs.h"
#endif

namespace peek::menu {
class PresetFiles {
public:
    enum class Result { None,Cancelled,Renamed,Exported,Imported,Failed };
private:
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
    static constexpr char format[]="ContainerPeek.profile/1";
    static constexpr char slotsFormat[]="ContainerPeek.slots/1";
    static constexpr size_t profileLimit=16384,slotsLimit=4*profileLimit+2048;
    // Derived once when opening/saving. Preserve the v1 file schema.
    struct Slot {std::string name;Json document;int enabled=0;};
    static int countTools(extra::Tools const& t){
        int count=0;
        for(int id:AdvancedPage::toolIds)count+=t.on(id);
        return count;
    }
    using Slots=std::array<Slot,4>;
    Slots slots{};
    Path storage;
    std::string previous;
    bool writable=false;
    static bool index(int i){return i>=0 && i<4;}

    static bool validName(std::string const& name){
        if(name.empty() || name.size()>128)return false;
        unsigned count=0;
        bool visible=false;
        for(unsigned char c:name){
            if(c<32 || c==127)return false;
            if((c&0xc0)!=0x80 && ++count>32)return false;
            if(c!=' ')visible=true;
        }
        if(!visible)return false;
        // Match the strict UTF-8 encoder used when saving a slot.
        try{(void)Json(name).dump();return true;}catch(...){return false;}
    }
    static Json encode(Draft const& draft,Shortcut binding){
        Json doc={{"format",format}};
        Settings::writeValues(doc,draft.display,draft.key,binding.key,binding.mods);
        return doc;
    }
    static bool decode(Json doc,Draft& draft,Shortcut& binding){
        if(!doc.is_object() || !doc.contains("format") || doc["format"]!=format)return false;
        Settings temp;
        temp.apply(doc);
        Json valid={{"format",format}};
        Settings::writeValues(valid,temp.layout,temp.inspectKey,temp.toggleKey,temp.toggleModifiers);
        // Legacy profiles kept a search query and two retired flags. All
        // other fields must still survive the canonical read/write round trip.
        if(auto it=doc.find("toolkit");it!=doc.end() && it->is_object()){
            if(auto v=it->find("search");v!=it->end() && v->is_string())it->erase(v);
            if(auto v=it->find("flags");v!=it->end() && v->is_number_unsigned())
                *v=v->get<uint64_t>()&~extra::retiredTools;
            // These local switches are omitted when off. Also accept explicit false.
            for(auto key:{"showChiefBed","preferPreviewHealth","overheadHealth"})
                if(auto v=it->find(key);v!=it->end() && v->is_boolean() && !v->get<bool>())it->erase(v);
            if(!valid.contains("toolkit"))valid["toolkit"]=Settings::toolkitValues(temp.layout.tools);
        }
        if(!doc.contains("cameraMode") && !doc.contains("flightSpeed") && !doc.contains("flightKey")){
            valid.erase("cameraMode");valid.erase("flightSpeed");valid.erase("flightKey");
            temp.layout.cameraMode=draft.display.cameraMode;
            temp.layout.flightSpeed=draft.display.flightSpeed;
            temp.layout.flightKey=draft.display.flightKey;
        }
        if(!doc.contains("creakingLine"))valid.erase("creakingLine");
        if(!doc.contains("creakingColor") && !doc.contains("heartColor")){
            valid.erase("creakingColor");valid.erase("heartColor");
            temp.layout.creakingColor=draft.display.creakingColor;
            temp.layout.heartColor=draft.display.heartColor;
        }
        if(!doc.contains("villageKey")){
            valid.erase("villageKey");
            temp.layout.villageKey=draft.display.villageKey;
        }
        auto const& l=temp.layout;
        Shortcut next{temp.toggleKey,temp.toggleModifiers};
        if(doc!=valid || (l.villageKey && !validFlightKey(l.villageKey)) ||
           (l.flightKey && !validFlightKey(l.flightKey)) || (l.pinKey && !Shortcut{l.pinKey,0}.valid()) ||
           (next.key && !next.valid()))return false;
        temp.layout.language=draft.display.language;
        draft={temp.layout,temp.inspectKey};
        binding=next;
        return true;
    }
    static bool validProfile(Json const& doc){
        Draft draft;Shortcut binding;
        return decode(doc,draft,binding);
    }
    static bool jsonFile(Path const& path){
        auto ext=path.extension().wstring();
        for(auto& c:ext)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
        return ext==L".json";
    }
    // Missing files are permitted only on first save. An existing empty,
    // unreadable or malformed file must never be treated as a free slot.
    static bool read(Path const& path,size_t limit,std::string& data,bool missing=false){
        data.clear();
        std::error_code ec;
        auto s=std::filesystem::symlink_status(path,ec);
        if(s.type()==std::filesystem::file_type::not_found)
            return missing && (!ec || ec==std::errc::no_such_file_or_directory);
        if(ec || !std::filesystem::is_regular_file(s))return false;
        auto n=std::filesystem::file_size(path,ec);
        if(ec || !n || n>limit)return false;
        std::ifstream in(path,std::ios::binary);
        data.resize(size_t(n));
        return bool(in.read(data.data(),std::streamsize(n))) && in.peek()==EOF && !in.bad();
    }
    static Json parse(std::string const& data){
        return Json::parse(data,[](int depth,Json::parse_event_t,Json&){
            if(depth>32)throw std::invalid_argument("Profile nesting");
            return true;
        },false);
    }
    // Stage a sibling exclusively. Check the previous bytes again before
    // committing, so stale menu state cannot replace a newer external edit.
    static bool replace(Path const& path,std::string const& data,std::string const& prior,
                        size_t limit,std::atomic_bool const* cancelled=nullptr){
        if(data.empty() || data.size()>limit || (cancelled && cancelled->load()))return false;
        auto tmp=path;
        tmp+="."+std::to_string(Clock::now().time_since_epoch().count())+".tmp";
#ifdef _WIN32
        FILE* f=nullptr;
        if(_wfopen_s(&f,tmp.c_str(),L"wbx")!=0)return false;
#else
        FILE* f=std::fopen(tmp.c_str(),"wbx");
#endif
        if(!f)return false;
        struct Cleanup {
            Path const& path;
            bool armed=true;
            ~Cleanup(){if(armed){std::error_code ec;std::filesystem::remove(path,ec);}}
        } cleanup{tmp};
        bool ok=std::fwrite(data.data(),1,data.size(),f)==data.size();
        if(std::fclose(f)!=0 || !ok)return false;
        std::string current;
        if(!read(path,limit,current,true) || current!=prior || (cancelled && cancelled->load()))return false;
        std::error_code ec;
        std::filesystem::rename(tmp,path,ec);
        cleanup.armed=bool(ec);
        return !ec;
    }
    static bool writeProfile(Path const& path,Json const& doc,std::atomic_bool const* cancelled=nullptr){
        std::string prior;
        if(!jsonFile(path) || !validProfile(doc) || !read(path,profileLimit,prior,true) ||
           (!prior.empty() && !validProfile(parse(prior))))return false;
        return replace(path,doc.dump(2)+"\n",prior,profileLimit,cancelled);
    }
    static bool readProfile(Path const& path,Json& doc){
        std::string data;
        if(!jsonFile(path) || !read(path,profileLimit,data))return false;
        doc=parse(data);
        return doc.is_object();
    }
    bool commit(Slots next){
        if(!writable)return false;
        Json rows=Json::array();
        for(auto const& slot:next){
            if(slot.document.is_null())rows.push_back(nullptr);
            else rows.push_back(Json{{"name",slot.name},{"profile",slot.document}});
        }
        auto text=Json{{"format",slotsFormat},{"slots",std::move(rows)}}.dump()+"\n";
        if(!replace(storage,text,previous,slotsLimit))return false;
        previous=std::move(text);
        slots=std::move(next);
        return true;
    }
public:
    bool open(Path const& config)try{
        slots={};writable=false;previous.clear();
        if(config.empty())return false;
        storage=config.parent_path()/"preview-slots.json";
        if(!read(storage,slotsLimit,previous,true))return false;
        if(!previous.empty()){
            auto doc=parse(previous);
            if(!doc.is_object() || doc.size()!=2 || !doc.contains("format") || doc["format"]!=slotsFormat ||
               !doc.contains("slots") || !doc["slots"].is_array() || doc["slots"].size()!=4)return false;
            Slots checked{};
            for(size_t i=0;i<4;++i){
                auto& row=doc["slots"][i];
                if(row.is_null())continue;
                if(!row.is_object() || row.size()!=2 || !row.contains("name") || !row["name"].is_string() ||
                   !row.contains("profile"))return false;
                auto name=row["name"].get<std::string>();
                if(!name.empty() && !validName(name))return false;
                Draft preview; Shortcut key;
                if(!decode(row["profile"],preview,key))return false;
                checked[i]={std::move(name),std::move(row["profile"]),countTools(preview.display.tools)};
            }
            slots=std::move(checked);
        }
        writable=true;
        return true;
    }catch(...){return false;}
    bool filled(int i)const{return index(i) && !slots[i].document.is_null();}
    std::string const& name(int i)const{
        static std::string const empty;
        return index(i)?slots[i].name:empty;
    }
    int enabledCount(int i)const{return filled(i)?slots[i].enabled:0;}
    bool eraseSlot(int i)try{
        if(!filled(i) || !writable || busy())return false;
        auto copy=slots;
        copy[i]={};
        return commit(std::move(copy));
    }catch(...){return false;}
    bool save(int i,Draft const& draft,Shortcut binding)try{
        if(!index(i) || !writable || busy())return false;
        auto profile=encode(draft,binding);
        if(!validProfile(profile))return false;
        auto copy=slots;
        copy[i].document=std::move(profile);copy[i].enabled=countTools(draft.display.tools);
        return commit(std::move(copy));
    }catch(...){return false;}
    bool rename(int i,std::string label)try{
        if(!filled(i) || !writable || busy() || !validName(label))return false;
        if(label==slots[i].name)return true;
        auto copy=slots;
        copy[i].name=std::move(label);
        return commit(std::move(copy));
    }catch(...){return false;}
    bool load(int i,Draft& draft,Shortcut& binding)const try{
        return filled(i) && !busy() && decode(slots[i].document,draft,binding);
    }catch(...){return false;}
    static bool exportTo(Path const& path,Draft const& draft,Shortcut binding)try{
        return writeProfile(path,encode(draft,binding));
    }catch(...){return false;}
    static bool importFrom(Path const& path,Draft& draft,Shortcut& binding)try{
        Json doc;
        return readProfile(path,doc) && decode(std::move(doc),draft,binding);
    }catch(...){return false;}

private:
    // The worker owns no pointer to menu state. The sole consumer is the
    // game thread, which collects the completed operation on a later frame.
    struct Request {
        Result action{},result=Result::None;
        int slot=-1;
        std::string name;
        Json profile;
        std::atomic_bool cancelled=false,done=false;
    };
    std::unique_ptr<Request> current;
#ifdef LL_PLAT_C
    std::thread worker;
#endif
    static void selected(Request& r,Path const& path)try{
        if(r.cancelled || path.empty()){r.result=Result::Cancelled;return;}
        bool ok=r.action==Result::Exported?writeProfile(path,r.profile,&r.cancelled):readProfile(path,r.profile);
        r.result=ok?r.action:Result::Failed;
    }catch(...){r.result=Result::Failed;}
    bool start(Result action,int slot,loc::Lang lang,Json doc={})try{
        if(busy())return false;
#ifdef LL_PLAT_C
        // The previous page may have been dismissed before it could poll.
        // A cancelled worker can only finish its own private request.
        if(current){
            if(!current->done.load(std::memory_order_acquire))return false;
            if(worker.joinable())worker.join();
            current.reset();
        }
#endif
        auto task=std::make_unique<Request>();
        task->action=action;task->profile=std::move(doc);task->slot=slot;
        if(action==Result::Renamed)task->name=name(slot);
#ifdef LL_PLAT_C
        HWND owner=presetDialogs::ownerWindow();
        if(!owner)return false;
        worker=std::thread([r=task.get(),owner,lang]{
            try{
                if(r->action==Result::Renamed){
                    auto text=presetDialogs::edit(owner,lang,r->name,r->cancelled);
                    if(text){r->name=std::move(*text);r->result=Result::Renamed;}
                    else r->result=Result::Cancelled;
                }else{
                    auto path=presetDialogs::choose(owner,r->action==Result::Exported,r->cancelled);
                    selected(*r,path);
                }
            }catch(...){r->result=Result::Failed;}
            r->done.store(true,std::memory_order_release);
        });
#endif
        current=std::move(task);
        return true;
    }catch(...){return false;}
public:
    ~PresetFiles(){stop();}
    bool busy()const{return current && !current->cancelled.load();}
    bool beginRename(int i,loc::Lang lang){
        return filled(i) && start(Result::Renamed,i,lang);
    }
    bool beginExport(Draft const& draft,Shortcut binding)try{
        return start(Result::Exported,-1,draft.display.language,encode(draft,binding));
    }catch(...){return false;}
    bool beginImport(){return start(Result::Imported,-1,loc::Lang::Chinese);}
    void cancel(){
        if(current)current->cancelled=true;
#ifndef LL_PLAT_C
        current.reset();
#endif
    }
    void stop(){
        cancel();
#ifdef LL_PLAT_C
        if(worker.joinable()){
            presetDialogs::waitForClose(worker.native_handle());
            worker.join();
        }
#endif
        current.reset();
    }
    Result poll(Draft& draft,Shortcut& binding)try{
        if(!current || !current->done.load(std::memory_order_acquire))return Result::None;
#ifdef LL_PLAT_C
        if(worker.joinable())worker.join();
#endif
        auto task=std::move(current);
        if(task->cancelled)return Result::Cancelled;
        if(task->result==Result::Imported && !decode(std::move(task->profile),draft,binding))return Result::Failed;
        if(task->result==Result::Renamed && !rename(task->slot,std::move(task->name)))return Result::Failed;
        return task->result;
    }catch(...){return Result::Failed;}
#ifndef LL_PLAT_C
    // Deterministic menu fixtures. No native dialog code in this build.
    void testPick(Path const& path){
        if(current && current->action!=Result::Renamed){selected(*current,path);current->done=true;}
    }
    void testName(std::string text){
        if(current && current->action==Result::Renamed){
            current->name=std::move(text);current->result=Result::Renamed;current->done=true;
        }
    }
    void testCancel(){if(current){current->result=Result::Cancelled;current->done=true;}}
#endif
};
}

#pragma once
#include "VillagePins.h"
#include "VillageRoster.h"
#include "ToggleKey.h"

namespace peek::village {
// No screen hook or clipboard polling. Only a foreground paste shortcut
// on an identified resident can call this, with local notes explicitly on.
inline std::string clipboardNote(){
    if(!menu::foregroundGame() || !OpenClipboard(nullptr))return {};
    std::string text;
    if(auto handle=GetClipboardData(CF_UNICODETEXT)){
        size_t cap=std::min<size_t>(49,GlobalSize(handle)/sizeof(wchar_t));
        if(auto raw=static_cast<wchar_t const*>(GlobalLock(handle))){
            size_t n=0;
            while(n<cap && raw[n])++n;
            char utf8[96]{};
            int bytes=n && n<cap?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw,int(n),utf8,96,nullptr,nullptr):0;
            GlobalUnlock(handle);
            CloseClipboard();
            if(bytes>0)text.assign(utf8,size_t(bytes));
            return text;
        }
    }
    CloseClipboard();
    return text;
}
struct Watch {
    TogglePress pin,write,erase,releaseTarget,releasePerson,releaseAll;
    bool dropTarget=false;
    bool specialNow=false,addedResident=false;
    Roster roster;
    Notes notes;
    std::array<std::string,5> rows{};
    size_t count{};
    Clock::time_point next{};
    uint64_t aimed{};
    loc::Lang language{};
    bool showNotes=false;
    uint64_t activePreview=0;
    bool matches(int key)const{return pin.matches(key) || write.matches(key) || erase.matches(key) ||
        releaseTarget.matches(key) || releasePerson.matches(key) || releaseAll.matches(key);}
    void observe(int key,bool down,int mods,bool playing){
        pin.observe(key,down,mods,playing);
        write.observe(key,down,mods,playing);
        erase.observe(key,down,mods,playing);
        for(auto* gate:{&releaseTarget,&releasePerson,&releaseAll})gate->observe(key,down,mods,playing);
    }
    void reconcile(int key,bool held){
        pin.reconcile(key,held);write.reconcile(key,held);erase.reconcile(key,held);
        for(auto* gate:{&releaseTarget,&releasePerson,&releaseAll})gate->reconcile(key,held);
    }
    void reset(){
        dropTarget=false;releaseTarget.clear();releasePerson.clear();releaseAll.clear();
        addedResident=specialNow=false;pin.clear();write.clear();erase.clear();
        pinned.clear();activePreview=0;roster={};notes={};rows={};count=aimed=0;next={};
    }
    static ResidentKey identity(Actor* actor,int dim){
        if(!actor || !actor->isInWorld() || !actor->isAlive() || !actor->hasUniqueID() ||
           int(actor->getDimensionId())!=dim || !villager(types::base(actor->getTypeName())))return {};
        return {actor->getRuntimeID().rawID,actor->getOrCreateUniqueID().rawID};
    }
    // A frozen HUD card must not hide a second villager selected with the
    // roster shortcut. Never inspect off-ray actors or unselected passers-by.
    ResidentKey rosterTarget(Level& level,Sight const& sight,uint64_t primary)const{
        if(!roster.count || sight.dim!=roster.dim || !sight.direct ||
           sight.direct->dim!=sight.dim || !entityTarget(*sight.direct))return {};
        auto runtime=runtimeId(*sight.direct);
        if(!runtime || runtime==primary)return {};
        for(size_t i=0;i<roster.count;++i){
            auto key=roster.entries[i];
            if(key.runtime!=runtime)continue;
            auto* actor=level.getRuntimeEntity(ActorRuntimeID{runtime},false);
            if(identity(actor,sight.dim)==key && !actor->isInvisible())return key;
        }
        return {};
    }
    std::array<float,4> card{};
    static void show(MinecraftUIRenderContext& ui,float w,float h,std::array<std::string,5> const& rows,size_t count,size_t offset=0,std::array<float,4>* bounds=nullptr,Layout::Anchor const* anchor=nullptr){
        if(!count || w<120 || h<120)return;
        float x=5,y=38.f+14.f*offset+(offset?6.f:0.f);
        if(anchor)y=anchor->top(h,14.f*count+4,y);
        if(y+22>h)return;
        count=std::min(count,size_t((h-y-8)/14));
        float widest=0;
        for(size_t i=0;i<count;++i)widest=std::max(widest,loc::width(rows[i]));
        float width=std::min(w*.52f,std::clamp(widest+9,134.f,344.f));
        if(anchor)x=anchor->left(w,width);
        if(bounds)*bounds={x,x+width,y,y+14.f*count+4};
        if(anchor)panelStyle::draw<mce::Color>(ui,x,y,width,14.f*count+4,panelStyle::lock);
        else ui.fillRectangle({x,x+width,y,y+14.f*count+4},mce::Color(0x101b23u),.82f);
        ui.flushImages(mce::Color{1,1,1,1},1.f,HashedString{"ui_fillColor"});
        auto align=ui::TextAlignment::Left;
        CaretMeasureData caret{-1,false};
        for(size_t i=0;i<count;++i){
            auto size=std::min(1.f,(width-8)/std::max(1.f,loc::width(rows[i])));
            TextMeasureData style{size,0.f,false,false,true,align};
            ui.drawDebugText({x+4,x+width-4,y+4,y+17},std::string(rows[i]),mce::Color(anchor?panelStyle::ink:0xe3f8e6u),1.f,align,style,caret);
            y+=14;
        }
        ui.flushText(0,std::nullopt);
    }
    void frame(MinecraftUIRenderContext& ui,Level& level,Sight const& sight,float w,float h,Settings const& settings,
               LamiumKeys const& conflicts,Clock::time_point now,auto notify,uint64_t fixed=0,bool hasTarget=false,int firstRow=0,std::optional<Point> playerPosition={}){
        auto const& l=settings.layout;
        auto const& v=l.village;
        auto command=[&](int i){return Shortcut::unpack(l.actions.resident(i,l.pinKey));};
        card={};addedResident=specialNow=dropTarget=false;
        Shortcut track=l.focus.special?command(0):Shortcut{0},paste=v.notes?command(1):Shortcut{0},remove=v.notes?command(2):Shortcut{0};
        pin.bind(track);write.bind(paste);erase.bind(remove);
        bool pinNow=pin.take(track),pasteNow=write.take(paste),deleteNow=erase.take(remove);
        Shortcut clearOne=track.key?command(3):Shortcut{0};
        Shortcut unpin=track.key?command(4):Shortcut{0};
        Shortcut clearAll=track.key?command(5):Shortcut{0};
        releaseTarget.bind(clearOne);releasePerson.bind(unpin);releaseAll.bind(clearAll);
        bool drop=releaseTarget.take(clearOne),single=releasePerson.take(unpin),all=releaseAll.take(clearAll);
        bool action=pinNow || pasteNow || deleteNow || drop || single || all;
        if(!track.key || !l.filters.allows("villager_v2",true))roster.count=0;
        if(!v.notes && showNotes)notes={};
        if(roster.dim!=sight.dim){roster.enter(sight.dim);pinned.clear(sight.dim);next={};count=0;}
        if(fixed!=activePreview){activePreview=fixed;next={};}
        if(!action && !roster.count && !v.notes && !fixed){
            if(count){std::lock_guard lock(pinned.mutex);pinned.count=0;}
            count=aimed=0;showNotes=false;return;
        }
        auto contact=(v.notes || action) && sight.direct && entityTarget(*sight.direct) &&
                      sight.direct->dim==sight.dim?runtimeId(*sight.direct):uint64_t{};
        if(now<next && !action && contact==aimed && language==l.language && showNotes==v.notes){
            show(ui,w,h,rows,count,firstRow,&card);return;
        }
        next=now+std::chrono::milliseconds(150);aimed=contact;language=l.language;showNotes=v.notes;
        auto get=[&](uint64_t runtime)->Actor*{
            if(!runtime)return nullptr;
            auto a=level.getRuntimeEntity(ActorRuntimeID{runtime},false);
            return a && a->getRuntimeID().rawID==runtime && l.filters.allows(types::actorDisplayId(*a),true)?a:nullptr;
        };
        auto selected=identity(get(contact),sight.dim);
        if(v.notes && selected.id && !notes.loaded)notes.open(settings.file,level.getLevelId());
        if(action){
            auto report=[&](int i){
                constexpr loc::Phrase messages[]={
                    {"","已固定村民","Villager pinned","村人を固定","주민 고정","Đã ghim dân làng"},
                    {"","已取消固定","Unpinned","固定解除","고정 해제","Đã bỏ ghim"},
                    {"","村民未加载","Villager unloaded","村人未読込","주민 로드 안 됨","Dân làng chưa tải"},
                    {"","请对准村民","Aim at a villager","村人を選択","주민을 조준","Hãy nhắm vào dân làng"},
                    {"","已保存本地备注","Local note saved","メモ保存","메모 저장","Đã lưu ghi chú"},
                    {"","已删除备注","Note removed","メモ削除","메모 삭제","Đã xóa ghi chú"},
                    {"","备注不可用，请复制 1–24 字单行文本","Copy 1–24 characters on one line","1～24文字を1行でコピー","한 줄 1~24자 복사","Sao chép 1–24 ký tự một dòng"},
                    {"","备注未更改，请检查本地文件","Note unchanged. Check file.","未変更。ファイルを確認","변경 없음. 파일 확인","Chưa đổi. Kiểm tra tệp"},
                    {"","快捷键冲突","Shortcut conflict","キー競合","단축키 충돌","Trùng phím"},
                    {"","备注只保留到退出世界","Note kept for this session","このセッションのみ保存","이번 세션만 저장","Ghi chú chỉ lưu trong phiên"},
                    {"","已清空固定村民","All villager pins cleared","村人の固定を全解除","주민 고정 모두 해제","Đã bỏ ghim mọi dân làng"},
                    {"","对准村民可固定，再按可移除","Aim at a villager to pin or unpin","同じ村人で再度押すと解除","같은 주민에게 다시 누르면 해제","Nhắm dân làng để ghim hoặc bỏ ghim"}
                };
                notify(std::string(messages[i].get(language)));
            };
            auto chord=pinNow?track:pasteNow?paste:deleteNow?remove:drop?clearOne:single?unpin:clearAll;
            auto changed=[&](char const* label,size_t n){notify(loc::text(label,language)+"  "+std::to_string(n));};
            if(!menu::foregroundGame() || chord==Shortcut{settings.toggleKey,settings.toggleModifiers} ||
               (!chord.mods && (chord.key==l.villageKey || chord.key==l.flightKey || chord.key==l.pinKey)) ||
               conflicts.check(chord,settings.inspectKey).blocked)report(8);
            else if(drop || all || (pinNow && !sight.direct)){
                // Keep the villager when clearing an individual lock.
                dropTarget=true;
                auto n=all?roster.count:0;
                if(all)roster.count=0;
                changed(all?"已清空特殊锁定":"已取消目标",n+size_t(hasTarget));
            }else if(single){
                if(!selected.id)report(3);
                else changed("已移除村民",roster.remove(selected)?1:0);
            }
            else if(pinNow && !selected.id){specialNow=true;}
            else if(!selected.id)report(pinNow?11:3);
            else if(pinNow){
                int status=roster.toggle(selected);
                addedResident=status>0;
                if(status<0)changed("已移除村民",1);else report(status?0:2);
            }else{
                auto note=pasteNow?clipboardNote():std::string{};
                if(pasteNow && !noteOK(note))report(6);
                else if(!notes.edit(selected.id,note,deleteNow))report(7);
                else report(deleteNow?5:notes.file.empty()?9:4);
            }
        }
        count=0;
        bool seen=false;
        std::array<ResidentKey,5> keys{};
        size_t n=roster.count;
        std::copy_n(roster.entries.begin(),n,keys.begin());
        if(fixed){
            auto id=identity(get(fixed),sight.dim);
            if(id.id && std::find(keys.begin(),keys.begin()+n,id)==keys.begin()+n)keys[n++]=id;
        }
        {
        std::lock_guard lock(pinned.mutex);
        pinned.sync(keys.data(),n);
        for(size_t i=0;i<n;++i){
            auto const key=keys[i];
            auto& row=pinned.rows[i];
            auto a=get(key.runtime);
            auto& text=rows[count++];
            text=row.title(language)+"   ";
            row.loaded=identity(a,sight.dim)==key;
            if(row.loaded){
                auto job=jobOf(*a);auto pos=a->getFeetBlockPos();
                row.jobId=int(job);
                auto const& player=playerPosition?*playerPosition:sight.eye;
                row.distance=std::hypot(pos.x+.5-player[0],pos.y-player[1],pos.z+.5-player[2]);
                row.job=loc::text(job<std::size(jobs)?jobs[job]:"职业未知",language);
                row.position=std::to_string(pos.x)+" "+std::to_string(pos.y)+" "+std::to_string(pos.z);
                text+=row.job+"   "+row.position;
                if(l.focus.town && row.population){
                    text+="   "+std::to_string(row.population)+loc::text("人",language);
                    if(!row.center.empty())text+="   "+loc::text("村庄中心",language)+" "+row.center;
                    else if(row.area.valid()){
                        auto middle=row.area.iron().lo;
                        text+="   "+loc::text("村庄中心",language)+" "+std::to_string(middle.x+8)+" "+
                              std::to_string(middle.y+6)+" "+std::to_string(middle.z+8);
                    }
                }
                seen|=key==selected;
            }else{text+=loc::text("村民未加载",language);row.position.clear();row.distance=-1.;}
            row.note=v.notes?std::string(notes.get(key.id)):std::string{};
            if(!row.note.empty())text+="   "+row.note;
        }
        }
        if(n && track.key){
            constexpr loc::Phrase release{"","移除","Remove","解除","해제","Gỡ"};
            auto key=unpin.key?unpin:track;
            // Main preview pins are independent of the special roster.
            if(roster.count)rows[0]+="   ·  "+key.name()+" "+std::string(release.get(language));
        }
        if(count<rows.size() && v.notes && !seen && selected.id && !notes.get(selected.id).empty())
            rows[count++]=loc::text("村民",language)+"   "+notes.get(selected.id);
        show(ui,w,h,rows,count,firstRow,&card);
    }
};
}

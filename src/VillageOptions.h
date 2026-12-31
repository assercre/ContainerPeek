#pragma once
#include "Language.h"
#include <algorithm>
#include <string>

namespace peek::village {
struct Options {
    bool bedLink=true,jobLink=true,residentBox=true;
    bool panel=false,bounds=false,iron=false,notes=false;
    int style=0,stationLimit=16;
    bool summary()const{return panel || bounds || iron;}
    bool operator==(Options const&)const=default;
    bool on(int i)const{
        switch(i){
        case 0:return bedLink;case 1:return jobLink;case 2:return residentBox;
        case 3:return true;case 4:return panel;case 5:return bounds;
        case 6:return iron;case 7:return stationLimit!=0;case 9:return notes;
        default:return false;
        }
    }
    void change(int i,int wheel){
        if(wheel && i!=3 && i!=7)return;
        switch(i){
        case 0:bedLink=!bedLink;break;
        case 1:jobLink=!jobLink;break;
        case 2:residentBox=!residentBox;break;
        case 3:style=(style+(wheel<0?2:1))%3;break;
        case 4:panel=!panel;break;
        case 5:bounds=!bounds;break;
        case 6:iron=!iron;break;
        case 7:stationLimit=wheel?std::clamp(stationLimit+wheel,0,64):stationLimit>=64?0:4*(1+stationLimit/4);break;
        case 9:notes=!notes;break;
        }
    }
};
inline constexpr loc::Phrase controls[]={
    {"","床位连线","Bed link","ベッド線","침대 연결선","Nối giường"},
    {"","工作站连线","Workstation link","職業ブロック線","작업대 연결선","Nối trạm làm việc"},
    {"","村民与嘎枝描边","Villager & Creaking outlines","村人とクリーキングの枠","주민과 크리킹 테두리","Viền dân làng và Creaking"},
    {"","连线样式","Line style","線の種類","선 스타일","Kiểu đường"},
    {"","村庄面板","Village panel","村パネル","마을 패널","Bảng làng"},
    {"","村庄边界","Village bounds","村の境界","마을 경계","Ranh giới làng"},
    {"","刷铁机范围","Iron farm area","製鉄所の範囲","철 농장 범위","Vùng trại sắt"},
    {"","工作站距离预警","Distant station","職場の距離警告","작업대 거리 경고","Cảnh báo trạm xa"},
    {"","特殊锁定","Special lock","特殊固定","특수 잠금","Khóa đặc biệt"},
    {"","本地备注","Local notes","ローカルメモ","로컬 메모","Ghi chú cục bộ"},
    {"","实线","Solid","実線","실선","Liền"},
    {"","虚线","Dashed","破線","점선","Đứt"},
    {"","双线","Double","二重線","이중선","Đôi"},
    {"","关闭","Off","オフ","끄기","Tắt"},
    {"","开启","On","オン","켜기","Bật"},
    {"","更换村民会替换当前锁定，再按同一村民解除。","Select another villager to replace, or the same one to release.","別の村人で切替、同じ村人で解除。","다른 주민을 고르면 교체하고 같은 주민을 고르면 해제해요.","Chọn dân làng khác để thay, chọn lại để bỏ ghim."},
    {"","粘贴备注，最多 24 字。","Paste a note of up to 24 characters.","メモを貼り付け（24字まで）。","메모 붙여넣기 (최대 24자).","Dán ghi chú tối đa 24 ký tự."},
    {"","删除备注","Delete note","メモ削除","메모 삭제","Xóa ghi chú"},
    {"","点击循环切换，滚轮微调。距离为直线距离，设为 0 可关闭预警。","Click to cycle or scroll to adjust. Set straight-line distance to 0 to disable.","クリックで切替、ホイールで微調整。直線距離0で警告なし。","클릭하여 전환, 휠로 조정. 직선거리 0은 끄기.","Nhấp để đổi, cuộn để chỉnh. Đặt 0 để tắt cảnh báo khoảng cách."},
    {"","村庄数据来自本地世界或已同步的服务器。","Village data comes from the world or a compatible server.","村の情報にはローカル世界か対応サーバーが必要です。","로컬 월드 또는 호환 서버의 정보입니다.","Cần thế giới cục bộ hoặc máy chủ tương thích."},
};
inline constexpr loc::Phrase help[]={
    {"","连接村民和已认领的床头。需要开启村民连线和床的预览。","Connect villagers to their claimed pillows. Enable villager links and beds.","村人と所有する枕を結びます。ベッド表示と接続をオンにします。","주민과 사용 중인 침대 머리맡을 연결해요. 침대 표시와 연결을 켜세요.","Nối dân làng với đầu giường đã nhận. Bật liên kết và xem giường."},
    {"","连到村民当前认领的工作站。未同步时不猜测最近的方块。","Link the claimed workstation. Unknown claims stay hidden.","取得済みの職業ブロックに線を引きます。未同期なら表示しません。","주민이 등록한 작업대만 연결해요. 미동기화 시 숨겨요.","Chỉ nối trạm làm việc đã xác nhận."},
    {"","显示村民或嘎枝的轮廓。固定村民后也会显示位置框。","Outline villagers and Creakings, including the locked villager.","村人とクリーキング、固定した村人に枠を表示。","고정한 주민을 포함해 주민과 크리킹에 테두리를 표시해요.","Viền dân làng và Creaking, gồm cả dân làng đã ghim."},
    {"","在这里预览和调整线型、粗细、透明度与显示距离。","Preview line style, width, opacity and distance.","線種、太さ、不透明度と距離をプレビューします。","선 종류, 굵기, 불투명도와 거리를 미리 봅니다.","Xem trước kiểu nét, độ dày, độ mờ và khoảng cách."},
    {"","显示村庄人数、床位、工作站及可读取的村界信息。联机需要服务端同步。","Show population, beds, stations and known bounds. Multiplayer needs server data.","村人、ベッド、職業ブロック、境界を表示します。マルチではサーバーの同期が必要です。","주민, 침대, 작업대와 경계를 표시해요. 서버 동기화가 필요해요.","Hiện dân số, giường, trạm và ranh giới đã đồng bộ."},
    {"","青绿色框表示村庄边界。对准村民后按特殊锁定键，移开准星也能查看。","The teal box shows the village bounds. Pin a villager to keep it visible.","青緑の枠が村の境界です。村人の固定で残ります。","청록색 테두리는 마을 경계예요. 주민을 고정하면 계속 보여요.","Khung xanh là ranh giới làng. Ghim dân làng để giữ khung."},
    {"","金色框是以村庄中心估算的 17×13×17 刷铁参考范围。另列村民数、床位和近期工作情况，框内仍需满足生成条件。","Gold marks the estimated 17×13×17 area around the village center. Check beds and work too. Spawns still depend on conditions.","金色は村の中心から推定した17×13×17の範囲です。出現条件も必要です。","금색은 마을 중심 기준 17×13×17 예상 범위예요. 생성 조건도 필요해요.","Khung vàng 17×13×17 quanh tâm làng chỉ để tham khảo. Vẫn cần đủ điều kiện sinh."},
    {"","村民到已认领工作站的直线距离超过设定值时高亮提醒。滚轮每次调 1 格，点左侧滑条可快调，设为 0 关闭。","Warn when a villager is farther than this from its station. Scroll by one block or click the scale. Zero disables it.","職場への直線距離が設定値を超えると警告します。ホイールは1ブロックずつ、0でオフ。","주민과 작업대 거리가 기준을 넘으면 알려요. 휠로 한 칸씩 조절하고 0은 끔이에요.","Cảnh báo khi khoảng cách đến trạm vượt ngưỡng. Cuộn từng ô, đặt 0 để tắt."},
    {"","对准村民按特殊锁定键。选择其他村民会替换目标，再按同一个村民就解除。","Special lock tracks one villager. Select another to replace, or the same one to release.","特殊固定で村人を1人選択。別の村人で切替、同じ村人で解除。","특수 잠금으로 한 주민을 선택해요. 다른 주민으로 교체하거나 다시 눌러 해제해요.","Ghim một dân làng. Chọn người khác để thay hoặc chọn lại để bỏ ghim."},
    {"","给村民加一条本机可见的备注。先复制 1～24 字单行文字，再对准村民按粘贴备注键。删除备注另有按键。","Copy one line of 1–24 characters, aim at a villager and use Paste note. Notes stay local. Delete has its own shortcut.","1～24文字の1行をコピーし、村人を見てメモを貼り付けます。ローカルのみ。削除キーは別です。","한 줄 1~24자를 복사하고 주민을 바라본 뒤 메모를 붙여넣어요. 로컬에만 저장해요.","Sao chép một dòng 1–24 ký tự, ngắm dân làng rồi dán ghi chú. Chỉ lưu tại máy."},
    {"","设置床位、工作站、村民等标记的颜色。","Set marker colors for beds, workstations and villagers.","ベッド、職業ブロック、村人の色を設定。","침대, 작업대, 주민의 표시 색상을 설정해요.","Đặt màu cho giường, khối nghề và dân làng."},
    {"","切换村民与嘎枝连线。","Toggle villager and Creaking links.","村人とクリーキングの線を切替。","주민과 크리킹 연결선을 전환해요.","Bật tắt đường nối."},
};
inline std::string control(int i,Options const& o,loc::Lang lang){
    if(i<0 || i>=10)return {};
    std::string result(controls[i].get(lang));result+="  ";
    if(i==7 && o.stationLimit)result+=std::to_string(o.stationLimit)+" m";
    else result+=controls[i==3?10+o.style:13+int(o.on(i))].get(lang);
    return result;
}
}

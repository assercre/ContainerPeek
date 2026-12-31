#pragma once
#include "Language.h"
#include <string>

namespace peek::extra {
inline std::string translateSignals(std::string_view raw,loc::Lang lang){
    if(lang==loc::Lang::Chinese)return std::string(raw);
    // Match only complete generated phrases. Registry IDs, digits and
    // operator symbols always pass through unchanged.
    struct Entry {std::string_view words[5];};
    static constexpr Entry dict[]={
        {{"下方抽取","Pull from below","下から吸い出し","아래에서 추출","Hút từ dưới"}},
        {{"下方可抽取","Can be pulled from below","下から吸い出し可能","아래에서 추출 가능","Có thể hút từ dưới"}},
        {{"下方漏斗已锁定","Lower hopper locked","下のホッパーはロック中","아래 호퍼 잠김","Phễu dưới bị khóa"}},
        {{"下方漏斗已满","Lower hopper full","下のホッパーは満杯","아래 호퍼 가득 참","Phễu dưới đã đầy"}},
        {{"下方物品不匹配","Lower hopper has no compatible slot","下に対応スロットなし","아래에 맞는 슬롯 없음","Phễu dưới không có ô phù hợp"}},
        {{"耗尽约 ","Empty ~","空まで約 ","소진 약 ","Hết ~"}},
        {{"装满约 ","Full ~","満杯まで約 ","가득 약 ","Đầy ~"}},
        {{"堵点 ","Blocked ","詰まり ","막힘 ","Kẹt "}},
        {{"设备 ","Device ","装置 ","장치 ","Thiết bị "}},
        {{"缺口 ","Short ","不足 ","부족 ","Thiếu "}},
        {{"件"," items"," 個","개"," vật phẩm"}},
        {{"信号 ","Signal ","信号 ","신호 ","Tín hiệu "}},
        {{"红石锁定","Locked by redstone","レッドストーンでロック","레드스톤 잠금","Bị khóa bởi đá đỏ"}},
        {{"未同步","Not synced","未同期","동기화 안 됨","Chưa đồng bộ"}},
        {{"暂无物品","No items","アイテムなし","아이템 없음","Không có vật phẩm"}},
        {{"出口未加载","Output unloaded","搬出先が未読込","출구 미로드","Đích chưa tải"}},
        {{"无接收容器","No receiving block","搬出先なし","받는 블록 없음","Không có khối nhận"}},
        {{"出口未同步","Output not synced","搬出先が未同期","출구 확인 불가","Đích chưa đồng bộ"}},
        {{"出口畅通","Output available","搬出可能","배출 가능","Có thể chuyển"}},
        {{"出口已满","Output full","搬出先が満杯","출구가 가득 참","Đích đã đầy"}},
        {{"物品不匹配","No compatible slot","対応スロットなし","맞는 슬롯 없음","Không có ô phù hợp"}},
        {{"已达追踪上限","Trace limit","追跡上限","추적 한도","Hết tầm dò"}},
        {{"漏斗环路","Hopper loop","ホッパーのループ","호퍼 순환","Vòng phễu"}},
        {{"到达容器","Container reached","容器に到達","보관함에 도달","Đến nơi chứa"}},
        {{"路线","Hopper path","ホッパー経路","호퍼 경로","Tuyến phễu"}},
        {{"通电段","Powered rails","通電区間","전원 켜진 구간","Đoạn có điện"}},
        {{"断电段","Unpowered rails","非通電区間","전원 꺼진 구간","Đoạn mất điện"}},
        {{"较强信号","Stronger signal","強い信号","강한 신호","Tín hiệu mạnh hơn"}},
        {{"推动方向","Push","押す向き","미는 방향","Hướng đẩy"}},
        {{"已收回","Retracted","収納済み","접힘","Đã thu"}},
        {{"已伸出","Extended","伸長済み","펼쳐짐","Đã đẩy"}},
        {{"伸出中","Extending","伸長中","미는 중","Đang đẩy"}},
        {{"收回中","Retracting","収縮中","당기는 중","Đang thu"}},
        {{"移动方块","Moving blocks","移動ブロック","이동 블록","Khối di chuyển"}},
        {{"世界边界","World boundary","ワールド境界","월드 경계","Giới hạn thế giới"}},
        {{"前方未加载","Ahead unloaded","前方が未読込","앞쪽 미로드","Phía trước chưa tải"}},
        {{"直线估计","In line (est.)","直線の推定数","직선 예상","Ước tính thẳng"}},
        {{"前方阻挡","Blocked by","障害物","가로막는 블록","Bị chặn bởi"}},
        {{"超过推动上限","Push limit exceeded","押せる数を超過","밀기 한도 초과","Vượt giới hạn đẩy"}},
        {{"黏附数量待测","Sticky load pending","粘着数は動作時に表示","작동 시 부착 수 표시","Đo khi piston chạy"}},
        {{"检测","Detect","検知","감지","Dò"}},
        {{"输出","Output","出力","출력","Đầu ra"}},
        {{"正在触发","Active","作動中","작동 중","Đang kích hoạt"}},
        {{"等待触发","Awaiting pulse","パルス待ち","신호 대기","Chờ xung"}},
        {{"距上次触发","Since pulse","前回のパルス","지난 펄스","Xung gần nhất"}},
        {{"余火可烧","On current flame","残り火で","남은 불로","Với lửa hiện tại"}},
        {{"燃料可烧约","Fuel covers ~","燃料で約","연료로 약","Nhiên liệu đủ cho ~"}},
        {{"成品已满","Result slot full","完成品が満杯","결과 칸 가득 참","Ô thành phẩm đầy"}},
        {{"燃料不足","More fuel needed","燃料不足","연료 부족","Thiếu nhiên liệu"}},
        {{"预计烧完","Batch ETA","完了見込み","완료 예상","Thời gian nấu"}},
        {{"暂无材料","No ingredients","材料なし","재료 없음","Không có nguyên liệu"}},
        {{"预计可合成","Est. crafts","作成可能回数","제작 가능 횟수","Số lần chế tạo"}},
        {{"上次配方","Previous recipe","前回のレシピ","이전 조합법","Công thức trước"}},
        {{"缺少","Missing","不足","부족","Thiếu"}},
        {{"没有匹配配方","No matching recipe","一致するレシピなし","일치하는 조합법 없음","Không khớp công thức"}},
        {{"空材料格","Free input slots","空き枠","빈 재료 칸","Ô nguyên liệu trống"}},
        {{"输入未同步","Inputs not synced","入力未同期","입력 미동기화","Đầu vào chưa đồng bộ"}},
        {{"配方","Recipe","レシピ","조합법","Công thức"}},
        {{"出口","Output","搬出先","출구","Đầu ra"}},
        {{"通电","On","通電","켜짐","Có điện"}},
        {{"断电","Off","非通電","꺼짐","Mất điện"}},
        {{"未知","Unknown","不明","알 수 없음","Chưa rõ"}},
        {{"下","Down","下","아래","Dưới"}},
        {{"上","Up","上","위","Trên"}},
        {{"北","North","北","북","Bắc"}},
        {{"南","South","南","남","Nam"}},
        {{"西","West","西","서","Tây"}},
        {{"东","East","東","동","Đông"}},
    };
    size_t index=static_cast<size_t>(lang);
    if(index>4)return std::string(raw);
    std::string text;
    text.reserve(raw.size()+12);
    while(!raw.empty()){
        if(static_cast<unsigned char>(raw.front())<128){
            text+=raw.front();raw.remove_prefix(1);continue;
        }
        Entry const* hit=nullptr;
        for(auto const& entry:dict){
            if((!hit || hit->words[0].size()<entry.words[0].size()) && raw.starts_with(entry.words[0]))
                hit=&entry;
        }
        if(hit){text+=hit->words[index];raw.remove_prefix(hit->words[0].size());}
        else {text+=raw.front();raw.remove_prefix(1);}
    }
    return text;
}
}

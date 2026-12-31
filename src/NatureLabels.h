#pragma once
#include "Language.h"
#include <string>
namespace peek::extra {
inline constexpr loc::Phrase naturePhrases[]={
    {"","村界","Bounds","村の境界","마을 경계","Ranh giới"},
    {"","幼年 · 成长暂停","Baby · Growth paused","子供 · 成長停止","아기 · 성장 중지","Con non · Dừng lớn"},
    {"","幼年 · 距成年","Baby · Adult in","子供 · 成長まで","아기 · 성장까지","Con non · Trưởng thành sau"},
    {"","交易等级 ","Trade level ","取引レベル ","거래 레벨 ","Cấp giao dịch "},
    {"","新手","Novice","新米","초심자","Mới vào nghề"},
    {"","学徒","Apprentice","見習い","수습생","Học việc"},
    {"","老手","Journeyman","一人前","기능공","Thợ lành nghề"},
    {"","专家","Expert","熟練者","전문가","Chuyên gia"},
    {"","大师","Master","達人","달인","Bậc thầy"},
    {"","认领失效","Invalid claim","紐付け無効","연결 무효","Liên kết lỗi"},
    {"","职业不符","Job mismatch","職業不一致","직업 불일치","Sai nghề"},
    {"","距离偏远","Far away","距離が遠い","거리 초과","Quá xa"},
    {"","刷铁参考","Iron farm","製鉄所","철 농장","Trại sắt"},
    {"","已绑床","Beds linked","ベッド紐付け","연결 침대","Giường đã gán"},
    {"","近期工作","Worked recently","直近に仕事","최근 근무","Mới làm việc"},
    {"","请检查人数和床位","Check residents and beds","人数とベッドを確認","주민과 침대 확인","Kiểm tra số dân và giường"},
    {"","村庄中心","Village center","村の中心","마을 중심","Tâm làng"},
    {"","村庄未加载或未加入","Village unloaded or not joined","村未読込・未所属","미가입 또는 마을 미로딩","Chưa thuộc làng hoặc làng chưa tải"},
    {"","烟熏后用空瓶或剪刀","Smoke, then bottle or shears","煙の後、瓶かハサミ","연기를 피우고 병 또는 가위","Hun khói rồi dùng chai hoặc kéo"},
    {"","今日剩余补货未知","Restocks left today unknown","本日の残り補充回数不明","오늘 남은 보충 횟수 미상","Chưa rõ số lần bổ sung còn lại"},
    {"","当前不能用骨粉","No bone meal now","今は骨粉使用不可","지금 뼛가루 불가","Chưa thể dùng bột xương"},
    {"","暂无现成交易","No offers yet","取引なし","거래 없음","Chưa có giao dịch"},
    {"","交易等级未知","Tier unknown","取引レベル不明","거래 단계 미상","Chưa rõ cấp"},
    {"","今日剩余未知","Daily quota unknown","本日の残り不明","오늘 잔여량 미상","Chưa rõ hạn mức"},
    {"","已绑定工作站","Workstation linked","職場あり","작업대 연결됨","Đã có trạm việc"},
    {"","工作时间未知","Work time unknown","勤務時刻不明","작업 시간 미상","Chưa rõ giờ làm"},
    {"","上方受阻，骨粉可能无效","Blocked above, bone meal may fail","上が塞がれ、骨粉が効かない場合あり","위가 막혀 뼛가루가 안 통할 수 있음","Bị chặn, bột xương có thể vô hiệu"},
    {"","上方受阻","Blocked above","上が塞がれています","위가 막힘","Bị chặn phía trên"},
    {"","阶段","Stage","段階","단계","Giai đoạn"},
    {"","甘蔗","Sugar cane","サトウキビ","사탕수수","Mía"},
    {"","竹子","Bamboo","竹","대나무","Tre"},
    {"","已成年","Grown up","成長完了","성장 완료","Đã trưởng thành"},
    {"","成年","Adults","成体","성체","Trưởng thành"},
    {"","上方空间不足","No room overhead","上に空きなし","위 공간 부족","Thiếu chỗ bên trên"},
    {"","区块未加载","Chunk unloaded","チャンク未読込","청크 미로딩","Chưa tải chunk"},
    {"","附近有水源","Water source nearby","近くに水源あり","근처에 수원 있음","Có nguồn nước gần"},
    {"","附近未见水","No water found nearby","近くに水なし","근처에 물 없음","Không thấy nước gần"},
    {"","鹦鹉螺之息","Breath of the Nautilus","オウムガイの息吹","앵무조개의 숨결","Hơi thở ốc anh vũ"},
    {"","基础报价","Base offers","基本価格","기본 거래","Giá gốc"},
    {"","剩余次数","Uses left","残り回数","남은 횟수","Số lần còn"},
    {"","暂不工作","Too young to work","まだ働けません","아직 일할 수 없음","Chưa thể làm việc"},
    {"","中心方块","Center block","中心ブロック","중심 블록","Khối trung tâm"},
    {"","上次工作","Time since work","仕事からの経過","마지막 작업 후","Từ lần làm việc"},
    {"","驯服后才能繁殖","Tame before breeding","手なずけてから繁殖","길들인 뒤 번식 가능","Thuần hóa để sinh sản"},
    {"","繁殖状态未同步","Breeding status unknown","繁殖状態は未同期","번식 상태 미동기화","Chưa rõ trạng thái sinh sản"},
    {"","繁殖食物","Breed with","繁殖の餌","번식 먹이","Thức ăn sinh sản"},
    {"","已驯服","Tamed","手なずけ済み","길들여짐","Đã thuần hóa"},
    {"","掉落参考","Possible drops","ドロップ例","드롭 예시","Có thể rơi"},
    {"","巢内蜜蜂","Bees inside","巣の中","안의 꿀벌","Ong trong tổ"},
    {"","相邻空位","Open sides","隣の空き","빈 옆칸","Mặt thoáng"},
    {"","可用骨粉","Bone meal usable","骨粉使用可","뼛가루 가능","Dùng được bột xương"},
    {"","附近有水","Water nearby","近くに水あり","근처에 물 있음","Có nước gần"},
    {"","水源未知","Water source unknown","水源不明","수원 미상","Chưa rõ nguồn nước"},
    {"","挖掘疲劳","Mining fatigue","採掘速度低下","채굴 피로","Đào chậm"},
    {"","瞬间治疗","Instant health","即時回復","즉시 회복","Hồi máu tức thì"},
    {"","瞬间伤害","Instant damage","即時ダメージ","즉시 피해","Sát thương tức thì"},
    {"","跳跃提升","Jump boost","跳躍力上昇","점프 강화","Nhảy cao"},
    {"","生命恢复","Regeneration","再生能力","재생","Hồi phục"},
    {"","抗性提升","Resistance","耐性","저항","Kháng"},
    {"","水下呼吸","Water breathing","水中呼吸","수중 호흡","Thở dưới nước"},
    {"","生命提升","Health boost","体力増強","생명력 강화","Tăng máu"},
    {"","伤害吸收","Absorption","衝撃吸収","흡수","Hấp thụ"},
    {"","致命中毒","Fatal poison","致死毒","치명적인 독","Độc chết người"},
    {"","潮涌能量","Conduit power","コンジットパワー","전달체의 힘","Sức mạnh ống dẫn"},
    {"","不祥之兆","Bad omen","不吉な予感","흉조","Điềm xấu"},
    {"","村庄英雄","Hero of the village","村の英雄","마을의 영웅","Anh hùng của làng"},
    {"","试炼之兆","Trial omen","試練の予感","시련의 징조","Điềm thử thách"},
    {"","袭击之兆","Raid omen","襲撃の予感","습격의 징조","Điềm đột kích"},
    {"","暂无补货记录","No restock recorded","補充記録なし","보충 기록 없음","Chưa ghi nhận bổ sung"},
    {"","补货状态未同步","Restock status not synced","補充状況は未同期","보충 상태 미동기화","Chưa đồng bộ trạng thái bổ sung"},
    {"","补货记录不可用","Restock data unavailable","補充記録を取得できません","보충 기록 확인 불가","Không có dữ liệu bổ sung"},
    {"","已补货","Restocked","補充済み","보충 완료","Đã bổ sung"},
    {"","不工作","Cannot work","働きません","일하지 않음","Không làm việc"},
    {"","未认领","Unclaimed","未取得","미등록","Chưa nhận"},
    {"","工作站","Workstation","職業ブロック","작업대","Trạm việc"},
    {"","睡眠中","Sleeping","就寝中","수면 중","Đang ngủ"},
    {"","未工作","Not working","勤務外","쉬는 중","Không làm việc"},
    {"","需驯服","Taming required","手なずけが必要","길들이기 필요","Cần thuần hóa"},
    {"","需满血","Full health required","体力最大が必要","최대 체력 필요","Cần đầy máu"},
    {"","可采收","Harvest ready","収穫可能","수확 가능","Có thể thu"},
    {"","售罄","Sold out","売り切れ","품절","Hết hàng"},
    {"","幼年","Child","子供","아기","Trẻ"},
    {"","傻子","Nitwit","無職の村人","멍청이","Dân làng ngốc"},
    {"","村民","Villagers","村人","주민","Dân làng"},
    {"","认领","Claimed","登録済み","등록됨","Đã nhận"},
    {"","空闲","Free","空き","비어 있음","Còn trống"},
    {"","局部","Partial","一部のみ","일부","Một phần"},
    {"","主手","Main hand","メインハンド","주 손","Tay chính"},
    {"","副手","Off hand","オフハンド","보조 손","Tay phụ"},
    {"","头部","Head","頭","머리","Đầu"},
    {"","胸部","Chest","胴","가슴","Thân"},
    {"","腿部","Legs","脚","다리","Chân"},
    {"","脚部","Feet","足","발","Bàn chân"},
    {"","蜂蜜","Honey","ハチミツ","꿀","Mật"},
    {"","蜂箱","Beehive","養蜂箱","벌통","Tổ ong nhân tạo"},
    {"","蜂巢","Bee nest","ミツバチの巣","벌집","Tổ ong"},
    {"","光照","Light","明るさ","밝기","Ánh sáng"},
    {"","偏暗","Dim","暗い","어두움","Thiếu sáng"},
    {"","上方","Above","上","위","Phía trên"},
    {"","空气","Air","空気","공기","Không khí"},
    {"","湿度","Moisture","水分","수분","Độ ẩm"},
    {"","同层","Same level","同じ高さ","같은 높이","Cùng tầng"},
    {"","成熟","Mature","成熟","성숙","Đã chín"},
    {"","耕地","Farmland","耕地","경작지","Đất canh tác"},
    {"","速度","Speed","移動速度上昇","신속","Tốc độ"},
    {"","缓慢","Slowness","移動速度低下","구속","Chậm chạp"},
    {"","急迫","Haste","採掘速度上昇","성급함","Đào nhanh"},
    {"","力量","Strength","攻撃力上昇","힘","Sức mạnh"},
    {"","反胃","Nausea","吐き気","멀미","Buồn nôn"},
    {"","抗火","Fire resistance","火炎耐性","화염 저항","Kháng lửa"},
    {"","隐身","Invisibility","透明化","투명화","Tàng hình"},
    {"","失明","Blindness","盲目","실명","Mù"},
    {"","夜视","Night vision","暗視","야간 투시","Nhìn đêm"},
    {"","饥饿","Hunger","空腹","허기","Đói"},
    {"","虚弱","Weakness","弱体化","나약함","Yếu đuối"},
    {"","中毒","Poison","毒","독","Độc"},
    {"","凋零","Wither","衰弱","시듦","Khô héo"},
    {"","饱和","Saturation","満腹度回復","포화","Bão hòa"},
    {"","飘浮","Levitation","浮遊","공중 부양","Bay lên"},
    {"","缓降","Slow falling","低速落下","느린 낙하","Rơi chậm"},
    {"","黑暗","Darkness","暗闇","어둠","Bóng tối"},
    {"","蓄风","Wind charged","蓄風","돌풍","Tích gió"},
    {"","盘丝","Weaving","巣張り","방적","Giăng tơ"},
    {"","渗浆","Oozing","滲出","점액화","Rỉ dịch"},
    {"","寄生","Infested","虫食い","벌레 먹음","Nhiễm bọ"},
    {"","冰冻","Freezing","凍結","빙결","Đóng băng"},
    {"","床","Bed","ベッド","침대","Giường"},
    {"","水","Water","水","물","Nước"},
};
inline std::string translateNature(std::string_view raw,loc::Lang lang){
    // Decode the legacy wire label without changing the 2.0 protocol.
    if(raw=="已绑定工作站 · 工作时间未知")raw="已绑定工作站";
    constexpr std::string_view worked="上次工作 ";
    if(raw.starts_with(worked) && raw.ends_with(" s") && raw.size()>worked.size()+2){
        auto count=raw.substr(worked.size(),raw.size()-worked.size()-2);
        if(count.find_first_not_of("0123456789")==count.npos){
            constexpr loc::Phrase before{"","上次工作 ","Last worked ","前回の仕事 ","마지막 작업 ","Làm việc "};
            constexpr loc::Phrase after{""," 秒前"," s ago"," 秒前","초 전"," giây trước"};
            std::string row(before.get(lang));
            row+=count;row+=after.get(lang);return row;
        }
    }
    if(lang==loc::Lang::Chinese)return std::string(raw);
    std::string out;out.reserve(raw.size());
    while(!raw.empty()){
        if(static_cast<unsigned char>(raw.front())>=0xe0){
            bool matched=false;
            for(auto const& term:naturePhrases)if(raw.starts_with(term.zh)){
                out+=term.get(lang);raw.remove_prefix(term.zh.size());matched=true;break;
            }
            if(matched)continue;
        }
        out.push_back(raw.front());raw.remove_prefix(1);
    }
    return out;
}
}

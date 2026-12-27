#include "../src/DetailMarks.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using peek::extra::detailIcon;
using peek::extra::paintDetail;

int main(){
    assert(detailIcon(7,"床 未认领")==0 && detailIcon(36,"")==0);
    assert(detailIcon(9,"出口已满")==9 && detailIcon(9,"出口畅通")==43);
    assert(detailIcon(9,"红石锁定")==42 && detailIcon(9,"未同步")==44);
    assert(detailIcon(18,"信号 13/15")==18);
    assert(detailIcon(20,"睡眠中")==36 && detailIcon(20,"上次工作 6 s")==37);
    assert(detailIcon(20,"已绑定工作站 · 工作时间未知")==37);
    assert(detailIcon(20,"今日剩余补货未知")==38 && detailIcon(20,"已补货 · 今日剩余未知")==38);
    assert(detailIcon(20,"已补货")==38 && detailIcon(20,"暂无补货记录")==38);
    assert(detailIcon(20,"售罄 1/8")==41);
    assert(detailIcon(21,"基础报价 · 剩余次数")==39 && detailIcon(21,"床 → 绿宝石 · 1")==39);
    assert(detailIcon(22,"村庄中心 11 2 3")==22 && detailIcon(23,"村民 2 · 认领 / 空闲")==40);
    assert(detailIcon(23,"床 2 / 3")==36 && detailIcon(23,"工作站 1 / 0")==37);
    assert(detailIcon(24,"工作站 未认领")==37 && detailIcon(25,"床 向北")==36);
    assert(detailIcon(34,"蜂蜜 3/5")==34 && detailIcon(34,"巢内蜜蜂 2")==45);
    for(int i=8;i<=35;++i)assert(detailIcon(i,"")>=8 && detailIcon(i,"")<=45);
    auto fail=[](float,float,float,float,unsigned){assert(false);};
    paintDetail(0,0,0,1,fail);paintDetail(46,0,0,1,fail);paintDetail(36,0,0,0,fail);

    using Pixels=std::array<unsigned,100>;
    std::set<Pixels> shapes;
    int peak=0,total=0;
    for(int id=8;id<=45;++id){
        Pixels reference{};
        for(float scale:{1.f,.38f,.5f,1.25f,2.5f}){
            Pixels shape{};
            int count=0;
            constexpr float x=-11.25f,y=98.5f;
            auto pixel=[&](float value){
                float v=value/scale;
                assert(std::abs(v-std::round(v))<.0001f);
                return int(std::round(v));
            };
            paintDetail(id,x,y,scale,[&](float a,float b,float w,float h,unsigned rgb){
                int left=pixel(a-x),top=pixel(b-y),width=pixel(w),height=pixel(h);
                assert(width>0 && height>0 && rgb<=0xffffff);
                assert(left>=0 && top>=0 && left+width<=10 && top+height<=10);
                for(int j=top;j<top+height;++j)for(int i=left;i<left+width;++i)shape[10*j+i]=rgb;
                ++count;
            });
            assert(count>0 && count<=13);
            if(scale==1){reference=shape;peak=std::max(peak,count);total+=count;}
            else assert(shape==reference);
        }
        if(id>=36)assert(shapes.insert(reference).second);
    }
    std::printf("PASS 38 marks x 5 scales, %d fills per set, peak %d per mark\n",total,peak);
}

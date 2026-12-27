"""Exercise the HUD's real rail layout and motion without loading Minecraft."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]

SOURCE = r"""
#include "Presentation.h"
#include <iostream>
using namespace peek;
using namespace std::chrono_literals;

struct Footer {
    std::string text;
    float bottom=0;
    void line(float,float y,float,float k,std::string const& s,unsigned){
        bottom=std::max(bottom,y+9*k);text+=s;
    }
    void box(float,float y,float,float h,unsigned){bottom=std::max(bottom,y+h);}
    void flushFill(){}
};

int main(){
    int frames=0;
    for(int mask=0;mask<8;++mask)for(int speed:{0,1,2})
    for(bool header:{true,false})for(bool tiny:{false,true}){
        Layout l;
        l.transition=speed;l.showHeader=header;
        l.scale=tiny?1.5f:.72f;
        float w=tiny?160.f:540.f,h=tiny?96.f:300.f;
        if(!tiny){l.y=l.pivotY=1.f;l.dy=0;}
        l.tools.flags&=~(extra::bit(18)|extra::bit(11)|extra::bit(12));
        if(mask&1)l.tools.flags|=extra::bit(18);
        if(mask&2)l.tools.flags|=extra::bit(11);
        if(mask&4)l.tools.flags|=extra::bit(12);
        extra::Dashboard dashboard;
        PanelMotion motion;
        int page=0;
        Card first;
        // Start with a local powered bit. Alternate local and owning-thread
        // reads, including a new target before the first zoom has finished.
        for(int i=0;i<96;++i){
            bool local=i%3==0;
            int rail=i/3;
            bool activator=rail%2, on=rail%4!=3;
            int signal=!on?0:local?-1:rail%3==0?15:8;
            Preview p{{0,rail,64,10}};
            p.machine=machines::rail(activator,on,signal);
            if(!local){
                if(mask)p.extra.signal=signal;
                if(mask&1){
                    p.extra.add(18,on?"通电段 8":"断电段 3");
                    if(signal==8)p.extra.add(18,"较强信号 东");
                }
            }
            auto now=Clock::time_point{}+1s+i*17ms;
            Plan plan;plan.build(p,p.machine.icon,l);
            dashboard.update(p,l,now,false,page);
            auto card=cardFor(p,w,h,l,plan,true,{},dashboard.rows());
            extra::placeAboveHud(card,w,h,l.tools.on(36));
            if(!i)first=card;
            if(!PanelMotion::equal(card.frame,first.frame) ||
               !PanelMotion::equal(card.content,first.content) ||
               card.detailTop!=first.detailTop || card.extraHeight!=first.extraHeight){
                std::cerr<<"Rail frame moved at sample "<<i<<" mask="<<mask<<" speed="<<speed
                         <<" from "<<first.frame.w<<"x"<<first.frame.h
                         <<" to "<<card.frame.w<<"x"<<card.frame.h<<"\n";
                return 1;
            }
            Footer footer;
            auto main=card.frame;main.h-=card.extraHeight;
            dashboard.footer(footer,main,card.extraHeight,main.k,device::HopperRate{});
            if((!local && bool(card.extraHeight)!=bool(mask&6)) || dashboard.target!=p.target ||
               (local && on && dashboard.trace.count) ||
               footer.bottom>card.frame.y+card.frame.h+.001f ||
               !dashboard.lines.empty() || footer.text.find("电段")!=std::string::npos ||
               footer.text.find("较强信号")!=std::string::npos){
                std::cerr<<"Wrong or stale rail footer at sample "<<i<<" mask="<<mask<<"\n";
                return 2;
            }
            Card replay;
            motion.move(card,speed,w,h,now,p.target,{},Meter::Rail,local,&replay);
            if(card.backdrop || card.freshBlock || card.change!=1.f ||
               (i>=12 && (!PanelMotion::equal(card.shell(),first.frame) ||
                          card.entryScale!=1.f || card.detailTop!=first.detailTop))){
                std::cerr<<"Spurious rail transition at sample "<<i<<" mask="<<mask<<"\n";
                return 3;
            }
            if(speed && i>=12 && i%3==2){
                if(!motion.canReplay(now+8ms,speed,w,h,0,false))return 6;
                motion.advance(replay,now+8ms);
                if(!PanelMotion::equal(replay.shell(),first.frame))return 7;
            }
            ++frames;
        }
        // No spare rail rows after a switch to an unrelated preview or
        // while the user has explicitly collapsed the details.
        Preview p{{0,42,64,10}};
        dashboard.update(p,l,Clock::time_point{}+3s,false,page);
        if(dashboard.rows())return 4;
        l.tools.flags|=extra::bit(18);
        p.extra.add(18,"信号 15/15");
        dashboard.update(p,l,Clock::time_point{}+3100ms,false,page);
        if(dashboard.lines.size()!=1 || dashboard.lines[0]!="信号 15/15")return 9;
        p.extra={};
        l.tools.flags|=extra::bit(41);
        l.machineDetails=false;
        p.machine=machines::rail(false,true,9);p.extra.add(18,"通电段 5");
        dashboard.update(p,l,Clock::time_point{}+4s,false,page);
        if(dashboard.rows())return 5;
    }
    std::cout<<"PASS: "<<frames<<" rail frames, legacy spans hidden, detector strength preserved, 8 tool masks, "
             <<"3 motion modes, headers, constrained viewport and HUD avoidance\n";
}
"""


if __name__ == "__main__":
    sys.path.insert(0, str(ROOT))
    sys.dont_write_bytecode = True
    import build

    build.toolchain()
    with tempfile.TemporaryDirectory(prefix="peek_rails_") as tmp:
        src = Path(tmp) / "rail_switch.cpp"
        src.write_text(SOURCE, encoding="utf-8")
        subprocess.run(["clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/utf-8",
                        f"/I{ROOT / 'src'}", src], cwd=tmp, check=True)
        subprocess.run([src.with_suffix(".exe")], cwd=tmp, check=True)

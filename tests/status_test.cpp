#include "../src/HudLayout.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace peek;

static unsigned calls=0;
void check(BlockInfo info) {
    Preview v{{1,10,89,-31},false,{}};
    v.info=info;
    if(info.beacon()) v.slots.push_back(Slot{"minecraft:emerald",1});
    auto bytes=encode(v);
    assert(!bytes.empty() && decode(bytes)==v && fromText(toText(bytes))==v);
    for(size_t i=0;i<bytes.size();++i)assert(!decode(std::string_view(bytes).substr(0,i)));
    assert(!decode(bytes+"x") && encode(v,true,false).empty() && encode(v,false,false).empty());
    for(int bad:{0,1,16,33,65,255}){auto copy=bytes;copy[16]=char(bad);assert(!decode(copy));}
    auto invalid=bytes;invalid[18]=char(99);assert(!decode(invalid));
    invalid=bytes;invalid[19]=char(info.note()?25:9);assert(!decode(invalid));
    if(!info.beacon()){
        invalid=bytes;invalid[17]=1;invalid.push_back(0);assert(!decode(invalid));
    }
    auto original=v;
    v.pendingLoot=true;assert(encode(v).empty());v=original;
    v.target=forEntity(1,43);assert(encode(v).empty());v=original;
    Recent cached{v,Clock::now()};
    assert(!cached.needsUpdate(v,cached.arrived));
    v.info->level^=1;
    assert(cached.needsUpdate(v,cached.arrived));
    ++calls;
}
static void growthTests() {
    struct Case { const char* id; const char* field; int limit; PlantStage kind; };
    using enum PlantStage;
    for(auto id:{"minecraft:reeds","sugar_cane","minecraft:bamboo","bamboo_sapling"}){
        bool cane=types::key(id)=="reeds";
        int cap=cane?3:16;
        for(int h=1;h<=cap+4;++h)for(int y=0;y<h;++y)for(bool mature:{false,true}){
            auto card=columnStatus(id,[&](int dy){return y+dy>=0 && y+dy<h?id:"air";},
                [&](int dy,std::string_view key){assert(cane && y+dy==h-1 && key=="age");return 12;},
                [&](int dy){assert(!cane && y+dy==h-1 && h>=12);return mature;});
            bool full=h>=cap || (!cane && h>=12 && mature);
            assert(card && (plantLabel(*card)=="到达上限")==full);
            assert(card->columnHeight==h && card->level==(cane && !full?12:std::min(h,cap)));
        }
    }
    for(int y:{0,1,29})for(std::string_view above:{"minecraft:water","flowing_water","air","minecraft:air","cave_air","stone"})for(int n:{-1,0,12,24,25}){
        auto k=columnStatus("kelp_plant",[&](int dy)->std::string_view{return y+dy<0?"sand":y+dy<30?"minecraft:kelp":above;},
            [&](int dy,std::string_view key){assert(y+dy==29);return key=="kelp_age"?n:-1;},[](int){return false;});
        bool surface=above=="air" || above=="minecraft:air" || above=="cave_air";
        assert(k && k->columnHeight==30 && k->a==(surface || n>=0?25:0) && k->level==(surface?25:std::max(0,n)));
        assert(plantLabel(*k)==(surface?"已到水面":n==25?"到达上限":above=="stone"?"上方受阻":"生长中"));
        int lit=0,dim=0;
        std::string counter;
        drawInfo(infoPanel(*k,640,360,Layout{}),*k,infoName(*k),
            [&](float,float,float,float,unsigned rgb){lit+=rgb==meterColor(*k);dim+=rgb==0x62636a;},
            [&](float,float,float,float,std::string const& line,unsigned){if(line.find(" / ")!=std::string::npos)counter=line;});
        assert(lit==k->level && lit+dim==k->a);
        if(surface)assert(counter=="25 / 25" && lit==25 && !dim);
        if(!surface && n==0)assert(counter=="0 / 25" && lit==0 && dim==25);
    }
    for(int y:{0,1,99,300,383}){
        int reads=0;
        auto k=columnStatus("kelp",[&](int dy)->std::string_view{
            ++reads;int level=y+dy;
            return level<0?"sand":level==383?"kelp":level<383?"kelp_plant":"water";
        },[&](int dy,auto){assert(y+dy==383);return 9;},[](int){return false;});
        assert(k && k->columnHeight==384 && k->level==9 && k->a==25 && reads==385);
    }
    for(int y=0;y<=1;++y)for(int stage=-1;stage<16;++stage){
        auto c=columnStatus("sugar_cane",[&](int dy)->std::string_view{
            int level=y+dy;
            return level<0?"dirt":level==0?"reeds":level==1?"minecraft:sugar_cane":level==2?"air":"reeds";
        },[&](int dy,auto){assert(y+dy==1);return stage;},[](int){return false;});
        assert(c && c->columnHeight==2 && c->level==std::max(0,stage) && c->a==(stage<0?0:15));
        if(stage==4)assert(plantLabel(*c)=="下一节");
    }
    int reads=0;
    assert(!columnStatus("bamboo",[&](int){++reads;return "bamboo";},[](int,auto){return 0;},[](int){return false;}));
    assert(reads<=512);
    std::cout<<"PASS: full column height independent of tip age, manual stacking, gaps, aliases and scan bounds\n";
    PumpkinPatch plot;
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)
        plot.visit(x,z,x||z?"minecraft:air":"pumpkin_stem","minecraft:farmland",true);
    auto mature=plot.status(7,9,1);
    assert(plot.fertility==40 && plot.choices==4 && pumpkinCard(mature) && mature.color==614);
    assert(plantLabel(mature)=="等待结果" && fruitLine(mature)=="估算还需 10 分钟");
    assert(plot.status(6,15,1).color==1229 && plantLabel(plot.status(0,12,1))=="茎生长中");
    assert(plot.status(7,15,2).color==307 && fruitLine(plot.status(7,15,100))=="估算还需 6 秒");
    assert(fruitLine(plot.status(7,8,1))=="光照不足");
    assert(fruitLine(plot.status(7,15,0))=="随机刻已暂停");
    plot.choices=1;assert(plot.status(7,9,1).color==2458);
    plot.choices=0;assert(fruitLine(plot.status(7,9,1))=="没有结果空位");
    plot.complete=false;assert(fruitLine(plot.status(7,9,1))=="暂时无法估算");
    plot.visit(0,1,"minecraft:pumpkin","dirt",false);assert(plantLabel(plot.status(7,0,0))=="已结果");
    assert(types::key("minecraft:powered_rail")=="golden_rail");
    std::cout<<"PASS: whole cane and bamboo stalks, kelp top, pumpkin estimates and stalled plots\n";
    const Case plants[]={
        {"wheat","growth",7,Crop},{"carrots","growth",7,Crop},{"potatoes","growth",7,Crop},
        {"beetroot","growth",7,Crop},{"beetroots","growth",7,Crop},{"torchflower_crop","growth",7,Crop},
        {"pitcher_crop","growth",4,Crop},{"melon_stem","growth",7,Stem},{"pumpkin_stem","growth",7,Stem},
        {"cocoa","age",2,Crop},{"nether_wart","age",3,Crop},{"sweet_berry_bush","growth",3,Berries},
        {"reeds","age",15,Segment},{"sugar_cane","age",15,Segment},{"cactus","age",15,Segment},
        {"oak_sapling","age_bit",1,Tree},{"sapling","age_bit",1,Tree},{"mangrove_propagule","propagule_stage",4,Propagule}
    };
    for(auto p:plants)for(int n=-1;n<=p.limit+1;++n){
        auto status=plantStatus(std::string("minecraft:")+p.id,[&](std::string_view field){
            if(field=="hanging" && p.kind==Propagule)return 1;
            assert(field==p.field);
            return n;
        });
        assert(bool(status)==(n>=0 && n<=p.limit));
        if(!status)continue;
        assert(status->plant() && status->level==n && status->a==p.limit && status->b==uint8_t(p.kind));
        auto label=infoName(*status);
        if(n==p.limit && p.kind==Crop)assert(label=="已成熟");
        if(n==2 && p.kind==Berries)assert(label=="可以采摘");
        if(p.kind==Segment)assert(label.find("成熟")==std::string::npos);
        assert(types::lookup(types::key(p.id))<types::count && !plantItem(p.id).empty());
    }
    auto noState=[](auto){assert(false);return 0;};
    assert(!plantStatus("stone",noState) && !plantStatus("minecraft:air",noState));
    assert(!plantStatus("mangrove_propagule",[](auto){return 0;}));
    assert(plantStatus("minecraft:torchflower",noState)->level==7);
    assert(infoName(*plantStatus("pitcher_plant",noState))=="已成熟");
    assert(plantStatus("cave_vines",noState)->level==0);
    assert(plantStatus("minecraft:cave_vines_head_with_berries",noState)->level==1);
    assert(plantItem("minecraft:cave_vines_body_with_berries")=="glow_berries");
    assert(plantItem("carrots")=="carrot" && plantItem("potatoes")=="potato");
    assert(speciesName("minecraft:cow")=="牛" && speciesName("trader_llama")=="行商羊驼");
    assert(speciesName("minecraft:player").empty() && speciesName("armor_stand").empty());
    for(int t:{-24000,-1201,-1200,-1199,-21,-20,-19,-1}){
        auto s=animalStage(true,t);
        assert(s.animal() && s.color==unsigned((-t+19)/20) && !s.a && s.level);
        assert(animalStage(true,t,true).color==s.color);
    }
    assert(infoName(animalStage(true,-24000)).find("20:00")!=std::string::npos);
    assert(infoName(animalStage(true,-1201,true)).find("1:01")!=std::string::npos);
    assert(infoName(animalStage(true,-1201,true)).find("暂停")!=std::string::npos);
    assert(infoName(animalStage(false,-24000,true))=="繁殖状态未同步");
    for(int missing:{0,1,INT32_MIN}){
        auto s=animalStage(true,missing);
        assert(!s.color && infoName(s).find(':')==std::string::npos);
    }
    auto crop=*plantStatus("wheat",[](auto){return 3;});
    Preview v{{},false,{}};
    Layout l;
    for(auto state:{crop,animalStage(true,-160),animalStage(false)}){
        v.info=state;
        assert(encode(v).empty());
        l.showProgress=true;assert(visibleStatus(v,l));
        l.showProgress=false;assert(!visibleStatus(v,l));
        v.info=BlockInfo{InfoKind::Note,6,4};assert(visibleStatus(v,l));
        auto forged=encode(v);forged[18]=char(state.kind);assert(!decode(forged));
        v.info=beaconInfo(4,5,5);assert(visibleStatus(v,l));
    }
    Preview cargo{forEntity(1,100),false,{{"minecraft:hay_block",3}}};
    auto plain=encode(cargo);
    cargo.localAge=animalStage(true,-1280);
    assert(!plain.empty() && encode(cargo)==plain && !decode(plain)->localAge && visibleStatus(cargo,l));
    std::cout<<"PASS: crop fields, valid ranges, segment and fruit stages, age rounding, unknown and paused timers, local-only metadata\n";
}
static void typeTests(){
    using namespace peek::types;
    for(size_t i=0;i<count;++i)assert(lookup(all[i].id)==i && !all[i].label.empty());
    struct Alias { const char *actual,*option;bool entity=false,large=false; };
    const Alias aliases[]={
        {"minecraft:chest","chest"},{"chest","double_chest",false,true},
        {"trapped_chest","double_trapped_chest",false,true},{"minecraft:waxed_oxidized_copper_chest","copper_chest"},
        {"minecraft:weathered_copper_chest","double_copper_chest",false,true},
        {"minecraft:magenta_shulker_box","shulker_box"},{"minecraft:lit_smoker","smoker"},
        {"minecraft:lit_blast_furnace","blast_furnace"},{"minecraft:lit_furnace","furnace"},
        {"minecraft:pale_oak_shelf","shelf"},{"minecraft:chiseled_bookshelf","chiseled_bookshelf"},
        {"minecraft:glow_item_frame","glow_frame"},{"minecraft:item_frame","frame"},
        {"minecraft:note_block","noteblock"},{"minecraft:lava_cauldron","cauldron"},
        {"minecraft:powder_snow_cauldron","cauldron"},{"minecraft:cave_vines_body_with_berries","cave_vines"},
        {"minecraft:cherry_sapling","sapling"},{"minecraft:beetroots","beetroot"},{"minecraft:sugar_cane","reeds"},
        {"minecraft:oak_chest_boat","chest_boat",true},{"minecraft:bamboo_chest_raft","chest_raft",true},
        {"minecraft:trader_llama","trader_llama",true},{"pack:crate","custom"},{"pack:pet","other_actor",true}
    };
    struct Boat {
        int variant;
        std::string_view getTypeName() const{return "minecraft:chest_boat";}
        int getVariant() const{return variant;}
    };
    Filter raftOff,boatOff;
    raftOff.disabled.set(lookup("chest_raft"));
    boatOff.disabled.set(lookup("chest_boat"));
    for(int variant: {0,6,7,8,7,0}){
        auto id=actorDisplayId(Boat{variant});
        assert(raftOff.allows(id,true)==(variant!=7));
        assert(boatOff.allows(id,true)==(variant==7));
    }
    for(auto a:aliases){
        Filter f;
        assert(f.allows(a.actual,a.entity,a.large));
        auto i=lookup(a.option);assert(i<count);
        f.disabled.set(i);
        assert(!f.allows(a.actual,a.entity,a.large));
        if(a.large)assert(f.allows(a.actual));
        assert(f.allows("minecraft:wheat") && f.allows("minecraft:chicken",true));
        f.disabled.reset(i);assert(f.allows(a.actual,a.entity,a.large));
    }
    std::cout<<"PASS: "<<count<<" unique options, single vs double chests, variants, cargo and unknown types\n";
}
static void spriteTests(){
    std::set<std::array<unsigned,256>> sprites;
    for(unsigned i=0;i<27;++i){
        auto original=art::make(i);
        std::array<unsigned,256> raster{};
        art::draw(i,3,7,.5f,[&](float x,float y,float w,float h,unsigned color){
            int left=int((x-3)*2),top=int((y-7)*2),width=int(w*2),height=int(h*2);
            assert(left>=0 && top>=0 && width>0 && height>0 && left+width<=16 && top+height<=16 && color);
            for(int yy=top;yy<top+height;++yy)for(int xx=left;xx<left+width;++xx){
                auto& pixel=raster[yy*16+xx];assert(!pixel);pixel=color;
            }
        });
        for(int j=0;j<256;++j)assert(original.pix[j/16][j%16]==raster[j]);
        assert(std::count(raster.begin(),raster.end(),0u)<240);
        if(i<20)assert(sprites.insert(raster).second);
    }
    std::cout<<"PASS: 20 distinct instrument icons and 7 special sounds, exact non-overlapping 16x16 run reconstruction\n";
}
int main(){
    growthTests();typeTests();spriteTests();
    for(int level=0;level<=6;++level) {
        for(int id=1;id<64;++id)for(int type=0;type<=2;++type){
            auto s=cauldron(level,"water",id,type,false,0);
            assert(s.potion()==bool(level));
            if(level)assert(s.a==5+type && s.b==id);
            check(s);
        }
        check(cauldron(level,"lava",1,0,false,0));
        check(cauldron(level,"powder_snow",-1,-1,false,0));
        check(cauldron(level,"water",-1,-1,true,0xff3acdbe));
        check(cauldron(level,"water",-1,-1,false,0));
    }
    assert(infoName(cauldron(0,"water",4,1,false,0))=="空锅");
    assert(infoName(cauldron(6,"lava",4,1,false,0))=="熔岩");
    assert(meterColor(cauldron(3,"water",0,-1,true,0xffc34567))==0xc34567);
    for(int level=0;level<=8;++level)check({InfoKind::Compost,uint8_t(level)});
    for(int level=0;level<=4;++level)
        for(int first:{0,1,3,5,8,11}) for(int second:{0,first,10})check(beaconInfo(level,first,second));
    for(unsigned pitch=0;pitch<25;++pitch)for(unsigned inst=0;inst<27;++inst) {
        BlockInfo s{InfoKind::Note,uint8_t(pitch),uint8_t(inst)};
        check(s);
        assert(instrumentName(inst)!="未知" && noteLabel(pitch)!="未知");
        s.a=27;assert(!s.valid(0));
    }
    assert(noteLabel(0)=="F#  0/24" && noteLabel(6)=="C  6/24" && noteLabel(24)=="F#  24/24");
    assert(instrumentName(6)=="铃铛" && instrumentName(8)=="管钟" && instrumentName(11)=="牛铃" && instrumentName(15)=="扣弦");
    assert(instrumentName(4)=="贝斯" && instrumentName(22)=="苦力怕头颅");
    assert(beaconLine(beaconInfo(4,1,1),false)=="速度 II");
    assert(beaconLine(beaconInfo(4,3,10),true)=="生命恢复 I");
    assert(beaconLine(beaconInfo(3,5,5),false)=="力量 I");
    assert(beaconLine(beaconInfo(2,5,5),false)=="力量（未激活）");
    assert(beaconLine(beaconInfo(4,-1,-1),false)=="未选择");
    for(auto size:{160,280,448,640,1024})for(float scale:{.35f,.75f,1.f,1.5f})
    for(float position:{0.f,.5f,1.f}) for(bool header:{false,true})
    for(auto status:{cauldron(3,"water",15,0,false,0),beaconInfo(4,5,10),BlockInfo{InfoKind::Compost,8},BlockInfo{InfoKind::Note,24,19},
                     *plantStatus("wheat",[](auto){return 5;}),*plantStatus("reeds",[](auto){return 15;}),
                     animalStage(true,-7201,true),animalStage(false)}){
        Layout l;l.x=l.y=position;l.scale=scale;l.showHeader=header;
        auto g=infoPanel(status,float(size),size*.6f,l);
        auto fit=[&](float x,float y,float w,float h,auto...){
            assert(x>=g.x && x+w<=g.x+g.w+.001 && y>=g.y && y+h<=g.y+g.h+.001);
        };
        assert(g.k>0 && g.x>=2 && g.y>=2 && g.x+g.w<=size-1.99f && g.y+g.h<=size*.6f-1.99f);
        drawInfo(g,status,infoName(status),fit,fit);
        if(status.note()){
            auto block=supportCell(g);
            fit(block.x,block.y,block.size,block.size);
            drawInfo(g,status,"金块",[&](float x,float y,float w,float h,auto){
                assert(y+h<=block.y);
            },[&](float x,float y,float w,float h,auto const&,auto){
                assert(x+w<=block.x || x>=block.x+block.size || y+h<=block.y);
            });
        }
        if(status.potion())assert(bottleCell(g).contains(initialPointer(g)));
        if(status.beacon()) {
            auto furnace=arrange(3,float(size),size*.6f,l,true);
            assert(std::abs(furnace.w-g.w)<.01f && g.h<=furnace.h+.01f);
            auto pay=slotCell(g,0,false);
            auto pointer=initialPointer(g);
            assert(pay.contains(pointer));
            float cursor=beaconCursorScale(g.k);
            assert(pointer.x>=pay.x+g.k && pointer.x+9*cursor<=pay.x+pay.size-g.k);
            assert(pointer.y>=pay.y+g.k && pointer.y+12*cursor<=pay.y+pay.size-g.k);
            auto first=effectCell(g,false),last=effectCell(g,true);
            fit(pay.x,pay.y,pay.size,pay.size);
            fit(first.x,first.y,first.size,first.size);
            fit(last.x,last.y,last.size,last.size);
            // Match the HUD's recessed border, including the extra top
            // padding when the title is hidden. Check both slot bevels.
            float top=g.y+g.head+(header?2:4)*g.k, right=g.x+g.w-4*g.k, bottom=g.y+g.h-4*g.k;
            assert(pay.y>=top+3*g.k-.001f && pay.x+pay.size<=right-3*g.k+.001f);
            assert(pay.y+pay.size+2*g.k<=first.y+.001f && first.y+first.size+2*g.k<=last.y+.001f);
            assert(last.y+last.size<=bottom-3*g.k+.001f);
            Preview v{{},false,{{"minecraft:emerald",1}}};
            v.info=status;
            assert(hoverIndex(v,g,initialPointer(g))==0 && hoverIndex(v,g,{first.x,first.y})==-1);
            drawInfo(g,status,infoName(status),fit,[&](float x,float y,float w,float h,auto const&,auto){
                assert(x>=g.x+7*g.k-.001f && x+w<=right-3*g.k+.001f);
                if(y<pay.y+pay.size)assert(std::abs(y+h*.5f-pay.y-pay.size*.5f)<.001f);
                for(auto c:{pay,first,last})
                    assert(x+w<=c.x || x>=c.x+c.size || y+h<=c.y || y>=c.y+c.size);
            });
        }
    }
    for(float w:{200,320,480,600,800})for(float h:{110,260,340,500})for(float px:{0.f,.5f,1.f})
    for(float py:{0.f,.5f,1.f})for(float s:{.35f,.85f,1.5f}){
        Layout l;l.x=px;l.y=py;l.pivotX=px;l.pivotY=py;l.scale=s;
        auto g=arrange(54,w,h,l);
        auto tip=fitTip(w,h,200,103,initialPointer(g),&g);
        assert(tip.x>1.99f && tip.x+tip.w<=w-1.99f && tip.y>1.99f && tip.y+tip.h<=h-1.99f);
        if(std::max(g.x,w-g.x-g.w)>=228 || std::max(g.y,h-g.y-g.h)>=122)
            assert(tip.x>=g.x+g.w || tip.x+tip.w<=g.x || tip.y+tip.h<=g.y || tip.y>=g.y+g.h);
    }
    assert(rowSprite(beaconInfo(1,3,0),true).hud.empty());
    assert(rowSprite(beaconInfo(4,3,3),true).hud.empty());
    assert(rowSprite(beaconInfo(4,3,10),true).hud=="textures/ui/regeneration_effect");
    assert(beaconSprite(123).hud.empty());
    std::cout<<"PASS: compact beacon vs furnace, payment, 2 effect icons and text never overlap in 120 layouts\n";
    std::set<unsigned> palette;
    for(auto color:{"white","orange","magenta","light_blue","yellow","lime","pink","gray","light_gray","cyan","purple","blue","brown","green","red","black","undyed"})
        palette.insert(shulkerColor(std::string("minecraft:")+color+"_shulker_box"));
    assert(palette.size()==17 && !palette.contains(0) && !shulkerColor("minecraft:chest"));
    for(float k:{.25f,.5f,.75f,1.f}) {
        auto box=menu::place(640*k,343*k,14*k,12*k,14*k);assert(box);
        auto previous=(8+624-240-69)*k;
        assert(std::abs(previous-box->entry.x-45*k)<.01f);
        assert(!box->entry.hit({previous+60*k,box->entry.y+7*k}));
    }
    std::cout<<"PASS: "<<calls<<" block status roundtrips, legacy isolation, malformed buffers, 960 HUD layouts, 540 tooltip layouts, dyes, Lamium displacement\n";
}

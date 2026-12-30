#include "facing_cache.hpp"
#include "input.hpp"
#include "test_abilities_world.cpp"
#include "weapon_resolve.hpp"
#include <iostream>
using namespace ra2assets;
#include "profiles.inc"
TEST_CASE("IFV engineer actual rules repair"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    const auto& r=ra2fixture::rulesmd();
    const auto& ini=ra2fixture::rulesmd_ini();
    wire_abilities(world,r,ini);
    world.arm_w5({}, {});
    auto add=[&](const char* id,int dx,int dy,bool vehicle,int house){
        UnitCombat c=mk(id,400,vehicle?"heavy":"none",0,15,0,{},vehicle);
        c.image=r.image(id);
        c.size=int(r.section_double(id,"Size",1));
        c.passengers=int(r.section_double(id,"Passengers",0));
        c.size_limit=int(r.section_double(id,"SizeLimit",0));
        c.sight=r.sight(id);
        world.add_combat_unit(x+dx,y+dy,house,c);
    };
    add("FV",1,1,true,0);
    add("ENGINEER",2,1,false,0);
    add("MTNK",5,1,true,0);
    add("MTNK",1,2,true,1);
    add("E1",1,0,false,0);
    auto& u=world.units();
    u[2].hp=273;u[3].hp=151;u[4].hp=111;
    Camera cam;
    Input input(world,cam,1000,500);
    auto tap=[&](int who,int target,unsigned time){
        cam.x=470-int((u[target].fx-u[target].fy)*30);
        cam.y=235-int((u[target].fx+u[target].fy-u[target].level)*15);
        input.selection().clear();input.selection().set(who);
        InputEvent e{};e.touch=true;e.x=500;e.y=240;e.button=InputEvent::Left;e.t_ms=time;
        e.kind=InputEvent::PointerDown;input.handle(e);
        REQUIRE(input.pick_unit_at(e.x,e.y)==target);
        std::cout<<"tap "<<who<<" -> "<<target<<" action="<<Input::action_name(input.action_at(e.x,e.y))<<std::endl;
        e.kind=InputEvent::PointerUp;input.handle(e);
    };
    tap(1,0,500);
    auto step=[&](int n){while(n--)world.step(1./15);};
    step(5);
    std::cout<<"engineer="<<u[1].image<<" cargo="<<u[1].cargo_of<<" mode="<<u[0].ifv_current<<" damage="<<u[0].w_damage<<" range="<<u[0].w_range<<" sight="<<u[0].sight<<" target="<<u[0].w5.heal_target<<std::endl;
    REQUIRE(u[1].cargo_of==0);
    CHECK(u[0].w5.healer);
    CHECK(u[0].w_damage<0);
    tap(0,2,1500); CHECK(input.selection().has(2)); step(300);
    std::cout<<"hp="<<u[2].hp<<" enemy="<<u[3].hp<<" infantry="<<u[4].hp<<" repairs="<<world.w5_state().repairs<<std::endl;
    CHECK(u[2].hp==400);
    CHECK(u[3].hp==151);
    CHECK(u[4].hp==111);
    CHECK(world.w5_state().repairs>0);
    world.order_unload(0);step(20);
    CHECK(u[1].cargo_of==-1);
    CHECK_FALSE(u[0].w5.healer);
    CHECK(u[0].w_damage>0);
}

#include "engineer_ride.hpp"
TEST_CASE("IFV engineer ride and capture"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    auto& r=ra2fixture::rulesmd();
    wire_abilities(world,r,ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk(r.image("FV").c_str(),200,"light",0,10,0,{},true);
    fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,1,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    EngineerRide ride;
    std::vector<Command> orders;
    auto send=[&](Command c){orders.push_back(c);apply_command(world,c);};
    REQUIRE(ride.choose(world,1,0));
    CHECK_FALSE(ride.start(world,-1,send));
    REQUIRE(ride.start(world,b,send));
    bool boarded=false,unloaded=false;
    for(int i=0;i<900 && world.buildings()[b].house!=0;i++){
        world.step(1./15);ride.tick(world,send);
        if(world.units()[1].cargo_of==0)boarded=true;
        if(boarded && world.units()[1].cargo_of<0)unloaded=true;
    }
    std::cout<<"boarded="<<boarded<<" unloaded="<<unloaded<<" commands="<<orders.size()<<" owner="<<world.buildings()[b].house<<" stage="<<ride.stage<<std::endl;
    CHECK(boarded); CHECK(unloaded); CHECK(world.buildings()[b].house==0);
    REQUIRE(orders.size()==4);
    CHECK(orders[0].mission==Mission::Enter);
    CHECK(orders[1].mission==Mission::Move);
    CHECK(orders[2].type==EventType::Deploy);
    CHECK(orders[3].mission==Mission::Capture);
}
#include "harvest.hpp"
#include "order_lines.hpp"
#include "touch_gestures.hpp"
#include <climits>
struct PhoneHarness {
    World& world_;
    Camera cam_{};
    Input input_;
    explicit PhoneHarness(World& w):world_(w),input_(w,cam_,980,520){}
    int kWinH=520,playfield_w_=980;
    bool sidebar_up_=false,campaign_=false,show_briefing_=false,input_locked_=false;
    struct Ui {bool open_=false;bool is_open()const{return false;}bool open()const{return false;}bool contains(int,int)const{return false;}} menu_,sld_,gf_abort_,lay_;
    int view_cam_[3][2]{};bool view_set_[3]{};
    int touch_mode(){return 0;}
    void deploy_selected(){}void hotkey_follow(){}int homes=0;void center_base(){++homes;}void hotkey_radar_event(unsigned){}void cycle_object(int){}
    void issue(Command c){apply_command(world_,c);}
#include "bar_input.inc"
    int local_house_=0;
#include "vehicle_effects.inc"
    void tap(int x,int y){
        InputEvent e{};e.x=x;e.y=y;e.button=InputEvent::Left;e.touch=true;
        e.kind=InputEvent::PointerDown;REQUIRE(touch_bar_handle(e));
        e.kind=InputEvent::PointerUp;REQUIRE(touch_bar_handle(e));
    }
};
TEST_CASE("IFV mobile path tap sequence and line colours"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    wire_abilities(world,ra2fixture::rulesmd(),ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk("FV",200,"light",0,10,0,{},true);fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,1,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    PhoneHarness p(world);
    p.input_.selection().set(1);
    p.cam_.x=240-(x-y)*30;p.cam_.y=80-(x+y-world.units()[0].level)*15;
    SDL_Renderer mock;
    OrderLines lines{&mock,world,p.cam_,0};
    auto car=lines.unit(world.units()[0]),dest=lines.cell(x+12,y+2);
    lines.line(car,dest,false);CHECK(mock.g>mock.r);
    Unit shooter=world.units()[0];shooter.target_building=b;
    lines.target(shooter);CHECK(mock.count==2);CHECK(mock.r>mock.g);
    p.tap(495,495);CHECK(p.touch_path_);
    p.tap(car.x,car.y-10);REQUIRE(p.ride_.stage==EngineerRide::Planning);
    p.tap(dest.x,dest.y);REQUIRE(p.ride_.stage==EngineerRide::Boarding);
    for(int i=0;i<900 && world.buildings()[b].house!=0;i++){
        world.step(1./15);p.touch_bar_tick(1./15);
    }
    CHECK(world.buildings()[b].house==0);
}
TEST_CASE("IFV harness grand cannon data"){
 const auto& r=ra2fixture::rulesmd();const auto& ini=ra2fixture::rulesmd_ini();
 BuildingTypeDef d; d.id="GTGCAN"; fill_building_weapons(r,d.id,d);
 const auto& w=d.weapon[0];
 auto proj=ini.get(w.id,"Projectile",""),wh=ini.get(w.id,"Warhead",""),image=ini.get(proj,"Image",proj);
 std::cout<<"weapon="<<w.id<<" damage="<<w.damage<<" rof="<<w.rof<<" range="<<w.min_range<<".."<<w.range<<" spread="<<w.cell_spread<<" percent="<<w.percent_at_max<<" powered="<<d.powered<<" flies="<<w.proj.flies()<<" projectile="<<proj<<" image="<<image<<" voxel="<<ra2fixture::artmd_ini().get(image,"Voxel","?")<<" WH="<<wh<<" verses="<<ini.get(wh,"Verses","")<<" anim="<<ini.get(wh,"AnimList","")<<std::endl;
 CHECK(w.valid);CHECK(w.proj.flies());CHECK(w.cell_spread>0);
}
#include "ra2assets/asset_fs.hpp"
#include "ra2assets/shp.hpp"
TEST_CASE("IFV harness grand cannon resources"){
    AssetFS fs(ra2fixture::install_base()+"/",nullptr);
    for(const char* name:{"120mm.shp","XGRYSML1.shp","XGRYSML2.shp","EXPLOSML.shp","XGRYMED1.shp","XGRYMED2.shp","EXPLOMED.shp","EXPLOLRG.shp","TWLT070.shp"}){
        std::vector<uint8_t> bytes;
        bool ok=fs.read(name,bytes);
        int frames=ok?int(ShpFile::load(bytes).count()):0;
        std::cout<<name<<" frames="<<frames<<std::endl;
        CHECK(frames>0);
    }
}
TEST_CASE("IFV harness cannon phone force ground real projectile"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    const auto& r=ra2fixture::rulesmd();
    BuildingTypeDef d; d.id="GTGCAN"; d.strength=900;fill_building_weapons(r,d.id,d);
    d.power=-100;
    BuildingTypeDef power;power.id="GAPOWR";power.power=200;power.strength=500;
    world.set_building_types({d,power});
    int bi=world.add_building(0,x,y,2,2,0,900,0,0,true);
    REQUIRE(bi==0);
    REQUIRE(world.add_building(1,x,y+4,1,1,0,500,0,0,true)>=0);
    world.enable_projectiles(ProjectileRules{});
    auto& b=world.buildings()[0];
    PhoneHarness p(world);
    p.cam_.x=140-(x-y)*30;p.cam_.y=80-(x+y-world.cell_level(x,y))*15;
    SDL_Renderer mock;
    OrderLines lines{&mock,world,p.cam_,0};
    auto tap=[&](SDL_Point pt){
        InputEvent e{};e.touch=true;e.x=pt.x;e.y=pt.y;e.button=InputEvent::Left;e.t_ms=1000;
        for(auto k:{InputEvent::PointerDown,InputEvent::PointerUp}){
            e.kind=k;if(!p.touch_bar_handle(e))p.input_.handle(e);
        }
    };
    tap(lines.cell(x,y));
    REQUIRE(p.input_.selected_building()==0);
    CHECK_FALSE(cannon_range(world,b,x+2,y));
    CHECK_FALSE(cannon_range(world,b,x+16,y));
    int tx=x+10,ty=y+2;
    tap({150,495});REQUIRE(p.touch_fire_);
    tap(lines.cell(tx,ty));
    int gx=-1,gy=-1;
    REQUIRE(cannon_decode(world,b.w6.def_target_building,gx,gy));
    CHECK(gx==tx);CHECK(gy==ty);
    lines.cannon(0);
    CHECK(mock.count==1);CHECK(mock.r>mock.g);
    for(int i=0;i<=3;i++)world.add_combat_unit(tx+i,ty,1,mk("HTNK",1000,"heavy",0,10,0,{},true));
    world.add_combat_unit(tx-2,ty,1,mk("HTNK",1000,"heavy",0,10,0,{},true));
    b.power_off=true;
    for(int i=0;i<80;i++)world.step(1./15);
    CHECK(world.take_fire_events().empty());
    CHECK(world.projectiles().empty());
    b.power_off=false;
    bool launched=false;
    for(int i=0;i<300;i++){
        world.step(1./15);
        if(!world.projectiles().empty())launched=true;
        if(launched && world.projectiles().empty())break;
    }
    CHECK(launched);
    for(int i=0;i<=3;i++)std::cout<<"distance="<<i<<" damage="<<1000-world.units()[i].hp<<std::endl;
    std::cout<<"distance=-2 damage="<<1000-world.units()[4].hp<<std::endl;
    CHECK(world.units()[4].hp<1000);
    CHECK(world.units()[4].hp>world.units()[1].hp);
    CHECK(world.units()[1].hp>world.units()[0].hp);
    for(auto& ev:world.take_projectile_events())std::cout<<"event="<<int(ev.kind)<<" xy="<<ev.x/256.-tx<<","<<ev.y/256.-ty<<" z="<<ev.z<<" frames="<<ev.flight_frames<<std::endl;
    CHECK(world.units()[0].hp<1000);CHECK(world.units()[1].hp<1000);CHECK(world.units()[3].hp==1000);
    tap({400,495});CHECK(b.w6.def_target_building==-1);
    tap({150,495});tap(lines.cell(x+2,y));
    CHECK(b.w6.def_target_building==-1);
    tap({150,495});tap(lines.cell(x+8,y+4));
    CHECK(cannon_decode(world,b.w6.def_target_building,gx,gy));
    CHECK(gx==x+8);CHECK(gy==y+4);
    CHECK(world.unit_at_cell(gx,gy)<0);
    world.take_fire_events();
    for(int i=0;i<350;i++)world.step(1./15);
    auto shots=world.take_fire_events();
    std::cout<<"empty ground repeated shots="<<shots.size()<<std::endl;
    REQUIRE(shots.size()>=2);
    for(const auto& ev:shots)CHECK(ev.building==0);
}

#include "ra2assets/cameo.hpp"
#include "gate.inc"
TEST_CASE("IFV harness country gates and art"){
    auto& r=ra2fixture::rulesmd();
    auto& ini=ra2fixture::rulesmd_ini();
    AssetFS fs(ra2fixture::install_base()+"/",nullptr);
    CameoLibrary icons(ra2fixture::install_base()+"/");
    const char* ids[]={"AMRADR","GTGCAN","TNKD","SNIPE","BEAG","TERROR","DTRUCK","DESO","TTNK"};
    const char* countries[]={"Americans","French","Germans","British","Alliance","Confederation","Africans","Arabs","Russians","YuriCountry"};
    for(int i=0;i<9;i++){
        std::string id=ids[i],im=r.image(id);
        CAPTURE(id);
        for(int j=0;j<10;j++) CHECK(rp_country_allows(r,id,countries[j])==(i==j));
        std::string icon=ra2fixture::artmd_ini().get(im,"Cameo","");
        std::vector<uint8_t> bytes;
        std::string key=i?"Primary":"SuperWeapon";
        auto weapon=ini.get(id,key,"");
        std::cout<<id<<" "<<im<<" "<<icon<<" "<<weapon<<" "<<ini.get(id,"Prerequisite","")<<std::endl;
        CHECK(!weapon.empty());
        CHECK(r.section_double(id,"TechLevel",-1)>0);
        ShpFile cameo;
        CHECK(icons.load(icon+".shp",cameo));
        if(i==0) CHECK(rp_upper(ini.get(weapon,"Type",""))=="AMERPARADROP");
        if(i==2||i==4||i==6||i==8){
            CHECK(fs.read(im+".vxl",bytes));
            CHECK(fs.read(im+".hva",bytes));
        }else if(i>1){
            REQUIRE(fs.read(im+".shp",bytes));
            CHECK(ShpFile::load(bytes).count()>0);
        }
        if(i) CHECK(!ini.get(weapon,"Warhead","").empty());
    }
}
TEST_CASE("IFV harness Iraq DESO actual rules"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    wire_abilities(world,ra2fixture::rulesmd(),ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    world.add_combat_unit(x,y,0,mk("DESO",150,"plate",0,50,0.0,{}));
    world.add_combat_unit(x+5,y,1,mk("CONS",50000,"flak",0,20,0.0,{}));
    world.add_combat_unit(x+2,y,1,mk("HARV",900,"heavy",0,20,0,{},true));
    world.units()[2].is_harvester=true;
    int bld=world.add_building(0,x+3,y+1,1,1,1,800,0,0,true);
    REQUIRE(bld>=0);
    world.enable_veterancy(VeterancyRules{});
    auto& vet=world.units()[0].vet;
    vet.recv=true;vet.veterancy=1.f;vet.vet_abilities=parse_abilities("ROF");
    REQUIRE(ability_bit(vet.vet_abilities,Ability::Rof));
    world.step(1./15);
    REQUIRE(world.order_deploy(0));
    int count=0;
    for(int i=0;i<=180;i++){
        world.step(1./15);
        for(auto& e:world.take_ability_events()) if(e.kind==Ev::Kind::Eruption) {CHECK(i%60==0);count++;}
        auto& f=world.rad_field();
        if(i%15==0)std::cout<<i<<" center="<<f.level_at(x,y)<<" edge="<<f.level_at(x+5,y)<<" hp="<<world.units()[1].hp<<std::endl;
        REQUIRE(std::abs(f.level_at(x,y)-500.*(90-i%60)/90)<.001);
        CHECK(f.level_at(x+5,y)<f.level_at(x,y));
        CHECK(f.level_at(x+11,y)==0);
    }
    CHECK(count==4);
    CHECK(world.units()[2].hp==900);
    CHECK(world.buildings()[bld].hp==800);
    CHECK(world.units()[0].hp==150);
    CHECK(world.units()[1].hp<50000);
    REQUIRE(world.order_deploy(0));
    for(int i=0;i<121;i++) world.step(1./15);
    CHECK(world.rad_field().live_sites()==0);
    CHECK(world.rad_field().total()==0);
}
TEST_CASE("IFV harness GRIZZLY force fire empty ground"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    auto& r=ra2fixture::rulesmd();
    auto w=resolve_weapon_spec(r,ra2fixture::rulesmd_ini(),r.primary("MTNK"));
    REQUIRE(w.proj.flies());
    auto tank=mk("MTNK",300,"heavy",w.damage,w.rof,w.range,w.verses,true);
    tank.proj=w.proj; tank.rot=int(r.section_double("MTNK","ROT",0));tank.turret=true;
    tank.cell_spread=w.cell_spread;
    world.enable_projectiles(ProjectileRules{});
    world.add_combat_unit(x,y,0,tank);
    world.step(1./15);
    REQUIRE(world.group_attack_cell(0,{0},x+4,y)==1);
    int shots=0,hits=0;
    for(int i=0;i<200;i++){
        world.step(1./15);
        for(auto& p:world.projectiles()){
            CHECK(p.tx==(x+4)*256);
            CHECK(p.ty==y*256);
        }
        for(auto& e:world.take_projectile_events()){
            if(e.kind==ProjectileEvent::Launch)shots++;
            if(e.kind==ProjectileEvent::Detonate){
                CHECK(e.flight_frames>0);
                CHECK(std::abs(e.x-(x+4)*256)<=128);
                hits++;
            }
        }
    }
    std::cout<<"MTNK ground launches="<<shots<<" detonations="<<hits<<std::endl;
    CHECK(shots>=2);
    CHECK(hits>=2);
}


TEST_CASE("IFV harness Grand Cannon visible barrel"){
    auto& ini=ra2fixture::rulesmd_ini();
    auto& art=ra2fixture::artmd_ini();
    AssetFS fs(ra2fixture::install_base()+"/",nullptr);
    CHECK(ini.get("GGI","UIName","")=="Name:GuardianGI");
    for(auto id:{"GAREFN","NAREFN"}){
        CHECK(art.get(id,"Foundation","")=="4x3");
        CHECK(art.get(id,"QueueingCell","")=="4,1");
    }
    std::vector<uint8_t> bytes;
    REQUIRE(fs.read("voxels.vpl",bytes));
    auto vpl=Vpl::load(bytes.data(),bytes.size());
    auto t=ini.get("GTGCAN","TurretAnim","");
    REQUIRE(t=="GTGCANTUR");
    for(auto part:{t,t.substr(0,t.size()-3)+"BARL"}){
        REQUIRE(fs.read(part+".vxl",bytes));
        auto m=load_vxl(bytes.data(),bytes.size());
        REQUIRE(fs.read(part+".hva",bytes));
        auto h=load_hva(bytes.data(),bytes.size());
        Palette pal{};
        for(int i=0;i<256;i++)pal[i]=Rgba{255,255,255,255};
        auto set=build_facing_set(m,h,32,vpl,pal);
        REQUIRE(set.sprites.size()==32);
        int width=0;
        for(auto& sp:set.sprites){
            CHECK(sp.w>0);
            CHECK(sp.h>0);
            width=std::max(width,sp.w);
        }
        std::cout<<part<<" facings="<<set.sprites.size()<<" max width="<<width<<std::endl;
    }
}

TEST_CASE("IFV harness repair wrench asset"){
    auto mix=MixFile::open_path(ra2fixture::install_base()+"/ra2md.mix").open_nested("conqmd.mix");
    auto entry=mix.find(std::string("pips.shp"));
    REQUIRE(entry!=nullptr);
    auto shp=ShpFile::load(mix.read(*entry));
    std::cout<<"PIPS.SHP frames="<<shp.count()<<" wrench=20"<<std::endl;
    REQUIRE(shp.count()>20);
}
TEST_CASE("IFV harness mode details"){
 auto& ini=ra2fixture::rulesmd_ini();auto& r=ra2fixture::rulesmd();
 AssetFS fs(ra2fixture::install_base()+"/",nullptr);
 for(auto& kv:ini.section("FV"))if(rp_upper(kv.first).find("TURRET")!=std::string::npos)std::cout<<kv.first<<"="<<kv.second<<" ";
 for(auto id:{"ENGINEER","GGI","E1","FV","GAWEAP","NAWEAP"}){
 auto m=ini.get(id,"IFVMode","0");auto w=ini.get("FV","Weapon"+std::to_string(atoi(m.c_str())+1),"");
 std::cout<<std::endl<<id<<" image="<<r.image(id)<<" mode="<<m<<" weapon="<<w<<" dmg="<<r.weapon_damage(w)<<" rof="<<r.weapon_rof(w)<<" primary="<<r.primary(id)<<" secondary="<<ini.get(id,"Secondary","")<<" opentop="<<ini.get(id,"OpenTransportWeapon","")<<" foundation="<<ra2fixture::artmd_ini().get(id,"Foundation","")<<std::endl;
 }
 for(int i=0;i<8;i++){std::vector<uint8_t> b;std::cout<<"tur"<<i<<"="<<fs.read(r.image("FV")+"tur"+std::to_string(i)+".vxl",b)<<" ";}std::cout<<std::endl;
}
TEST_CASE("IFV harness factory door and same type"){
    ABIL_WORLD(w,x,y);
    BuildingTypeDef d;d.id="GAWEAP";d.fw=5;d.fh=3;d.strength=1000;
    w.set_building_types({d});
    REQUIRE(w.add_building(0,x,y,5,3,0,1000,0,0,true)==0);
    auto c=mk("MTNK",300,"heavy",30,40,5,{},true);
    REQUIRE(w.launch_unit(0,d,c)==0);
    CHECK(w.units()[0].cell_x==x+5);CHECK(w.units()[0].cell_y==y+1);
    w.add_combat_unit(x+6,y+2,0,c);
    w.add_combat_unit(x+7,y+2,1,c);
    PhoneHarness h(w);h.cam_.x=240-(x-y)*30;h.cam_.y=100-(x+y)*15;
    h.input_.selection().set(0);h.touch_command(h.TB_ADD,false,1);
    CHECK(h.input_.selection().has(1));CHECK_FALSE(h.input_.selection().has(2));
}
TEST_CASE("IFV harness real passenger repair interval and GGI"){
    ABIL_WORLD(w,x,y);
    auto& r=ra2fixture::rulesmd();
    wire_abilities(w,r,ra2fixture::rulesmd_ini());
    w.arm_w5({},{});
    auto c=mk("FV",300,"light",30,40,5,{},true);c.passengers=1;
    w.add_combat_unit(x,y,0,c);
    w.add_combat_unit(x+1,y,0,mk("ENGINEER",100,"none",0,10,0,{}));
    w.add_combat_unit(x+2,y,0,mk("GGI",100,"none",0,10,0,{}));
    w.add_combat_unit(x,y+1,0,mk("MTNK",500,"heavy",0,10,0,{},true));
    auto& us=w.units();w.step(1./15);
    us[0].cargo={1};us[1].cargo_of=0;us[3].hp=100;
    int last=-1;
    for(int k=0;k<190;k++){
        int hp=us[3].hp;w.step(1./15);
        if(us[3].hp>hp){
            std::cout<<"repair frame "<<k<<" amount "<<us[3].hp-hp<<std::endl;
            if(last>=0){CHECK(k-last>=75);CHECK(k-last<=85);}
            last=k;
        }
    }
    REQUIRE(last>=150);
    us[0].cargo={2};us[1].cargo_of=-1;us[2].cargo_of=0;w.step(1./15);
    std::cout<<"GGI mode "<<us[0].ifv_current<<" damage "<<us[0].w_damage<<" flies "<<us[0].w_proj.flies()<<std::endl;
    CHECK(us[0].ifv_current==16);
    CHECK(us[0].w_damage==30);
}
TEST_CASE("IFV harness Battle Fortress GGI slot and shot"){
    ABIL_WORLD(w,x,y);
    auto& r=ra2fixture::rulesmd();
    UnitProfileW5 profile;profile.open_topped=true;
    w.arm_w5({},{{"BFRT",profile}});
    auto fort=mk("BFRT",600,"heavy",0,40,5,{},true);fort.passengers=5;
    w.add_combat_unit(x,y,0,fort);
    auto gg=mk("GGI",100,"none",15,10,4,{},false);
    gg.secondary=resolve_type_weapons(r,"GGI").slot[1];
    gg.w6.open_transport_weapon=int(r.section_double("GGI","OpenTransportWeapon",-1));
    REQUIRE(gg.secondary.valid);
    w.add_combat_unit(x+1,y,0,gg);
    w.add_combat_unit(x+3,y,1,mk("MTNK",500,"heavy",0,10,0,{},true));
    auto& us=w.units();
    us[0].cargo={1};us[1].cargo_of=0;
    bool fired=false;
    for(int k=0;k<15;++k){
        w.step(1./15);
        for(auto& e:w.take_fire_events())if(e.weapon=="OpenTopped"){
            CHECK(e.unit==0);CHECK(e.slot==1);CHECK(e.target_unit==2);fired=true;
        }
    }
    CHECK(us[1].w_active==1);CHECK(fired);
    CHECK(us[2].hp<500);
    std::cout<<"Fortress GGI "<<gg.secondary.id<<" shot="<<fired<<" hp="<<us[2].hp<<std::endl;
}
TEST_CASE("IFV harness repair depot and GI art"){
 auto& art=ra2fixture::artmd_ini();auto& ini=ra2fixture::rulesmd_ini();
 for(auto id:{"GADEPT","NADEPT"}){
    CHECK(ini.get(id,"UnitRepair","")=="yes");
    for(auto k:{"SpecialAnim","SpecialAnimTwo","SpecialAnimThree"})CHECK_FALSE(art.get(id,k,"").empty());
 }
 CHECK(art.get("GISequence","DeployedFire","")=="315,6,6");
 ABIL_WORLD(w,x,y);
 PhoneHarness h(w);
 REQUIRE(h.touch_btn_count()==15);
 auto home=h.touch_btn_rect(13),five=h.touch_btn_rect(4);
 CHECK(home.x==five.x);CHECK(home.y>=five.y+five.h);
 h.tap(home.x+10,home.y+10);CHECK(h.homes==1);
}
TEST_CASE("IFV harness idle guard respects actual range"){
 ABIL_WORLD(w,x,y);
 auto c=mk("GI",300,"none",10,30,4,{},false);
 w.add_combat_unit(x,y,0,c);
 w.add_combat_unit(x+5,y,1,c);
 for(int i=0;i<30;++i)w.step(1./15);
 CHECK(w.units()[0].target==-1);
 CHECK(w.units()[0].cell_x==x);
}
TEST_CASE("IFV harness deployed GI projected aim and neutral ramp"){
 ABIL_WORLD(w,x,y);
 ra2assets::Palette base{};
 auto neutral=w.house_palette(base,2);
 CHECK(neutral[16].r>240);CHECK(neutral[16].r==neutral[16].g);CHECK(neutral[16].g==neutral[16].b);
 InfTable t;
 t.e[kSqDeployed]={292,1,1,-1,true};
 t.e[kSqDeployedFire]={315,6,6,-1,true};
 w.enable_infantry_anims(0,0);w.set_inf_table("GI",t);
 auto c=mk("GI",300,"none",10,30,7,{},false);
 w.add_combat_unit(x,y,0,c);
 w.add_combat_unit(x+4,y+2,1,mk("MTNK",500,"heavy",0,10,0,{},true));
 auto& u=w.units()[0];u.deployed=true;u.deploy_fire=true;
 u.target=1;u.fire_flash=0.3;
 w.step(1./15);
 CHECK(u.facing==5);CHECK(u.frame>=345);CHECK(u.frame<351);
}
TEST_CASE("IFV DESO timing source"){
 auto& ini=ra2fixture::rulesmd_ini();
 auto gun=ini.get("DESO","Secondary","");
 std::cout<<"DESO timing "<<gun<<" rof "<<ini.get(gun,"ROF","")<<" level "<<ini.get(gun,"RadLevel","")<<" duration "<<ini.get("Radiation","RadDurationMultiple","")<<" delay "<<ini.get("Radiation","RadLevelDelay","")<<std::endl;
}
TEST_CASE("IFV post unload walking path tap sequence and line colours"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    wire_abilities(world,ra2fixture::rulesmd(),ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk("FV",200,"light",0,10,0,{},true);fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,1,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    PhoneHarness p(world);
    p.input_.selection().set(1);
    p.cam_.x=240-(x-y)*30;p.cam_.y=80-(x+y-world.units()[0].level)*15;
    SDL_Renderer mock;
    OrderLines lines{&mock,world,p.cam_,0};
    auto car=lines.unit(world.units()[0]),dest=lines.cell(x+12,y+2);
    lines.line(car,dest,false);CHECK(mock.g>mock.r);
    Unit shooter=world.units()[0];shooter.target_building=b;
    lines.target(shooter);CHECK(mock.count==2);CHECK(mock.r>mock.g);
    p.tap(495,495);CHECK(p.touch_path_);
    p.tap(car.x,car.y-10);REQUIRE(p.ride_.stage==EngineerRide::Planning);
    auto stop=lines.cell(x+6,y+2),walk=lines.cell(x+9,y+4);
    p.tap(stop.x,stop.y);p.tap(walk.x,walk.y);
    REQUIRE(p.ride_.points.size()==2);
    bool walked=false;
    p.tap(dest.x,dest.y);REQUIRE(p.ride_.stage==EngineerRide::Boarding);
    for(int i=0;i<900 && world.buildings()[b].house!=0;i++){
        world.step(1./15);p.touch_bar_tick(1./15);
        const auto& e=world.units()[1];
        if(e.cargo_of<0 && e.cell_x==x+9 && e.cell_y==y+4)walked=true;
    }
    CHECK(walked);
    CHECK(world.units()[0].cell_x==x+6);
    CHECK(world.buildings()[b].house==0);
}

TEST_CASE("IFV mobile mining and repair render"){
 ABIL_WORLD(w,x,y);
 auto c=mk("MTNK",300,"heavy",0,40,5,{},true);
 w.add_combat_unit(x,y,0,c);
 w.add_combat_unit(x+1,y,0,c);
 auto& u=w.units()[0];auto& v=w.units()[1];
 PhoneHarness h(w);
 h.cam_.x=240-(x-y)*30;h.cam_.y=100-(x+y-u.level)*15;
 SDL_Renderer mock;
 u.is_harvester=true;u.harv=HarvState::Harvesting;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==42);
 u.harv=HarvState::MoveToOre;mock.count=0;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==0);
 u.w5.healer=true;u.w5.heal_target=1;v.hp=100;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==4);
 u.w5.heal_target=-1;v.hp=v.max_hp;mock.count=0;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==4);
 for(int i=0;i<15;++i)w.step(1./15);
 mock.count=0;h.draw_vehicle_effects(&mock);CHECK(mock.count==0);
 int b=w.add_building(0,x+4,y,2,2,0,100,0,0,true);
 REQUIRE(b>=0);
 w.buildings()[b].w7.depot_client=1;
 w.buildings()[b].w7.depot_next=20;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==4);
}
TEST_CASE("IFV manual unload resume path tap sequence and line colours"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    wire_abilities(world,ra2fixture::rulesmd(),ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk("FV",200,"light",0,10,0,{},true);fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,1,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    PhoneHarness p(world);
    p.input_.selection().set(1);
    p.cam_.x=240-(x-y)*30;p.cam_.y=80-(x+y-world.units()[0].level)*15;
    SDL_Renderer mock;
    OrderLines lines{&mock,world,p.cam_,0};
    auto car=lines.unit(world.units()[0]),dest=lines.cell(x+12,y+2);
    lines.line(car,dest,false);CHECK(mock.g>mock.r);
    Unit shooter=world.units()[0];shooter.target_building=b;
    lines.target(shooter);CHECK(mock.count==2);CHECK(mock.r>mock.g);
    p.tap(495,495);CHECK(p.touch_path_);
    p.tap(car.x,car.y-10);REQUIRE(p.ride_.stage==EngineerRide::Planning);
    auto stop=lines.cell(x+6,y+2),walk=lines.cell(x+9,y+4);
    p.tap(stop.x,stop.y);p.tap(walk.x,walk.y);
    REQUIRE(p.ride_.points.size()==2);
    bool walked=false;
    p.tap(495,495);REQUIRE(p.ride_.stage==EngineerRide::Boarding);
    bool deployed=false;
    for(int i=0;i<900 && !walked;i++){
        world.step(1./15);p.touch_bar_tick(1./15);
        if(!deployed && p.ride_.stage==EngineerRide::Driving){
            p.input_.selection().set(0);
            p.touch_command(p.TB_DEPLOY,false,2);
            REQUIRE(p.ride_.active());
            apply_command(world,make_whom(world,EventType::Deploy,{0}));
            deployed=true;
        }
        const auto& e=world.units()[1];
        if(e.cargo_of<0 && e.cell_x==x+9 && e.cell_y==y+4)walked=true;
    }
    CHECK(deployed);CHECK(walked);
}
TEST_CASE("IFV radiation stock parameters"){
 auto& ini=ra2fixture::rulesmd_ini();
 for(auto id:{"RadEruptionWeapon","DESO","CMIN","HARV","GAWEAT","GACSPH","NAMISL","NAIRON","YAPPET","YAGNTC"})
 std::cout<<id<<" dmg "<<ini.get(id,"Damage","")<<" radimmune "<<ini.get(id,"ImmuneToRadiation","")<<" sw "<<ini.get(id,"SuperWeapon","")<<" wh "<<ini.get(id,"Warhead","")<<std::endl;
}

#include "sidebar.hpp"
TEST_CASE("IFV defense strip scroll and superweapon limits"){
 ABIL_WORLD(w,x,y);
 std::vector<BuildingTypeDef> defs(7);
 const char* ids[]={"NAMISL","GAWEAT","NAIRON","GACSPH","YAPPET","YAGNTC","AMRADR"};
 for(int i=0;i<7;i++)defs[i].id=ids[i];
 w.set_building_types(defs);
 for(int i=0;i<7;++i){
    int b=w.add_building(i,x+i,y,1,1,0,300,0,0,true);
    REQUIRE(b>=0);
    CHECK(w.superweapon_built(0,i)==(i!=6));
    CHECK_FALSE(w.superweapon_built(1,i));
    w.buildings()[b].alive=false;
    CHECK_FALSE(w.superweapon_built(0,i));
 }
 std::vector<int> items(30,1);
 items.push_back(-106);
 items.push_back(-101);
 auto lay=SidebarLayout::compute(1156,520,items,99);
 REQUIRE(lay.cameos.size()>=2);
 auto c=lay.cameos.back();
 CHECK(c.type==-101);
 CHECK(lay.cameos[lay.cameo_at(c.rect.x+1,c.rect.y+1)].type==-101);
 CHECK_FALSE(lay.radar.contains(c.rect.x+1,c.rect.y+1));
}
TEST_CASE("IFV miner scoop geometry"){
 AssetFS fs(ra2fixture::install_base()+"/",nullptr);
 std::vector<uint8_t> bytes;
 REQUIRE(fs.read("voxels.vpl",bytes));
 auto vpl=Vpl::load(bytes.data(),bytes.size());
 for(std::string id:{"HARV","CMIN"}){
    REQUIRE(fs.read(id+".vxl",bytes));auto m=load_vxl(bytes.data(),bytes.size());
    REQUIRE(fs.read(id+".hva",bytes));auto h=load_hva(bytes.data(),bytes.size());
    Palette pal{};for(int k=0;k<256;k++)pal[k]=Rgba{255,255,255,255};
    auto set=build_facing_set(m,h,32,vpl,pal);
    REQUIRE(set.sprites.size()==32);
    ABIL_WORLD(w,x,y);
    auto c=mk(id.c_str(),300,"heavy",0,40,5,{},true);
    w.add_combat_unit(x,y,0,c);
    auto& u=w.units()[0];u.is_harvester=true;u.chrono_miner=id=="CMIN";u.harv=HarvState::Harvesting;
    PhoneHarness harness(w);
    harness.cam_.x=240-(x-y)*30;harness.cam_.y=100-(x+y-u.level)*15;
    for(int f=0;f<32;++f){
        SDL_Renderer mock;
        u.body_facing=f*2048;
        harness.draw_vehicle_effects(&mock);
        REQUIRE(mock.num_points==14);
        auto origin=OrderLines{&mock,w,harness.cam_,0}.unit(u);
        auto& sp=set.sprites[f];
        // At frame zero particle 7 reaches the lip. Compare its center with the VXL silhouette.
        int dx=mock.points[7].x-origin.x,dy=mock.points[7].y+1-origin.y;
        bool contact=false;
        for(int j=-2;j<=2;++j)for(int k=-2;k<=2;++k){
            int px=sp.anchor_x+dx+k,py=sp.anchor_y+dy+j;
            if(px>=0 && px<sp.w && py>=0 && py<sp.h && sp.rgba[(py*sp.w+px)*4+3])contact=true;
        }
        CAPTURE(id);CAPTURE(f);CHECK(contact);
        double dist=std::hypot(dx,2*(dy+3));
        CHECK(std::abs(dist-m.sections.front().max_bounds[0])<3);
    }
 }
}


TEST_CASE("IFV route waits for command arrival, not display frames"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("GI",100,"none",0,10,0,{}));
 PhoneHarness h(w);std::vector<Command> orders;
 h.input_.set_command_sink([&](Command c){orders.push_back(c);});
 h.route_ids_={0};h.route_={{x+4,y},{x+7,y}};h.touch_path_=true;
 h.touch_command(h.TB_PATH,false,0);
 REQUIRE(orders.size()==1);
 for(int i=0;i<120;i++)h.touch_bar_ui(1./30);
 CHECK(h.route_.size()==2);
 for(int i=0;i<15;++i){w.step(1./15);h.touch_bar_tick(1./15);}
 REQUIRE(orders.size()==1);
 apply_command(w,orders.front());
 for(int i=0;i<240 && orders.size()==1;++i){w.step(1./15);h.touch_bar_tick(1./15);}
 REQUIRE(orders.size()==2);
 CHECK(w.units()[0].cell_x==x+4);
 apply_command(w,orders.back());
 for(int i=0;i<240 && !h.route_.empty();++i){w.step(1./15);h.touch_bar_tick(1./15);}
 CHECK(h.route_.empty());CHECK(w.units()[0].cell_x==x+7);
}
TEST_CASE("IFV engineer chooses alternate drop when requested point is occupied"){
 ABIL_WORLD(w,x,y);
 auto c=mk("FV",200,"light",0,10,0,{},true);
 w.add_combat_unit(x,y,0,c);
 w.add_combat_unit(x+5,y,0,c);
 EngineerRide r;r.car=0;r.owner=0;r.points={{x+5,y}};
 REQUIRE(r.find_stop(w,x+5,y,1,1,1));
 CHECK_FALSE((r.x==x+5 && r.y==y));
 CHECK(std::max(std::abs(r.x-x-5),std::abs(r.y-y))==1);
 CHECK_FALSE(r.find_stop(w,-10,-10,1,1,1));
}
TEST_CASE("IFV engineer lost move command replans then captures"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    auto& r=ra2fixture::rulesmd();
    wire_abilities(world,r,ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk(r.image("FV").c_str(),200,"light",0,10,0,{},true);
    fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,1,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    EngineerRide ride;
    std::vector<Command> orders;
    auto send=[&](Command c){orders.push_back(c);if(orders.size()!=2)apply_command(world,c);};
    REQUIRE(ride.choose(world,1,0));
    CHECK_FALSE(ride.start(world,-1,send));
    REQUIRE(ride.start(world,b,send));
    bool boarded=false,unloaded=false;
    for(int i=0;i<900 && world.buildings()[b].house!=0;i++){
        world.step(1./15);ride.tick(world,send);
        if(world.units()[1].cargo_of==0)boarded=true;
        if(boarded && world.units()[1].cargo_of<0)unloaded=true;
    }
    CHECK(boarded);CHECK(unloaded);CHECK(world.buildings()[b].house==0);
    REQUIRE(orders.size()>=5);
    CHECK(orders[1].mission==Mission::Move);
    CHECK(orders[2].mission==Mission::Move);
}
TEST_CASE("IFV group waypoints preserve formation and advance"){
 ABIL_WORLD(w,x,y);
 auto c=mk("GI",100,"none",0,10,0,{});
 w.add_combat_unit(x,y,0,c);w.add_combat_unit(x,y+1,0,c);
 PhoneHarness h(w);
 h.input_.set_command_sink([&](Command cmd){apply_command(w,cmd);});
 h.route_ids_={0,1};h.route_={{x+4,y+1},{x+8,y+2}};h.touch_path_=true;
 h.touch_command(h.TB_PATH,false,0);
 for(int i=0;i<480 && !h.route_.empty();++i){w.step(1./15);h.touch_bar_tick(1./15);}
 CHECK_FALSE(h.route_blocked_);CHECK(h.route_.empty());
 for(auto& u:w.units())CHECK(std::max(std::abs(u.cell_x-x-8),std::abs(u.cell_y-y-2))<=1);
}
TEST_CASE("IFV neutral capture after rear exit and walking waypoint"){
    REQUIRE(ra2fixture::mapsmd03_available());
    ABIL_WORLD(world,x,y);
    world.set_house(0,{World::Side::Allied,0,"",0,true});
    world.set_house(2,{World::Side::Neutral,2,"",2,false});
    REQUIRE_FALSE(world.is_enemy(0,2));
    BuildingTypeDef oil;
    oil.id="CAOILD";
    oil.capturable=ra2fixture::rulesmd().section_flag(oil.id,"Capturable",false);
    REQUIRE(oil.capturable);
    world.set_building_types({oil});
    wire_abilities(world,ra2fixture::rulesmd(),ra2fixture::rulesmd_ini());
    world.arm_w5({},{});
    auto fv=mk("FV",200,"light",0,10,0,{},true);fv.passengers=1;fv.size_limit=1;
    world.add_combat_unit(x+3,y+2,0,fv);
    world.add_combat_unit(x,y+2,0,mk("ENGINEER",100,"none",0,10,0,{}));
    int b=world.add_building(0,x+12,y+2,2,2,2,100,0,0,true);
    REQUIRE(b>=0);
    world.step(1./15);
    PhoneHarness p(world);
    p.input_.selection().set(1);
    p.cam_.x=240-(x-y)*30;p.cam_.y=80-(x+y-world.units()[0].level)*15;
    SDL_Renderer mock;
    OrderLines lines{&mock,world,p.cam_,0};
    auto car=lines.unit(world.units()[0]),dest=lines.cell(x+12,y+2);
    lines.line(car,dest,false);CHECK(mock.g>mock.r);
    Unit shooter=world.units()[0];shooter.target_building=b;
    lines.target(shooter);CHECK(mock.count==2);CHECK(mock.r>mock.g);
    p.tap(495,495);CHECK(p.touch_path_);
    p.tap(car.x,car.y-10);REQUIRE(p.ride_.stage==EngineerRide::Planning);
    auto stop=lines.cell(x+6,y+2),walk=lines.cell(x+9,y+4);
    p.tap(stop.x,stop.y);p.tap(walk.x,walk.y);
    REQUIRE(p.ride_.points.size()==2);
    bool walked=false,aboard=false,exited=false;
    p.tap(dest.x,dest.y);REQUIRE(p.ride_.stage==EngineerRide::Boarding);
    for(int i=0;i<900 && world.buildings()[b].house!=0;i++){
        world.step(1./15);p.touch_bar_tick(1./15);
        const auto& e=world.units()[1];
        if(e.cargo_of==0)aboard=true;
        if(aboard && !exited && e.cargo_of<0){
            const auto& v=world.units()[0];
            const double f=facing_u16_from_delta(e.cell_x-v.cell_x,e.cell_y-v.cell_y);
            CHECK(std::cos((f-v.body_facing)*6.28318530718/65536.)<-.90);
            exited=true;
        }
        if(e.cargo_of<0 && e.cell_x==x+9 && e.cell_y==y+4)walked=true;
    }
    CHECK(exited);CHECK(walked);
    CHECK(world.units()[0].cell_x==x+6);
    CHECK(world.buildings()[b].house==0);
}


TEST_CASE("IFV eight rear exits, alternate and boxed"){
 for(int i=0;i<8;i++){
    auto p=rear_eject_cell(5,5,i*8192,[](int,int){return true;});
    const Cellxy expected[]={{5,6},{4,6},{4,5},{4,4},{5,4},{6,4},{6,5},{6,6}};
    CHECK(p.x==expected[i].x);CHECK(p.y==expected[i].y);
 }
 auto side=rear_eject_cell(5,5,0,[](int x,int y){return x!=5 && y==6;});
 CHECK(side.y==6);
 CHECK(rear_eject_cell(5,5,0,[](int,int y){return y<=5;}).x==-1);
}
TEST_CASE("IFV touch path move attack unit attack building resume"){
 ABIL_WORLD(w,x,y);
 auto tank=mk("MTNK",400,"heavy",70,10,5,{},true);
 w.add_combat_unit(x,y,0,tank);
 w.add_combat_unit(x+7,y,1,mk("CONS",100,"none",0,10,0,{}));
 int b=w.add_building(0,x+10,y+1,2,2,1,200,0,0,true);
 REQUIRE(b>=0);
 PhoneHarness h(w);h.input_.selection().set(0);
 h.input_.set_command_sink([&](Command c){apply_command(w,c);});
 h.cam_.x=220-(x-y)*30;h.cam_.y=70-(x+y-w.units()[0].level)*15;
 SDL_Renderer mock;OrderLines lines{&mock,w,h.cam_,0};
 auto move=lines.cell(x+3,y),enemy=lines.unit(w.units()[1]),base=lines.cell(x+10,y+1),end=lines.cell(x+12,y+4);
 h.tap(495,495);h.tap(move.x,move.y);h.tap(enemy.x,enemy.y-10);h.tap(base.x,base.y);h.tap(end.x,end.y);
 REQUIRE(h.route_.size()==4);
 CHECK(h.route_[0].target.none());CHECK(h.route_[1].target.is_unit());CHECK(h.route_[2].target.is_building());
 h.tap(495,495);
 for(int i=0;i<250 && h.route_.size()==4;i++){w.step(1./15);h.touch_bar_tick(1./15);}
 REQUIRE(h.route_.size()==3);CHECK(w.units()[0].target==1);
 w.units()[1].alive=false;w.step(1./15);h.touch_bar_tick(1./15);
 REQUIRE(h.route_.size()==2);CHECK(w.units()[0].target_building==b);
 w.buildings()[b].house=0;w.step(1./15);h.touch_bar_tick(1./15);
 CHECK(w.units()[0].target_building==-1);
 for(int i=0;i<300 && !h.route_.empty();i++){w.step(1./15);h.touch_bar_tick(1./15);}
 CHECK(h.route_.empty());CHECK(w.units()[0].cell_x==x+12);
}
TEST_CASE("IFV route attack move toggle"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("GI",100,"none",20,10,4,{}));
 PhoneHarness h(w);h.input_.selection().set(0);
 h.cam_.x=220-(x-y)*30;h.cam_.y=70-(x+y-w.units()[0].level)*15;
 h.tap(495,495);h.tap(280,495);REQUIRE(h.touch_path_);REQUIRE(h.touch_attack_);
 h.tap(370,145);REQUIRE(h.route_.size()==1);CHECK(h.route_.front().attack_move);
 h.tap(495,495);CHECK(w.units()[0].tg.mission==29);
}
TEST_CASE("IFV route actual kill then walk, captured final target drops"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("GI",200,"none",60,4,5,{}));
 w.add_combat_unit(x+3,y,1,mk("CONS",100,"none",0,20,0,{}));
 int b=w.add_building(0,x+8,y+2,2,2,1,300,0,0,true);
 REQUIRE(b>=0);
 PhoneHarness h(w);h.input_.selection().set(0);
 h.input_.set_command_sink([&](Command c){apply_command(w,c);});
 h.route_ids_={0};h.route_.emplace_back(x+3,y,Target::unit(w,1));
 h.route_.emplace_back(x+4,y+1);
 h.route_.emplace_back(x+8,y+2,Target::building(b));
 h.touch_path_=true;h.touch_command(h.TB_PATH,false,0);
 for(int i=0;i<350 && h.route_.size()>1;i++){w.step(1./15);h.touch_bar_tick(1./15);}
 CHECK(w.units()[1].hp<=0);
 REQUIRE(h.route_.size()==1);
 CHECK(w.units()[0].cell_x==x+4);
 CHECK(w.units()[0].target_building==b);
 w.buildings()[b].house=0;
 w.step(1./15);h.touch_bar_tick(1./15);
 CHECK(h.route_.empty());CHECK(w.units()[0].target_building==-1);
}
#include "tank_crush.hpp"
#include "combat.hpp"
TEST_CASE("IFV crush button foundation damage and exit"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("MTNK",400,"heavy",0,30,0,{},true));
 int b=w.add_building(0,x+6,y,2,2,1,600,0,0,true);
 REQUIRE(b>=0);
 PhoneHarness h(w);h.input_.selection().set(0);
 h.cam_.x=220-(x-y)*30;h.cam_.y=70-(x+y-w.units()[0].level)*15;
 SDL_Renderer mock;OrderLines lines{&mock,w,h.cam_,0};auto base=lines.cell(x+6,y);
 h.tap(670,495);REQUIRE(h.touch_move_);h.tap(base.x,base.y);
 REQUIRE(!w.units()[0].path.empty());
 CHECK(w.units()[0].path.back().x==x+6);
 for(int i=0;i<150;i++) w.step(1./15);
 REQUIRE(w.units()[0].cell_x==x+6);
 w.add_combat_unit(x,y+4,1,mk("CONS",100,"none",41,30,0,{}));
 auto& u=w.units()[0];auto& a=w.units()[1];
 auto hit=[&](){damage_area(w,w.units(),w.buildings(),const_cast<Occupancy&>(w.occupancy()),a,1,-1,unit_lept_x(u),unit_lept_y(u),unit_lept_z(u));};
 int hp=w.buildings()[b].hp,old=u.hp;
 hit();REQUIRE(u.hp<old);
 CHECK(hp-w.buildings()[b].hp==(old-u.hp)/2);
 w.group_move(0,{0},x,y);
 for(int i=0;i<150;i++) w.step(1./15);
 CHECK(u.cell_x==x);
}
TEST_CASE("IFV crush infantry tank classes"){
 ABIL_WORLD(w,x,y);
 Unit v;v.crushable=true;
 for(auto id:{"MTNK","HTNK","APOC","SREF","MGTK"}){
   auto c=mk(id,400,"heavy",0,30,0,{},true);
   bool heavy=std::string(id)!="SREF" && std::string(id)!="MGTK";
   c.crusher=!heavy;
   auto& u=w.add_combat_unit(x+int(w.units().size()),y,0,c);
   CHECK(u.crusher==heavy);CHECK(can_crush(u,v)==heavy);
 }
}
TEST_CASE("IFV crush occupied infantry destination"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("HTNK",400,"heavy",0,30,0,{},true));
 auto v=mk("CONS",100,"none",0,30,0,{});
 v.crushable=true;
 w.add_combat_unit(x+3,y,1,v);
 apply_command(w,make_mega(w,{0},Mission::QMove,Target::unit(w,1),{}));
 for(int i=0;i<100;i++) w.step(1./15);
 CHECK(w.units()[0].cell_x==x+3);
 CHECK((!w.units()[1].alive || w.units()[1].hp<=0));
}
TEST_CASE("IFV single foundation reservation and firing on arrival"){
 ABIL_WORLD(w,x,y);
 const auto& r=ra2fixture::rulesmd();
 auto weapon=resolve_weapon_spec(r,ra2fixture::rulesmd_ini(),r.primary("MTNK"));
 auto tank=mk("MTNK",400,"heavy",weapon.damage,weapon.rof,weapon.range,weapon.verses,true);
 tank.proj=weapon.proj; tank.turret=true; tank.rot=int(r.section_double("MTNK","ROT",0));
 tank.cell_spread=weapon.cell_spread;
 w.enable_projectiles(ProjectileRules{});
 w.add_combat_unit(x,y,0,tank);
 w.add_combat_unit(x,y+2,0,tank);
 int size=3;
 SUBCASE("single cell"){size=1;}
 SUBCASE("two by two"){size=2;}
 SUBCASE("three by three"){size=3;}
 int b=w.add_building(0,x+6,y,size,size,1,5000,0,0,true);
 REQUIRE(b>=0);
 auto press=[&](std::vector<int> ids){apply_command(w,make_mega(w,ids,Mission::QMove,Target::building(b),{}));};
 press({0,1}); REQUIRE(w.units()[0].moving());CHECK(!w.units()[1].moving());
 press({1}); CHECK(!w.units()[1].moving());
 int before=w.buildings()[b].hp;
 for(int i=0;i<150;++i) w.step(1./15);
 auto& u=w.units()[0];
 REQUIRE(u.cell_x==x+6);
 CHECK(u.target_building==b);

 CHECK(w.buildings()[b].hp<before);
 int hp=w.buildings()[b].hp;
 press({1}); CHECK(!w.units()[1].moving());
 for(int i=0;i<45;++i) w.step(1./15);
 CHECK(w.buildings()[b].hp<hp);
 int launches=0,hits=0;
 for(auto& ev:w.take_projectile_events()){
   if(ev.kind==ProjectileEvent::Launch) ++launches;
   if(ev.kind==ProjectileEvent::Detonate) ++hits;
 }
 CHECK(launches>=2);CHECK(hits>=2);
 CHECK(u.hp==400);
 w.group_move(0,{0},x,y);
 press({1});CHECK(!w.units()[1].moving());
 for(int i=0;i<150;++i) w.step(1./15);
 REQUIRE(u.cell_x==x);
 press({1});CHECK(w.units()[1].moving());
}
#include <chrono>
#include "combat.hpp"
TEST_CASE("IFV sector15 combat benchmark"){
 ABIL_WORLD(w,x,y);
 std::vector<Unit> units(480);
 std::vector<Building> bs(1);
 auto& b=bs[0]; b.alive=true;b.cx=x+5;b.cy=y;b.fw=4;b.fh=4;b.house=1;b.hp=100000;
 Occupancy occ(w.grid_w(),w.grid_h());
 for(int i=0;i<480;++i){
   Unit& u=units[i];
   u.cell_x=u.fx=i<160?x+i%4:(i%20)*3+2;
   u.cell_y=u.fy=i<160?y+i%5:(i/20)*3+2;
   u.house=i<160?0:i%2;u.hp=u.max_hp=300;
   u.w_range=u.vet.base.range=7;u.w_damage=u.vet.base.damage=30;
   u.w_verses=u.vet.base.verses=std::vector<int>(11,100);
   u.rearm_frames=100000;
   if(i<160){u.target_building=0;u.attack_order=true;}
 }
 for(int run=0;run<5;++run){
   auto t=std::chrono::steady_clock::now();
   unsigned hash=0;int count=0;
   for(int frame=0;frame<60;++frame){
     for(int i=160;i<480;++i){units[i].target=-1;units[i].tg.scan_timer=0;}
     step_combat(w,units,bs,occ,1./15);
     for(auto& u:units){hash=hash*31u+unsigned(2+u.target+500*u.target_building);count+=u.target>=0;}
   }
   std::cout<<"sector15 us="<<std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-t).count()<<" hash="<<hash<<" locks="<<count<<std::endl;
   CHECK(count==19200);
   CHECK(hash==2317997568u);
 }
}
#include "combat_space.hpp"
TEST_CASE("IFV sector15 exact foundation and stable order"){
 Building b;b.cx=10;b.cy=13;
 int mismatches=0;
 for(int w=1;w<=8;++w)for(int h=1;h<=8;++h){
   b.fw=w;b.fh=h;
   auto cells=foundation_cells(b.cx,b.cy,w,h);
   for(int i=-8;i<=40;++i)for(int j=-8;j<=40;++j){
     double x=b.cx+i*.25,y=b.cy+j*.25,best=1e10;
     Cellxy ref=cells.front();
     for(auto cell:cells){
       double d=(x-cell.x)*(x-cell.x)+(y-cell.y)*(y-cell.y);
       if(d<best){best=d;ref=cell;}
     }
     auto got=nearest_foundation_cell(b,x,y);
     mismatches+=got.x!=ref.x || got.y!=ref.y;
   }
 }
 CHECK(mismatches==0);
 CombatBuckets bins(16,500);
 for(int i=499;i>=0;--i)if(i%3) bins.prepend(i%13,i);
 for(int k=0;k<16;++k){
   int n=bins.first(k);
   for(int i=0;i<500;++i)if(i%3 && i%13==k){REQUIRE(n==i);n=bins.next(n);}
   CHECK(n==-1);
 }
}
TEST_CASE("IFV pin16 local marker placement camera and double tap"){
 ABIL_WORLD(w,x,y);
 PhoneHarness h(w);
 h.cam_.x=240-(x-y)*30;h.cam_.y=150-(x+y-w.cell_level(x,y))*15;
 SDL_Renderer mock;OrderLines proj{&mock,w,h.cam_,0};
 auto mark=h.touch_btn_rect(14),group=h.touch_btn_rect(12);
 REQUIRE(mark.x>=group.x+group.w);REQUIRE(mark.x+mark.w<=h.playfield_w_);
 auto place=[&](int a,int b){
   auto p=proj.cell(a,b);
   h.tap(mark.x+10,mark.y+10);REQUIRE(h.marking_);
   h.tap(p.x,p.y);CHECK_FALSE(h.marking_);
 };
 place(x,y);place(x,y);place(x+4,y);
 REQUIRE(h.pins_.size()==2);CHECK(h.pins_[0].x==x);CHECK(h.pins_[0].y==y);
 h.cam_.x+=50;
 h.draw_pins(&mock);CHECK(mock.count>0);
 auto p=proj.cell(x,y);
 auto tap=[&](unsigned time){
   InputEvent e{};e.x=p.x+5;e.y=p.y-25;e.button=InputEvent::Left;e.touch=true;e.t_ms=time;
   for(auto k:{InputEvent::PointerDown,InputEvent::PointerUp}){e.kind=k;REQUIRE(h.touch_bar_handle(e));}
 };
 tap(100);tap(600);CHECK(h.pins_.size()==2);
 tap(850);REQUIRE(h.pins_.size()==1);CHECK(h.pins_[0].x==x+4);
 auto q=proj.cell(x+4,y);
 h.tap(q.x,q.y);h.tap(q.x,q.y);CHECK(h.pins_.empty());
}
TEST_CASE("IFV pin16 gems and ore ring priority"){
 ABIL_WORLD(w,x,y);
 w.ore()=OreField(w.grid_w(),w.grid_h());
 w.add_combat_unit(x,y,0,mk("HARV",300,"heavy",0,40,5,{},true));
 auto& u=w.units()[0];u.is_harvester=true;u.harv=HarvState::Harvesting;
 PhoneHarness h(w);h.cam_.x=240-(x-y)*30;h.cam_.y=100-(x+y-u.level)*15;
 w.ore().set(x,y,OreKind::Ore,0,0);
 w.ore().set(x,y-1,OreKind::Gems,0,0);
 w.ore().set(x+1,y,OreKind::Ore,0,0);
 SDL_Renderer mock;
 h.draw_vehicle_effects(&mock);CHECK(mock.count==42);
 CHECK(w.ore().take_bale(x,y)==OreKind::Ore);
 mock.count=0;h.draw_vehicle_effects(&mock);CHECK(mock.count==196);
 CHECK(w.ore().take_bale(x,y-1)==OreKind::Gems);
 mock.count=0;h.draw_vehicle_effects(&mock);CHECK(mock.count==42);
}
#include "group_move.hpp"
TEST_CASE("IFV convoy17 narrow lane vehicles retain order"){
 for(int dir=0;dir<8;++dir){
   constexpr int w=24;
   Occupancy occ(w,w);
   std::vector<uint8_t> grid(w*w);
   auto cell=[&](int k){int a=dir&1?w-1-k:k;if(dir>=4){
       int b=dir>=6?23-a:a;
       return b<12 ? Cellxy{b,5}:Cellxy{11,b-6};
     }
     return dir<2?Cellxy{a,10}:Cellxy{10,a};};
   for(int k=0;k<w;++k){auto p=cell(k);grid[p.y*w+p.x]=1;}
   std::vector<Cellxy> start;
   for(int a:{3,1,4,2,0})start.push_back(cell(a+(dir>=6?9:2)));
   for(int i=0;i<5;++i)occ.set(start[i].x,start[i].y,i);
   auto goal=assign_formation(cell(17),start,grid,w,w,occ);
   std::vector<Unit> units(5);
   for(int i=0;i<5;++i){
     auto& u=units[i];auto a=start[i];
     u.is_vehicle=true;u.image="MTNK";u.house=0;u.hp=300;
     u.cell_x=u.fx=a.x;u.cell_y=u.fy=a.y;
     u.path=find_path(grid,w,w,a,goal[i]);u.path_idx=1;
   }
   AnimTable anim;
   for(int tick=0;tick<300;++tick) step_units(units,grid,grid,w,w,occ,1./15,4.,anim);
   int arrived=0;
   for(int i=0;i<5;++i)arrived+=units[i].cell_x==goal[i].x && units[i].cell_y==goal[i].y;
   std::cout<<"convoy17 direction="<<dir<<" arrived="<<arrived<<"/5"<<std::endl;
   CHECK(arrived==5);
 }
}
TEST_CASE("IFV convoy17 reserved parking and selection order"){
 constexpr int w=96,h=3;
 Occupancy occ(w,h);
 std::vector<uint8_t> grid(w*h);
 for(int x=0;x<w;++x)grid[w+x]=1;
 occ.set(88,1,99);
 std::vector<Cellxy> movers;
 for(int i=0;i<32;++i){movers.push_back({i,1});occ.set(i,1,i);}
 auto forward=assign_formation({78,1},movers,grid,w,h,occ);
 std::reverse(movers.begin(),movers.end());
 auto reverse=assign_formation({78,1},movers,grid,w,h,occ);
 for(int i=0;i<32;++i){
   CHECK(forward[i].x==reverse[31-i].x);
   CHECK(forward[i].x!=88);
   CHECK(forward[i].y==1);
   if(i)CHECK(forward[i-1].x<forward[i].x);
 }
 CHECK(occ.at(88,1)==99);
}
TEST_CASE("IFV traffic18 temporary ally, long bypass and permanent obstruction"){
 for(int mode=0;mode<3;++mode){
   constexpr int w=16,h=10;
   Occupancy occ(w,h);AnimTable anim;
   std::vector<uint8_t> grid(w*h);
   for(int x=1;x<=14;++x)grid[w+x]=1;
   if(mode==1){
     for(int y=1;y<=8;++y)grid[y*w+4]=grid[y*w+6]=1;
     grid[8*w+5]=1;
   }
   std::vector<Unit> units(2);
   for(int i=0;i<2;++i){
     auto& u=units[i];u.is_vehicle=true;u.image="MTNK";u.house=0;u.hp=300;
     u.cell_x=u.fx=4+i;u.cell_y=u.fy=1;occ.set(4+i,1,i);
   }
   auto& a=units[0];int dest=mode==1?13:6;
   a.path=find_path(grid,w,h,{4,1},{dest,1});a.path_idx=1;
   int maxY=0;bool overlap=false;
   MoveSpeedCtx sc;std::vector<int> scatter;sc.scatter_out=&scatter;
   for(int tick=0;tick<450;++tick){
     if(mode==0 && tick==24){units[1].alive=false;occ.clear(5,1);}
     step_units(units,grid,grid,w,h,occ,1./15,4.,anim,nullptr,&sc);
     maxY=std::max(maxY,a.cell_y);
     if(units[1].alive && a.cell_x==5 && a.cell_y==1)overlap=true;
   }
   std::cout<<"traffic18 mode="<<mode<<" x="<<a.cell_x<<" maxY="<<maxY<<" moving="<<a.moving()<<std::endl;
   CHECK(scatter.empty());CHECK_FALSE(overlap);CHECK_FALSE(a.moving());
   CHECK(a.cell_x==(mode==2?4:dest));
   if(mode==1) CHECK(maxY==8);
 }
}

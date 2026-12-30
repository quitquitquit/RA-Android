#pragma once
#include "world.hpp"
namespace ra2engine {
inline const std::string& tank_type(const Unit& u) {
    return u.tg.t.rules_id.empty() ? u.image : u.tg.t.rules_id;
}
inline bool light_tank(const Unit& u) {
    const auto& id=tank_type(u);
    return id=="SREF" || id=="MGTK";
}
inline bool siege_tank(const Unit& u) {
    const auto& id=tank_type(u);
    return u.is_vehicle && !u.is_aircraft && !u.is_naval &&
           (id=="MTNK" || id=="HTNK" || id=="APOC");
}
inline bool on_foundation(const Building& b,int x,int y) {
    return x>=b.cx && y>=b.cy && x<b.cx+b.fw && y<b.cy+b.fh;
}
// The nearest cell is underneath the tank. Aim inside the foundation instead.
inline void press_aim(const Building& b,const Unit& u,double& x,double& y) {
    if(u.moving() || !siege_tank(u) || !on_foundation(b,u.cell_x,u.cell_y)) return;
    x=b.cx+(b.fw-1)*0.5;
    y=b.cy+(b.fh-1)*0.5;
    if(x==u.fx && y==u.fy) x+=0.375;
}
// Derive the claim from synchronized motion, so cancellation, death and save/load
// do not need a separate reservation table.
inline bool foundation_claimed(const World& world,const Building& b) {
    for(const auto& v:world.units()) {
        if(!v.alive || v.hp<=0 || v.die_time>=0 || v.cargo_of>=0 || v.garrison_of>=0 || !siege_tank(v)) continue;
        if(on_foundation(b,v.cell_x,v.cell_y)) return true;
        if(v.moving() && on_foundation(b,v.path.back().x,v.path.back().y)) return true;
        if(v.loco.trk>=0 && on_foundation(b,v.loco.trk_hx,v.loco.trk_hy)) return true;
    }
    return false;
}
inline bool crush_enemy(const World& w,int h,const Building& b) {
    return b.alive && b.hp>0 && b.house>=0 && w.house_combatant(b.house) && w.is_enemy(h,b.house);
}
}

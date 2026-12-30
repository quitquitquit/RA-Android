#pragma once
#include "cannon_cell.hpp"
#include "engineer_ride.hpp"
#include "iso_renderer.hpp"
#include <SDL.h>
namespace ra2engine {
struct OrderLines {
    SDL_Renderer* ren;
    const World& world;
    const Camera& cam;
    int house;
    SDL_Point point(double x,double y,int z) const {
        return {cam.x+30+int(std::lround((x-y)*30)),cam.y+15+int(std::lround((x+y-z)*15))};
    }
    SDL_Point unit(const Unit& u) const {
        return point(u.fx+u.sub_x/256.,u.fy+u.sub_y/256.,u.level);
    }
    SDL_Point cell(int x,int y) const {return point(x,y,world.cell_level(x,y));}
    SDL_Point building(const Building& b) const {
        return point(b.cx+(b.fw-1)*.5,b.cy+(b.fh-1)*.5,world.cell_level(b.cx,b.cy));
    }
    void line(SDL_Point a,SDL_Point b,bool attack) const {
        SDL_SetRenderDrawColor(ren,attack?255:60,attack?52:220,attack?42:90,225);
        SDL_RenderDrawLine(ren,a.x,a.y,b.x,b.y);
        SDL_Rect dot{b.x-2,b.y-2,5,5};
        SDL_RenderDrawRect(ren,&dot);
    }
    void cannon(int i) const {
        if(!grand_cannon(world,i,house))return;
        const auto& b=world.buildings()[i];int x,y;
        if(cannon_decode(world,b.w6.def_target_building,x,y))line(building(b),cell(x,y),true);
        else if(b.def_target>=0 && b.def_target<int(world.units().size())){
            const auto& u=world.units()[b.def_target];
            if(u.alive && u.seen_by_house(house))line(building(b),unit(u),true);
        } else if(b.w6.def_target_building>=0 && b.w6.def_target_building<int(world.buildings().size())){
            const auto& t=world.buildings()[b.w6.def_target_building];
            if(t.alive && world.object_visible_at(house,t.cx,t.cy))line(building(b),building(t),true);
        }
    }
    void target(const Unit& u) const {
        const auto& us=world.units();
        const auto& bs=world.buildings();
        auto a=unit(u);
        if(u.target>=0 && u.target<int(us.size())){
            const auto& t=us[u.target];
            if(t.alive && t.die_time<0 && t.cargo_of<0 && world.object_visible_at(house,t.cell_x,t.cell_y))
                line(a,unit(t),true);
        } else if(u.target_building>=0 && u.target_building<int(bs.size())){
            const auto& b=bs[u.target_building];
            if(b.alive && world.object_visible_at(house,b.cx,b.cy)) line(a,building(b),true);
        } else if(u.attack_cell_x>=0 && u.attack_cell_y>=0 && u.attack_cell_x<world.grid_w() && u.attack_cell_y<world.grid_h())
            line(a,cell(u.attack_cell_x,u.attack_cell_y),true);
        else if(u.capture_target>=0 && u.capture_target<int(bs.size()) && bs[u.capture_target].alive)
            line(a,building(bs[u.capture_target]),true);
    }
};
}

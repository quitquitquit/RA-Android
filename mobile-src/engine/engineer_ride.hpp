#pragma once
#include "cargo.hpp"
#include "pathfind.hpp"
#include "command.hpp"
#include "world.hpp"
#include <algorithm>
#include <cmath>
namespace ra2engine {
// Local planner. Only ordinary commands cross the simulation boundary.
struct EngineerRide {
    enum Stage { Idle, Planning, Boarding, Driving, Unloading, Walking };
    Stage stage=Idle;
    int engineer=-1,car=-1,building=-1,owner=-1;
    std::vector<std::pair<int,int>> points;
    size_t next=0;
    int x=-1,y=-1;
    int retries=0;
    bool blocked=false;
    void fail(){cancel();blocked=true;}
    // Test actual terrain connectivity, including cliffs and ramps. Check nearer
    // free cells first; cap the work per attempt on isolated islands.
    bool find_stop(const World& w,int cx,int cy,int fw,int fh,int margin){
        const auto& v=w.units()[car];
        std::vector<Cellxy> cells;
        for(int dy=-margin;dy<fh+margin;++dy)for(int dx=-margin;dx<fw+margin;++dx){
            if(building>=0 && points.empty() && dx>=0 && dx<fw && dy>=0 && dy<fh)continue;
            int tx=cx+dx,ty=cy+dy;
            if(tx<0||ty<0||tx>=w.grid_w()||ty>=w.grid_h())continue;
            int occ=w.unit_at_cell(tx,ty);
            if(occ!=car && (occ>=0 || !w.unit_can_enter_cell(v,tx,ty)))continue;
            cells.push_back({tx,ty});
        }
        auto distance=[&](Cellxy p){return std::abs(p.x-v.cell_x)+std::abs(p.y-v.cell_y);};
        std::stable_sort(cells.begin(),cells.end(),[&](Cellxy a,Cellxy b){return distance(a)<distance(b);});
        PathTerrain terrain;std::vector<int> gates;
        auto tp=w.terrain_for(v,terrain,gates);
        // Rotate candidate windows on retries instead of probing the same blocked side.
        for(size_t i=0;i<cells.size() && i<8;++i){
            auto p=cells[(i+8*retries)%cells.size()];
            if(distance(p)>0 && find_path_bounded_t(w.grid_for(v.movement_domain),w.grid_w(),w.grid_h(),
                {v.cell_x,v.cell_y},p,20000,w.wall_leak(),tp).empty())continue;
            x=p.x;y=p.y;return true;
        }
        return false;
    }
    uint64_t started=0,issued=0;
    void cancel(){ *this=EngineerRide{}; }
    bool active() const {return stage!=Idle;}
    bool valid(const World& w) const {
        const auto& us=w.units();
        if (engineer<0 || car<0 || engineer>=int(us.size()) || car>=int(us.size())) return false;
        const auto& e=us[engineer];const auto& v=us[car];
        return e.alive && e.die_time<0 && v.alive && v.die_time<0 && v.cargo_of<0 &&
            e.house==owner && v.house==owner && w.controllable(owner) && w.unit_is_engineer(e)
            && (e.cargo_of<0 || e.cargo_of==car);
    }
    bool choose(const World& w,int e,int v){
        const auto& us=w.units();
        if(e<0 || v<0 || e>=int(us.size()) || v>=int(us.size()) || !us[v].abil.gunner ||
           !w.unit_is_engineer(us[e]) || !w.controllable(us[e].house) || !can_load(us,v,e))return false;
        cancel();engineer=e;car=v;owner=us[e].house;stage=Planning;return true;
    }
    bool eligible(const World& w,int b) const {
        if(b<0 || b>=int(w.buildings().size()))return false;
        const auto& t=w.buildings()[b];
        return t.house!=owner && (w.is_enemy(owner,t.house) || !w.house_combatant(t.house)) &&
               w.engineer_action(engineer,b)==World::EngineerAct::Capture;
    }
    template<class Send> bool start(const World& w,int b,Send send){
        if(stage!=Planning || !valid(w) || (b<0 ? points.empty() : !eligible(w,b)) || !can_load(w.units(),car,engineer))return false;
        if(b>=0 && !w.object_visible_at(owner,w.buildings()[b].cx,w.buildings()[b].cy))return false;
        building=b;started=issued=w.ability_frame();stage=Boarding;
        send(make_mega(w,{engineer},Mission::Enter,Target::unit(w,car),{}));
        return true;
    }
    template<class Send> void tick(const World& w,Send send){
        if(stage==Idle || stage==Planning)return;
        auto now=w.ability_frame();
        if(!valid(w) || (building>=0 && !eligible(w,building)) || now-started>1800){cancel();return;}
        const auto& e=w.units()[engineer];const auto& v=w.units()[car];

        if(stage==Boarding){
            if(e.cargo_of!=car){
                if(now-issued>45 && e.enter_target!=car)cancel();
                return;
            }
            if(!points.empty()){
                x=points[0].first;y=points[0].second;
                stage=Driving;issued=now;
                if(v.cell_x!=x || v.cell_y!=y)send(make_mega(w,{car},Mission::Move,{},Target::cell(x,y)));
                return;
            }
            const auto& b=w.buildings()[building];
            if(!find_stop(w,b.cx,b.cy,b.fw,b.fh,2)){
                // Stay aboard and try other sides of the building on later ticks.
                stage=Driving;issued=now;x=y=-1;return;
            }
            stage=Driving;issued=now;
            if(v.cell_x!=x || v.cell_y!=y)send(make_mega(w,{car},Mission::Move,{},Target::cell(x,y)));
            return;
        }
        if(stage==Driving && e.cargo_of==car){
            if(v.moving()){issued=now;return;}
            if(v.cell_x!=x || v.cell_y!=y){
                if(now-issued<30)return;
                if(retries++>=2){fail();return;}
                const int oldx=x,oldy=y;
                bool found=false;
                if(!points.empty())found=find_stop(w,points[0].first,points[0].second,1,1,1);
                else{
                    const auto& b=w.buildings()[building];
                    found=find_stop(w,b.cx,b.cy,b.fw,b.fh,2);
                }
                issued=now;
                if(!found){x=oldx;y=oldy;return;}
                if(v.cell_x!=x || v.cell_y!=y){
                    send(make_mega(w,{car},Mission::Move,{},Target::cell(x,y)));return;
                }
            }
            retries=0;
            stage=Unloading;issued=now;
            send(make_whom(w,EventType::Deploy,{car}));
            return;
        }
        if(e.cargo_of==car){
            if(now-issued>=45){
                if(retries++>=2){fail();return;}
                issued=now;send(make_whom(w,EventType::Deploy,{car}));
            }
            return;
        }
        if(stage==Walking){
            if(e.moving()){issued=now;return;}
            const int gap=std::max(std::abs(e.cell_x-x),std::abs(e.cell_y-y));
            // Do not consume an adjacent waypoint before the queued move is applied.
            if(gap==1 && now-issued<15)return;
            if(gap>1){
                if(now-issued>=30){
                    if(retries++>=2){fail();return;}
                    issued=now;send(make_mega(w,{engineer},Mission::Move,{},Target::cell(x,y)));
                }
                return;
            }
        } else if(!points.empty() && v.cell_x==x && v.cell_y==y) next=1;
        if(next<points.size()){
            x=points[next].first;y=points[next].second;++next;
            stage=Walking;issued=now;retries=0;
            send(make_mega(w,{engineer},Mission::Move,{},Target::cell(x,y)));
            return;
        }
        if(building>=0)send(make_mega(w,{engineer},Mission::Capture,Target::building(building),{}));
        cancel();
    }
};
}

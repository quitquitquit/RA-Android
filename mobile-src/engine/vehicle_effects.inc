    struct VehicleFx {int hp=-1;uint64_t end=0;};
    mutable std::vector<VehicleFx> fx_units_;
    mutable uint64_t fx_last_frame_=0;
    void draw_vehicle_effects(SDL_Renderer* ren) const {
        const auto& us=world_.units();
        ra2engine::OrderLines project{ren,world_,cam_,local_house_};
        const auto now=world_.repair_frame();
        if(now<fx_last_frame_)fx_units_.clear();
        fx_last_frame_=now;
        fx_units_.resize(us.size());
        auto sparks=[&](int id){
            if(id<0 || id>=int(us.size()) || !us[id].alive || us[id].cargo_of>=0)return;
            auto p=project.unit(us[id]);
            if(p.x<0 || p.x>=playfield_w_ || p.y<0 || p.y>=kWinH)return;
            // Muted teal repair cross drifts upward without a flashing core.
            int x=p.x+13,y=p.y-14-int((now%36)/4);
            for(int pass=0;pass<2;++pass){
                int pad=1-pass;
                SDL_SetRenderDrawColor(ren,pass?102:28,pass?176:68,pass?147:61,255);
                SDL_Rect h{x-5-pad,y-1-pad,11+2*pad,3+2*pad};
                SDL_Rect v{x-1-pad,y-5-pad,3+2*pad,11+2*pad};
                SDL_RenderFillRect(ren,&h);SDL_RenderFillRect(ren,&v);
            }
        };
        for(const auto& b:world_.buildings()){
            int id=b.w7.depot_client;
            if(b.alive && !b.selling && b.house==local_house_ && id>=0 && id<int(us.size()) && b.w7.depot_next>=0)
                fx_units_[id].end=now+10;
        }
        for(const auto& u:us){
            if(!u.alive || u.house!=local_house_ || u.cargo_of>=0)continue;
            int t=u.w5.heal_target;
            if(u.w5.healer && t>=0 && t<int(us.size()) &&
               std::hypot(us[t].fx-u.fx,us[t].fy-u.fy)<=u.w_range+1e-9)fx_units_[t].end=now+10;
            if(!u.is_harvester || u.harv!=ra2engine::HarvState::Harvesting)continue;
            auto p=project.unit(u);
            if(p.x<0 || p.x>=playfield_w_ || p.y<0 || p.y>=kWinH)continue;
            // Match the hull sprite's quantized yaw. Model +X is the scoop,
            // +Y spans its cutting edge. Distances are VXL units, not cells.
            const int bi=ra2engine::facing_to_index(u.body_facing,ra2engine::kVehicleFacings);
            const double yaw=ra2engine::index_to_yaw(bi,ra2engine::kVehicleFacings);
            const double c=std::cos(yaw),s=std::sin(yaw);
            const double lip=(u.chrono_miner || u.image=="CMIN")?28.0:33.0;
            const auto dig=ra2engine::next_bale_cell(world_.ore(),u.cell_x,u.cell_y);
            const bool gems=world_.ore().kind_at(dig.x,dig.y)==ra2engine::OreKind::Gems;
            for(int i=0;i<14;++i){
                const double q=((now+5*i)%18)/17.;
                const double forward=lip+(1-q)*(13+i%5);
                const double side=(((i*9)%14)-6.5)*(2.5-1.6*q);
                const double wx=forward*c-side*s,wy=forward*s+side*c;
                const int x=p.x+int(std::lround((wx+wy)*ra2engine::kIsoX));
                const int y=p.y+int(std::lround((wx-wy)*ra2engine::kIsoY-3*q*ra2engine::kIsoZ));
                if(gems){
                    static constexpr int rgb[][3]={{66,215,255},{251,77,154},{155,109,255},{54,235,174}};
                    const auto& col=rgb[i%4];
                    SDL_SetRenderDrawColor(ren,38,25,81,255);
                    for(int j=-3;j<=3;++j){
                        int w=3-std::abs(j);
                        SDL_RenderDrawLine(ren,x-w,y+j,x+w,y+j);
                    }
                    SDL_SetRenderDrawColor(ren,col[0],col[1],col[2],255);
                    for(int j=-2;j<=2;++j){
                        int w=2-std::abs(j);
                        SDL_RenderDrawLine(ren,x-w,y+j,x+w,y+j);
                    }
                    SDL_SetRenderDrawColor(ren,col[0]/2,col[1]/2,col[2]/2,255);
                    SDL_RenderDrawLine(ren,x+1,y,x,y+2);
                    SDL_SetRenderDrawColor(ren,244,255,255,255);
                    SDL_RenderDrawPoint(ren,x-1,y-1);
                    continue;
                }
                SDL_Rect r{x-2,y-2,5,5};
                SDL_SetRenderDrawColor(ren,73,43,14,255);SDL_RenderFillRect(ren,&r);
                SDL_SetRenderDrawColor(ren,255,193+i%3*20,35,255);
                SDL_Rect ore{x-1,y-1,3,3};SDL_RenderFillRect(ren,&ore);
                SDL_SetRenderDrawColor(ren,255,255,205,255);SDL_RenderDrawPoint(ren,x,y-1);
            }
        }
        for(size_t i=0;i<us.size();++i){
            auto& state=fx_units_[i];
            const auto& u=us[i];
            if(u.house==local_house_ && u.is_vehicle && state.hp>0 && u.hp>state.hp)state.end=now+12;
            state.hp=u.hp;
            if(now<state.end)sparks(int(i));
        }
    }

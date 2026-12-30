// Android combat controls. Logical coordinates on the 1156 x 520 phone canvas.
struct TouchBtn { const char* label; int id; };
enum { TB_DEPLOY=1,TB_FIRE,TB_ATTACK,TB_STOP,TB_PATH,TB_SCATTER,TB_MOVE,TB_ADD,
       TB_BOX,TB_HOME,TB_TYPE,TB_GUARD,TB_BRIEF,TB_BACK,TB_FOLLOW,TB_MARK,TB_GROUP1=100 };
bool touch_ui_=true,touch_bar_open_=true,touch_page2_=false,touch_box_=false;
bool touch_move_=false,touch_fire_=false,touch_attack_=false,touch_add_=false,touch_path_=false;
int touch_down_btn_=-1,touch_place_cx_=INT_MIN,touch_place_cy_=INT_MIN;
bool touch_place_swallow_up_=false;
ra2engine::EngineerRide ride_;
int flash_id_=0;
double flash_left_=0;
uint64_t route_sent_=0;
int route_retries_=0;
bool route_blocked_=false, route_accepted_=false;
std::vector<int> route_ids_;
struct RouteLeg {
    int first,second;
    ra2engine::Target target;
    bool attack_move;
    RouteLeg(int x,int y,ra2engine::Target t={},bool advance=false)
        :first(x),second(y),target(t),attack_move(advance){}
};
std::vector<RouteLeg> route_;
bool route_enemy(const ra2engine::Target& t) const {
    int h=world_.order_issuer();
    if(t.is_unit() && t.id>=0 && t.id<int(world_.units().size())){
        const auto& v=world_.units()[t.id];
        return v.alive && v.die_time<0 && v.cargo_of<0 && v.garrison_of<0 &&
               world_.is_enemy(h,v.house) && !world_.unit_hidden_from(h,v) &&
               world_.object_visible_at(h,v.cell_x,v.cell_y);
    }
    if(t.is_building() && t.id>=0 && t.id<int(world_.buildings().size())){
        const auto& b=world_.buildings()[t.id];
        return b.alive && b.hp>0 && world_.is_enemy(h,b.house) && world_.object_visible_at(h,b.cx,b.cy);
    }
    return false;
}
int bar_top() const { return kWinH-43; }
const std::vector<TouchBtn>& touch_buttons() const {
    static const std::vector<TouchBtn> normal={
        {"1",100},{"2",101},{"3",102},{"4",103},{"5",104},
        {"部署",TB_DEPLOY},{"强制攻击",TB_FIRE},{"移动攻击",TB_ATTACK},{"停止",TB_STOP},
        {"路径",TB_PATH},{"散开",TB_SCATTER},{"碾压",TB_MOVE},{"群体",TB_ADD},{"HOME",TB_HOME},{"标记",TB_MARK}};
    static const std::vector<TouchBtn> extra={
        {"6",105},{"7",106},{"8",107},{"9",108},{"0",109},
        {"框选",TB_BOX},{"选择同类",TB_TYPE},{"返回基地",TB_HOME},{"警戒",TB_GUARD},
        {"跟随",TB_FOLLOW},{"散开",TB_SCATTER},{"停止",TB_STOP},{"返回",TB_BACK}};
    return touch_page2_?extra:normal;
}
bool touch_bar_visible() const {
    return touch_ui_ && !menu_.open_ && !sld_.is_open() && !gf_abort_.open() && !input_locked_;
}
int touch_btn_count() const { return int(touch_buttons().size()); }
SDL_Rect touch_btn_rect(int i) const {
    if(i<5 || i==13) {
        int pitch=std::min(55,(bar_top()-32)/6);
        return {8,28+pitch*(i==13?5:i),46,std::min(43,pitch-3)};
    }
    static constexpr int edges[]={0,91,223,355,447,538,630,721,813,905};
    int j=i==14?8:i-5;
    double ratio=std::min(1.0,(playfield_w_-16)/(touch_page2_?809.0:901.0));
    int x=int(std::round(edges[j]*ratio));
    int right=int(std::round((edges[j+1]-4)*ratio));
    return {8+x,bar_top(),right-x,37};
}
int touch_btn_at(int x, int y) const {
    if (!touch_bar_visible()) return -1;
    const int n = touch_btn_count();
    for (int i = 0; i < n; ++i) {
        const SDL_Rect r = touch_btn_rect(i);
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h && r.y + r.h <= kWinH) return i;
    }
    return -1;
}

bool marking_=false;
std::vector<ra2engine::Cellxy> pins_;
int last_pin_=-1;
uint32_t last_pin_ms_=0;
SDL_Point pin_point(const ra2engine::OrderLines& map,ra2engine::Cellxy cell) const {
    return map.point(cell.x,cell.y,world_.cell_bridge_level(cell.x,cell.y));
}
bool pin_visible(SDL_Point p) const {
    return p.x>=10 && p.x<playfield_w_-19 && p.y>=34 && p.y<bar_top()-5;
}
int pin_at(int x,int y) const {
    ra2engine::OrderLines map{nullptr,world_,cam_,local_house_};
    int best=-1,dist=19*19;
    for(int i=0;i<int(pins_.size());++i){
        auto p=pin_point(map,pins_[i]);
        if(!pin_visible(p))continue;
        int dx=x-p.x-3,dy=y-p.y+21;
        int d=dx*dx+dy*dy;
        int bx=x-p.x,by=y-p.y;
        if(bx*bx+by*by<=100)d=std::min(d,bx*bx+by*by);
        if(d<dist){dist=d;best=i;}
    }
    return best;
}
void draw_pins(SDL_Renderer* ren) const {
    ra2engine::OrderLines map{ren,world_,cam_,local_house_};
    for(auto pos:pins_){
        auto p=pin_point(map,pos);
        int x=p.x,y=p.y;
        if(!pin_visible(p))continue;
        SDL_SetRenderDrawColor(ren,28,22,32,255);
        SDL_Rect pole{x-3,y-33,4,34};SDL_RenderFillRect(ren,&pole);
        SDL_SetRenderDrawColor(ren,255,237,149,255);
        SDL_RenderDrawLine(ren,x-2,y-32,x-2,y);
        SDL_RenderDrawLine(ren,x-9,y,x,y-4);SDL_RenderDrawLine(ren,x,y-4,x+9,y);
        SDL_RenderDrawLine(ren,x-9,y,x,y+4);SDL_RenderDrawLine(ren,x,y+4,x+9,y);
        for(int i=0;i<=16;++i){
            int n=std::abs(i-8);
            SDL_SetRenderDrawColor(ren,48,23,28,255);
            SDL_RenderDrawLine(ren,x,y-32+i,x+17-2*n,y-32+i);
            if(n<8){
                SDL_SetRenderDrawColor(ren,255,i<8?208:141,38,255);
                SDL_RenderDrawLine(ren,x,y-32+i,x+14-2*n,y-32+i);
            }
        }
    }
}
void clear_touch_order(){
    marking_=false;
    touch_fire_=touch_attack_=touch_move_=touch_path_=false;
}
void send_route_leg(){
    route_sent_=world_.ability_frame();
    const auto dest=route_.front();
    if(!dest.target.none()){
        route_accepted_=route_enemy(dest.target);
        if(route_accepted_)issue(ra2engine::make_mega(world_,route_ids_,ra2engine::Mission::Attack,dest.target,{}));
        return;
    }
    route_accepted_=world_.group_can_enter(route_ids_,world_.order_issuer(),dest.first,dest.second);
    if(route_accepted_ && dest.attack_move)
        issue(ra2engine::make_mega(world_,route_ids_,ra2engine::Mission::AttackMove,{},ra2engine::Target::cell(dest.first,dest.second)));
    else if(route_accepted_)input_.route_move(route_ids_,dest.first,dest.second);
}
void touch_command(int id,bool hold,uint32_t t) {
    last_pin_=-1;
    if(id==TB_MARK){
        if(touch_mode()==0) marking_=!marking_;
        return;
    }
    marking_=false;
    if(id==TB_ATTACK && touch_path_ && !ride_.active()){touch_attack_=!touch_attack_;return;}
    if(id==TB_PATH && route_blocked_ && !route_.empty()){
        route_blocked_=false;route_retries_=0;send_route_leg();return;
    }
    if(id==TB_PATH || id==TB_STOP || id==TB_SCATTER)route_blocked_=false;
    if(id==TB_PATH && touch_path_ && ride_.stage==ra2engine::EngineerRide::Planning && !ride_.points.empty()){
        if(ride_.start(world_,-1,[this](ra2engine::Command c){issue(std::move(c));}))clear_touch_order();
        return;
    }
    if(id==TB_STOP || id==TB_SCATTER || id==TB_PATH ||
       id==TB_FIRE || id==TB_ATTACK || id==TB_MOVE || ride_.stage==ra2engine::EngineerRide::Planning)
        ride_.cancel();
    flash_id_=id;
    flash_left_=.23;
    if(id>=TB_GROUP1){
        if(touch_page2_ && id>=TB_GROUP1+5 && id<=TB_GROUP1+7 && touch_add_){
            int v=id-TB_GROUP1-5;
            if(hold){view_cam_[v][0]=cam_.x;view_cam_[v][1]=cam_.y;view_set_[v]=true;}
            else if(view_set_[v]){cam_.x=view_cam_[v][0];cam_.y=view_cam_[v][1];}
            return;
        }
        int n=id-TB_GROUP1+1;
        if(hold) input_.group_create(n);
        else if(touch_add_) input_.group_add_select(n);
        else input_.group_select(n,t);
        return;
    }
    if(touch_page2_ && hold){
        if(id==TB_TYPE){touch_add_=!touch_add_;return;}
        if(id==TB_HOME){hotkey_radar_event(t);return;}
        if(id==TB_GUARD){cycle_object(-1);return;}
        if(id==TB_FOLLOW){cycle_object(+1);return;}
    }
    if(id==TB_ADD || id==TB_BACK) {
        if(hold || id==TB_BACK) touch_page2_=!touch_page2_;
        else {touch_add_=false;input_.type_select();}
        return;
    }
    bool active=(id==TB_FIRE && touch_fire_) || (id==TB_ATTACK && touch_attack_) ||
                (id==TB_MOVE && touch_move_) || (id==TB_PATH && touch_path_);
    if(touch_path_ && id==TB_PATH && !route_.empty()){
        route_retries_=0;
        send_route_leg();
    } else if(touch_path_) route_.clear();
    clear_touch_order();
    if(active) return;
    switch(id){
    case TB_FIRE: touch_fire_=true; break;
    case TB_ATTACK: touch_attack_=true; break;
    case TB_MOVE: touch_move_=true; break;
    case TB_PATH: touch_path_=true; route_.clear(); route_ids_.clear(); break;
    case TB_STOP: route_.clear(); input_.stop_selected(); break;
    case TB_SCATTER: route_.clear(); input_.scatter_selected(); break;
    case TB_DEPLOY: if(hold && campaign_) show_briefing_=!show_briefing_; else deploy_selected(); break;
    case TB_BOX: touch_box_=!touch_box_; break;
    case TB_TYPE: input_.type_select(); break;
    case TB_HOME: center_base(); break;
    case TB_GUARD: input_.guard_selected(); break;
    case TB_FOLLOW: hotkey_follow(); break;
    }
}
bool touch_bar_handle(ra2engine::InputEvent& ev) {
    if (ev.touch) touch_ui_ = true;
    // A drag that starts on the column does not scroll the map.
    if (ev.kind == ra2engine::InputEvent::Pan && ev.touch && touch_btn_at(ev.x0, ev.y0) >= 0) return true;
    const bool ptr = ev.kind == ra2engine::InputEvent::PointerDown || ev.kind == ra2engine::InputEvent::PointerUp;
    if (!ptr) return false;
    const int bi = touch_btn_at(ev.x, ev.y);
    if (bi >= 0) {
        if (ev.kind == ra2engine::InputEvent::PointerDown) {
            touch_down_btn_ = bi;
        } else if (touch_down_btn_ == bi) {
            touch_command(touch_buttons()[static_cast<size_t>(bi)].id,
                          ev.button == ra2engine::InputEvent::Right, ev.t_ms);   // hold = right
            touch_down_btn_ = -1;
        }
        return true;
    }
    if (ev.kind == ra2engine::InputEvent::PointerUp && touch_down_btn_ >= 0) {   // slid off a button
        touch_down_btn_ = -1;
        return true;
    }
    if (!ev.touch) return false;
    // W2-AR-16c: placing a building by touch -- the first tap shows the
    // footprint there, a second tap on the same cell places it.
    if (input_.placement_active() && !(sidebar_up_ && lay_.contains(ev.x, ev.y))) {
        ra2engine::InputEvent mv = ev;
        mv.kind = ra2engine::InputEvent::PointerMove;
        input_.handle(mv);
        int cx = 0, cy = 0;
        input_.placement_cell(cx, cy);
        if (ev.kind == ra2engine::InputEvent::PointerDown && ev.button == ra2engine::InputEvent::Left) {
            if (cx != touch_place_cx_ || cy != touch_place_cy_) {
                touch_place_cx_ = cx;
                touch_place_cy_ = cy;
                touch_place_swallow_up_ = true;
                return true;   // preview only
            }
        } else if (touch_place_swallow_up_) {
            touch_place_swallow_up_ = false;
            return true;
        }
    } else {
        touch_place_cx_ = touch_place_cy_ = INT_MIN;
    }
    // Modifier toggles (playfield only; the sidebar ignores modifiers).
    if (!(sidebar_up_ && lay_.contains(ev.x, ev.y))) {

        using E=ra2engine::InputEvent;
        if(touch_mode()==0 && ev.button==E::Right && marking_){
            if(ev.kind==E::PointerUp)marking_=false;
            return true;
        }
        if(touch_mode()==0 && ev.button==E::Left && ev.x>=0 && ev.x<playfield_w_ && ev.y>=0 && ev.y<bar_top()){
            int hit=pin_at(ev.x,ev.y);
            if(marking_ || (hit>=0 && !touch_path_ && !touch_fire_ && !touch_move_ && !touch_attack_)){
                if(ev.kind==E::PointerUp){
                    if(marking_){
                        int x,y;input_.resolve_ground_cell(ev.x,ev.y,x,y);
                        if(world_.map().at(x,y)){
                            bool exists=false;
                            for(auto p:pins_)if(p.x==x && p.y==y)exists=true;
                            if(!exists)pins_.push_back({x,y});
                        }
                        marking_=false;last_pin_=-1;
                    }else if(last_pin_==hit && uint32_t(ev.t_ms-last_pin_ms_)<=350){
                        pins_.erase(pins_.begin()+hit);
                        last_pin_=-1;
                    }else{last_pin_=hit;last_pin_ms_=ev.t_ms;}
                }
                return true;
            }
            last_pin_=-1;
        }
        if(touch_mode()==0 && ev.button==E::Right && (touch_path_||touch_fire_||touch_attack_||touch_move_||touch_add_)){
            if(ev.kind==E::PointerUp){clear_touch_order();touch_add_=false;route_.clear();ride_.cancel();}
            return true;
        }
        if(touch_mode()==0 && ev.button==E::Left && touch_move_){
            int i=input_.pick_unit_at(ev.x,ev.y);
            int b=input_.pick_building(ev.x,ev.y,true);
            auto t=i>=0 ? ra2engine::Target::unit(world_,i) :
                   b>=0 ? ra2engine::Target::building(b) : ra2engine::Target{};
            if(route_enemy(t)){
                if(ev.kind==E::PointerUp){
                    issue(ra2engine::make_mega(world_,input_.selection().ids(),ra2engine::Mission::QMove,t,{}));
                    clear_touch_order();
                }
                return true;
            }
        }
        if(touch_mode()==0 && ev.button==E::Left && touch_path_){
            if(ev.kind==E::PointerUp && route_.size()<32){
                int x,y;
                input_.resolve_ground_cell(ev.x,ev.y,x,y);
                auto ids=input_.selection().ids();
                if(ride_.stage==ra2engine::EngineerRide::Planning) {
                    int b=input_.pick_building(ev.x,ev.y,true);
                    if(b<0){
                        if(ride_.points.size()<32 && input_.route_point(x,y))ride_.points.emplace_back(x,y);
                        return true;
                    }
                    if(ride_.start(world_,b,[this](ra2engine::Command c){issue(std::move(c));})){
                        clear_touch_order();
                        route_.clear();route_ids_.clear();
                    }
                    return true;
                }
                int hit=input_.pick_unit_at(ev.x,ev.y);
                if(ids.size()==1 && route_.empty() && ride_.choose(world_,ids[0],hit))return true;
                if(ids.empty())return true;
                ra2engine::Target target;
                if(hit>=0)target=ra2engine::Target::unit(world_,hit);
                if(!route_enemy(target)){
                    int bi=input_.pick_building(ev.x,ev.y,true);
                    target=bi>=0?ra2engine::Target::building(bi):ra2engine::Target{};
                    if(!route_enemy(target))target={};
                }
                if(!target.none() || input_.route_point(x,y)){
                    if(ids!=route_ids_){route_.clear();route_ids_=ids;}
                    route_.emplace_back(x,y,target,target.none() && touch_attack_);
                }
            }
            return true;
        }
        if(ev.kind==E::PointerDown && ev.button==E::Left && !route_.empty() && input_.selection().ids()==route_ids_){route_.clear();route_blocked_=false;}
        if(ev.kind==E::PointerDown && ev.button==E::Left && ride_.active() && ride_.valid(world_) &&
           input_.selection().has(ride_.engineer) && world_.units()[ride_.engineer].cargo_of<0 &&
           input_.pick_unit_at(ev.x,ev.y)<0) ride_.cancel();
        ev.shift=ev.shift || touch_attack_ || (touch_add_ && !touch_fire_ && !touch_move_);
        ev.ctrl=ev.ctrl || touch_fire_ || touch_attack_;
        ev.alt=ev.alt || touch_move_;
        if(ev.kind==E::PointerUp && ev.button==E::Left) clear_touch_order();
    }
    return false;
}
void touch_bar_ui(double dt){
    ra2engine::TouchGestures::set_box_mode(touch_box_ && touch_bar_visible());
    flash_left_-=dt;
}
// Advance only after a simulation tick. An idle mover may have failed to path.
void touch_bar_tick(double){
    if(ride_.active() && !ride_.valid(world_))ride_.cancel();
    if(ride_.active()){
        ride_.tick(world_,[this](ra2engine::Command c){issue(std::move(c));});
        if(ride_.blocked){route_blocked_=true;ride_.blocked=false;}
    }
    if(touch_path_ || route_.empty() || route_blocked_)return;
    const auto now=world_.ability_frame();
    if(now<route_sent_){route_.clear();return;}
    if(now==route_sent_)return;
    const auto& us=world_.units();
    route_ids_.erase(std::remove_if(route_ids_.begin(),route_ids_.end(),[&](int i){
        return i<0 || size_t(i)>=us.size() || !us[i].alive || us[i].die_time>=0 ||
            us[i].cargo_of>=0 || !world_.controllable(us[i].house);
    }),route_ids_.end());
    if(route_ids_.empty()){route_.clear();return;}
    const auto goal=route_.front();
    if(!goal.target.none()){
        if(route_enemy(goal.target)){
            for(int i:route_ids_){
                const auto& u=us[i];
                if(goal.target.is_unit()?u.target==goal.target.id:u.target_building==goal.target.id){
                    route_sent_=now;return;
                }
            }
            if(now-route_sent_<30)return;
            if(route_retries_>=2){route_blocked_=true;return;}
            ++route_retries_;send_route_leg();return;
        }
        // Cancel any still-bound attack before continuing (also on the final leg).
        std::vector<int> engaged;
        for(int i:route_ids_){
            const auto& u=us[i];
            if(goal.target.is_unit()?u.target==goal.target.id:u.target_building==goal.target.id)
                engaged.push_back(i);
        }
        if(!engaged.empty())issue(ra2engine::make_whom(world_,ra2engine::EventType::Idle,engaged));
        route_.erase(route_.begin());route_retries_=0;
        if(!route_.empty())send_route_leg();
        return;
    }
    // A formation occupies several cells. A lone unit must reach the clicked cell.
    int radius=0;
    while((2*radius+1)*(2*radius+1)<int(route_ids_.size()))++radius;
    bool arrived=route_accepted_;
    for(int i:route_ids_){
        const auto& u=us[i];
        if(u.moving() || (goal.attack_move && u.tg.mission==29 && (u.target>=0 || u.target_building>=0))){route_sent_=now;return;}
        if(std::max(std::abs(u.cell_x-goal.first),std::abs(u.cell_y-goal.second))>radius)arrived=false;
    }
    if(!arrived){
        if(now-route_sent_<30)return;
        if(route_retries_>=2){route_blocked_=true;return;}
        ++route_retries_;send_route_leg();return;
    }
    route_.erase(route_.begin());
    route_retries_=0;
    if(!route_.empty())send_route_leg();
}
void draw_touch_bar(SDL_Renderer* ren,ra2engine::TextureCache& tc){
    if(!touch_bar_visible())return;
    SDL_SetRenderDrawBlendMode(ren,SDL_BLENDMODE_BLEND);
    draw_pins(ren);
    if(pres_target_lines()){
        ra2engine::OrderLines lines{ren,world_,cam_,local_house_};
        const auto& us=world_.units();
        SDL_Rect oldClip;SDL_RenderGetClipRect(ren,&oldClip);
        bool clipped=SDL_RenderIsClipEnabled(ren);
        SDL_Rect area{0,0,playfield_w_,kWinH};
        SDL_RenderSetClipRect(ren,&area);
        lines.cannon(input_.selected_building());
        if(!route_.empty() && !route_ids_.empty()){
            int id=route_ids_.front();
            if(id>=0 && id<int(us.size()) && us[id].alive){
                auto a=lines.unit(us[id]);
                for(const auto& xy:route_){
                    if(!xy.target.none() && !route_enemy(xy.target))continue;
                    auto b=xy.target.is_unit()?lines.unit(us[xy.target.id]):
                        xy.target.is_building()?lines.building(world_.buildings()[xy.target.id]):lines.cell(xy.first,xy.second);
                    lines.line(a,b,xy.attack_move || !xy.target.none());a=b;
                }
            }
        }
        if(ride_.active() && ride_.valid(world_)){
            auto car=lines.unit(us[ride_.car]);
            if(ride_.stage==ra2engine::EngineerRide::Walking)car=lines.unit(us[ride_.engineer]);
            else if(us[ride_.engineer].cargo_of<0)lines.line(lines.unit(us[ride_.engineer]),car,false);
            for(size_t i=ride_.next;i<ride_.points.size();++i){
                auto p=lines.cell(ride_.points[i].first,ride_.points[i].second);
                lines.line(car,p,false);car=p;
            }
            if(ride_.building>=0 && ride_.building<int(world_.buildings().size()))
                lines.line(car,lines.building(world_.buildings()[ride_.building]),true);
        }
        SDL_RenderSetClipRect(ren,clipped?&oldClip:nullptr);
    }
    for(int i=0;i<touch_btn_count();++i){
        const auto& b=touch_buttons()[i];
        int id=b.id;
        bool on=(flash_left_>0 && flash_id_==id) || (id==TB_FIRE && touch_fire_) ||
            (id==TB_ATTACK && touch_attack_) || (id==TB_MOVE && touch_move_) ||
            (id==TB_PATH && touch_path_) || (id==TB_MARK && marking_) || (id==TB_ADD && touch_add_) || (id==TB_BOX && touch_box_);
        SDL_Rect r=touch_btn_rect(i);
        SDL_Rect border{r.x-1,r.y-1,r.w+2,r.h+2};
        SDL_SetRenderDrawColor(ren,4,10,20,220); SDL_RenderFillRect(ren,&border);
        SDL_SetRenderDrawColor(ren,on?46:29,on?93:42,on?132:60,235); SDL_RenderFillRect(ren,&r);
        SDL_Rect top{r.x+1,r.y+1,r.w-2,r.h/2-1};
        SDL_SetRenderDrawColor(ren,131,165,190,on?90:40); SDL_RenderFillRect(ren,&top);
        SDL_SetRenderDrawColor(ren,on?245:125,on?209:144,on?119:163,255); SDL_RenderDrawRect(ren,&r);
        std::string title=b.label;
        if(touch_page2_ && touch_add_ && i<3) title="视"+std::to_string(i+1);
        if(id==TB_ATTACK && touch_path_ && !ride_.active()){touch_attack_=!touch_attack_;return;}
    if(id==TB_PATH && route_blocked_)title="受阻";
        if(id==TB_PATH && ride_.active())title=touch_path_?(ride_.points.empty()?"选楼":"路径"):"占领";
        if(id==TB_PATH && touch_path_ && !route_.empty()) title+=" "+std::to_string(route_.size());
        int px=i==13?15:i<5?17:std::min(14,(r.w-4)/(i==6 || i==7?4:2));
        int x=r.x+(r.w-zh::width(title,px))/2,y=r.y+(r.h-px)/2;
        zh::draw(ren,tc,title,x+1,y+1,px,{3,10,19,255});
        zh::draw(ren,tc,title,x,y,px,{234,244,255,255});
    }
}

// Android Internet pages in the original 640 x 480 shell coordinates.
class MpOnlineScene : public MpPage {
    using Link=ra2mp::ServerLink;
    using Event=ra2mp::ServerEvent;
    enum Page { Login, Register, Rooms, Create, Unlock };
    enum Action { Back=1, Submit, Toggle, Refresh, Open, Join, Retry };
    Page page_=Login;
    mpui::Prefs prefs_=mpui::Prefs::load();
    std::unique_ptr<Link> link_=std::make_unique<Link>();
    ShellList list_;
    std::string account_,pass_,query_,chosen_,room_,pendingAccount_,pendingPass_;
    bool encrypted_=false,remember_=true;
    uint64_t refresh_=0,waiting_=0;
    uint32_t tunnel_=0;
    bool connected() const {return link_ && link_->state()==Link::State::Ready;}
    bool auth() const {return page_==Login || page_==Register;}
    void connect(){
        waiting_=0;
        pendingPass_.clear();
        ra2mp::ServerHello h;
        h.ver=RA2_VERSION; h.sim=ra2mp::sim_version(); h.proto=ra2mp::kNetProto;
        h.rules=mpui::rules_crc(); h.plat=mpui::platform_code(); h.pid=prefs_.pid; h.nick=prefs_.nick;
        status_=link_->connect(prefs_.server,h)?"正在连接联机大厅…":"连接失败，请重试";
    }
    void page(Page target){
        set_focus(-1);
        page_=target;
        edits_.clear();
        auto field=[&](const char* id,int y,std::string value,size_t max,bool secret=false){
            edits_.push_back(mpui::Edit{id,{145,y,290,25},std::move(value),max,true,secret?4:0});
        };
        if(auth()){
            field("account",128,page_==Login?account_:"",16);
            field("password",176,page_==Login?pass_:"",64,true);
            if(page_==Register) field("confirm",224,"",64,true);
        }else if(page_==Rooms){
            field("search",63,query_,128);
            rebuild();
        }else{
            field("room",128,room_,128);
            edits_[0].enabled=page_==Create;
            if(encrypted_ || page_==Unlock)field("key",176,"",64,true);
        }
    }
    void rebuild(){
        list_.items.clear();list_.data.clear();list_.sel=-1;
        for(const auto& r:link_->rooms()){
            if(r.name.find(query_)==std::string::npos)continue;
            if(r.name==chosen_)list_.sel=int(list_.items.size());
            list_.data.push_back(int(&r-link_->rooms().data()));
            list_.items.emplace_back("");
        }
        if(list_.sel<0)chosen_.clear();
        list_.clamp_top();
    }
    const ra2mp::ServerRoom* selected() const {
        if(!link_ || list_.sel<0 || list_.sel>=int(list_.data.size())) return nullptr;
        int i=list_.data[list_.sel];
        if(i<0 || i>=int(link_->rooms().size()) || link_->rooms()[i].name!=chosen_)return nullptr;
        return &link_->rooms()[i];
    }
public:
    MpOnlineScene(const Rules& r,bool na,const MenuArt& a):MpPage(r,na,a){
        ra2engine::os_android_bind_lan(false);
        list_.r={30,112,440,294}; list_.visible=12; list_.item_h=24;
        ra2mp::LobbyBridge bridge;
        bridge.notify("readLobbyLogin",prefs_.server);
        ra2mp::Json saved;
        if(ra2mp::json_parse(bridge.poll(),saved)){
            account_=saved.s("account");pass_=saved.s("password");
        }
        page(Login);connect();
    }
    const char* name() const override{return "mp-online";}
private:
    std::string header_text()const override{return "互联网对战";}
    int back_action()const override{return Back;}
    std::vector<ShellButton> buttons()const override{
        bool active=connected() && !waiting_;
        std::vector<ShellButton> out;
        if(link_ && link_->state()==Link::State::Failed)
            out.push_back(btn(0,"重新连接",true,Retry));
        else if(auth()){
            out.push_back(btn(0,page_==Login?"登录":"确认注册",active,Submit));
            out.push_back(btn(1,page_==Login?"注册账户":"返回登录",!waiting_,Toggle));
        }else if(page_==Rooms){
            out.push_back(btn(0,"创建房间",active,Open));
            auto r=selected();
            out.push_back(btn(1,"加入房间",active && r && !r->started && r->players<r->max,Join));
            out.push_back(btn(2,"刷新列表",active,Refresh));
        }else if(page_==Create){
            out.push_back(btn(0,encrypted_?"房间加密：是":"房间加密：否",active,Toggle));
            out.push_back(btn(1,"确认创建",active,Submit));
        }else out.push_back(btn(0,"确认加入",active,Submit));
        out.push_back(btn(5,"返回",true,Back));
        return out;
    }
    void join(){
        tunnel_=mpui::random_u32();
        link_->join(room_,tunnel_);waiting_=ra2mp::now_ms();status_="正在加入房间…";
    }
    void press(int action) override{
        if(!link_)return;
        if(action==Back){
            if(waiting_ || page_==Login || page_==Rooms){next_=new ShellScene(rules_,no_audio_,art_,PAGE_MAIN);return;}
            if(page_==Register)page(Login);else page(Rooms);
            status_=auth()?"已连接，请登录或注册":"登录成功";return;
        }
        if(action==Retry){page(Login);connect();return;}
        if(waiting_)return;
        if(action==Toggle){
            if(auth()){page(page_==Login?Register:Login);status_="已连接，请登录或注册";}
            else{room_=edits_[0].text;encrypted_=!encrypted_;page(Create);}
            return;
        }
        if(!connected())return;
        if(action==Refresh){status_="正在刷新列表…";link_->list();refresh_=ra2mp::now_ms();return;}
        if(action==Open){room_.clear();encrypted_=false;page(Create);return;}
        if(action==Join){
            auto r=selected();
            if(!r || r->started || r->players>=r->max){status_="请选择可加入的房间";return;}
            room_=r->name;
            if(r->pw)page(Unlock);else join();
            return;
        }
        if(action!=Submit)return;
        if(auth()){
            auto& a=edits_[0].text;auto& p=edits_[1].text;
            if(a.size()<3 || a.size()>16){status_="账户长度为 3 至 16 字节";return;}
            for(unsigned char ch:a)if(ch<128 && !std::isalnum(ch) && ch!='_'){status_="账户仅可使用文字、数字和下划线";return;}
            if(p.size()<8 || p.size()>64){status_="密码长度为 8 至 64 字节";return;}
            if(page_==Register && edits_[2].text!=p){status_="两次输入的密码不一致";return;}
            pendingAccount_=a;pendingPass_=p;waiting_=ra2mp::now_ms();
            link_->authenticate(page_==Register,a,p);status_="正在验证账户…";return;
        }
        room_=edits_[0].text;
        if(page_==Create)for(const auto& r:link_->rooms())if(r.name==room_){status_="房间名已被使用";return;}
        if(room_.empty() || room_.front()==' ' || room_.back()==' ' ||
           ra2assets::UFont::decode_utf8(room_).size()>32){status_="请输入房间名，最多 32 个字符，首尾不能有空格";return;}
        link_->room_password=edits_.size()>1?edits_[1].text:"";
        if((page_==Unlock || encrypted_) && link_->room_password.empty()){status_="请输入房间密码";return;}
        if(page_==Unlock){join();return;}
        link_->room_title=room_;
        next_=MpLobbyScene::host(rules_,no_audio_,art_,MpLobbyScene::ONLINE,std::move(link_),false);
    }
    void on_enter(int i) override{
        if(i+1<int(edits_.size()))set_focus(i+1);
        else{set_focus(-1);if(page_!=Rooms)press(Submit);}
    }
    void edit_changed(int i) override{
        if(page_==Rooms){query_=edits_[0].text;list_.top=0;rebuild();}
        if(page_==Login && i==0 && edits_[0].text!=account_ && edits_[1].text==pass_)edits_[1].text.clear();
    }
    bool body_modal(int x,int y)override{
        if(page_==Login && ra2engine::SbRect{40,348,110,26}.contains(x,y)){
            remember_=!remember_;
            if(!remember_){
                ra2mp::LobbyBridge().notify("forgetLobbyLogin",prefs_.server);
                pass_.clear();
            }
            return true;
        }
        if(page_!=Rooms)return false;
        if(list_.scrolls() && list_.strip_up().contains(x,y)){list_.scroll(-1);return true;}
        if(list_.scrolls() && list_.strip_down().contains(x,y)){list_.scroll(1);return true;}
        int i=list_.hit(x,y);
        if(i<0)return false;
        set_focus(-1);list_.sel=i;chosen_=link_->rooms()[list_.data[i]].name;return true;
    }
    void body_pan(const ra2engine::InputEvent& e,int x,int y,int,int) override{
        if(page_==Rooms && list_.r.contains(x,y))list_pan(list_,e);
    }
    void page_lists(std::vector<ShellList*>& out)override{if(page_==Rooms)out.push_back(&list_);}
    void tick(uint64_t now)override{
        if(!link_)return;
        link_->update(now);
        while(!link_->events().empty()){
            auto e=link_->events().front();link_->events().pop_front();
            if(e.kind==Event::Rooms && page_==Rooms && status_=="正在刷新列表…")status_="列表已刷新";
            if(e.kind==Event::HelloOk)status_="已连接，请登录或注册";
            if(e.kind==Event::Error || e.kind==Event::Rejected){
                waiting_=0;pendingPass_.clear();
                static const std::map<std::string,std::string> why={{"taken","该账户已经注册"},{"credentials","账户或密码错误"},{"duplicate","房间名已被使用"},{"no_room","房间已关闭"},{"full","房间已满"},{"started","游戏已开始"},{"rate","操作过于频繁，请稍后重试"},{"version","游戏版本或数据不同"},{"password","房间密码错误"}};
                status_=page_==Unlock && e.reason=="credentials"?"房间密码错误":why.count(e.reason)?why.at(e.reason):"请求失败，请稍后重试";
            }
            if(e.kind==Event::Joined){
                next_=MpLobbyScene::join_online(rules_,no_audio_,art_,std::move(link_),tunnel_,e.host_v3,e.code.empty()?room_:e.code);
                return;
            }
        }
        if(link_->state()==Link::State::Failed){waiting_=0;pendingPass_.clear();status_="连接失败，请重试";return;}
        if(waiting_ && now>waiting_+15000){waiting_=0;pendingPass_.clear();page(Login);connect();return;}
        if(auth() && link_->logged_in && !pendingPass_.empty()){
            if(link_->account_nick.empty())link_->account_nick=pendingAccount_;
            account_=pendingAccount_;
            if(remember_){
                auto data=ra2mp::JsonWriter().str("server",prefs_.server).str("account",account_).str("password",pendingPass_).done();
                ra2mp::LobbyBridge().notify("saveLobbyLogin",data);
            }
            pendingPass_.clear();pass_.clear();waiting_=0;refresh_=now;
            page(Rooms);status_="登录成功";
        }
        if(page_==Rooms){
            if(now>refresh_+5000){link_->list();refresh_=now;}
            rebuild();
        }
    }
    void draw_body(const ShellPainter& p,ra2engine::TextureCache&)override{
        if(!link_)return;
        if(page_==Rooms){
            p.label("联机大厅    "+link_->account_nick,30,32,410,19,0);
            p.label("搜索房间名",35,63,100,25,0);
            p.label("房间名",52,91,160,18,0);p.label("地图",230,91,135,18,0);p.label("人数",385,91,70,18,0);
            list_.draw(p);
            if(list_.items.empty())p.label("暂无匹配的房间",30,198,440,20,1);
            for(int i=list_.top;i<list_.top+list_.rows();++i){
                const auto& r=link_->rooms()[list_.data[i]];
                int y=list_.item_rect(i).y;
                if(r.pw){
                    auto gold=[&](int x,int dy,int w,int h){p.fill(p.dev(x,y+dy,w,h),255,210,86);};
                    gold(38,6,7,2);gold(37,7,2,6);gold(44,7,2,6);gold(36,11,11,8);
                    p.fill(p.dev(41,y+13,2,4),55,30,0);
                }
                p.label(p.fit(r.name,170),52,y,170,24,0);
                p.label(p.fit(r.map,145),230,y,145,24,0);
                p.label(r.started?"已开始":std::to_string(r.players)+"/"+std::to_string(r.max),385,y,55,24,0);
            }
            return;
        }
        p.label(auth()?(page_==Login?"账户登录":"注册账户"):(page_==Create?"创建房间":"加入加密房间"),30,68,300,19,0);
        p.label(auth()?"账户":"房间名",55,128,86,25,0);
        if(edits_.size()>1)p.label(auth()?"密码":"房间密码",55,176,86,25,0);
        if(page_==Register)p.label("确认密码",55,224,86,25,0);
        if(auth()){
            p.label("账户支持文字、数字和下划线，长度为 3 至 16 字节",40,294,415,19,0);
            p.label("密码长度为 8 至 64 字节，请勿使用其他平台的密码",40,322,415,19,0);
            if(page_==Login){
                p.frame(p.dev(40,356,10,10),true);
                if(remember_)p.fill(p.dev(42,358,6,6),255,203,80);
                p.label("记住登录信息",55,348,110,26,0);
            }
        }else p.label(page_==Unlock?"请输入房间密码":encrypted_?"房间将在大厅显示锁标志，加入时需要密码":"当前无需密码，可点击右侧按钮开启加密",42,250,405,20,0);
    }
};

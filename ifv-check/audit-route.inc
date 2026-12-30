TEST_CASE("audit: rejected waypoint and render timer"){
 ABIL_WORLD(w,x,y);
 w.add_combat_unit(x,y,0,mk("GI",100,"none",0,10,0,{}));
 PhoneHarness h(w);
 h.route_ids_={0};h.route_={{-1,-1},{x+2,y}};h.touch_path_=true;
 h.touch_command(h.TB_PATH,false,0);
 REQUIRE_FALSE(w.units()[0].moving());
 h.touch_bar_tick(.64);CHECK(h.route_.size()==2);
 h.touch_bar_tick(.02);
 std::cout<<"AUDIT route points left after rejected order and 0.66s without sim step: "<<h.route_.size()<<std::endl;
 CHECK(h.route_.size()==2);
 for(int i=0;i<90;++i){w.step(1./15);h.touch_bar_tick(1./15);}
 CHECK(h.route_blocked_);CHECK(h.route_retries_==2);CHECK(h.route_.size()==2);
 CHECK(w.units()[0].cell_x==x);
 h.touch_command(h.TB_PATH,false,1);
 CHECK_FALSE(h.route_blocked_);CHECK(h.route_retries_==0);CHECK(h.route_.size()==2);
 h.touch_command(h.TB_STOP,false,1);
 CHECK_FALSE(h.route_blocked_);CHECK(h.route_.empty());
}

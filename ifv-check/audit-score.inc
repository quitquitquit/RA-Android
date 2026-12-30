TEST_CASE("audit: isolate W7 score vs radius"){
 for(int range:{4,5}){
    Rig q;q.w.arm_combat_w7(armed_rules());
    q.units.push_back(soldier(0,0,q.occ,0));
    q.units.push_back(soldier(4,1,q.occ,1,0));
    q.units.push_back(soldier(5,1,q.occ,2));q.units[2].hp=20;
    auto& a=q.units[0];a.w_range=a.vet.base.range=range;
    int before1=threat_value_unit(q.w,a,0,q.units[1]),before2=threat_value_unit(q.w,a,0,q.units[2]);
    q.step(1);
    std::cout<<"AUDIT range="<<range<<" pre="<<before1<<","<<before2<<" target="<<a.target<<" after="<<threat_value_unit(q.w,a,0,q.units[1])<<","<<threat_value_unit(q.w,a,0,q.units[2])<<std::endl;
 }
}

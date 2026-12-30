#pragma once
#include "world.hpp"
namespace ra2engine {
// Preserve the existing save field: -1 idle, nonnegative building index,
// values below -1 represent a fixed cell, never an object index.
inline int cannon_cell(int width,int x,int y){return -2-(y*width+x);}
inline bool cannon_decode(const World& w,int ref,int& x,int& y){
    if(ref>=-1 || w.grid_w()<=0)return false;
    const int index=-(ref+2);
    x=index%w.grid_w();y=index/w.grid_w();
    return y<w.grid_h();
}
inline bool grand_cannon(const World& w,int i,int house){
    if(i<0 || i>=int(w.buildings().size()))return false;
    const auto& b=w.buildings()[i];
    if(!b.alive || b.house!=house || b.selling || b.type<0 || b.type>=int(w.btypes().size()))return false;
    const auto& t=w.btypes()[b.type];
    return t.id=="GTGCAN" && t.armed && t.weapon[0].valid && t.weapon[0].ag;
}
inline bool cannon_range(const World& w,const Building& b,int x,int y){
    if(x<0 || y<0 || x>=w.grid_w() || y>=w.grid_h())return false;
    const auto& slot=w.btypes()[b.type].weapon[0];
    double dx=x-b.cx-(b.fw-1)*.5,dy=y-b.cy-(b.fh-1)*.5;
    double d2=dx*dx+dy*dy;
    return d2>=slot.min_range*slot.min_range && d2<=slot.range*slot.range;
}
}

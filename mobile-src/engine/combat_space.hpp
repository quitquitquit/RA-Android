#pragma once
#include "building.hpp"
#include <algorithm>
#include <cmath>
namespace ra2engine {
// Rectangular foundations are visited in row-major order. Round exact
// half-cell ties down on both axes to retain the first minimum.
inline Cellxy nearest_foundation_cell(const Building& b,double x,double y) {
    auto axis=[](double v,int lo,int size) {
        return std::clamp(int(std::ceil(v-0.5)),lo,lo+std::max(size,1)-1);
    };
    return {axis(x,b.cx,b.fw),axis(y,b.cy,b.fh)};
}
// Heads and links share one allocation. Insert in descending unit index
// order so both target scans still see ascending indices within each bucket.
class CombatBuckets {
    int offset;
    std::vector<int> data;
public:
    CombatBuckets(int cells,int units):offset(cells),data(cells+units,-1){}
    void prepend(int cell,int i) { data[offset+i]=data[cell]; data[cell]=i; }
    int first(int cell) const {return data[cell];}
    int next(int i) const {return data[offset+i];}
};
}

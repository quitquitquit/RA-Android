#include "group_move.hpp"
#include "orig_math.hpp"   // Net L0: om::ftol (_ftol 0x7C4D00) for double->int

#include <cmath>
#include <algorithm>

namespace ra2engine {

template<class Free>
static std::vector<Cellxy> collect_slots(Cellxy center, int count,
                                       const std::vector<uint8_t>& passable, int w, int h,
                                       Free free_cell) {
    std::vector<Cellxy> out;
    if (count <= 0 || w <= 0 || h <= 0) return out;

    auto walkable = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < w && y < h &&
               passable[static_cast<std::size_t>(y) * w + x] != 0;
    };
    auto consider = [&](int x, int y) {
        if ((int)out.size() >= count) return;
        if (!walkable(x, y) || !free_cell(x, y)) return;
        out.push_back({x, y});
    };

    // Ring 0 is the center; ring r is the square border at Chebyshev distance r.
    // The maximum Chebyshev distance inside a w*h grid is max(w,h)-1 < w+h, so every cell is reachable before the loop ends.
    const int kMaxRing = std::max({center.x,w-1-center.x,center.y,h-1-center.y});
    consider(center.x, center.y);
    for (int r = 1; r <= kMaxRing && (int)out.size() < count; ++r) {
        // Top and bottom edges of the ring.
        for (int x = std::max(0,center.x-r); x <= std::min(w-1,center.x+r) && int(out.size())<count; ++x) {
            consider(x, center.y - r);
            consider(x, center.y + r);
        }
        // Left and right edges (excluding the corners already done above).
        for (int y = std::max(0,center.y-r+1); y <= std::min(h-1,center.y+r-1) && int(out.size())<count; ++y) {
            consider(center.x - r, y);
            consider(center.x + r, y);
        }
    }
    return out;
}

std::vector<Cellxy> nearest_free_cells(Cellxy center, int count,
                                       const std::vector<uint8_t>& passable, int w, int h,
                                       const Occupancy& occ) {
    return collect_slots(center,count,passable,w,h,[&](int x,int y){return occ.is_free(x,y);});
}

// Follow a one-cell-wide lane in both directions from the destination.
// Stop at junctions. Never flood-fill open terrain or change passability.
static bool lane_order(const std::vector<Cellxy>& starts, const std::vector<Cellxy>& slots,
                       const std::vector<uint8_t>& grid,int w,int h,std::vector<Cellxy>& out) {
    auto key=[w](Cellxy p){return p.y*w+p.x;};
    const int root=key(slots.front());
    auto neighbors=[&](int pos,int prev,int* edges){
        const int x=pos%w,y=pos/w;
        int count=0;
        auto add=[&](int k){if(k!=prev && grid[k])edges[count++]=k;};
        if(x>0)add(pos-1);
        if(x+1<w)add(pos+1);
        if(y>0)add(pos-w);
        if(y+1<h)add(pos+w);
        return count;
    };
    int edge[4];
    const int degree=neighbors(root,-1,edge);
    if(!degree || degree>2)return false;
    std::vector<std::pair<int,int>> lane{{root,0}};
    const int limit=std::min(w*h,2*(w+h)+int(starts.size()));
    for(int side=0;side<degree;++side){
        int prev=root,pos=edge[side];
        for(int d=1;d<=limit;++d){
            if(pos==root)return false;
            int next[4];
            int count=neighbors(pos,prev,next);
            if(count>1)break;
            lane.emplace_back(pos,side?-d:d);
            if(!count)break;
            prev=pos;
            pos=next[0];
        }
    }
    if(lane.size()<starts.size())return false;
    std::sort(lane.begin(),lane.end());
    std::vector<std::pair<int,size_t>> from,to;
    auto rank=[&](Cellxy p,size_t i,auto& result){
        if(p.x<0 || p.y<0 || p.x>=w || p.y>=h)return false;
        auto it=std::lower_bound(lane.begin(),lane.end(),key(p),
            [](const auto& entry,int k){return entry.first<k;});
        if(it==lane.end() || it->first!=key(p))return false;
        result.emplace_back(it->second,i);
        return true;
    };
    for(size_t i=0;i<starts.size();++i)
        if(!rank(starts[i],i,from) || !rank(slots[i],i,to))return false;
    std::sort(from.begin(),from.end());
    std::sort(to.begin(),to.end());
    for(size_t i=0;i<from.size();++i)out[from[i].second]=slots[to[i].second];
    return true;
}

std::vector<Cellxy> assign_formation(Cellxy goal, const std::vector<Cellxy>& mover_cells,
                                     const std::vector<uint8_t>& passable, int w, int h,
                                     const Occupancy& occ) {
    const std::size_t n = mover_cells.size();
    std::vector<Cellxy> targets(mover_cells);  // default: each mover keeps its own cell

    if (n == 0) return targets;

    // Treat the movers' own cells as free (they are about to leave), so a tight
    // group can fill the goal region even though they currently occupy it.
    // Keep the world grid read-only. Search only this group's occupied cells.
    std::vector<size_t> vacated;
    vacated.reserve(n);
    for(auto c:mover_cells)if(c.x>=0 && c.y>=0 && c.x<w && c.y<h)
        vacated.push_back(size_t(c.y)*w+c.x);
    std::sort(vacated.begin(),vacated.end());
    auto slots=collect_slots(goal,static_cast<int>(n),passable,w,h,[&](int x,int y){
        return occ.is_free(x,y) || std::binary_search(vacated.begin(),vacated.end(),size_t(y)*w+x);
    });

    // A single file cannot overtake. Match both ends in spatial order
    // regardless of selection order, including reverse moves and diagonals.
    if(n>1 && slots.size()==n){
        if(lane_order(mover_cells,slots,passable,w,h,targets))return targets;
        const auto a=slots.front(), b=slots.back();
        const int64_t dx=b.x-a.x,dy=b.y-a.y;
        auto aligned=[&](Cellxy c){return (c.x-a.x)*dy==(c.y-a.y)*dx;};
        if(std::all_of(slots.begin(),slots.end(),aligned) &&
           std::all_of(mover_cells.begin(),mover_cells.end(),aligned)){
            auto less=[](Cellxy l,Cellxy r){return l.x!=r.x ? l.x<r.x : l.y<r.y;};
            std::vector<size_t> order(n);
            for(size_t i=0;i<n;++i) order[i]=i;
            std::sort(order.begin(),order.end(),[&](size_t i,size_t j){
                if(less(mover_cells[i],mover_cells[j]))return true;
                if(less(mover_cells[j],mover_cells[i]))return false;
                return i<j;
            });
            std::sort(slots.begin(),slots.end(),less);
            for(size_t i=0;i<n;++i) targets[order[i]]=slots[i];
            return targets;
        }
    }

    // Greedy: for each slot (nearest-to-goal first) pick the nearest unassigned
    // mover. Deterministic tie-break by mover index (first wins).
    std::vector<bool> taken(n, false);
    for (const Cellxy& slot : slots) {
        int best = -1;
        double best_d2 = 0.0;
        for (std::size_t m = 0; m < n; ++m) {
            if (taken[m]) continue;
            const double dx = mover_cells[m].x - slot.x;
            const double dy = mover_cells[m].y - slot.y;
            const double d2 = dx * dx + dy * dy;
            if (best < 0 || d2 < best_d2) {
                best = static_cast<int>(m);
                best_d2 = d2;
            }
        }
        if (best < 0) break;
        targets[best] = slot;
        taken[best] = true;
    }
    return targets;
}

std::vector<Cellxy> assign_infantry_formation(Cellxy goal, const std::vector<Cellxy>& mover_cells,
                                              const std::vector<int>& mover_ids,
                                              const std::vector<uint8_t>& passable, int w, int h,
                                              const Occupancy& occ,
                                              const std::vector<Cellxy>& blocked_cells) {
    const std::size_t n = mover_cells.size();
    std::vector<Cellxy> targets(mover_cells);
    if (n == 0 || w <= 0 || h <= 0) return targets;
    Occupancy tmp = occ;
    for (std::size_t m = 0; m < n && m < mover_ids.size(); ++m)
        tmp.release(mover_cells[m].x, mover_cells[m].y, mover_ids[m]);
    auto blocked = [&](int x, int y) {
        for (const Cellxy& c : blocked_cells)
            if (c.x == x && c.y == y) return true;
        return false;
    };
    // Slots: each free cell repeated by its free-spot count, nearest ring first.
    std::vector<Cellxy> slots;
    auto consider = [&](int x, int y) {
        if (slots.size() >= n) return;
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        if (passable[static_cast<std::size_t>(y) * w + x] == 0 || blocked(x, y)) return;
        if (tmp.at(x, y) != Occupancy::kEmpty && !tmp.subcells()) return;
        const int cap = tmp.subcells() ? (tmp.free_spot(x, y, 0) < 0 ? 0 : Occupancy::kSpots - tmp.infantry_count(x, y))
                                       : 1;
        for (int k = 0; k < cap && slots.size() < n; ++k) slots.push_back({x, y});
    };
    consider(goal.x, goal.y);
    for (int r = 1; r <= std::max({goal.x,w-1-goal.x,goal.y,h-1-goal.y}) && slots.size() < n; ++r) {
        for (int x = std::max(0,goal.x-r); x <= std::min(w-1,goal.x+r) && slots.size()<n; ++x) {
            consider(x, goal.y - r);
            consider(x, goal.y + r);
        }
        for (int y = std::max(0,goal.y-r+1); y <= std::min(h-1,goal.y+r-1) && slots.size()<n; ++y) {
            consider(goal.x - r, y);
            consider(goal.x + r, y);
        }
    }
    std::vector<bool> taken(n, false);
    for (const Cellxy& slot : slots) {
        int best = -1;
        double best_d2 = 0.0;
        for (std::size_t m = 0; m < n; ++m) {
            if (taken[m]) continue;
            const double dx = mover_cells[m].x - slot.x;
            const double dy = mover_cells[m].y - slot.y;
            const double d2 = dx * dx + dy * dy;
            if (best < 0 || d2 < best_d2) {
                best = static_cast<int>(m);
                best_d2 = d2;
            }
        }
        if (best < 0) break;
        targets[static_cast<std::size_t>(best)] = slot;
        taken[static_cast<std::size_t>(best)] = true;
    }
    return targets;
}

}  // namespace ra2engine

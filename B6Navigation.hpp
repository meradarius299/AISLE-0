#pragma once
#include "Descent.hpp"
#include <algorithm>
#include <array>
#include <queue>
#include <iterator>
#include <vector>

namespace gps {
class B6Navigation {
    using V=glm::vec3;
    static constexpr int width=105, height=116, count=width*height;
    std::array<bool,count> open{};
    static V point(int n) {
        return {7.5f+.25f*(n%width),station::floorY,-16.75f+.25f*(n/width)};
    }
    static int cell(int x,int z) {
        return x<0 || x>=width || z<0 || z>=height ? -1 : z*width+x;
    }
    int closest(V p) const {
        int best=-1;
        float d=1.f;
        const int x=int(std::round((p.x-7.5f)*4)),z=int(std::round((p.z+16.75f)*4));
        for(int j=z-2;j<=z+2;++j) for(int i=x-2;i<=x+2;++i) {
            const int n=cell(i,j);
            if(n<0 || !open[n]) continue;
            const auto v=point(n)-p;
            const float r=glm::dot(v,v);
            if(r<d && clear(p,point(n),1.f,.17f)) { best=n;d=r; }
        }
        return best;
    }
    // Octile distance in the same units as axial and diagonal moves.
    static int estimate(int a,int b) {
        const int dx=std::abs(a%width-b%width), dz=std::abs(a/width-b/width);
        return 10*std::max(dx,dz)+4*std::min(dx,dz);
    }

    B6Navigation() {
        // Both sides of the lift have a door sensor. Plan through the opening,
        // but movement and visibility always test the actual sliding panel.
        for(int i=0;i<count;++i) {
            const auto p=point(i);
            open[i]=p.x>8 && p.x<32.86f && p.z>-16.25f && p.z<11.66f &&
                    (p.z<8.28f || (p.x>18.35f && p.x<22.25f)) && Descent::freeAt(p,1,.225f);
        }
    }

public:
    static const B6Navigation& grid() {
        static const B6Navigation instance;
        return instance;
    }

    // Exact segment tests on the XZ footprint. Some B6 dividers are only
    // 12 mm thick and can disappear between samples of a stepped ray.
    static bool clear(V a,V b,float door,float radius,bool overDesks=false) {
        const V delta=b-a;
        auto hit=[&](station::Rect r) {
            float low=0.f,high=1.f;
            auto slab=[&](float origin,float dir,float half) {
                half+=radius;
                if(std::abs(dir)<1e-6f) return std::abs(origin)<=half;
                float t0=(-half-origin)/dir,t1=(half-origin)/dir;
                if(t0>t1) std::swap(t0,t1);
                low=std::max(low,t0);
                high=std::min(high,t1);
                return low<=high;
            };
            return slab(a.x-r.x,delta.x,r.hx) && slab(a.z-r.z,delta.z,r.hz);
        };
        if(hit(station::service(door)) || hit(b6::tree) || hit(b6::phone)) return false;
        for(const auto& r:station::shell) if(r.z>8.5f && hit(r)) return false;
        if(hit(station::cases[2]) || hit(station::cases[3])) return false;
        for(const auto& r:Quest07::desks)
            if(hit(overDesks?station::Rect{r.x,r.z-.37f,.585f,.033f}:r)) return false;
        for(const auto& r:b6::walls) if(hit(r)) return false;
        return true;
    }

    // A* returns a reversed route so movement can consume it with pop_back.
    // Nodes on the outside border are always closed.
    bool route(V from,V to,std::vector<V>& path) const {
        path.clear();
        from.y=to.y=station::floorY;
        if(clear(from,to,1.f,.18f)) { path.push_back(to); return true; }
        const int start=closest(from),goal=closest(to);
        if(start<0 || goal<0) return false;
        struct Node {
            int id,cost,score;
            bool operator<(const Node& other) const {
                return score==other.score ? cost<other.cost : score>other.score;
            }
        };
        std::priority_queue<Node> frontier;
        std::array<int,count> cost,parent;
        cost.fill(1000000);
        cost[start]=0;
        frontier.push({start,0,estimate(start,goal)});
        while(!frontier.empty()) {
            const Node current=frontier.top();
            frontier.pop();
            const int n=current.id;
            if(current.cost!=cost[n]) continue;
            if(n==goal) {
                path.push_back(to);
                for(int i=goal;i!=start;i=parent[i]) path.push_back(point(i));
                path.push_back(point(start));
                return true;
            }
            for(int dz=-1;dz<=1;++dz) for(int dx=-1;dx<=1;++dx) {
                if(!dx && !dz) continue;
                const int next=n+dz*width+dx;
                if(!open[next]) continue;
                if(dx && dz && (!open[n+dx] || !open[n+dz*width])) continue;
                const int g=current.cost+(dx && dz?14:10);
                if(g>=cost[next]) continue;
                cost[next]=g;
                parent[next]=n;
                frontier.push({next,g,g+estimate(next,goal)});
            }
        }
        return false;
    }
};
}

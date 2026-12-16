#pragma once
#include "StationLayout.hpp"

namespace gps {
struct Quest07 {
    // All coordinates use the unshifted OBJ origin. The lift moves the view.
    inline static constexpr station::Rect desks[]={
        {25.31f,2.65f,1.f,.45f}, {14.26f,-5.85f,1.f,.45f}, {28.31f,-15.56f,1.f,.45f}
    };
    enum Ending { None, Alone, Together };
    Ending ending=None;
    bool journal=false, debrief=false, badge=false;
    bool fuses[3]={}, slips[3]={};
    int installed=0;

    static int count(const bool (&items)[3]) {
        return int(items[0])+int(items[1])+int(items[2]);
    }
    int collected() const { return count(fuses); }
    int held() const { return collected()-installed; }
    int pieces() const { return count(slips); }
    bool evidence() const { return pieces()==3 && badge; }
    void finish() {
        ending=evidence()?Together:Alone;
        debrief=true;
    }
    const char* clue() const {
        if(!fuses[0]) return "A   /   Turn right as you leave the lift.";
        if(!fuses[1]) return "B   /   Follow the left wall past the striped corner.";
        if(!fuses[2]) return "C   /   Look to the right of the red breaker light.";
        return "At the red panel, left-click or press E once per fuse.";
    }
};
}

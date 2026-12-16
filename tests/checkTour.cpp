#include "CinematicTour.hpp"
#include "Menu.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

using namespace gps;

int main() {
    Window window{};
    Menu menu;
    for(auto page:{Menu::Main,Menu::Pause}) {
        menu.open(page,window);
        for(int i=0;i<int(menu.rows.size());++i)
            if(menu.rows[i].action==Menu::Tour)
                menu.pointer(window,menu.left()+15,menu.y(i)+10,true);
        assert(menu.request==Menu::Tour && menu.page==page);
        menu.request=Menu::Back;
    }

    CinematicTour tour;
    tour.start();
    tour.pause(true);
    assert(tour.fade()==0.f);
    tour.seek(-1);
    assert(tour.index==tour.count-1 && tour.state.lift.extraFloor==Descent::Mansion);
    const auto frozen=tour.view;
    tour.advance(30.f);
    assert(tour.view==frozen);
    tour.seek(1);
    assert(tour.index==0 && tour.state.lift.surface());

    for(int fps:{30,60,144}) {
        tour.start();
        int frames=0;
        bool doors=false,lift=false;
        while(tour.active) {
            assert(tour.state.lift.currentFloor()==tour.shot().floor);
            assert(tour.state.lift.depth==Descent::floorDepth(tour.shot().floor));
            assert(std::abs(glm::determinant(tour.view)-1.f)<.001f);
            assert(tour.progress()>=0 && tour.progress()<=1);
            assert(tour.fade()>=0 && tour.fade()<=1);
            const auto eye=tour.eye;
            if(tour.index==1 && std::abs(eye.x-station::doorX)<.22f) {
                assert(tour.entrance.openness()>.99f && std::abs(eye.z)<1.1f);
                doors=true;
            }
            if(tour.index==3 && std::abs(eye.z-8.76f)<.12f) {
                assert(tour.state.slide==1.f && std::abs(eye.x-20.31f)<.58f);
                lift=true;
            }
            if(tour.index==4) assert(tour.state.beamOn());
            if(tour.index==5) assert(tour.state.playingRecord());
            tour.advance(1.f/fps);
            ++frames;
            assert(frames<=fps*tour.count*tour.seconds+2);
        }
        assert(doors && lift && std::abs(frames-fps*tour.count*tour.seconds)<=1);
    }
    std::cout<<"Cinematic tour OK\n";
}

#include "Menu.hpp"
#include <cassert>

int main() {
    using namespace gps;
    Window window{};
    Menu menu;
    menu.open(Menu::Main,window);
    assert(menu.takeSound()==InterfaceSound::None);
    menu.pointer(window,120,menu.y(1)+2,true); // disabled Continue
    assert(menu.takeSound()==InterfaceSound::None);
    menu.key(GLFW_KEY_DOWN,false,window);
    assert(menu.selected==3 && menu.takeSound()==InterfaceSound::Navigate);
    menu.pointer(window,120,menu.y(3)+2,false);
    assert(menu.takeSound()==InterfaceSound::None);
    menu.key(GLFW_KEY_ENTER,false,window);
    assert(menu.page==Menu::Settings && menu.takeSound()==InterfaceSound::Accept);
    menu.pointer(window,120,menu.y(3)+2,true);
    assert(menu.page==Menu::Audio && menu.takeSound()==InterfaceSound::Accept);
    menu.pointer(window,Menu::sliderX,menu.y(2)+2,true);
    assert(menu.options.effects==0 && menu.takeSound()==InterfaceSound::Adjust);
    menu.pointer(window,Menu::sliderX,menu.y(2)+2,false);
    assert(menu.takeSound()==InterfaceSound::None);
    menu.release();
    menu.key(GLFW_KEY_ESCAPE,false,window);
    assert(menu.page==Menu::Settings && menu.takeSound()==InterfaceSound::Back);
    menu.open(Menu::Pause,window);
    menu.key(GLFW_KEY_ESCAPE,false,window);
    assert(menu.request==Menu::Resume && menu.takeSound()==InterfaceSound::Back);
}

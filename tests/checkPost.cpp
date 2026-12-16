#include "PostProcess.hpp"
#include "Menu.hpp"
#include <GLFW/glfw3.h>
#include <cassert>
#include <iostream>

using namespace gps;
static void checkControls() {
    Window window{};
    Menu menu;
    menu.open(Menu::Graphics,window,5);
    auto key=[&](int code){ menu.key(code,false,window); };
    key(GLFW_KEY_ENTER);
    assert(menu.page==Menu::Post);
    key(GLFW_KEY_ENTER);
    assert(!menu.options.postProcessing);
    key(GLFW_KEY_DOWN);
    assert(menu.rows[menu.selected].action==Menu::Back);
    key(GLFW_KEY_UP);
    key(GLFW_KEY_ENTER);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_RIGHT);
    assert(menu.options.postProcessing && menu.options.bloom==50);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_LEFT);
    assert(menu.options.vignette==30);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_ENTER);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_ENTER);
    assert(!menu.options.reflections && !menu.options.dust);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_ENTER);
    assert(menu.page==Menu::AdvancedPost);
    for(int i=0;i<3;i++) {
        key(GLFW_KEY_ENTER);
        key(GLFW_KEY_DOWN);
    }
    assert(!menu.options.ssao && !menu.options.fxaa && !menu.options.colorGrading);
    key(GLFW_KEY_RIGHT);
    key(GLFW_KEY_DOWN);
    key(GLFW_KEY_LEFT);
    assert(menu.options.aberration==25 && menu.options.filmGrain==13);
    key(GLFW_KEY_ESCAPE);
    assert(menu.page==Menu::Post && menu.rows[menu.selected].action==Menu::OpenAdvancedPost);
    key(GLFW_KEY_ESCAPE);
    assert(menu.page==Menu::Graphics && menu.rows[menu.selected].action==Menu::OpenPost);
}
static int red(int x,int y) {
    unsigned char rgba[4]{};
    glReadPixels(x,y,1,1,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    return rgba[0];
}

// Run from the project directory with Shader.cpp, GLFW, GLEW and OpenGL.
int main() {
    checkControls();
    if(!glfwInit()) return 1;
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SRGB_CAPABLE,GL_TRUE);
    auto* window=glfwCreateWindow(360,220,"Post test",nullptr,nullptr);
    if(!window) return 1;
    glfwMakeContextCurrent(window);
    glewExperimental=GL_TRUE;
    if(glewInit()!=GLEW_OK) return 1;
    while(glGetError()!=GL_NO_ERROR) {}
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    {
        PostProcess post;
        post.load();
        Shift s;
        GameSettings options;
        options.dust=false;
        const glm::mat4 view=glm::lookAt(glm::vec3(16,1.8,2),glm::vec3(18,1,0),glm::vec3(0,1,0));
        auto render=[&](int w,int h,float pulse=0.f,bool pattern=false) {
            const bool enabled=post.begin(w,h,options);
            assert(enabled);
            glClearColor(.04f,.04f,.04f,1);
            glClearDepth(pattern?.95:1.);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glEnable(GL_SCISSOR_TEST);
            if(pattern) {
                // A step in depth with no color change isolates occlusion.
                glScissor(w/2,0,w/2,h);
                glClearDepth(.945);
                glClear(GL_DEPTH_BUFFER_BIT);
                glScissor(0,0,10,h);
                glClearColor(.75f,.75f,.75f,1);
                glClear(GL_COLOR_BUFFER_BIT);
            }
            glClearDepth(1.);
            glScissor(w/2-9,h/2-9,18,18);
            glClearColor(3,3,3,1);
            glClear(GL_COLOR_BUFFER_BIT);
            glDisable(GL_SCISSOR_TEST);
            post.finish(options,s,view,glm::perspective(glm::radians(65.f),float(w)/h,.1f,150.f),true,1.f,pulse);
            GLint framebuffer=-1,viewport[4]{},unit=0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&framebuffer);
            glGetIntegerv(GL_VIEWPORT,viewport);
            glGetIntegerv(GL_ACTIVE_TEXTURE,&unit);
            GLboolean writable=GL_FALSE;
            glGetBooleanv(GL_DEPTH_WRITEMASK,&writable);
            assert(framebuffer==0 && viewport[2]==w && viewport[3]==h && unit==GL_TEXTURE0);
            assert(writable && glIsEnabled(GL_DEPTH_TEST) && glIsEnabled(GL_CULL_FACE));
            assert(!glIsEnabled(GL_BLEND) && glGetError()==GL_NO_ERROR);
        };
        options.aberration=options.filmGrain=0;
        for(int quality=0;quality<4;++quality) {
            options.quality=quality;
            options.bloom=options.vignette=0;
            const int w=301+quality*8,h=179+quality*6;
            render(w,h);
            const int base=red(w/2+12,h/2),corner=red(2,2);
            assert(base>0 && red(w/2,h/2)>220);
            options.bloom=100;
            render(w,h);
            assert(red(w/2+12,h/2)>base+3);
            options.bloom=0;
            options.vignette=100;
            render(w,h);
            assert(red(2,2)<corner && std::abs(red(w/2+12,h/2)-base)<=1);
            options.dust=true;
            render(320,180);
            options.dust=false;
            options.postProcessing=false;
            assert(!post.begin(w,h,options));
            options.postProcessing=true;
        }
        options.vignette=35;
        render(320,180);
        const int calm=red(6,6);
        render(320,180,.55f);
        assert(red(6,6)<calm);
        options.vignette=0;
        options.colorGrading=options.ssao=options.fxaa=false;
        render(320,180,0,true);
        const int flat=red(156,55),edge=red(10,12);
        const int corner=red(151,81);
        options.fxaa=true;
        render(320,180,0,true);
        assert(red(151,81)<corner && red(160,90)==corner);
        options.fxaa=false;
        options.ssao=true;
        render(320,180,0,true);
        assert(red(156,55)<flat && std::abs(red(85,55)-flat)<=1);
        options.ssao=false;
        options.aberration=100;
        render(320,180,0,true);
        assert(red(10,12)>edge);
        options.aberration=0;
        options.filmGrain=100;
        render(320,180);
        const int noise=red(72,73);
        render(320,180);
        assert(red(72,73)==noise);
        s.time+=.1f;
        render(320,180);
        assert(red(72,73)!=noise);
        options.filmGrain=0;
        options.colorGrading=true;
        s.lift.below=true;
        render(320,180);
        const int b6=red(72,73);
        s.lift.brick=true;
        render(320,180);
        assert(red(72,73)>b6);
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout<<"Post-processing, resize and GL state OK at all four presets\n";
}

// Run from the project directory with Shader.cpp, GLFW, GLEW and OpenGL.
#include "SceneView.hpp"
#include <cassert>
#include <iostream>

using namespace gps;

int main() {
    SceneView scene;
    assert(scene.mode==SceneView::Solid && scene.textures && !scene.shadowMap);
    assert(!scene.select(GLFW_KEY_F6,GLFW_MOD_SHIFT));
    assert(!scene.select(GLFW_KEY_F7,GLFW_MOD_ALT));
    assert(!scene.select(GLFW_KEY_F5,GLFW_MOD_SHIFT));
    assert(!scene.select(GLFW_KEY_F10,0));
    assert(scene.mode==SceneView::Solid);

    if(!glfwInit()) return 1;
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    auto* window=glfwCreateWindow(64,64,"Scene views",nullptr,nullptr);
    if(!window) return 1;
    glfwMakeContextCurrent(window);
    glewExperimental=GL_TRUE;
    if(glewInit()!=GLEW_OK) return 1;
    while(glGetError()!=GL_NO_ERROR) {}

    Shader street,shop,items,below,grass;
    street.loadShader("shaders/basic.vert","shaders/basic.frag");
    shop.loadShader("shaders/basic.vert","shaders/station.frag");
    items.loadShader("shaders/basic.vert","shaders/shift.frag");
    below.loadShader("shaders/basic.vert","shaders/below.frag");
    grass.loadShader("shaders/grass.vert","shaders/grass.frag");
    const auto programs={street.shaderProgram,shop.shaderProgram,items.shaderProgram,
                         below.shaderProgram,grass.shaderProgram};
    scene.load(programs);
    auto check=[&](SceneView::Mode expected,bool texturesOff=false) {
        GLint polygon[2]{};
        glGetIntegerv(GL_POLYGON_MODE,polygon);
        const int shape=expected==SceneView::Wireframe?GL_LINE:expected==SceneView::Points?GL_POINT:GL_FILL;
        // Core profile uses a single mode for both faces.
        assert(polygon[0]==shape);
        GLfloat size=0;
        glGetFloatv(GL_POINT_SIZE,&size);
        assert(size==(expected==SceneView::Points?3.f:1.f));
        for(auto id:programs) {
            GLint mode=-1;
            glGetUniformiv(id,glGetUniformLocation(id,"sceneView"),&mode);
            assert(mode==expected);
            if(id!=grass.shaderProgram) {
                GLint disabled=-1;
                glGetUniformiv(id,glGetUniformLocation(id,"texturesOff"),&disabled);
                assert(disabled==int(texturesOff));
            }
        }
        assert(glGetError()==GL_NO_ERROR);
    };
    for(auto mode:{SceneView::Wireframe,SceneView::Polygonal,SceneView::Smooth,
                   SceneView::Points,SceneView::Normals,SceneView::Solid}) {
        const bool changed=scene.select(SceneView::bindings[mode].key,0);
        assert(changed && scene.mode==mode);
        scene.begin();
        check(mode);
        scene.end();
        check(SceneView::Solid);
    }
    scene.select(GLFW_KEY_F6,0);
    scene.select(GLFW_KEY_F7,0);
    assert(scene.shadowMap && !scene.textures);
    scene.begin();
    check(SceneView::Solid,true);
    scene.end();
    check(SceneView::Solid);
    scene.select(GLFW_KEY_F6,0);
    assert(scene.shadowMap && scene.textures);
    scene.select(GLFW_KEY_F7,0);
    assert(!scene.shadowMap);
    scene.select(GLFW_KEY_F3,0);
    scene.select(GLFW_KEY_F7,0);
    assert(scene.mode==SceneView::Wireframe && scene.shadowMap);
    scene.select(GLFW_KEY_F6,0);
    assert(scene.mode==SceneView::Solid && !scene.textures && scene.shadowMap);
    scene.select(GLFW_KEY_F2,0);
    assert(scene.mode==SceneView::Solid && scene.textures && !scene.shadowMap);
    for(auto id:programs) glDeleteProgram(id);
    glfwDestroyWindow(window);
    glfwTerminate();
    std::cout<<"Scene views OK\n";
}

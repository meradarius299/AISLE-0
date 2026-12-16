#pragma once
#include "Shader.hpp"
#include <GLFW/glfw3.h>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace gps {
class SceneView {
public:
    // Keep the indices in sync with shaders/sceneView.glsl.
    enum Mode { Solid, Wireframe, Polygonal, Smooth, Points, Normals };
    struct Binding { int key; const char* shortcut; const char* label; };
    inline static constexpr Binding bindings[]={
        {GLFW_KEY_F2,"F2","Solid"},
        {GLFW_KEY_F3,"F3","Wireframe"},
        {GLFW_KEY_F4,"F4","Polygonal (flat)"},
        {GLFW_KEY_F5,"F5","Smooth"},
        {GLFW_KEY_F8,"F8","Points"},
        {GLFW_KEY_F9,"F9","Normals"}
    };
    Mode mode=Solid;
    bool textures=true,shadowMap=false;
    void reset() {
        mode=Solid;
        textures=true;
        shadowMap=false;
    }
    bool select(int key,int mods) {
        if(mods & (GLFW_MOD_SHIFT|GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SUPER)) return false;
        if(key==GLFW_KEY_F6) {
            // Inspection modes have no material pass. Show the result immediately.
            textures=mode==Solid && !textures;
            mode=Solid;
            return true;
        }
        if(key==GLFW_KEY_F7) {
            shadowMap=!shadowMap;
            return true;
        }
        for(int i=0;i<int(std::size(bindings));++i) if(bindings[i].key==key) {
            mode=Mode(i);
            if(mode==Solid) reset();
            return true;
        }
        return false;
    }

    void load(std::initializer_list<GLuint> shaders) {
        programs.clear();
        for(GLuint id:shaders) {
            const GLint location=glGetUniformLocation(id,"sceneView");
            if(location<0) throw std::runtime_error("Missing sceneView in world shader");
            // Procedural geometry such as grass has no material textures.
            programs.push_back({id,location,glGetUniformLocation(id,"texturesOff")});
        }
    }
    // Only the camera's world pass uses these modes. Inventory previews
    // share a shader with world items and need the default uniforms back.
    void begin() const {
        if(mode==Solid && textures) return;
        for(auto p:programs) {
            if(mode!=Solid) glProgramUniform1i(p.id,p.location,mode);
            else glProgramUniform1i(p.id,p.texturesOff,GL_TRUE);
        }
        if(mode==Wireframe) glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
        if(mode==Points) {
            glPolygonMode(GL_FRONT_AND_BACK,GL_POINT);
            glPointSize(3.f);
        }
    }
    void end() const {
        if(mode==Solid && textures) return;
        if(mode==Points) glPointSize(1.f);
        if(mode==Wireframe || mode==Points) glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        for(auto p:programs) {
            if(mode!=Solid) glProgramUniform1i(p.id,p.location,Solid);
            else glProgramUniform1i(p.id,p.texturesOff,GL_FALSE);
        }
    }
private:
    struct Program { GLuint id; GLint location,texturesOff; };
    std::vector<Program> programs;
};
}

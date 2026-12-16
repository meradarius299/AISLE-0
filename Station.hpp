#pragma once
#include "Model3D.hpp"
#include "StationLayout.hpp"
#include "Traffic.hpp"
#include "ShadowMaps.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <iterator>
#include <string>

namespace gps {
// Resurse locale in runGameLoop, distruse inainte de inchiderea ferestrei.
class Station {
    Model3D parking, tiles, checkout, building, signs, windows, frame, pane;
    Model3D items[station::Count],distant[station::Count];
    bool visible=false;
    Shader shader{};
    GLuint normals=0, roughness=0;
    // Hartile de normale si rugozitate sunt date liniare, spre deosebire de culoare.
    static GLuint dataMap(const std::string& path) {
        int w,h,n;
        auto* rgba=stbi_load(path.c_str(),&w,&h,&n,4);
        if (!rgba) throw std::runtime_error("04B: cannot open "+path);
        GLuint id=0;
        glGenTextures(1,&id);
        glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
        stbi_image_free(rgba);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D,0);
        return id;
    }
    GLint torch=-1, model=-1, viewLoc=-1, projLoc=-1, mode=-1, fog=-1, fogTint=-1;
    GLint reflectLoc=-1,carsLoc=-1,carLampsLoc=-1;

    // Modelele sunt deja orientate din Blender. Doar translatam, fara
    // rotatie sau scalare. In shader normala ramane in spatiul lumii.
    void put(Model3D& mesh, int pass, float x=0, float y=0, float z=0) {
        const auto m=glm::translate(glm::mat4(1.f),glm::vec3(x,y,z));
        glUniformMatrix4fv(model,1,GL_FALSE,glm::value_ptr(m));
        glUniform1i(mode,pass);
        mesh.Draw(shader);
    }
    void leaves(Model3D& mesh, int pass, const station::Entrance& entrance) {
        for (int side=-1; side<=1; side+=2)
            put(mesh,pass,station::doorX,0.f,entrance.center(side));
    }

public:
    ~Station() {
        if (normals) glDeleteTextures(1,&normals);
        if (roughness) glDeleteTextures(1,&roughness);
        if (shader.shaderProgram) glDeleteProgram(shader.shaderProgram);
    }
    void load(const std::string& dir) {
        shader.loadShader("shaders/basic.vert","shaders/station.frag");
        auto loc=[&](const char* name) {
            const GLint id=glGetUniformLocation(shader.shaderProgram,name);
            if(id<0) throw std::runtime_error(std::string("04B: check station.frag / ")+name);
            return id;
        };
        model=loc("model"); viewLoc=loc("view"); projLoc=loc("projection");
        torch=loc("torchOn");
        mode=loc("surface"); fog=loc("fogDensity"); fogTint=loc("fogColor");
        shader.useShaderProgram();
        glUniform2fv(loc("lamps[0]"),11,glm::value_ptr(station::tubes[0]));
        glUniform1i(loc("normalMap"),4);
        glUniform1i(loc("roughMap"),5);
        glUniform1i(loc("environment"),6);
        reflectLoc=loc("glassReflections");
        carsLoc=loc("reflectedCars[0]");
        carLampsLoc=loc("reflectedLamps[0]");
        glActiveTexture(GL_TEXTURE0);
        normals=dataMap(dir+"normal.jpg");
        roughness=dataMap(dir+"rough.jpg");
        tiles.LoadModel(dir+"floor.obj");
        checkout.LoadModel(dir+"counter.obj");
        parking.LoadModel(dir+"forecourt.obj");
        building.LoadModel(dir+"market.obj");
        signs.LoadModel(dir+"emission.obj");
        windows.LoadModel(dir+"windows.obj");
        frame.LoadModel(dir+"door.obj");
        pane.LoadModel(dir+"door_glass.obj");
        for(int i=0;i<station::Count;++i) {
            items[i].LoadModel(dir+station::names[i]+".obj");
            distant[i].LoadModel(dir+station::names[i]+"_far.obj");
        }
    }
    GLuint program() const { return shader.shaderProgram; }
    void casters(ShadowMaps& maps,const station::Entrance& entrance) {
        using S=ShadowMaps;
        const glm::mat4 identity(1.f);
        maps.add(parking,identity,S::Street|S::Shop|S::Entrance);
        maps.add(tiles,identity,S::Shop);
        maps.add(building,identity,S::Shop|S::Entrance,S::ShopWall);
        maps.add(checkout,identity,S::Shop);
        for(int side:{-1,1})
            maps.add(frame,glm::translate(identity,{station::doorX,0.f,entrance.center(side)}),S::Shop|S::Entrance);
        station::fixtures([&](station::Model id,float x,float z,float,float) {
            maps.add(items[id],glm::translate(identity,{x,station::floorY,z}),S::Shop);
        });
    }
    static void shadows(ShadowMaps& maps) {
        for(int i=0;i<11;++i)
            maps.down(i,{station::tubes[i].x,3.335f,station::tubes[i].y},134.f,4.f,ShadowMaps::Shop|ShadowMaps::Interior);
        // Group the facade spots into three pools over the forecourt.
        for(int i=-1;i<=1;++i)
            maps.down(19+i,{13.88f,3.54f,i*5.6f},134.f,4.f,ShadowMaps::Entrance);
    }
    void drawOpaque(const glm::mat4& view, const glm::mat4& projection,
                    const glm::vec3& fogColor, float density,
                    const station::Entrance& entrance,int level,const RenderView& camera,bool torchOn=false) {
        if (level<station::firstLevel) return;
        shader.useShaderProgram();
        glUniformMatrix4fv(viewLoc,1,GL_FALSE,glm::value_ptr(view));
        glUniformMatrix4fv(projLoc,1,GL_FALSE,glm::value_ptr(projection));
        glUniform3fv(fogTint,1,glm::value_ptr(fogColor));
        glUniform1f(fog,density);
        glUniform1i(torch,torchOn);
        if(camera.visible(parking.bounds())) put(parking,0);
        visible=camera.visible(building.bounds());
        if(!visible) return;
        // Mesh::Draw foloseste unitatea 0 pentru culoare. Datele PBR stau pe 4 si 5.
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D,normals);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D,roughness);
        put(tiles,4);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D,0);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D,0);
        glActiveTexture(GL_TEXTURE0);
        if(camera.visible(checkout.bounds())) put(checkout,3);
        put(building,0);
        leaves(frame,0,entrance);
        // Group identical fixtures by detail level.
        constexpr float thresholds[]={3.f,5.f,8.f,14.f};
        const float threshold=thresholds[camera.quality];
        struct Batch {
            std::array<glm::mat4,std::max(std::size(station::rows),size_t(5))> transforms;
            int count=0;
        };
        Batch groups[station::Count][2];
        station::fixtures([&](station::Model id,float x,float z,float,float) {
            const auto m=glm::translate(glm::mat4(1),{x,station::floorY,z});
            const auto box=items[id].bounds().transformed(m);
            if(!camera.visible(box)) return;
            const bool far=box.distanceSquared(camera.eye)>threshold*threshold;
            auto& batch=groups[id][far];
            batch.transforms[batch.count++]=m;
        });
        glUniform1i(mode,3);
        for(int i=0;i<station::Count;i++) {
            const auto& nearBatch=groups[i][0];
            const auto& farBatch=groups[i][1];
            items[i].drawInstances(shader,nearBatch.transforms.data(),nearBatch.count);
            distant[i].drawInstances(shader,farBatch.transforms.data(),farBatch.count);
        }
        put(signs,1);
    }

    // Geamurile se deseneaza dupa obiectele opace si cer. Depth test ramane activ.
    void drawGlass(const station::Entrance& entrance, int level, float cameraX,
                   GLuint environment,const Traffic& traffic) {
        if(level<station::firstLevel || !visible) return;
        shader.useShaderProgram();
        glUniform1i(reflectLoc,environment!=0);
        if(environment) {
            std::array<glm::vec4,Traffic::count> cars,lights;
            for(int i=0;i<Traffic::count;i++) {
                const auto p=Traffic::pose(traffic.cars[i].s);
                const auto& d=traffic.spec(i);
                cars[i]=glm::vec4(p.pos,p.forward.y,traffic.cars[i].braking?1.f:0.f);
                lights[i]={d.lampReach,d.lampY,-d.tailReach,d.tailY};
            }
            glUniform4fv(carsLoc,Traffic::count,glm::value_ptr(cars[0]));
            glUniform4fv(carLampsLoc,Traffic::count,glm::value_ptr(lights[0]));
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_CUBE_MAP,environment);
            glActiveTexture(GL_TEXTURE0);
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        // Foaia mobila este in exteriorul geamurilor fixe. Intai suprafata indepartata.
        if (cameraX <= station::doorX) {
            put(windows,2);
            leaves(pane,2,entrance);
        } else {
            leaves(pane,2,entrance);
            put(windows,2);
        }
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glBlendFunc(GL_ONE,GL_ZERO);
        glDisable(GL_BLEND);
        if(environment) {
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_CUBE_MAP,0);
            glActiveTexture(GL_TEXTURE0);
        }
    }
};
} // namespace gps

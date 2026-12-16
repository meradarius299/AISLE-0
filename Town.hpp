#pragma once

#include "Model3D.hpp"
#include "TownLayout.hpp"
#include "ShadowMaps.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <string>

namespace gps {

// 03.5 | Decorul exterior. Un singur exemplar din fiecare resursa pe GPU.
class Town {
    Model3D verge, endGround, path, fence, block, tree, shrub;
    Model3D forecourt, bench, barrier, blockLights;
    Model3D houses[3], windows[3], farTree;
    struct Placement {
        Model3D* object;
        glm::mat4 transform;
        Bounds3 bounds;
        float glow;
    };
    std::array<std::vector<Placement>,4> levels;
    static constexpr int barrierRadius=2;
    GLint glassLoc = -1, specularLoc = -1,vegetationLoc=-1;

public:
    // O singura data, dupa ce shaderul de baza a fost compilat.
    void load(GLuint program) {
        glassLoc = glGetUniformLocation(program, "glassPower");
        vegetationLoc=glGetUniformLocation(program,"vegetation");
        specularLoc = glGetUniformLocation(program, "hasSpecular");
        if (glassLoc < 0 || specularLoc < 0)
            throw std::runtime_error("Town: check glassPower and hasSpecular in shaders/basic.frag");

        const std::string dir = "models/town/";
        verge.LoadModel(dir + "verge.obj");
        endGround.LoadModel(dir + "end_ground.obj");
        forecourt.LoadModel(dir + "forecourt.obj");
        bench.LoadModel(dir + "bench.obj");
        barrier.LoadModel(dir + "barrier.obj");
        blockLights.LoadModel(dir + "block_lit.obj");
        path.LoadModel(dir + "path.obj");
        fence.LoadModel(dir + "fence.obj");
        block.LoadModel(dir + "block.obj");
        tree.LoadModel(dir + "tree.obj");
        farTree.LoadModel(dir+"tree_far.obj");
        shrub.LoadModel(dir + "shrub.obj");
        for (int i = 0; i < 3; ++i) {
            const std::string file = dir + "house_" + char('a' + i);
            houses[i].LoadModel(file + ".obj");
            windows[i].LoadModel(file + "_lit.obj");
        }
        for(int level=1;level<=3;++level) {
            visit(level,[&](Model3D& obj,const glm::mat4& m,float glow) {
                levels[level].push_back({&obj,m,obj.bounds().transformed(m),glow});
            });
        }
    }

    void casters(ShadowMaps& maps,int level) {
        for(const auto& item:levels[level])
            if(item.glow<0.f) maps.add(*item.object,item.transform,ShadowMaps::Street,
                item.object==&tree?ShadowMaps::Tree:item.object==&shrub?ShadowMaps::Shrub:ShadowMaps::Opaque);
    }

    void draw(Shader& shader,const glm::mat4& view,GLint modelLoc,
              GLint normalMatrixLoc,int level,const RenderView& camera) {
        shader.useShaderProgram();
        glUniform1i(specularLoc,GL_FALSE);
        std::array<glm::mat4,std::size(layout::trees)> trees,farTrees;
        std::array<glm::mat4,2*std::size(layout::trees)> shrubs;
        std::array<glm::mat4,std::size(layout::plots)*std::size(layout::fenceOffsets)> fences;
        std::array<glm::mat4,std::size(layout::ends)*(2*barrierRadius+1)> barriers;
        int nearCount=0,farCount=0,shrubCount=0,fenceCount=0,barrierCount=0;
        constexpr float treeLod[]={11,17,23,32};
        constexpr float detailRange[]={32,43,56,72};
        const float range=camera.fog?detailRange[camera.quality]:100.f;
        const float transition=treeLod[camera.quality];
        for(const auto& item:levels[level]) {
            auto* obj=item.object;
            bool small=obj==&shrub || obj==&bench || obj==&fence || obj==&barrier;
            if(!camera.visible(item.bounds,small?range:150.f)) continue;
            const auto& m=item.transform;
            if(obj==&tree) {
                if(item.bounds.distanceSquared(camera.eye)>transition*transition) farTrees[farCount++]=m;
                else trees[nearCount++]=m;
            } else if(obj==&shrub) shrubs[shrubCount++]=m;
            else if(obj==&fence) fences[fenceCount++]=m;
            else if(obj==&barrier) barriers[barrierCount++]=m;
            else {
                const glm::mat3 normal(view*m);
                glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(m));
                glUniformMatrix3fv(normalMatrixLoc,1,GL_FALSE,glm::value_ptr(normal));
                glUniform1f(glassLoc,item.glow);
                obj->Draw(shader);
            }
        }
        const glm::mat3 rotation(view);
        glUniformMatrix3fv(normalMatrixLoc,1,GL_FALSE,glm::value_ptr(rotation));
        glUniform1f(glassLoc,-1.f);
        fence.drawInstances(shader,fences.data(),fenceCount);
        barrier.drawInstances(shader,barriers.data(),barrierCount);
        glDisable(GL_CULL_FACE);
        glUniform1i(vegetationLoc,1);
        tree.drawInstances(shader,trees.data(),nearCount);
        farTree.drawInstances(shader,farTrees.data(),farCount);
        glUniform1i(vegetationLoc,2);
        shrub.drawInstances(shader,shrubs.data(),shrubCount);
        glUniform1i(vegetationLoc,0);
        glEnable(GL_CULL_FACE);
        glUniform1i(specularLoc,GL_TRUE);
    }
private:
    template<class Submit> void visit(int level,Submit submit) {
        if(level<=0) return;
        // T * R * S. In modelul local fata casei este orientata spre -Z.
        auto place = [&](Model3D& obj, float x, float y, float z, float degrees,
                         float scale = 1.0f, float glow = -1.0f) {
            glm::mat4 m = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
            m = glm::rotate(m, glm::radians(degrees), glm::vec3(0, 1, 0));
            m = glm::scale(m, glm::vec3(scale));
            submit(obj,m,glow);
        };
        // Strada ta are limitele X = +/-6, Z = +/-42. La zebra solul coboara.
        for (float angle : {0.0f, 180.0f}) {
            place(verge, 0, 0, 0, angle);
            place(endGround, 0, 0, 0, angle);
        }

        place(forecourt, 0, 0, 0, 0);

        if (level >= 2) {
            // Partea dreapta in dreptul zebrei ramane libera pentru benzinarie.
            // side = +1 dreapta, -1 stanga, privind spre -Z.
            for (const auto& p : layout::plots) {
                place(houses[p.type], p.x(), layout::grassY, p.z, p.yaw());
                place(windows[p.type], p.x(), layout::grassY, p.z, p.yaw(), 1.f, p.light);
                place(path, layout::pathX * p.side, layout::pathY, p.doorZ(), p.yaw());
                for (float dz : layout::fenceOffsets)
                    place(fence, layout::fenceX * p.side, layout::grassY, p.doorZ()+dz, p.yaw());
            }
            for (const auto& b : layout::blocks) {
                place(block, b.x, b.y, b.z, b.yaw, b.scale);
                place(blockLights, b.x, b.y, b.z, b.yaw, b.scale, b.light);
            }
            for (float z : layout::benches)
                place(bench, layout::benchX, layout::plazaY, z, 90, layout::benchScale);
            for (float end : layout::ends) {
                for (int i = -barrierRadius; i <= barrierRadius; ++i)
                    place(barrier, layout::barrierSpacing * i, 0, end, 0);
            }
        }

        if (level >= 3) {
            for (const auto& p : layout::trees) {
                place(tree, p.x, layout::grassY, p.z, p.angle, p.scale);
                place(shrub, p.x * .87f, layout::grassY, p.z - .95f, p.angle, .60f);
                place(shrub, p.x * .92f, layout::grassY, p.z + .85f, p.angle + 100, .78f);
            }

        }

    }
};
} // namespace gps

#pragma once
#include "Weather.hpp"
#include "TownLayout.hpp"
#include "Shader.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <stdexcept>

namespace gps {
class WeatherRenderer {
    struct Pass {
        Shader shader;
        GLint view,projection,eye,climate;
        GLint location(const char* name) const {
            auto id=glGetUniformLocation(shader.shaderProgram,name);
            if(id<0) throw std::runtime_error(std::string("Weather uniform missing: ")+name);
            return id;
        }
        void load(const std::string& path) {
            shader.loadShader(path+".vert",path+".frag");
            view=location("view"); projection=location("projection");
            eye=location("eye"); climate=location("climate");
        }
        void bind(const glm::mat4& v,const glm::mat4& p,const WeatherState& sky) {
            shader.useShaderProgram();
            glUniformMatrix4fv(view,1,GL_FALSE,glm::value_ptr(v));
            glUniformMatrix4fv(projection,1,GL_FALSE,glm::value_ptr(p));
            const glm::vec3 pos(glm::inverse(v)[3]);
            glUniform3fv(eye,1,glm::value_ptr(pos));
            glUniform4fv(climate,1,glm::value_ptr(sky.sky));
        }
    } grass,rain;
    GLuint vao=0,roots=0,drops=0;
    GLsizei count=0;
    GLint seconds,store,wind,fog,density;
public:
    WeatherRenderer()=default;
    WeatherRenderer(const WeatherRenderer&)=delete;
    WeatherRenderer& operator=(const WeatherRenderer&)=delete;
    ~WeatherRenderer() {
        glDeleteVertexArrays(1,&vao);
        glDeleteVertexArrays(1,&drops);
        glDeleteBuffers(1,&roots);
        for(auto id:{rain.shader.shaderProgram,grass.shader.shaderProgram})
            if(id) glDeleteProgram(id);
    }
    GLuint grassProgram() const { return grass.shader.shaderProgram; }

    void load() {
        rain.load("shaders/rain");
        grass.load("shaders/grass");
        store=rain.location("store"); seconds=rain.location("seconds");
        wind=grass.location("wind"); fog=grass.location("fogColor"); density=grass.location("fogDensity");
        glGenVertexArrays(1,&drops);

        // Static blade roots keep the grass off driveways and the lowered crossing.
        std::minstd_rand rng(735);
        std::uniform_real_distribution<float> random(0,1);
        std::vector<glm::vec4> blades;
        for(int i=0;i<42000;i++) {
            float x=(i%2?1.f:-1.f)*(6.02f+4.9f*random(rng)),z=83.8f*random(rng)-41.9f;
            if((x>6 && std::abs(z)<9.64f) || (x<0 && std::abs(z)<2.57f)) continue;
            bool path=false;
            for(const auto& plot:layout::plots)
                if(x*plot.side>6.f && std::abs(z-plot.doorZ())<.79f) path=true;
            if(!path) blades.emplace_back(x,z,random(rng)*6.283185f,.095f+random(rng)*.21f);
        }
        count=GLsizei(blades.size());
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
        glGenBuffers(1,&roots);
        glBindBuffer(GL_ARRAY_BUFFER,roots);
        glBufferData(GL_ARRAY_BUFFER,blades.size()*sizeof(glm::vec4),blades.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,sizeof(glm::vec4),nullptr);
        glEnableVertexAttribArray(0);
        // Share a root across three independently oriented blades.
        glVertexAttribDivisor(0,3);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glBindVertexArray(0);
    }
    void drawGrass(const glm::mat4& view,const glm::mat4& projection,const WeatherState& sky,int quality) {
        grass.bind(view,projection,sky);
        glUniform2fv(wind,1,glm::value_ptr(sky.wind));
        glUniform3fv(fog,1,glm::value_ptr(sky.fog));
        glUniform1f(density,sky.density);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,6,3*(count*(quality+2)/5));
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
    }
    void drawRain(const glm::mat4& view,const glm::mat4& projection,const WeatherState& sky,
                  int quality,bool hasStore) {
        if(sky.sky.z<=0.f) return;
        rain.bind(view,projection,sky);
        glUniform1i(store,hasStore);
        glUniform1f(seconds,sky.time);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(drops);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,GLsizei((7400+quality*2100)*sky.sky.z));
        glBindVertexArray(0);
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glBlendFunc(GL_ONE,GL_ZERO);
        glDisable(GL_BLEND);
    }
};
}

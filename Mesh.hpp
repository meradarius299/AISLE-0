#ifndef Mesh_hpp
#define Mesh_hpp

#if defined (__APPLE__)
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl3.h>
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <glm/glm.hpp>

#include "Shader.hpp"
#include "RenderView.hpp"

#include <string>
#include <vector>


namespace gps {

    struct Vertex {

        glm::vec3 Position;
        glm::vec3 Normal;
        glm::vec2 TexCoords;
    };

    struct Texture {

        GLuint id;
        //ambientTexture, diffuseTexture, specularTexture
        std::string type;
        std::string path;
    };

    struct Material {

        glm::vec3 ambient;
        glm::vec3 diffuse;
        glm::vec3 specular;
    };

    struct Buffers {
        GLuint VAO;
        GLuint VBO;
        GLuint EBO;
    };

    class Mesh {

    public:
        Mesh(const std::vector<Vertex>& vertices,const std::vector<GLuint>& indices,
             const std::vector<Texture>& textures);
        Bounds3 bounds;

	    Buffers getBuffers();

        void draw(GLsizei instances=1,bool depthOnly=false) const;

    private:
        /*  Render data  */
        Buffers buffers;

        GLsizei indexCount;
        GLenum indexType;
        GLuint diffuse=0,specular=0;

    };

}
#endif /* Mesh_hpp */

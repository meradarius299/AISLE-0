#ifndef Model3D_hpp
#define Model3D_hpp

#include "Mesh.hpp"

#include "tiny_obj_loader.h"
#include "stb_image.h"

#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace gps {

    class Model3D {

    public:
        Model3D() = default;
        Model3D(const Model3D&) = delete;
        Model3D& operator=(const Model3D&) = delete;
        ~Model3D();

		void LoadModel(std::string fileName);

		void LoadModel(std::string fileName, std::string basePath);

        struct Prepared;
        using Pending=std::shared_ptr<Prepared>;
        static Pending prepare(const std::string& path);
        bool upload(Prepared& model,bool incremental);
        void Draw(gps::Shader shaderProgram);
        void drawDepth();
        void drawInstances(Shader shader,const glm::mat4* transforms,int count);
        void drawVisible(Shader shader,const Frustum& frustum);
        void release();
        Bounds3 bounds() const { return {(boundsMax+boundsMin)*.5f,(boundsMax-boundsMin)*.5f}; }
        static void setTextureFiltering(int anisotropy);
        glm::vec3 boundsMin{1e9f},boundsMax{-1e9f};

    private:
		// Component meshes - group of objects
        std::vector<gps::Mesh> meshes;
		// Associated textures
        std::vector<gps::Texture> loadedTextures;

        static Pending readOBJ(const std::string& path,const std::string& basePath,bool preload);
        GLuint pendingTexture=0;
        int uploadedRows=0;
        Texture loadTexture(Texture texture,Prepared& model,bool incremental);
    };
}

#endif /* Model3D_hpp */

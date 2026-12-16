#include "Model3D.hpp"
#include <stdexcept>
#include <cstring>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <unordered_map>
#include <fstream>
#include <cstdint>

namespace gps {
    namespace {
        // All models share one OpenGL context and one copy of each texture atlas.
        struct SharedImage { GLuint id; size_t users; };
        std::unordered_map<std::string,SharedImage> images;
        float filtering=1.f;

        // OBJ exporters often duplicate every corner of a triangle. Compare the
        // full attribute tuple to retain hard normals and UV seams.
        void indexVertices(std::vector<Vertex>& vertices,std::vector<GLuint>& indices) {
            static_assert(sizeof(Vertex)==8*sizeof(float));
            size_t capacity=8;
            while(capacity<vertices.size()*2) capacity*=2;
            std::vector<GLuint> slots(capacity,0);
            indices.reserve(vertices.size());
            GLuint unique=0;
            for(const auto& v:vertices) {
                unsigned words[8];
                std::memcpy(words,&v,sizeof(v));
                unsigned hash=2166136261u;
                for(unsigned bits:words) hash=(hash^bits)*16777619u;
                size_t slot=(hash^(hash>>16))&(capacity-1);
                while(slots[slot] && std::memcmp(&vertices[slots[slot]-1],&v,sizeof(v)))
                    slot=(slot+1)&(capacity-1);
                if(!slots[slot]) {
                    vertices[unique]=v;
                    slots[slot]=++unique;
                }
                indices.push_back(slots[slot]-1);
            }
            vertices.resize(unique);
        }
    }


    namespace {
        struct Image {
            int width,height,channels;
            std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels{nullptr,stbi_image_free};

            explicit Image(const std::string& path) {
                pixels.reset(stbi_load(path.c_str(),&width,&height,&channels,4));
                if(!pixels) throw std::runtime_error("Cannot read texture "+path);
                const size_t stride=size_t(width)*4;
                std::vector<unsigned char> row(stride);
                for(int y=0;y<height/2;++y) {
                    auto* top=pixels.get()+y*stride;
                    auto* bottom=pixels.get()+(height-1-y)*stride;
                    std::memcpy(row.data(),top,stride);
                    std::memcpy(top,bottom,stride);
                    std::memcpy(bottom,row.data(),stride);
                }
            }
            GLuint upload(bool allowCompression,bool incremental,GLuint& id,int& row) const;
        };
        std::string directoryOf(const std::string& path) {
            return path.substr(0,path.find_last_of("/\\")+1);
        }
    }

    // Only the render thread touches the GL context and shared texture cache.
    struct Model3D::Prepared {
        struct Shape {
            std::vector<Vertex> vertices;
            std::vector<GLuint> indices;
            std::vector<Texture> textures;
        };
        std::vector<Shape> shapes;
        std::unordered_map<std::string,Image> decoded;
        size_t next=0;
        bool streamed=false;
        glm::vec3 lo{1e9f},hi{-1e9f};
    };

    Model3D::Pending Model3D::prepare(const std::string& path) {
        if(path.size()<4 || path.substr(path.size()-4)!=".bin")
            return readOBJ(path,directoryOf(path),true);
        // A0F1 stores material batches as little-endian IDs, vertex counts
        // and triangle corners in the same position/normal/UV layout as Mesh.
        std::ifstream file(path,std::ios::binary);
        auto read=[&](void* data,size_t bytes) {
            if(!file.read(static_cast<char*>(data),bytes))
                throw std::runtime_error("Cannot load floor "+path);
        };
        char magic[4];
        uint32_t count;
        read(magic,4);
        read(&count,4);
        if(std::memcmp(magic,"A0F1",4) || count>1024)
            throw std::runtime_error("Invalid floor header "+path);
        auto result=std::make_shared<Prepared>();
        result->streamed=true;
        for(uint32_t i=0;i<count;++i) {
            uint32_t material,size;
            read(&material,4);
            read(&size,4);
            if(!size || size%3 || size>6000000)
                throw std::runtime_error("Invalid floor mesh "+path);
            auto& shape=result->shapes.emplace_back();
            shape.vertices.resize(size);
            read(shape.vertices.data(),size*sizeof(Vertex));
            indexVertices(shape.vertices,shape.indices);
            for(const auto& v:shape.vertices) {
                result->lo=glm::min(result->lo,v.Position);
                result->hi=glm::max(result->hi,v.Position);
            }
            const auto texture=directoryOf(path)+std::to_string(material)+".jpg";
            shape.textures.push_back({0,"diffuseTexture",texture});
            result->decoded.try_emplace(texture,texture);
        }
        return result;
    }

    void Model3D::LoadModel(std::string fileName) {
        LoadModel(fileName,directoryOf(fileName));
    }

    void Model3D::LoadModel(std::string fileName,std::string basePath) {
        upload(*readOBJ(fileName,basePath,false),false);
    }

    bool Model3D::upload(Prepared& model,bool incremental) {
        boundsMin=glm::min(boundsMin,model.lo);
        boundsMax=glm::max(boundsMax,model.hi);
        while(model.next<model.shapes.size()) {
            auto& shape=model.shapes[model.next];
            for(auto& texture:shape.textures) {
                if(!texture.id) texture=loadTexture(texture,model,incremental);
                if(!texture.id) return false;
            }
            ++model.next;
            meshes.emplace_back(shape.vertices,shape.indices,shape.textures);
            if(incremental) break;
        }
        return model.next==model.shapes.size();
    }

    void Model3D::Draw(Shader shader) {
        shader.useShaderProgram();
        for(const auto& mesh:meshes) mesh.draw();
        glBindVertexArray(0);
    }

    // Only for models exported in world coordinates with an identity transform.
    void Model3D::drawVisible(Shader shader,const Frustum& frustum) {
        shader.useShaderProgram();
        for(const auto& mesh:meshes)
            if(frustum.intersects(mesh.bounds)) mesh.draw();
        glBindVertexArray(0);
    }

    void Model3D::drawInstances(Shader shader,const glm::mat4* transforms,int count) {
        if(count==0) return;
        shader.useShaderProgram();
        glUniform1i(shader.instanced,GL_TRUE);
        for(int start=0;start<count;start+=32) {
            const int batch=std::min(count-start,32);
            glUniformMatrix4fv(shader.instanceMatrices,batch,GL_FALSE,glm::value_ptr(transforms[start]));
            for(const auto& mesh:meshes) mesh.draw(batch);
        }
        glUniform1i(shader.instanced,GL_FALSE);
        glBindVertexArray(0);
    }

    void Model3D::drawDepth() {
        for(const auto& mesh:meshes) mesh.draw(1,true);
    }

    // Does the parsing of the .obj file and fills in the data structure
    Model3D::Pending Model3D::readOBJ(const std::string& fileName,const std::string& basePath,bool preload) {
        auto result=std::make_shared<Prepared>();
        result->streamed=preload;

        std::cout << "Loading : " << fileName << std::endl;
        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;
        int materialId;

        std::string err;
        bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &err, fileName.c_str(), basePath.c_str(), GL_TRUE);

        if (!err.empty()) {

            // `err` may contain warning message.
            std::cerr << err << std::endl;
        }

        if (!ret) {

            throw std::runtime_error("Cannot read model " + fileName);
        }

        std::cout << "# of shapes    : " << shapes.size() << std::endl;
        std::cout << "# of materials : " << materials.size() << std::endl;

        // Loop over shapes
        for (size_t s = 0; s < shapes.size(); s++) {

            std::vector<gps::Vertex> vertices;
            vertices.reserve(shapes[s].mesh.indices.size());
            std::vector<GLuint> indices;
            std::vector<gps::Texture> textures;

            // Loop over faces(polygon)
            size_t index_offset = 0;
            for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {

                int fv = shapes[s].mesh.num_face_vertices[f];
                if (fv != 3 || index_offset + 3 > shapes[s].mesh.indices.size())
                    throw std::runtime_error("Expected a triangle in " + fileName);
                bool missingNormal = false;

                //gps::Texture currentTexture = LoadTexture("index1.png", "ambientTexture");
                //textures.push_back(currentTexture);

                // Loop over vertices in the face.
                for (size_t v = 0; v < fv; v++) {

                    // access to vertex
                    tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];

                    if (idx.vertex_index < 0 || size_t(idx.vertex_index) >= attrib.vertices.size() / 3)
                        throw std::runtime_error("Invalid index in " + fileName);
                    const size_t j = 3u * idx.vertex_index;
                    glm::vec3 vertexPosition(attrib.vertices[j],attrib.vertices[j+1],attrib.vertices[j+2]);
                    glm::vec3 vertexNormal(0,1,0);
                    if (idx.normal_index >= 0 && size_t(idx.normal_index) < attrib.normals.size()/3) {
                        const size_t q = 3u * idx.normal_index;
                        vertexNormal = glm::vec3(attrib.normals[q],attrib.normals[q+1],attrib.normals[q+2]);
                    } else missingNormal = true;
                    float tx = 0, ty = 0;
                    if (idx.texcoord_index >= 0 && size_t(idx.texcoord_index) < attrib.texcoords.size()/2) {
                        tx = attrib.texcoords[2u * idx.texcoord_index];
                        ty = attrib.texcoords[2u * idx.texcoord_index + 1];
                    }
                    glm::vec2 vertexTexCoords(tx, ty);

                    gps::Vertex currentVertex;
                    currentVertex.Position = vertexPosition;
                    currentVertex.Normal = vertexNormal;
                    currentVertex.TexCoords = vertexTexCoords;

                    vertices.push_back(currentVertex);
                    result->lo=glm::min(result->lo,vertexPosition);
                    result->hi=glm::max(result->hi,vertexPosition);


                }

                if (missingNormal) {
                    auto& a = vertices[index_offset];
                    auto& b = vertices[index_offset+1];
                    auto& c = vertices[index_offset+2];
                    glm::vec3 n = glm::cross(b.Position-a.Position, c.Position-a.Position);
                    if (glm::length(n) > 1e-8f) a.Normal = b.Normal = c.Normal = glm::normalize(n);
                }
                index_offset += fv;
            }

            // get material id
            // Only try to read materials if the .mtl file is present
            size_t a = shapes[s].mesh.material_ids.size();

            if (a > 0 && materials.size()>0) {

                materialId = shapes[s].mesh.material_ids[0];
                if (materialId >= 0 && size_t(materialId) < materials.size()) {

                    const auto& material=materials[materialId];
                    auto attach=[&](const std::string& name,const char* type) {
                        if(name.empty()) return;
                        const auto path=basePath+name;
                        textures.push_back({0,type,path});
                        if(preload) result->decoded.try_emplace(path,path);
                    };
                    attach(material.diffuse_texname,"diffuseTexture");
                    attach(material.specular_texname,"specularTexture");
                }
            }

            if(!vertices.empty()) {
                indexVertices(vertices,indices);
                result->shapes.push_back({std::move(vertices),std::move(indices),std::move(textures)});
            }
        }
        return result;
    }

    void Model3D::setTextureFiltering(int anisotropy) {
        if(!GLEW_EXT_texture_filter_anisotropic) return;
        GLfloat maximum=1.f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT,&maximum);
        filtering=std::min(maximum,float(anisotropy));
        glActiveTexture(GL_TEXTURE0);
        for(const auto& item:images) {
            glBindTexture(GL_TEXTURE_2D,item.second.id);
            glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,filtering);
        }
        glBindTexture(GL_TEXTURE_2D,0);
    }

    // Each model holds one reference per unique texture path.
    Texture Model3D::loadTexture(Texture texture,Prepared& model,bool incremental) {
        const auto& path=texture.path;
        for(const auto& old:loadedTextures) {
            if(old.path==path) {
                texture.id=old.id;
                return texture;
            }
        }
        auto it=images.find(path);
        if(it==images.end()) {
            auto data=model.decoded.try_emplace(path,path).first;
            const GLuint id=data->second.upload(!model.streamed,incremental,pendingTexture,uploadedRows);
            if(!id) return texture;
            pendingTexture=0;
            uploadedRows=0;
            it=images.emplace(path,SharedImage{id,0}).first;
        }
        model.decoded.erase(path);
        ++it->second.users;
        texture.id=it->second.id;
        loadedTextures.push_back(texture);
        return texture;
    }

    GLuint Image::upload(bool allowCompression,bool incremental,GLuint& textureID,int& row) const {
        glActiveTexture(GL_TEXTURE0);
        if(!textureID) glGenTextures(1,&textureID);
        glBindTexture(GL_TEXTURE_2D,textureID);
        // Upload no more than 4 MiB of a large atlas per elevator frame.
        // On arrival, finish an in-progress transfer before exposing the room.
        constexpr int budget=1024*1024;
        if(row || (incremental && size_t(width)*height>budget)) {
            if(!row) glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8_ALPHA8,width,height,0,
                                  GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            int rows=height-row;
            if(incremental) rows=std::min(rows,std::max(1,budget/width));
            glTexSubImage2D(GL_TEXTURE_2D,0,0,row,width,rows,GL_RGBA,GL_UNSIGNED_BYTE,
                            pixels.get()+size_t(row)*width*4);
            row+=rows;
            if(row<height) {
                glBindTexture(GL_TEXTURE_2D,0);
                return 0;
            }
        } else {
            // Keep driver-side BC1 compression out of gameplay.
            const bool compress=allowCompression && GLEW_EXT_texture_compression_s3tc &&
                                channels==3 && size_t(width)*height>=2048*2048;
            glTexImage2D(GL_TEXTURE_2D,0,compress?GL_COMPRESSED_SRGB_S3TC_DXT1_EXT:GL_SRGB8_ALPHA8,
                         width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.get());
        }
        glGenerateMipmap(GL_TEXTURE_2D);
        if(filtering>1.f) glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_ANISOTROPY_EXT,filtering);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);

        return textureID;
    }

    Model3D::~Model3D() { release(); }

    void Model3D::release() {
        if(pendingTexture) glDeleteTextures(1,&pendingTexture);
        pendingTexture=0;
        uploadedRows=0;

        for (const auto& texture : loadedTextures) {
            auto it = images.find(texture.path);
            if (it != images.end() && --it->second.users == 0) {
                glDeleteTextures(1,&it->second.id);
                images.erase(it);
            }
        }

        for (size_t i = 0; i < meshes.size(); i++) {

            GLuint VBO = meshes.at(i).getBuffers().VBO;
            GLuint EBO = meshes.at(i).getBuffers().EBO;
            GLuint VAO = meshes.at(i).getBuffers().VAO;
            glDeleteBuffers(1, &VBO);
            glDeleteBuffers(1, &EBO);
            glDeleteVertexArrays(1, &VAO);
        }
        meshes.clear();
        loadedTextures.clear();
        boundsMin=glm::vec3(1e9f);
        boundsMax=glm::vec3(-1e9f);
    }
}

#include "Mesh.hpp"
namespace gps {

    Buffers Mesh::getBuffers() { return buffers; }

    void Mesh::draw(GLsizei instances,bool depthOnly) const {
        if(!depthOnly) {
            if(specular) {
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D,specular);
            }
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,diffuse);
        }
        glBindVertexArray(buffers.VAO);
        if(instances==1) glDrawElements(GL_TRIANGLES,indexCount,indexType,nullptr);
        else glDrawElementsInstanced(GL_TRIANGLES,indexCount,indexType,nullptr,instances);
    }

    Mesh::Mesh(const std::vector<Vertex>& vertices,const std::vector<GLuint>& indices,
               const std::vector<Texture>& textures) : indexCount(GLsizei(indices.size())) {
        for(const auto& t:textures) {
            if(t.type=="diffuseTexture") diffuse=t.id;
            if(t.type=="specularTexture") specular=t.id;
        }
        auto lo=vertices.front().Position,hi=lo;
        for(const auto& vertex:vertices) {
            lo=glm::min(lo,vertex.Position);
            hi=glm::max(hi,vertex.Position);
        }
        bounds={(lo+hi)*.5f,(hi-lo)*.5f};

		// Create buffers/arrays
		glGenVertexArrays(1, &this->buffers.VAO);
		glGenBuffers(1, &this->buffers.VBO);
		glGenBuffers(1, &this->buffers.EBO);

		glBindVertexArray(this->buffers.VAO);
		// Load data into vertex buffers
		glBindBuffer(GL_ARRAY_BUFFER, this->buffers.VBO);
		glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->buffers.EBO);
        if(vertices.size()<=65536) {
            const std::vector<GLushort> compact(indices.begin(),indices.end());
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,compact.size()*sizeof(GLushort),compact.data(),GL_STATIC_DRAW);
            indexType=GL_UNSIGNED_SHORT;
        } else {
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(GLuint),indices.data(),GL_STATIC_DRAW);
            indexType=GL_UNSIGNED_INT;
        }

		// Set the vertex attribute pointers
		// Vertex Positions
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)0);
		// Vertex Normals
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, Normal));
		// Vertex Texture Coords
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, TexCoords));

		glBindVertexArray(0);
	}
}

//
//  Shader.cpp
//  Lab3
//
//  Created by CGIS on 05/10/2016.
//  Copyright © 2016 CGIS. All rights reserved.
//

#include "Shader.hpp"

namespace gps {
    std::string Shader::readShaderFile(std::string fileName) {

        std::ifstream shaderFile;
        std::string shaderString;
        
        //open shader file
        shaderFile.open(fileName);
        
        std::stringstream shaderStringStream;
        
        //read shader content into stream
        shaderStringStream << shaderFile.rdbuf();
        
        //close shader file
        shaderFile.close();
        
        //convert stream into GLchar array
        shaderString = shaderStringStream.str();
        // GLSL 4.10 has no standard file include mechanism.
        for(const std::string include:{"shadows.glsl","wind.glsl","sceneView.glsl"}) {
            const auto directive="#include \""+include+"\"";
            const auto pos=shaderString.find(directive);
            if(pos!=std::string::npos) {
                const auto directory=fileName.substr(0,fileName.find_last_of("/\\")+1);
                shaderString.replace(pos,directive.size(),readShaderFile(directory+include));
            }
        }
        return shaderString;
    }
    
    void Shader::shaderCompileLog(GLuint shaderId) {

        GLint success;
        GLchar infoLog[512];
        
        //check compilation info
        glGetShaderiv(shaderId, GL_COMPILE_STATUS, &success);

        if(!success) {

            glGetShaderInfoLog(shaderId, 512, NULL, infoLog);
            std::cout << "Shader compilation error\n" << infoLog << std::endl;
        }
    }
    
    void Shader::shaderLinkLog(GLuint shaderProgramId) {

        GLint success;
        GLchar infoLog[512];
        
        //check linking info
        glGetProgramiv(shaderProgramId, GL_LINK_STATUS, &success);
        if(!success) {
            glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
            std::cout << "Shader linking error\n" << infoLog << std::endl;
        }
    }
    
    void Shader::loadShader(std::string vertexShaderFileName, std::string fragmentShaderFileName) {

        //read, parse and compile the vertex shader
        std::string v = readShaderFile(vertexShaderFileName);
        const GLchar* vertexShaderString = v.c_str();
        GLuint vertexShader;
        vertexShader = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertexShader, 1, &vertexShaderString, NULL);
        glCompileShader(vertexShader);
        //check compilation status
        shaderCompileLog(vertexShader);
        
        //read, parse and compile the vertex shader
        std::string f = readShaderFile(fragmentShaderFileName);
        const GLchar* fragmentShaderString = f.c_str();
        GLuint fragmentShader;
        fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragmentShader, 1, &fragmentShaderString, NULL);
        glCompileShader(fragmentShader);
        //check compilation status
        shaderCompileLog(fragmentShader);
        
        //attach and link the shader programs
        this->shaderProgram = glCreateProgram();
        glAttachShader(this->shaderProgram, vertexShader);
        glAttachShader(this->shaderProgram, fragmentShader);
        glLinkProgram(this->shaderProgram);
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
        //check linking info
        shaderLinkLog(this->shaderProgram);
        instanceMatrices=glGetUniformLocation(shaderProgram,"instances[0]");
        instanced=glGetUniformLocation(shaderProgram,"instanced");
        GLint spec=glGetUniformLocation(shaderProgram,"specularTexture");
        if(spec>=0) glProgramUniform1i(shaderProgram,spec,1);
        // Samplers of different types cannot share a unit, even with shadows off.
        GLint depth=glGetUniformLocation(shaderProgram,"shadowMaps");
        if(depth>=0) glProgramUniform1i(shaderProgram,depth,7);
        GLint body=glGetUniformLocation(shaderProgram,"playerMaps");
        if(body>=0) glProgramUniform1i(shaderProgram,body,8);
    }
    
    void Shader::useShaderProgram() {

        glUseProgram(this->shaderProgram);
    }

}

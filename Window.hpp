#ifndef WINDOW_H
#define WINDOW_H

#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <stdexcept>
#include <iostream>
#include "GameSettings.hpp"

struct WindowDimensions {
    int width;
    int height;
};

namespace gps {

    class Window {

    public:
        using Resolution=std::pair<int,int>;
        void create(const char *title, GameSettings& settings);
        void applyDisplay(GameSettings& settings);
        std::vector<Resolution> modes[2];
        Resolution preferred[2];
        void Delete();

        GLFWwindow* getWindow();
        WindowDimensions getWindowDimensions();
        void setWindowDimensions(WindowDimensions dimensions);

    private:
        WindowDimensions dimensions;
        GLFWwindow *window;
    };
}

#endif //WINDOW_H

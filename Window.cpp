#include "Window.hpp"

namespace gps {

    void Window::applyDisplay(GameSettings& settings) {
        int x=0,y=0;
        auto* monitor=glfwGetPrimaryMonitor();
        if(!settings.fullscreen) {
            int width,height;
            glfwGetMonitorWorkarea(monitor,&x,&y,&width,&height);
            x+=(width-settings.width)/2;
            y+=std::max(32,(height-settings.height)/2);
        }
        glfwSetWindowMonitor(window,settings.fullscreen?monitor:nullptr,x,y,
                             settings.width,settings.height,GLFW_DONT_CARE);
        settings.fullscreen=glfwGetWindowMonitor(window)!=nullptr;
        glfwGetWindowSize(window,&settings.width,&settings.height);
        glfwSwapInterval(settings.vsync?1:0);
    }

    void Window::create(const char *title,GameSettings& settings) {
        if (!glfwInit()) {
            throw std::runtime_error("Could not start GLFW3!");
        }

        //window hints
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        // Match the desktop mode so entering fullscreen keeps the current refresh rate.
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (!mode) {
            glfwTerminate();
            throw std::runtime_error("Cannot read the primary monitor's video mode.");
        }
        int count=0,x,y,ww,wh;
        const auto* available=glfwGetVideoModes(monitor,&count);
        for(int i=0;i<count;i++) {
            const auto& m=available[i];
            if(m.width>=800 && m.height>=600) modes[1].emplace_back(m.width,m.height);
        }
        glfwGetMonitorWorkarea(monitor,&x,&y,&ww,&wh);
        preferred[1]={mode->width,mode->height};
        preferred[0]={std::min(1280,ww-32),std::min(720,wh-64)};
        for(const auto& r:modes[1])
            if(r.first<=ww-32 && r.second<=wh-64) modes[0].push_back(r);
        for(int width:{800,960,1024,1152,1280,1366,1440,1600,1920,2560}) {
            if(width<=ww-32 && width*9/16<=wh-64) modes[0].emplace_back(width,width*9/16);
        }
        for(int i=0;i<2;++i) {
            auto& list=modes[i];
            list.push_back(preferred[i]);
            std::sort(list.begin(),list.end());
            list.erase(std::unique(list.begin(),list.end()),list.end());
        }
        const auto& list=modes[settings.fullscreen];
        if(!std::binary_search(list.begin(),list.end(),Resolution{settings.width,settings.height})) {
            settings.width=preferred[settings.fullscreen].first;
            settings.height=preferred[settings.fullscreen].second;
        }
        glfwWindowHint(GLFW_RED_BITS, mode->redBits);
        glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
        glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
        glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);

        //for sRBG framebuffer
        glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);

        //for antialising
        glfwWindowHint(GLFW_SAMPLES, 4);

        window = glfwCreateWindow(settings.width,settings.height,title,settings.fullscreen?monitor:nullptr,nullptr);
        if (!this->window) {
            glfwTerminate();
            throw std::runtime_error("Could not create the GLFW window!");
        }

        glfwMakeContextCurrent(window);

        glfwSwapInterval(settings.vsync?1:0);

#ifndef __APPLE__
        // Load OpenGL functions after activating the GLFW context.
        glewExperimental = GL_TRUE;
        const GLenum status = glewInit();

        if (status != GLEW_OK) {
            std::cerr << "GLEW: " << glewGetErrorString(status) << std::endl;
            Delete();
            throw std::runtime_error("GLEW initialization failed.");
        }

        if (glCreateShader == nullptr || glCreateProgram == nullptr) {
            Delete();
            throw std::runtime_error("Required shader functions are unavailable.");
        }

        std::cout << "[OK] GLEW initialized" << std::endl;
#endif

        // get version info
        const GLubyte* renderer = glGetString(GL_RENDERER); // get renderer string
        const GLubyte* version = glGetString(GL_VERSION); // version as a string
        std::cout << "Renderer: " << renderer << std::endl;
        std::cout << "OpenGL version: " << version << std::endl;

        //for RETINA display
        glfwGetFramebufferSize(window, &this->dimensions.width, &this->dimensions.height);
    }

    void Window::Delete() {
        if (window)
            glfwDestroyWindow(window);
        //close GL context and any other GLFW resources
        glfwTerminate();
    }

    GLFWwindow* Window::getWindow() {
        return this->window;
    }

    WindowDimensions Window::getWindowDimensions() {
        return this->dimensions;
    }

    void Window::setWindowDimensions(WindowDimensions dimensions) {
        this->dimensions = dimensions;
    }
}

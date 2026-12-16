#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp> //core glm functionality
#include <glm/gtc/matrix_transform.hpp> //glm extension for generating common transformation matrices
#include <glm/gtc/matrix_inverse.hpp> //glm extension for computing inverse matrices
#include <glm/gtc/type_ptr.hpp> //glm extension for accessing the internal data structure of glm types

#include "Window.hpp"
#include "Shader.hpp"
#include "ShadowMaps.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"
#include "Player.hpp"
#include "SkyBox.hpp"
#include "StreetLights.hpp"
#include "Town.hpp"
#include "TownCollision.hpp"
#include "Traffic.hpp"
#include "TrafficRenderer.hpp"
// 04B [1/5] The store renderer uses the same layout as the collision system.
// StationLayout.hpp defines the sliding doors and their tracks.
// Load the actual meshes after the OpenGL context is ready.
#include "Station.hpp"
// 05 [1/8] The renderer shares the same rules as the gameplay tests.
#include "Shift.hpp"
#include "Immersion.hpp"
#include "CameraZoom.hpp"
#include "PostProcess.hpp"
#include "WeatherRenderer.hpp"
#include "SceneView.hpp"
#include "CinematicTour.hpp"
#include "ShiftRenderer.hpp"
#include "BelowRenderer.hpp" // 06 [1]
#include "PhoneAudio.hpp"
#include "Checkpoint07.hpp" // 07 [1]

#include <cmath>
#include <filesystem>
#include <stdexcept>
#include <cstdlib>
#include "FrameLimiter.hpp"
#ifdef AISLE_WINDOWS_RELEASE
#include <shlobj.h>
#endif
#include <chrono>


#include <string>
#include <iostream>

// window
gps::Window myWindow;

// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;

// shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

// Both a new shift and manual loading start on the lowered sidewalk opposite the store.
gps::Camera crossingCamera() {
    return gps::Camera({-5.25f,1.65f,0.f},{gps::station::doorX,0.f,0.f},{0.f,1.f,0.f});
}

gps::Camera myCamera=crossingCamera();

gps::Player player(myCamera);


GLboolean pressedKeys[1024];
bool firstMouseEvent = true;
bool jumpPressed = false;

double lastMouseX = 0.0;
double lastMouseY = 0.0;
gps::Menu menu;
std::filesystem::path checkpointFile="aisle07.sav";
gps::FrameStats stats;
auto& settings=menu.options;

constexpr int sideCount = 3;
constexpr float segmentLength = 12.0f;
constexpr float halfStreetLength =
    (sideCount + 0.5f) * segmentLength;

// models

// shaders
gps::Shader myBasicShader;

int townLevel = 3;
gps::SceneView sceneView;
gps::SceneView tourView;
gps::CinematicTour tour;
bool exitTour=false;
// 05 [2/8] Callbacks and the game loop share a single shift state.
gps::Shift shift05;
gps::Immersion effects;
gps::WeatherState weather;
gps::CameraZoom zoom;
float projectedFov=0;
gps::TownCollision collisions(halfStreetLength);
void resetEffects() {
    effects={};
    effects.lighting.random.seed(static_cast<unsigned>(glfwGetTimerValue()));
    zoom={};
    weather={};
    weather.random.seed(static_cast<unsigned>(glfwGetTimerValue()));
}
constexpr float fogDensity = 0.036f;

const glm::vec3 fogColor(
    0.037f,
    0.065f,
    0.112f
);

GLint fogDensityLoc = -1,fogColorLoc=-1;

GLenum glCheckError_(const char *file, int line)
{
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
       std::string error;
       switch (errorCode) {
            case GL_INVALID_ENUM:
                error = "INVALID_ENUM";
                break;
            case GL_INVALID_VALUE:
                error = "INVALID_VALUE";
                break;
            case GL_INVALID_OPERATION:
                error = "INVALID_OPERATION";
                break;
            case GL_OUT_OF_MEMORY:
                error = "OUT_OF_MEMORY";
                break;
            case GL_INVALID_FRAMEBUFFER_OPERATION:
                error = "INVALID_FRAMEBUFFER_OPERATION";
                break;
            default:
                error = "GL_ERROR_" + std::to_string(errorCode);
                break;
        }
       std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
// MSVC expands __FILE__ to the developer's absolute path in release builds.
#define glCheckError() glCheckError_("main.cpp", __LINE__)

void refreshProjection() {
    const auto [width,height]=myWindow.getWindowDimensions();
    if(width<=0 || height<=0) return;
    projectedFov=tour.active?60.f:zoom.fov(settings.fov);
    projection = glm::perspective(glm::radians(projectedFov),
       static_cast<float>(width) / static_cast<float>(height), 0.1f, 150.0f);
    if (projectionLoc >= 0) {
       myBasicShader.useShaderProgram();
       glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
    }
}

void windowResizeCallback(GLFWwindow*,int width,int height) {
    if(width<=0 || height<=0) return;
    myWindow.setWindowDimensions({width,height});
    glViewport(0,0,width,height);
    refreshProjection();
}

void clearGameplayInput() {
    for(auto& down:pressedKeys) down=false;
    firstMouseEvent=true;
    jumpPressed=false;
    shift05.usePressed=shift05.reloadPressed=shift05.lightPressed=shift05.medicinePressed=false;
}

void openPause() {
    clearGameplayInput();
    menu.cue(gps::InterfaceSound::Accept);
    menu.open(gps::Menu::Pause,myWindow);
    glfwSetInputMode(myWindow.getWindow(),GLFW_CURSOR,GLFW_CURSOR_NORMAL);
}

void syncInventoryCursor(GLFWwindow* window) {
    // Keep held movement keys intact when switching between the cursor and mouse look.
    firstMouseEvent=true;
    glfwSetInputMode(window,GLFW_CURSOR,shift05.inventoryOpen?GLFW_CURSOR_NORMAL:GLFW_CURSOR_DISABLED);
}

void dropSelection(GLFWwindow* window) {
    if(shift05.dropSelected(view,collisions,townLevel)) {
        // A fast drop can interrupt the animation of the same item being collected.
        for(int i=0;i<gps::Shift::EndTargets;i++)
            if(shift05.drops[i].active()) effects.pickups[i].progress=1.f;
        syncInventoryCursor(window);
    }
}

void liftChoice(GLFWwindow* window,int floor) {
    if(floor>=0 && !shift05.chooseFloor(floor)) {
        menu.cue(gps::InterfaceSound::Denied);
        return;
    }
    shift05.lift.selection=-1;
    clearGameplayInput();
    glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
}

void menuPointer(GLFWwindow* window,double x,double y,bool click,bool drop=false) {
    int width,height;
    glfwGetWindowSize(window,&width,&height);
    if(width<=0 || height<=0) return;
    const auto fb=myWindow.getWindowDimensions();
    const float scale=glm::min(fb.width/1280.f,fb.height/720.f);
    if(scale<=0) return;
    const float mx=640.f+float(x/width-.5)*fb.width/scale;
    const float my=360.f+float(y/height-.5)*fb.height/scale;
    if(menu.active()) menu.pointer(myWindow,mx,my,click);
    else if(shift05.lift.panelOpen()) {
        const int floor=gps::ShiftRenderer::floorAt(mx,my);
        if(floor<0) return;
        if(click) liftChoice(window,floor);
        else shift05.lift.selection=floor;
    } else if(shift05.inventoryOpen) {
        const int slot=gps::ShiftRenderer::slotAt(mx,my);
        if(slot<0 || slot>=shift05.inventory().count) return;
        shift05.select(slot);
        if(drop) dropSelection(window);
    }
}

void buttonCallback(GLFWwindow* window,int button,int action,int) {
    if(tour.active) return;
    if(!menu.active()) {
        if(action!=GLFW_PRESS) return;
        if(!shift05.inventoryOpen && !shift05.paused()) {
            if(button==GLFW_MOUSE_BUTTON_LEFT) shift05.usePressed=true;
            if(button==GLFW_MOUSE_BUTTON_MIDDLE) zoom.target=0;
            return;
        }
        if((shift05.lift.panelOpen() && button==GLFW_MOUSE_BUTTON_LEFT) ||
           (shift05.inventoryOpen && (button==GLFW_MOUSE_BUTTON_RIGHT || button==GLFW_MOUSE_BUTTON_LEFT))) {
            double x,y;
            glfwGetCursorPos(window,&x,&y);
            menuPointer(window,x,y,true,button==GLFW_MOUSE_BUTTON_RIGHT);
        }
        return;
    }
    if(button!=GLFW_MOUSE_BUTTON_LEFT) return;
    if(action==GLFW_RELEASE) { menu.release();return; }
    double x,y;
    glfwGetCursorPos(window,&x,&y);
    menuPointer(window,x,y,true);
}

void keyboardCallback(GLFWwindow* window, int key, int scancode,
                      int action, int mode) {
    if(menu.page==gps::Menu::Loading) return;
    if(key==GLFW_KEY_F10 && action==GLFW_PRESS) {
        stats.enabled=!stats.enabled;
        return;
    }
    if(key==GLFW_KEY_F11 && action==GLFW_PRESS) {
        settings.fullscreen=!settings.fullscreen;
        auto size=myWindow.preferred[settings.fullscreen];
        settings.width=size.first;
        settings.height=size.second;
        menu.applyDisplay=menu.changed=true;
        return;
    }
    if(tour.active) {
        if(action!=GLFW_PRESS) return;
        if(key==GLFW_KEY_ESCAPE || key==GLFW_KEY_F1) exitTour=true;
        else if(key==GLFW_KEY_SPACE) tour.pause(!tour.paused);
        else if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT) tour.seek(key==GLFW_KEY_RIGHT?1:-1);
        else if(key==GLFW_KEY_H) tour.notes=!tour.notes;
        else tourView.select(key,mode);
        return;
    }
    if(key==GLFW_KEY_F1 && action==GLFW_PRESS && menu.request==gps::Menu::Back &&
       (menu.home() || (!menu.active() && shift05.canMove() && !shift05.inventoryOpen && !shift05.lift.busy()))) {
        menu.request=gps::Menu::Tour;
        return;
    }
    if(menu.active()) {
        if(action!=GLFW_RELEASE) menu.key(key,action==GLFW_REPEAT,myWindow);
        return;
    }
    if (action == GLFW_RELEASE && key >= 0 && key < 1024) pressedKeys[key] = false;
    if (action == GLFW_PRESS) {
        if(shift05.hunter.caught) return;
        if(shift05.lift.panelOpen()) {
            auto& row=shift05.lift.selection;
            constexpr int count=gps::Descent::Last+1;
            if(key==GLFW_KEY_ESCAPE) liftChoice(window,-1);
            else if(key==GLFW_KEY_UP || key==GLFW_KEY_W) row=(row+count-1)%count;
            else if(key==GLFW_KEY_DOWN || key==GLFW_KEY_S) row=(row+1)%count;
            else if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER || key==GLFW_KEY_E)
                liftChoice(window,row);
            else if(key>=GLFW_KEY_0 && key<=GLFW_KEY_9) liftChoice(window,key-GLFW_KEY_0);
            else if(key>=GLFW_KEY_KP_0 && key<=GLFW_KEY_KP_9) liftChoice(window,key-GLFW_KEY_KP_0);
            else if(key==GLFW_KEY_G) liftChoice(window,gps::Descent::Ground);
            return;
        }
        // 07 [2] Route input to the active overlay before handling gameplay keys.
        if (shift05.quest.debrief) {
            if (key == GLFW_KEY_ENTER || key == GLFW_KEY_ESCAPE)
                shift05.quest.debrief = false;
            jumpPressed = false;
            return;
        }
        if ((!shift05.inventoryOpen && key == GLFW_KEY_J) || (key == GLFW_KEY_ESCAPE && shift05.quest.journal)) {
            shift05.toggleJournal();
            jumpPressed = false;
            return;
        }
        if (shift05.quest.journal) return;
        if (key == GLFW_KEY_TAB || (key == GLFW_KEY_ESCAPE && shift05.inventoryOpen)) {
            shift05.toggleInventory();
            syncInventoryCursor(window);
            return;
        }
        if (key >= 0 && key < 1024) pressedKeys[key] = true;
        if (key == GLFW_KEY_SPACE) jumpPressed = true;
        if(shift05.inventoryOpen) {
            if(key==GLFW_KEY_G) dropSelection(window);
            if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT) shift05.select(shift05.selection+(key==GLFW_KEY_RIGHT?1:-1));
            if(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN) shift05.select(shift05.selection+(key==GLFW_KEY_DOWN?5:-5));
            return;
        }
        if (sceneView.select(key,mode)) return;
        if (key == GLFW_KEY_H) shift05.medicinePressed=true;
        if (key == GLFW_KEY_E) shift05.usePressed = true;
        if (key == GLFW_KEY_F) shift05.lightPressed = true;
        if (key == GLFW_KEY_R) shift05.reloadPressed = true;

        if (key == GLFW_KEY_ESCAPE) {
            openPause();
            return;
        }

        if (key == GLFW_KEY_F5 && (mode & GLFW_MOD_SHIFT) && !shift05.lift.busy() && !shift05.lift.below) { // 06 [2]
            townLevel = (townLevel + 1) % 4;
        }
    }


}

void mouseCallback(
    GLFWwindow* window,
    double xpos,
    double ypos
) {

    if(tour.active) return;
    if(menu.active() || shift05.inventoryOpen || shift05.lift.panelOpen()) {
        menuPointer(window,xpos,ypos,false);
        return;
    }
    if (firstMouseEvent) {

       lastMouseX = xpos;
       lastMouseY = ypos;

       firstMouseEvent = false;

       return;
    }

    const auto xOffset =
       static_cast<float>(xpos - lastMouseX);

    const auto yOffset =
       static_cast<float>(lastMouseY - ypos);

    lastMouseX = xpos;
    lastMouseY = ypos;

    // 05 [4/8] Track cursor coordinates even while paused to prevent sudden turns.
    if (shift05.paused()) return;
    const float sensitivity=settings.sensitivity*.001f*zoom.sensitivity(settings.fov);
    myCamera.rotate(yOffset*sensitivity,xOffset*sensitivity);
}

// 03.6 | Keep collision and traffic state alive between frames.
gps::Traffic traffic;

void processMovement(float deltaTime) {

    // Read keyboard input
    gps::PlayerInput input;

    input.forward = static_cast<float>(
        pressedKeys[GLFW_KEY_W] - pressedKeys[GLFW_KEY_S]
    );

    input.right = static_cast<float>(
        pressedKeys[GLFW_KEY_D] - pressedKeys[GLFW_KEY_A]
    );

    input.sprint =
       pressedKeys[GLFW_KEY_LEFT_SHIFT];

    input.crouch =
       pressedKeys[GLFW_KEY_LEFT_CONTROL];

    // Consume a press even if Space was released during the same event poll.
    input.jumpPressed = jumpPressed;
    jumpPressed = false;


    // 06 [3] Allow the player to look around during travel.
    auto& lift = shift05.lift;
    if (lift.busy()) {
        input.forward = input.right = 0.f;
        input.jumpPressed = false;
    }
    glm::vec3 before = myCamera.getPosition();
    if(lift.servicePending && lift.transfer(before)) {
        myCamera.setPosition(before);
        input.jumpPressed=false;
        effects.start=0.f;
    }

    player.moveHorizontally(input, deltaTime);

    // 06 [4] Resolve horizontal movement before checking the floor and ceiling.
    const float speedFactor=lift.speedFactor();
    const auto desired = before+(myCamera.getPosition()-before)*speedFactor;
    const bool layered=gps::Descent::layered(lift.extraFloor) && !lift.busy();
    const auto after = lift.busy() ? before :
        layered ? lift.moveLayered(before,desired,shift05.slide,gps::TownCollision::playerRadius) :
        (lift.below ? lift.move(before, desired, shift05.slide, gps::TownCollision::playerRadius,lift.brick,lift.extraFloor)
                    : collisions.move(before, desired, townLevel));
    myCamera.setPosition(after);
    const float ground = layered ? lift.support.walk-lift.depth :
                         lift.surface() ? collisions.groundHeight(after, townLevel)
                                        : gps::station::floorY - lift.depth;
    player.updateHeight(input, deltaTime, ground,
                        lift.ceiling(after, townLevel, gps::TownCollision::playerRadius));

    auto& steps=shift05.feet;
    const auto previousStep=steps.count;
    steps.advance(deltaTime,after-before,player.grounded(),input.crouch,speedFactor);
    steps.updateWater(deltaTime,player.grounded()?lift.waterDepth():0.f,after,steps.count!=previousStep);

    // Stamina display
    static int previousPercent = -1;

    int percent = static_cast<int>(
       player.getStamina() + 0.5f
    );

    if (percent != previousPercent) {

       std::string title =
          "AISLE 0 | Stamina " +
          std::to_string(percent) +
          "%";

       glfwSetWindowTitle(
          myWindow.getWindow(),
          title.c_str()
       );

       previousPercent = percent;
    }

    // Update view matrix
    view=effects.camera(shift05,myCamera.getViewMatrix(),deltaTime,
                        glm::length(glm::vec2(after.x-before.x,after.z-before.z)),settings.motion);
}

bool smokeTest=false;

void initOpenGLWindow() {
    if(smokeTest) {
        if(!glfwInit()) throw std::runtime_error("Cannot initialize GLFW.");
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
        settings.width=800;
        settings.height=450;
        settings.fullscreen=false;
        settings.vsync=false;
        settings.master=0;
        settings.quality=0;
    } else settings.read();
    myWindow.create("AISLE 0",settings);
}

void setWindowCallbacks() {
    glfwSetFramebufferSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
    glfwSetMouseButtonCallback(myWindow.getWindow(),buttonCallback);
    glfwSetScrollCallback(myWindow.getWindow(),[](GLFWwindow*,double,double dy) {
        if(tour.active || menu.active() || !shift05.canMove() || dy==0) return;
        if(shift05.inventoryOpen) shift05.select(shift05.selection+(dy>0?-1:1));
        else zoom.scroll(dy);
    });
    glfwSetWindowFocusCallback(myWindow.getWindow(),[](GLFWwindow*,int focused) {
        if(!focused) {
            if(tour.active) { tour.pause(true); return; }
            menu.release();
            clearGameplayInput();
            shift05.lift.selection=-1;
            if(!menu.active() && shift05.canMove()) {
                if(shift05.inventoryOpen) shift05.toggleInventory();
                openPause();
            }
        }
    });
}

void initOpenGLState() {
    // Window::create initializes GLEW after activating the OpenGL context.
    glClearColor(
    0.035f,
    0.055f,
    0.09f,
    1.0f);
    int framebufferWidth, framebufferHeight;
    glfwGetFramebufferSize(myWindow.getWindow(), &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST); // enable depth-testing
    glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
    glEnable(GL_CULL_FACE); // cull face
    glCullFace(GL_BACK); // cull back face
    glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
}

void initShaders() {
    myBasicShader.loadShader(
        "shaders/basic.vert",
        "shaders/basic.frag");
}

void initUniforms() {
    myBasicShader.useShaderProgram();

    modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");

    // get view matrix for current camera
    view = myCamera.getViewMatrix();
    viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
    // send view matrix to shader
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // Each model uses its own normal matrix.
    normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

    projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
    refreshProjection();

    //set the light direction (direction towards the light)
    lightDir = glm::vec3(-0.278f,0.136f,-1.0f);
    lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
    // send light dir to shader
    glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

    //set light color
    lightColor = glm::vec3(0.24f,0.35f,0.55f); // Cool moonlight
    lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
    // send light color to shader
    glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
    fogDensityLoc = glGetUniformLocation(myBasicShader.shaderProgram,"fogDensity");

    fogColorLoc = glGetUniformLocation(myBasicShader.shaderProgram,"fogColor");

    glUniform3fv(
       fogColorLoc,
       1,
       glm::value_ptr(fogColor)
    );
}

void renderScene(
    gps::Model3D& straight,
    gps::Model3D& crossing,
    const gps::RenderView& camera,
    const glm::mat4& cameraView
) {

    myBasicShader.useShaderProgram();


    // Normal matrix
    glm::mat3 normals =
       glm::inverseTranspose(glm::mat3(cameraView));

    glUniformMatrix3fv(
       normalMatrixLoc,
       1,
       GL_FALSE,
       glm::value_ptr(normals)
    );


    // Generate street
    for (int i = -sideCount; i <= sideCount; ++i) {

       const float z = static_cast<float>(i) * segmentLength;

       glm::mat4 model = glm::translate(

          glm::mat4(1.0f),

          glm::vec3(0.0f, 0.0f, z)
       );
       if(!camera.visible((i==0?crossing:straight).bounds().transformed(model))) continue;

       glUniformMatrix4fv(
          modelLoc,
          1,
          GL_FALSE,
          glm::value_ptr(model)
       );

       if (i == 0) {

          crossing.Draw(myBasicShader);

       } else {

          straight.Draw(myBasicShader);
       }
    }
}

// A failed run never overwrites the player's manual save.
void retry(const gps::Shift& arrival) {
    resetEffects();
    gps::save07::Viewpoint point;
    const bool saved=gps::save07::load(shift05,checkpointFile,&point);
    if(!saved) {
        shift05=arrival;
        point={glm::vec3(20.31f,1.84f-18.f,10.22f),glm::vec3(0,0,-1),true};
    }
    myCamera=point.valid?gps::Camera(point.eye,point.eye+point.forward,{0,1,0}):crossingCamera();
    player.reset();
    firstMouseEvent=true;
    jumpPressed=false;
    for(auto& down:pressedKeys) down=false;
    shift05.message(saved?"Checkpoint restored.":"Back at lift 013. Save via Esc / Settings.");
}

void handleMenu(gps::station::Entrance& entrance,gps::PhoneAudio& sound) {
    using M=gps::Menu;
    const auto action=menu.request;
    menu.request=M::Back;
    if(action==M::Back) return;
    if(action==M::Tour) {
        clearGameplayInput();
        tourView.reset();
        tour.start();
        glfwSetInputMode(myWindow.getWindow(),GLFW_CURSOR,GLFW_CURSOR_HIDDEN);
        return;
    }
    if(action==M::Quit) {
        glfwSetWindowShouldClose(myWindow.getWindow(),GLFW_TRUE);
        return;
    }
    if(action==M::ToMain) {
        sceneView.reset();
        menu.open(M::Main,myWindow,1);
        return;
    }
    if(action==M::Save) {
        if(shift05.lift.busy() || !player.grounded()) {
            menu.cue(gps::InterfaceSound::Denied);
            menu.message="Land first and wait for the lift to stop.";
            return;
        }
        const auto v=myCamera.getViewMatrix();
        const glm::vec3 facing(-v[0][2],-v[1][2],-v[2][2]);
        if(gps::save07::save(shift05,checkpointFile,{myCamera.getPosition(),facing,true})) {
            menu.hasSave=true;
            menu.open(M::Settings,myWindow,4);
            menu.message="Checkpoint saved.";
        } else {
            menu.cue(gps::InterfaceSound::Denied);
            menu.message="Cannot write checkpoint.";
        }
        return;
    }
    if(action==M::Load || action==M::NewGame || (action==M::Continue && !menu.session)) {
        if(action==M::NewGame) shift05={};
        else {
            if(!gps::save07::load(shift05,checkpointFile)) {
                menu.hasSave=false;
                menu.cue(gps::InterfaceSound::Denied);
                menu.open(menu.mainContext()?M::Main:M::Settings,myWindow);
                menu.message="Checkpoint missing or invalid.";
                return;
            }
            shift05.message("Checkpoint loaded.");
        }
        sound.resetPlayback();
        resetEffects();
        myCamera=crossingCamera();
        player.reset();
        traffic=gps::Traffic{};
        traffic.chooseModels(static_cast<unsigned>(glfwGetTimerValue()));
        entrance={};
        townLevel=3;
        sceneView.reset();
    }
    menu.session=true;
    menu.open(M::Playing,myWindow);
    clearGameplayInput();
    glfwSetInputMode(myWindow.getWindow(),GLFW_CURSOR,GLFW_CURSOR_DISABLED);
}

void applyPreferences(gps::ShadowMaps& shadows) {
    if(menu.applyDisplay) {
        myWindow.applyDisplay(settings);
        int width,height;
        glfwGetFramebufferSize(myWindow.getWindow(),&width,&height);
        windowResizeCallback(myWindow.getWindow(),width,height);
        if(menu.page==gps::Menu::Display) {
            menu.open(gps::Menu::Display,myWindow,4);
            menu.message="Display mode applied.";
        }
        menu.applyDisplay=false;
    }
    static int lastQuality=-1;
    if(lastQuality!=settings.quality) {
        shadows.setResolution(gps::GameSettings::shadowSizes[settings.quality]);
        gps::Model3D::setTextureFiltering(1<<settings.quality);
        lastQuality=settings.quality;
    }
    const auto size=myWindow.getWindowDimensions();
    windowResizeCallback(myWindow.getWindow(),size.width,size.height);
    glfwSwapInterval(settings.vsync?1:0);
    if(menu.changed && !menu.writing() && !settings.write()) menu.message="Cannot save settings.";
    menu.changed=false;
}

void runGameLoop() {
    gps::ShiftRenderer gear;
    gear.loadHud("models/shift05/");
    auto loading=[&](float fraction,const char* stage) {
        glfwPollEvents();
        if(glfwWindowShouldClose(myWindow.getWindow())) return false;
        const auto size=myWindow.getWindowDimensions();
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        gear.drawMenu(menu,size.width,size.height,fraction,stage);
        glfwSwapBuffers(myWindow.getWindow());
        return true;
    };
    if(!loading(0.f,"Loading streets")) return;
    gps::PhoneAudio phoneAudio;
    phoneAudio.mix(settings,true,1.f);


    gps::Model3D straight;
    gps::Model3D crossing;


    // Load street models
    straight.LoadModel("models/street/straight.obj");
    crossing.LoadModel("models/street/crossing.obj");

    if(!loading(.06f,"Loading night sky")) return;
    gps::SkyBox sky;

    sky.Load({
       "skybox/night/right.png",
       "skybox/night/left.png",
       "skybox/night/top.png",
       "skybox/night/bottom.png",
       "skybox/night/back.png",
       "skybox/night/front.png"
    }, fogColor);

    if(!loading(.12f,"Loading street lights")) return;
    gps::StreetLights streetLights;

    streetLights.load(myBasicShader.shaderProgram);

    streetLights.loadGlow();
    if(!loading(.18f,"Loading neighbourhood")) return;
    gps::Town town;

    town.load(myBasicShader.shaderProgram);

    // Load models once after OpenGL initialization.
    if(!loading(.33f,"Loading traffic")) return;
    gps::TrafficRenderer carModels;
    carModels.load(myBasicShader.shaderProgram);

    // 04B [2/5] Set up the store after loading the car models.
    // Keep the entrance outside the loop so the door animation
    // retains its current position between frames.
    gps::station::Entrance entrance;
    // The store owns its meshes and GLSL shader.
    if(!loading(.49f,"Loading supermarket")) return;
    gps::Station market;
    // Load the ten convenience store meshes, materials and textures once.
    // The store program links basic.vert with station.frag.
    market.load("models/convenience/");

    // 05 [5/8] Initialize the inventory while the context is active.
    if(!loading(.69f,"Loading inventory")) return;
    gear.load("models/shift05/", "models/shift07/"); // 07 [5]
    if(!loading(.75f,"Loading elevator")) return;
    gps::BelowRenderer basement; // 06 [5]
    basement.load("models/below/");
    if(!loading(.93f,"Preparing sound and shadows")) return;
    (void)gps::B6Navigation::grid(); // Build once before the first chase.
    gps::Shift arrival;
    gps::ShadowMaps shadows;
    gps::PostProcess post;
    post.load();
    gps::WeatherRenderer outdoor;
    outdoor.load();
    const auto worldPrograms={myBasicShader.shaderProgram,market.program(),gear.program(),
                              basement.program(),outdoor.grassProgram()};
    shadows.load(worldPrograms,gps::GameSettings::shadowSizes[settings.quality]);
    sceneView.load(worldPrograms);
    tourView.load(worldPrograms);
    applyPreferences(shadows);
    auto basicLoc=[](const char* key){return glGetUniformLocation(myBasicShader.shaderProgram,key);};
    const GLint climateLoc=basicLoc("climate"),windLoc=basicLoc("wind"),
                wetLoc=basicLoc("wetReflections"),rainClock=basicLoc("weatherTime");
    const GLint shopClimate=glGetUniformLocation(market.program(),"climate"),
                shopSun=glGetUniformLocation(market.program(),"sunDirection"),
                shopWet=glGetUniformLocation(market.program(),"wetReflections");
    const GLint torchLoc = glGetUniformLocation(myBasicShader.shaderProgram, "torchOn");
    const GLuint interiorPrograms[]={market.program(),gear.program(),basement.program()};
    GLint circuitLoc[3];
    for(int i=0;i<3;i++) circuitLoc[i]=glGetUniformLocation(interiorPrograms[i],"circuit");

    gps::Shift checkpoint;
    menu.hasSave=gps::save07::load(checkpoint,checkpointFile);
    if(!loading(1.f,"Ready")) return;
    menu.open(gps::Menu::Main,myWindow,menu.hasSave?1:0);


    gps::FrameLimiter frameLimiter;
    int testFrame=0;
    double previousTime = glfwGetTime();


    while (!glfwWindowShouldClose(
       myWindow.getWindow()
    )) {

       const auto frameStart=std::chrono::steady_clock::now();
       double now = glfwGetTime();

       float deltaTime = glm::clamp(
          static_cast<float>(now - previousTime),
          0.0f,
          0.1f
       );

       stats.sample(now-previousTime);
       previousTime = now;

       glfwPollEvents();
       if(smokeTest) {
           // Render the menu and each tour stop from the packaged resources.
           if(testFrame==1) menu.request=gps::Menu::Tour;
           if(testFrame==2) tour.pause(true);
           if(testFrame>2) tour.seek(1);
       }
       handleMenu(entrance,phoneAudio);
       if(menu.changed) applyPreferences(shadows);
       if(tour.active) {
           if(exitTour) tour.active=false;
           else tour.advance(deltaTime);
           if(!tour.active) {
               exitTour=false;
               clearGameplayInput();
               glfwSetInputMode(myWindow.getWindow(),GLFW_CURSOR,
                                menu.active()?GLFW_CURSOR_NORMAL:GLFW_CURSOR_DISABLED);
               deltaTime=0.f;
           }
       }
       shift05.menuPaused=menu.active() || tour.active;
       if(!menu.session) zoom={};
       if(!shift05.paused()) zoom.advance(deltaTime);
       if(projectedFov!=(tour.active?60.f:zoom.fov(settings.fov))) refreshProjection();
       if(!menu.session && !tour.active) {
           const float swing=.24f*std::sin(float(now)*.19f);
           const glm::vec3 eye(4.72f,1.61f,4.2f+swing);
           myCamera=gps::Camera(eye,{14.18f,2.05f,-3.65f},{0,1,0});
           view=myCamera.getViewMatrix();
       }
       if(!tour.active && shift05.hunter.caught) {
           shift05.deathTime+=deltaTime;
           if(shift05.deathTime>=2.f) { phoneAudio.resetPlayback(); retry(arrival); }
       }
       // 05 [6/8] Keep drawing while the simulation is paused.
       auto& lift = shift05.lift;
       if (!shift05.paused()) { // 07 [6]
           // 06 [6] Advance the lift once per simulation step.
           const bool wasBelow=lift.below;
           lift.advance(deltaTime, shift05.slide);
           if(!wasBelow && lift.inB6()) {
               arrival=shift05;
               arrival.inventoryOpen=false;
           }
           collisions.syncService(shift05.collisionSlide());
           if (lift.surface()) {
               entrance.update(deltaTime, myCamera.getPosition(), townLevel);
               collisions.syncEntrance(entrance);
               collisions.syncTraffic(traffic);
           }
           processMovement(deltaTime);
           if (lift.surface())
               traffic.update(deltaTime, myCamera.getPosition(), gps::TownCollision::playerRadius);
           shift05.update(deltaTime, myCamera.getPosition(), view, entrance, townLevel, player.grounded());
           if(shift05.hunter.caught && shift05.inventoryOpen) {
               shift05.toggleInventory();
               syncInventoryCursor(myWindow.getWindow());
           }
           if(lift.panelOpen()) {
               clearGameplayInput();
               glfwSetInputMode(myWindow.getWindow(),GLFW_CURSOR,GLFW_CURSOR_NORMAL);
           }
           effects.advance(shift05,myCamera.getPosition(),view,deltaTime,settings.indoorFlicker);
           collisions.syncService(shift05.collisionSlide());
       }
       // Only the renderer follows the tour. Keep the gameplay listener and
       // the original view in place so a paused call can resume at the same time.
       const auto& state=tour.active?tour.state:shift05;
       const auto& frameView=tour.active?tour.view:view;
       const auto frameEye=tour.active?tour.eye:myCamera.getPosition();
       const auto& cars=tour.active?tour.traffic:traffic;
       const auto& doors=tour.active?tour.entrance:entrance;
       auto& climate=tour.active?tour.weather:weather;
       const auto& display=tour.active?tourView:sceneView;
       const int level=tour.active?3:townLevel;
       const auto circuit=tour.active?glm::vec4(0,0,0,1):effects.lighting.light;
       glProgramUniformMatrix4fv(myBasicShader.shaderProgram,viewLoc,1,GL_FALSE,glm::value_ptr(frameView));
       for(int i=0;i<3;i++)
           glProgramUniform4fv(interiorPrograms[i],circuitLoc[i],1,glm::value_ptr(circuit));

       auto lightingOptions=settings;
       if(tour.active) {
           lightingOptions.timeOfDay=gps::GameSettings::Night;
           lightingOptions.weather=gps::GameSettings::Rain;
           lightingOptions.lamps=true;
       }
       const bool frozen=tour.active?tour.paused:(menu.session && shift05.paused());
       const float sceneDt=frozen?0.f:deltaTime;
       climate.advance(lightingOptions,sceneDt,state.lift.surface(),frameView);
       const bool lamps=lightingOptions.lamps && lightingOptions.timeOfDay!=gps::GameSettings::Day;
       auto crackle=streetLights.advance(sceneDt,state.lift.surface() && lamps && settings.flicker);
       if(myCamera.getPosition().x>=gps::station::doorX || !lift.surface())
           crackle=effects.lighting.crackle;
       phoneAudio.mix(settings,menu.active() || tour.active,deltaTime);
       phoneAudio.update(shift05,view,entrance.openness(),deltaTime,player.getStamina(),
                         weather.sound,tour.active?std::nullopt:crackle,menu.takeSound(),&traffic);
       basement.syncFloor(state.lift,shadows);
       // Basement geometry uses floor-local coordinates.
       const glm::vec3 drop(0,state.lift.depth,0);
       const gps::RenderView camera{
           gps::Frustum(projection*glm::translate(frameView,-drop)),
           frameEye+drop,settings.quality,settings.fog};

       // Submit the current poses once, then render from the lights before
       // the camera pass. Neither glass nor the HUD writes to a shadow map.
       {
           const auto& lift=state.lift;
           const auto eye=frameEye;
           const glm::vec3 feet(eye.x,tour.active?eye.y+lift.depth-1.65f:player.feetHeight()+lift.depth,eye.z);
           if(tour.active || !menu.session) shadows.spectator(feet);
           else shadows.player(feet,-glm::vec3(frameView[0][2],frameView[1][2],frameView[2][2]),
                          eye.y-player.feetHeight(),!player.grounded(),state.lit,
                          state.canMove()?deltaTime:0.f);
           if (lift.surface()) {
               myBasicShader.useShaderProgram();
               streetLights.update(frameView,lamps);
               shadows.wind(climate.wind);
               for(int i=-sideCount;i<=sideCount;++i)
                   shadows.add(i==0?crossing:straight,
                       glm::translate(glm::mat4(1.f),{0,0,i*segmentLength}),gps::ShadowMaps::Street);
               town.casters(shadows,level);
               carModels.casters(shadows,cars,level);
               streetLights.casters(shadows);
               if(level>=gps::station::firstLevel) market.casters(shadows,doors);
               if(lamps) streetLights.shadows(shadows);
               if(lightingOptions.timeOfDay!=gps::GameSettings::Night)
                   shadows.sunlight(eye,climate.sun,.75f-.48f*climate.sky.z);
           }
           if(level>=gps::station::firstLevel) {
               gear.casters(shadows,state);
               basement.casters(shadows,state);
               if(lift.surface()) market.shadows(shadows);
               else if(lift.below && lift.phase!=gps::Descent::Travel)
                   basement.shadows(shadows,feet,lift.power,lift.brick,lift.extraFloor);
               shadows.down(16,{20.31f,2.69f,10.22f},132.f,3.2f,gps::ShadowMaps::Interior);
           }
           if(state.beamOn())
               shadows.torch(glm::translate(frameView,{0,-lift.depth,0}));
       }
       const auto shadowPreview=shadows.finish();
       const auto size05=myWindow.getWindowDimensions();
       const bool solid=display.mode==gps::SceneView::Solid;
       const bool processing=solid && post.begin(size05.width,size05.height,settings);
       if(solid) glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
       else {
           constexpr GLfloat backdrop[]={.007f,.013f,.022f,1.f};
           glClearBufferfv(GL_COLOR,0,backdrop);
           glClear(GL_DEPTH_BUFFER_BIT);
       }
       display.begin();

       // Choose the fog density for this frame.
       const float density=climate.density;
       if (state.lift.surface()) { // 06 [7] Surface level

           myBasicShader.useShaderProgram();

           glUniform1f(fogDensityLoc, density);
           glUniform3fv(fogColorLoc,1,glm::value_ptr(climate.fog));
           glUniform3fv(lightDirLoc,1,glm::value_ptr(climate.sun));
           glUniform3fv(lightColorLoc,1,glm::value_ptr(climate.color));
           glUniform4fv(climateLoc,1,glm::value_ptr(climate.sky));
           glUniform2fv(windLoc,1,glm::value_ptr(climate.wind));
           glUniform1f(rainClock,climate.time);
           glUniform1i(wetLoc,settings.reflections);
           glProgramUniform4fv(market.program(),shopClimate,1,glm::value_ptr(climate.sky));
           glProgramUniform3fv(market.program(),shopSun,1,glm::value_ptr(climate.sun));
           glProgramUniform1i(market.program(),shopWet,settings.reflections);
           // 05 [7/8] The town and traffic use myBasicShader.
           glUniform1i(torchLoc, state.beamOn());

           // Send headlight data before drawing the road.
           carModels.sendLights(myBasicShader, cars);
           renderScene(straight, crossing, camera,frameView);
           town.draw(myBasicShader, frameView, modelLoc, normalMatrixLoc, level, camera);
           carModels.draw(myBasicShader, cars, frameView, modelLoc, normalMatrixLoc, camera,level);

           // Draw the lamp posts.
           streetLights.draw(
              myBasicShader,
              frameView,
              modelLoc,
              normalMatrixLoc, camera
           );

           // 04B [4/5] Draw the parking lot, building and fixtures before the sky.
           // Render the moving frames now and the glass in the final pass.
           // The view matrix transforms world positions into camera space.
           // Share the scene fog settings with the store.
           // Reuse the same matrices in the glass pass.
           // 05 [8a/8] Opaque meshes populate the depth buffer first.
           if(level>=3) outdoor.drawGrass(frameView,projection,climate,settings.quality);
           market.drawOpaque(frameView, projection, climate.fog, density, doors, level, camera, state.beamOn());
           gear.drawWorld(state, frameView, projection, level, fogColor, settings.fog?fogDensity:0.f, camera);
           basement.draw(state, frameView, projection, level, camera); // 06 [8]

           if(solid) {
               sky.Draw(frameView,projection,frameEye.y,climate);
               streetLights.drawGlow(projection,density);
               carModels.drawGlow(frameView,projection,density);
               outdoor.drawRain(frameView,projection,climate,settings.quality,level>=gps::station::firstLevel);
           }
           // 04B [5/5] Render the glass after the headlights and before the HUD.
           // Blend each pane with the scene behind it.
           // Determine the draw order from the camera's X coordinate.
           // Draw distant panes before nearby ones.
           // Keep depth testing enabled but suspend depth writes.
           // Restore writes before returning from drawGlass.
           market.drawGlass(doors,level,frameEye.x,
                            processing && settings.reflections?sky.environment():0,cars);
       } else { // 06 [9] Draw the cabin and the basement at the lower stop.
           gear.drawWorld(state, frameView, projection, level, fogColor, 0.f, camera);
           basement.draw(state, frameView, projection, level, camera);
       }
       display.end();
       basement.drawScare(state,frameView,projection,level);

       // 05 [8b/8] Draw the interface last at the current window size.
       if(processing)
           post.finish(lightingOptions,state,frameView,projection,level>=gps::station::firstLevel,
                       circuit.w,tour.active?0.f:effects.edge(),climate.sky.z);
       if(tour.active) gear.drawTour(tour,size05.width,size05.height,display,shadowPreview);
       else if(menu.active()) gear.drawMenu(menu,size05.width,size05.height);
       else gear.drawHud(shift05,view,projection,townLevel,size05.width,size05.height,player.getStamina(),
                         effects,processing,sceneView,shadowPreview);
       if(stats.enabled && (tour.active || !menu.active())) gear.drawStats(stats,size05.width,size05.height);

       // Present the frame.
       glfwSwapBuffers(myWindow.getWindow());

       if(smokeTest) {
           if(glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL error during startup test.");
           if(++testFrame==gps::CinematicTour::count+2) return;
       }
       glCheckError();
       const int limit=gps::GameSettings::limits[settings.cap];
       frameLimiter.wait(frameStart,limit);
    }
    if(menu.changed) settings.write();
}

// Look for assets beside the executable and in the CLion project directory.
void selectProjectFolder(const char* executable) {
    namespace fs = std::filesystem;
#ifdef AISLE_LINUX_RELEASE
    fs::current_path(fs::canonical("/proc/self/exe").parent_path().parent_path().parent_path());
    const auto* base=std::getenv("XDG_DATA_HOME");
    const auto* home=std::getenv("HOME");
    if((!base || *base!='/') && (!home || !*home))
        throw std::runtime_error("A writable home directory is required.");
    const auto data=(base && *base=='/' ? fs::path(base) : fs::path(home)/".local/share")/"aisle0";
    fs::create_directories(data);
    checkpointFile=data/"aisle07.sav";
    gps::GameSettings::file=data/"aisle09.cfg";
#elif defined(AISLE_WINDOWS_RELEASE)
    std::wstring module(32768,L'\0');
    const DWORD length=GetModuleFileNameW(nullptr,module.data(),DWORD(module.size()));
    if(!length || length>=module.size()) throw std::runtime_error("Cannot locate AISLE 0.");
    module.resize(length);
    fs::current_path(fs::path(module).parent_path());
    if(!fs::exists("models/street/straight.obj") || !fs::exists("shaders/basic.frag") ||
       !fs::exists("skybox/night/right.png"))
        throw std::runtime_error("Extract the entire game folder, including models, shaders and skybox.");
    PWSTR local=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local)))
        throw std::runtime_error("Cannot locate Local AppData.");
    const auto data=fs::path(local)/"AISLE 0";
    CoTaskMemFree(local);
    fs::create_directories(data);
    checkpointFile=data/"aisle07.sav";
    gps::GameSettings::file=data/"aisle09.cfg";
#else
    auto isProject=[](const fs::path& p) {
        return fs::is_regular_file(p/"models/street/straight.obj") &&
               fs::is_regular_file(p/"models/street/crossing.obj") &&
               fs::is_regular_file(p/"shaders/basic.frag");
    };
    fs::path bin = fs::absolute(executable).parent_path();
    if (isProject(bin)) fs::current_path(bin);
    else if (isProject(bin.parent_path())) fs::current_path(bin.parent_path());
#ifdef AISLE_ROOT
    else if (isProject(fs::path(AISLE_ROOT))) fs::current_path(fs::path(AISLE_ROOT));
#endif
    else if (!isProject(fs::current_path())) {
        throw std::runtime_error("Cannot find street models or shaders. In CLion, set Working directory to $ProjectFileDir$.");
    }
    std::cout << "[AISLE 0] " << fs::current_path() << std::endl;
#endif
}

void reportGameError(const char* message) {
    std::cerr << "[ERROR] " << message << std::endl;
#ifdef AISLE_WINDOWS_RELEASE
    if(!smokeTest) MessageBoxA(nullptr,message,"AISLE 0",MB_ICONERROR|MB_OK);
#endif
}

#ifdef AISLE_WINDOWS_RELEASE
// The game continues normally unless the user accepts an update. Release the
// executable before the installer tries to replace it, even for binary patches.
static bool handOffUpdate() {
    std::error_code ec;
    if (!std::filesystem::is_regular_file("updates.txt", ec) ||
        !std::filesystem::is_regular_file("Maintenance.exe", ec)) return false;
    const auto pid = std::to_wstring(GetCurrentProcessId());
    const auto name = L"Local\\Aisle0Update-" + pid;
    HANDLE accepted = CreateEventW(nullptr, TRUE, FALSE, name.c_str());
    if (!accepted) return false;
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    auto command = L"Maintenance.exe --check " + pid;
    bool updating = false;
    if (CreateProcessW(L".\\Maintenance.exe", command.data(), nullptr, nullptr, FALSE,
                       0, nullptr, nullptr, &startup, &process)) {
        CloseHandle(process.hThread);
        HANDLE events[] = {accepted, process.hProcess};
        updating = WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0;
        CloseHandle(process.hProcess);
    }
    CloseHandle(accepted);
    return updating;
}
#endif

int main(int argc, char** argv) {
    smokeTest=argc==2 && std::string(argv[1])=="--smoke-test";
    try {
        selectProjectFolder(argc > 0 ? argv[0] : ".");
#ifdef AISLE_WINDOWS_RELEASE
        if (argc == 1 && handOffUpdate()) return EXIT_SUCCESS;
#endif
        initOpenGLWindow();
    } catch (const std::exception& e) {
        reportGameError(e.what());
        return EXIT_FAILURE;
    }
    int result = EXIT_SUCCESS;
    try {
        initOpenGLState();
        initShaders();
        initUniforms();
        setWindowCallbacks();
        glCheckError();
        runGameLoop();
    } catch (const std::exception& e) {
        reportGameError(e.what());
        result = EXIT_FAILURE;
    }
    if (myBasicShader.shaderProgram) glDeleteProgram(myBasicShader.shaderProgram);
    myWindow.Delete();
    return result;
}

#pragma once
#include "Camera.hpp"
#include "Model3D.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <iterator>

namespace gps {

// Comenzile sunt trimise o singura data la apasare, in bucla principala.
enum class SceneAction { Idle, Next, Return, Use };

class ScenePreview {
public:
    ScenePreview() = default;
    ScenePreview(const ScenePreview&) = delete;
    ScenePreview& operator=(const ScenePreview&) = delete;
    ~ScenePreview() {
        active.reset();
        if (shader.shaderProgram != 0) glDeleteProgram(shader.shaderProgram);
    }

    bool isOpen() const { return active != nullptr; }

    void handle(SceneAction action, const glm::vec3& outside) {
        if (action == SceneAction::Idle) return;

        if (action == SceneAction::Return ||
            (action == SceneAction::Use && isOpen())) {
            if (isOpen()) {
                active.reset();
                index = -1;
                std::cout << "[03.4C] Revenire in cartier.\n";
            }
            return;
        }

        if (action == SceneAction::Use) {
            // Distanta fata de fatada din 03.4 si latimea aleii.
            const bool atDoor = outside.x <= -11.65f && outside.x >= -12.60f
                             && glm::abs(outside.z) <= 1.30f;
            if (atDoor && !openScene(storeIndex)) {
                if (openScene(demoIndex)) {
                    std::cout << "[03.4C] Magazin original de proba. Pentru modelul ales exporta in store/.\n";
                } else {
                    std::cout << "[03.4C] Lipseste interiorul din models/scenes/store/.\n";
                }
            }
            return;
        }

        // F6 cauta doar scenele instalate. Prima apasare porneste de la Street.
        const int n = static_cast<int>(std::size(slots));
        for (int step = 1; step <= n; ++step) {
            const int next = (index + step) % n;
            if (next == demoIndex && validFiles("models/scenes/store/")) continue;
            if (next == index) {
                resetView();
                std::cout << "[03.4C] Singura scena disponibila. Camera resetata.\n";
                return;
            }
            if (openScene(next)) return;
        }
        std::cout << "[03.4C] Nicio scena instalata in models/scenes/.\n";
    }

    // Camera separata lasa pozitia, orientarea si stamina din strada intacte.
    Camera camera = startCamera();

    void draw(const glm::mat4& projection) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        shader.useShaderProgram();
        const glm::mat4 view = camera.getViewMatrix();
        const glm::mat4 identity(1.0f);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(identity));
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform1i(bakedLoc, slots[index].baked ? GL_TRUE : GL_FALSE);
        glUniform1i(sceneLoc, index);
        glUniform1i(demoLoc, index == demoIndex ? GL_TRUE : GL_FALSE);
        const GLboolean wasCulling = glIsEnabled(GL_CULL_FACE);
        // Unele decoruri folosesc planuri subtiri, vizibile pe ambele parti.
        glDisable(GL_CULL_FACE);
        active->Draw(shader);
        if (wasCulling) glEnable(GL_CULL_FACE);
    }

private:
    struct Slot { const char* dir; bool baked; };
    static constexpr int storeIndex = 1;
    static constexpr int demoIndex = 12;
    const Slot slots[13] = {
        {"street", false}, {"store", false}, {"corridor", false},
        {"metro", false}, {"backrooms_vr", true}, {"abandoned", false},
        {"levels_01", false}, {"levels_02", false}, {"levels_03", false},
        {"levels_04", false}, {"levels_05", false}, {"levels_06", false},
        {"proba", false}
    };
    Shader shader{};
    std::unique_ptr<Model3D> active;
    int index = -1;
    GLint sceneLoc = -1;
    GLint demoLoc = -1, modelLoc = -1, viewLoc = -1, projLoc = -1, bakedLoc = -1;

    static Camera startCamera() {
        return Camera(glm::vec3(0, 1.65f, 0), glm::vec3(0, 1.65f, -1), glm::vec3(0, 1, 0));
    }
    void resetView() { camera = startCamera(); }

    bool readyShader() {
        if (shader.shaderProgram != 0) return true;
        if (!std::ifstream("shaders/preview.frag") || !std::ifstream("shaders/basic.vert")) {
            std::cerr << "[03.4C] Verifica shaders/preview.frag si shaders/basic.vert.\n";
            return false;
        }
        shader.loadShader("shaders/basic.vert", "shaders/preview.frag");
        GLuint id = shader.shaderProgram;
        GLint linked = 0;
        glGetProgramiv(id, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE) {
            if (id) glDeleteProgram(id);
            shader.shaderProgram = 0;
            return false;
        }
        modelLoc = glGetUniformLocation(id, "model");
        viewLoc  = glGetUniformLocation(id, "view");
        projLoc  = glGetUniformLocation(id, "projection");
        bakedLoc = glGetUniformLocation(id, "baked");
        sceneLoc = glGetUniformLocation(id, "sceneId");
        demoLoc  = glGetUniformLocation(id, "demo");
        return true;
    }

    static bool validFiles(const std::string& path) {
        // Formatul generat de scene_aisle.py. Folosim numai exporturi complete.
        std::ifstream info(path + "scene.txt");
        std::ifstream obj(path + "scene.obj");
        std::ifstream mtl(path + "scene.mtl");
        std::string version, token, name;
        int triangles = 0, groups = 0, maps = 0;
        if (!(info >> version >> triangles >> groups) || version != "AISLE_SCENE_1"
            || triangles < 1 || groups < 1 || !obj || !mtl || obj.peek() == EOF) {
            if (obj || info) std::cerr << "[03.4C] Export incomplet in " << path << '\n';
            return false;
        }
        while (mtl >> token) {
            if (token != "map_Kd" && token != "map_Ks") continue;
            if (!(mtl >> name) || !std::ifstream(path + name, std::ios::binary)) {
                std::cerr << "[03.4C] Textura lipsa " << path << name << '\n';
                return false;
            }
            ++maps;
        }
        if (maps != 2LL * groups) {
            std::cerr << "[03.4C] Verifica materialele din " << path << '\n';
            return false;
        }
        return true;
    }

    bool openScene(int next) {
        std::string path = std::string("models/scenes/") + slots[next].dir + "/";
        // Incarcam aceeasi geometrie o singura data. Varianta HD este optionala.
        if (std::string(slots[next].dir) == "backrooms_vr" &&
            validFiles("models/scenes/backrooms_vr_hd/")) {
            path = "models/scenes/backrooms_vr_hd/";
        }
        if (!validFiles(path) || !readyShader()) return false;
        // Incarcam la cerere. Nu pastram in memorie toate decorurile.
        active = std::make_unique<Model3D>();
        active->LoadModel(path + "scene.obj");
        index = next;
        resetView();
        std::cout << "[03.4C] " << slots[index].dir << " | F6 urmatoarea, F7 cartier\n";
        return true;
    }
};

} // namespace gps

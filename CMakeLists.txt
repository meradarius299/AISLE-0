cmake_minimum_required(VERSION 3.20)
project(OpenGL_Project_Core CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(AISLE_WINDOWS_RELEASE "Build AISLE_0 for distribution with external assets" OFF)
if(AISLE_WINDOWS_RELEASE)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set(glfw_library glfw3_mt)
else()
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    set(glfw_library glfw3)
endif()
add_compile_definitions(GLFW_INCLUDE_NONE NOMINMAX)

include_directories("${CMAKE_SOURCE_DIR}/OpenGL_dev_libs/include")
link_directories("${CMAKE_SOURCE_DIR}/OpenGL_dev_libs/lib")

set(game_sources
        main.cpp
        Shader.cpp
        Camera.cpp
        Player.cpp
        PhoneAudio.cpp
        EnvironmentAudio.cpp
        SkyBox.cpp
        Window.cpp
)

set(asset_sources Model3D.cpp Mesh.cpp tiny_obj_loader.cpp stb_image.cpp)
add_executable(OpenGL_Project_Core ${game_sources} ${asset_sources})

# OBJ parsing and image decoding must finish during the elevator ride, even
# when playing from CLion in Debug. Keep gameplay code fully debuggable.
if(MSVC AND CMAKE_CXX_FLAGS_DEBUG MATCHES "/Ob0 /Od /RTC1")
    # MSVC rejects /RTC1 together with /O2. Scope the default checks to gameplay.
    string(REPLACE "/Ob0 /Od /RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    set_property(SOURCE ${game_sources} APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Debug>:/Ob0;/Od;/RTC1>")
    set_property(SOURCE ${asset_sources} APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Debug>:/O2;/Ob2>")
endif()

target_link_libraries(OpenGL_Project_Core PRIVATE
        ${glfw_library}
        glew32s
        opengl32
        xaudio2
        ole32
)

# In CLion, resources are read from the project directory.
# Also allow launching the .exe next to its asset folders.
if(AISLE_WINDOWS_RELEASE)
    set_target_properties(OpenGL_Project_Core PROPERTIES OUTPUT_NAME AISLE_0)
    target_compile_definitions(OpenGL_Project_Core PRIVATE AISLE_WINDOWS_RELEASE)
    target_link_libraries(OpenGL_Project_Core PRIVATE shell32 uuid)
    target_link_options(OpenGL_Project_Core PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup /Brepro)
else()
    target_compile_definitions(OpenGL_Project_Core PRIVATE AISLE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

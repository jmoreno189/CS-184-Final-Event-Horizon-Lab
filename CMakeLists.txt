cmake_minimum_required(VERSION 3.20)
project(EventHorizonLab VERSION 1.3.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
find_package(OpenGL REQUIRED)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glfw)

FetchContent_Declare(
  glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glm)

set(glew-cmake_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(ONLY_LIBS ON CACHE BOOL "" FORCE)
FetchContent_Declare(
  glew
  GIT_REPOSITORY https://github.com/Perlmint/glew-cmake.git
  GIT_TAG glew-cmake-2.2.0
  GIT_SHALLOW TRUE
)

set(_EHL_SAVED_POLICY_VERSION_MINIMUM "${CMAKE_POLICY_VERSION_MINIMUM}")
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_MakeAvailable(glew)
if(_EHL_SAVED_POLICY_VERSION_MINIMUM)
  set(CMAKE_POLICY_VERSION_MINIMUM "${_EHL_SAVED_POLICY_VERSION_MINIMUM}")
else()
  unset(CMAKE_POLICY_VERSION_MINIMUM)
endif()
unset(_EHL_SAVED_POLICY_VERSION_MINIMUM)

FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.91.9b
  GIT_SHALLOW TRUE
)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
  FetchContent_Populate(imgui)
endif()

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLEW GLEW_STATIC)
target_link_libraries(imgui PUBLIC glfw libglew_static OpenGL::GL)

add_executable(EventHorizonLab
  src/main.cpp
  src/ShaderProgram.cpp
  src/Framebuffer.cpp
  src/GpuTimer.cpp
  src/ImageIO.cpp
  src/Schwarzschild.cpp
  src/BlackHoleRenderer.cpp
  src/TrajectoryRenderer.cpp
  src/Gui.cpp
  src/AudioEngine.cpp
  src/Sonification.cpp
)

target_include_directories(EventHorizonLab PRIVATE src)
target_compile_definitions(EventHorizonLab PRIVATE
  EHL_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
  EHL_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
  GLEW_STATIC
)
target_link_libraries(EventHorizonLab PRIVATE
  OpenGL::GL
  glfw
  libglew_static
  imgui
  glm::glm
)
if(WIN32)
  # miniaudio's WASAPI backend resolves through COM; ole32 is the only
  # import library it needs (everything else it loads dynamically at
  # runtime via LoadLibrary, so no dsound/winmm .lib is required).
  target_link_libraries(EventHorizonLab PRIVATE ole32)
endif()

if(MSVC)
  target_compile_options(EventHorizonLab PRIVATE /W4 /permissive-)
else()
  target_compile_options(EventHorizonLab PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_custom_command(TARGET EventHorizonLab POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/shaders
          $<TARGET_FILE_DIR:EventHorizonLab>/shaders
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/assets
          $<TARGET_FILE_DIR:EventHorizonLab>/assets
  COMMAND ${CMAKE_COMMAND} -E make_directory
          $<TARGET_FILE_DIR:EventHorizonLab>/captures
)

include(CTest)
if(BUILD_TESTING)
  add_executable(EventHorizonPhysicsSmoke
    tests/PhysicsTest.cpp
    src/Schwarzschild.cpp
  )
  target_include_directories(EventHorizonPhysicsSmoke PRIVATE src)
  target_link_libraries(EventHorizonPhysicsSmoke PRIVATE glm::glm)
  if(MSVC)
    target_compile_options(EventHorizonPhysicsSmoke PRIVATE /W4 /permissive-)
  else()
    target_compile_options(EventHorizonPhysicsSmoke PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME EventHorizonPhysicsSmoke COMMAND EventHorizonPhysicsSmoke)
endif()

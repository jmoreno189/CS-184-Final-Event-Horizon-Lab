#pragma once

#include "AppState.h"
#include "Schwarzschild.h"

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>

struct GuiLayout {
  glm::ivec2 imageSize = glm::ivec2(1);
  glm::ivec2 trajectorySize = glm::ivec2(1);
  bool sceneInteractionActive = false;
};

class Gui {
 public:
  static void applyStyle();
  static GuiLayout draw(
      AppState& state,
      GLuint imageTexture,
      GLuint trajectoryTexture,
      const RayPath& selectedPath,
      const RayPath* hoverPath,
      const std::vector<RayPath>& fanPaths,
      std::size_t savedRayCount,
      float framesPerSecond,
      const PerformanceStats& performanceStats,
      int imageRenderWidth,
      int imageRenderHeight);
};

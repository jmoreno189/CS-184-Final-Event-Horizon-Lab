#pragma once

#include "AppState.h"
#include "Framebuffer.h"
#include "Schwarzschild.h"
#include "ShaderProgram.h"

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>

class TrajectoryRenderer {
 public:
  TrajectoryRenderer();
  ~TrajectoryRenderer();

  TrajectoryRenderer(const TrajectoryRenderer&) = delete;
  TrajectoryRenderer& operator=(const TrajectoryRenderer&) = delete;

  void resize(int width, int height);
  void render(
      const AppState& state,
      const RayPath& selectedPath,
      const RayPath* hoverPath,
      const std::vector<RayPath>& fanPaths,
      const std::vector<RayPath>& savedPaths);

  GLuint texture() const { return framebuffer_.texture(); }
  int width() const { return framebuffer_.width(); }
  int height() const { return framebuffer_.height(); }

 private:
  struct Vertex {
    glm::vec3 position;
    glm::vec4 color;
    glm::vec2 ribbonUv = glm::vec2(0.0f);
    float ribbon = 0.0f;
  };

  Framebuffer framebuffer_{false, true};
  ShaderProgram shader_;
  GLuint vao_ = 0;
  GLuint vbo_ = 0;
  glm::vec3 currentEye_ = glm::vec3(0.0f, 0.0f, 30.0f);
  float currentVerticalFov_ = 43.0f;

  void draw(GLenum mode, const std::vector<Vertex>& vertices, float lineWidth = 1.0f);
  void drawWorldBase(const AppState& state);
  void drawPhotonMode(
      const AppState& state,
      const RayPath& selectedPath,
      const RayPath* hoverPath,
      const std::vector<RayPath>& fanPaths,
      const std::vector<RayPath>& savedPaths);
  void drawCurvatureMode(const AppState& state);
  void drawFlammMode(const AppState& state);
  void drawDartboardMode(
      const AppState& state,
      const RayPath& selectedPath,
      const std::vector<RayPath>& savedPaths);

  static std::vector<Vertex> pathVertices(
      const RayPath& path,
      float startProgress,
      float endProgress,
      const glm::vec4& color,
      bool fadeTrail);
  std::vector<Vertex> ribbonVertices(
      const RayPath& path,
      float startProgress,
      float endProgress,
      const glm::vec4& color,
      bool fadeTrail,
      float widthPixels) const;
  static void appendSphere(
      std::vector<Vertex>& vertices,
      float radius,
      const glm::vec4& color,
      int latitudeSegments,
      int longitudeSegments);
  static void appendAnnulus(
      std::vector<Vertex>& vertices,
      float innerRadius,
      float outerRadius,
      const glm::vec4& color,
      int segments);
  static void appendCircle(
      std::vector<Vertex>& vertices,
      float radius,
      int plane,
      const glm::vec4& color,
      int segments);
  static void appendGrid(std::vector<Vertex>& vertices, float extent, float spacing);
  static void appendMarker(
      std::vector<Vertex>& vertices,
      const glm::vec3& position,
      float size,
      const glm::vec4& color);
  static void appendDartboard(
      std::vector<Vertex>& vertices,
      const TargetFrame& target,
      float radius,
      float bullseyeFraction);
  static void appendCurvatureSlice(
      std::vector<Vertex>& triangles,
      std::vector<Vertex>& wire,
      const AppState& state);
  static void appendFlammSurface(
      std::vector<Vertex>& triangles,
      std::vector<Vertex>& wire,
      const AppState& state);
  static glm::vec4 outcomeColor(RayOutcome outcome, float alpha = 1.0f);
};

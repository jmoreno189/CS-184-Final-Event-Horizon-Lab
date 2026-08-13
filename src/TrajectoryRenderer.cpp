#include "TrajectoryRenderer.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace {
constexpr float kPi = 3.14159265358979323846f;

std::string shaderFile(const char* name) {
  return std::string(EHL_SHADER_DIR) + "/" + name;
}

glm::vec4 curvatureColor(float value, float alpha = 1.0f) {
  const float t = std::clamp(value, 0.0f, 1.0f);
  const glm::vec3 low(0.025f, 0.10f, 0.32f);
  const glm::vec3 middle(0.45f, 0.08f, 0.78f);
  const glm::vec3 high(1.0f, 0.55f, 0.08f);
  const glm::vec3 color = t < 0.55f
      ? glm::mix(low, middle, t / 0.55f)
      : glm::mix(middle, high, (t - 0.55f) / 0.45f);
  return glm::vec4(color, alpha);
}
}  // namespace

TrajectoryRenderer::TrajectoryRenderer()
    : shader_(shaderFile("trajectory.vert"), shaderFile("trajectory.frag")) {
  glGenVertexArrays(1, &vao_);
  glGenBuffers(1, &vbo_);

  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(
      0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void*>(offsetof(Vertex, position)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(
      1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void*>(offsetof(Vertex, color)));
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(
      2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void*>(offsetof(Vertex, ribbonUv)));
  glEnableVertexAttribArray(3);
  glVertexAttribPointer(
      3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
      reinterpret_cast<void*>(offsetof(Vertex, ribbon)));
  glBindVertexArray(0);
}

TrajectoryRenderer::~TrajectoryRenderer() {
  if (vbo_ != 0) {
    glDeleteBuffers(1, &vbo_);
  }
  if (vao_ != 0) {
    glDeleteVertexArrays(1, &vao_);
  }
}

void TrajectoryRenderer::resize(int width, int height) {
  framebuffer_.resize(width, height);
}

void TrajectoryRenderer::render(
    const AppState& state,
    const RayPath& selectedPath,
    const RayPath* hoverPath,
    const std::vector<RayPath>& fanPaths,
    const std::vector<RayPath>& savedPaths) {
  framebuffer_.bind();
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glClearColor(0.006f, 0.008f, 0.018f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  const float aspect = static_cast<float>(framebuffer_.width()) /
                       static_cast<float>(std::max(framebuffer_.height(), 1));
  const float cosPitch = std::cos(state.trajectoryView.pitch);
  const glm::vec3 eye = state.trajectoryView.distance * glm::vec3(
      cosPitch * std::cos(state.trajectoryView.yaw),
      std::sin(state.trajectoryView.pitch),
      cosPitch * std::sin(state.trajectoryView.yaw));
  currentEye_ = eye;
  currentVerticalFov_ = 43.0f;
  const glm::mat4 projection = glm::perspective(glm::radians(currentVerticalFov_), aspect, 0.05f, 300.0f);
  const glm::mat4 view = glm::lookAt(eye, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

  shader_.use();
  shader_.setMat4("uViewProjection", projection * view);

  switch (state.trajectoryView.mode) {
    case RightViewMode::CurvatureSlice:
      drawCurvatureMode(state);
      break;
    case RightViewMode::FlammEmbedding:
      drawFlammMode(state);
      break;
    case RightViewMode::DartboardArena:
      drawWorldBase(state);
      drawDartboardMode(state, selectedPath, savedPaths);
      break;
    case RightViewMode::PhotonTrajectory:
    default:
      drawWorldBase(state);
      drawPhotonMode(state, selectedPath, hoverPath, fanPaths, savedPaths);
      break;
  }

  glDisable(GL_BLEND);
  Framebuffer::bindDefault();
}

void TrajectoryRenderer::drawWorldBase(const AppState& state) {
  std::vector<Vertex> opaqueGeometry;
  appendSphere(
      opaqueGeometry,
      2.0f * state.integrator.mass,
      glm::vec4(0.001f, 0.001f, 0.004f, 1.0f),
      24,
      48);
  draw(GL_TRIANGLES, opaqueGeometry);

  if (state.disk.enabled) {
    std::vector<Vertex> diskGeometry;
    appendAnnulus(
        diskGeometry,
        state.disk.innerRadius,
        state.disk.outerRadius,
        glm::vec4(1.0f, 0.18f, 0.025f, 0.12f),
        160);
    draw(GL_TRIANGLES, diskGeometry);
  }

  if (state.game.enabled) {
    std::vector<Vertex> targetGeometry;
    appendDartboard(
        targetGeometry,
        SchwarzschildTracer::targetFrame(state),
        state.game.targetRadius,
        state.game.bullseyeFraction);
    draw(GL_TRIANGLES, targetGeometry);
  }

  if (state.trajectoryView.showGuides) {
    std::vector<Vertex> guideLines;
    appendGrid(guideLines, std::max(18.0f, state.disk.outerRadius + 3.0f), 2.0f);
    appendCircle(
        guideLines,
        2.0f * state.integrator.mass,
        0,
        glm::vec4(1.0f, 0.12f, 0.08f, 0.95f),
        144);
    appendCircle(
        guideLines,
        2.0f * state.integrator.mass,
        1,
        glm::vec4(1.0f, 0.12f, 0.08f, 0.55f),
        144);
    appendCircle(
        guideLines,
        2.0f * state.integrator.mass,
        2,
        glm::vec4(1.0f, 0.12f, 0.08f, 0.55f),
        144);
    appendCircle(
        guideLines,
        3.0f * state.integrator.mass,
        0,
        glm::vec4(0.10f, 0.76f, 1.0f, 0.88f),
        180);
    appendMarker(
        guideLines,
        SchwarzschildTracer::cameraPosition(state.camera),
        0.42f,
        glm::vec4(0.95f, 0.98f, 1.0f, 1.0f));
    draw(GL_LINES, guideLines, 1.2f);
  }
}

void TrajectoryRenderer::drawPhotonMode(
    const AppState& state,
    const RayPath& selectedPath,
    const RayPath* hoverPath,
    const std::vector<RayPath>& fanPaths,
    const std::vector<RayPath>& savedPaths) {
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);

  if (state.trajectoryView.showSavedRays) {
    for (const RayPath& path : savedPaths) {
      const glm::vec4 color = outcomeColor(path.diagnostics.outcome, 0.25f);
      draw(GL_TRIANGLES, ribbonVertices(path, 0.0f, 1.0f, color, false, 2.2f));
    }
  }

  for (const RayPath& path : fanPaths) {
    const glm::vec4 color = outcomeColor(path.diagnostics.outcome, 0.16f);
    draw(GL_TRIANGLES, ribbonVertices(path, 0.0f, 1.0f, color, false, 1.4f));
  }

  if (hoverPath != nullptr && state.inspector.hoverPreview) {
    draw(
        GL_TRIANGLES,
        ribbonVertices(
            *hoverPath,
            0.0f,
            1.0f,
            glm::vec4(0.72f, 0.90f, 1.0f, 0.28f),
            false,
            2.0f));
  }

  if (selectedPath.points.size() >= 2) {
    float start = 0.0f;
    float end = 1.0f;
    const bool animated = state.animation.enabled && state.animation.showInTrajectoryView;
    if (animated) {
      end = state.animation.progress;
      start = std::max(0.0f, end - state.animation.trailFraction);
    }

    const glm::vec4 color = outcomeColor(selectedPath.diagnostics.outcome, 1.0f);
    glm::vec4 glowColor(color.r, color.g, color.b, 0.18f);
    draw(
        GL_TRIANGLES,
        ribbonVertices(selectedPath, start, end, glowColor, animated, 10.0f));
    draw(
        GL_TRIANGLES,
        ribbonVertices(selectedPath, start, end, color, animated, 3.2f));

    if (state.animation.showHead && (!animated || end > 0.0f)) {
      const glm::vec3 headPosition = selectedPath.sampleProgress(end);
      std::vector<Vertex> head;
      head.push_back({headPosition, glm::vec4(1.0f, 0.96f, 0.72f, 1.0f)});
      glPointSize(state.animation.headSize + 5.0f);
      draw(GL_POINTS, head);
    }

    if (state.inspector.showSamplePoints) {
      std::vector<Vertex> points;
      for (std::size_t i = 0; i < selectedPath.points.size(); i += 8) {
        points.push_back({selectedPath.points[i], glm::vec4(color.r, color.g, color.b, 0.80f)});
      }
      glPointSize(3.0f);
      draw(GL_POINTS, points);
    }
  }

  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  if (selectedPath.hasHitPosition) {
    std::vector<Vertex> marker;
    appendMarker(
        marker,
        selectedPath.hitPosition,
        0.30f,
        selectedPath.hitTarget
            ? glm::vec4(0.20f, 1.0f, 0.55f, 1.0f)
            : glm::vec4(1.0f, 0.92f, 0.32f, 1.0f));
    draw(GL_LINES, marker, 2.0f);
  }
}

void TrajectoryRenderer::drawCurvatureMode(const AppState& state) {
  std::vector<Vertex> triangles;
  std::vector<Vertex> wire;
  appendCurvatureSlice(triangles, wire, state);
  draw(GL_TRIANGLES, triangles);
  if (state.curvature.wireframe) {
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    draw(GL_LINES, wire, 1.0f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  }

  std::vector<Vertex> horizon;
  appendSphere(
      horizon,
      2.0f * state.integrator.mass,
      glm::vec4(0.002f, 0.002f, 0.006f, 1.0f),
      22,
      42);
  draw(GL_TRIANGLES, horizon);
}

void TrajectoryRenderer::drawFlammMode(const AppState& state) {
  std::vector<Vertex> triangles;
  std::vector<Vertex> wire;
  appendFlammSurface(triangles, wire, state);
  draw(GL_TRIANGLES, triangles);
  if (state.curvature.wireframe) {
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    draw(GL_LINES, wire, 1.0f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  }

  std::vector<Vertex> throat;
  appendCircle(
      throat,
      2.0f * state.integrator.mass,
      0,
      glm::vec4(1.0f, 0.26f, 0.08f, 1.0f),
      180);
  draw(GL_LINES, throat, 2.0f);
}

void TrajectoryRenderer::drawDartboardMode(
    const AppState& state,
    const RayPath& selectedPath,
    const std::vector<RayPath>& savedPaths) {
  for (const RayPath& path : savedPaths) {
    const std::vector<Vertex> ray = pathVertices(
        path, 0.0f, 1.0f, outcomeColor(path.diagnostics.outcome, 0.28f), false);
    draw(GL_LINE_STRIP, ray, 1.2f);
  }
  drawPhotonMode(state, selectedPath, nullptr, {}, {});
}

std::vector<TrajectoryRenderer::Vertex> TrajectoryRenderer::pathVertices(
    const RayPath& path,
    float startProgress,
    float endProgress,
    const glm::vec4& color,
    bool fadeTrail) {
  std::vector<Vertex> vertices;
  if (path.points.size() < 2 || path.totalLength <= 1.0e-8f ||
      path.cumulativeLength.size() != path.points.size()) {
    return vertices;
  }

  startProgress = std::clamp(startProgress, 0.0f, 1.0f);
  endProgress = std::clamp(endProgress, startProgress, 1.0f);
  if (endProgress <= startProgress + 1.0e-6f) {
    return vertices;
  }

  vertices.push_back({path.sampleProgress(startProgress), glm::vec4(color.r, color.g, color.b, fadeTrail ? 0.0f : color.a)});
  for (std::size_t i = 1; i + 1 < path.points.size(); ++i) {
    const float progress = path.cumulativeLength[i] / path.totalLength;
    if (progress <= startProgress || progress >= endProgress) {
      continue;
    }
    const float fade = fadeTrail
        ? std::clamp((progress - startProgress) / std::max(endProgress - startProgress, 1.0e-6f), 0.0f, 1.0f)
        : 1.0f;
    vertices.push_back({path.points[i], glm::vec4(color.r, color.g, color.b, color.a * fade)});
  }
  vertices.push_back({path.sampleProgress(endProgress), color});
  return vertices;
}


std::vector<TrajectoryRenderer::Vertex> TrajectoryRenderer::ribbonVertices(
    const RayPath& path,
    float startProgress,
    float endProgress,
    const glm::vec4& color,
    bool fadeTrail,
    float widthPixels) const {
  const std::vector<Vertex> centers =
      pathVertices(path, startProgress, endProgress, color, fadeTrail);
  std::vector<Vertex> ribbon;
  if (centers.size() < 2 || framebuffer_.height() <= 0) {
    return ribbon;
  }

  struct Pair {
    Vertex left;
    Vertex right;
  };
  std::vector<Pair> pairs;
  pairs.reserve(centers.size());
  const float tangentScale =
      2.0f * std::tan(glm::radians(currentVerticalFov_) * 0.5f) /
      static_cast<float>(framebuffer_.height());

  for (std::size_t i = 0; i < centers.size(); ++i) {
    const glm::vec3 previous = centers[i == 0 ? 0 : i - 1].position;
    const glm::vec3 next = centers[i + 1 < centers.size() ? i + 1 : i].position;
    glm::vec3 tangent = next - previous;
    if (glm::dot(tangent, tangent) < 1.0e-10f) {
      tangent = glm::vec3(1.0f, 0.0f, 0.0f);
    } else {
      tangent = glm::normalize(tangent);
    }
    glm::vec3 viewDirection = currentEye_ - centers[i].position;
    const float distance = std::max(glm::length(viewDirection), 0.05f);
    viewDirection /= distance;
    glm::vec3 side = glm::cross(tangent, viewDirection);
    if (glm::dot(side, side) < 1.0e-8f) {
      side = glm::cross(tangent, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    if (glm::dot(side, side) < 1.0e-8f) {
      side = glm::vec3(1.0f, 0.0f, 0.0f);
    } else {
      side = glm::normalize(side);
    }

    const float halfWidth = 0.5f * widthPixels * tangentScale * distance;
    const float progress = centers.size() > 1
        ? static_cast<float>(i) / static_cast<float>(centers.size() - 1)
        : 1.0f;
    Pair pair;
    pair.left = {
        centers[i].position - halfWidth * side,
        centers[i].color,
        glm::vec2(-1.0f, progress),
        1.0f};
    pair.right = {
        centers[i].position + halfWidth * side,
        centers[i].color,
        glm::vec2(1.0f, progress),
        1.0f};
    pairs.push_back(pair);
  }

  ribbon.reserve((pairs.size() - 1) * 6);
  for (std::size_t i = 0; i + 1 < pairs.size(); ++i) {
    ribbon.push_back(pairs[i].left);
    ribbon.push_back(pairs[i].right);
    ribbon.push_back(pairs[i + 1].right);
    ribbon.push_back(pairs[i].left);
    ribbon.push_back(pairs[i + 1].right);
    ribbon.push_back(pairs[i + 1].left);
  }
  return ribbon;
}

void TrajectoryRenderer::draw(
    GLenum mode, const std::vector<Vertex>& vertices, float lineWidth) {
  if (vertices.empty()) {
    return;
  }
  if (mode == GL_LINES || mode == GL_LINE_STRIP) {
    glLineWidth(lineWidth);
  }
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(
      GL_ARRAY_BUFFER,
      static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
      vertices.data(),
      GL_STREAM_DRAW);
  glDrawArrays(mode, 0, static_cast<GLsizei>(vertices.size()));
  glBindVertexArray(0);
}

void TrajectoryRenderer::appendSphere(
    std::vector<Vertex>& vertices,
    float radius,
    const glm::vec4& color,
    int latitudeSegments,
    int longitudeSegments) {
  for (int latitude = 0; latitude < latitudeSegments; ++latitude) {
    const float theta0 = kPi * static_cast<float>(latitude) /
                         static_cast<float>(latitudeSegments);
    const float theta1 = kPi * static_cast<float>(latitude + 1) /
                         static_cast<float>(latitudeSegments);
    for (int longitude = 0; longitude < longitudeSegments; ++longitude) {
      const float phi0 = 2.0f * kPi * static_cast<float>(longitude) /
                         static_cast<float>(longitudeSegments);
      const float phi1 = 2.0f * kPi * static_cast<float>(longitude + 1) /
                         static_cast<float>(longitudeSegments);

      auto position = [radius](float theta, float phi) {
        return radius * glm::vec3(
            std::sin(theta) * std::cos(phi),
            std::cos(theta),
            std::sin(theta) * std::sin(phi));
      };

      const glm::vec3 p00 = position(theta0, phi0);
      const glm::vec3 p01 = position(theta0, phi1);
      const glm::vec3 p10 = position(theta1, phi0);
      const glm::vec3 p11 = position(theta1, phi1);
      vertices.push_back({p00, color});
      vertices.push_back({p10, color});
      vertices.push_back({p11, color});
      vertices.push_back({p00, color});
      vertices.push_back({p11, color});
      vertices.push_back({p01, color});
    }
  }
}

void TrajectoryRenderer::appendAnnulus(
    std::vector<Vertex>& vertices,
    float innerRadius,
    float outerRadius,
    const glm::vec4& color,
    int segments) {
  for (int segment = 0; segment < segments; ++segment) {
    const float phi0 = 2.0f * kPi * static_cast<float>(segment) /
                       static_cast<float>(segments);
    const float phi1 = 2.0f * kPi * static_cast<float>(segment + 1) /
                       static_cast<float>(segments);
    const glm::vec3 i0(innerRadius * std::cos(phi0), 0.0f, innerRadius * std::sin(phi0));
    const glm::vec3 i1(innerRadius * std::cos(phi1), 0.0f, innerRadius * std::sin(phi1));
    const glm::vec3 o0(outerRadius * std::cos(phi0), 0.0f, outerRadius * std::sin(phi0));
    const glm::vec3 o1(outerRadius * std::cos(phi1), 0.0f, outerRadius * std::sin(phi1));
    vertices.push_back({i0, color});
    vertices.push_back({o0, color});
    vertices.push_back({o1, color});
    vertices.push_back({i0, color});
    vertices.push_back({o1, color});
    vertices.push_back({i1, color});
  }
}

void TrajectoryRenderer::appendCircle(
    std::vector<Vertex>& vertices,
    float radius,
    int plane,
    const glm::vec4& color,
    int segments) {
  for (int segment = 0; segment < segments; ++segment) {
    const float phi0 = 2.0f * kPi * static_cast<float>(segment) /
                       static_cast<float>(segments);
    const float phi1 = 2.0f * kPi * static_cast<float>(segment + 1) /
                       static_cast<float>(segments);
    glm::vec3 p0;
    glm::vec3 p1;
    if (plane == 0) {
      p0 = glm::vec3(radius * std::cos(phi0), 0.0f, radius * std::sin(phi0));
      p1 = glm::vec3(radius * std::cos(phi1), 0.0f, radius * std::sin(phi1));
    } else if (plane == 1) {
      p0 = glm::vec3(radius * std::cos(phi0), radius * std::sin(phi0), 0.0f);
      p1 = glm::vec3(radius * std::cos(phi1), radius * std::sin(phi1), 0.0f);
    } else {
      p0 = glm::vec3(0.0f, radius * std::cos(phi0), radius * std::sin(phi0));
      p1 = glm::vec3(0.0f, radius * std::cos(phi1), radius * std::sin(phi1));
    }
    vertices.push_back({p0, color});
    vertices.push_back({p1, color});
  }
}

void TrajectoryRenderer::appendGrid(
    std::vector<Vertex>& vertices, float extent, float spacing) {
  const glm::vec4 color(0.18f, 0.23f, 0.34f, 0.34f);
  const int steps = static_cast<int>(extent / spacing);
  for (int i = -steps; i <= steps; ++i) {
    const float coordinate = static_cast<float>(i) * spacing;
    vertices.push_back({glm::vec3(-extent, 0.0f, coordinate), color});
    vertices.push_back({glm::vec3(extent, 0.0f, coordinate), color});
    vertices.push_back({glm::vec3(coordinate, 0.0f, -extent), color});
    vertices.push_back({glm::vec3(coordinate, 0.0f, extent), color});
  }
}

void TrajectoryRenderer::appendMarker(
    std::vector<Vertex>& vertices,
    const glm::vec3& position,
    float size,
    const glm::vec4& color) {
  vertices.push_back({position - glm::vec3(size, 0.0f, 0.0f), color});
  vertices.push_back({position + glm::vec3(size, 0.0f, 0.0f), color});
  vertices.push_back({position - glm::vec3(0.0f, size, 0.0f), color});
  vertices.push_back({position + glm::vec3(0.0f, size, 0.0f), color});
  vertices.push_back({position - glm::vec3(0.0f, 0.0f, size), color});
  vertices.push_back({position + glm::vec3(0.0f, 0.0f, size), color});
}

void TrajectoryRenderer::appendDartboard(
    std::vector<Vertex>& vertices,
    const TargetFrame& target,
    float radius,
    float bullseyeFraction) {
  constexpr int sectors = 20;
  const float bands[] = {0.0f, bullseyeFraction, 0.22f, 0.52f, 0.84f, 1.0f};
  for (int band = 0; band < 5; ++band) {
    for (int sector = 0; sector < sectors; ++sector) {
      const float phi0 = 2.0f * kPi * static_cast<float>(sector) / sectors;
      const float phi1 = 2.0f * kPi * static_cast<float>(sector + 1) / sectors;
      const float r0 = radius * bands[band];
      const float r1 = radius * bands[band + 1];
      auto world = [&](float r, float phi) {
        return target.center + r * (std::cos(phi) * target.right + std::sin(phi) * target.up);
      };
      const glm::vec3 p00 = world(r0, phi0);
      const glm::vec3 p01 = world(r0, phi1);
      const glm::vec3 p10 = world(r1, phi0);
      const glm::vec3 p11 = world(r1, phi1);

      glm::vec4 color;
      if (band == 0) {
        color = glm::vec4(1.0f, 0.04f, 0.02f, 0.96f);
      } else if (band == 1) {
        color = glm::vec4(0.02f, 0.92f, 0.66f, 0.92f);
      } else if (band == 3) {
        color = (sector % 2 == 0)
            ? glm::vec4(1.0f, 0.05f, 0.02f, 0.94f)
            : glm::vec4(0.02f, 0.72f, 0.80f, 0.94f);
      } else {
        color = (sector % 2 == 0)
            ? glm::vec4(0.78f, 0.66f, 0.45f, 0.88f)
            : glm::vec4(0.018f, 0.024f, 0.035f, 0.92f);
      }
      vertices.push_back({p00, color});
      vertices.push_back({p10, color});
      vertices.push_back({p11, color});
      vertices.push_back({p00, color});
      vertices.push_back({p11, color});
      vertices.push_back({p01, color});
    }
  }
}

void TrajectoryRenderer::appendCurvatureSlice(
    std::vector<Vertex>& triangles,
    std::vector<Vertex>& wire,
    const AppState& state) {
  const int resolution = state.curvature.resolution;
  const float extent = state.curvature.extent;
  const float horizon = 2.0f * state.integrator.mass;

  auto sample = [&](int ix, int iy) {
    const float x = -extent + 2.0f * extent * static_cast<float>(ix) / resolution;
    const float y = -extent + 2.0f * extent * static_cast<float>(iy) / resolution;
    const float r = std::sqrt(x * x + y * y + state.curvature.sliceZ * state.curvature.sliceZ);
    const float safeR = std::max(r, horizon * 1.01f);
    const float normalizedK = std::clamp(std::pow(horizon / safeR, 6.0f), 0.0f, 1.0f);
    const float displacement = state.curvature.heightScale * 4.0f * normalizedK;
    return Vertex{
        glm::vec3(x, y, state.curvature.sliceZ + displacement),
        curvatureColor(normalizedK, r <= horizon ? 0.04f : 0.84f)};
  };

  for (int y = 0; y < resolution; ++y) {
    for (int x = 0; x < resolution; ++x) {
      const Vertex p00 = sample(x, y);
      const Vertex p10 = sample(x + 1, y);
      const Vertex p01 = sample(x, y + 1);
      const Vertex p11 = sample(x + 1, y + 1);
      triangles.push_back(p00);
      triangles.push_back(p10);
      triangles.push_back(p11);
      triangles.push_back(p00);
      triangles.push_back(p11);
      triangles.push_back(p01);

      if ((x % 3) == 0 || (y % 3) == 0) {
        const glm::vec4 lineColor(0.25f, 0.75f, 1.0f, 0.20f);
        wire.push_back({p00.position, lineColor});
        wire.push_back({p10.position, lineColor});
        wire.push_back({p00.position, lineColor});
        wire.push_back({p01.position, lineColor});
      }
    }
  }
}

void TrajectoryRenderer::appendFlammSurface(
    std::vector<Vertex>& triangles,
    std::vector<Vertex>& wire,
    const AppState& state) {
  const int radialSegments = std::max(state.curvature.resolution / 2, 18);
  const int angularSegments = 96;
  const float mass = state.integrator.mass;
  const float minimumRadius = 2.0f * mass * 1.012f;
  const float maximumRadius = state.curvature.extent;
  const int sheets = state.curvature.upperAndLowerFlamm ? 2 : 1;

  for (int sheet = 0; sheet < sheets; ++sheet) {
    const float sign = sheet == 0 ? 1.0f : -1.0f;
    for (int radial = 0; radial < radialSegments; ++radial) {
      const float t0 = static_cast<float>(radial) / radialSegments;
      const float t1 = static_cast<float>(radial + 1) / radialSegments;
      const float r0 = glm::mix(minimumRadius, maximumRadius, t0 * t0);
      const float r1 = glm::mix(minimumRadius, maximumRadius, t1 * t1);
      const float z0 = sign * state.curvature.heightScale *
                       0.55f * 2.0f * std::sqrt(std::max(2.0f * mass * (r0 - 2.0f * mass), 0.0f));
      const float z1 = sign * state.curvature.heightScale *
                       0.55f * 2.0f * std::sqrt(std::max(2.0f * mass * (r1 - 2.0f * mass), 0.0f));
      for (int angular = 0; angular < angularSegments; ++angular) {
        const float p0 = 2.0f * kPi * static_cast<float>(angular) / angularSegments;
        const float p1 = 2.0f * kPi * static_cast<float>(angular + 1) / angularSegments;
        const glm::vec3 a(r0 * std::cos(p0), z0, r0 * std::sin(p0));
        const glm::vec3 b(r1 * std::cos(p0), z1, r1 * std::sin(p0));
        const glm::vec3 c(r1 * std::cos(p1), z1, r1 * std::sin(p1));
        const glm::vec3 d(r0 * std::cos(p1), z0, r0 * std::sin(p1));
        const glm::vec4 color0 = curvatureColor(std::pow(minimumRadius / r0, 2.0f), 0.76f);
        const glm::vec4 color1 = curvatureColor(std::pow(minimumRadius / r1, 2.0f), 0.76f);
        triangles.push_back({a, color0});
        triangles.push_back({b, color1});
        triangles.push_back({c, color1});
        triangles.push_back({a, color0});
        triangles.push_back({c, color1});
        triangles.push_back({d, color0});

        if ((angular % 8) == 0 || (radial % 3) == 0) {
          const glm::vec4 lineColor(0.36f, 0.82f, 1.0f, 0.24f);
          wire.push_back({a, lineColor});
          wire.push_back({b, lineColor});
          wire.push_back({a, lineColor});
          wire.push_back({d, lineColor});
        }
      }
    }
  }
}

glm::vec4 TrajectoryRenderer::outcomeColor(RayOutcome outcome, float alpha) {
  switch (outcome) {
    case RayOutcome::Escaped:
      return glm::vec4(0.20f, 0.82f, 1.0f, alpha);
    case RayOutcome::Captured:
      return glm::vec4(1.0f, 0.16f, 0.10f, alpha);
    case RayOutcome::DiskHit:
      return glm::vec4(1.0f, 0.68f, 0.12f, alpha);
    case RayOutcome::TargetHit:
      return glm::vec4(0.12f, 1.0f, 0.52f, alpha);
    case RayOutcome::StepLimit:
    default:
      return glm::vec4(0.78f, 0.48f, 1.0f, alpha);
  }
}

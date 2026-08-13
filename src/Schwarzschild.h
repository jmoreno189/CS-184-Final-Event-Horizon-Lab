#pragma once

#include "AppState.h"

#include <glm/glm.hpp>
#include <vector>

enum class RayOutcome {
  Escaped,
  Captured,
  DiskHit,
  TargetHit,
  StepLimit
};

struct RayDiagnostics {
  RayOutcome outcome = RayOutcome::StepLimit;
  int steps = 0;
  double minimumRadius = 0.0;
  double windingTurns = 0.0;
  double impactParameter = 0.0;
  double maximumNullError = 0.0;
  double relativeEnergyDrift = 0.0;
  double relativeAngularMomentumDrift = 0.0;
  bool crossedDisk = false;
};

struct RayPath {
  std::vector<glm::vec3> points;
  std::vector<float> cumulativeLength;
  RayDiagnostics diagnostics;
  glm::vec3 hitPosition = glm::vec3(0.0f);
  glm::vec2 targetLocal = glm::vec2(0.0f);
  glm::vec3 finalDirection = glm::vec3(0.0f, 0.0f, 1.0f);
  float totalLength = 0.0f;
  bool hasHitPosition = false;
  bool hitTarget = false;

  void rebuildArcLength();
  glm::vec3 sampleProgress(float progress) const;
};

struct TargetFrame {
  glm::vec3 center = glm::vec3(0.0f, 0.0f, -18.0f);
  glm::vec3 normal = glm::vec3(0.0f, 0.0f, 1.0f);
  glm::vec3 right = glm::vec3(1.0f, 0.0f, 0.0f);
  glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
};

class SchwarzschildTracer {
 public:
  static RayPath trace(const AppState& state, const glm::vec2& uv, float aspect);
  static glm::vec3 cameraPosition(const CameraSettings& camera);
  static glm::vec3 cameraRayDirection(
      const CameraSettings& camera, const glm::vec2& uv, float aspect);
  static TargetFrame targetFrame(const AppState& state);
  static int scoreTargetHit(const AppState& state, const RayPath& path);
  static const char* outcomeName(RayOutcome outcome);

 private:
  struct RayPlane {
    glm::dvec3 radial0 = glm::dvec3(1.0, 0.0, 0.0);
    glm::dvec3 tangent0 = glm::dvec3(0.0, 0.0, 1.0);
  };

  struct State {
    double t = 0.0;
    double r = 1.0;
    double phi = 0.0;
    double vt = 0.0;
    double vr = 0.0;
    double vphi = 0.0;
  };

  struct Derivative {
    double t = 0.0;
    double r = 0.0;
    double phi = 0.0;
    double vt = 0.0;
    double vr = 0.0;
    double vphi = 0.0;
  };

  static State initialState(
      const AppState& app,
      const glm::vec2& uv,
      float aspect,
      RayPlane& plane);
  static Derivative derivative(const State& state, double mass);
  static State rk4(const State& state, double h, double mass);
  static State add(const State& state, const Derivative& derivative, double scale);
  static glm::dvec3 toCartesian(const State& state, const RayPlane& plane);
  static double nullConstraint(const State& state, double mass);
  static double energy(const State& state, double mass);
  static double angularMomentumSquared(const State& state);
};

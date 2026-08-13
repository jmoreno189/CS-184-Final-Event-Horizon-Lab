#include "Schwarzschild.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double kPi = 3.1415926535897932384626433832795;

bool segmentTargetIntersection(
    const glm::dvec3& p0,
    const glm::dvec3& p1,
    const TargetFrame& target,
    float radius,
    glm::dvec3& hit,
    glm::dvec2& local) {
  const glm::dvec3 delta = p1 - p0;
  const double denominator = glm::dot(delta, glm::dvec3(target.normal));
  if (std::abs(denominator) < 1.0e-11) {
    return false;
  }
  const double t = glm::dot(glm::dvec3(target.center) - p0, glm::dvec3(target.normal)) /
                   denominator;
  if (t < 0.0 || t > 1.0) {
    return false;
  }
  hit = p0 + t * delta;
  const glm::dvec3 offset = hit - glm::dvec3(target.center);
  local = glm::dvec2(
      glm::dot(offset, glm::dvec3(target.right)),
      glm::dot(offset, glm::dvec3(target.up)));
  return glm::length(local) <= static_cast<double>(radius);
}
}  // namespace

void RayPath::rebuildArcLength() {
  cumulativeLength.assign(points.size(), 0.0f);
  for (std::size_t i = 1; i < points.size(); ++i) {
    cumulativeLength[i] = cumulativeLength[i - 1] + glm::length(points[i] - points[i - 1]);
  }
  totalLength = cumulativeLength.empty() ? 0.0f : cumulativeLength.back();
  if (points.size() >= 2) {
    const glm::vec3 delta = points.back() - points[points.size() - 2];
    if (glm::dot(delta, delta) > 1.0e-12f) {
      finalDirection = glm::normalize(delta);
    }
  }
}

glm::vec3 RayPath::sampleProgress(float progress) const {
  if (points.empty()) {
    return glm::vec3(0.0f);
  }
  if (points.size() == 1 || cumulativeLength.size() != points.size() || totalLength <= 1.0e-8f) {
    return points.front();
  }
  const float target = std::clamp(progress, 0.0f, 1.0f) * totalLength;
  const auto upper = std::lower_bound(cumulativeLength.begin(), cumulativeLength.end(), target);
  if (upper == cumulativeLength.begin()) {
    return points.front();
  }
  if (upper == cumulativeLength.end()) {
    return points.back();
  }
  const std::size_t index = static_cast<std::size_t>(upper - cumulativeLength.begin());
  const float a = cumulativeLength[index - 1];
  const float b = cumulativeLength[index];
  const float t = (target - a) / std::max(b - a, 1.0e-8f);
  return glm::mix(points[index - 1], points[index], t);
}

RayPath SchwarzschildTracer::trace(const AppState& app, const glm::vec2& uv, float aspect) {
  RayPath path;
  const double mass = static_cast<double>(app.integrator.mass);
  const double horizon = 2.0 * mass;
  const double captureRadius = horizon * 1.01;
  const TargetFrame target = targetFrame(app);

  RayPlane plane;
  State current = initialState(app, uv, aspect, plane);
  const double initialPhi = current.phi;
  const double initialEnergy = energy(current, mass);
  const double initialAngularMomentumSquared = angularMomentumSquared(current);
  const double initialAngularMomentum = std::sqrt(std::max(initialAngularMomentumSquared, 0.0));
  path.diagnostics.impactParameter =
      std::abs(initialEnergy) > 1.0e-12 ? initialAngularMomentum / std::abs(initialEnergy) : 0.0;

  path.points.reserve(static_cast<std::size_t>(app.integrator.maxSteps + 1));
  path.points.push_back(glm::vec3(toCartesian(current, plane)));
  path.diagnostics.minimumRadius = current.r;

  double maxNullError = std::abs(nullConstraint(current, mass));
  double maxEnergyDrift = 0.0;
  double maxAngularMomentumDrift = 0.0;
  bool diskEncountered = false;

  for (int step = 0; step < app.integrator.maxSteps; ++step) {
    if (!std::isfinite(current.r) || !std::isfinite(current.phi) ||
        !std::isfinite(current.vr) || !std::isfinite(current.vphi)) {
      path.diagnostics.outcome = RayOutcome::StepLimit;
      path.diagnostics.steps = step;
      break;
    }

    double h = static_cast<double>(app.integrator.stepSize);
    if (app.integrator.adaptiveStep) {
      const double normalizedDistance =
          (current.r - horizon) / std::max(4.0 * mass, 1.0e-6);
      h *= std::clamp(normalizedDistance, 0.12, 1.0);
    }

    const State previous = current;
    current = rk4(current, h, mass);
    const glm::dvec3 previousPosition = toCartesian(previous, plane);
    const glm::dvec3 currentPosition = toCartesian(current, plane);

    path.points.push_back(glm::vec3(currentPosition));
    path.diagnostics.steps = step + 1;
    path.diagnostics.minimumRadius = std::min(path.diagnostics.minimumRadius, current.r);

    maxNullError = std::max(maxNullError, std::abs(nullConstraint(current, mass)));
    if (std::abs(initialEnergy) > 1.0e-12) {
      maxEnergyDrift = std::max(
          maxEnergyDrift,
          std::abs((energy(current, mass) - initialEnergy) / initialEnergy));
    }
    if (std::abs(initialAngularMomentumSquared) > 1.0e-12) {
      maxAngularMomentumDrift = std::max(
          maxAngularMomentumDrift,
          std::abs((angularMomentumSquared(current) - initialAngularMomentumSquared) /
                   initialAngularMomentumSquared));
    }

    if (current.r <= captureRadius) {
      path.diagnostics.outcome = RayOutcome::Captured;
      break;
    }

    if (app.game.enabled) {
      glm::dvec3 targetHit;
      glm::dvec2 targetLocal;
      if (segmentTargetIntersection(
              previousPosition,
              currentPosition,
              target,
              app.game.targetRadius,
              targetHit,
              targetLocal)) {
        path.points.back() = glm::vec3(targetHit);
        path.hitPosition = path.points.back();
        path.targetLocal = glm::vec2(targetLocal);
        path.hasHitPosition = true;
        path.hitTarget = true;
        path.diagnostics.outcome = RayOutcome::TargetHit;
        break;
      }
    }

    if (app.disk.enabled) {
      const double previousY = previousPosition.y;
      const double currentY = currentPosition.y;
      if (previousY * currentY <= 0.0 && std::abs(previousY - currentY) > 1.0e-10) {
        const double alpha = std::clamp(previousY / (previousY - currentY), 0.0, 1.0);
        State hit = previous;
        hit.t += alpha * (current.t - previous.t);
        hit.r += alpha * (current.r - previous.r);
        hit.phi += alpha * (current.phi - previous.phi);
        hit.vt += alpha * (current.vt - previous.vt);
        hit.vr += alpha * (current.vr - previous.vr);
        hit.vphi += alpha * (current.vphi - previous.vphi);

        const glm::dvec3 hitPosition = toCartesian(hit, plane);
        const double diskRadius = std::hypot(hitPosition.x, hitPosition.z);
        if (diskRadius >= static_cast<double>(app.disk.innerRadius) &&
            diskRadius <= static_cast<double>(app.disk.outerRadius)) {
          if (!diskEncountered) {
            path.hitPosition = glm::vec3(hitPosition);
            path.hasHitPosition = true;
          }
          diskEncountered = true;
          path.diagnostics.crossedDisk = true;
          if (!app.disk.volumetric) {
            path.points.back() = glm::vec3(hitPosition);
            path.diagnostics.outcome = RayOutcome::DiskHit;
            break;
          }
        }
      }
    }

    if (current.r >= static_cast<double>(app.integrator.escapeRadius) && current.vr > 0.0) {
      path.diagnostics.outcome = diskEncountered ? RayOutcome::DiskHit : RayOutcome::Escaped;
      break;
    }

    if (step == app.integrator.maxSteps - 1) {
      path.diagnostics.outcome = RayOutcome::StepLimit;
    }
  }

  path.diagnostics.windingTurns = std::abs(current.phi - initialPhi) / (2.0 * kPi);
  path.diagnostics.maximumNullError = maxNullError;
  path.diagnostics.relativeEnergyDrift = maxEnergyDrift;
  path.diagnostics.relativeAngularMomentumDrift = maxAngularMomentumDrift;
  path.rebuildArcLength();
  return path;
}

glm::vec3 SchwarzschildTracer::cameraPosition(const CameraSettings& camera) {
  const float cosElevation = std::cos(camera.elevation);
  return camera.radius * glm::vec3(
      cosElevation * std::cos(camera.azimuth),
      std::sin(camera.elevation),
      cosElevation * std::sin(camera.azimuth));
}

glm::vec3 SchwarzschildTracer::cameraRayDirection(
    const CameraSettings& camera, const glm::vec2& uv, float aspect) {
  const glm::vec3 position = cameraPosition(camera);
  const glm::vec3 forward = glm::normalize(-position);
  const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);

  glm::vec3 right = glm::cross(forward, worldUp);
  if (glm::dot(right, right) < 1.0e-8f) {
    right = glm::vec3(1.0f, 0.0f, 0.0f);
  } else {
    right = glm::normalize(right);
  }
  const glm::vec3 up = glm::normalize(glm::cross(right, forward));

  const float tanHalfFov = std::tan(glm::radians(camera.verticalFovDegrees) * 0.5f);
  const glm::vec2 ndc = 2.0f * uv - glm::vec2(1.0f);
  return glm::normalize(
      forward + ndc.x * aspect * tanHalfFov * right + ndc.y * tanHalfFov * up);
}

TargetFrame SchwarzschildTracer::targetFrame(const AppState& state) {
  const float time = state.simulationTime;
  const float azimuth = state.game.targetAzimuth +
                        (state.game.movingTarget ? state.game.orbitSpeed * time : 0.0f);
  const float elevation = state.game.targetElevation;
  const float cosElevation = std::cos(elevation);

  TargetFrame target;
  target.center = state.game.targetDistance * glm::vec3(
      cosElevation * std::cos(azimuth),
      std::sin(elevation),
      cosElevation * std::sin(azimuth));
  target.normal = glm::normalize(-target.center);

  const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
  target.right = glm::cross(worldUp, target.normal);
  if (glm::dot(target.right, target.right) < 1.0e-8f) {
    target.right = glm::vec3(1.0f, 0.0f, 0.0f);
  } else {
    target.right = glm::normalize(target.right);
  }
  target.up = glm::normalize(glm::cross(target.normal, target.right));

  const float spin = state.game.spin + state.game.spinSpeed * time;
  const glm::vec3 oldRight = target.right;
  target.right = std::cos(spin) * oldRight + std::sin(spin) * target.up;
  target.up = -std::sin(spin) * oldRight + std::cos(spin) * target.up;
  return target;
}

int SchwarzschildTracer::scoreTargetHit(const AppState& state, const RayPath& path) {
  if (!path.hitTarget) {
    return path.diagnostics.outcome == RayOutcome::Captured ? -100 : 0;
  }
  const float normalized = glm::length(path.targetLocal) /
                           std::max(state.game.targetRadius, 1.0e-6f);
  int score = 25;
  if (normalized <= state.game.bullseyeFraction) {
    score = 100;
  } else if (normalized <= 0.35f) {
    score = 75;
  } else if (normalized <= 0.65f) {
    score = 50;
  }
  score += 25 * static_cast<int>(std::floor(path.diagnostics.windingTurns));
  if (std::abs(path.diagnostics.minimumRadius - 3.0 * state.integrator.mass) <
      0.18 * state.integrator.mass) {
    score += 50;
  }
  return score;
}

const char* SchwarzschildTracer::outcomeName(RayOutcome outcome) {
  switch (outcome) {
    case RayOutcome::Escaped:
      return "Escaped to starfield";
    case RayOutcome::Captured:
      return "Captured by horizon";
    case RayOutcome::DiskHit:
      return "Passed through accretion disk";
    case RayOutcome::TargetHit:
      return "Hit the spacetime dartboard";
    case RayOutcome::StepLimit:
    default:
      return "Integrator step limit";
  }
}

SchwarzschildTracer::State SchwarzschildTracer::initialState(
    const AppState& app,
    const glm::vec2& uv,
    float aspect,
    RayPlane& plane) {
  const glm::dvec3 position(cameraPosition(app.camera));
  const glm::dvec3 direction(cameraRayDirection(app.camera, uv, aspect));

  State state;
  state.r = glm::length(position);
  plane.radial0 = position / state.r;

  glm::dvec3 tangent = direction - glm::dot(direction, plane.radial0) * plane.radial0;
  const double tangentLength = glm::length(tangent);
  if (tangentLength < 1.0e-10) {
    const glm::dvec3 fallback =
        std::abs(plane.radial0.y) < 0.95
            ? glm::dvec3(0.0, 1.0, 0.0)
            : glm::dvec3(1.0, 0.0, 0.0);
    tangent = glm::cross(fallback, plane.radial0);
    plane.tangent0 = glm::normalize(tangent);
  } else {
    plane.tangent0 = tangent / tangentLength;
  }

  const double localRadial = glm::dot(direction, plane.radial0);
  const double localTangential = glm::dot(direction, plane.tangent0);
  const double mass = static_cast<double>(app.integrator.mass);
  const double a = std::max(1.0 - 2.0 * mass / state.r, 1.0e-8);

  state.vt = 1.0 / std::sqrt(a);
  state.vr = localRadial * std::sqrt(a);
  state.vphi = localTangential / state.r;
  return state;
}

SchwarzschildTracer::Derivative SchwarzschildTracer::derivative(
    const State& state, double mass) {
  Derivative result;
  const double r = std::max(state.r, 2.0 * mass + 1.0e-7);
  const double a = std::max(1.0 - 2.0 * mass / r, 1.0e-8);

  result.t = state.vt;
  result.r = state.vr;
  result.phi = state.vphi;
  result.vt = -2.0 * mass / (r * r * a) * state.vt * state.vr;
  result.vr =
      -a * mass / (r * r) * state.vt * state.vt +
      mass / (r * r * a) * state.vr * state.vr +
      a * r * state.vphi * state.vphi;
  result.vphi = -2.0 * state.vr * state.vphi / r;
  return result;
}

SchwarzschildTracer::State SchwarzschildTracer::rk4(
    const State& state, double h, double mass) {
  const Derivative k1 = derivative(state, mass);
  const Derivative k2 = derivative(add(state, k1, 0.5 * h), mass);
  const Derivative k3 = derivative(add(state, k2, 0.5 * h), mass);
  const Derivative k4 = derivative(add(state, k3, h), mass);

  State result = state;
  result.t += h / 6.0 * (k1.t + 2.0 * k2.t + 2.0 * k3.t + k4.t);
  result.r += h / 6.0 * (k1.r + 2.0 * k2.r + 2.0 * k3.r + k4.r);
  result.phi += h / 6.0 * (k1.phi + 2.0 * k2.phi + 2.0 * k3.phi + k4.phi);
  result.vt += h / 6.0 * (k1.vt + 2.0 * k2.vt + 2.0 * k3.vt + k4.vt);
  result.vr += h / 6.0 * (k1.vr + 2.0 * k2.vr + 2.0 * k3.vr + k4.vr);
  result.vphi += h / 6.0 * (k1.vphi + 2.0 * k2.vphi + 2.0 * k3.vphi + k4.vphi);
  return result;
}

SchwarzschildTracer::State SchwarzschildTracer::add(
    const State& state, const Derivative& derivativeValue, double scale) {
  State result = state;
  result.t += scale * derivativeValue.t;
  result.r += scale * derivativeValue.r;
  result.phi += scale * derivativeValue.phi;
  result.vt += scale * derivativeValue.vt;
  result.vr += scale * derivativeValue.vr;
  result.vphi += scale * derivativeValue.vphi;
  return result;
}

glm::dvec3 SchwarzschildTracer::toCartesian(
    const State& state, const RayPlane& plane) {
  const glm::dvec3 radial =
      std::cos(state.phi) * plane.radial0 +
      std::sin(state.phi) * plane.tangent0;
  return state.r * radial;
}

double SchwarzschildTracer::nullConstraint(const State& state, double mass) {
  const double a = std::max(1.0 - 2.0 * mass / state.r, 1.0e-10);
  const double timeTerm = -a * state.vt * state.vt;
  const double radialTerm = state.vr * state.vr / a;
  const double angularTerm = state.r * state.r * state.vphi * state.vphi;
  const double scale = std::max(
      std::abs(timeTerm) + std::abs(radialTerm) + std::abs(angularTerm),
      1.0e-14);
  return std::abs(timeTerm + radialTerm + angularTerm) / scale;
}

double SchwarzschildTracer::energy(const State& state, double mass) {
  const double a = std::max(1.0 - 2.0 * mass / state.r, 1.0e-10);
  return a * state.vt;
}

double SchwarzschildTracer::angularMomentumSquared(const State& state) {
  const double angularMomentum = state.r * state.r * state.vphi;
  return angularMomentum * angularMomentum;
}

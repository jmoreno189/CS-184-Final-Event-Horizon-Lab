#include "Sonification.h"

#include "Schwarzschild.h"

#include <algorithm>
#include <cmath>

namespace {

// Mirrors diskEmission()'s Doppler term in shaders/black_hole.frag, evaluated
// in double precision on the CPU instead of per-pixel on the GPU. Keep this
// in sync with the shader if that formula ever changes.
float dopplerFactor(
    const glm::vec3& hitPosition,
    const glm::vec3& photonDirection,
    float radius,
    float mass) {
  const glm::vec3 orbitalDirection =
      glm::normalize(glm::vec3(-hitPosition.z, 0.0f, hitPosition.x));
  const float beta = std::clamp(std::sqrt(mass / std::max(radius - 2.0f * mass, 0.2f)), 0.0f, 0.72f);
  const float gamma = 1.0f / std::sqrt(std::max(1.0f - beta * beta, 0.05f));
  const float denominator = gamma * (1.0f - beta * glm::dot(orbitalDirection, -photonDirection));
  return std::clamp(1.0f / std::max(denominator, 1.0e-4f), 0.42f, 2.4f);
}

// Mirrors diskEmission()'s gravitational-redshift term in the same shader.
float gravitationalRedshiftFactor(const glm::vec3& cameraPosition, float radius, float mass) {
  const float cameraA = std::max(1.0f - 2.0f * mass / glm::length(cameraPosition), 1.0e-4f);
  const float hitA = std::max(1.0f - 2.0f * mass / radius, 1.0e-4f);
  return std::clamp(std::sqrt(hitA / cameraA), 0.18f, 1.0f);
}

}  // namespace

void Sonification::update(const AppState& state, AudioEngine& audio, float deltaTime) {
  if (!state.sonification.enabled) {
    audio.setEnabled(false);
    return;
  }
  audio.setEnabled(true);

  timeSinceLastTraceSeconds_ += deltaTime;
  if (timeSinceLastTraceSeconds_ < kTraceIntervalSeconds) {
    return;  // Reuse the last computed target between throttled retraces --
             // AudioEngine's own portamento smooths the audible result.
  }
  timeSinceLastTraceSeconds_ = 0.0f;

  // Trace a single geodesic straight through screen center, exactly like the
  // hover inspector does for whatever pixel the mouse is over.
  const RayPath centerRay = SchwarzschildTracer::trace(state, glm::vec2(0.5f, 0.5f), state.imageAspect);

  const bool onDisk = state.disk.enabled && centerRay.hasHitPosition && centerRay.diagnostics.crossedDisk;
  if (!onDisk) {
    // Not looking at the disk right now -- fade out rather than holding
    // the last pitch, so silence (not a stuck tone) is the "nothing to
    // report" state.
    audio.setTarget(state.sonification.baseFrequencyHz, 0.0f);
    return;
  }

  const float mass = state.integrator.mass;
  const glm::vec3 hitPosition = centerRay.hitPosition;
  const float radius = std::max(std::hypot(hitPosition.x, hitPosition.z), 2.05f * mass);

  float shiftFactor = 1.0f;
  if (state.disk.doppler) {
    shiftFactor *= dopplerFactor(hitPosition, centerRay.finalDirection, radius, mass);
  }
  if (state.disk.gravitationalRedshift) {
    const glm::vec3 cameraPosition = SchwarzschildTracer::cameraPosition(state.camera);
    shiftFactor *= gravitationalRedshiftFactor(cameraPosition, radius, mass);
  }

  // Light exponential smoothing across retrace ticks on top of AudioEngine's
  // own per-sample portamento -- belt and suspenders against any small
  // frame-to-frame jitter in exactly where "screen center" lands on the disk.
  smoothedShiftFactor_ = haveSmoothedShift_
      ? kShiftSmoothing * smoothedShiftFactor_ + (1.0f - kShiftSmoothing) * shiftFactor
      : shiftFactor;
  haveSmoothedShift_ = true;

  const float targetFrequency = state.sonification.baseFrequencyHz * smoothedShiftFactor_;
  audio.setTarget(targetFrequency, state.sonification.volume);
}

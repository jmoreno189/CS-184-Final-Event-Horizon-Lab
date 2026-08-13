#pragma once

// Sonification: turns the same Doppler beaming + gravitational redshift the
// renderer already draws on the accretion disk into a real-time pitch shift.
//
// How it works: once every ~60ms we CPU-trace a single geodesic straight
// through the center of the screen (reusing SchwarzschildTracer, the same
// double-precision tracer already used for the hover inspector). If that
// ray currently lands on the accretion disk, we replicate the exact
// Doppler/gravitational-redshift formulas from shaders/black_hole.frag
// (in double precision, on the CPU) at the hit point and combine them into
// a single frequency-shift factor -- exactly the quantity the shader already
// uses to color-shift that patch of disk. That factor multiplies a base
// drone frequency sent to AudioEngine. If the screen center isn't on the
// disk, the drone fades to silence.
//
// Net effect: as you orbit toward the side of the disk moving toward you,
// the tone rises (blueshift); the receding side pulls it down (redshift);
// swinging in close to the photon sphere drags the pitch down further
// (gravitational redshift dominating). The ear tracks the same physics the
// eye already sees as a color shift.

#include "AppState.h"
#include "AudioEngine.h"

class Sonification {
 public:
  // Call once per frame from the main loop, after `state` has been updated
  // for this frame (camera, mass, disk settings, etc.) and before or after
  // rendering -- order relative to the GPU render doesn't matter, this only
  // touches the CPU-side tracer and AudioEngine's atomics.
  void update(const AppState& state, AudioEngine& audio, float deltaTime);

 private:
  float timeSinceLastTraceSeconds_ = 1.0f;  // force a trace on the first frame
  float smoothedShiftFactor_ = 1.0f;
  bool haveSmoothedShift_ = false;

  static constexpr float kTraceIntervalSeconds = 0.06f;  // ~16 Hz center-ray retrace
  static constexpr float kShiftSmoothing = 0.75f;        // EMA weight kept on the old value
};

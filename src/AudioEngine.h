#pragma once

// AudioEngine: a minimal real-time sine-tone synth used to sonify the
// black hole's Doppler beaming / gravitational redshift (see Sonification.h).
//
// Backend: miniaudio (https://github.com/mackron/miniaudio), a single-header
// public-domain/MIT audio library. This header does not include miniaudio.h
// itself (kept entirely inside AudioEngine.cpp via the PImpl pattern below),
// so nothing else in the project needs to know miniaudio exists.
//
// Setup: src/miniaudio.h must be present (download from
// https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h).
// Nothing else to install -- it talks to WASAPI/DirectSound on Windows
// directly, no extra system libraries beyond ole32 (already wired up in
// CMakeLists.txt).

#include <memory>

class AudioEngine {
 public:
  AudioEngine();
  ~AudioEngine();

  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;

  // Opens the default playback device and starts the audio thread.
  // Returns false (and leaves the engine silently inert) if no audio
  // device is available -- the app should still run fine without sound.
  bool init();
  void shutdown();
  bool isRunning() const { return running_; }

  // Thread-safe. Call once per frame from the main/render thread.
  // frequencyHz: target oscillator pitch. gain: target linear volume [0,1].
  // Both are approached smoothly inside the audio callback (portamento),
  // so calling this every frame with a slowly-changing frequency produces
  // a continuous pitch bend rather than stepped/zippered pitch changes.
  void setTarget(float frequencyHz, float gain);

  // Master enable/disable. When disabled the engine fades gain to 0 and
  // leaves the device running (cheap) rather than tearing it down.
  void setEnabled(bool enabled);
  bool enabled() const;

 public:
  // Opaque; fully defined only inside AudioEngine.cpp (where miniaudio.h is
  // included). Public so the free-function audio callback in that .cpp can
  // name the type via static_cast -- its members are still only usable from
  // within AudioEngine.cpp, since that's the only place the complete
  // definition is visible.
  struct Impl;

 private:
  std::unique_ptr<Impl> impl_;
  bool running_ = false;
};

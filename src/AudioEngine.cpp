#include "AudioEngine.h"

#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#include "miniaudio.h"

#include <atomic>
#include <algorithm>
#include <cmath>

namespace {
constexpr float kTau = 6.28318530717958647692f;
constexpr float kSampleRate = 48000.0f;

// One-pole smoothing coefficients: how far the *current* value moves toward
// the *target* value each sample. Chosen so a full pitch/gain change settles
// in roughly 120ms (pitch) / 60ms (gain) -- fast enough to feel responsive
// as you orbit the disk, slow enough to never click or zipper.
constexpr float kFrequencySmoothing = 1.0f - 0.0006f;  // ~120ms time constant @ 48kHz
constexpr float kGainSmoothing = 1.0f - 0.0012f;       // ~60ms time constant @ 48kHz
}  // namespace

// All state the audio callback needs lives here, in the .cpp, so the public
// header never has to include miniaudio.h or expose synchronization details.
struct AudioEngine::Impl {
  ma_device device{};
  bool deviceInitialized = false;

  // Written from the main thread via AudioEngine::setTarget/setEnabled,
  // read from the audio thread inside dataCallback -- hence atomic.
  std::atomic<float> targetFrequencyHz{220.0f};
  std::atomic<float> targetGain{0.0f};
  std::atomic<bool> enabled{true};

  // Audio-thread-only state (only ever touched inside dataCallback).
  double phaseA = 0.0;
  double phaseB = 0.0;
  float currentFrequencyHz = 220.0f;
  float currentGain = 0.0f;
};

namespace {
void dataCallback(ma_device* device, void* output, const void* /*input*/, ma_uint32 frameCount) {
  auto* impl = static_cast<AudioEngine::Impl*>(device->pUserData);
  float* out = static_cast<float*>(output);

  const bool isEnabled = impl->enabled.load(std::memory_order_relaxed);
  const float targetFrequency = impl->targetFrequencyHz.load(std::memory_order_relaxed);
  const float targetGain = isEnabled ? impl->targetGain.load(std::memory_order_relaxed) : 0.0f;

  for (ma_uint32 i = 0; i < frameCount; ++i) {
    // Smoothly chase the target frequency/gain (portamento) instead of
    // snapping, so frame-to-frame updates from the render thread never
    // produce audible clicks or stepped pitch jumps.
    impl->currentFrequencyHz =
        kFrequencySmoothing * impl->currentFrequencyHz + (1.0f - kFrequencySmoothing) * targetFrequency;
    impl->currentGain =
        kGainSmoothing * impl->currentGain + (1.0f - kGainSmoothing) * targetGain;

    // Two very slightly detuned sine voices (+~6 cents) summed together.
    // This is the cheapest possible way to turn a bare test-tone sine into
    // something that sounds like a warm ambient "drone" rather than a beep --
    // the two voices slowly beat against each other.
    const double stepA = kTau * static_cast<double>(impl->currentFrequencyHz) / kSampleRate;
    const double stepB = kTau * static_cast<double>(impl->currentFrequencyHz) * 1.0035 / kSampleRate;
    impl->phaseA += stepA;
    impl->phaseB += stepB;
    if (impl->phaseA > kTau) impl->phaseA -= kTau;
    if (impl->phaseB > kTau) impl->phaseB -= kTau;

    const float sample =
        0.5f * static_cast<float>(std::sin(impl->phaseA)) +
        0.5f * static_cast<float>(std::sin(impl->phaseB));
    const float value = sample * impl->currentGain;

    out[2 * i + 0] = value;  // left
    out[2 * i + 1] = value;  // right
  }
}
}  // namespace

AudioEngine::AudioEngine() : impl_(std::make_unique<Impl>()) {}

AudioEngine::~AudioEngine() {
  shutdown();
}

bool AudioEngine::init() {
  ma_device_config config = ma_device_config_init(ma_device_type_playback);
  config.playback.format = ma_format_f32;
  config.playback.channels = 2;
  config.sampleRate = static_cast<ma_uint32>(kSampleRate);
  config.dataCallback = dataCallback;
  config.pUserData = impl_.get();

  if (ma_device_init(nullptr, &config, &impl_->device) != MA_SUCCESS) {
    // No audio device available (or backend failed to init). Fail soft --
    // the visualizer should never crash or hang just because sonification
    // couldn't start.
    running_ = false;
    return false;
  }
  impl_->deviceInitialized = true;

  if (ma_device_start(&impl_->device) != MA_SUCCESS) {
    ma_device_uninit(&impl_->device);
    impl_->deviceInitialized = false;
    running_ = false;
    return false;
  }

  running_ = true;
  return true;
}

void AudioEngine::shutdown() {
  if (impl_ && impl_->deviceInitialized) {
    ma_device_uninit(&impl_->device);
    impl_->deviceInitialized = false;
  }
  running_ = false;
}

void AudioEngine::setTarget(float frequencyHz, float gain) {
  impl_->targetFrequencyHz.store((std::max)(frequencyHz, 20.0f), std::memory_order_relaxed);
  impl_->targetGain.store(std::clamp(gain, 0.0f, 1.0f), std::memory_order_relaxed);
}

void AudioEngine::setEnabled(bool isEnabled) {
  impl_->enabled.store(isEnabled, std::memory_order_relaxed);
}

bool AudioEngine::enabled() const {
  return impl_->enabled.load(std::memory_order_relaxed);
}

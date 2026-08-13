#pragma once

#include <GL/glew.h>
#include <array>

class GpuTimer {
 public:
  GpuTimer();
  ~GpuTimer();

  GpuTimer(const GpuTimer&) = delete;
  GpuTimer& operator=(const GpuTimer&) = delete;

  void setEnabled(bool enabled) { enabled_ = enabled && supported_; }
  bool supported() const { return supported_; }
  bool enabled() const { return enabled_; }

  void begin();
  void end();
  void resolve();

  float milliseconds() const { return smoothedMilliseconds_; }

 private:
  static constexpr int kQueryCount = 3;
  std::array<GLuint, kQueryCount> queries_{};
  std::array<bool, kQueryCount> pending_{};
  int writeIndex_ = 0;
  int activeIndex_ = -1;
  bool supported_ = false;
  bool enabled_ = false;
  float smoothedMilliseconds_ = 0.0f;
};

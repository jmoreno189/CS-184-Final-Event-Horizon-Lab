#include "GpuTimer.h"

GpuTimer::GpuTimer() {
  supported_ = (GLEW_VERSION_3_3 != 0) || (GLEW_ARB_timer_query != 0);
  enabled_ = supported_;
  if (supported_) {
    glGenQueries(kQueryCount, queries_.data());
  }
}

GpuTimer::~GpuTimer() {
  if (supported_) {
    glDeleteQueries(kQueryCount, queries_.data());
  }
}

void GpuTimer::begin() {
  resolve();
  if (!enabled_ || activeIndex_ >= 0 || pending_[writeIndex_]) {
    return;
  }
  activeIndex_ = writeIndex_;
  glBeginQuery(GL_TIME_ELAPSED, queries_[activeIndex_]);
}

void GpuTimer::end() {
  if (!enabled_ || activeIndex_ < 0) {
    return;
  }
  glEndQuery(GL_TIME_ELAPSED);
  pending_[activeIndex_] = true;
  writeIndex_ = (activeIndex_ + 1) % kQueryCount;
  activeIndex_ = -1;
}

void GpuTimer::resolve() {
  if (!supported_) {
    return;
  }
  for (int i = 0; i < kQueryCount; ++i) {
    if (!pending_[i]) {
      continue;
    }
    GLint available = GL_FALSE;
    glGetQueryObjectiv(queries_[i], GL_QUERY_RESULT_AVAILABLE, &available);
    if (available != GL_TRUE) {
      continue;
    }
    GLuint64 nanoseconds = 0;
    glGetQueryObjectui64v(queries_[i], GL_QUERY_RESULT, &nanoseconds);
    const float milliseconds = static_cast<float>(nanoseconds) * 1.0e-6f;
    smoothedMilliseconds_ = smoothedMilliseconds_ <= 0.0f
        ? milliseconds
        : 0.84f * smoothedMilliseconds_ + 0.16f * milliseconds;
    pending_[i] = false;
  }
}

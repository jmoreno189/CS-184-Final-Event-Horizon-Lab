#pragma once

#include "AppState.h"
#include "Framebuffer.h"
#include "GpuTimer.h"
#include "ShaderProgram.h"

#include <GL/glew.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class BlackHoleRenderer {
 public:
  BlackHoleRenderer();
  ~BlackHoleRenderer();

  BlackHoleRenderer(const BlackHoleRenderer&) = delete;
  BlackHoleRenderer& operator=(const BlackHoleRenderer&) = delete;

  void resize(int width, int height);
  void render(const AppState& state, bool previewActive, PerformanceStats& stats);
  void invalidate();
  bool exportStill(
      const AppState& state,
      int captureWidth,
      int captureHeight,
      int samples,
      const std::string& path,
      std::string& status);

  GLuint texture() const { return finalFramebuffer_.texture(); }
  int width() const { return finalFramebuffer_.width(); }
  int height() const { return finalFramebuffer_.height(); }

 private:
  static constexpr int kMaximumBloomLevels = 8;

  Framebuffer sampleFramebuffer_{true, false};
  Framebuffer accumulationA_{true, false};
  Framebuffer accumulationB_{true, false};
  Framebuffer finalFramebuffer_{false, false};
  Framebuffer* accumulatedScene_ = &accumulationA_;
  Framebuffer* accumulationTarget_ = &accumulationB_;
  std::vector<std::unique_ptr<Framebuffer>> bloomMips_;

  ShaderProgram sceneShader_;
  ShaderProgram accumulationShader_;
  ShaderProgram brightShader_;
  ShaderProgram downsampleShader_;
  ShaderProgram upsampleShader_;
  ShaderProgram compositeShader_;

  GpuTimer sceneTimer_;
  GpuTimer bloomTimer_;
  GpuTimer compositeTimer_;

  GLuint vao_ = 0;
  GLuint vbo_ = 0;
  GLuint diskNoiseTexture_ = 0;
  GLuint environmentTexture_ = 0;
  bool environmentLoaded_ = false;

  bool sceneValid_ = false;
  bool bloomValid_ = false;
  bool finalValid_ = false;
  bool lastBloomEnabled_ = false;
  std::uint64_t sceneSignature_ = 0;
  std::uint64_t bloomSignature_ = 0;
  std::uint64_t compositeSignature_ = 0;
  std::uint64_t sceneGeneration_ = 0;
  std::uint64_t bloomGeneration_ = 0;
  std::uint64_t sceneRenderCount_ = 0;
  std::uint64_t sceneCacheHitCount_ = 0;
  int temporalSampleCount_ = 0;

  void drawFullscreen() const;
  void ensureBloomStorage(int width, int height);
  void createDiskNoiseTexture();
  void loadEnvironmentTexture();
  float quantizedSceneTime(const AppState& state) const;
  std::uint64_t sceneSignature(
      const AppState& state, bool previewActive, float sceneTime) const;
  std::uint64_t bloomSignature(const AppState& state, int levels) const;
  std::uint64_t compositeSignature(const AppState& state) const;
  static float halton(int index, int base);
  glm::vec2 temporalJitter(const AppState& state, int sampleIndex) const;

  void renderScene(
      const AppState& state,
      bool previewActive,
      float sceneTime,
      const glm::vec2& jitter);
  void accumulateScene(int previousSamples);
  GLuint renderBloom(const AppState& state, int levels);
  void composite(const AppState& state, GLuint bloomTexture);
  bool writeFinalPng(const std::string& path, std::string& status);
};

#include "BlackHoleRenderer.h"

#include "Schwarzschild.h"
#include "ImageIO.h"

#include <glm/glm.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <random>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace {
std::string shaderFile(const char* name) {
  return std::string(EHL_SHADER_DIR) + "/" + name;
}

class HashBuilder {
 public:
  void add(std::uint64_t value) {
    hash_ ^= value;
    hash_ *= 1099511628211ull;
  }

  void add(int value) { add(static_cast<std::uint64_t>(static_cast<std::uint32_t>(value))); }
  void add(bool value) { add(static_cast<std::uint64_t>(value ? 1 : 0)); }
  void add(float value) { add(static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(value))); }
  void add(const glm::vec2& value) { add(value.x); add(value.y); }
  void add(const glm::vec3& value) { add(value.x); add(value.y); add(value.z); }

  std::uint64_t value() const { return hash_; }

 private:
  std::uint64_t hash_ = 1469598103934665603ull;
};

float smoothStep(float value) {
  value = std::clamp(value, 0.0f, 1.0f);
  return value * value * (3.0f - 2.0f * value);
}
}  // namespace

BlackHoleRenderer::BlackHoleRenderer()
    : sceneShader_(shaderFile("fullscreen.vert"), shaderFile("black_hole.frag")),
      accumulationShader_(shaderFile("fullscreen.vert"), shaderFile("temporal_accumulate.frag")),
      brightShader_(shaderFile("fullscreen.vert"), shaderFile("bright_pass.frag")),
      downsampleShader_(shaderFile("fullscreen.vert"), shaderFile("bloom_downsample.frag")),
      upsampleShader_(shaderFile("fullscreen.vert"), shaderFile("bloom_upsample.frag")),
      compositeShader_(shaderFile("fullscreen.vert"), shaderFile("composite.frag")) {
  constexpr float quad[] = {
      -1.0f, -1.0f,
       1.0f, -1.0f,
       1.0f,  1.0f,
      -1.0f, -1.0f,
       1.0f,  1.0f,
      -1.0f,  1.0f};

  glGenVertexArrays(1, &vao_);
  glGenBuffers(1, &vbo_);
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
  glBindVertexArray(0);

  bloomMips_.reserve(kMaximumBloomLevels);
  for (int i = 0; i < kMaximumBloomLevels; ++i) {
    bloomMips_.push_back(std::make_unique<Framebuffer>(true, false));
  }
  createDiskNoiseTexture();
  loadEnvironmentTexture();
}

BlackHoleRenderer::~BlackHoleRenderer() {
  if (environmentTexture_ != 0) {
    glDeleteTextures(1, &environmentTexture_);
  }
  if (diskNoiseTexture_ != 0) {
    glDeleteTextures(1, &diskNoiseTexture_);
  }
  if (vbo_ != 0) {
    glDeleteBuffers(1, &vbo_);
  }
  if (vao_ != 0) {
    glDeleteVertexArrays(1, &vao_);
  }
}

void BlackHoleRenderer::resize(int width, int height) {
  width = std::max(width, 1);
  height = std::max(height, 1);
  if (width == sampleFramebuffer_.width() && height == sampleFramebuffer_.height()) {
    return;
  }
  sampleFramebuffer_.resize(width, height);
  accumulationA_.resize(width, height);
  accumulationB_.resize(width, height);
  accumulatedScene_ = &accumulationA_;
  accumulationTarget_ = &accumulationB_;
  finalFramebuffer_.resize(width, height);
  ensureBloomStorage(width, height);
  invalidate();
}

void BlackHoleRenderer::invalidate() {
  sceneValid_ = false;
  bloomValid_ = false;
  finalValid_ = false;
  temporalSampleCount_ = 0;
}

void BlackHoleRenderer::drawFullscreen() const {
  glBindVertexArray(vao_);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);
}

void BlackHoleRenderer::ensureBloomStorage(int width, int height) {
  int mipWidth = std::max(width / 2, 1);
  int mipHeight = std::max(height / 2, 1);
  for (auto& mip : bloomMips_) {
    mip->resize(mipWidth, mipHeight);
    mipWidth = std::max(mipWidth / 2, 1);
    mipHeight = std::max(mipHeight / 2, 1);
  }
}

void BlackHoleRenderer::createDiskNoiseTexture() {
  constexpr int size = 256;
  std::vector<float> values(static_cast<std::size_t>(size * size));
  std::mt19937 generator(0xE71A5EEDu);
  std::uniform_real_distribution<float> distribution(0.0f, 1.0f);
  for (float& value : values) {
    value = distribution(generator);
  }

  std::vector<float> temporary(values.size());
  for (int pass = 0; pass < 5; ++pass) {
    const int radius = 1 + pass;
    for (int y = 0; y < size; ++y) {
      for (int x = 0; x < size; ++x) {
        float total = 0.0f;
        float weightTotal = 0.0f;
        for (int oy = -radius; oy <= radius; ++oy) {
          for (int ox = -radius; ox <= radius; ++ox) {
            const int sampleX = (x + ox + size) % size;
            const int sampleY = (y + oy + size) % size;
            const float distance = static_cast<float>(ox * ox + oy * oy);
            const float weight = std::exp(-distance / std::max(2.0f * radius * radius, 1.0f));
            total += weight * values[static_cast<std::size_t>(sampleY * size + sampleX)];
            weightTotal += weight;
          }
        }
        temporary[static_cast<std::size_t>(y * size + x)] = total / weightTotal;
      }
    }
    values.swap(temporary);
  }

  std::vector<unsigned char> pixels(values.size());
  float minimum = 1.0f;
  float maximum = 0.0f;
  for (float value : values) {
    minimum = std::min(minimum, value);
    maximum = std::max(maximum, value);
  }
  for (std::size_t i = 0; i < values.size(); ++i) {
    const float normalized = (values[i] - minimum) / std::max(maximum - minimum, 1.0e-6f);
    pixels[i] = static_cast<unsigned char>(255.0f * smoothStep(normalized));
  }

  glGenTextures(1, &diskNoiseTexture_);
  glBindTexture(GL_TEXTURE_2D, diskNoiseTexture_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(
      GL_TEXTURE_2D, 0, GL_R8, size, size, 0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glGenerateMipmap(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, 0);
}


void BlackHoleRenderer::loadEnvironmentTexture() {
  try {
    const FloatImage image = ImageIO::loadPfm(
        std::string(EHL_ASSET_DIR) + "/deep_space_gallery.pfm");
    glGenTextures(1, &environmentTexture_);
    glBindTexture(GL_TEXTURE_2D, environmentTexture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGB16F,
        image.width,
        image.height,
        0,
        GL_RGB,
        GL_FLOAT,
        image.rgb.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    environmentLoaded_ = true;
  } catch (const std::exception&) {
    environmentLoaded_ = false;
    if (environmentTexture_ != 0) {
      glDeleteTextures(1, &environmentTexture_);
      environmentTexture_ = 0;
    }
  }
}

float BlackHoleRenderer::halton(int index, int base) {
  float result = 0.0f;
  float fraction = 1.0f;
  while (index > 0) {
    fraction /= static_cast<float>(base);
    result += fraction * static_cast<float>(index % base);
    index /= base;
  }
  return result;
}

glm::vec2 BlackHoleRenderer::temporalJitter(
    const AppState& state, int sampleIndex) const {
  if (!state.render.temporalAccumulation || state.render.temporalJitter <= 0.0f) {
    return glm::vec2(0.0f);
  }
  const int sequenceIndex = sampleIndex + 1;
  return state.render.temporalJitter *
         glm::vec2(halton(sequenceIndex, 2) - 0.5f,
                   halton(sequenceIndex, 3) - 0.5f);
}

float BlackHoleRenderer::quantizedSceneTime(const AppState& state) const {
  const bool animated =
      state.render.animateDisk ||
      (state.sky.animate && std::abs(state.sky.rotationSpeed) > 1.0e-7f) ||
      (state.sky.twinkle && state.sky.twinkleStrength > 0.0f) ||
      (state.sky.shootingStars && state.sky.shootingStarRate > 0.0f) ||
      (state.game.enabled &&
       (state.game.movingTarget || std::abs(state.game.spinSpeed) > 1.0e-7f));
  if (!animated) {
    return 0.0f;
  }
  if (state.render.paused) {
    return state.simulationTime;
  }
  const float fps = std::max(state.performance.sceneAnimationFps, 1.0f);
  return std::floor(state.simulationTime * fps) / fps;
}

std::uint64_t BlackHoleRenderer::sceneSignature(
    const AppState& state, bool previewActive, float sceneTime) const {
  HashBuilder hash;
  hash.add(sampleFramebuffer_.width());
  hash.add(sampleFramebuffer_.height());
  hash.add(previewActive);
  hash.add(state.camera.radius);
  hash.add(state.camera.azimuth);
  hash.add(state.camera.elevation);
  hash.add(state.camera.verticalFovDegrees);

  hash.add(state.integrator.mass);
  hash.add(previewActive
      ? std::min(state.integrator.stepSize * state.performance.previewStepMultiplier, 0.25f)
      : state.integrator.stepSize);
  hash.add(previewActive
      ? std::min(state.integrator.maxSteps, state.performance.previewMaxSteps)
      : state.integrator.maxSteps);
  hash.add(state.integrator.escapeRadius);
  hash.add(state.integrator.adaptiveStep);

  hash.add(state.disk.enabled);
  hash.add(state.disk.volumetric);
  hash.add(state.disk.innerRadius);
  hash.add(state.disk.outerRadius);
  hash.add(state.disk.thickness);
  hash.add(state.disk.opacity);
  hash.add(state.disk.brightness);
  hash.add(state.disk.temperature);
  hash.add(state.disk.turbulence);
  hash.add(state.disk.doppler);
  hash.add(state.disk.gravitationalRedshift);
  hash.add(state.render.animateDisk);

  hash.add(state.render.backgroundBrightness);
  hash.add(state.render.ringBoost);
  hash.add(state.render.coordinateGrid);
  hash.add(state.render.temporalJitter);
  hash.add(state.sky.useHdrEnvironment);
  hash.add(state.sky.hdrStrength);
  hash.add(state.sky.hdrDetailBias);
  hash.add(state.sky.stars);
  hash.add(state.sky.animate);
  hash.add(state.sky.twinkle);
  hash.add(state.sky.shootingStars);
  hash.add(state.sky.rotationSpeed);
  hash.add(state.sky.rotationOffset);
  hash.add(state.sky.twinkleStrength);
  hash.add(state.sky.shootingStarRate);
  hash.add(state.sky.nebulaStrength);

  hash.add(state.game.enabled);
  hash.add(state.game.movingTarget);
  hash.add(state.game.targetDistance);
  hash.add(state.game.targetAzimuth);
  hash.add(state.game.targetElevation);
  hash.add(state.game.targetRadius);
  hash.add(state.game.bullseyeFraction);
  hash.add(state.game.orbitSpeed);
  hash.add(state.game.spin);
  hash.add(state.game.spinSpeed);
  hash.add(state.game.brightness);
  hash.add(sceneTime);
  return hash.value();
}

std::uint64_t BlackHoleRenderer::bloomSignature(const AppState& state, int levels) const {
  HashBuilder hash;
  hash.add(sceneGeneration_);
  hash.add(state.post.bloom);
  hash.add(state.post.bloomThreshold);
  hash.add(state.post.bloomSoftKnee);
  hash.add(levels);
  return hash.value();
}

std::uint64_t BlackHoleRenderer::compositeSignature(const AppState& state) const {
  HashBuilder hash;
  hash.add(sceneGeneration_);
  hash.add(bloomGeneration_);
  hash.add(state.post.bloom);
  hash.add(state.post.bloomStrength);
  hash.add(state.render.exposure);
  hash.add(state.post.vignette);
  hash.add(state.post.chromaticAberration);
  return hash.value();
}

void BlackHoleRenderer::render(
    const AppState& state, bool previewActive, PerformanceStats& stats) {
  sceneTimer_.setEnabled(state.performance.gpuProfiling);
  bloomTimer_.setEnabled(state.performance.gpuProfiling);
  compositeTimer_.setEnabled(state.performance.gpuProfiling);
  sceneTimer_.resolve();
  bloomTimer_.resolve();
  compositeTimer_.resolve();

  stats.sceneRendered = false;
  stats.bloomRendered = false;
  stats.compositeRendered = false;
  stats.previewActive = previewActive;
  stats.gpuTimersAvailable = sceneTimer_.supported();

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);

  const float sceneTime = quantizedSceneTime(state);
  const std::uint64_t wantedSceneSignature = sceneSignature(state, previewActive, sceneTime);
  const bool baseChanged = !sceneValid_ || wantedSceneSignature != sceneSignature_;
  if (baseChanged) {
    temporalSampleCount_ = 0;
    sceneSignature_ = wantedSceneSignature;
    sceneValid_ = true;
    bloomValid_ = false;
    finalValid_ = false;
  }

  const bool sceneAnimationActive =
      !state.render.paused &&
      (state.render.animateDisk ||
       (state.sky.animate && std::abs(state.sky.rotationSpeed) > 1.0e-7f) ||
       (state.sky.twinkle && state.sky.twinkleStrength > 0.0f) ||
       (state.sky.shootingStars && state.sky.shootingStarRate > 0.0f) ||
       (state.game.enabled &&
        (state.game.movingTarget || std::abs(state.game.spinSpeed) > 1.0e-7f)));
  // Accumulating samples from different animation times creates ghosting.
  // Live animated scenes therefore stay responsive at one sample, while a
  // paused scene and the off-screen capture path converge to the requested
  // temporal sample count.
  const int targetSamples =
      (!previewActive && state.render.temporalAccumulation && !sceneAnimationActive)
      ? state.render.temporalSamples
      : 1;
  const bool shouldRefine = temporalSampleCount_ < targetSamples;
  const bool shouldRenderScene = !state.performance.cacheScene || baseChanged || shouldRefine;

  if (shouldRenderScene) {
    sceneTimer_.begin();
    renderScene(
        state,
        previewActive,
        sceneTime,
        temporalJitter(state, temporalSampleCount_));
    accumulateScene(temporalSampleCount_);
    sceneTimer_.end();
    ++temporalSampleCount_;
    bloomValid_ = false;
    finalValid_ = false;
    ++sceneGeneration_;
    ++sceneRenderCount_;
    stats.sceneRendered = true;
  } else {
    ++sceneCacheHitCount_;
  }

  int possibleLevels = 1;
  int width = std::max(accumulatedScene_->width() / 2, 1);
  int height = std::max(accumulatedScene_->height() / 2, 1);
  while (possibleLevels < kMaximumBloomLevels && (width > 2 || height > 2)) {
    width = std::max(width / 2, 1);
    height = std::max(height / 2, 1);
    ++possibleLevels;
  }
  const int requestedLevels = previewActive
      ? std::min(state.post.bloomIterations, state.performance.previewBloomLevels)
      : state.post.bloomIterations;
  const int levels = std::clamp(requestedLevels, 2, possibleLevels);
  stats.activeBloomLevels = state.post.bloom ? levels : 0;

  GLuint bloomTexture = accumulatedScene_->texture();
  if (state.post.bloom) {
    const std::uint64_t wantedBloomSignature = bloomSignature(state, levels);
    if (!bloomValid_ || wantedBloomSignature != bloomSignature_) {
      bloomTimer_.begin();
      bloomTexture = renderBloom(state, levels);
      bloomTimer_.end();
      bloomSignature_ = wantedBloomSignature;
      bloomValid_ = true;
      finalValid_ = false;
      ++bloomGeneration_;
      stats.bloomRendered = true;
    } else {
      bloomTexture = bloomMips_.front()->texture();
    }
  } else if (lastBloomEnabled_) {
    ++bloomGeneration_;
    bloomValid_ = false;
    finalValid_ = false;
  }
  lastBloomEnabled_ = state.post.bloom;

  const std::uint64_t wantedCompositeSignature = compositeSignature(state);
  if (!finalValid_ || wantedCompositeSignature != compositeSignature_) {
    compositeTimer_.begin();
    composite(state, bloomTexture);
    compositeTimer_.end();
    compositeSignature_ = wantedCompositeSignature;
    finalValid_ = true;
    stats.compositeRendered = true;
  }

  stats.sceneCacheHit = !stats.sceneRendered;
  stats.sceneRenderCount = sceneRenderCount_;
  stats.sceneCacheHitCount = sceneCacheHitCount_;
  stats.sceneGpuMilliseconds = sceneTimer_.milliseconds();
  stats.bloomGpuMilliseconds = bloomTimer_.milliseconds();
  stats.compositeGpuMilliseconds = compositeTimer_.milliseconds();
  stats.temporalSampleCount = temporalSampleCount_;
  stats.temporalSampleTarget = targetSamples;
  stats.temporalConverged = temporalSampleCount_ >= targetSamples;
  Framebuffer::bindDefault();
}

void BlackHoleRenderer::renderScene(
    const AppState& state,
    bool previewActive,
    float sceneTime,
    const glm::vec2& jitter) {
  sampleFramebuffer_.bind();
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  const glm::vec3 cameraPosition = SchwarzschildTracer::cameraPosition(state.camera);
  const glm::vec3 forward = glm::normalize(-cameraPosition);
  const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
  glm::vec3 right = glm::cross(forward, worldUp);
  if (glm::dot(right, right) < 1.0e-8f) {
    right = glm::vec3(1.0f, 0.0f, 0.0f);
  } else {
    right = glm::normalize(right);
  }
  const glm::vec3 up = glm::normalize(glm::cross(right, forward));

  AppState timedState = state;
  timedState.simulationTime = sceneTime;
  const TargetFrame target = SchwarzschildTracer::targetFrame(timedState);

  const float effectiveStep = previewActive
      ? std::min(state.integrator.stepSize * state.performance.previewStepMultiplier, 0.25f)
      : state.integrator.stepSize;
  const int effectiveMaxSteps = previewActive
      ? std::min(state.integrator.maxSteps, state.performance.previewMaxSteps)
      : state.integrator.maxSteps;

  sceneShader_.use();
  sceneShader_.setVec2(
      "uResolution", glm::vec2(sampleFramebuffer_.width(), sampleFramebuffer_.height()));
  sceneShader_.setVec2("uPixelJitter", jitter);
  sceneShader_.setVec3("uCameraPosition", cameraPosition);
  sceneShader_.setVec3("uCameraForward", forward);
  sceneShader_.setVec3("uCameraRight", right);
  sceneShader_.setVec3("uCameraUp", up);
  sceneShader_.setFloat(
      "uTanHalfFov", std::tan(glm::radians(state.camera.verticalFovDegrees) * 0.5f));

  sceneShader_.setFloat("uMass", state.integrator.mass);
  sceneShader_.setFloat("uStepSize", effectiveStep);
  sceneShader_.setInt("uMaxSteps", effectiveMaxSteps);
  sceneShader_.setFloat("uEscapeRadius", state.integrator.escapeRadius);
  const bool simplifyPreviewShading =
      previewActive && state.performance.previewSimplifyShading;
  // PreviewMode controls the cheaper RK2 integrator. Material simplification
  // is independent so Demo can stay visually faithful while moving.
  sceneShader_.setInt("uPreviewMode", previewActive ? 1 : 0);
  sceneShader_.setInt("uSimplifyShading", simplifyPreviewShading ? 1 : 0);
  // Presentation Demo keeps adaptive stepping and the volumetric disk during
  // preview; the intentionally aggressive Interactive preset may still use
  // simplified shading and a thin-disk crossing.
  sceneShader_.setInt(
      "uAdaptiveStep",
      (state.integrator.adaptiveStep && (!previewActive || !simplifyPreviewShading)) ? 1 : 0);

  sceneShader_.setInt("uDiskEnabled", state.disk.enabled ? 1 : 0);
  sceneShader_.setInt(
      "uDiskVolumetric",
      (state.disk.volumetric && (!previewActive || !simplifyPreviewShading)) ? 1 : 0);
  sceneShader_.setFloat("uDiskInnerRadius", state.disk.innerRadius);
  sceneShader_.setFloat("uDiskOuterRadius", state.disk.outerRadius);
  sceneShader_.setFloat("uDiskThickness", state.disk.thickness);
  sceneShader_.setFloat("uDiskOpacity", state.disk.opacity);
  sceneShader_.setFloat("uDiskBrightness", state.disk.brightness);
  sceneShader_.setFloat("uDiskTemperature", state.disk.temperature);
  sceneShader_.setFloat("uDiskTurbulence", state.disk.turbulence);
  sceneShader_.setInt("uDoppler", state.disk.doppler ? 1 : 0);
  sceneShader_.setInt("uGravitationalRedshift", state.disk.gravitationalRedshift ? 1 : 0);
  sceneShader_.setInt("uAnimateDisk", state.render.animateDisk ? 1 : 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, diskNoiseTexture_);
  sceneShader_.setInt("uDiskNoise", 0);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, environmentTexture_);
  sceneShader_.setInt("uEnvironmentMap", 1);
  sceneShader_.setInt(
      "uUseEnvironmentMap",
      state.sky.useHdrEnvironment && environmentLoaded_ ? 1 : 0);
  sceneShader_.setFloat("uEnvironmentStrength", state.sky.hdrStrength);
  sceneShader_.setFloat("uEnvironmentLodBias", state.sky.hdrDetailBias);

  sceneShader_.setFloat("uBackgroundBrightness", state.render.backgroundBrightness);
  sceneShader_.setFloat("uRingBoost", state.render.ringBoost);
  sceneShader_.setInt("uCoordinateGrid", state.render.coordinateGrid ? 1 : 0);
  sceneShader_.setInt("uStars", state.sky.stars ? 1 : 0);
  sceneShader_.setInt("uSkyAnimate", state.sky.animate ? 1 : 0);
  sceneShader_.setInt("uTwinkle", state.sky.twinkle ? 1 : 0);
  sceneShader_.setInt("uShootingStars", state.sky.shootingStars ? 1 : 0);
  sceneShader_.setFloat("uSkyRotation", state.sky.rotationOffset);
  sceneShader_.setFloat("uSkyRotationSpeed", state.sky.rotationSpeed);
  sceneShader_.setFloat("uTwinkleStrength", state.sky.twinkleStrength);
  sceneShader_.setFloat("uShootingStarRate", state.sky.shootingStarRate);
  sceneShader_.setFloat("uNebulaStrength", state.sky.nebulaStrength);

  sceneShader_.setInt("uTargetEnabled", state.game.enabled ? 1 : 0);
  sceneShader_.setVec3("uTargetCenter", target.center);
  sceneShader_.setVec3("uTargetNormal", target.normal);
  sceneShader_.setVec3("uTargetRight", target.right);
  sceneShader_.setVec3("uTargetUp", target.up);
  sceneShader_.setFloat("uTargetRadius", state.game.targetRadius);
  sceneShader_.setFloat("uTargetBullseyeFraction", state.game.bullseyeFraction);
  sceneShader_.setFloat("uTargetBrightness", state.game.brightness);
  sceneShader_.setFloat("uTime", sceneTime);

  drawFullscreen();
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void BlackHoleRenderer::accumulateScene(int previousSamples) {
  accumulationTarget_->bind();
  glDisable(GL_BLEND);
  accumulationShader_.use();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, accumulatedScene_->texture());
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, sampleFramebuffer_.texture());
  accumulationShader_.setInt("uPrevious", 0);
  accumulationShader_.setInt("uCurrent", 1);
  accumulationShader_.setInt("uReset", previousSamples == 0 ? 1 : 0);
  accumulationShader_.setFloat(
      "uCurrentWeight", 1.0f / static_cast<float>(previousSamples + 1));
  drawFullscreen();
  std::swap(accumulatedScene_, accumulationTarget_);
  glActiveTexture(GL_TEXTURE0);
}

GLuint BlackHoleRenderer::renderBloom(const AppState& state, int levels) {
  Framebuffer& first = *bloomMips_.front();
  first.bind();
  glClear(GL_COLOR_BUFFER_BIT);
  brightShader_.use();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, accumulatedScene_->texture());
  brightShader_.setInt("uScene", 0);
  brightShader_.setFloat("uThreshold", state.post.bloomThreshold);
  brightShader_.setFloat("uSoftKnee", state.post.bloomSoftKnee);
  brightShader_.setVec2(
      "uTexelSize",
      glm::vec2(
          1.0f / static_cast<float>(accumulatedScene_->width()),
          1.0f / static_cast<float>(accumulatedScene_->height())));
  drawFullscreen();

  for (int level = 1; level < levels; ++level) {
    Framebuffer& source = *bloomMips_[static_cast<std::size_t>(level - 1)];
    Framebuffer& destination = *bloomMips_[static_cast<std::size_t>(level)];
    destination.bind();
    glClear(GL_COLOR_BUFFER_BIT);
    downsampleShader_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture());
    downsampleShader_.setInt("uSource", 0);
    downsampleShader_.setVec2(
        "uTexelSize",
        glm::vec2(
            1.0f / static_cast<float>(source.width()),
            1.0f / static_cast<float>(source.height())));
    drawFullscreen();
  }

  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  for (int level = levels - 1; level > 0; --level) {
    Framebuffer& source = *bloomMips_[static_cast<std::size_t>(level)];
    Framebuffer& destination = *bloomMips_[static_cast<std::size_t>(level - 1)];
    destination.bind();
    upsampleShader_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture());
    upsampleShader_.setInt("uSource", 0);
    upsampleShader_.setVec2(
        "uTexelSize",
        glm::vec2(
            1.0f / static_cast<float>(source.width()),
            1.0f / static_cast<float>(source.height())));
    upsampleShader_.setFloat("uFilterRadius", 1.0f);
    drawFullscreen();
  }
  glDisable(GL_BLEND);
  return first.texture();
}

void BlackHoleRenderer::composite(const AppState& state, GLuint bloomTexture) {
  finalFramebuffer_.bind();
  glClear(GL_COLOR_BUFFER_BIT);
  compositeShader_.use();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, accumulatedScene_->texture());
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, bloomTexture);
  compositeShader_.setInt("uScene", 0);
  compositeShader_.setInt("uBloom", 1);
  compositeShader_.setInt("uBloomEnabled", state.post.bloom ? 1 : 0);
  compositeShader_.setFloat("uBloomStrength", state.post.bloomStrength);
  compositeShader_.setFloat("uExposure", state.render.exposure);
  compositeShader_.setFloat("uVignette", state.post.vignette);
  compositeShader_.setFloat("uChromaticAberration", state.post.chromaticAberration);
  compositeShader_.setVec2(
      "uResolution", glm::vec2(finalFramebuffer_.width(), finalFramebuffer_.height()));
  drawFullscreen();
  glActiveTexture(GL_TEXTURE0);
}

bool BlackHoleRenderer::writeFinalPng(
    const std::string& path, std::string& status) {
  std::vector<std::uint8_t> pixels(
      static_cast<std::size_t>(finalFramebuffer_.width()) *
      static_cast<std::size_t>(finalFramebuffer_.height()) * 4u);
  finalFramebuffer_.bind();
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(
      0,
      0,
      finalFramebuffer_.width(),
      finalFramebuffer_.height(),
      GL_RGBA,
      GL_UNSIGNED_BYTE,
      pixels.data());
  Framebuffer::bindDefault();

  std::string error;
  if (!ImageIO::writePngRgba8(
          path,
          finalFramebuffer_.width(),
          finalFramebuffer_.height(),
          pixels,
          true,
          &error)) {
    status = "Capture failed: " + error;
    return false;
  }
  status = "Saved " + path;
  return true;
}

bool BlackHoleRenderer::exportStill(
    const AppState& state,
    int captureWidth,
    int captureHeight,
    int samples,
    const std::string& path,
    std::string& status) {
  const int previousWidth = width();
  const int previousHeight = height();

  AppState captureState = state;
  captureState.render.paused = true;
  captureState.render.temporalAccumulation = true;
  captureState.render.temporalSamples = std::clamp(samples, 1, 64);
  captureState.performance.automaticPreview = false;
  captureState.performance.cacheScene = true;
  captureState.performance.gpuProfiling = false;

  try {
    resize(std::clamp(captureWidth, 64, 7680), std::clamp(captureHeight, 64, 4320));
    invalidate();
    PerformanceStats captureStats;
    for (int sample = 0; sample < captureState.render.temporalSamples; ++sample) {
      render(captureState, false, captureStats);
    }
    const bool result = writeFinalPng(path, status);
    resize(previousWidth, previousHeight);
    invalidate();
    return result;
  } catch (const std::exception& exception) {
    status = std::string("Capture failed: ") + exception.what();
    resize(previousWidth, previousHeight);
    invalidate();
    return false;
  }
}

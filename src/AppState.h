#pragma once

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <cstdint>
#include <string>

constexpr float EHL_PI = 3.14159265358979323846f;

enum class RightViewMode : int {
  PhotonTrajectory = 0,
  CurvatureSlice = 1,
  FlammEmbedding = 2,
  DartboardArena = 3
};

struct CameraSettings {
  float radius = 16.0f;
  float azimuth = 0.45f;
  float elevation = 0.20f;
  float verticalFovDegrees = 50.0f;
};

struct IntegratorSettings {
  float mass = 1.0f;
  float stepSize = 0.070f;
  int maxSteps = 1050;
  float escapeRadius = 34.0f;
  bool adaptiveStep = true;
};

struct DiskSettings {
  bool enabled = true;
  bool volumetric = true;
  float innerRadius = 3.2f;
  float outerRadius = 8.0f;
  float thickness = 0.24f;
  float opacity = 2.2f;
  float brightness = 1.0f;
  float temperature = 0.48f;
  float turbulence = 0.52f;
  bool doppler = true;
  bool gravitationalRedshift = true;
};

struct SkySettings {
  bool useHdrEnvironment = true;
  bool stars = true;
  bool animate = true;
  bool twinkle = true;
  bool shootingStars = true;
  float rotationSpeed = 0.018f;
  float rotationOffset = 0.0f;
  float twinkleStrength = 0.35f;
  float shootingStarRate = 0.65f;
  float nebulaStrength = 0.75f;
  float hdrStrength = 1.45f;
  float hdrDetailBias = -1.05f;
};

struct PostProcessSettings {
  bool bloom = true;
  float bloomThreshold = 0.75f;
  float bloomSoftKnee = 0.55f;
  float bloomStrength = 0.82f;
  int bloomIterations = 5;
  float vignette = 0.70f;
  float chromaticAberration = 0.0052f;
};

struct RenderSettings {
  float renderScale = 0.78f;
  bool temporalAccumulation = true;
  int temporalSamples = 12;
  float temporalJitter = 1.0f;
  float exposure = 0.3f;
  float backgroundBrightness = 0.25f;
  float ringBoost = 0.20f;
  bool coordinateGrid = false;
  bool animateDisk = true;
  bool paused = false;
};

struct CaptureSettings {
  int width = 3840;
  int height = 2160;
  int samples = 24;
  bool hideOverlays = true;
  bool requestCapture = false;
  std::string outputDirectory = "captures";
  std::string lastPath;
  std::string lastStatus;
};

struct TourSettings {
  bool showTour = true;
  int step = 0;
  int galleryPreset = 0;
  bool autoAdvance = false;
  float autoAdvanceSeconds = 6.0f;
  float elapsed = 0.0f;
};


struct PerformanceSettings {
  bool presentationDemo = false;
  bool automaticPreview = true;
  bool cacheScene = true;
  bool gpuProfiling = true;
  float previewScale = 0.30f;
  float previewStepMultiplier = 2.60f;
  int previewMaxSteps = 320;
  int previewBloomLevels = 2;
  bool previewSimplifyShading = true;
  bool deferCpuTracesDuringPreview = true;
  float settleDelaySeconds = 0.12f;
  float sceneAnimationFps = 12.0f;
  float hoverTraceIntervalSeconds = 0.18f;
};

struct PerformanceStats {
  float cpuFrameMilliseconds = 0.0f;
  float sceneGpuMilliseconds = 0.0f;
  float bloomGpuMilliseconds = 0.0f;
  float compositeGpuMilliseconds = 0.0f;
  float trajectoryGpuMilliseconds = 0.0f;
  bool sceneRendered = false;
  bool bloomRendered = false;
  bool compositeRendered = false;
  bool sceneCacheHit = false;
  bool previewActive = false;
  bool gpuTimersAvailable = false;
  bool cpuTraceDeferred = false;
  int activeBloomLevels = 0;
  int temporalSampleCount = 0;
  int temporalSampleTarget = 0;
  bool temporalConverged = false;
  std::uint64_t sceneRenderCount = 0;
  std::uint64_t sceneCacheHitCount = 0;

  float totalGpuMilliseconds() const {
    return sceneGpuMilliseconds + bloomGpuMilliseconds +
           compositeGpuMilliseconds + trajectoryGpuMilliseconds;
  }
};

struct RayAnimationSettings {
  bool enabled = true;
  bool playing = true;
  bool loop = true;
  bool autoPlayOnSelection = true;
  bool showHead = true;
  bool showOnMainImage = true;
  bool showInTrajectoryView = true;
  float progress = 0.0f;
  float speed = 0.16f;
  float trailFraction = 0.24f;
  float headSize = 5.5f;
};

struct InspectorSettings {
  glm::vec2 selectedUv = glm::vec2(0.5f, 0.5f);
  glm::vec2 hoveredUv = glm::vec2(0.5f, 0.5f);
  bool hoverActive = false;
  bool hoverPreview = true;
  bool hoverTraceDirty = true;
  bool traceFan = true;
  int fanCount = 9;
  float fanSpacing = 0.010f;
  bool showSamplePoints = false;
  bool saveSelectedRequested = false;
  bool clearSavedRequested = false;
};

struct TrajectoryViewSettings {
  float yaw = 0.75f;
  float pitch = 0.35f;
  float distance = 29.0f;
  RightViewMode mode = RightViewMode::PhotonTrajectory;
  bool showGuides = true;
  bool showSavedRays = true;
};

struct GameSettings {
  bool enabled = false;
  bool movingTarget = false;
  bool challengeMode = false;
  bool fireRequested = false;
  bool resetScoreRequested = false;
  float targetDistance = 18.0f;
  float targetAzimuth = 3.55f;
  float targetElevation = 0.04f;
  float targetRadius = 3.4f;
  float bullseyeFraction = 0.12f;
  float orbitSpeed = 0.18f;
  float spin = 0.0f;
  float spinSpeed = 0.32f;
  float brightness = 2.2f;
  int shots = 0;
  int hits = 0;
  int totalScore = 0;
  int lastScore = 0;
};

struct CurvatureViewSettings {
  float sliceZ = 0.0f;
  float extent = 15.0f;
  float heightScale = 1.8f;
  int resolution = 54;
  bool wireframe = true;
  bool upperAndLowerFlamm = true;
};

// Doppler/gravitational-redshift sonification (see Sonification.h/.cpp).
struct SonificationSettings {
  bool enabled = true;
  float baseFrequencyHz = 220.0f;  // pitch heard when shiftFactor == 1 (no shift)
  float volume = 0.35f;            // linear gain while the screen center is on the disk
};

struct AppState {
  CameraSettings camera;
  IntegratorSettings integrator;
  DiskSettings disk;
  SkySettings sky;
  PostProcessSettings post;
  RenderSettings render;
  PerformanceSettings performance;
  RayAnimationSettings animation;
  InspectorSettings inspector;
  TrajectoryViewSettings trajectoryView;
  GameSettings game;
  CurvatureViewSettings curvature;
  CaptureSettings capture;
  TourSettings tour;
  SonificationSettings sonification;

  float imageAspect = 16.0f / 9.0f;
  float simulationTime = 0.0f;
  bool cpuTraceDirty = true;

  void reset() {
    *this = AppState{};
  }

  void sanitize() {
    integrator.mass = std::max(integrator.mass, 0.1f);
    const float horizon = 2.0f * integrator.mass;
    camera.radius = std::max(camera.radius, horizon + 1.0f);
    camera.elevation = std::clamp(camera.elevation, -1.25f, 1.25f);
    camera.verticalFovDegrees = std::clamp(camera.verticalFovDegrees, 20.0f, 100.0f);

    integrator.stepSize = std::clamp(integrator.stepSize, 0.002f, 0.25f);
    integrator.maxSteps = std::clamp(integrator.maxSteps, 64, 1400);
    integrator.escapeRadius = std::max(integrator.escapeRadius, camera.radius + 4.0f);

    disk.innerRadius = std::max(disk.innerRadius, 2.05f * integrator.mass);
    disk.outerRadius = std::max(disk.outerRadius, disk.innerRadius + 0.2f);
    disk.thickness = std::clamp(disk.thickness, 0.02f, 2.0f);
    disk.opacity = std::clamp(disk.opacity, 0.05f, 12.0f);

    render.renderScale = std::clamp(render.renderScale, 0.20f, 1.50f);
    render.temporalSamples = std::clamp(render.temporalSamples, 1, 64);
    render.temporalJitter = std::clamp(render.temporalJitter, 0.0f, 2.0f);
    post.bloomIterations = std::clamp(post.bloomIterations, 2, 8);
    post.chromaticAberration = std::clamp(post.chromaticAberration, 0.0f, 0.01f);
    sky.hdrStrength = std::clamp(sky.hdrStrength, 0.0f, 4.0f);
    sky.hdrDetailBias = std::clamp(sky.hdrDetailBias, -2.0f, 4.0f);
    capture.width = std::clamp(capture.width, 640, 7680);
    capture.height = std::clamp(capture.height, 360, 4320);
    capture.samples = std::clamp(capture.samples, 1, 64);
    tour.step = std::clamp(tour.step, 0, 6);
    tour.galleryPreset = std::clamp(tour.galleryPreset, 0, 5);
    tour.autoAdvanceSeconds = std::clamp(tour.autoAdvanceSeconds, 2.0f, 30.0f);

    performance.previewScale = std::clamp(performance.previewScale, 0.20f, 0.85f);
    performance.previewStepMultiplier = std::clamp(performance.previewStepMultiplier, 1.0f, 4.0f);
    performance.previewMaxSteps = std::clamp(performance.previewMaxSteps, 128, 1000);
    performance.previewBloomLevels = std::clamp(performance.previewBloomLevels, 2, 6);
    performance.settleDelaySeconds = std::clamp(performance.settleDelaySeconds, 0.05f, 1.0f);
    performance.sceneAnimationFps = std::clamp(performance.sceneAnimationFps, 1.0f, 60.0f);
    performance.hoverTraceIntervalSeconds =
        std::clamp(performance.hoverTraceIntervalSeconds, 0.04f, 0.50f);

    sonification.baseFrequencyHz = std::clamp(sonification.baseFrequencyHz, 40.0f, 2000.0f);
    sonification.volume = std::clamp(sonification.volume, 0.0f, 1.0f);

    animation.progress = animation.progress - std::floor(animation.progress);
    animation.speed = std::clamp(animation.speed, 0.005f, 2.0f);
    animation.trailFraction = std::clamp(animation.trailFraction, 0.01f, 1.0f);

    inspector.fanCount = std::clamp(inspector.fanCount, 3, 21);
    if ((inspector.fanCount % 2) == 0) {
      ++inspector.fanCount;
    }
    inspector.selectedUv = glm::clamp(inspector.selectedUv, glm::vec2(0.0f), glm::vec2(1.0f));
    inspector.hoveredUv = glm::clamp(inspector.hoveredUv, glm::vec2(0.0f), glm::vec2(1.0f));

    trajectoryView.pitch = std::clamp(trajectoryView.pitch, -1.45f, 1.45f);
    trajectoryView.distance = std::clamp(trajectoryView.distance, 8.0f, 120.0f);

    game.targetDistance = std::max(game.targetDistance, horizon + 3.0f);
    game.targetRadius = std::clamp(game.targetRadius, 0.4f, 12.0f);
    game.bullseyeFraction = std::clamp(game.bullseyeFraction, 0.03f, 0.35f);
    game.targetElevation = std::clamp(game.targetElevation, -1.35f, 1.35f);

    curvature.extent = std::clamp(curvature.extent, horizon + 2.0f, 40.0f);
    curvature.resolution = std::clamp(curvature.resolution, 16, 100);
    curvature.heightScale = std::clamp(curvature.heightScale, 0.0f, 8.0f);
  }
};

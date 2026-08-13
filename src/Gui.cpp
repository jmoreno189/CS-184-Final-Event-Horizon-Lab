#include "Gui.h"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace {
constexpr float kTopBarHeight = 48.0f;
constexpr float kBottomPanelHeight = 210.0f;

void markPhysicsChanged(AppState& state, bool changed) {
  if (changed) {
    state.cpuTraceDirty = true;
  }
}

void restartAnimation(AppState& state) {
  state.animation.progress = 0.0f;
  state.animation.playing = true;
}

void applyDemoPreset(AppState& state) {
  state.performance.presentationDemo = true;
  // Presentation-performance overlay.  Unlike the old Demo preset, this does
  // NOT replace the selected gallery scene's settled-quality integrator,
  // camera, exposure, or disk settings.  Critical Orbit therefore keeps its
  // small RK4 step and long near-critical trace after interaction settles.
  state.render.temporalAccumulation = true;
  state.render.temporalSamples = std::max(state.render.temporalSamples, 4);

  state.performance.automaticPreview = true;
  state.performance.previewScale = 0.55f;
  state.performance.previewStepMultiplier = 1.80f;
  state.performance.previewMaxSteps = 520;
  state.performance.previewBloomLevels = 3;
  // Keep the expensive scene recognizable while moving: RK2 + reduced
  // resolution supply the speedup, but the volumetric disk and full material
  // shading remain enabled.  Interactive mode is still available when an
  // intentionally aggressive preview is desired.
  state.performance.previewSimplifyShading = false;
  state.performance.deferCpuTracesDuringPreview = true;
  state.performance.settleDelaySeconds = 0.08f;
  state.performance.sceneAnimationFps = 8.0f;
  state.performance.hoverTraceIntervalSeconds = 0.20f;

  // Freeze only scene-time animation so a settled relativistic frame remains
  // cacheable.  The selected-photon overlay is animated separately.
  state.render.paused = true;
  state.inspector.fanCount = std::min(state.inspector.fanCount, 5);
  state.cpuTraceDirty = true;
}

void applyInteractivePreset(AppState& state) {
  state.performance.presentationDemo = false;
  state.integrator.stepSize = 0.095f;
  state.integrator.maxSteps = 680;
  state.integrator.escapeRadius = 28.0f;
  state.render.renderScale = 0.50f;
  state.post.bloomIterations = 4;
  state.post.bloomStrength = 0.60f;
  state.performance.previewScale = 0.25f;
  state.performance.previewStepMultiplier = 3.0f;
  state.performance.previewMaxSteps = 220;
  state.performance.previewBloomLevels = 2;
  state.performance.settleDelaySeconds = 0.09f;
  state.performance.sceneAnimationFps = 10.0f;
  state.render.ringBoost = 0.24f;
  state.cpuTraceDirty = true;
}


void applyBalancedPreset(AppState& state) {
  state.performance.presentationDemo = false;
  state.integrator.stepSize = 0.072f;
  state.integrator.maxSteps = 920;
  state.integrator.escapeRadius = 32.0f;
  state.render.renderScale = 0.68f;
  state.render.exposure = 1.14f;
  state.disk.volumetric = true;
  state.post.bloom = true;
  state.post.bloomIterations = 5;
  state.post.bloomStrength = 0.72f;
  state.performance.previewScale = 0.32f;
  state.performance.previewStepMultiplier = 2.5f;
  state.performance.previewMaxSteps = 340;
  state.performance.previewBloomLevels = 2;
  state.performance.settleDelaySeconds = 0.12f;
  state.performance.sceneAnimationFps = 14.0f;
  state.sky.animate = true;
  state.sky.twinkle = true;
  state.sky.shootingStars = true;
  state.render.coordinateGrid = false;
  state.cpuTraceDirty = true;
}

void applyCinematicPreset(AppState& state) {
  state.performance.presentationDemo = false;
  state.integrator.stepSize = 0.052f;
  state.integrator.maxSteps = 1250;
  state.integrator.escapeRadius = 38.0f;
  state.render.renderScale = 0.94f;
  state.render.exposure = 1.12f;
  state.disk.volumetric = true;
  state.disk.thickness = 0.38f;
  state.disk.opacity = 2.35f;
  state.post.bloom = true;
  state.post.bloomIterations = 6;
  state.post.bloomStrength = 0.82f;
  state.performance.previewScale = 0.28f;
  state.performance.previewStepMultiplier = 2.8f;
  state.performance.previewMaxSteps = 300;
  state.performance.previewBloomLevels = 2;
  state.performance.settleDelaySeconds = 0.12f;
  state.performance.sceneAnimationFps = 18.0f;
  state.sky.animate = true;
  state.sky.twinkle = true;
  state.sky.shootingStars = true;
  state.render.coordinateGrid = false;
  state.cpuTraceDirty = true;
}

void applyScientificPreset(AppState& state) {
  state.performance.presentationDemo = false;
  state.integrator.stepSize = 0.030f;
  state.integrator.maxSteps = 1400;
  state.integrator.escapeRadius = 28.0f;
  state.render.renderScale = 0.55f;
  state.render.coordinateGrid = true;
  state.render.ringBoost = 0.0f;
  state.post.bloomStrength = 0.25f;
  state.performance.previewScale = 0.30f;
  state.performance.previewStepMultiplier = 2.4f;
  state.performance.previewMaxSteps = 360;
  state.performance.previewBloomLevels = 2;
  state.performance.settleDelaySeconds = 0.12f;
  state.performance.sceneAnimationFps = 10.0f;
  state.inspector.traceFan = true;
  state.trajectoryView.mode = RightViewMode::CurvatureSlice;
  state.cpuTraceDirty = true;
}

void applyDartsPreset(AppState& state) {
  state.performance.presentationDemo = false;
  state.game.enabled = true;
  state.game.challengeMode = false;
  state.trajectoryView.mode = RightViewMode::DartboardArena;
  state.camera.radius = 16.0f;
  state.camera.azimuth = 0.45f;
  state.camera.elevation = 0.12f;
  state.game.targetAzimuth = state.camera.azimuth + EHL_PI;
  state.game.targetElevation = -0.02f;
  state.game.targetDistance = 18.0f;
  state.animation.enabled = true;
  state.animation.playing = true;
  state.animation.showOnMainImage = true;
  state.cpuTraceDirty = true;
}


const char* galleryPresetDescription(int preset) {
  static const char* descriptions[] = {
      "A clean lensed HDR sky with the disk disabled, designed to make duplicated stars and the Einstein-ring structure easy to read.",
      "A low camera angle, bright volumetric disk, strong Doppler asymmetry, and cinematic bloom for the portfolio hero shot.",
      "A selected near-critical ray winds close to r = 3M while the right panel presents the glowing trajectory ribbon.",
      "The custom HDR environment becomes the subject: recognizable nebulae and hero stars are stretched and multiplied by lensing.",
      "A validation-oriented view that pairs the coordinate grid with the curvature-slice laboratory and conservative post-processing.",
      "The lensed dartboard game with a visible target, animated photon, and a trajectory view suitable for live demonstrations."};
  return descriptions[std::clamp(preset, 0, 5)];
}

void applyGalleryPreset(AppState& state, int preset) {
  const bool preservePresentationDemo = state.performance.presentationDemo;
  state.game.enabled = false;
  state.render.coordinateGrid = false;
  state.sky.useHdrEnvironment = true;
  state.sky.hdrStrength = 1.0f;
  state.render.temporalAccumulation = true;
  state.render.temporalSamples = 12;
  state.trajectoryView.mode = RightViewMode::PhotonTrajectory;
  state.animation.enabled = true;
  state.animation.playing = true;
  state.animation.progress = 0.0f;
  state.animation.showOnMainImage = true;
  state.inspector.traceFan = true;

  switch (std::clamp(preset, 0, 5)) {
    case 0:  // Einstein Ring
      applyBalancedPreset(state);
      state.disk.enabled = false;
      state.camera.radius = 17.5f;
      state.camera.azimuth = 0.10f;
      state.camera.elevation = 0.03f;
      state.camera.verticalFovDegrees = 43.0f;
      state.sky.hdrStrength = 1.25f;
      state.post.bloomStrength = 0.55f;
      state.inspector.selectedUv = glm::vec2(0.612f, 0.500f);
      break;
    case 1:  // Edge-on Inferno
      applyCinematicPreset(state);
      state.disk.enabled = true;
      state.disk.volumetric = true;
      state.disk.brightness = 3.7f;
      state.disk.opacity = 2.55f;
      state.disk.thickness = 0.30f;
      state.camera.radius = 15.0f;
      state.camera.azimuth = 0.55f;
      state.camera.elevation = 0.055f;
      state.post.bloomStrength = 0.95f;
      state.inspector.selectedUv = glm::vec2(0.565f, 0.505f);
      break;
    case 2:  // Critical Orbit
      applyBalancedPreset(state);
      state.disk.enabled = true;
      state.camera.radius = 16.0f;
      state.camera.elevation = 0.18f;
      state.integrator.stepSize = 0.045f;
      state.integrator.maxSteps = 1300;
      // The reduced GPU solver buys enough headroom to sharpen the showcase
      // preset without returning to the old full-frame cost.
      state.render.renderScale = 0.78f;
      state.inspector.selectedUv = glm::vec2(0.592f, 0.498f);
      state.animation.speed = 0.11f;
      state.animation.trailFraction = 0.38f;
      state.trajectoryView.distance = 24.0f;
      break;
    case 3:  // Deep Space Lens
      applyCinematicPreset(state);
      state.disk.enabled = false;
      state.sky.hdrStrength = 1.55f;
      state.sky.nebulaStrength = 0.25f;
      state.sky.shootingStars = true;
      state.camera.radius = 20.0f;
      state.camera.elevation = -0.10f;
      state.render.exposure = 1.28f;
      state.inspector.selectedUv = glm::vec2(0.63f, 0.46f);
      break;
    case 4:  // Curvature Atlas
      applyScientificPreset(state);
      state.disk.enabled = false;
      state.sky.hdrStrength = 0.55f;
      state.trajectoryView.mode = RightViewMode::CurvatureSlice;
      state.curvature.sliceZ = 0.0f;
      state.curvature.heightScale = 2.4f;
      break;
    case 5:  // Photon Darts
    default:
      applyDartsPreset(state);
      state.render.temporalSamples = 8;
      break;
  }
  if (preservePresentationDemo) {
    applyDemoPreset(state);
  }
  state.cpuTraceDirty = true;
  state.inspector.hoverTraceDirty = true;
}

const char* tourTitle(int step) {
  static const char* titles[] = {
      "Welcome to Event Horizon Lab",
      "1. Read the relativistic camera",
      "2. Inspect one pixel's photon",
      "3. Watch the slowed trajectory",
      "4. Explore the geometry laboratory",
      "5. Play Photon Darts",
      "6. Capture a portfolio still"};
  return titles[std::clamp(step, 0, 6)];
}

const char* tourBody(int step) {
  static const char* bodies[] = {
      "This guided tour highlights the synchronized GPU image renderer, CPU geodesic inspector, scientific views, game mode, and export pipeline. Nothing here is a pre-rendered video.",
      "Right-drag the main image to orbit the observer and use the wheel to move radially. During interaction the renderer uses its fast preview path; after you stop, temporal samples progressively refine the image.",
      "Hover for a lightweight diagnostic ray. Click any pixel to pin the exact null geodesic used by that screen direction. Shift-click saves several rays for comparison.",
      "Use Play Ray and Restart Ray in the top bar. The photon is revealed by arc length at an intentionally slowed entertainment speed, with matching overlays in both views.",
      "Switch the right panel among Photon Trajectory, Curvature Slice, Flamm Embedding, and Dartboard Arena. These are explanatory slices or embeddings, not a claim that four-dimensional spacetime is literally a rubber sheet.",
      "Choose the Photon Darts gallery preset, aim by clicking the lensed image, and fire. The target intersection is tested along the curved geodesic, so the dartboard can appear distorted or multiply imaged.",
      "Open Cinematic Rendering, choose 1080p or 4K, set temporal samples, and export a PNG. The capture renders off-screen at the requested resolution and restores the interactive viewport afterward."};
  return bodies[std::clamp(step, 0, 6)];
}

ImVec4 outcomeColor(RayOutcome outcome) {
  switch (outcome) {
    case RayOutcome::Escaped:
      return ImVec4(0.22f, 0.82f, 1.0f, 1.0f);
    case RayOutcome::Captured:
      return ImVec4(1.0f, 0.22f, 0.14f, 1.0f);
    case RayOutcome::DiskHit:
      return ImVec4(1.0f, 0.70f, 0.15f, 1.0f);
    case RayOutcome::TargetHit:
      return ImVec4(0.12f, 1.0f, 0.50f, 1.0f);
    case RayOutcome::StepLimit:
    default:
      return ImVec4(0.78f, 0.54f, 1.0f, 1.0f);
  }
}

ImU32 pathColor(RayOutcome outcome, int alpha) {
  switch (outcome) {
    case RayOutcome::Captured:
      return IM_COL32(255, 62, 40, alpha);
    case RayOutcome::DiskHit:
      return IM_COL32(255, 184, 48, alpha);
    case RayOutcome::TargetHit:
      return IM_COL32(50, 255, 128, alpha);
    case RayOutcome::Escaped:
      return IM_COL32(70, 210, 255, alpha);
    case RayOutcome::StepLimit:
    default:
      return IM_COL32(202, 132, 255, alpha);
  }
}

void helpMarker(const char* text) {
  ImGui::SameLine();
  ImGui::TextDisabled("(?)");
  if (ImGui::IsItemHovered()) {
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 31.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
}

bool projectPoint(
    const AppState& state,
    const glm::vec3& point,
    glm::vec2& uv) {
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
  const glm::vec3 relative = point - cameraPosition;
  const float depth = glm::dot(relative, forward);
  if (depth <= 0.025f) {
    return false;
  }

  const float tanHalfFov = std::tan(glm::radians(state.camera.verticalFovDegrees) * 0.5f);
  const float ndcX = glm::dot(relative, right) /
                     (depth * tanHalfFov * std::max(state.imageAspect, 1.0e-5f));
  const float ndcY = glm::dot(relative, up) / (depth * tanHalfFov);
  uv = glm::vec2(0.5f * (ndcX + 1.0f), 0.5f * (ndcY + 1.0f));
  return uv.x > -0.15f && uv.x < 1.15f && uv.y > -0.15f && uv.y < 1.15f;
}

void drawProjectedPath(
    ImDrawList* drawList,
    const AppState& state,
    const RayPath& path,
    const ImVec2& imageMinimum,
    const ImVec2& imageMaximum,
    bool animated,
    bool hover) {
  if (path.points.size() < 2 || path.totalLength <= 1.0e-6f ||
      path.cumulativeLength.size() != path.points.size()) {
    return;
  }

  const float end = animated ? state.animation.progress : 1.0f;
  const float start = animated ? std::max(0.0f, end - state.animation.trailFraction) : 0.0f;
  const float width = imageMaximum.x - imageMinimum.x;
  const float height = imageMaximum.y - imageMinimum.y;

  glm::vec3 previousWorld = path.sampleProgress(start);
  glm::vec2 previousUv;
  bool previousVisible = projectPoint(state, previousWorld, previousUv);
  const int baseAlpha = hover ? 95 : 225;

  const int samples = std::clamp(static_cast<int>((end - start) * 520.0f), 12, 420);
  for (int i = 1; i <= samples; ++i) {
    const float fraction = static_cast<float>(i) / samples;
    const float progress = glm::mix(start, end, fraction);
    const glm::vec3 world = path.sampleProgress(progress);
    glm::vec2 currentUv;
    const bool currentVisible = projectPoint(state, world, currentUv);
    if (previousVisible && currentVisible) {
      const ImVec2 p0(
          imageMinimum.x + previousUv.x * width,
          imageMaximum.y - previousUv.y * height);
      const ImVec2 p1(
          imageMinimum.x + currentUv.x * width,
          imageMaximum.y - currentUv.y * height);
      const float fade = animated ? fraction : 1.0f;
      const int alpha = static_cast<int>(baseAlpha * std::clamp(fade, 0.08f, 1.0f));
      drawList->AddLine(p0, p1, pathColor(path.diagnostics.outcome, alpha / 4), hover ? 3.0f : 7.0f);
      drawList->AddLine(p0, p1, pathColor(path.diagnostics.outcome, alpha), hover ? 1.0f : 2.1f);
    }
    previousUv = currentUv;
    previousVisible = currentVisible;
  }

  if (!hover && state.animation.showHead && (!animated || end > 0.0f)) {
    glm::vec2 headUv;
    if (projectPoint(state, path.sampleProgress(end), headUv)) {
      const ImVec2 head(
          imageMinimum.x + headUv.x * width,
          imageMaximum.y - headUv.y * height);
      drawList->AddCircleFilled(head, state.animation.headSize + 5.0f, IM_COL32(255, 180, 70, 48), 24);
      drawList->AddCircleFilled(head, state.animation.headSize, IM_COL32(255, 248, 194, 245), 24);
    }
  }
}

const char* rightModeName(RightViewMode mode) {
  switch (mode) {
    case RightViewMode::CurvatureSlice:
      return "Curvature Slice";
    case RightViewMode::FlammEmbedding:
      return "Flamm Embedding";
    case RightViewMode::DartboardArena:
      return "Dartboard Arena";
    case RightViewMode::PhotonTrajectory:
    default:
      return "Photon Trajectory";
  }
}
}  // namespace

void Gui::applyStyle() {
  ImGui::StyleColorsDark();
  ImGuiStyle& style = ImGui::GetStyle();
  style.WindowRounding = 8.0f;
  style.ChildRounding = 7.0f;
  style.FrameRounding = 6.0f;
  style.PopupRounding = 7.0f;
  style.ScrollbarRounding = 8.0f;
  style.GrabRounding = 6.0f;
  style.WindowBorderSize = 1.0f;
  style.FrameBorderSize = 0.0f;
  style.WindowPadding = ImVec2(12.0f, 11.0f);
  style.FramePadding = ImVec2(8.0f, 5.0f);
  style.ItemSpacing = ImVec2(8.0f, 7.0f);

  ImVec4* colors = style.Colors;
  colors[ImGuiCol_WindowBg] = ImVec4(0.018f, 0.022f, 0.038f, 1.0f);
  colors[ImGuiCol_ChildBg] = ImVec4(0.014f, 0.017f, 0.030f, 1.0f);
  colors[ImGuiCol_PopupBg] = ImVec4(0.026f, 0.031f, 0.052f, 0.98f);
  colors[ImGuiCol_Border] = ImVec4(0.12f, 0.22f, 0.36f, 0.80f);
  colors[ImGuiCol_FrameBg] = ImVec4(0.050f, 0.067f, 0.105f, 1.0f);
  colors[ImGuiCol_FrameBgHovered] = ImVec4(0.075f, 0.12f, 0.19f, 1.0f);
  colors[ImGuiCol_FrameBgActive] = ImVec4(0.11f, 0.16f, 0.24f, 1.0f);
  colors[ImGuiCol_TitleBg] = ImVec4(0.018f, 0.026f, 0.047f, 1.0f);
  colors[ImGuiCol_TitleBgActive] = ImVec4(0.026f, 0.055f, 0.095f, 1.0f);
  colors[ImGuiCol_Button] = ImVec4(0.055f, 0.22f, 0.36f, 1.0f);
  colors[ImGuiCol_ButtonHovered] = ImVec4(0.08f, 0.39f, 0.58f, 1.0f);
  colors[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.58f, 0.72f, 1.0f);
  colors[ImGuiCol_Header] = ImVec4(0.065f, 0.17f, 0.29f, 1.0f);
  colors[ImGuiCol_HeaderHovered] = ImVec4(0.075f, 0.31f, 0.48f, 1.0f);
  colors[ImGuiCol_HeaderActive] = ImVec4(0.09f, 0.44f, 0.60f, 1.0f);
  colors[ImGuiCol_SliderGrab] = ImVec4(0.12f, 0.72f, 0.88f, 1.0f);
  colors[ImGuiCol_SliderGrabActive] = ImVec4(0.36f, 0.92f, 1.0f, 1.0f);
  colors[ImGuiCol_CheckMark] = ImVec4(0.25f, 0.90f, 1.0f, 1.0f);
  colors[ImGuiCol_Separator] = ImVec4(0.12f, 0.25f, 0.40f, 0.85f);
}

GuiLayout Gui::draw(
    AppState& state,
    GLuint imageTexture,
    GLuint trajectoryTexture,
    const RayPath& selectedPath,
    const RayPath* hoverPath,
    const std::vector<RayPath>& fanPaths,
    std::size_t savedRayCount,
    float framesPerSecond,
    const PerformanceStats& performanceStats,
    int imageRenderWidth,
    int imageRenderHeight) {
  GuiLayout layout;
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  const ImVec2 workPosition = viewport->WorkPos;
  const ImVec2 workSize = viewport->WorkSize;

  const float controlWidth = std::clamp(workSize.x * 0.225f, 315.0f, 390.0f);
  const float trajectoryWidth = std::clamp(workSize.x * 0.315f, 410.0f, 600.0f);
  const float centerWidth = std::max(workSize.x - controlWidth - trajectoryWidth, 280.0f);
  const float centerHeight = std::max(workSize.y - kTopBarHeight - kBottomPanelHeight, 240.0f);

  const ImGuiWindowFlags fixedFlags =
      ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;

  ImGui::SetNextWindowPos(workPosition);
  ImGui::SetNextWindowSize(ImVec2(workSize.x, kTopBarHeight));
  ImGui::Begin(
      "##TopBar",
      nullptr,
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
          ImGuiWindowFlags_NoSavedSettings);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted("EVENT HORIZON LAB");
  ImGui::SameLine(0.0f, 20.0f);
  if (ImGui::Button(state.performance.presentationDemo ? "Demo ON" : "Demo")) {
    applyDemoPreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button("Interactive")) {
    applyInteractivePreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button("Balanced")) {
    applyBalancedPreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button("Cinematic")) {
    applyCinematicPreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button("Scientific")) {
    applyScientificPreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button("Photon Darts")) {
    applyDartsPreset(state);
  }
  ImGui::SameLine();
  if (ImGui::Button(state.animation.playing ? "Pause Ray" : "Play Ray")) {
    state.animation.playing = !state.animation.playing;
  }
  ImGui::SameLine();
  if (ImGui::Button("Restart Ray")) {
    restartAnimation(state);
  }
  ImGui::SameLine();
  if (ImGui::Button(state.render.paused ? "Resume Scene" : "Pause Scene")) {
    state.render.paused = !state.render.paused;
  }
  ImGui::SameLine();
  if (ImGui::Button("Guided Tour")) {
    state.tour.showTour = true;
  }
  // Keep the presentation readout visually stable. The profiler itself still
  // updates every frame; only the displayed numbers are refreshed at a human-
  // readable cadence so rapidly changing digits do not shimmer in recordings.
  static float displayedFps = framesPerSecond;
  static float displayedGpuMs = performanceStats.totalGpuMilliseconds();
  static double lastStatsDisplayUpdate = -1.0;
  const double statsNow = ImGui::GetTime();
  if (lastStatsDisplayUpdate < 0.0 || statsNow - lastStatsDisplayUpdate >= 0.20) {
    displayedFps = 0.72f * displayedFps + 0.28f * framesPerSecond;
    displayedGpuMs =
        0.72f * displayedGpuMs + 0.28f * performanceStats.totalGpuMilliseconds();
    lastStatsDisplayUpdate = statsNow;
  }

  ImGui::SameLine();
  const float statsStartX = ImGui::GetCursorPosX();
  const float fpsSlotWidth = ImGui::CalcTextSize("999.9 FPS").x;
  const float statusSlotWidth = ImGui::CalcTextSize("SCENE CACHED").x;
  const float statusX = statsStartX + fpsSlotWidth + 14.0f;
  const float gpuX = statusX + statusSlotWidth + 12.0f;

  // The explicit cursor positions reserve fixed slots, so switching between
  // PREVIEW / FULL QUALITY / SCENE CACHED cannot push the GPU timing sideways.
  ImGui::TextDisabled("%5.1f FPS", displayedFps);
  ImGui::SameLine(statusX, 0.0f);
  if (performanceStats.previewActive) {
    ImGui::TextColored(ImVec4(1.0f, 0.74f, 0.18f, 1.0f), "PREVIEW");
  } else if (performanceStats.sceneCacheHit) {
    ImGui::TextColored(ImVec4(0.18f, 0.92f, 0.62f, 1.0f), "SCENE CACHED");
  } else {
    ImGui::TextColored(ImVec4(0.26f, 0.78f, 1.0f, 1.0f), "FULL QUALITY");
  }
  if (performanceStats.gpuTimersAvailable) {
    ImGui::SameLine(gpuX, 0.0f);
    ImGui::TextDisabled("GPU %5.1f ms", displayedGpuMs);
  }
  ImGui::End();

  ImGui::SetNextWindowPos(ImVec2(workPosition.x, workPosition.y + kTopBarHeight));
  ImGui::SetNextWindowSize(ImVec2(controlWidth, workSize.y - kTopBarHeight));
  ImGui::Begin("Controls", nullptr, fixedFlags);

  if (ImGui::CollapsingHeader("Showcase Gallery", ImGuiTreeNodeFlags_DefaultOpen)) {
    const char* names[] = {
        "Einstein Ring", "Edge-on Inferno", "Critical Orbit",
        "Deep Space Lens", "Curvature Atlas", "Photon Darts Arena"};
    ImGui::Combo("Scene", &state.tour.galleryPreset, names, 6);
    ImGui::TextWrapped("%s", galleryPresetDescription(state.tour.galleryPreset));
    if (ImGui::Button("Load showcase scene", ImVec2(-1.0f, 30.0f))) {
      applyGalleryPreset(state, state.tour.galleryPreset);
    }
  }

  if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
    bool changed = false;
    const float minimumRadius = 2.0f * state.integrator.mass + 1.0f;
    changed |= ImGui::SliderFloat("Radius", &state.camera.radius, minimumRadius, 40.0f, "%.2f M");
    changed |= ImGui::SliderAngle("Azimuth", &state.camera.azimuth, -180.0f, 180.0f);
    changed |= ImGui::SliderAngle("Elevation", &state.camera.elevation, -70.0f, 70.0f);
    changed |= ImGui::SliderFloat(
        "Vertical FOV", &state.camera.verticalFovDegrees, 25.0f, 90.0f, "%.1f deg");
    markPhysicsChanged(state, changed);
    ImGui::TextDisabled("Main image: right-drag orbit, wheel zoom");
  }

  if (ImGui::CollapsingHeader("Spacetime Integrator", ImGuiTreeNodeFlags_DefaultOpen)) {
    bool changed = false;
    changed |= ImGui::SliderFloat("Mass scale", &state.integrator.mass, 0.5f, 2.5f, "%.2f");
    changed |= ImGui::SliderFloat(
        "RK4 step", &state.integrator.stepSize, 0.005f, 0.120f, "%.4f", ImGuiSliderFlags_Logarithmic);
    changed |= ImGui::SliderInt("Maximum steps", &state.integrator.maxSteps, 200, 1400);
    changed |= ImGui::SliderFloat("Escape radius", &state.integrator.escapeRadius, 20.0f, 80.0f, "%.1f M");
    changed |= ImGui::Checkbox("Adaptive near horizon", &state.integrator.adaptiveStep);
    markPhysicsChanged(state, changed);
    helpMarker("Each image pixel and selected diagnostic ray follows a numerically integrated Schwarzschild null geodesic.");
  }

  if (ImGui::CollapsingHeader("Accretion Disk", ImGuiTreeNodeFlags_DefaultOpen)) {
    bool geometryChanged = ImGui::Checkbox("Enabled##disk", &state.disk.enabled);
    geometryChanged |= ImGui::Checkbox("Volumetric emission", &state.disk.volumetric);
    geometryChanged |= ImGui::SliderFloat("Inner radius", &state.disk.innerRadius, 2.1f, 10.0f, "%.2f M");
    geometryChanged |= ImGui::SliderFloat("Outer radius", &state.disk.outerRadius, 8.0f, 24.0f, "%.2f M");
    markPhysicsChanged(state, geometryChanged);
    ImGui::SliderFloat("Thickness", &state.disk.thickness, 0.03f, 1.2f, "%.3f M");
    ImGui::SliderFloat("Opacity", &state.disk.opacity, 0.1f, 7.0f, "%.2f");
    ImGui::SliderFloat("Brightness", &state.disk.brightness, 0.2f, 7.0f, "%.2f");
    ImGui::SliderFloat("Temperature", &state.disk.temperature, 0.2f, 1.5f, "%.2f");
    ImGui::SliderFloat("Turbulence", &state.disk.turbulence, 0.0f, 1.0f, "%.2f");
    ImGui::Checkbox("Relativistic Doppler", &state.disk.doppler);
    ImGui::Checkbox("Gravitational redshift", &state.disk.gravitationalRedshift);
    ImGui::Checkbox("Animate disk", &state.render.animateDisk);
  }

  if (ImGui::CollapsingHeader("Sonification", ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::Checkbox("Enabled##sonification", &state.sonification.enabled);
    ImGui::SliderFloat("Volume", &state.sonification.volume, 0.0f, 1.0f, "%.2f");
    ImGui::SliderFloat("Base pitch", &state.sonification.baseFrequencyHz, 80.0f, 880.0f, "%.0f Hz");
    helpMarker("A background tone whose pitch is driven by the same Doppler beaming and gravitational redshift shading the disk. Orbit the camera (right-drag on the main image) to hear it bend.");
  }

  if (ImGui::CollapsingHeader("Cinematic Rendering", ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::SliderFloat("Resolution scale", &state.render.renderScale, 0.25f, 1.35f, "%.2fx");
    ImGui::SliderFloat("Exposure", &state.render.exposure, 0.20f, 3.0f, "%.2f");
    ImGui::SliderFloat("Background", &state.render.backgroundBrightness, 0.0f, 2.5f, "%.2f");
    ImGui::SliderFloat("Photon-ring aid", &state.render.ringBoost, 0.0f, 0.8f, "%.2f");
    ImGui::Checkbox("Bloom", &state.post.bloom);
    if (state.post.bloom) {
      ImGui::SliderFloat("Bloom threshold", &state.post.bloomThreshold, 0.2f, 3.0f, "%.2f");
      ImGui::SliderFloat("Bloom strength", &state.post.bloomStrength, 0.0f, 2.5f, "%.2f");
      ImGui::SliderInt("Bloom mip levels", &state.post.bloomIterations, 2, 8);
    }
    ImGui::SliderFloat("Vignette", &state.post.vignette, 0.0f, 0.8f, "%.2f");
    ImGui::SliderFloat("Chromatic aberration", &state.post.chromaticAberration, 0.0f, 0.006f, "%.4f");
    ImGui::Checkbox("Coordinate grid", &state.render.coordinateGrid);
    ImGui::SeparatorText("Temporal antialiasing");
    ImGui::Checkbox("Progressive temporal accumulation", &state.render.temporalAccumulation);
    if (state.render.temporalAccumulation) {
      ImGui::SliderInt("Temporal samples", &state.render.temporalSamples, 1, 32);
      ImGui::SliderFloat("Subpixel jitter", &state.render.temporalJitter, 0.0f, 1.5f, "%.2f px");
      ImGui::ProgressBar(
          performanceStats.temporalSampleTarget > 0
              ? static_cast<float>(performanceStats.temporalSampleCount) /
                    static_cast<float>(performanceStats.temporalSampleTarget)
              : 0.0f,
          ImVec2(-1.0f, 0.0f),
          performanceStats.temporalConverged ? "Converged" : "Refining image");
      helpMarker("Temporal samples converge while the scene is static or paused. Live disk, sky, meteor, and target animation use one fresh sample per frame to avoid ghost trails. High-resolution PNG export automatically freezes animation and uses the full requested sample count.");
    }
    ImGui::SeparatorText("High-resolution PNG export");
    if (ImGui::Button("1080p")) {
      state.capture.width = 1920;
      state.capture.height = 1080;
    }
    ImGui::SameLine();
    if (ImGui::Button("4K UHD")) {
      state.capture.width = 3840;
      state.capture.height = 2160;
    }
    ImGui::SameLine();
    if (ImGui::Button("Square 2K")) {
      state.capture.width = 2048;
      state.capture.height = 2048;
    }
    ImGui::SliderInt("Capture width", &state.capture.width, 640, 7680);
    ImGui::SliderInt("Capture height", &state.capture.height, 360, 4320);
    ImGui::SliderInt("Capture samples", &state.capture.samples, 1, 48);
    if (ImGui::Button("EXPORT PORTFOLIO PNG", ImVec2(-1.0f, 34.0f))) {
      state.capture.requestCapture = true;
    }
    if (!state.capture.lastStatus.empty()) {
      ImGui::TextWrapped("%s", state.capture.lastStatus.c_str());
    }
    helpMarker("The interactive view is rendered off-screen at the requested resolution, progressively accumulated, tone-mapped, and written as a dependency-free PNG. The viewport is restored after export.");
  }

  if (ImGui::CollapsingHeader("Performance and Profiling", ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::Checkbox("Automatic interaction preview", &state.performance.automaticPreview);
    ImGui::Checkbox("Cache unchanged scene", &state.performance.cacheScene);
    ImGui::Checkbox("GPU timer queries", &state.performance.gpuProfiling);
    if (state.performance.automaticPreview) {
      ImGui::SliderFloat("Preview resolution", &state.performance.previewScale, 0.20f, 0.75f, "%.2fx");
      ImGui::SliderFloat("Preview step multiplier", &state.performance.previewStepMultiplier, 1.0f, 3.5f, "%.2fx");
      ImGui::SliderInt("Preview step cap", &state.performance.previewMaxSteps, 160, 900);
      ImGui::SliderInt("Preview bloom levels", &state.performance.previewBloomLevels, 2, 5);
      ImGui::Checkbox("Simplify preview shading", &state.performance.previewSimplifyShading);
      ImGui::Checkbox("Defer CPU ray fan while moving", &state.performance.deferCpuTracesDuringPreview);
      ImGui::SliderFloat("Full-quality settle delay", &state.performance.settleDelaySeconds, 0.05f, 0.60f, "%.2f s");
    }
    ImGui::SliderFloat("Animated scene refresh", &state.performance.sceneAnimationFps, 4.0f, 60.0f, "%.0f Hz");
    ImGui::SliderFloat("Hover trace interval", &state.performance.hoverTraceIntervalSeconds, 0.05f, 0.35f, "%.2f s");
    ImGui::Separator();
    ImGui::Text("CPU frame: %.2f ms", performanceStats.cpuFrameMilliseconds);
    if (performanceStats.gpuTimersAvailable) {
      ImGui::Text("Geodesic scene: %.2f ms", performanceStats.sceneGpuMilliseconds);
      ImGui::Text("Bloom pyramid: %.2f ms", performanceStats.bloomGpuMilliseconds);
      ImGui::Text("Composite: %.2f ms", performanceStats.compositeGpuMilliseconds);
      ImGui::Text("Trajectory view: %.2f ms", performanceStats.trajectoryGpuMilliseconds);
    } else {
      ImGui::TextDisabled("GPU timer queries are unavailable on this driver.");
    }
    const std::uint64_t totalSceneRequests =
        performanceStats.sceneRenderCount + performanceStats.sceneCacheHitCount;
    const float cacheHitRate = totalSceneRequests > 0
        ? 100.0f * static_cast<float>(performanceStats.sceneCacheHitCount) /
              static_cast<float>(totalSceneRequests)
        : 0.0f;
    ImGui::TextDisabled(
        "Scene renders: %llu | cache hits: %llu (%.1f%%) | bloom levels: %d",
        static_cast<unsigned long long>(performanceStats.sceneRenderCount),
        static_cast<unsigned long long>(performanceStats.sceneCacheHitCount),
        cacheHitRate,
        performanceStats.activeBloomLevels);
    ImGui::TextDisabled(
        "Temporal accumulation: %d/%d samples%s",
        performanceStats.temporalSampleCount,
        performanceStats.temporalSampleTarget,
        performanceStats.temporalConverged ? " (converged)" : "");
    if (performanceStats.cpuTraceDeferred) {
      ImGui::TextColored(
          ImVec4(1.0f, 0.74f, 0.18f, 1.0f),
          "CPU selected/fan trace deferred until interaction settles");
    }
    helpMarker("While a slider or camera is moving, the program switches to a lower-resolution RK2 preview, fewer bloom levels, and optionally cheaper sky/disk shading. Expensive CPU fan retracing can also wait until interaction settles. Full-resolution RK4 and full cinematic shading return automatically afterward. Unchanged HDR scene, bloom, and composite stages are reused independently.");
  }

  if (ImGui::CollapsingHeader("Animated Starfield")) {
    ImGui::Checkbox("HDR environment map", &state.sky.useHdrEnvironment);
    if (state.sky.useHdrEnvironment) {
      ImGui::SliderFloat("HDR intensity", &state.sky.hdrStrength, 0.0f, 3.0f, "%.2f");
      ImGui::SliderFloat("HDR mip bias", &state.sky.hdrDetailBias, -1.5f, 3.0f, "%.2f");
    }
    ImGui::Checkbox("Procedural stars", &state.sky.stars);
    ImGui::Checkbox("Rotate sky", &state.sky.animate);
    ImGui::SliderFloat("Rotation speed", &state.sky.rotationSpeed, -0.15f, 0.15f, "%.3f");
    ImGui::SliderAngle("Sky offset", &state.sky.rotationOffset, -180.0f, 180.0f);
    ImGui::Checkbox("Twinkle", &state.sky.twinkle);
    ImGui::SliderFloat("Twinkle strength", &state.sky.twinkleStrength, 0.0f, 0.5f, "%.2f");
    ImGui::Checkbox("Lensed shooting stars", &state.sky.shootingStars);
    ImGui::SliderFloat("Meteor speed", &state.sky.shootingStarRate, 0.1f, 3.0f, "%.2f");
    ImGui::SliderFloat("Nebula strength", &state.sky.nebulaStrength, 0.0f, 2.5f, "%.2f");
  }

  if (ImGui::CollapsingHeader("Photon Animation", ImGuiTreeNodeFlags_DefaultOpen)) {
    ImGui::Checkbox("Slow-motion photon", &state.animation.enabled);
    ImGui::Checkbox("Loop", &state.animation.loop);
    ImGui::Checkbox("Auto-play selection", &state.animation.autoPlayOnSelection);
    ImGui::SliderFloat("Entertainment speed", &state.animation.speed, 0.01f, 0.8f, "%.3f");
    ImGui::SliderFloat("Trail length", &state.animation.trailFraction, 0.02f, 1.0f, "%.2f");
    ImGui::SliderFloat("Photon head size", &state.animation.headSize, 2.0f, 12.0f, "%.1f px");
    ImGui::Checkbox("Overlay on main image", &state.animation.showOnMainImage);
    ImGui::Checkbox("Animate in 3D view", &state.animation.showInTrajectoryView);
    ImGui::ProgressBar(state.animation.progress, ImVec2(-1.0f, 0.0f));
  }

  if (ImGui::CollapsingHeader("Ray Inspector", ImGuiTreeNodeFlags_DefaultOpen)) {
    bool changed = false;
    changed |= ImGui::SliderFloat2("Selected UV", &state.inspector.selectedUv.x, 0.0f, 1.0f, "%.3f");
    changed |= ImGui::Checkbox("Neighboring ray fan", &state.inspector.traceFan);
    if (state.inspector.traceFan) {
      changed |= ImGui::SliderInt("Fan ray count", &state.inspector.fanCount, 3, 21);
      changed |= ImGui::SliderFloat("Fan spacing", &state.inspector.fanSpacing, 0.002f, 0.040f, "%.4f");
    }
    ImGui::Checkbox("Hover preview", &state.inspector.hoverPreview);
    ImGui::Checkbox("Show RK4 samples", &state.inspector.showSamplePoints);
    markPhysicsChanged(state, changed);
    if (ImGui::Button("Save selected ray")) {
      state.inspector.saveSelectedRequested = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear saved")) {
      state.inspector.clearSavedRequested = true;
    }
    ImGui::TextDisabled("%zu saved rays. Shift-click image to save.", savedRayCount);
  }

  if (ImGui::CollapsingHeader("Photon Darts", state.game.enabled ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
    bool targetChanged = ImGui::Checkbox("Enable lensed dartboard", &state.game.enabled);
    targetChanged |= ImGui::Checkbox("Moving target", &state.game.movingTarget);
    targetChanged |= ImGui::SliderFloat("Target distance", &state.game.targetDistance, 6.0f, 35.0f, "%.2f M");
    targetChanged |= ImGui::SliderAngle("Target azimuth", &state.game.targetAzimuth, -180.0f, 180.0f);
    targetChanged |= ImGui::SliderAngle("Target elevation", &state.game.targetElevation, -70.0f, 70.0f);
    targetChanged |= ImGui::SliderFloat("Target radius", &state.game.targetRadius, 0.5f, 8.0f, "%.2f M");
    targetChanged |= ImGui::SliderFloat("Bullseye size", &state.game.bullseyeFraction, 0.04f, 0.28f, "%.2f");
    if (state.game.movingTarget) {
      targetChanged |= ImGui::SliderFloat("Orbit speed", &state.game.orbitSpeed, -1.0f, 1.0f, "%.2f");
    }
    ImGui::SliderFloat("Target spin", &state.game.spinSpeed, -2.0f, 2.0f, "%.2f");
    ImGui::SliderFloat("Target glow", &state.game.brightness, 0.2f, 5.0f, "%.2f");
    ImGui::Checkbox("Challenge mode", &state.game.challengeMode);
    markPhysicsChanged(state, targetChanged);

    if (ImGui::Button("FIRE SELECTED PHOTON", ImVec2(-1.0f, 34.0f))) {
      state.game.fireRequested = true;
    }
    ImGui::Text("Score: %d   Hits: %d/%d", state.game.totalScore, state.game.hits, state.game.shots);
    if (state.game.shots > 0) {
      ImGui::TextColored(
          state.game.lastScore > 0 ? ImVec4(0.18f, 1.0f, 0.52f, 1.0f) : ImVec4(1.0f, 0.28f, 0.16f, 1.0f),
          "Last shot: %+d",
          state.game.lastScore);
    }
    if (ImGui::Button("Reset score")) {
      state.game.resetScoreRequested = true;
    }
  }

  if (ImGui::CollapsingHeader("Geometry Laboratory")) {
    int mode = static_cast<int>(state.trajectoryView.mode);
    const char* modes[] = {"Photon trajectory", "Curvature slice", "Flamm embedding", "Dartboard arena"};
    if (ImGui::Combo("Right panel mode", &mode, modes, 4)) {
      state.trajectoryView.mode = static_cast<RightViewMode>(mode);
    }
    ImGui::Checkbox("Show guides", &state.trajectoryView.showGuides);
    ImGui::Checkbox("Show saved rays", &state.trajectoryView.showSavedRays);
    if (state.trajectoryView.mode == RightViewMode::CurvatureSlice) {
      ImGui::SliderFloat("Slice z", &state.curvature.sliceZ, -12.0f, 12.0f, "%.2f M");
    }
    if (state.trajectoryView.mode == RightViewMode::CurvatureSlice ||
        state.trajectoryView.mode == RightViewMode::FlammEmbedding) {
      ImGui::SliderFloat("Geometry extent", &state.curvature.extent, 5.0f, 30.0f, "%.1f M");
      ImGui::SliderFloat("Vertical exaggeration", &state.curvature.heightScale, 0.0f, 5.0f, "%.2f");
      ImGui::SliderInt("Mesh resolution", &state.curvature.resolution, 16, 90);
      ImGui::Checkbox("Wireframe overlay", &state.curvature.wireframe);
    }
    if (state.trajectoryView.mode == RightViewMode::FlammEmbedding) {
      ImGui::Checkbox("Upper and lower sheets", &state.curvature.upperAndLowerFlamm);
    }
  }
  layout.sceneInteractionActive = ImGui::IsAnyItemActive();
  ImGui::End();

  const ImVec2 imageWindowPosition(workPosition.x + controlWidth, workPosition.y + kTopBarHeight);
  ImGui::SetNextWindowPos(imageWindowPosition);
  ImGui::SetNextWindowSize(ImVec2(centerWidth, centerHeight));
  ImGui::Begin("Relativistic Camera", nullptr, fixedFlags);
  ImVec2 imageAvailable = ImGui::GetContentRegionAvail();
  imageAvailable.x = std::max(imageAvailable.x, 1.0f);
  imageAvailable.y = std::max(imageAvailable.y, 1.0f);
  layout.imageSize = glm::ivec2(static_cast<int>(imageAvailable.x), static_cast<int>(imageAvailable.y));
  const float newImageAspect = imageAvailable.x / imageAvailable.y;
  if (std::abs(newImageAspect - state.imageAspect) > 1.0e-4f) {
    state.imageAspect = newImageAspect;
    state.cpuTraceDirty = true;
  }

  ImGui::Image(
      (ImTextureID)(intptr_t)imageTexture,
      imageAvailable,
      ImVec2(0.0f, 1.0f),
      ImVec2(1.0f, 0.0f));
  const ImVec2 imageMinimum = ImGui::GetItemRectMin();
  const ImVec2 imageMaximum = ImGui::GetItemRectMax();
  const bool imageHovered = ImGui::IsItemHovered();

  if (imageHovered) {
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const glm::vec2 hoverUv(
        std::clamp((mouse.x - imageMinimum.x) / std::max(imageMaximum.x - imageMinimum.x, 1.0f), 0.0f, 1.0f),
        1.0f - std::clamp((mouse.y - imageMinimum.y) / std::max(imageMaximum.y - imageMinimum.y, 1.0f), 0.0f, 1.0f));
    state.inspector.hoverActive = true;
    if (glm::length(hoverUv - state.inspector.hoveredUv) > 0.0035f) {
      state.inspector.hoveredUv = hoverUv;
      state.inspector.hoverTraceDirty = true;
    }

    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
      state.inspector.selectedUv = hoverUv;
      state.cpuTraceDirty = true;
      if (state.animation.autoPlayOnSelection) {
        restartAnimation(state);
      }
      if (ImGui::GetIO().KeyShift) {
        state.inspector.saveSelectedRequested = true;
      }
    }
    if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
      layout.sceneInteractionActive = true;
      const ImVec2 delta = ImGui::GetIO().MouseDelta;
      state.camera.azimuth -= 0.006f * delta.x;
      state.camera.elevation += 0.006f * delta.y;
      state.cpuTraceDirty = true;
    }
    if (std::abs(ImGui::GetIO().MouseWheel) > 0.0f) {
      layout.sceneInteractionActive = true;
      state.camera.radius *= std::exp(-0.10f * ImGui::GetIO().MouseWheel);
      state.cpuTraceDirty = true;
    }

    if (hoverPath != nullptr && state.inspector.hoverPreview) {
      ImGui::BeginTooltip();
      ImGui::Text("UV (%.4f, %.4f)", state.inspector.hoveredUv.x, state.inspector.hoveredUv.y);
      ImGui::TextColored(outcomeColor(hoverPath->diagnostics.outcome), "%s", SchwarzschildTracer::outcomeName(hoverPath->diagnostics.outcome));
      ImGui::Separator();
      ImGui::Text("Impact parameter: %.4f M", hoverPath->diagnostics.impactParameter);
      ImGui::Text("Minimum radius: %.4f M", hoverPath->diagnostics.minimumRadius);
      ImGui::Text("Winding: %.3f turns", hoverPath->diagnostics.windingTurns);
      ImGui::Text("Steps: %d", hoverPath->diagnostics.steps);
      ImGui::EndTooltip();
    }
  } else {
    state.inspector.hoverActive = false;
  }

  ImDrawList* imageDrawList = ImGui::GetWindowDrawList();
  if (state.animation.showOnMainImage && !state.game.challengeMode) {
    drawProjectedPath(
        imageDrawList,
        state,
        selectedPath,
        imageMinimum,
        imageMaximum,
        state.animation.enabled,
        false);
  }
  if (imageHovered && hoverPath != nullptr && state.inspector.hoverPreview) {
    drawProjectedPath(imageDrawList, state, *hoverPath, imageMinimum, imageMaximum, false, true);
  }

  const float markerX = imageMinimum.x + state.inspector.selectedUv.x * (imageMaximum.x - imageMinimum.x);
  const float markerY = imageMinimum.y + (1.0f - state.inspector.selectedUv.y) * (imageMaximum.y - imageMinimum.y);
  const ImU32 markerColor = IM_COL32(255, 232, 92, 235);
  imageDrawList->AddCircle(ImVec2(markerX, markerY), 7.0f, markerColor, 24, 1.5f);
  imageDrawList->AddLine(ImVec2(markerX - 11.0f, markerY), ImVec2(markerX + 11.0f, markerY), markerColor, 1.0f);
  imageDrawList->AddLine(ImVec2(markerX, markerY - 11.0f), ImVec2(markerX, markerY + 11.0f), markerColor, 1.0f);
  if (state.animation.showOnMainImage) {
    imageDrawList->AddText(
        ImVec2(imageMinimum.x + 10.0f, imageMinimum.y + 9.0f),
        IM_COL32(210, 225, 255, 165),
        "EDUCATIONAL PATH OVERLAY // slowed visualization");
  }
  ImGui::End();

  const ImVec2 trajectoryWindowPosition(
      workPosition.x + controlWidth + centerWidth,
      workPosition.y + kTopBarHeight);
  ImGui::SetNextWindowPos(trajectoryWindowPosition);
  ImGui::SetNextWindowSize(ImVec2(trajectoryWidth, workSize.y - kTopBarHeight));
  ImGui::Begin(rightModeName(state.trajectoryView.mode), nullptr, fixedFlags);
  ImVec2 trajectoryAvailable = ImGui::GetContentRegionAvail();
  trajectoryAvailable.x = std::max(trajectoryAvailable.x, 1.0f);
  trajectoryAvailable.y = std::max(trajectoryAvailable.y, 1.0f);
  layout.trajectorySize = glm::ivec2(
      static_cast<int>(trajectoryAvailable.x),
      static_cast<int>(trajectoryAvailable.y));
  ImGui::Image(
      (ImTextureID)(intptr_t)trajectoryTexture,
      trajectoryAvailable,
      ImVec2(0.0f, 1.0f),
      ImVec2(1.0f, 0.0f));
  const bool trajectoryHovered = ImGui::IsItemHovered();
  if (trajectoryHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
    const ImVec2 delta = ImGui::GetIO().MouseDelta;
    state.trajectoryView.yaw -= 0.007f * delta.x;
    state.trajectoryView.pitch += 0.007f * delta.y;
  }
  if (trajectoryHovered && std::abs(ImGui::GetIO().MouseWheel) > 0.0f) {
    state.trajectoryView.distance *= std::exp(-0.10f * ImGui::GetIO().MouseWheel);
  }
  ImGui::End();

  const ImVec2 diagnosticsPosition(
      workPosition.x + controlWidth,
      workPosition.y + kTopBarHeight + centerHeight);
  ImGui::SetNextWindowPos(diagnosticsPosition);
  ImGui::SetNextWindowSize(ImVec2(centerWidth, kBottomPanelHeight));
  ImGui::Begin("Selected Ray Diagnostics", nullptr, fixedFlags);
  ImGui::TextColored(
      outcomeColor(selectedPath.diagnostics.outcome),
      "%s",
      SchwarzschildTracer::outcomeName(selectedPath.diagnostics.outcome));
  ImGui::SameLine();
  ImGui::TextDisabled("  UV (%.4f, %.4f)", state.inspector.selectedUv.x, state.inspector.selectedUv.y);
  ImGui::SameLine();
  ImGui::TextDisabled("  Saved %zu | Fan %zu", savedRayCount, fanPaths.size());

  if (ImGui::BeginTable(
          "DiagnosticsTable",
          4,
          ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Steps");
    ImGui::Text("%d", selectedPath.diagnostics.steps);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Minimum radius");
    ImGui::Text("%.5f M", selectedPath.diagnostics.minimumRadius);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Impact parameter");
    ImGui::Text("%.5f M", selectedPath.diagnostics.impactParameter);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Winding");
    ImGui::Text("%.4f turns", selectedPath.diagnostics.windingTurns);

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Maximum null residual");
    ImGui::Text("%.3e", selectedPath.diagnostics.maximumNullError);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Energy drift");
    ImGui::Text("%.3e", selectedPath.diagnostics.relativeEnergyDrift);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Angular momentum drift");
    ImGui::Text("%.3e", selectedPath.diagnostics.relativeAngularMomentumDrift);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Renderer");
    ImGui::Text(
        "%d x %d | %.1f ms | %s",
        imageRenderWidth,
        imageRenderHeight,
        performanceStats.totalGpuMilliseconds(),
        performanceStats.previewActive ? "preview" : (performanceStats.sceneCacheHit ? "cached" : "full"));
    ImGui::EndTable();
  }
  ImGui::Separator();
  ImGui::TextWrapped(
      "Hover for a lightweight ray preview. Click to pin a photon, Shift-click to save it, and use Photon Darts to aim a null geodesic at the lensed target. The path drawn over the camera image is an educational overlay rather than a literal exposure of one photon in flight.");
  ImGui::End();

  if (state.tour.showTour) {
    ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowPos(
        ImVec2(workPosition.x + 0.5f * workSize.x, workPosition.y + 92.0f),
        ImGuiCond_Always,
        ImVec2(0.5f, 0.0f));
    ImGui::Begin(
        "Guided Tour // Portfolio Walkthrough",
        &state.tour.showTour,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextColored(ImVec4(0.30f, 0.86f, 1.0f, 1.0f), "%s", tourTitle(state.tour.step));
    ImGui::Separator();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 480.0f);
    ImGui::TextWrapped("%s", tourBody(state.tour.step));
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    ImGui::ProgressBar(static_cast<float>(state.tour.step + 1) / 7.0f, ImVec2(-1.0f, 0.0f));
    if (state.tour.step > 0 && ImGui::Button("Back")) {
      --state.tour.step;
      state.tour.elapsed = 0.0f;
    }
    if (state.tour.step > 0) {
      ImGui::SameLine();
    }
    if (state.tour.step < 6) {
      if (ImGui::Button("Next")) {
        ++state.tour.step;
        state.tour.elapsed = 0.0f;
      }
    } else if (ImGui::Button("Finish tour")) {
      state.tour.showTour = false;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Auto-advance", &state.tour.autoAdvance);
    if (state.tour.autoAdvance) {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(120.0f);
      ImGui::SliderFloat("##tourSeconds", &state.tour.autoAdvanceSeconds, 2.0f, 15.0f, "%.1f s");
    }
    ImGui::End();
  }

  state.sanitize();
  return layout;
}

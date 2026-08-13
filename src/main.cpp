#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include "AppState.h"
#include "AudioEngine.h"
#include "BlackHoleRenderer.h"
#include "Gui.h"
#include "GpuTimer.h"
#include "Schwarzschild.h"
#include "Sonification.h"
#include "TrajectoryRenderer.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <vector>

namespace {
constexpr float kPi = 3.14159265358979323846f;

void glfwErrorCallback(int error, const char* description) {
  std::cerr << "GLFW error " << error << ": " << description << '\n';
}

std::vector<RayPath> traceNeighboringRays(const AppState& state) {
  std::vector<RayPath> paths;
  if (!state.inspector.traceFan) {
    return paths;
  }

  paths.reserve(static_cast<std::size_t>(state.inspector.fanCount));
  for (int i = 0; i < state.inspector.fanCount; ++i) {
    const float angle = 2.0f * kPi * static_cast<float>(i) /
                        static_cast<float>(state.inspector.fanCount);
    const glm::vec2 offset = state.inspector.fanSpacing *
                             glm::vec2(std::cos(angle), std::sin(angle));
    const glm::vec2 uv = glm::clamp(
        state.inspector.selectedUv + offset,
        glm::vec2(0.0f),
        glm::vec2(1.0f));
    paths.push_back(SchwarzschildTracer::trace(state, uv, state.imageAspect));
  }
  return paths;
}

void advanceRayAnimation(AppState& state, float deltaTime) {
  if (!state.animation.enabled || !state.animation.playing) {
    return;
  }
  state.animation.progress += deltaTime * state.animation.speed;
  if (state.animation.progress >= 1.0f) {
    if (state.animation.loop) {
      state.animation.progress = std::fmod(state.animation.progress, 1.0f);
    } else {
      state.animation.progress = 1.0f;
      state.animation.playing = false;
    }
  }
}

std::string makeCapturePath(const AppState& state) {
  const auto now = std::chrono::system_clock::now();
  const std::time_t time = std::chrono::system_clock::to_time_t(now);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &time);
#else
  localtime_r(&time, &local);
#endif
  std::ostringstream name;
  name << "event_horizon_" << std::put_time(&local, "%Y%m%d_%H%M%S")
       << "_" << state.capture.width << "x" << state.capture.height << ".png";
  return (std::filesystem::path(state.capture.outputDirectory) / name.str()).string();
}

struct FullscreenState {
  bool enabled = false;
  bool toggleWasDown = false;
  int windowX = 100;
  int windowY = 100;
  int windowWidth = 1720;
  int windowHeight = 980;
};

GLFWmonitor* monitorContainingWindow(GLFWwindow* window) {
  int wx = 0, wy = 0, ww = 0, wh = 0;
  glfwGetWindowPos(window, &wx, &wy);
  glfwGetWindowSize(window, &ww, &wh);
  const int centerX = wx + ww / 2;
  const int centerY = wy + wh / 2;

  int monitorCount = 0;
  GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);
  for (int i = 0; i < monitorCount; ++i) {
    int mx = 0, my = 0;
    glfwGetMonitorPos(monitors[i], &mx, &my);
    const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
    if (mode != nullptr && centerX >= mx && centerX < mx + mode->width &&
        centerY >= my && centerY < my + mode->height) {
      return monitors[i];
    }
  }
  return glfwGetPrimaryMonitor();
}

void toggleBorderlessFullscreen(GLFWwindow* window, FullscreenState& fullscreen) {
  if (!fullscreen.enabled) {
    glfwGetWindowPos(window, &fullscreen.windowX, &fullscreen.windowY);
    glfwGetWindowSize(window, &fullscreen.windowWidth, &fullscreen.windowHeight);

    GLFWmonitor* monitor = monitorContainingWindow(window);
    const GLFWvidmode* mode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;
    if (monitor == nullptr || mode == nullptr) {
      return;
    }

    int monitorX = 0, monitorY = 0;
    glfwGetMonitorPos(monitor, &monitorX, &monitorY);

    // Borderless windowed fullscreen: avoids an exclusive display-mode switch
    // and behaves well for screen recording and live presentation.
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    glfwSetWindowAttrib(window, GLFW_RESIZABLE, GLFW_FALSE);
    glfwSetWindowPos(window, monitorX, monitorY);
    glfwSetWindowSize(window, mode->width, mode->height);
    fullscreen.enabled = true;
  } else {
    glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
    glfwSetWindowAttrib(window, GLFW_RESIZABLE, GLFW_TRUE);
    glfwSetWindowPos(window, fullscreen.windowX, fullscreen.windowY);
    glfwSetWindowSize(window, fullscreen.windowWidth, fullscreen.windowHeight);
    fullscreen.enabled = false;
  }
}
}  // namespace

// Main execution starts here.
int main() {
	glfwSetErrorCallback(glfwErrorCallback); // Initializing GLFW (application window) and setting up the OpenGL context
	if (glfwInit() != GLFW_TRUE) { // Initialize GLFW library and check if it was successful
    return 1;
  }

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // Request an OpenGL 3.3 context
#ifdef __APPLE__ // If on macOS, set the forward compatibility flag for OpenGL
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

  GLFWwindow* window = glfwCreateWindow( // Create 1720x980 res window titled "Event Horizon Lab"
      1720, 980, "Event Horizon Lab", nullptr, nullptr);
  if (window == nullptr) { // If window creation failed, print error and terminate GLFW
    glfwTerminate();
    return 1;
  }

  glfwMakeContextCurrent(window); // Binds the OpenGL context to the current thread and window so subsequent OpenGL calls affect this window
  glfwSwapInterval(1); // Enable V-Sync; set to 0 to turn off

  glewExperimental = GL_TRUE;
  const GLenum glewResult = glewInit(); // Initialize GLEW with experimental features enabled; return GLEW_OK on success
  if (glewResult != GLEW_OK) {
    std::cerr << "GLEW initialization failed: "
              << reinterpret_cast<const char*>(glewGetErrorString(glewResult)) << '\n';
    glfwDestroyWindow(window);
    glfwTerminate();
    return 1;
  }
  glGetError();

  // So basically up to this point, the code is setting up the 
  // OpenGL context and window using GLFW and GLEW. Now it initializes ImGui for GUI rendering.

  IMGUI_CHECKVERSION();
  ImGui::CreateContext(); // Creates ImGUI context and initializes it for use in the application
  ImGuiIO& io = ImGui::GetIO(); // Get the ImGuiIO structure which contains configuration flags and input/output settings
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable keyboard navigation in ImGui
  Gui::applyStyle(); // Apply custom GUI styling defined in Gui::applyStyle()

  ImGui_ImplGlfw_InitForOpenGL(window, true); // Initialize ImGui for GLFW with OpenGL backend
  ImGui_ImplOpenGL3_Init("#version 330 core");

  int exitCode = 0;
  try {
    // Instantiate the following:
	  // 1. AppState: Holds the current state of the application, including camera settings, rendering options, etc.
	  // 2. BlackHoleRenderer: Responsible for rendering the black hole scene.
	  // 3. TrajectoryRenderer: Responsible for rendering the trajectory of rays.
	  // 4. GpuTimer: Used for measuring GPU execution time for performance profiling.
	  // 5. PerformanceStats: Holds performance-related statistics for display in the GUI.
    AppState state;
    BlackHoleRenderer imageRenderer;
    TrajectoryRenderer trajectoryRenderer;
    GpuTimer trajectoryGpuTimer;
    PerformanceStats performanceStats;

    // Doppler/gravitational-redshift sonification. init() fails soft (returns
    // false, stays silent) if no playback device is available, so it's safe
    // to not check the return value here -- the visualizer still runs fine.
    AudioEngine audioEngine;
    audioEngine.init();
    Sonification sonification;

	// Compute the initial ray path based on the current application state, selected UV coordinates, and image aspect ratio.
    RayPath selectedPath = SchwarzschildTracer::trace(
        state, state.inspector.selectedUv, state.imageAspect);

	// Initialize variables for hover path tracing and neighboring ray tracing.
    RayPath hoverPath;
    bool hoverPathValid = false;
	std::vector<RayPath> fanPaths = traceNeighboringRays(state); // Precompute a fan of neighboring rays for visualization in the GUI.
	std::vector<RayPath> savedPaths; // Store previously saved ray paths for later inspection or comparison.
	state.cpuTraceDirty = false; // Mark the CPU trace as clean (false) since we just computed the initial ray path (no recomputation needed)

	// Instantiate variables for timing and performance measurement.
    double previousTime = glfwGetTime();
    double lastHoverTraceTime = -1.0;
    double lastSceneInteractionTime = -10.0;
    float smoothedFps = 60.0f;
    float smoothedCpuFrameMilliseconds = 16.67f;
    FullscreenState fullscreen;

	// Main application loop: Runs until the window is closed.
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
		const double cpuFrameStart = glfwGetTime(); // Record the start time of the CPU frame for performance measurement
		glfwPollEvents(); // Poll for and process events (keyboard, mouse, etc.) from the operating system

      // Presentation shortcut: F11 or Alt+Enter toggles borderless fullscreen.
      const bool f11Down = glfwGetKey(window, GLFW_KEY_F11) == GLFW_PRESS;
      const bool altEnterDown =
          (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS ||
           glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS) &&
          glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS;
      const bool fullscreenToggleDown = f11Down || altEnterDown;
      if (fullscreenToggleDown && !fullscreen.toggleWasDown) {
        toggleBorderlessFullscreen(window, fullscreen);
      }
      fullscreen.toggleWasDown = fullscreenToggleDown;

      const double currentTime = glfwGetTime();
      const float deltaTime = static_cast<float>(currentTime - previousTime);
      previousTime = currentTime;
	  if (deltaTime > 1.0e-6f) { // Computing the instantaneous FPS and smoothing it over time to avoid abrupt changes in the displayed FPS value.
        const float instantaneousFps = 1.0f / deltaTime;
        smoothedFps = 0.92f * smoothedFps + 0.08f * instantaneousFps;
      }

	  // Update the simulation time if the rendering is not paused 
      // and any of the animated features are active (disk, sky, shooting stars, or moving target).
      if (!state.render.paused && (state.render.animateDisk || state.sky.animate ||
                                   state.sky.twinkle || state.sky.shootingStars ||
                                   state.game.movingTarget)) {
        state.simulationTime += deltaTime;
      }

	  // Advance the ray animation based on the elapsed time and the current state of the application.
      advanceRayAnimation(state, deltaTime);
      sonification.update(state, audioEngine, deltaTime);
      if (state.tour.showTour && state.tour.autoAdvance) {
        state.tour.elapsed += deltaTime;
        if (state.tour.elapsed >= state.tour.autoAdvanceSeconds) {
          state.tour.elapsed = 0.0f;
          if (state.tour.step < 6) {
            ++state.tour.step;
          } else {
            state.tour.autoAdvance = false;
          }
        }
      }

      // These three lines must be called each frame before any ImGUI drawing
      ImGui_ImplOpenGL3_NewFrame();
      ImGui_ImplGlfw_NewFrame();
      ImGui::NewFrame();


      // Build and render the app's GUI for this farme and return a GuiLayout struct
      // describing the resulting layout and interactive state
      const GuiLayout layout = Gui::draw(
          state, // global appstate
		  imageRenderer.texture(), // texture ID of the rendered black hole scene
		  trajectoryRenderer.texture(), // texture ID of the rendered trajectory view
		  selectedPath, // the currently selected ray path
		  hoverPathValid && state.inspector.hoverActive ? &hoverPath : nullptr, // pointer to the hover ray path if valid and active, otherwise nullptr
		  fanPaths, // vector of neighboring ray paths for visualization
		  savedPaths.size(), // number of saved ray paths
          smoothedFps, 
          performanceStats, // performance stats
          imageRenderer.width(),
          imageRenderer.height()); // images sizes

      // --- Frame interaction, preview mode, and render target sizing ---
      // Update the last interaction timestamp if the GUI reported scene interaction.
      // This is used to decide whether to switch into a lower-quality "preview" mode
      // while the user is actively interacting with the scene.
      if (layout.sceneInteractionActive) {
        lastSceneInteractionTime = currentTime;
      }

      // Enter preview mode when automaticPreview is enabled and the user has
      // interacted with the scene recently (within settleDelaySeconds).
      const bool previewActive =
          state.performance.automaticPreview &&
          currentTime - lastSceneInteractionTime < state.performance.settleDelaySeconds;
      performanceStats.previewActive = previewActive;

      // Effective render scale is reduced while in preview to save CPU/GPU time.
      const float effectiveRenderScale = previewActive
          ? std::min(state.render.renderScale, state.performance.previewScale)
          : state.render.renderScale;

      // Account for high-DPI framebuffer scaling, but never scale below 1.0.
      const float pixelScaleX = std::max(io.DisplayFramebufferScale.x, 1.0f);
      const float pixelScaleY = std::max(io.DisplayFramebufferScale.y, 1.0f);

      // Compute the actual image and trajectory render target sizes, clamped to
      // reasonable bounds to avoid extreme allocations and to enforce max supported sizes.
      const int imageWidth = std::clamp(
          static_cast<int>(layout.imageSize.x * pixelScaleX * effectiveRenderScale),
          64,
          3200);
      const int imageHeight = std::clamp(
          static_cast<int>(layout.imageSize.y * pixelScaleY * effectiveRenderScale),
          64,
          2000);
      const int trajectoryWidth = std::clamp(
          static_cast<int>(layout.trajectorySize.x * pixelScaleX),
          64,
          2000);
      const int trajectoryHeight = std::clamp(
          static_cast<int>(layout.trajectorySize.y * pixelScaleY),
          64,
          2000);

      // Resize the offscreen render targets to match the computed sizes.
      imageRenderer.resize(imageWidth, imageHeight);
      trajectoryRenderer.resize(trajectoryWidth, trajectoryHeight);

      // --- Game / inspector state housekeeping ---
      // Reset accumulated game score on user request.
      if (state.game.resetScoreRequested) {
        state.game.shots = 0;
        state.game.hits = 0;
        state.game.totalScore = 0;
        state.game.lastScore = 0;
        state.game.resetScoreRequested = false;
      }

      // Clear any saved ray-paths on user request from the inspector UI.
      if (state.inspector.clearSavedRequested) {
        savedPaths.clear();
        state.inspector.clearSavedRequested = false;
      }

      // --- CPU ray-trace decision logic ---
      // If the user requested a "fire" action we must trace regardless of deferral.
      const bool fireSelectedRay = state.game.fireRequested;

      // Determine whether CPU-based tracing should be deferred to improve responsiveness:
      //  - Only defer during previewActive,
      //  - Only if configured to defer CPU traces during preview,
      //  - Only if we actually have dirty CPU-trace state to recompute,
      //  - Never defer if the user explicitly fired a ray.
      const bool deferCpuTrace =
          previewActive && state.performance.deferCpuTracesDuringPreview &&
          state.cpuTraceDirty && !fireSelectedRay;
      performanceStats.cpuTraceDeferred = deferCpuTrace;

      // Perform or re-compute the selected ray trace (and fan) when needed and not deferred.
      if ((state.cpuTraceDirty || fireSelectedRay) && !deferCpuTrace) {
        selectedPath = SchwarzschildTracer::trace(
            state, state.inspector.selectedUv, state.imageAspect);
        fanPaths = traceNeighboringRays(state);
        state.cpuTraceDirty = false;
      }

      // Save the currently selected path into the savedPaths buffer when requested.
      // If the buffer exceeds the configured limit (32), drop the oldest entry.
      if (state.inspector.saveSelectedRequested) {
        if (savedPaths.size() >= 32) {
          savedPaths.erase(savedPaths.begin());
        }
        savedPaths.push_back(selectedPath);
        state.inspector.saveSelectedRequested = false;
      }

      // Handle "fire" action: score the shot, update game statistics, and trigger
      // the ray animation sequence (progress reset + enable playback).
      if (fireSelectedRay) {
        state.game.lastScore = SchwarzschildTracer::scoreTargetHit(state, selectedPath);
        state.game.totalScore += state.game.lastScore;
        ++state.game.shots;
        if (selectedPath.hitTarget) {
          ++state.game.hits;
        }
        state.animation.progress = 0.0f;
        state.animation.playing = true;
        state.animation.enabled = true;
        state.game.fireRequested = false;
      }

      // --- Hover preview trace (separate, lightweight trace used for hover feedback) ---
      // Trace a hover path only if:
      //  - We're not in previewActive (hover preview avoided during preview mode),
      //  - Hovering is active and hover preview is enabled,
      //  - The hover trace is marked dirty,
      //  - And we respect a minimum interval between hover traces to limit cost.
      if (!previewActive && state.inspector.hoverActive && state.inspector.hoverPreview &&
          state.inspector.hoverTraceDirty &&
          currentTime - lastHoverTraceTime >= state.performance.hoverTraceIntervalSeconds) {
        // Reduce quality of hover traces to make them cheap and responsive.
        AppState hoverState = state;
        hoverState.integrator.stepSize = std::max(hoverState.integrator.stepSize, 0.085f);
        hoverState.integrator.maxSteps = std::min(hoverState.integrator.maxSteps, 720);
        hoverState.inspector.traceFan = false;
        hoverPath = SchwarzschildTracer::trace(
            hoverState, hoverState.inspector.hoveredUv, hoverState.imageAspect);
        hoverPathValid = true;
        state.inspector.hoverTraceDirty = false;
        lastHoverTraceTime = currentTime;
      }

      // Render the main (image) black hole scene into the imageRenderer target.
      imageRenderer.render(state, previewActive, performanceStats);

      // --- Capture/export logic ---
      // If a still capture was requested, export the current image at the requested size
      // and samples to a PNG file under the configured output directory.
      if (state.capture.requestCapture) {
        state.capture.requestCapture = false;
        const std::string capturePath = makeCapturePath(state);
        std::string status;
        imageRenderer.exportStill(
            state,
            state.capture.width,
            state.capture.height,
            state.capture.samples,
            capturePath,
            status);
        // Record the last capture path and status so the UI can show feedback
        state.capture.lastPath = capturePath;
        state.capture.lastStatus = status;
      }

      // Configure and use the GPU timer around the trajectory renderer so we can
      // measure GPU time when __Setting: performance.gpuProfiling__ is enabled.
      trajectoryGpuTimer.setEnabled(state.performance.gpuProfiling);
      trajectoryGpuTimer.resolve(); // ensure previous queries are completed
      trajectoryGpuTimer.begin();   // start timing the GPU work for trajectories
      trajectoryRenderer.render(
          state,
          selectedPath,
          // Pass the hover path pointer only if hover is valid and active
          hoverPathValid && state.inspector.hoverActive ? &hoverPath : nullptr,
          fanPaths,
          savedPaths);
      trajectoryGpuTimer.end(); // stop timing
      // Store the measured GPU time (milliseconds) and whether timers are available
      performanceStats.trajectoryGpuMilliseconds = trajectoryGpuTimer.milliseconds();
      performanceStats.gpuTimersAvailable =
          performanceStats.gpuTimersAvailable && trajectoryGpuTimer.supported();

      // Finish ImGui frame and present to the default framebuffer
      ImGui::Render();

      // Query the actual framebuffer size (accounts for DPI / window resizing)
      int framebufferWidth = 0;
      int framebufferHeight = 0;
      glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);

      // Bind the default framebuffer and set the viewport to cover it
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glViewport(0, 0, framebufferWidth, framebufferHeight);

      // We render the GUI as 2D on top of our 3D scene: disable depth testing
      glDisable(GL_DEPTH_TEST);
      // Clear the default framebuffer to a near-black background color used by the app
      glClearColor(0.006f, 0.008f, 0.016f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT);

      // Render ImGui draw lists to the current OpenGL context and present
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
      glfwSwapBuffers(window);

      // Measure CPU frame time and apply a simple exponential smoothing filter
      const float cpuFrameMilliseconds =
          static_cast<float>((glfwGetTime() - cpuFrameStart) * 1000.0);
      smoothedCpuFrameMilliseconds =
          0.90f * smoothedCpuFrameMilliseconds + 0.10f * cpuFrameMilliseconds;
      performanceStats.cpuFrameMilliseconds = smoothedCpuFrameMilliseconds;

      // Allow the user to close the app with the ESC key
      if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
      }
    }
    audioEngine.shutdown();
  } catch (const std::exception& error) {
    // Fatal exception handling: log the error and set a non-zero exit code
    std::cerr << "Fatal error: " << error.what() << '\n';
    exitCode = 1;
  }

  // Clean up ImGui and GLFW resources before exiting
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwDestroyWindow(window);
  glfwTerminate();
  return exitCode;
}

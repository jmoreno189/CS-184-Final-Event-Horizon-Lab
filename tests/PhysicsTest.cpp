#include "AppState.h"
#include "Schwarzschild.h"

#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <vector>

namespace {
bool expectOutcome(
    const char* label,
    const RayPath& path,
    RayOutcome expected,
    double maximumResidual) {
  const bool outcomeOk = path.diagnostics.outcome == expected;
  const bool residualOk = path.diagnostics.maximumNullError <= maximumResidual;
  const bool arcLengthOk = path.points.empty() ||
                           (path.cumulativeLength.size() == path.points.size() &&
                            path.totalLength >= 0.0f);
  std::cout << label << ": "
            << SchwarzschildTracer::outcomeName(path.diagnostics.outcome)
            << ", steps=" << path.diagnostics.steps
            << ", min_r=" << path.diagnostics.minimumRadius
            << ", b=" << path.diagnostics.impactParameter
            << ", null_residual=" << path.diagnostics.maximumNullError
            << '\n';
  if (!outcomeOk) {
    std::cerr << "  Expected a different ray outcome.\n";
  }
  if (!residualOk) {
    std::cerr << "  Null residual exceeded the smoke-test tolerance.\n";
  }
  if (!arcLengthOk) {
    std::cerr << "  Arc-length animation data was not built correctly.\n";
  }
  return outcomeOk && residualOk && arcLengthOk;
}

bool validateRk4Convergence(const AppState& baseline, float aspect) {
  // Use a clean escaping ray so the comparison is not dominated by the
  // near-horizon coordinate singularity.  For a fourth-order integrator,
  // halving h should reduce a smooth global error quantity by about 2^4.
  const std::vector<float> stepSizes = {0.14f, 0.10f, 0.07f, 0.05f};
  std::cout << "\nRK4 convergence check (escaping sky ray)\n";
  std::cout << "h,steps,max_null_residual,observed_order\n";
  double previousResidual = 0.0;
  float previousH = 0.0f;
  bool ok = true;

  for (std::size_t i = 0; i < stepSizes.size(); ++i) {
    AppState state = baseline;
    state.disk.enabled = false;
    state.game.enabled = false;
    state.integrator.stepSize = stepSizes[i];
    state.integrator.maxSteps = 2200;

    const RayPath path = SchwarzschildTracer::trace(
        state, glm::vec2(0.0f, 1.0f), aspect);
    const double residual = path.diagnostics.maximumNullError;
    double observedOrder = 0.0;
    if (i > 0 && residual > 0.0 && previousResidual > 0.0) {
      observedOrder = std::log(previousResidual / residual) /
                      std::log(static_cast<double>(previousH / stepSizes[i]));
    }

    std::cout << std::fixed << std::setprecision(5) << stepSizes[i] << ','
              << path.diagnostics.steps << ','
              << std::scientific << std::setprecision(6) << residual << ',';
    if (i == 0) {
      std::cout << "n/a\n";
    } else {
      std::cout << std::fixed << std::setprecision(3) << observedOrder << '\n';
      // Be deliberately tolerant: this is a regression/validation smoke test,
      // not a proof. Values near 4 are the expected behavior.
      if (!(observedOrder > 3.5 && observedOrder < 4.5)) {
        ok = false;
      }
    }

    if (path.diagnostics.outcome != RayOutcome::Escaped) {
      ok = false;
    }
    previousResidual = residual;
    previousH = stepSizes[i];
  }

  if (!ok) {
    std::cerr << "  RK4 convergence did not show the expected ~4th-order trend.\n";
  }
  return ok;
}

bool validateCriticalImpactParameter(const AppState& baseline, float aspect) {
  // For Schwarzschild null geodesics arriving from outside the photon sphere,
  // the capture/scatter boundary is b_c = 3*sqrt(3)*M.  We bracket that
  // boundary by varying one screen coordinate and compare the conserved b=L/E
  // reported by the CPU tracer with the analytic value.
  AppState state = baseline;
  state.disk.enabled = false;
  state.game.enabled = false;
  state.integrator.stepSize = 0.07f;
  state.integrator.maxSteps = 7000;  // near-critical rays wind for a long time

  float capturedUv = 0.675f;
  float escapedUv = 0.700f;
  RayPath captured = SchwarzschildTracer::trace(
      state, glm::vec2(capturedUv, 0.5f), aspect);
  RayPath escaped = SchwarzschildTracer::trace(
      state, glm::vec2(escapedUv, 0.5f), aspect);

  if (captured.diagnostics.outcome != RayOutcome::Captured ||
      escaped.diagnostics.outcome != RayOutcome::Escaped) {
    std::cerr << "  Could not establish the critical-impact-parameter bracket.\n";
    return false;
  }

  for (int iteration = 0; iteration < 24; ++iteration) {
    const float midUv = 0.5f * (capturedUv + escapedUv);
    const RayPath candidate = SchwarzschildTracer::trace(
        state, glm::vec2(midUv, 0.5f), aspect);
    if (candidate.diagnostics.outcome == RayOutcome::Captured) {
      capturedUv = midUv;
      captured = candidate;
    } else if (candidate.diagnostics.outcome == RayOutcome::Escaped) {
      escapedUv = midUv;
      escaped = candidate;
    } else {
      std::cerr << "  Near-critical ray hit the integrator step limit.\n";
      return false;
    }
  }

  const double numericalBc = 0.5 *
      (captured.diagnostics.impactParameter + escaped.diagnostics.impactParameter);
  const double analyticBc = 3.0 * std::sqrt(3.0) * static_cast<double>(state.integrator.mass);
  const double relativeError = std::abs(numericalBc - analyticBc) / analyticBc;

  std::cout << "\nCritical photon impact parameter\n";
  std::cout << std::setprecision(12)
            << "numerical b_c = " << numericalBc << " M\n"
            << "analytic  b_c = " << analyticBc << " M\n"
            << std::scientific << "relative error = " << relativeError << '\n';

  const bool ok = relativeError < 5.0e-4;
  if (!ok) {
    std::cerr << "  Critical impact parameter missed the analytic Schwarzschild value.\n";
  }
  return ok;
}
}  // namespace

int main() {
  AppState state;
  constexpr float aspect = 16.0f / 9.0f;

  const RayPath center = SchwarzschildTracer::trace(state, glm::vec2(0.5f, 0.5f), aspect);
  const RayPath disk = SchwarzschildTracer::trace(state, glm::vec2(0.1f, 0.5f), aspect);
  const RayPath sky = SchwarzschildTracer::trace(state, glm::vec2(0.0f, 1.0f), aspect);

  AppState gameState = state;
  gameState.disk.enabled = false;
  gameState.game.enabled = true;
  gameState.game.targetAzimuth = gameState.camera.azimuth + EHL_PI;
  gameState.game.targetElevation = -gameState.camera.elevation;
  const RayPath bullseye = SchwarzschildTracer::trace(
      gameState, glm::vec2(0.33f, 0.0566667f), aspect);

  bool ok = true;
  ok &= expectOutcome("center", center, RayOutcome::Captured, 1.0e-2);
  ok &= expectOutcome("disk", disk, RayOutcome::DiskHit, 1.0e-6);
  ok &= expectOutcome("sky", sky, RayOutcome::Escaped, 1.0e-6);
  ok &= expectOutcome("dartboard", bullseye, RayOutcome::TargetHit, 1.0e-5);
  if (SchwarzschildTracer::scoreTargetHit(gameState, bullseye) < 100) {
    std::cerr << "  Expected the dartboard test ray to score a bullseye.\n";
    ok = false;
  }

  ok &= validateRk4Convergence(state, aspect);
  ok &= validateCriticalImpactParameter(state, aspect);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

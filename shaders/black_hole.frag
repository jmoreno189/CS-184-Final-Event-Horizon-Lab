#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform vec2 uResolution;
uniform vec2 uPixelJitter;
uniform vec3 uCameraPosition;
uniform vec3 uCameraForward;
uniform vec3 uCameraRight;
uniform vec3 uCameraUp;
uniform float uTanHalfFov;
uniform float uMass;
uniform float uStepSize;
uniform int uMaxSteps;
uniform float uEscapeRadius;
uniform int uAdaptiveStep;
uniform int uPreviewMode;
uniform int uSimplifyShading;

uniform int uDiskEnabled;
uniform int uDiskVolumetric;
uniform float uDiskInnerRadius;
uniform float uDiskOuterRadius;
uniform float uDiskThickness;
uniform float uDiskOpacity;
uniform float uDiskBrightness;
uniform float uDiskTemperature;
uniform float uDiskTurbulence;
uniform int uDoppler;
uniform int uGravitationalRedshift;
uniform int uAnimateDisk;
uniform sampler2D uDiskNoise;
uniform sampler2D uEnvironmentMap;
uniform int uUseEnvironmentMap;
uniform float uEnvironmentStrength;
uniform float uEnvironmentLodBias;

uniform float uBackgroundBrightness;
uniform float uRingBoost;
uniform int uStars;
uniform int uCoordinateGrid;
uniform int uSkyAnimate;
uniform int uTwinkle;
uniform int uShootingStars;
uniform float uSkyRotation;
uniform float uSkyRotationSpeed;
uniform float uTwinkleStrength;
uniform float uShootingStarRate;
uniform float uNebulaStrength;

uniform int uTargetEnabled;
uniform vec3 uTargetCenter;
uniform vec3 uTargetNormal;
uniform vec3 uTargetRight;
uniform vec3 uTargetUp;
uniform float uTargetRadius;
uniform float uTargetBullseyeFraction;
uniform float uTargetBrightness;
uniform float uTime;

const float PI = 3.14159265358979323846;
const int MAX_INTEGRATION_STEPS = 1400;

struct State {
  float r;
  float phi;
  float vr;
};

State addState(State state, State derivativeValue, float scale) {
  State result;
  result.r = state.r + scale * derivativeValue.r;
  result.phi = state.phi + scale * derivativeValue.phi;
  result.vr = state.vr + scale * derivativeValue.vr;
  return result;
}

State interpolateState(State a, State b, float t) {
  State result;
  result.r = mix(a.r, b.r, t);
  result.phi = mix(a.phi, b.phi, t);
  result.vr = mix(a.vr, b.vr, t);
  return result;
}

// Schwarzschild is stationary and spherically symmetric.  For a null ray,
// E=(1-2M/r) dt/dlambda and L=r^2 dphi/dlambda are conserved.  Eliminating
// t and dphi/dlambda reduces the GPU system to (r, phi, dr/dlambda):
//   dphi/dlambda = L/r^2
//   d^2r/dlambda^2 = L^2 (r-3M) / r^4
// This is algebraically equivalent to the full six-component geodesic system
// used by the CPU reference tracer, but it uses fewer registers and much less
// arithmetic in the per-pixel hot loop.
State derivative(State state, float angularMomentum) {
  State result;
  float r = max(state.r, 2.0 * uMass + 1.0e-5);
  float invR = 1.0 / r;
  float invR2 = invR * invR;
  float l2 = angularMomentum * angularMomentum;

  result.r = state.vr;
  result.phi = angularMomentum * invR2;
  result.vr = l2 * (r - 3.0 * uMass) * invR2 * invR2;
  return result;
}

State rk4(State state, float h, float angularMomentum) {
  State k1 = derivative(state, angularMomentum);
  State k2 = derivative(addState(state, k1, 0.5 * h), angularMomentum);
  State k3 = derivative(addState(state, k2, 0.5 * h), angularMomentum);
  State k4 = derivative(addState(state, k3, h), angularMomentum);

  State result;
  result.r = state.r + h / 6.0 * (k1.r + 2.0 * k2.r + 2.0 * k3.r + k4.r);
  result.phi = state.phi + h / 6.0 * (k1.phi + 2.0 * k2.phi + 2.0 * k3.phi + k4.phi);
  result.vr = state.vr + h / 6.0 * (k1.vr + 2.0 * k2.vr + 2.0 * k3.vr + k4.vr);
  return result;
}

State rk2(State state, float h, float angularMomentum) {
  State k1 = derivative(state, angularMomentum);
  State midpoint = addState(state, k1, 0.5 * h);
  State k2 = derivative(midpoint, angularMomentum);
  State result;
  result.r = state.r + h * k2.r;
  result.phi = state.phi + h * k2.phi;
  result.vr = state.vr + h * k2.vr;
  return result;
}

State makeInitialState(
    vec3 worldDirection,
    out vec3 radial0,
    out vec3 tangent0,
    out float angularMomentum) {
  State state;
  float r = length(uCameraPosition);
  radial0 = uCameraPosition / r;

  vec3 tangent = worldDirection - dot(worldDirection, radial0) * radial0;
  float tangentLength = length(tangent);
  if (tangentLength < 1.0e-6) {
    vec3 fallback = abs(radial0.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    tangent0 = normalize(cross(fallback, radial0));
  } else {
    tangent0 = tangent / tangentLength;
  }

  float localRadial = dot(worldDirection, radial0);
  float localTangential = dot(worldDirection, tangent0);
  float a = max(1.0 - 2.0 * uMass / r, 1.0e-6);

  state.r = r;
  state.phi = 0.0;
  state.vr = localRadial * sqrt(a);
  angularMomentum = r * localTangential;
  return state;
}

vec3 stateRadial(State state, vec3 radial0, vec3 tangent0) {
  return cos(state.phi) * radial0 + sin(state.phi) * tangent0;
}

vec3 stateTangent(State state, vec3 radial0, vec3 tangent0) {
  return -sin(state.phi) * radial0 + cos(state.phi) * tangent0;
}

vec3 statePosition(State state, vec3 radial0, vec3 tangent0) {
  return state.r * stateRadial(state, radial0, tangent0);
}

vec3 stateWorldDirection(
    State state,
    float angularMomentum,
    vec3 radial0,
    vec3 tangent0) {
  float r = max(state.r, 2.0 * uMass + 1.0e-4);
  float a = max(1.0 - 2.0 * uMass / r, 1.0e-6);
  float localRadial = state.vr / sqrt(a);
  float localTangential = angularMomentum / r;
  float c = cos(state.phi);
  float s = sin(state.phi);
  vec3 radial = c * radial0 + s * tangent0;
  vec3 tangent = -s * radial0 + c * tangent0;
  return normalize(localRadial * radial + localTangential * tangent);
}

float integrationStep(State state) {
  if (uAdaptiveStep == 0) {
    return uStepSize;
  }

  float m = max(uMass, 1.0e-4);
  float rOverM = state.r / m;
  float scale = 1.0;

  // The original adaptive rule could only shrink h.  In weak curvature that
  // wastes most of the work.  Grow h away from the strong-field region, then
  // shrink it near the photon sphere and horizon where trajectories change
  // rapidly.  Keep volumetric-disk sampling conservative through the disk.
  if (rOverM > 20.0) {
    scale = 3.6;
  } else if (rOverM > 14.0) {
    scale = 2.6;
  } else if (rOverM > 9.0) {
    scale = 1.8;
  } else if (rOverM > 5.5) {
    scale = 1.25;
  } else if (rOverM > 3.6) {
    scale = 0.82;
  } else if (rOverM > 2.6) {
    scale = 0.48;
  } else {
    scale = 0.22;
  }

  if (uDiskEnabled == 1 && uDiskVolumetric == 1 &&
      state.r < uDiskOuterRadius + 3.0 * max(uDiskThickness, 0.15)) {
    scale = min(scale, 1.35);
  }
  if (uTargetEnabled == 1) {
    scale = min(scale, 1.8);
  }

  // Preview is intentionally approximate, but keep the jump bounded so a
  // single step cannot leap over the photon-sphere structure completely.
  float maximumScale = uPreviewMode == 1 ? 2.8 : 3.6;
  return uStepSize * clamp(scale, 0.18, maximumScale);
}

float hash12(vec2 p) {
  vec3 p3 = fract(vec3(p.xyx) * 0.1031);
  p3 += dot(p3, p3.yzx + 33.33);
  return fract((p3.x + p3.y) * p3.z);
}

float hash13(vec3 p3) {
  p3 = fract(p3 * 0.1031);
  p3 += dot(p3, p3.zyx + 31.32);
  return fract((p3.x + p3.y) * p3.z);
}

float smoothNoise(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = hash12(cell);
  float b = hash12(cell + vec2(1.0, 0.0));
  float c = hash12(cell + vec2(0.0, 1.0));
  float d = hash12(cell + vec2(1.0, 1.0));
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
  float value = 0.0;
  float amplitude = 0.5;
  for (int i = 0; i < 5; ++i) {
    value += amplitude * smoothNoise(p);
    p = mat2(1.6, 1.2, -1.2, 1.6) * p + 11.7;
    amplitude *= 0.5;
  }
  return value;
}

float fbmPreview(vec2 p) {
  float value = 0.5 * smoothNoise(p);
  p = mat2(1.6, 1.2, -1.2, 1.6) * p + 11.7;
  value += 0.25 * smoothNoise(p);
  return value;
}

mat3 rotationY(float angle) {
  float c = cos(angle);
  float s = sin(angle);
  return mat3(c, 0.0, -s, 0.0, 1.0, 0.0, s, 0.0, c);
}

vec2 directionUv(vec3 direction) {
  return vec2(
      atan(direction.z, direction.x) / (2.0 * PI) + 0.5,
      asin(clamp(direction.y, -1.0, 1.0)) / PI + 0.5);
}

float meteorLayer(vec2 uv, float seed) {
  float speed = 0.045 + 0.035 * hash12(vec2(seed, 9.2));
  float phase = fract(uTime * speed * uShootingStarRate + seed * 0.317);
  vec2 origin = vec2(hash12(vec2(seed, 1.3)), 0.22 + 0.62 * hash12(vec2(seed, 4.7)));
  vec2 direction = normalize(vec2(0.92, -0.38 + 0.30 * hash12(vec2(seed, 8.1))));
  vec2 head = origin + direction * mix(-0.35, 1.35, phase);
  vec2 relative = uv - head;
  relative.x -= round(relative.x);
  float along = dot(relative, direction);
  float across = dot(relative, vec2(-direction.y, direction.x));
  float tail = exp(-60.0 * abs(across)) * exp(-12.0 * max(-along, 0.0)) *
               step(along, 0.03) * step(-0.42, along);
  float headGlow = exp(-850.0 * dot(relative, relative));
  float gate = smoothstep(0.02, 0.10, phase) * (1.0 - smoothstep(0.82, 0.98, phase));
  return gate * (0.8 * tail + 4.5 * headGlow);
}

vec3 environmentColor(vec3 direction) {
  float rotation = uSkyRotation + (uSkyAnimate == 1 ? uTime * uSkyRotationSpeed : 0.0);
  direction = rotationY(rotation) * direction;
  vec2 uv = directionUv(direction);

  vec3 color = vec3(0.0012, 0.0018, 0.0065);
  if (uUseEnvironmentMap == 1) {
    vec3 hdr = textureLod(uEnvironmentMap, uv, uEnvironmentLodBias).rgb;
    // Preserve the authored HDR range. The procedural sky remains available
    // as a subtle animated layer rather than replacing the map.
    color += uEnvironmentStrength * hdr;
  }
  vec3 galacticNormal = normalize(vec3(0.31, 0.84, -0.44));
  float bandDistance = abs(dot(direction, galacticNormal));
  float milkyWay = exp(-26.0 * bandDistance * bandDistance);
  float clouds = uSimplifyShading == 1
      ? fbmPreview(uv * vec2(12.0, 6.0))
      : fbm(uv * vec2(12.0, 6.0));
  float filaments = uSimplifyShading == 1
      ? smoothNoise(uv * vec2(24.0, 12.0) + vec2(0.0, 0.03 * uTime))
      : fbm(uv * vec2(38.0, 19.0) + vec2(0.0, 0.03 * uTime));
  vec3 nebulaA = vec3(0.035, 0.065, 0.16);
  vec3 nebulaB = vec3(0.17, 0.025, 0.13);
  color += uNebulaStrength * milkyWay * (0.25 + 1.35 * clouds * clouds) *
           mix(nebulaA, nebulaB, filaments);

  float polarGlow = pow(max(direction.y, 0.0), 8.0);
  color += polarGlow * vec3(0.012, 0.025, 0.070);

  if (uStars == 1) {
    vec2 starScale = vec2(1450.0, 725.0);
    vec2 starCell = floor(uv * starScale);
    vec2 starLocal = fract(uv * starScale) - 0.5;
    float randomValue = hash12(starCell);
    float starMask = smoothstep(0.9960, 1.0, randomValue);
    float starShape = exp(-145.0 * dot(starLocal, starLocal));
    float temperature = hash12(starCell + 17.3);
    vec3 starColor = mix(vec3(1.0, 0.48, 0.22), vec3(0.54, 0.74, 1.0), temperature);
    float twinkle = 1.0;
    if (uTwinkle == 1) {
      float phase = 6.28318 * hash12(starCell + 37.9);
      twinkle += uTwinkleStrength * sin(1.7 * uTime + phase) *
                 (0.35 + 0.65 * randomValue);
    }
    color += starColor * starMask * starShape * twinkle *
             (5.0 + 42.0 * pow(randomValue, 13.0));

    if (uSimplifyShading == 0) {
      vec2 brightScale = vec2(235.0, 118.0);
      vec2 brightCell = floor(uv * brightScale);
      vec2 brightLocal = fract(uv * brightScale) - 0.5;
      float brightRandom = hash12(brightCell + 91.7);
      float brightMask = smoothstep(0.991, 1.0, brightRandom);
      float core = exp(-75.0 * dot(brightLocal, brightLocal));
      float flareX = exp(-180.0 * abs(brightLocal.y)) * exp(-12.0 * abs(brightLocal.x));
      float flareY = exp(-180.0 * abs(brightLocal.x)) * exp(-12.0 * abs(brightLocal.y));
      color += vec3(1.0, 0.82, 0.62) * brightMask *
               (9.0 * core + 1.2 * flareX + flareY);
    }
  }

  if (uShootingStars == 1) {
    float meteor = meteorLayer(uv, 2.7);
    if (uSimplifyShading == 0) {
      meteor += meteorLayer(uv, 7.3) + meteorLayer(uv, 13.1);
    }
    color += meteor * vec3(1.0, 0.72, 0.46);
  }

  if (uCoordinateGrid == 1) {
    vec2 gridCoordinates = uv * vec2(24.0, 12.0);
    vec2 distanceToLine =
        abs(fract(gridCoordinates + 0.5) - 0.5) /
        max(fwidth(gridCoordinates), vec2(1.0e-4));
    float line = 1.0 - min(min(distanceToLine.x, distanceToLine.y), 1.0);
    color = mix(color, vec3(0.08, 0.65, 1.4), 0.78 * line);
  }

  return color * uBackgroundBrightness;
}

vec3 blackbodyApprox(float temperature) {
  float t = clamp(temperature, 0.0, 1.0);
  vec3 red = vec3(1.0, 0.075, 0.008);
  vec3 amber = vec3(1.0, 0.40, 0.045);
  vec3 white = vec3(1.0, 0.95, 0.80);
  vec3 blueWhite = vec3(0.72, 0.86, 1.0);
  vec3 low = mix(red, amber, smoothstep(0.0, 0.46, t));
  vec3 high = mix(white, blueWhite, smoothstep(0.72, 1.0, t));
  return mix(low, high, smoothstep(0.42, 0.80, t));
}

vec3 diskEmission(
    vec3 position,
    State hitState,
    float angularMomentum,
    vec3 radial0,
    vec3 tangent0) {
  float radius = length(position.xz);
  float globalPhi = atan(position.z, position.x);
  float radial01 = clamp(
      (radius - uDiskInnerRadius) /
          max(uDiskOuterRadius - uDiskInnerRadius, 1.0e-4),
      0.0,
      1.0);

  float thinDiskTerm = max(1.0 - sqrt(uDiskInnerRadius / max(radius, uDiskInnerRadius)), 0.0) /
                       max(radius * radius * radius, 1.0e-4);
  float physicalHeat = pow(max(thinDiskTerm, 0.0), 0.25);
  float heat = clamp(0.18 + 3.4 * physicalHeat * uDiskTemperature, 0.0, 1.0);

  float diskTime = uAnimateDisk == 1 ? uTime : 0.0;
  float spiral = sin(31.0 * globalPhi - 7.0 * log(max(radius, 1.0)) - 0.85 * diskTime);
  vec2 noiseUv = vec2(globalPhi / (2.0 * PI), radius * 0.055);
  float turbulenceA = textureLod(
      uDiskNoise,
      fract(noiseUv * vec2(3.1, 7.0) + vec2(-0.020 * diskTime, 0.013 * diskTime)),
      0.75).r;
  float turbulence = turbulenceA;
  if (uSimplifyShading == 0) {
    float turbulenceB = textureLod(
        uDiskNoise,
        fract(noiseUv * vec2(8.0, 18.0) + vec2(0.033 * diskTime, -0.018 * diskTime)),
        1.45).r;
    turbulence = mix(turbulenceA, turbulenceB, 0.38);
  }
  float structure = mix(1.0, 0.48 + 0.52 * spiral * spiral, uDiskTurbulence);
  structure *= mix(1.0, 0.52 + 1.05 * turbulence, uDiskTurbulence);

  vec3 color = blackbodyApprox(heat);
  if (uDoppler == 1) {
    vec3 photonDirection = stateWorldDirection(hitState, angularMomentum, radial0, tangent0);
    vec3 orbitalDirection = normalize(vec3(-position.z, 0.0, position.x));
    float beta = clamp(sqrt(uMass / max(radius - 2.0 * uMass, 0.2)), 0.0, 0.72);
    float gamma = inversesqrt(max(1.0 - beta * beta, 0.05));
    float doppler = clamp(
        1.0 / (gamma * (1.0 - beta * dot(orbitalDirection, -photonDirection))),
        0.42,
        2.4);
    color *= vec3(pow(doppler, 0.45), pow(doppler, 0.85), pow(doppler, 1.35));
    color *= pow(doppler, 2.6);
  }

  if (uGravitationalRedshift == 1) {
    float cameraA = max(1.0 - 2.0 * uMass / length(uCameraPosition), 1.0e-4);
    float hitA = max(1.0 - 2.0 * uMass / radius, 1.0e-4);
    float shift = clamp(sqrt(hitA / cameraA), 0.18, 1.0);
    color *= vec3(1.0, shift, shift * shift);
    color *= shift * shift;
  }

  float edge = smoothstep(0.0, 0.045, radial01) *
               (1.0 - smoothstep(0.91, 1.0, radial01));
  float inward = exp(-3.2 * radial01);
  return color * structure * edge * (0.65 + 3.2 * inward) * uDiskBrightness;
}

float diskDensity(vec3 position) {
  float radius = length(position.xz);
  float thickness = max(uDiskThickness, 1.0e-4);

  // Most geodesic samples never enter the disk volume. Reject them before
  // evaluating atan(), exp(), or any texture lookups.
  if (radius < uDiskInnerRadius - 0.35 ||
      radius > uDiskOuterRadius + 0.75 ||
      abs(position.y) > 3.6 * thickness) {
    return 0.0;
  }

  float radial = smoothstep(uDiskInnerRadius, uDiskInnerRadius + 0.24, radius) *
                 (1.0 - smoothstep(uDiskOuterRadius - 0.6, uDiskOuterRadius, radius));
  float vertical = exp(-0.5 * position.y * position.y / (thickness * thickness));
  float envelope = radial * vertical;
  if (envelope < 1.0e-4) {
    return 0.0;
  }

  float diskTime = uAnimateDisk == 1 ? uTime : 0.0;
  float phi = atan(position.z, position.x) / (2.0 * PI);
  vec2 noiseUv = vec2(phi, radius * 0.060);
  float low = textureLod(
      uDiskNoise,
      fract(noiseUv * vec2(3.0, 7.0) + vec2(-0.018 * diskTime, 0.011 * diskTime)),
      0.80).r;
  float detail = low;
  if (uSimplifyShading == 0) {
    float high = textureLod(
        uDiskNoise,
        fract(noiseUv * vec2(9.0, 21.0) + vec2(0.032 * diskTime, -0.019 * diskTime)),
        1.65).r;
    detail = mix(low, high, 0.42);
  }
  float clumps = 0.48 + 0.75 * detail;
  return envelope * mix(1.0, clumps, 0.50 * uDiskTurbulence);
}

bool segmentTarget(vec3 p0, vec3 p1, out vec2 local) {
  vec3 delta = p1 - p0;
  float denominator = dot(delta, uTargetNormal);
  if (abs(denominator) < 1.0e-6) {
    return false;
  }
  float t = dot(uTargetCenter - p0, uTargetNormal) / denominator;
  if (t < 0.0 || t > 1.0) {
    return false;
  }
  vec3 hit = p0 + t * delta;
  vec3 offset = hit - uTargetCenter;
  local = vec2(dot(offset, uTargetRight), dot(offset, uTargetUp));
  return length(local) <= uTargetRadius;
}

vec3 dartboardColor(vec2 local) {
  float normalizedRadius = length(local) / max(uTargetRadius, 1.0e-5);
  float angle = atan(local.y, local.x);
  float sector = floor(fract((angle + PI) / (2.0 * PI)) * 20.0);
  float alternating = mod(sector, 2.0);
  vec3 dark = vec3(0.018, 0.024, 0.035);
  vec3 cream = vec3(0.82, 0.72, 0.52);
  vec3 red = vec3(1.25, 0.035, 0.018);
  vec3 cyan = vec3(0.02, 0.75, 0.82);

  vec3 color = mix(cream, dark, alternating);
  if (normalizedRadius < uTargetBullseyeFraction) {
    color = vec3(1.8, 0.08, 0.025);
  } else if (normalizedRadius < 0.22) {
    color = vec3(0.02, 1.05, 0.72);
  } else if (normalizedRadius > 0.46 && normalizedRadius < 0.57) {
    color = mix(red, cyan, alternating);
  } else if (normalizedRadius > 0.79 && normalizedRadius < 0.89) {
    color = mix(cyan, red, alternating);
  }

  float ringLines = 1.0 - smoothstep(0.006, 0.018,
      min(min(abs(normalizedRadius - 0.22), abs(normalizedRadius - 0.52)),
          min(abs(normalizedRadius - 0.84), abs(normalizedRadius - 1.0))));
  color += ringLines * vec3(0.9);
  float rim = smoothstep(0.94, 1.0, normalizedRadius);
  color = mix(color, vec3(0.035, 0.045, 0.065), rim);
  return color * uTargetBrightness;
}

void main() {
  float aspect = uResolution.x / max(uResolution.y, 1.0);
  vec2 jitteredUv = vUv + uPixelJitter / max(uResolution, vec2(1.0));
  vec2 screen = 2.0 * jitteredUv - 1.0;
  vec3 initialDirection = normalize(
      uCameraForward +
      screen.x * aspect * uTanHalfFov * uCameraRight +
      screen.y * uTanHalfFov * uCameraUp);

  vec3 radial0;
  vec3 tangent0;
  float angularMomentum;
  State state = makeInitialState(
      initialDirection, radial0, tangent0, angularMomentum);
  float horizon = 2.0 * uMass;
  float minimumRadius = state.r;
  vec3 radiance = vec3(0.0);
  float transmittance = 1.0;
  bool finished = false;

  // Lazily reconstruct world-space segment endpoints. Disk intersection is
  // impossible while the entire segment lies outside a conservative sphere
  // around the finite disk, so escaping rays avoid sin/cos work after leaving
  // that region. Target mode still needs every segment endpoint.
  vec3 previousPosition = uCameraPosition;
  bool previousPositionValid = true;

  for (int step = 0; step < MAX_INTEGRATION_STEPS; ++step) {
    if (step >= uMaxSteps) {
      break;
    }

    State previous = state;
    float h = integrationStep(state);

    if (uPreviewMode == 1) {
      state = rk2(state, h, angularMomentum);
    } else {
      state = rk4(state, h, angularMomentum);
    }
    minimumRadius = min(minimumRadius, state.r);

    if (state.r <= horizon * 1.01 ||
        isnan(state.r) || isinf(state.r) ||
        isnan(state.phi) || isinf(state.phi) ||
        isnan(state.vr) || isinf(state.vr)) {
      finished = true;
      break;
    }

    float diskHalfHeight = 3.6 * max(uDiskThickness, 1.0e-4);
    float diskBoundRadius = sqrt(
        (uDiskOuterRadius + 0.80) * (uDiskOuterRadius + 0.80) +
        diskHalfHeight * diskHalfHeight) + 0.25;
    bool diskSegmentRelevant = uDiskEnabled == 1 &&
        min(previous.r, state.r) <= diskBoundRadius;
    bool segmentNeedsPositions = uTargetEnabled == 1 || diskSegmentRelevant;

    vec3 currentPosition = vec3(0.0);
    if (segmentNeedsPositions) {
      if (!previousPositionValid) {
        previousPosition = statePosition(previous, radial0, tangent0);
      }
      currentPosition = statePosition(state, radial0, tangent0);
    }

    if (uTargetEnabled == 1) {
      vec2 targetLocal;
      if (segmentTarget(previousPosition, currentPosition, targetLocal)) {
        radiance += transmittance * dartboardColor(targetLocal);
        transmittance = 0.0;
        finished = true;
        break;
      }
    }

    if (diskSegmentRelevant) {
      if (uDiskVolumetric == 1) {
        vec3 midpoint = 0.5 * (previousPosition + currentPosition);
        float midpointRadius = length(midpoint.xz);
        float density = 0.0;
        if (midpointRadius >= uDiskInnerRadius - 0.35 &&
            midpointRadius <= uDiskOuterRadius + 0.75 &&
            abs(midpoint.y) <= 3.6 * max(uDiskThickness, 1.0e-4)) {
          density = diskDensity(midpoint);
        }
        if (density > 1.0e-4) {
          float segmentLength = length(currentPosition - previousPosition);
          float alpha = 1.0 - exp(-density * uDiskOpacity * segmentLength);
          State midpointState = interpolateState(previous, state, 0.5);
          vec3 emission = diskEmission(
              midpoint, midpointState, angularMomentum, radial0, tangent0);
          radiance += transmittance * alpha * emission;
          transmittance *= 1.0 - alpha;
          if (transmittance < 0.008) {
            finished = true;
            break;
          }
        }
      } else {
        float previousY = previousPosition.y;
        float currentY = currentPosition.y;
        if (previousY * currentY <= 0.0 && abs(previousY - currentY) > 1.0e-6) {
          float alpha = clamp(previousY / (previousY - currentY), 0.0, 1.0);
          State hit = interpolateState(previous, state, alpha);
          vec3 hitPosition = statePosition(hit, radial0, tangent0);
          float diskRadius = length(hitPosition.xz);
          if (diskRadius >= uDiskInnerRadius && diskRadius <= uDiskOuterRadius) {
            radiance += transmittance * diskEmission(
                hitPosition, hit, angularMomentum, radial0, tangent0);
            transmittance = 0.0;
            finished = true;
            break;
          }
        }
      }
    }

    if (state.r >= uEscapeRadius && state.vr > 0.0) {
      vec3 sky = environmentColor(
          stateWorldDirection(state, angularMomentum, radial0, tangent0));
      float photonSphere = 3.0 * uMass;
      float proximity = exp(
          -3.2 * abs(minimumRadius - photonSphere) / max(uMass, 1.0e-4));
      sky += vec3(0.45, 0.72, 1.35) * uRingBoost * proximity;
      radiance += transmittance * sky;
      finished = true;
      break;
    }

    if (segmentNeedsPositions) {
      previousPosition = currentPosition;
      previousPositionValid = true;
    } else {
      previousPositionValid = false;
    }
  }

  if (!finished) {
    vec3 direction = stateWorldDirection(
        state, angularMomentum, radial0, tangent0);
    radiance += transmittance *
                (0.10 * environmentColor(direction) + vec3(0.012, 0.003, 0.025));
  }

  fragColor = vec4(max(radiance, vec3(0.0)), 1.0);
}

#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform int uBloomEnabled;
uniform vec2 uResolution;
uniform float uBloomStrength;
uniform float uExposure;
uniform float uVignette;
uniform float uChromaticAberration;

vec3 acesApprox(vec3 x) {
  const float a = 2.51;
  const float b = 0.03;
  const float c = 2.43;
  const float d = 0.59;
  const float e = 0.14;
  return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
  vec2 centerOffset = vUv - vec2(0.5);
  float radial = length(centerOffset);
  vec2 aberrationOffset = centerOffset * uChromaticAberration * (0.4 + 1.6 * radial);

  vec3 scene;
  scene.r = texture(uScene, vUv + aberrationOffset).r;
  scene.g = texture(uScene, vUv).g;
  scene.b = texture(uScene, vUv - aberrationOffset).b;
  vec3 bloom = uBloomEnabled == 1 ? texture(uBloom, vUv).rgb : vec3(0.0);

  vec3 hdr = max(scene + uBloomStrength * bloom, vec3(0.0));
  vec3 mapped = acesApprox(hdr * uExposure);
  float vignette = 1.0 - uVignette * smoothstep(0.30, 0.78, radial);
  mapped *= vignette;
  mapped = pow(mapped, vec3(1.0 / 2.2));
  fragColor = vec4(mapped, 1.0);
}

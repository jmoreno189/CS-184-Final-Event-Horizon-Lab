#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uPrevious;
uniform sampler2D uCurrent;
uniform int uReset;
uniform float uCurrentWeight;

void main() {
  vec3 current = texture(uCurrent, vUv).rgb;
  if (uReset == 1) {
    fragColor = vec4(current, 1.0);
    return;
  }

  vec3 previous = texture(uPrevious, vUv).rgb;
  // A conservative clamp keeps one extremely bright jitter sample from
  // producing a persistent firefly near the photon ring while preserving HDR.
  vec3 lower = min(previous, current) - 4.0 * abs(current - previous);
  vec3 upper = max(previous, current) + 4.0 * abs(current - previous);
  current = clamp(current, lower, upper);
  fragColor = vec4(mix(previous, current, uCurrentWeight), 1.0);
}

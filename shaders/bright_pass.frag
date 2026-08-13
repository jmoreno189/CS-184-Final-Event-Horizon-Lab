#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uScene;
uniform vec2 uTexelSize;
uniform float uThreshold;
uniform float uSoftKnee;

vec3 sampleScene() {
  vec3 color = texture(uScene, vUv).rgb * 0.40;
  color += texture(uScene, vUv + vec2(uTexelSize.x, 0.0)).rgb * 0.15;
  color += texture(uScene, vUv - vec2(uTexelSize.x, 0.0)).rgb * 0.15;
  color += texture(uScene, vUv + vec2(0.0, uTexelSize.y)).rgb * 0.15;
  color += texture(uScene, vUv - vec2(0.0, uTexelSize.y)).rgb * 0.15;
  return color;
}

void main() {
  vec3 color = sampleScene();
  float brightness = max(max(color.r, color.g), color.b);
  float knee = max(uThreshold * uSoftKnee, 1.0e-4);
  float soft = clamp(brightness - uThreshold + knee, 0.0, 2.0 * knee);
  soft = soft * soft / (4.0 * knee + 1.0e-4);
  float contribution = max(brightness - uThreshold, soft) / max(brightness, 1.0e-4);
  fragColor = vec4(color * contribution, 1.0);
}

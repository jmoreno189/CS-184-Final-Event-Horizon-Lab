#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uFilterRadius;

void main() {
  vec2 x = vec2(uTexelSize.x * uFilterRadius, 0.0);
  vec2 y = vec2(0.0, uTexelSize.y * uFilterRadius);

  vec3 color = texture(uSource, vUv).rgb * 4.0;
  color += texture(uSource, vUv - x).rgb * 2.0;
  color += texture(uSource, vUv + x).rgb * 2.0;
  color += texture(uSource, vUv - y).rgb * 2.0;
  color += texture(uSource, vUv + y).rgb * 2.0;
  color += texture(uSource, vUv - x - y).rgb;
  color += texture(uSource, vUv + x - y).rgb;
  color += texture(uSource, vUv - x + y).rgb;
  color += texture(uSource, vUv + x + y).rgb;
  fragColor = vec4(color / 16.0, 1.0);
}

#version 330 core

in vec2 vUv;
out vec4 fragColor;

uniform sampler2D uSource;
uniform vec2 uTexelSize;

void main() {
  vec2 x = vec2(uTexelSize.x, 0.0);
  vec2 y = vec2(0.0, uTexelSize.y);

  vec3 a = texture(uSource, vUv - 2.0 * x + 2.0 * y).rgb;
  vec3 b = texture(uSource, vUv + 2.0 * y).rgb;
  vec3 c = texture(uSource, vUv + 2.0 * x + 2.0 * y).rgb;
  vec3 d = texture(uSource, vUv - 2.0 * x).rgb;
  vec3 e = texture(uSource, vUv).rgb;
  vec3 f = texture(uSource, vUv + 2.0 * x).rgb;
  vec3 g = texture(uSource, vUv - 2.0 * x - 2.0 * y).rgb;
  vec3 h = texture(uSource, vUv - 2.0 * y).rgb;
  vec3 i = texture(uSource, vUv + 2.0 * x - 2.0 * y).rgb;
  vec3 j = texture(uSource, vUv - x + y).rgb;
  vec3 k = texture(uSource, vUv + x + y).rgb;
  vec3 l = texture(uSource, vUv - x - y).rgb;
  vec3 m = texture(uSource, vUv + x - y).rgb;

  vec3 color = e * 0.125;
  color += (a + c + g + i) * 0.03125;
  color += (b + d + f + h) * 0.0625;
  color += (j + k + l + m) * 0.125;
  fragColor = vec4(max(color, vec3(0.0)), 1.0);
}

#version 330 core

in vec4 vColor;
in vec2 vRibbonUv;
flat in float vRibbon;
out vec4 fragColor;

void main() {
  vec4 color = vColor;
  if (vRibbon > 0.5) {
    float edge = 1.0 - smoothstep(0.58, 1.0, abs(vRibbonUv.x));
    float headPulse = 0.82 + 0.18 * exp(-18.0 * (1.0 - vRibbonUv.y));
    color.a *= edge;
    color.rgb *= headPulse;
    if (color.a < 0.003) {
      discard;
    }
  }
  fragColor = color;
}

#version 330 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aRibbonUv;
layout(location = 3) in float aRibbon;

uniform mat4 uViewProjection;
out vec4 vColor;
out vec2 vRibbonUv;
flat out float vRibbon;

void main() {
  vColor = aColor;
  vRibbonUv = aRibbonUv;
  vRibbon = aRibbon;
  gl_Position = uViewProjection * vec4(aPosition, 1.0);
}

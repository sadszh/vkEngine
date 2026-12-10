#version 450
#extension GL_ARB_separate_shader_objects : enable

#extension GL_GOOGLE_include_directive : enable
#include "gbuffer_motion_vertex.glsl"

layout(push_constant) uniform PushConstants {
    layout(offset = 0) mat4 model;
    layout(offset = 64) uint previousModelIndex;
    layout(offset = 80) vec4 baseColor;
    layout(offset = 96) float metallic;
    layout(offset = 100) float roughness;
    layout(offset = 112) vec4 emissive; // Linear RGB color and intensity.
};

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inTexCoord;

layout(location = 0) out vec3 vNormal;
layout(location = 5) out vec4 vCurrentClip;
layout(location = 6) out vec4 vPreviousClip;

void main() {
    mat4 mvMat = CameraInfo.view * model;
    vec4 viewPos = mvMat * vec4(inPosition, 1.0);
    vNormal = normalize(mat3(mvMat) * inNormal);
    gl_Position = CameraInfo.projection * viewPos;
    vCurrentClip = gl_Position;
    vPreviousClip = PreviousGBufferClip(vec4(inPosition, 1.0), previousModelIndex);
}

#version 450
#extension GL_ARB_separate_shader_objects : enable
#extension GL_GOOGLE_include_directive : enable

#include "gbuffer_motion_vertex.glsl"

layout(push_constant) uniform PushConstants{
    mat4 model;
    layout(offset = 64) uint previousModelIndex;
    layout(offset = 80) uvec4 textureIndices;
};

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inTexCoord;

layout(location = 1) out vec2 vTexCoord;
layout(location = 2) out mat3 vTBN;
layout(location = 5) out vec4 vCurrentClip;
layout(location = 6) out vec4 vPreviousClip;

void main() {
    vec4 worldPos = model * vec4(inPosition, 1.0);
    vec4 viewPos = CameraInfo.view * worldPos;
    vTexCoord = inTexCoord;

    mat3 mvMat = mat3(CameraInfo.view * model);
    vec3 T = normalize(mvMat * inTangent.xyz);
    vec3 N = normalize(transpose(inverse(mvMat)) * inNormal);
    T = normalize(T - N * dot(N, T));
    float handedness = inTangent.w * sign(determinant(mvMat));
    vec3 B = normalize(cross(N, T)) * handedness;
    vTBN = mat3(T, B, N);

    gl_Position = CameraInfo.projection * viewPos;
    vCurrentClip = gl_Position;
    vPreviousClip = PreviousGBufferClip(vec4(inPosition, 1.0), previousModelIndex);
}
#version 450
#extension GL_GOOGLE_include_directive : enable
#include "gbuffer_motion.glsl"

layout(push_constant) uniform PushConstants {
    layout(offset = 0) mat4 model;
    layout(offset = 64) uint previousModelIndex;
    layout(offset = 80) vec4 baseColor;
    layout(offset = 96) float metallic;
    layout(offset = 100) float roughness;
    layout(offset = 112) vec4 emissive; // Linear RGB color and intensity.
};

layout(location = 0) in vec3 vNormal;
layout(location = 5) in vec4 vCurrentClip;
layout(location = 6) in vec4 vPreviousClip;

layout(location = 0) out vec4 outBaseColor;
layout(location = 1) out vec4 outNormal;
layout(location = 2) out vec4 outMetalRough;
layout(location = 3) out vec4 outMotion;
layout(location = 4) out vec4 outEmissive;

void main() {
    outBaseColor = baseColor;
    outNormal = vec4(normalize(vNormal) * 0.5 + 0.5, 0.0);
    outMetalRough = vec4(metallic, roughness, 0.0, 0.0);
    outMotion = EncodeGBufferMotion(vCurrentClip, vPreviousClip);
    outEmissive = vec4(emissive.rgb * emissive.a, 1.0);
}

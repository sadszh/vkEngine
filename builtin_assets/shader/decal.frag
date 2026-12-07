#version 450
#extension GL_GOOGLE_include_directive : enable
#include "camera.glsl"

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outBaseColor;
layout(location = 1) out vec4 outMetalRough;
layout(set = 1, binding = 0) uniform sampler2D linearDepthTexture;
layout(set = 2, binding = 0) uniform sampler2D baseColorTexture;
layout(set = 2, binding = 1) uniform sampler2D metalRoughTexture;
layout(push_constant) uniform DecalConstants {
    mat4 worldToDecal;
    vec4 tint;
    // Metallic multiplier, roughness multiplier, surface coverage, box edge fade width.
    vec4 surface;
} decal;

vec3 decalPosition(ivec2 pixel, float depth)
{
    vec2 uv = (vec2(pixel) + 0.5) / vec2(textureSize(linearDepthTexture, 0));
    vec4 ray = CameraInfo.invProjection * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
    vec3 viewRay = ray.xyz / ray.w;
    vec3 viewPos = viewRay * (depth / -viewRay.z);
    return (decal.worldToDecal * CameraInfo.invView * vec4(viewPos, 1.0)).xyz;
}

vec2 uvGradient(ivec2 pixel, ivec2 axis, float depth, vec3 position)
{
    ivec2 last = textureSize(linearDepthTexture, 0) - 1;
    ivec2 before = clamp(pixel - axis, ivec2(0), last);
    ivec2 after = clamp(pixel + axis, ivec2(0), last);
    float a = texelFetch(linearDepthTexture, before, 0).r;
    float b = texelFetch(linearDepthTexture, after, 0).r;
    return abs(depth - a) < abs(depth - b)
        ? position.xy - decalPosition(before, a).xy
        : decalPosition(after, b).xy - position.xy;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(linearDepthTexture, pixel, 0).r;
    if (depth <= 0.0)
        discard;
    vec3 position = decalPosition(pixel, depth);
    if (any(greaterThan(abs(position), vec3(0.5))))
        discard;
    vec2 uv = vec2(position.x + 0.5, 0.5 - position.y);
    vec2 dx = uvGradient(pixel, ivec2(1, 0), depth, position) * vec2(1.0, -1.0);
    vec2 dy = uvGradient(pixel, ivec2(0, 1), depth, position) * vec2(1.0, -1.0);
    vec4 color = textureGrad(baseColorTexture, uv, dx, dy) * decal.tint;
    float edgeDistance = 0.5 - max(max(abs(position.x), abs(position.y)), abs(position.z));
    float fade = decal.surface.w > 0.0 ? smoothstep(0.0, decal.surface.w, edgeDistance) : 1.0;
    float coverage = clamp(color.a * fade, 0.0, 1.0);
    vec2 mr = textureGrad(metalRoughTexture, uv, dx, dy).rg * decal.surface.xy;
    outBaseColor = vec4(color.rgb, coverage);
    outMetalRough = vec4(clamp(mr, 0.0, 1.0), 0.0, coverage * clamp(decal.surface.z, 0.0, 1.0));
}

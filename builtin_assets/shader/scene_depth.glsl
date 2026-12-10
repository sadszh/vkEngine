#ifndef SCENE_DEPTH_H
#define SCENE_DEPTH_H

#include "camera.glsl"

// Main depth uses Vulkan's [0, 1] range, LESS testing and a clear value of 1.
// Return positive view-space depth, with zero reserved for the background.
float LinearizeSceneDepth(float deviceDepth)
{
    if (deviceDepth >= 1.0)
        return 0.0;
    vec4 p = CameraInfo.invProjection * vec4(0.0, 0.0, deviceDepth, 1.0);
    return -p.z / p.w;
}

float LoadLinearSceneDepth(sampler2D sceneDepth, ivec2 pixel)
{
    ivec2 size = textureSize(sceneDepth, 0);
    return LinearizeSceneDepth(texelFetch(sceneDepth, clamp(pixel, ivec2(0), size - 1), 0).r);
}

float SampleLinearSceneDepth(sampler2D sceneDepth, vec2 uv)
{
    // Depth discontinuities must not be interpolated before reconstruction.
    return LoadLinearSceneDepth(sceneDepth, ivec2(uv * vec2(textureSize(sceneDepth, 0))));
}

#endif

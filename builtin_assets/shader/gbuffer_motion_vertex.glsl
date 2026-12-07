#ifndef GBUFFER_MOTION_VERTEX_H
#define GBUFFER_MOTION_VERTEX_H

#include "camera.glsl"

layout(set = 3, binding = 0, std430) readonly buffer PreviousModels {
    mat4 models[];
} previousModels;

vec4 PreviousGBufferClip(vec4 previousPosition, uint previousModelIndex)
{
    return CameraInfo.previousViewProjection * previousModels.models[previousModelIndex] * previousPosition;
}

#endif

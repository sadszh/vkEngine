#ifndef CAMERA_H
#define CAMERA_H

layout(set = 0, binding = 0) uniform CameraBlockObject {
    float near;
    float far;
    float fov;
    float aspect;
    mat4 view;
    mat4 projection;
    mat4 invView;
    mat4 invProjection;
    vec4 viewPos;
    mat4 previousViewProjection;
} CameraInfo;

#endif
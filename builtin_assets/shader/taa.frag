#version 450
#extension GL_GOOGLE_include_directive : enable
#include "scene_depth.glsl"

layout(location = 0) in vec2 vTexCoord;
layout(location = 0) out vec4 outColor;
layout(set = 1, binding = 1) uniform sampler2D currentColor;
layout(set = 1, binding = 2) uniform sampler2D sceneDepth;
layout(set = 1, binding = 3) uniform sampler2D motionTexture;
layout(set = 1, binding = 4) uniform sampler2D historyColor;
layout(push_constant) uniform TAAConstants {
    float historyWeight;
    float depthThreshold;
    uint historyValid;
    vec2 jitterUV;
} constants;

vec3 toYCoCg(vec3 c)
{
    return vec3(dot(c, vec3(0.25, 0.5, 0.25)), c.r * 0.5 - c.b * 0.5, -c.r * 0.25 + c.g * 0.5 - c.b * 0.25);
}

vec3 fromYCoCg(vec3 c)
{
    return vec3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}

void main()
{
    ivec2 size = textureSize(currentColor, 0);
    vec2 currentUV = vTexCoord + constants.jitterUV;
    ivec2 pixel = clamp(ivec2(currentUV * vec2(size)), ivec2(0), size - 1);
    vec3 current = texture(currentColor, currentUV).rgb;
    float depth = LoadLinearSceneDepth(sceneDepth, pixel);

    // Dilate foreground motion at silhouette edges.
    ivec2 motionPixel = pixel;
    float nearestDepth = depth > 0.0 ? depth : 1e30;
    vec3 minimum = vec3(1e30), maximum = vec3(-1e30);
    vec3 mean = vec3(0.0), secondMoment = vec3(0.0);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            ivec2 p = clamp(pixel + ivec2(x, y), ivec2(0), size - 1);
            vec3 c = toYCoCg(texelFetch(currentColor, p, 0).rgb);
            minimum = min(minimum, c);
            maximum = max(maximum, c);
            mean += c;
            secondMoment += c * c;
            float d = LoadLinearSceneDepth(sceneDepth, p);
            if (d > 0.0 && d < nearestDepth)
            {
                nearestDepth = d;
                motionPixel = p;
            }
        }

    // History depth and reprojection must describe the same foreground surface,
    // including pixels whose center alternates between geometry and sky as jitter changes.
    depth = nearestDepth < 1e30 ? nearestDepth : 0.0;
    outColor = vec4(current, log2(1.0 + depth));
    if (constants.historyValid == 0u)
        return;

    vec4 motion = texelFetch(motionTexture, motionPixel, 0);
    vec2 previousUV;
    float expectedDepth;
    if (motion.a > 0.0 && depth > 0.0)
    {
        previousUV = currentUV + motion.xy;
        expectedDepth = exp2(motion.z) - 1.0;
    }
    else
    {
        // Sky directions ignore translation; uncovered/custom geometry uses camera reprojection.
        if (motion.a < 0.0 && depth > 0.0)
            return;
        vec2 surfaceUV = (vec2(motionPixel) + 0.5) / vec2(size);
        vec4 ray = CameraInfo.invProjection * vec4(surfaceUV * 2.0 - 1.0, 1.0, 1.0);
        vec3 viewRay = ray.xyz / ray.w;
        vec4 world = CameraInfo.invView * (depth > 0.0
            ? vec4(viewRay * (depth / -viewRay.z), 1.0) : vec4(viewRay, 0.0));
        vec4 previousClip = CameraInfo.previousViewProjection * world;
        if (previousClip.w <= 0.0)
            return;
        previousUV = previousClip.xy / previousClip.w * 0.5 + 0.5 + currentUV - surfaceUV;
        expectedDepth = depth > 0.0 ? previousClip.w : 0.0;
    }
    if (any(lessThan(previousUV, vec2(0.0))) || any(greaterThan(previousUV, vec2(1.0))))
        return;
    vec2 halfTexel = 0.5 / vec2(size);
    previousUV = clamp(previousUV, halfTexel, 1.0 - halfTexel);

    // Depth describes a point sample while resolved color covers a pixel footprint.
    // Test the local depth interval so jitter on slopes and silhouettes does not
    // repeatedly invalidate history from the same static surface.
    vec2 historyPixel = previousUV * vec2(size) - 0.5;
    ivec2 historyCenter = ivec2(previousUV * vec2(size));
    vec3 history = vec3(0.0);
    float minimumDepth = 1e30, maximumDepth = 0.0;
    bool hasSky = false;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            ivec2 tap = historyCenter + ivec2(x, y);
            vec4 sampleValue = texelFetch(historyColor, clamp(tap, ivec2(0), size - 1), 0);
            vec2 weight = max(1.0 - abs(vec2(tap) - historyPixel), vec2(0.0));
            history += sampleValue.rgb * weight.x * weight.y;
            float sampleDepth = exp2(sampleValue.a) - 1.0;
            if (sampleDepth > 0.0)
            {
                minimumDepth = min(minimumDepth, sampleDepth);
                maximumDepth = max(maximumDepth, sampleDepth);
            }
            else
                hasSky = true;
        }
    float depthTolerance = constants.depthThreshold * max(expectedDepth, 0.1);
    bool matches = expectedDepth == 0.0 ? hasSky
        : expectedDepth >= minimumDepth - depthTolerance && expectedDepth <= maximumDepth + depthTolerance;
    if (!matches)
        return;

    mean /= 9.0;
    vec3 deviation = sqrt(max(secondMoment / 9.0 - mean * mean, vec3(0.0)));
    vec3 lower = max(minimum, mean - 1.25 * deviation);
    vec3 upper = min(maximum, mean + 1.25 * deviation);
    vec3 clippedHistory = max(fromYCoCg(clamp(toYCoCg(history), lower, upper)), vec3(0.0));
    float luma = toYCoCg(current).x;
    // Subpixel coverage changes are the signal TAA integrates at a stationary edge.
    // Disocclusion is rejected by depth; the neighborhood bounds limit stale color.
    float weight = constants.historyWeight;
    // Luminance weighting limits HDR fireflies while preserving linear HDR output.
    float currentWeight = (1.0 - weight) / (1.0 + luma);
    float historyWeight = weight / (1.0 + toYCoCg(clippedHistory).x);
    outColor.rgb = (current * currentWeight + clippedHistory * historyWeight) / (currentWeight + historyWeight);
}

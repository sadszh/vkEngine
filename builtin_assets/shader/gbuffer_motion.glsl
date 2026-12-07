#ifndef GBUFFER_MOTION_H
#define GBUFFER_MOTION_H

// XY maps a jittered current UV to the unjittered history grid.
vec4 EncodeGBufferMotion(vec4 currentClip, vec4 previousClip)
{
    if (previousClip.w <= 0.0)
        return vec4(0.0, 0.0, 0.0, -1.0);
    return vec4((previousClip.xy / previousClip.w - currentClip.xy / currentClip.w) * 0.5,
                log2(1.0 + previousClip.w), 1.0);
}

#endif

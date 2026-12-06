#ifndef SHADOW_SAMPLING_H
#define SHADOW_SAMPLING_H

#include "shadow.glsl"

// Orient the reconstructed surface normal towards the camera, independently of normal maps.
vec3 ShadowSurfaceNormal(vec3 tangentX, vec3 tangentY, vec3 viewPos)
{
    vec3 normal = cross(tangentX, tangentY);
    // Cleared depth and one-pixel viewport dimensions have no reconstructible surface.
    if (dot(normal, normal) == 0.0)
        return vec3(0.0, 0.0, 1.0);
    normal = normalize(normal);
    return dot(normal, -viewPos) < 0.0 ? -normal : normal;
}

uint SelectDirectionalShadowCascade(float viewDepth, vec4 cascadeSplits, uint cascadeCnt)
{
    uint cascadeIndex = 0u;
    for (uint cascade = 1u; cascade < cascadeCnt; ++cascade)
    {
        if (viewDepth > cascadeSplits[cascade - 1u])
            cascadeIndex = cascade;
    }
    return cascadeIndex;
}

float SampleDirectionalShadowCascade(DirectionalShadowInfo shadowInfo, uint cascadeIndex,
                                     vec3 worldPos, vec3 worldNormal, vec3 lightDir)
{
    float NdotL = max(dot(worldNormal, lightDir), 0.0);
    const float NORMAL_BIAS_TEXELS = 4.5;
    const float DEPTH_BIAS_MIN = 0.0001;
    const float DEPTH_BIAS_SLOPE = 0.0005;
    float normalOffset = shadowInfo.cascadeTexelSizes[int(cascadeIndex)] * NORMAL_BIAS_TEXELS;
    vec3 shadowWorldPos = worldPos + worldNormal * normalOffset;
    vec4 lightClip = shadowInfo.lightViewProj[cascadeIndex] * vec4(shadowWorldPos, 1.0);
    vec3 shadowCoord = lightClip.xyz / lightClip.w;
    vec2 uv = shadowCoord.xy * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || shadowCoord.z < 0.0 || shadowCoord.z > 1.0)
        return 1.0;

    float bias = max(DEPTH_BIAS_SLOPE * (1.0 - NdotL), DEPTH_BIAS_MIN);
    const int pcfRadius = 2;
    const float PCF_TEXEL_RADIUS = 1.2;
    vec2 texelSize = 1.0 / vec2(textureSize(DirectionalShadowMaps[0], 0).xy);
    float visibility = 0.0;
    float weightSum = 0.0;
    for (int x = -pcfRadius; x <= pcfRadius; ++x)
    {
        for (int y = -pcfRadius; y <= pcfRadius; ++y)
        {
            vec2 sampleOffset = vec2(x, y) * texelSize * PCF_TEXEL_RADIUS;
            float weight = (float(pcfRadius + 1) - abs(float(x))) * (float(pcfRadius + 1) - abs(float(y)));
            visibility += texture(DirectionalShadowMaps[0],
                                  vec4(uv + sampleOffset,
                                       float(cascadeIndex), shadowCoord.z - bias)) * weight;
            weightSum += weight;
        }
    }
    return visibility / weightSum;
}

float SampleDirectionalShadow(uint lightIndex, vec3 worldPos, vec3 worldNormal, vec3 lightDir, float viewDepth)
{
    DirectionalShadowInfo info = DirectionalShadows.shadows[0];
    if (info.lightIndex.x != lightIndex)
        return 1.0;
    uint lastCascade = info.cascadeCnt.x - 1u;
    if (viewDepth >= info.cascadeSplits[lastCascade])
        return 1.0;

    uint cascade = SelectDirectionalShadowCascade(viewDepth, info.cascadeSplits, info.cascadeCnt.x);
    float visibility = SampleDirectionalShadowCascade(info, cascade, worldPos, worldNormal, lightDir);
    float blendStart = info.cascadeBlendStarts[cascade];
    if (viewDepth > blendStart)
    {
        // The next cascade covers this interval; the final interval fades to unshadowed lighting.
        float nextVisibility = cascade < lastCascade
            ? SampleDirectionalShadowCascade(info, cascade + 1u, worldPos, worldNormal, lightDir)
            : 1.0;
        float blend = smoothstep(blendStart, info.cascadeSplits[cascade], viewDepth);
        visibility = mix(visibility, nextVisibility, blend);
    }
    return visibility;
}

float SampleSpotShadow(SpotLight light, vec3 worldPos, vec3 worldNormal, vec3 lightDir)
{
    if (light.cone.z <= 0.0)
        return 1.0;

    uint slot = uint(light.cone.z) - 1u;
    if (slot >= MAX_SPOT_LIGHT_SHADOW_CNT)
        return 1.0;

    float NdotL = max(dot(worldNormal, lightDir), 0.0);
    const float NORMAL_BIAS = 0.003;
    const float DEPTH_BIAS_MIN = 0.00015;
    const float DEPTH_BIAS_SLOPE = 0.00045;
    vec3 shadowWorldPos = worldPos + worldNormal * NORMAL_BIAS;
    vec4 lightClip = SpotShadows.shadows[slot].lightViewProj * vec4(shadowWorldPos, 1.0);
    vec3 shadowCoord = lightClip.xyz / lightClip.w;
    vec2 uv = shadowCoord.xy * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || shadowCoord.z < 0.0 || shadowCoord.z > 1.0)
        return 1.0;

    float bias = max(DEPTH_BIAS_SLOPE * (1.0 - NdotL), DEPTH_BIAS_MIN);
    const int pcfRadius = 1;
    vec2 texelSize = 1.0 / vec2(textureSize(SpotShadowMap, 0).xy);
    float visibility = 0.0;
    float weightSum = 0.0;
    for (int x = -pcfRadius; x <= pcfRadius; ++x)
    {
        for (int y = -pcfRadius; y <= pcfRadius; ++y)
        {
            vec2 sampleOffset = vec2(x, y) * texelSize;
            float weight = (float(pcfRadius + 1) - abs(float(x))) * (float(pcfRadius + 1) - abs(float(y)));
            visibility += texture(SpotShadowMap, vec4(uv + sampleOffset, float(slot), shadowCoord.z - bias)) * weight;
            weightSum += weight;
        }
    }
    return visibility / weightSum;
}

float SamplePointShadow(PointLight light, vec3 worldPos, vec3 worldNormal, vec3 lightDir)
{
    if (light.shadow.x == 0.0)
        return 1.0;

    uint slot = uint(light.shadow.x) - 1u;
    vec3 lightToReceiver = worldPos + worldNormal * 0.003 - light.positionWithRadius.xyz;
    vec3 magnitude = abs(lightToReceiver);
    float faceDepth = max(max(magnitude.x, magnitude.y), magnitude.z);
    vec4 projection = PointShadows.shadows[slot].depthProjection;
    if (faceDepth < projection.z || faceDepth > projection.w)
        return 1.0;

    vec3 direction = normalize(lightToReceiver);
    vec3 up = abs(direction.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
    vec3 tangent = normalize(cross(up, direction));
    vec3 bitangent = cross(direction, tangent);
    float texelStep = 2.0 * faceDepth / float(textureSize(PointShadowMap, 0).x);
    float ndotl = max(dot(worldNormal, lightDir), 0.0);
    float bias = max(0.00045 * (1.0 - ndotl), 0.00015);
    float visibility = 0.0;
    float weightSum = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
        {
            vec3 sampleDirection = lightToReceiver + (float(x) * tangent + float(y) * bitangent) * texelStep;
            vec3 sampleMagnitude = abs(sampleDirection);
            // Each tap uses the perspective depth of the face chosen by the cube sampler.
            float sampleDepth = max(max(sampleMagnitude.x, sampleMagnitude.y), sampleMagnitude.z);
            float referenceDepth = projection.x - projection.y / sampleDepth;
            float weight = float(2 - abs(x)) * float(2 - abs(y));
            visibility += texture(PointShadowMap, vec4(sampleDirection, float(slot)), referenceDepth - bias) * weight;
            weightSum += weight;
        }
    return visibility / weightSum;
}

#endif

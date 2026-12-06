#ifndef FORWARD_PBR_H
#define FORWARD_PBR_H

#include "shadow_sampling.glsl"

layout(set = 3, binding = 0) uniform samplerCube forwardSkyIrradianceLUT;
layout(set = 3, binding = 1) uniform samplerCube forwardSkySpecularLUT;
layout(set = 3, binding = 2) uniform sampler2D forwardBrdfLUT;

const float FORWARD_PI = 3.14159265359;
const float FORWARD_SKY_SPECULAR_LEVELS = 6.0;

float ForwardDistributionGGX(vec3 N, vec3 H, float roughness)
{
    float a2 = pow(roughness, 4.0);
    float nh2 = pow(max(dot(N, H), 0.0), 2.0);
    float d = nh2 * (a2 - 1.0) + 1.0;
    return a2 / max(FORWARD_PI * d * d, 1e-6);
}

float ForwardGeometrySchlickGGX(float nv, float roughness)
{
    float k = pow(roughness + 1.0, 2.0) / 8.0;
    return nv / max(nv * (1.0 - k) + k, 1e-6);
}

float ForwardGeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    return ForwardGeometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           ForwardGeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 ForwardFresnel(vec3 f0, float cosTheta)
{
    return f0 + (1.0 - f0) * pow(1.0 - cosTheta, 5.0);
}

vec3 ForwardFresnelRoughness(vec3 f0, float cosTheta, float roughness)
{
    return f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(1.0 - cosTheta, 5.0);
}

uint ForwardClusterIndex(vec3 viewPos, vec2 fragCoord, uvec2 viewportSize)
{
    vec2 uv = fragCoord / max(vec2(viewportSize), vec2(1.0));
    uint x = min(uint(uv.x * CLUSTER_DIM_X), CLUSTER_DIM_X - 1u);
    uint y = min(uint(uv.y * CLUSTER_DIM_Y), CLUSTER_DIM_Y - 1u);
    float slice = log(max(-viewPos.z, CameraInfo.near) / CameraInfo.near) /
                  log(CameraInfo.far / CameraInfo.near);
    uint z = uint(clamp(slice, 0.0, 0.999999) * float(CLUSTER_DIM_Z));
    return x + y * CLUSTER_DIM_X + z * CLUSTER_DIM_X * CLUSTER_DIM_Y;
}

vec3 ForwardBRDF(vec3 albedo, float metallic, float roughness, vec3 N, vec3 V, vec3 L,
                 vec3 radiance)
{
    vec3 H = normalize(V + L);
    float ndotl = max(dot(N, L), 0.0);
    float ndotv = max(dot(N, V), 0.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    vec3 F = ForwardFresnel(f0, max(dot(H, V), 0.0));
    vec3 specular = ForwardDistributionGGX(N, H, roughness) *
                    ForwardGeometrySmith(N, V, L, roughness) * F /
                    max(4.0 * ndotv * ndotl, 1e-6);
    vec3 diffuse = (vec3(1.0) - F) * (1.0 - metallic) * albedo / FORWARD_PI;
    return (diffuse + specular) * radiance * ndotl;
}

vec3 EvaluateForwardPBR(vec3 albedo, float metallic, float roughness, float occlusion,
                        vec3 N, vec3 viewPos, uint directionalLightCnt, uvec2 viewportSize)
{
    vec3 V = normalize(-viewPos);
    mat3 viewToWorld = mat3(CameraInfo.invView);
    vec3 worldPos = (CameraInfo.invView * vec4(viewPos, 1.0)).xyz;
    vec3 worldN = normalize(viewToWorld * N);
    vec3 shadowNormal = normalize(viewToWorld * ShadowSurfaceNormal(dFdx(viewPos), dFdy(viewPos), viewPos));
    vec3 worldV = normalize(viewToWorld * V);
    vec3 color = vec3(0.0);

    for (uint i = 0u; i < directionalLightCnt; ++i)
    {
        DirectionalLight light = DirectionalLights.lights[i];
        vec3 L = normalize(-(CameraInfo.view * vec4(light.direction.xyz, 0.0)).xyz);
        vec3 radiance = light.colorWithIntensity.rgb * light.colorWithIntensity.w;
        float shadow = SampleDirectionalShadow(i, worldPos, shadowNormal,
                                                normalize(-light.direction.xyz), -viewPos.z);
        color += ForwardBRDF(albedo, metallic, roughness, N, V, L, radiance) * shadow;
    }

    uint offset = ForwardClusterIndex(viewPos, gl_FragCoord.xy, viewportSize) * MAX_LIGHT_PER_CLUSTER;
    for (uint i = 0u; i < MAX_LIGHT_PER_CLUSTER; ++i)
    {
        uint lightIndex = ClusterPointLights.indices[offset + i];
        if (lightIndex == 0xFFFFFFFFu)
            break;
        PointLight light = PointLights.lights[lightIndex];
        vec3 delta = (CameraInfo.view * vec4(light.positionWithRadius.xyz, 1.0)).xyz - viewPos;
        float distanceToLight = length(delta);
        vec3 L = normalize(delta);
        float attenuation = pow(clamp(1.0 - distanceToLight / light.positionWithRadius.w, 0.0, 1.0), 2.0);
        float shadow = SamplePointShadow(light, worldPos, shadowNormal,
                                         normalize(light.positionWithRadius.xyz - worldPos));
        color += ForwardBRDF(albedo, metallic, roughness, N, V, L,
                            light.colorWithIntensity.rgb * light.colorWithIntensity.w) * attenuation * shadow;
    }

    for (uint i = 0u; i < MAX_LIGHT_PER_CLUSTER; ++i)
    {
        uint lightIndex = ClusterSpotLights.indices[offset + i];
        if (lightIndex == 0xFFFFFFFFu)
            break;
        SpotLight light = SpotLights.lights[lightIndex];
        vec3 delta = (CameraInfo.view * vec4(light.positionWithRadius.xyz, 1.0)).xyz - viewPos;
        float distanceToLight = length(delta);
        vec3 L = normalize(delta);
        vec3 lightDirVS = normalize((CameraInfo.view * vec4(light.direction.xyz, 0.0)).xyz);
        float cone = clamp((dot(L, -lightDirVS) - light.cone.y) /
                           max(light.cone.x - light.cone.y, 1e-6), 0.0, 1.0);
        float attenuation = pow(clamp(1.0 - distanceToLight / light.positionWithRadius.w, 0.0, 1.0), 2.0) * cone;
        float shadow = SampleSpotShadow(light, worldPos, shadowNormal,
                                         normalize(light.positionWithRadius.xyz - worldPos));
        color += ForwardBRDF(albedo, metallic, roughness, N, V, L,
                            light.colorWithIntensity.rgb * light.colorWithIntensity.w) * attenuation * shadow;
    }

    float ndotv = max(dot(N, V), 0.0);
    vec3 f0 = mix(vec3(0.04), albedo, metallic);
    vec3 F = ForwardFresnelRoughness(f0, ndotv, roughness);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    vec3 diffuse = texture(forwardSkyIrradianceLUT, worldN).rgb * albedo;
    vec3 reflected = normalize(reflect(-worldV, worldN));
    vec3 prefiltered = textureLod(forwardSkySpecularLUT, reflected,
                                  roughness * (FORWARD_SKY_SPECULAR_LEVELS - 1.0)).rgb;
    vec2 brdf = texture(forwardBrdfLUT, vec2(ndotv, roughness)).rg;
    vec3 specular = prefiltered * (F * brdf.x + brdf.y);
    return color + (kD * diffuse + specular) * occlusion;
}

#endif

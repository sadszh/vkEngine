#pragma once

// IDs and table names are part of the persisted asset database format.
// Arguments: ID, enum, asset class, name, cache, change-set suffix, table, loader, batch field.
#define VKE_ASSET_CATALOG(X, VisitScene, VisitMaterial)                                                                                                                              \
    X(0, ASSET_TEXTURE, TextureAsset, "Texture", textureCache, Texture, "texture_assets", Texture2D, textures)                                                                       \
    X(1, ASSET_MESH, MeshAsset, "Mesh", meshCache, Mesh, "mesh_assets", Mesh, meshes)                                                                                                \
    X(2, ASSET_VF_SHADER, VFShaderAsset, "VFShader", vfShaderCache, VFShader, "vf_shader_assets", VertFragShader, vertFragShaders)                                                   \
    X(3, ASSET_COMPUTE_SHADER, ComputeShaderAsset, "ComputeShader", computeShaderCache, ComputeShader, "compute_shader_assets", ComputeShader, computeShaders)                       \
    VisitMaterial(4, ASSET_MATERIAL, MaterialAsset, "Material", materialCache, Material, "material_assets", Material, materials)                                                     \
        X(5, ASSET_SKELETON, SkeletonAsset, "Skeleton", skeletonCache, Skeleton, "skeleton_assets", Skeleton, skeletons)                                                             \
            X(6, ASSET_ANIMATION, AnimationAsset, "Animation", animationCache, Animation, "animation_assets", Animation, animations)                                                 \
                VisitScene(7, ASSET_SCENE, SceneAsset, "Scene", sceneCache, Scene, "scene_assets", SceneData, scenes)                                                                \
                    X(8, ASSET_FONT, FontAsset, "Font", fontCache, Font, "font_assets", Font, fonts)                                                                                 \
                        X(9, ASSET_AUDIO_CLIP, AudioClipAsset, "AudioClip", audioCache, Audio, "audio_clip_assets", AudioClip, audioClips)                                           \
                            X(10, ASSET_NAV_AGENT, NavAgentConfigAsset, "NavAgent", navAgentConfigCache, NavAgentConfig, "nav_agent_config_assets", NavAgentConfig, navAgentConfigs) \
                                X(11, ASSET_NAV_MESH_TILES, NavMeshTilesAsset, "NavMeshTiles", navMeshCache, NavMesh, "nav_mesh_assets", NavMeshTiles, navMeshes)                    \
                                    X(12, ASSET_PHYSICS_SHAPE, PhysicsShapeAsset, "PhysicsShape", physicsShapeCache, PhysicsShape, "physics_shape_assets", PhysicsShape, physicsShapes)

#define VKE_SKIP_ASSET(...)
#define VKE_ASSET_TYPES(X) VKE_ASSET_CATALOG(X, X, X)
#define VKE_BATCH_ASSET_TYPES(X) VKE_ASSET_CATALOG(X, VKE_SKIP_ASSET, X)
#define VKE_INDEPENDENT_ASSET_TYPES(X) VKE_ASSET_CATALOG(X, VKE_SKIP_ASSET, VKE_SKIP_ASSET)

#ifndef SCENE_TRANSFORM_SYSTEM_H
#define SCENE_TRANSFORM_SYSTEM_H

#include <component/transform.hpp>
#include <entt/entity/registry.hpp>
#include <unordered_set>
#include <vector>
#include <cstdint>

#define VKE_TRANSFORM_UPDATE_NONE 0u
#define VKE_TRANSFORM_UPDATE_PHYSICS (1u << 0)
#define VKE_TRANSFORM_UPDATE_PRESENTATION (1u << 1)
#define VKE_TRANSFORM_UPDATE_ALL (VKE_TRANSFORM_UPDATE_PHYSICS | VKE_TRANSFORM_UPDATE_PRESENTATION)

namespace vke_common
{
    using TransformUpdateFlags = uint32_t;

    class SceneTransformSystem
    {
    public:
        SceneTransformSystem(entt::registry &registry)
            : registry(registry) {}

        void CollectEntitySubtree(std::vector<entt::entity> &entities) const;
        void CollectEntitiesSubtree(std::unordered_set<entt::entity> &entitySet, std::vector<entt::entity> &entities) const;
        void RemoveChild(entt::entity entity, entt::entity childEntity);
        void SetParent(entt::entity entity, entt::entity parentEntity, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetGlobalPosition(entt::entity entity, const glm::vec3 &position, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetGlobalRotation(entt::entity entity, const glm::quat &rotation, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetLocalPosition(entt::entity entity, const glm::vec3 &position, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetLocalRotation(entt::entity entity, const glm::quat &rotation, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetLocalScale(entt::entity entity, const glm::vec3 &scale, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void RotateGlobal(entt::entity entity, float det, const glm::vec3 &axis, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void RotateLocal(entt::entity entity, float det, const glm::vec3 &axis, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void TranslateLocal(entt::entity entity, const glm::vec3 &det, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void TranslateGlobal(entt::entity entity, const glm::vec3 &det, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void Scale(entt::entity entity, const glm::vec3 &scale, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_PRESENTATION);
        void SetLocalTransform(entt::entity entity, const glm::mat4 &local, TransformUpdateFlags updateFlags = VKE_TRANSFORM_UPDATE_ALL);

        // Updates visual consumers only; authoritative scene transforms remain at the latest physics pose.
        void UpdateRigidBodyPresentation(float alpha);

    private:
        entt::registry &registry;

        void updatePresentationSubtree(entt::entity entity, Transform &presentation);
        void updatePresentationComponents(entt::entity entity, Transform &transform);
        void updateTransform(entt::entity entity, Transform &transform, bool first, TransformUpdateFlags updateFlags);
    };
}

#endif

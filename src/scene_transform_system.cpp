#include <component/catalog.hpp>
#include <scene_transform_system.hpp>
#include <render/render.hpp>
#include <vector>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

namespace vke_common
{
    void SceneTransformSystem::SetLocalTransform(entt::entity entity, const glm::mat4 &local, TransformUpdateFlags updateFlags)
    {
        auto &transform = registry.get<Transform>(entity);
        glm::vec3 position, scale, skew;
        glm::quat rotation;
        glm::vec4 perspective;
        glm::decompose(local, scale, rotation, position, skew, perspective);
        transform.localPosition = position;
        transform.localRotation = glm::normalize(rotation);
        transform.localScale = scale;
        transform.model = transform.parent == entt::null ? local : registry.get<Transform>(transform.parent).model * local;
        updateTransform(entity, transform, true, updateFlags);
    }

    static inline glm::vec3 TransformForward(const Transform &transform)
    {
        return transform.GetGlobalRotation() * glm::vec3(0.0f, 0.0f, -1.0f);
    }

    void SceneTransformSystem::CollectEntitySubtree(std::vector<entt::entity> &entities) const
    {
        size_t current = 0;
        while (current < entities.size())
        {
            const Transform &transform = registry.get<Transform>(entities[current++]);
            entities.insert(entities.end(), transform.children.begin(), transform.children.end());
        }
    }

    void SceneTransformSystem::CollectEntitiesSubtree(std::unordered_set<entt::entity> &entitySet, std::vector<entt::entity> &entities) const
    {
        size_t current = 0;
        while (current < entities.size())
        {
            const Transform &transform = registry.get<Transform>(entities[current++]);
            for (const entt::entity child : transform.children)
                if (entitySet.insert(child).second)
                    entities.push_back(child);
        }
    }

    void SceneTransformSystem::RemoveChild(entt::entity entity, entt::entity childEntity)
    {
        registry.get<Transform>(entity).children.erase(childEntity);
    }

    void SceneTransformSystem::SetParent(entt::entity entity, entt::entity parentEntity, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);

        if (transform.parent == parentEntity)
            return;

        if (transform.parent != entt::null)
        {
            RemoveChild(transform.parent, entity);
            transform.RemoveParent();
        }
        transform.parent = parentEntity;
        if (transform.parent == entt::null)
        {
            updateTransform(entity, transform, true, updateFlags);
            return;
        }

        transform.SetParent(registry.get<Transform>(transform.parent));
        registry.get<Transform>(transform.parent).children.insert(entity);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::SetLocalPosition(entt::entity entity, const glm::vec3 &position, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.SetLocalPositionWithParent(registry.get<Transform>(transform.parent).model, position)
                                       : transform.SetLocalPosition(position);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::SetGlobalPosition(entt::entity entity, const glm::vec3 &position, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.SetGlobalPositionWithParent(registry.get<Transform>(transform.parent).model, position)
                                       : transform.SetGlobalPosition(position);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::SetLocalRotation(entt::entity entity, const glm::quat &rotation, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.SetLocalRotationWithParent(registry.get<Transform>(transform.parent), rotation)
                                       : transform.SetLocalRotation(rotation);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::SetGlobalRotation(entt::entity entity, const glm::quat &rotation, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.SetGlobalRotationWithParent(registry.get<Transform>(transform.parent), rotation)
                                       : transform.SetGlobalRotation(rotation);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::SetLocalScale(entt::entity entity, const glm::vec3 &scale, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.SetLocalScaleWithParent(registry.get<Transform>(transform.parent), scale)
                                       : transform.SetLocalScale(scale);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::RotateGlobal(entt::entity entity, float det, const glm::vec3 &axis, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.RotateGlobalWithParent(registry.get<Transform>(transform.parent), det, axis)
                                       : transform.RotateGlobal(det, axis);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::RotateLocal(entt::entity entity, float det, const glm::vec3 &axis, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.RotateLocalWithParent(registry.get<Transform>(transform.parent), det, axis)
                                       : transform.RotateLocal(det, axis);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::TranslateLocal(entt::entity entity, const glm::vec3 &det, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.TranslateLocalWithParent(registry.get<Transform>(transform.parent).model, det)
                                       : transform.TranslateLocal(det);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::TranslateGlobal(entt::entity entity, const glm::vec3 &det, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.TranslateGlobalWithParent(registry.get<Transform>(transform.parent).model, det)
                                       : transform.TranslateGlobal(det);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::Scale(entt::entity entity, const glm::vec3 &scale, TransformUpdateFlags updateFlags)
    {
        Transform &transform = registry.get<Transform>(entity);
        transform.parent != entt::null ? transform.ScaleWithParent(registry.get<Transform>(transform.parent), scale)
                                       : transform.Scale(scale);
        updateTransform(entity, transform, true, updateFlags);
    }

    void SceneTransformSystem::updateTransform(entt::entity entity, Transform &transform, bool first, TransformUpdateFlags updateFlags)
    {
        if (!first)
            transform.UpdateWithParent(registry.get<Transform>(transform.parent));

        ForEachNonJointComponent([&]<typename Component>()
                                 {
            if constexpr (requires(Component &component) { component.OnTransformed(transform); })
            {
                if constexpr (std::is_same_v<Component, vke_component::RigidBody> ||
                              std::is_same_v<Component, vke_component::Sensor> ||
                              std::is_same_v<Component, vke_component::CharacterController>)
                    if ((updateFlags & VKE_TRANSFORM_UPDATE_PHYSICS) == 0)
                        return;
                if constexpr (std::is_same_v<Component, vke_component::RenderableObject> ||
                              std::is_same_v<Component, vke_component::SkeletonAnimator> ||
                              std::is_same_v<Component, vke_component::Camera> ||
                              std::is_same_v<Component, vke_component::Decal>)
                    return;
                if (auto *component = registry.try_get<Component>(entity))
                    component->OnTransformed(transform);
            } });

        if (updateFlags & VKE_TRANSFORM_UPDATE_PRESENTATION)
            updatePresentationComponents(entity, transform);

        for (auto &child : transform.children)
        {
            auto &childTransform = registry.get<Transform>(child);
            updateTransform(child, childTransform, false, updateFlags);
        }
    }

    void SceneTransformSystem::UpdateRigidBodyPresentation(float alpha)
    {
        // Each rigid body owns its world pose. Stop at nested bodies so each subtree is visited once.
        for (auto entity : registry.view<Transform, vke_component::RigidBody>())
        {
            const auto &transform = registry.get<Transform>(entity);
            const auto &body = registry.get<vke_component::RigidBody>(entity);
            Transform presentation(transform.localPosition, transform.localScale, transform.localRotation);
            presentation.model = body.GetPresentationMatrix(transform, alpha);
            updatePresentationSubtree(entity, presentation);
        }
    }

    void SceneTransformSystem::updatePresentationSubtree(entt::entity entity, Transform &presentation)
    {
        updatePresentationComponents(entity, presentation);
        for (auto child : registry.get<Transform>(entity).children)
        {
            if (registry.all_of<vke_component::RigidBody>(child))
                continue;
            const auto &transform = registry.get<Transform>(child);
            Transform childPresentation(transform.localPosition, transform.localScale, transform.localRotation);
            childPresentation.UpdateWithParent(presentation);
            updatePresentationSubtree(child, childPresentation);
        }
    }

    void SceneTransformSystem::updatePresentationComponents(entt::entity entity, Transform &transform)
    {
        if (auto *component = registry.try_get<vke_component::RenderableObject>(entity))
            component->OnTransformed(transform);
        if (auto *component = registry.try_get<vke_component::SkeletonAnimator>(entity))
            component->OnTransformed(transform);
        if (auto *component = registry.try_get<vke_component::Camera>(entity))
            component->OnTransformed(transform);
        if (auto *component = registry.try_get<vke_component::Decal>(entity))
            component->OnTransformed(transform);

        auto *lightManager = vke_render::Renderer::GetInstance()->lightManager.get();

        if (lightManager->HasLight<vke_render::DirectionalLight>(entity))
        {
            auto &light = lightManager->GetLightWithoutCheckByEntity<vke_render::DirectionalLight>(entity);
            light.direction = glm::vec4(glm::normalize(TransformForward(transform)), 0.0f);
            lightManager->MarkDirty<vke_render::DirectionalLight>();
        }

        if (lightManager->HasLight<vke_render::PointLight>(entity))
        {
            auto &light = lightManager->GetLightWithoutCheckByEntity<vke_render::PointLight>(entity);
            light.positionWithRadius = glm::vec4(transform.GetGlobalPosition(), light.positionWithRadius.w);
            lightManager->MarkDirty<vke_render::PointLight>();
            if (light.CastShadow())
                lightManager->UpdatePointShadow(entity);
        }

        if (lightManager->HasLight<vke_render::SpotLight>(entity))
        {
            auto &light = lightManager->GetLightWithoutCheckByEntity<vke_render::SpotLight>(entity);
            light.positionWithRadius = glm::vec4(transform.GetGlobalPosition(), light.positionWithRadius.w);
            light.direction = glm::vec4(glm::normalize(TransformForward(transform)), 0.0f);
            lightManager->MarkDirty<vke_render::SpotLight>();
            if (light.CastShadow())
                lightManager->UpdateSpotShadow(entity);
        }
    }
}

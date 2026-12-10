#pragma once

#include <component.hpp>
#include <json_validation.hpp>
#include <component/skeleton_animator.hpp>
#include <entt/entity/registry.hpp>
#include <memory>
#include <string>

namespace vke_anim
{
    class Skeleton;
}

namespace vke_common
{
    class SceneManager;
}

namespace vke_component
{
    struct SocketAttachmentData
    {
        std::string socketName;

        SocketAttachmentData() = default;
        SocketAttachmentData(const nlohmann::json &json)
            : socketName(json.value("socketName", std::string{})) {}

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            return vke_common::json_validation::Object(json).Strings({"socketName"}).Result();
        }

        vke_common::Result<void> Validate(const entt::registry &registry, entt::entity parent) const
        {
            if (socketName.empty())
                return {};
            const auto *animator = registry.try_get<SkeletonAnimatorData>(parent);
            if (!animator)
                return std::unexpected("socket attachment parent requires SkeletonAnimator");
            if (animator->skeleton.Get()->FindSocket(socketName) < 0)
                return std::unexpected("unknown attachment socket: " + socketName);
            return {};
        }

        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::SocketAttachment.jsonName},
                    {"socketName", socketName}};
        }
    };

    class SocketAttachment
    {
        friend class vke_common::SceneManager;

    public:
        using Data = SocketAttachmentData;
        explicit SocketAttachment(const Data &value) : data(value) {}
        SocketAttachment(const SocketAttachment &) = delete;
        SocketAttachment &operator=(const SocketAttachment &) = delete;
        SocketAttachment(SocketAttachment &&) noexcept = default;
        SocketAttachment &operator=(SocketAttachment &&) noexcept = default;
        void FillData(Data &value) const { value = data; }
        const Data &GetData() const { return data; }
        void Unload() {}

        // entity must own this component and have a Transform. Failure preserves the binding.
        vke_common::Result<void> BindSocket(const entt::registry &registry, entt::entity entity, const Data &value)
        {
            int index = -1;
            std::shared_ptr<vke_anim::Skeleton> skeleton;
            if (!value.socketName.empty())
            {
                const auto parent = registry.get<vke_common::Transform>(entity).parent;
                const auto *animator = registry.try_get<SkeletonAnimator>(parent);
                if (!animator)
                    return std::unexpected("attachment parent requires SkeletonAnimator");
                skeleton = animator->skeleton;
                index = skeleton->FindSocket(value.socketName);
                if (index < 0)
                    return std::unexpected("unknown socket: " + value.socketName);
            }
            data = value;
            socketIndex = index;
            boundSkeleton = skeleton;
            return {};
        }

    private:
        SocketAttachmentData data;
        std::weak_ptr<vke_anim::Skeleton> boundSkeleton;
        int socketIndex = -1;

        void clearBinding()
        {
            data.socketName.clear();
            boundSkeleton.reset();
            socketIndex = -1;
        }
    };

}

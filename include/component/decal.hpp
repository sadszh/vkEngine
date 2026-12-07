#pragma once

#include <component.hpp>
#include <json_validation.hpp>
#include <asset/asset_ref.hpp>
#include <asset/asset_manager.hpp>
#include <component/transform.hpp>
#include <render/render.hpp>
#include <utility>

namespace vke_component
{
    struct DecalData
    {
        vke_common::AssetRef<vke_render::Material> material;

        DecalData() = default;
        explicit DecalData(const nlohmann::json &json)
            : material(json["material"].get<vke_common::AssetHandle>()) {}

        static vke_common::Result<void> ValidateJSON(const nlohmann::json &json)
        {
            return vke_common::json_validation::Object(json).Require({"material"}).Unsigneds({"material"}).Result();
        }

        vke_common::Result<void> ValidateAssets() const
        {
            if (material.Handle() == 0)
                return {};
            if (material.Get())
                return vke_render::DecalPass::ValidateMaterial(*material.Get());
            return vke_common::AssetManager::ValidateMaterial(material.Handle());
        }

        void ConstructAssetLoadBatch(vke_common::LoadBatch &batch) const
        {
            if (!material.IsResolved())
                batch[vke_common::ASSET_MATERIAL].insert(material.Handle());
        }

        vke_common::Result<void> LoadAssets()
        {
            if (!material.IsResolved())
            {
                auto loaded = vke_common::AssetManager::LoadMaterial(material.Handle());
                if (!loaded)
                    return std::unexpected(loaded.error());
                if (auto valid = vke_render::DecalPass::ValidateMaterial(**loaded); !valid)
                    return valid;
                material.Resolve(std::move(*loaded));
            }
            return {};
        }

        vke_common::Result<void> ResolveAssets(const vke_common::BatchResult &loaded)
        {
            if (!material.IsResolved())
            {
                auto asset = *loaded.materials.at(material.Handle());
                if (auto valid = vke_render::DecalPass::ValidateMaterial(*asset); !valid)
                    return valid;
                material.Resolve(std::move(asset));
            }
            return {};
        }

        nlohmann::json ToJSON() const
        {
            return {{"type", vke_common::component_info::Decal.jsonName}, {"material", material.Handle()}};
        }
    };

    class Decal
    {
    public:
        Decal(const vke_common::Transform &transform, const DecalData &data)
            : unit(std::make_unique<vke_render::DecalUnit>())
        {
            unit->material = data.material.Get();
            OnTransformed(transform);
            renderID = vke_render::Renderer::GetDecalPass()->AddUnit(unit.get());
        }

        Decal(const Decal &) = delete;
        Decal &operator=(const Decal &) = delete;
        Decal(Decal &&other) noexcept = default;
        Decal &operator=(Decal &&other) noexcept
        {
            if (this != &other)
            {
                if (unit)
                    Unload();
                unit = std::move(other.unit);
                renderID = other.renderID;
            }
            return *this;
        }

        void OnTransformed(const vke_common::Transform &transform)
        {
            unit->model = transform.model;
            unit->visible = glm::determinant(glm::mat3(transform.model)) != 0.0f;
            if (unit->visible)
                unit->worldToDecal = glm::inverse(transform.model);
        }

        const std::shared_ptr<vke_render::Material> &GetMaterial() const { return unit->material; }

        vke_common::Result<void> SetMaterial(std::shared_ptr<vke_render::Material> material)
        {
            if (material)
            {
                if (auto valid = vke_render::DecalPass::ValidateMaterial(*material); !valid)
                    return valid;
                vke_render::Renderer::GetDecalPass()->RegisterMaterial(material);
            }
            unit->material = std::move(material);
            return {};
        }

        void FillData(DecalData &data) const { data.material.SetAsset(unit->material); }
        void Unload() { vke_render::Renderer::GetDecalPass()->RemoveUnit(renderID); }

    private:
        std::unique_ptr<vke_render::DecalUnit> unit;
        vke_ds::id64_t renderID;
    };
}

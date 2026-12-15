#pragma once

// World objects replaced by 3D models (glTF .glb). When a zone is loaded,
// every object kind looks for `<folder>/<name>.glb`; where there is one, its
// objects are drawn as copies of that model (instanced). Picking and
// collision still use the original objects.
//
// - Sprites (tree0, tree1a, ...): same place, scaled to the sprite's height,
//   turned by a random but fixed angle per place.
// - 3D models (temple, ...): same place and turn as the original. The file
//   is in world units / 100 (1 = the party's eye height), with Blender's
//   axes: x and y as in the game's model, z up, origin at the original
//   model's origin (ground level).

#include "graphics/model3d.hpp"

#include <glm/glm.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Graphics {

class RenderData;

class ModelOverrides
{
public:
    // The models found in `folder` are for objects of this render data
    void BeginZone(const RenderData* renderData, std::filesystem::path folder);

    // Replace sprite kind `name` (object offset in the zone's render data,
    // height in world units) if `<folder>/<name>.glb` exists. Variants
    // ending in "a" (tree1a) use the model of the base kind (tree1).
    // Returns true if it is replaced.
    bool TryReplaceSprite(const std::string& name, unsigned objectOffset, float spriteHeight);

    // Replace 3D model kind `name` if `<folder>/<name>.glb` exists.
    // `itemScale` is the scale the original's model matrix applies.
    bool TryReplaceModel(const std::string& name, unsigned objectOffset, float itemScale);

    bool Replaces(const RenderData* renderData, unsigned objectOffset) const
    {
        return renderData == mRenderData && mTargets.contains(objectOffset);
    }

    // A replaced object in view this pass (the original's model matrix)
    void AddInstance(unsigned objectOffset, const glm::mat4& objectModelMatrix);

    bool HasInstances() const
    {
        for (const auto& [model, instances] : mInstances)
            if (!instances.empty()) return true;
        return false;
    }

    // Calls fn(model) for each model with instances this pass (sent to the
    // GPU), then forgets the instances
    template <typename Fn>
    void DrawInstances(Fn&& fn)
    {
        for (auto& [model, instances] : mInstances)
        {
            if (instances.empty()) continue;
            model->SetInstances(instances);
            fn(*model);
            instances.clear();
        }
    }

private:
    Model3D* GetModel(const std::filesystem::path& file);

    struct Target
    {
        Model3D* mModel;
        bool mSprite;
        // Sprites: model units to the sprite's height. 3D models: undoes
        // the original's scale, which is in its model matrix.
        float mScale;
        glm::vec3 mBaseOffset;  // sprites: moves the model's base centre to 0
    };

    const RenderData* mRenderData{nullptr};
    std::filesystem::path mFolder;
    // Loaded models by file, kept across zones; nullptr = no such file
    std::unordered_map<std::string, std::unique_ptr<Model3D>> mModels;
    std::unordered_map<unsigned, Target> mTargets;
    std::unordered_map<Model3D*, std::vector<glm::mat4>> mInstances;
};

}

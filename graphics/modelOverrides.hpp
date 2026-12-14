#pragma once

// World sprites replaced by 3D models. When a zone is loaded, every sprite
// kind (tree0, tree1a, ...) looks for a model file; where there is one,
// its sprites are not drawn as pictures but as copies of the model
// (instanced): same place, scaled to the sprite's height, turned by a
// random but fixed angle per place. Picking and collision still use the
// sprites.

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
    bool TryReplace(const std::string& name, unsigned objectOffset, float spriteHeight);

    bool Replaces(const RenderData* renderData, unsigned objectOffset) const
    {
        return renderData == mRenderData && mTargets.contains(objectOffset);
    }

    // A replaced sprite in view this pass (its model matrix)
    void AddInstance(unsigned objectOffset, const glm::mat4& spriteModelMatrix);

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
        float mScale;           // model units to the sprite's height
        glm::vec3 mBaseOffset;  // moves the model's base centre to 0
    };

    const RenderData* mRenderData{nullptr};
    std::filesystem::path mFolder;
    // Loaded models by file, kept across zones; nullptr = no such file
    std::unordered_map<std::string, std::unique_ptr<Model3D>> mModels;
    std::unordered_map<unsigned, Target> mTargets;
    std::unordered_map<Model3D*, std::vector<glm::mat4>> mInstances;
};

}

#include "graphics/modelOverrides.hpp"

#include "com/logger.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace Graphics {

void ModelOverrides::BeginZone(const RenderData* renderData, std::filesystem::path folder)
{
    mRenderData = renderData;
    mFolder = std::move(folder);
    mTargets.clear();
    for (auto& [model, instances] : mInstances) instances.clear();
}

Model3D* ModelOverrides::GetModel(const std::filesystem::path& file)
{
    const auto key = file.string();
    auto it = mModels.find(key);
    if (it == mModels.end())
    {
        auto model = std::filesystem::exists(file) ? Model3D::Load(file) : nullptr;
        it = mModels.emplace(key, std::move(model)).first;
    }
    return it->second.get();
}

bool ModelOverrides::TryReplaceSprite(const std::string& name, unsigned objectOffset, float spriteHeight)
{
    if (mTargets.contains(objectOffset)) return true;
    auto* model = GetModel(mFolder / (name + ".glb"));
    if (model == nullptr && name.size() > 1 && name.back() == 'a')
        model = GetModel(mFolder / (name.substr(0, name.size() - 1) + ".glb"));
    if (model == nullptr) return false;

    const auto size = model->GetMax() - model->GetMin();
    if (size.y <= 0.0f || spriteHeight <= 0.0f) return false;
    const auto centre = (model->GetMin() + model->GetMax()) * 0.5f;
    mTargets.emplace(objectOffset, Target{
        model,
        true,
        spriteHeight / size.y,
        glm::vec3{-centre.x, -model->GetMin().y, -centre.z}});
    mInstances.try_emplace(model);
    Logging::LogDebug("ModelOverrides") << "Sprite " << name << " drawn as a model, scale "
        << spriteHeight / size.y << "\n";
    return true;
}

bool ModelOverrides::TryReplaceModel(const std::string& name, unsigned objectOffset, float itemScale)
{
    if (mTargets.contains(objectOffset)) return true;
    auto* model = GetModel(mFolder / (name + ".glb"));
    if (model == nullptr || itemScale <= 0.0f) return false;
    mTargets.emplace(objectOffset, Target{model, false, 1.0f / itemScale, glm::vec3{0}});
    mInstances.try_emplace(model);
    Logging::LogDebug("ModelOverrides") << "Model " << name << " replaced\n";
    return true;
}

glm::mat4 ModelOverrides::MoveOrigin(const glm::mat4& instance, glm::vec3 origin)
{
    auto moved = instance;
    moved[3] = glm::vec4{glm::dvec3{instance[3]} - glm::dvec3{origin}, instance[3].w};
    return moved;
}

glm::mat4 ModelOverrides::RelativeTo(const glm::mat4& matrix, glm::vec3 origin)
{
    return glm::mat4{glm::dmat4{matrix} * glm::translate(glm::dmat4{1.0}, glm::dvec3{origin})};
}

void ModelOverrides::AddInstance(unsigned objectOffset, const glm::mat4& objectModelMatrix)
{
    const auto it = mTargets.find(objectOffset);
    if (it == mTargets.end()) return;
    const auto& target = it->second;
    if (!target.mSprite)
    {
        mInstances[target.mModel].push_back(
            glm::scale(objectModelMatrix, glm::vec3{target.mScale}));
        return;
    }
    const auto position = glm::vec3{objectModelMatrix[3]};
    // The sprite's own scale (its y axis), times the model's
    const auto scale = glm::length(glm::vec3{objectModelMatrix[1]}) * target.mScale;
    // A fixed, random looking turn per place, so copies do not look alike
    const auto hash = std::sin(position.x * 12.9898f + position.z * 78.233f) * 43758.5453f;
    const auto angle = (hash - std::floor(hash)) * 6.2831853f;
    auto m = glm::translate(glm::mat4{1.0f}, position);
    m = glm::rotate(m, angle, glm::vec3{0, 1, 0});
    m = glm::scale(m, glm::vec3{scale});
    m = glm::translate(m, target.mBaseOffset);
    mInstances[target.mModel].push_back(m);
}

}

#include "bak/model.hpp"

#include "bak/combat/combatModel.hpp"
#include "bak/dataTags.hpp"
#include "bak/fileBufferFactory.hpp"

#include "com/ostream.hpp"
#include "com/logger.hpp"

#include <limits>
#include <set>
#include <unordered_map>

int main(int argc, char** argv)
{
    const auto& logger = Logging::LogState::GetLogger("main");
    Logging::LogState::SetLevel(Logging::LogLevel::Spam);
    Logging::LogState::Disable("PackedFileDataProvider");
    
    std::string tbl{argv[1]};
    // Optional: a model name, whose points are listed too
    const auto listModel = argc > 2 ? std::string{argv[2]} : std::string{};
    auto tblBuf = BAK::FileBufferFactory::Get().CreateDataBuffer(tbl);

    logger.Info() << "Loading TBL:" << tbl << std::endl;
    auto [models, clips] = BAK::LoadTBL(tblBuf);
    for (unsigned i = 0; i < models.size(); i++)
    {
        logger.Info() << "Model #" << i << " " << models[i].mName
            << " entity type " << +models[i].mEntityType
            << (models[i].mSprite ? " (sprite)" : "") << "\n";
        // Size of 3D models in world units, as drawn (the party's eye
        // height is 100): x east-west, y north-south, z up
        if (!models[i].mSprite && models[i].mVertices.size() > 1)
        {
            auto lo = glm::ivec3{std::numeric_limits<int>::max()};
            auto hi = glm::ivec3{std::numeric_limits<int>::min()};
            for (const auto& v : models[i].mVertices)
            {
                lo = glm::min(lo, glm::ivec3{v});
                hi = glm::max(hi, glm::ivec3{v});
            }
            const auto scale = 1 << models[i].mScale;
            logger.Info() << "    size x " << (hi.x - lo.x) * scale
                << " y " << (hi.y - lo.y) * scale
                << " z " << (hi.z - lo.z) * scale
                << " (x " << lo.x * scale << " to " << hi.x * scale
                << ", y " << lo.y * scale << " to " << hi.y * scale
                << ", z " << lo.z * scale << " to " << hi.z * scale << ")\n";
            if (models[i].mName == listModel)
            {
                for (const auto& v : models[i].mVertices)
                {
                    logger.Info() << "    point " << v.x * scale << " "
                        << v.y * scale << " " << v.z * scale << "\n";
                }
            }
        }
        if (models[i].mEntityType == 0 && models[i].mSprite)
        {
            logger.Info() << "Combatant Model #" << i << " " << models[i].mName << "\n";
            BAK::CombatModel{models[i]};
        }
    }

    for (unsigned i = 0; i < clips.size(); i++)
    {
        logger.Info() << "Clip #" << i << " " << clips[i] << "\n";
    }

    return 0;
}

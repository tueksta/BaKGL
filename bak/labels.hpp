#pragma once

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace BAK {

// Static text of a request screen, stored in LBL_*.DAT
// (e.g. LBL_PREF.DAT holds "Preferences", "Step Size:", "Small", ...)
struct LabelData
{
    static constexpr int sStandard = 0;
    static constexpr int sTitle = 3;

    glm::vec2 mPosition;
    int mType;
    int mColor;
    int mShadow;
    std::string mText;
};

std::vector<LabelData> LoadLabels(const std::string& file);

}

#include "bak/labels.hpp"

#include "bak/file/fileBuffer.hpp"
#include "bak/fileBufferFactory.hpp"

namespace BAK {

// Format as reverse engineered by xBaK (LabelResource.cc):
//   u16 count
//   count * { s16 textOffset, s16 x, s16 y, s16 type, s8 color, s8 shadow }
//   u16 (unknown)
//   string table, textOffset is relative to its start (-1 = no text)
std::vector<LabelData> LoadLabels(const std::string& file)
{
    auto fb = FileBufferFactory::Get().CreateDataBuffer(file);

    const auto count = fb.GetUint16LE();
    auto labels = std::vector<LabelData>{};
    auto offsets = std::vector<int>{};
    labels.reserve(count);
    offsets.reserve(count);

    for (unsigned i = 0; i < count; i++)
    {
        offsets.emplace_back(fb.GetSint16LE());
        const auto x = fb.GetSint16LE();
        const auto y = fb.GetSint16LE();
        const auto type = fb.GetSint16LE();
        const auto color = fb.GetSint8();
        const auto shadow = fb.GetSint8();
        labels.emplace_back(LabelData{
            glm::vec2{x, y}, type, color, shadow, ""});
    }

    fb.Skip(2);
    const auto stringStart = fb.Tell();
    for (unsigned i = 0; i < count; i++)
    {
        if (offsets[i] >= 0)
        {
            fb.Seek(stringStart + offsets[i]);
            labels[i].mText = fb.GetString();
        }
    }

    return labels;
}

}

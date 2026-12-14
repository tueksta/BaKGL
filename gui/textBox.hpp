#pragma once

#include "gui/core/widget.hpp"

#include <glm/glm.hpp>

#include <functional>

namespace Gui {

class Font;

class TextBox : public Widget
{
public:
    TextBox(
        glm::vec2 pos,
        glm::vec2 dim);
    
    std::pair<glm::vec2, std::string_view> SetText(
        const Font& fr,
        std::string_view text,
        bool centerHorizontal=false,
        bool centerVertical=false,
        bool isBold=false,
        double newLineMultiplier=1.0,
        float scale=1.0);

    // Optional left indent per line, for text flowing around a picture
    // (book initials): given the top and bottom of a line, in the box's
    // own coordinates, returns where the line starts. Empty: at 0.
    using LineIndent = std::function<float(float top, float bottom)>;
    void SetLineIndent(LineIndent indent) { mLineIndent = std::move(indent); }

    // Justified text: lines broken by wrapping are spread to the full width
    // (the last line of a paragraph stays left aligned). Used by books.
    void SetJustify(bool justify) { mJustify = justify; }

private:
    LineIndent mLineIndent{};
    bool mJustify{false};
    std::vector<Widget> mText;
};

}

#pragma once

#include <ostream>
#include <variant>

namespace Gui {

struct KeyPress
{
    bool operator==(const KeyPress&) const = default;
    int mValue;
};

struct Character
{
    bool operator==(const Character&) const = default;
    char mValue;
};

using KeyEvent = std::variant<
    KeyPress,
    Character>;

// Same value as GLFW_KEY_ESCAPE
inline constexpr int sKeyEscape = 256;

inline bool IsEscape(const KeyEvent& event)
{
    return std::holds_alternative<KeyPress>(event)
        && std::get<KeyPress>(event).mValue == sKeyEscape;
}

std::ostream& operator<<(std::ostream& os, const KeyEvent&);

}

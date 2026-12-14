#pragma once

#include <optional>
#include <ostream>
#include <utility>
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

// Same values as GLFW_KEY_ESCAPE, GLFW_KEY_F5, GLFW_KEY_F9
inline constexpr int sKeyEscape = 256;
inline constexpr int sKeyF5 = 294;
inline constexpr int sKeyF9 = 298;

inline bool IsEscape(const KeyEvent& event)
{
    return std::holds_alternative<KeyPress>(event)
        && std::get<KeyPress>(event).mValue == sKeyEscape;
}

// Party member for a typed number key (Quick Reference card): 1 to 3 give
// the member and false (inventory); the same keys with shift, i.e. the
// symbol they type on a US or German keyboard, give true (ratings)
inline std::optional<std::pair<unsigned, bool>> PartyMemberKey(unsigned char c)
{
    switch (c)
    {
    case '1': return std::make_pair(0u, false);
    case '2': return std::make_pair(1u, false);
    case '3': return std::make_pair(2u, false);
    case '!': return std::make_pair(0u, true);
    case '@': case '"': return std::make_pair(1u, true);
    case '#': case 0xA7: return std::make_pair(2u, true); // 0xA7 = section sign
    default: return std::nullopt;
    }
}

std::ostream& operator<<(std::ostream& os, const KeyEvent&);

}

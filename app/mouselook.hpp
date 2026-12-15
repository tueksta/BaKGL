#pragma once

#include <glm/glm.hpp>

#include <optional>

// Mouselook (FPS-style controls) in the main 3D view: while the mouse is
// captured it turns and tilts the view, and clicks act on what is under
// the crosshair in the middle of the view. Cmd (Alt elsewhere) gives the
// mouse back to the GUI; a click into the 3D view captures it again. Other
// screens (inventory, map, dialogs, combat, menus) free it for as long as
// they are shown.
class Mouselook
{
public:
    Mouselook(bool enabled, float sensitivity);

    void SetEnabled(bool enabled);
    bool IsEnabled() const;
    bool IsCaptured() const;

    // Cmd / Alt pressed
    void Release();
    // A click into the 3D view while the mouse is free
    void Capture();

    // Once per frame. inMainView: the main 3D view is shown and takes input.
    // Returns the new state when the mouse must be captured or freed.
    std::optional<bool> Update(bool inMainView);

    // The mouse moved to pos (window points): the camera angle (x turn,
    // y tilt, radians) turned by the movement since the last call. The
    // tilt stops just short of straight up and down.
    glm::vec2 Turn(glm::vec2 pos, glm::vec2 angle);

private:
    bool mEnabled;
    float mSensitivity;
    // The player wants to look with the mouse (not released with Cmd)
    bool mWanted;
    bool mCaptured;
    std::optional<glm::vec2> mLastPosition;
};

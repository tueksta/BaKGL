#pragma once

#include "bak/coordinates.hpp"

namespace Gui {

// On-screen movement arrows in the main view, held down with the mouse
enum class NavigationButton
{
    None,
    TurnLeft,
    Backward,
    Forward,
    TurnRight
};

class IMainView
{
public:
    virtual void SetHeading(BAK::GameHeading heading) = 0;
    virtual void SetCanSaveBookmark(bool canSaveBookmark) = 0;
    // A question is shown over the view (save / restore the bookmark)
    virtual bool IsShowingPopup() const = 0;
    virtual void SetFollowRoadVisible(bool visible) = 0;
    virtual void SetFollowRoadActive(bool active) = 0;
    virtual void SetZoomOutVisible(bool visible) = 0;
    virtual void SetZoomInVisible(bool visible) = 0;
    virtual void SetInMapView(bool inMapView) = 0;
    virtual NavigationButton GetHeldNavigationButton() const = 0;
    virtual void ClearHeldNavigationButton() = 0;

    virtual ~IMainView() = default;
};

}

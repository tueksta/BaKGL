#pragma once

#include "bak/layout.hpp"
#include "bak/preferences.hpp"

#include "gui/core/widget.hpp"
#include "gui/clickButton.hpp"
#include "gui/textBox.hpp"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace Gui {

class IGuiManager;
class Backgrounds;
class Font;
class Icons;

// A radio button or checkbox on the preferences screen. The layout file
// gives one image index: that image is the selected state, the next
// image in BICONS1.BMX the unselected one.
class PreferenceChoice : public ClickButtonBase
{
public:
    PreferenceChoice(
        glm::vec2 pos,
        glm::vec2 dims,
        const Icons& icons,
        unsigned image,
        unsigned action,
        std::function<void(unsigned)>&& onSelected);

    unsigned GetAction() const { return mAction; }
    unsigned GetImage() const { return mSelectedImage; }
    void SetSelected(bool selected);

private:
    const Icons& mIcons;
    unsigned mSelectedImage;
    unsigned mAction;
    Widget mImage;
};

class PreferencesScreen: public Widget
{
public:
    static constexpr auto sLayoutFile = "REQ_PREF.DAT";
    static constexpr auto sLabelFile = "LBL_PREF.DAT";
    static constexpr auto sBackground = "OPTIONS2.SCX";

    static constexpr auto sOk = 0;
    static constexpr auto sCancel = 1;
    static constexpr auto sDefaults = 2;

    // Actions of the choices in REQ_PREF.DAT (same values as xBaK)
    static constexpr unsigned sStepSmall    = 192;
    static constexpr unsigned sStepMedium   = 193;
    static constexpr unsigned sStepLarge    = 194;
    static constexpr unsigned sTurnSmall    = 195;
    static constexpr unsigned sTurnMedium   = 196;
    static constexpr unsigned sTurnLarge    = 197;
    static constexpr unsigned sDetailMin    = 198;
    static constexpr unsigned sDetailLow    = 199;
    static constexpr unsigned sDetailHigh   = 200;
    static constexpr unsigned sDetailMax    = 201;
    static constexpr unsigned sTextWait     = 202;
    static constexpr unsigned sTextMedium   = 203;
    static constexpr unsigned sTextFast     = 204;
    static constexpr unsigned sSound        = 205;
    static constexpr unsigned sMusic        = 206;
    static constexpr unsigned sCombatMusic  = 207;
    static constexpr unsigned sIntroduction = 208;
    static constexpr unsigned sCdMusic      = 209;
    // BaKGL's own checkbox, below Introduction (not in REQ_PREF.DAT)
    static constexpr unsigned sMouselook    = 210;
    static constexpr unsigned sAtmosphere   = 211;

    using LeavePreferencesFn = std::function<void()>;

    PreferencesScreen(
        IGuiManager& guiManager,
        const Backgrounds& backgrounds,
        const Icons& icons,
        const Font& font,
        LeavePreferencesFn&& leavePreferenceFn);

    // Load the current preferences into the screen; call when it is shown
    void Enter();

private:
    void AddChildren();
    void RefreshChoices();
    // A checkbox of BaKGL's own, `rows` rows below Introduction
    void AddExtraChoice(const Icons& icons, unsigned action, const std::string& name, float rows);

    bool IsSelected(unsigned action) const;
    void HandleChoice(unsigned action);
    void Confirm();
    void ResetToDefaults();

    IGuiManager& mGuiManager;
    const Font& mFont;
    const Backgrounds& mBackgrounds;

    BAK::Layout mLayout;
    LeavePreferencesFn mLeavePreferencesFn;

    // Working copy, only stored when the player presses OK
    BAK::Preferences mPreferences;

    Widget mFrame;
    ClickButton mOk;
    ClickButton mCancel;
    ClickButton mDefaults;
    std::vector<PreferenceChoice> mChoices;
    std::vector<TextBox> mLabels;
};

}

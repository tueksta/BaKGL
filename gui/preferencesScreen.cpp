#include "gui/preferencesScreen.hpp"

#include "bak/labels.hpp"

#include "gui/IGuiManager.hpp"
#include "gui/backgrounds.hpp"
#include "gui/colors.hpp"
#include "gui/clickButton.hpp"
#include "gui/fontManager.hpp"
#include "gui/icons.hpp"
#include "gui/core/widget.hpp"

#include "com/logger.hpp"

#include <glm/glm.hpp>

#include <limits>

namespace Gui {

namespace {

bool IsChoiceAction(unsigned action)
{
    return action >= PreferencesScreen::sStepSmall
        && action <= PreferencesScreen::sCdMusic;
}

}

PreferenceChoice::PreferenceChoice(
    glm::vec2 pos,
    glm::vec2 dims,
    const Icons& icons,
    unsigned image,
    unsigned action,
    std::function<void(unsigned)>&& onSelected)
:
    ClickButtonBase{
        pos,
        dims,
        [action, cb=std::move(onSelected)]{ cb(action); },
        []{}
    },
    mIcons{icons},
    mSelectedImage{image},
    mAction{action},
    mImage{
        ImageTag{},
        std::get<Graphics::SpriteSheetIndex>(icons.GetButton(image + 1)),
        std::get<Graphics::TextureIndex>(icons.GetButton(image + 1)),
        glm::vec2{0},
        std::get<glm::vec2>(icons.GetButton(image + 1)),
        true
    }
{
    AddChildBack(&mImage);
}

void PreferenceChoice::SetSelected(bool selected)
{
    const auto [spriteSheet, texture, dims] = mIcons.GetButton(
        selected ? mSelectedImage : mSelectedImage + 1);
    mImage.SetSpriteSheet(spriteSheet);
    mImage.SetTexture(texture);
    mImage.SetDimensions(dims);
}

PreferencesScreen::PreferencesScreen(
    IGuiManager& guiManager,
    const Backgrounds& backgrounds,
    const Icons& icons,
    const Font& font,
    LeavePreferencesFn&& leavePreferenceFn)
:
    Widget{
        RectTag{},
        glm::vec2{0, 0},
        glm::vec2{320, 200},
        Color::black,
        false
    },
    mGuiManager{guiManager},
    mFont{font},
    mBackgrounds{backgrounds},
    mLayout{sLayoutFile},
    mLeavePreferencesFn{std::move(leavePreferenceFn)},
    mPreferences{BAK::GetPreferences()},
    mFrame{
        ImageTag{},
        backgrounds.GetSpriteSheet(),
        backgrounds.GetScreen(sBackground),
        glm::vec2{0},
        GetPositionInfo().mDimensions,
        true
    },
    mOk{
        mLayout.GetWidgetLocation(sOk),
        mLayout.GetWidgetDimensions(sOk),
        mFont,
        "#OK",
        [this]{ Confirm(); }
    },
    mCancel{
        mLayout.GetWidgetLocation(sCancel),
        mLayout.GetWidgetDimensions(sCancel),
        mFont,
        "#Cancel",
        [this]{ std::invoke(mLeavePreferencesFn); }
    },
    mDefaults{
        mLayout.GetWidgetLocation(sDefaults),
        mLayout.GetWidgetDimensions(sDefaults),
        mFont,
        "#Defaults",
        [this]{ ResetToDefaults(); }
    },
    mChoices{},
    mLabels{}
{
    // Radio buttons and checkboxes. Reserve first: the widgets are
    // referenced by pointer once added as children, so must not move.
    mChoices.reserve(mLayout.GetSize() + 1);
    for (unsigned i = 0; i < mLayout.GetSize(); i++)
    {
        const auto& widget = mLayout.GetWidget(i);
        if (!IsChoiceAction(widget.mAction))
        {
            continue;
        }
        mChoices.emplace_back(
            mLayout.GetWidgetLocation(i),
            mLayout.GetWidgetDimensions(i),
            icons,
            widget.mImage,
            widget.mAction,
            [this](unsigned action){ HandleChoice(action); });
    }

    // Static text: title, group headings and the names of the options
    const auto labels = BAK::LoadLabels(sLabelFile);
    const auto lineHeight = static_cast<float>(mFont.GetFont().GetHeight()) + 2;
    mLabels.reserve(labels.size() + 2); // + BaKGL's own choices
    for (const auto& label : labels)
    {
        if (label.mText.empty())
        {
            continue;
        }
        const bool isTitle = label.mType == BAK::LabelData::sTitle;
        // Titles are centred across the whole screen
        const auto pos = isTitle
            ? glm::vec2{0, label.mPosition.y}
            : label.mPosition;
        const auto width = 320.0f - pos.x;
        auto& textBox = mLabels.emplace_back(pos, glm::vec2{width, lineHeight});
        textBox.SetText(
            mFont,
            isTitle ? "#" + label.mText : label.mText,
            isTitle);
    }

    AddExtraChoice(icons, sMouselook, "Mouselook", 1);
    AddExtraChoice(icons, sAtmosphere, "Realistic Sky", 2);

    Logging::LogDebug("PreferencesScreen") << "Loaded " << mChoices.size()
        << " choices and " << mLabels.size() << " labels\n";

    RefreshChoices();
    AddChildren();
}

// BaKGL's own checkboxes go below Introduction, in rows as far apart as
// Combat Music and Introduction, with their labels beside them like the
// others
void PreferencesScreen::AddExtraChoice(
    const Icons& icons, unsigned action, const std::string& name, float rows)
{
    const PreferenceChoice* introduction = nullptr;
    const PreferenceChoice* combatMusic = nullptr;
    for (const auto& choice : mChoices)
    {
        if (choice.GetAction() == sIntroduction) introduction = &choice;
        if (choice.GetAction() == sCombatMusic) combatMusic = &choice;
    }
    if (!introduction || !combatMusic)
    {
        Logging::LogWarn("PreferencesScreen") << "No Introduction checkbox, no " << name << " choice\n";
        return;
    }

    const auto introPos = introduction->GetPositionInfo().mPosition;
    const auto step = (introPos - combatMusic->GetPositionInfo().mPosition) * rows;
    const auto dims = introduction->GetPositionInfo().mDimensions;
    const auto image = introduction->GetImage();
    mChoices.emplace_back(
        introPos + step,
        dims,
        icons,
        image,
        action,
        [this](unsigned action){ HandleChoice(action); });

    // The label nearest to the Introduction checkbox is its name
    const TextBox* introLabel = nullptr;
    auto best = std::numeric_limits<float>::max();
    for (const auto& label : mLabels)
    {
        const auto pos = label.GetPositionInfo().mPosition;
        const auto distance = glm::length(pos - introPos);
        if (pos.x > introPos.x && distance < best)
        {
            best = distance;
            introLabel = &label;
        }
    }
    if (introLabel)
    {
        // Copied: emplace_back may move the labels
        const auto pos = introLabel->GetPositionInfo().mPosition + step;
        const auto dims = introLabel->GetPositionInfo().mDimensions;
        auto& label = mLabels.emplace_back(pos, dims);
        label.SetText(mFont, name, false);
    }
}

void PreferencesScreen::Enter()
{
    mPreferences = BAK::GetPreferences();
    RefreshChoices();
}

bool PreferencesScreen::IsSelected(unsigned action) const
{
    using namespace BAK;
    const auto& p = mPreferences;
    switch (action)
    {
    case sStepSmall:    return p.mStepSize == StepTurnSize::Small;
    case sStepMedium:   return p.mStepSize == StepTurnSize::Medium;
    case sStepLarge:    return p.mStepSize == StepTurnSize::Large;
    case sTurnSmall:    return p.mTurnSize == StepTurnSize::Small;
    case sTurnMedium:   return p.mTurnSize == StepTurnSize::Medium;
    case sTurnLarge:    return p.mTurnSize == StepTurnSize::Large;
    case sDetailMin:    return p.mDetail == Detail::Minimum;
    case sDetailLow:    return p.mDetail == Detail::Low;
    case sDetailHigh:   return p.mDetail == Detail::High;
    case sDetailMax:    return p.mDetail == Detail::Maximum;
    case sTextWait:     return p.mTextSpeed == TextSpeed::Wait;
    case sTextMedium:   return p.mTextSpeed == TextSpeed::Medium;
    case sTextFast:     return p.mTextSpeed == TextSpeed::Fast;
    case sSound:        return p.mSound;
    case sMusic:        return p.mMusic;
    case sCombatMusic:  return p.mCombatMusic;
    case sIntroduction: return p.mIntroduction;
    case sCdMusic:      return p.mCdMusic;
    case sMouselook:    return p.mMouselook;
    case sAtmosphere:   return p.mPhysicalAtmosphere;
    default:            return false;
    }
}

void PreferencesScreen::HandleChoice(unsigned action)
{
    using namespace BAK;
    auto& p = mPreferences;
    switch (action)
    {
    case sStepSmall:    p.mStepSize = StepTurnSize::Small; break;
    case sStepMedium:   p.mStepSize = StepTurnSize::Medium; break;
    case sStepLarge:    p.mStepSize = StepTurnSize::Large; break;
    case sTurnSmall:    p.mTurnSize = StepTurnSize::Small; break;
    case sTurnMedium:   p.mTurnSize = StepTurnSize::Medium; break;
    case sTurnLarge:    p.mTurnSize = StepTurnSize::Large; break;
    case sDetailMin:    p.mDetail = Detail::Minimum; break;
    case sDetailLow:    p.mDetail = Detail::Low; break;
    case sDetailHigh:   p.mDetail = Detail::High; break;
    case sDetailMax:    p.mDetail = Detail::Maximum; break;
    case sTextWait:     p.mTextSpeed = TextSpeed::Wait; break;
    case sTextMedium:   p.mTextSpeed = TextSpeed::Medium; break;
    case sTextFast:     p.mTextSpeed = TextSpeed::Fast; break;
    // Checkboxes toggle
    case sSound:        p.mSound = !p.mSound; break;
    case sMusic:        p.mMusic = !p.mMusic; break;
    case sCombatMusic:  p.mCombatMusic = !p.mCombatMusic; break;
    case sIntroduction: p.mIntroduction = !p.mIntroduction; break;
    case sCdMusic:      p.mCdMusic = !p.mCdMusic; break;
    case sMouselook:    p.mMouselook = !p.mMouselook; break;
    case sAtmosphere:   p.mPhysicalAtmosphere = !p.mPhysicalAtmosphere; break;
    default: break;
    }
    RefreshChoices();
}

void PreferencesScreen::RefreshChoices()
{
    for (auto& choice : mChoices)
    {
        choice.SetSelected(IsSelected(choice.GetAction()));
    }
}

void PreferencesScreen::Confirm()
{
    // Saves them and lets the game apply them right away
    BAK::SetPreferences(mPreferences);

    std::invoke(mLeavePreferencesFn);
}

void PreferencesScreen::ResetToDefaults()
{
    // Like the original: only resets the screen, OK still has to be pressed
    const auto cdMusic = mPreferences.mCdMusic;
    mPreferences = BAK::Preferences::Defaults();
    mPreferences.mCdMusic = cdMusic;
    RefreshChoices();
}

void PreferencesScreen::AddChildren()
{
    ClearChildren();

    AddChildBack(&mFrame);

    for (auto& label : mLabels)
    {
        AddChildBack(&label);
    }

    for (auto& choice : mChoices)
    {
        AddChildBack(&choice);
    }

    mOk.SetPosition(mLayout.GetWidgetLocation(sOk));
    mCancel.SetPosition(mLayout.GetWidgetLocation(sCancel));
    mDefaults.SetPosition(mLayout.GetWidgetLocation(sDefaults));

    AddChildBack(&mOk);
    AddChildBack(&mCancel);
    AddChildBack(&mDefaults);
}

}

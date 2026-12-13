#include "gui/contents.hpp"

#include "gui/IGuiManager.hpp"
#include "gui/backgrounds.hpp"
#include "gui/colors.hpp"
#include "gui/clickButton.hpp"
#include "gui/textBox.hpp"
#include "gui/core/widget.hpp"

#include "bak/constants.hpp"
#include "bak/cutscenes.hpp"
#include "bak/dialogSources.hpp"
#include "bak/textureFactory.hpp"
#include "bak/types.hpp"

#include <glm/glm.hpp>

#include <cmath>

namespace Gui {

ContentsScreen::ContentsScreen(
    IGuiManager& guiManager,
    Graphics::SpriteManager& spriteManager,
    const Backgrounds& backgrounds,
    const Font& font,
    LeaveContentsFn&& leaveContentsFn,
    CutscenesFinishedFn&& cutscenesFinishedFn)
:
    Widget{
        RectTag{},
        glm::vec2{0, 0},
        glm::vec2{320, 200},
        Color::black,
        false 
    },
    mGuiManager{guiManager},
    mSpriteSheet{spriteManager.AddTemporarySpriteSheet()},
    mFont{font},
    mBackgrounds{backgrounds},
    mLayout{sLayoutFile},
    mLeaveContentsFn{std::move(leaveContentsFn)},
    mCutscenesFinishedFn{std::move(cutscenesFinishedFn)},
    mUnlockedChapters{9},
    mFrame{
        ImageTag{},
        backgrounds.GetSpriteSheet(),
        backgrounds.GetScreen(sBackground),
        glm::vec2{0},
        GetPositionInfo().mDimensions,
        true
    },
    mChapterButtons{},
    mExit{
        mLayout.GetWidgetLocation(sExit),
        mLayout.GetWidgetDimensions(sExit),
        mFont,
        "#Exit",
        [this]{ std::invoke(mLeaveContentsFn); },
        [this]{ ShowTooltip(sExit); }
    },
    mTooltipPopup{
        glm::vec2{60, 35},
        glm::vec2{200, 55},
        mFont,
        "",
        [this]{DismissTooltip();}
    }
{
    auto screen = Graphics::TextureStore{};
    BAK::TextureFactory::AddScreenToTextureStore(screen, sUnlockedChapters, "CONTENTS.PAL");
    const auto source = screen.GetTexture(0);

    // Cut each chapter's picture out of CONTENTS at its layout position.
    // Textures are stored upside down for OpenGL, so the layout row y
    // (top down) becomes texture row height - (y + h). The layout is in
    // native 320x200 pixels; a high resolution override is scaled to it.
    const auto scale = glm::vec2{
        static_cast<float>(source.GetWidth()) / BAK::gNativeScreenWidth,
        static_cast<float>(source.GetHeight()) / BAK::gNativeScreenHeight};

    auto textures = Graphics::TextureStore{};
    for (unsigned i = 0; i < 9; i++)
    {
        const auto loc = mLayout.GetWidgetLocation(i);
        const auto nativeDims = glm::uvec2{mLayout.GetWidgetDimensions(i)};
        const auto dims = glm::uvec2{glm::vec2{nativeDims} * scale};
        const auto pos = glm::ivec2{
            static_cast<int>(std::lround(loc.x * scale.x)),
            static_cast<int>(source.GetHeight())
                - static_cast<int>(std::lround((loc.y + nativeDims.y) * scale.y))};
        auto region = Graphics::Texture{dims.x, dims.y, nativeDims.x, nativeDims.y};
        for (unsigned x = 0; x < dims.x; x++)
            for (unsigned y = 0; y < dims.y; y++)
                region.SetPixel(x, y, source.GetPixel(pos.x + x, pos.y + y));
        textures.AddTexture(region);
    }
    spriteManager.GetSpriteSheet(mSpriteSheet->mSpriteSheet).LoadTexturesGL(textures);

    AddChildren();
}

void ContentsScreen::SetUnlockedChapters(unsigned unlocked)
{
    mUnlockedChapters = unlocked;
    AddChildren();
}

void ContentsScreen::ShowTooltip(unsigned buttonIndex)
{
    mShowingTooltip = true;
    auto tip = buttonIndex == sExit
        ? BAK::DialogSources::mContentsExitTooltip
        : BAK::DialogSources::mContentsChapterTooltip;
    const auto& snippet = BAK::DialogStore::Get().GetSnippet(tip);
        
    const auto popup = snippet.GetPopup();
    assert(popup);
    mTooltipPopup.SetPosition(popup->mPos);
    mTooltipPopup.SetDimensions(popup->mDims);
    mTooltipPopup.SetText(snippet.GetText(), true);

    AddChildren();
}

void ContentsScreen::DismissTooltip()
{
    mShowingTooltip = false;
    AddChildren();
}

void ContentsScreen::AddChildren()
{
    ClearChildren();

    AddChildBack(&mFrame);

    mChapterButtons.clear();
    mChapterButtons.reserve(9);
    for (unsigned i = 0 ; i < 9; i++)
    {
        auto chapter = i + 1;
        if (chapter > mUnlockedChapters)
        {
            continue;
        }
        mChapterButtons.emplace_back(
            [this, i]()
            {
                ShowTooltip(i);
            },
            [this, i]()
            {
                PlayChapter(BAK::Chapter{i + 1});
            },
            ImageTag{},
            mSpriteSheet->mSpriteSheet,
            Graphics::TextureIndex{i},
            mLayout.GetWidgetLocation(i),
            mLayout.GetWidgetDimensions(i),
            false);
        AddChildBack(&mChapterButtons.back());
    }

    mExit.SetPosition(mLayout.GetWidgetLocation(sExit));

    AddChildBack(&mExit);

    if (mShowingTooltip)
    {
        AddChildBack(&mTooltipPopup);
    }
}

void ContentsScreen::ContinueCutscene()
{
    if (mCutsceneState == State::StartOfChapter)
    {
        if (mUnlockedChapters <= mChapter.mValue)
        {
            std::invoke(mCutscenesFinishedFn);
            return;
        }
        mCutsceneState = State::ChapterRecap;
        mGuiManager.ShowChapterRecap(mChapter, [this]{ ContinueCutscene(); });
    }
    else if (mCutsceneState == State::ChapterRecap)
    {
        mCutsceneState = State::EndOfChapter;
        mGuiManager.PlayCutscene(
            BAK::CutsceneList::GetFinishScene(mChapter),
            [this]{ ContinueCutscene(); });
    }
    else
    {
        std::invoke(mCutscenesFinishedFn);
    }
}

void ContentsScreen::PlayChapter(BAK::Chapter chapter)
{
    mChapter = chapter;
    mCutsceneState = State::StartOfChapter;
    auto scenes = BAK::CutsceneList::GetStartScene(chapter);
    mGuiManager.PlayCutscene(scenes, [this]{ ContinueCutscene(); });
}

}

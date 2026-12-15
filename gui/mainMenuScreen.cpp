#include "gui/mainMenuScreen.hpp"

#include "audio/audio.hpp"

#include "bak/preferences.hpp"

#include "gui/IGuiManager.hpp"
#include "gui/backgrounds.hpp"
#include "gui/colors.hpp"
#include "gui/clickButton.hpp"
#include "gui/textBox.hpp"
#include "gui/core/widget.hpp"

#include "com/path.hpp"

#include <glm/glm.hpp>

namespace Gui {

MainMenuScreen::MainMenuScreen(
    IGuiManager& guiManager,
    Graphics::SpriteManager& spriteManager,
    const Backgrounds& backgrounds,
    const Icons& icons,
    const Font& font)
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
    mLayoutGameRunning{sLayoutFileGameRunning},
    mFrame{
        ImageTag{},
        backgrounds.GetSpriteSheet(),
        backgrounds.GetScreen(sBackground),
        glm::vec2{0},
        GetPositionInfo().mDimensions,
        true
    },
    mStartNew{
        mLayout.GetWidgetLocation(sStartNew),
        mLayout.GetWidgetDimensions(sStartNew),
        mFont,
        "#Start New Game",
        [this]{ StartNewGame(); }
    },
    mRestore{
        mLayout.GetWidgetLocation(sRestore),
        mLayout.GetWidgetDimensions(sRestore),
        mFont,
        "#Restore Game",
        [this]{ ShowSaveOrLoad(false); }
    },
    mSaveGame{
        mLayoutGameRunning.GetWidgetLocation(sSaveGame),
        mLayoutGameRunning.GetWidgetDimensions(sSaveGame),
        mFont,
        "#Save Game",
        [this]{ ShowSaveOrLoad(true); }
    },
    mPreferences{
        mLayout.GetWidgetLocation(sPreferences),
        mLayout.GetWidgetDimensions(sPreferences),
        mFont,
        "#Preferences",
        [this]{ ShowPreferences(); }
    },
    mContents{
        mLayout.GetWidgetLocation(sContents),
        mLayout.GetWidgetDimensions(sContents),
        mFont,
        "#Contents",
        [this]{ ShowContents(); }
    },
    mQuit{
        mLayout.GetWidgetLocation(sQuit),
        mLayout.GetWidgetDimensions(sQuit),
        mFont,
        "#Quit to DOS",
        [this]{ 
            mGuiManager.DoFade(
                1.0,
                []{ std::exit(0); });
        }
    },
    mContinue{
        mLayoutGameRunning.GetWidgetLocation(sContinue),
        mLayoutGameRunning.GetWidgetDimensions(sContinue),
        mFont,
        "#Continue",
        [this]{ EnterMainView(); }
    },
    mPreferencesScreen{
        guiManager,
        backgrounds,
        icons,
        font,
        [this]{ BackToMainMenu(); }
    },
    mContentsScreen{
        guiManager,
        spriteManager,
        backgrounds,
        font,
        [this]{ BackToMainMenu(); },
        [this]{ mGuiManager.EnterMainMenu(mGameRunning); }
    },
    mSaveManager{
        (Paths::Get().GetBakDirectoryPath() / "GAMES").string()},
    mSaveScreen{
        mSaveManager,
        backgrounds,
        icons,
        font,
        [this]{ BackToMainMenu(); },
        [this](const auto& file){
            Load(file);
        },
        [this](const auto& saveFile){
            mState = State::MainMenu;
            AudioA::GetAudioManager().PopTrack();
            mGuiManager.SaveGame(saveFile);
        }
    },
    mState{State::MainMenu},
    mGameRunning{false},
    mCurrentChapter{std::nullopt},
    mLogger{Logging::LogState::GetLogger("Gui::MainMenuScreen")}
{
    // The layout's button was sized for the original "Cancel"
    mContinue.GrowToFitLabel();
}

void MainMenuScreen::EnterMainMenu(bool gameRunning, std::optional<BAK::Chapter> currentChapter)
{
    mGameRunning = gameRunning;
    mCurrentChapter = currentChapter;

    UpdateRestoreButton();
    AddChildren();

    AudioA::GetAudioManager().ChangeMusicTrack(AudioA::MusicIndex{sMainMenuSong});
}

void MainMenuScreen::UpdateRestoreButton()
{
    if (mSaveScreen.HasSaves())
    {
        mRestore.SetText("#Restore Game");
        mRestore.SetActive();
    }
    else
    {
        mRestore.SetText("\xf9Restore Game");
        mRestore.SetInactive();
    }
}

[[nodiscard]] bool MainMenuScreen::OnMouseEvent(const MouseEvent& event)
{
    if (mState == State::Credits)
    {
        const auto shownFor = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - mCreditsShown).count();
        if (std::holds_alternative<LeftMousePress>(event)
            && shownFor >= sCreditsMinSeconds)
        {
            BackToMainMenu();
        }
        return true;
    }
    return Widget::OnMouseEvent(event) || true;
}

void MainMenuScreen::ShowCredits()
{
    mGameRunning = false;
    mCurrentChapter = std::nullopt;
    mState = State::Credits;
    mCreditsShown = std::chrono::steady_clock::now();
    UpdateRestoreButton();
    AddChildren();
    AudioA::GetAudioManager().ChangeMusicTrack(AudioA::MusicIndex{sMainMenuSong});
}

void MainMenuScreen::ShowPreferences()
{
    mGuiManager.DoFade(1.0, [this]{
        mState = State::Preferences;
        mPreferencesScreen.Enter();
        AddChildren();
    });
}

void MainMenuScreen::ShowContents()
{
    mGuiManager.DoFade(1.0, [this]{
        mState = State::Contents;
        mContentsScreen.SetUnlockedChapters(GetUnlockedChapter());
        AddChildren();
    });
}

unsigned MainMenuScreen::GetUnlockedChapter()
{
    unsigned unlocked = 1;

    const auto* directory = mSaveScreen.GetSelectedDirectory();
    if (!directory && !mSaveManager.GetSaves().empty())
    {
        directory = &mSaveManager.GetSaves().front();
    }

    if (directory)
    {
        unlocked = mSaveManager.GetUnlockedChapter(*directory);
    }

    if (mGameRunning && mCurrentChapter)
    {
        unlocked = std::max(unlocked, mCurrentChapter->mValue);
    }

    return unlocked;
}

void MainMenuScreen::ShowSaveOrLoad(bool isSave)
{
    mGuiManager.DoFade(1.0, [this, isSave]{
        mState = State::Save;
        mSaveScreen.SetSaveOrLoad(isSave);
        AddChildren();
    });
}

void MainMenuScreen::BackToMainMenu()
{
    mGuiManager.DoFade(1.0, [this]{
        mState = State::MainMenu;
        AddChildren();
    });
}

void MainMenuScreen::EnterMainView()
{
    AudioA::GetAudioManager().PopTrack();
    mGuiManager.EnterMainView();
}

void MainMenuScreen::StartNewGame()
{
    AudioA::GetAudioManager().PopTrack();
    // The "Introduction" preference decides whether the opening cutscene plays
    if (BAK::GetPreferences().mIntroduction)
    {
        auto start = BAK::CutsceneList::GetStartScene(BAK::Chapter{1});
        mGuiManager.PlayCutscene(start , [&]{ 
            mGuiManager.ShowGameStartMap();
        });
        mGuiManager.LoadGame("startup.gam", std::make_optional(BAK::Chapter{1}));
    }
    else
    {
        mGuiManager.LoadGame("startup.gam", std::make_optional(BAK::Chapter{1}));
        mGuiManager.ShowGameStartMap();
    }
}

void MainMenuScreen::Load(std::string file)
{
    mState = State::MainMenu;
    AudioA::GetAudioManager().PopTrack();
    mGuiManager.LoadGame(file, std::nullopt);
    mGuiManager.ShowGameStartMap();
}

bool MainMenuScreen::CanSaveBookmark() const
{
    return mSaveScreen.CanSaveBookmark();
}

bool MainMenuScreen::ResumeLastSave()
{
    const auto path = mSaveScreen.SelectNewestSave();
    if (!path) return false;
    mLogger.Info() << "Resuming last save: " << *path << "\n";
    Load(*path);
    return true;
}

std::optional<std::string> MainMenuScreen::GetBookmarkPath()
{
    return mSaveScreen.GetBookmarkPath();
}

const BAK::SaveFile& MainMenuScreen::SaveBookmark()
{
    return mSaveScreen.SaveBookmark();
}

void MainMenuScreen::AddChildren()
{
    ClearChildren();

    switch (mState)
    {
        case State::MainMenu:
            AddMainMenu();
            break;
        case State::Preferences:
            AddPreferences();
            break;
        case State::Contents:
            AddContents();
            break;
        case State::Save:
            AddSave();
            break;
        case State::Credits:
            AddCredits();
            break;
    }
}

void MainMenuScreen::AddMainMenu()
{
    AddChildBack(&mFrame);

    if (mGameRunning)
    {
        mFrame.SetTexture(mBackgrounds.GetScreen(sBackgroundGameRunning));

        mStartNew.SetPosition(mLayoutGameRunning.GetWidgetLocation(sStartNew));
        mRestore.SetPosition(mLayoutGameRunning.GetWidgetLocation(sRestore));
        mPreferences.SetPosition(mLayoutGameRunning.GetWidgetLocation(sPreferences));
        mContents.SetPosition(mLayoutGameRunning.GetWidgetLocation(sContents));
        mQuit.SetPosition(mLayoutGameRunning.GetWidgetLocation(sQuit));

        AddChildBack(&mSaveGame);
        AddChildBack(&mContinue);
    }
    else
    {
        mFrame.SetTexture(mBackgrounds.GetScreen(sBackground));

        mStartNew.SetPosition(mLayout.GetWidgetLocation(sStartNew));
        mRestore.SetPosition(mLayout.GetWidgetLocation(sRestore));
        mPreferences.SetPosition(mLayout.GetWidgetLocation(sPreferences));
        mContents.SetPosition(mLayout.GetWidgetLocation(sContents));
        mQuit.SetPosition(mLayout.GetWidgetLocation(sQuit));
    }

    AddChildBack(&mStartNew);
    AddChildBack(&mRestore);
    AddChildBack(&mPreferences);
    AddChildBack(&mContents);
    AddChildBack(&mQuit);
}

void MainMenuScreen::AddPreferences()
{
    AddChildBack(&mPreferencesScreen);
}

void MainMenuScreen::AddContents()
{
    AddChildBack(&mContentsScreen);
}

void MainMenuScreen::AddSave()
{
    AddChildBack(&mSaveScreen);
}

void MainMenuScreen::AddCredits()
{
    mFrame.SetTexture(mBackgrounds.GetScreen(sBackgroundCredits));
    AddChildBack(&mFrame);
}

// Escape goes back one level: from a sub screen to the options menu,
// from the options menu back into the running game
bool MainMenuScreen::OnKeyEvent(const KeyEvent& event)
{
    if (IsEscape(event))
    {
        switch (mState)
        {
        case State::MainMenu:
            if (mGameRunning)
            {
                EnterMainView();
            }
            break;
        case State::Preferences: [[fallthrough]];
        case State::Save: [[fallthrough]];
        case State::Contents:
            BackToMainMenu();
            break;
        case State::Credits:
            break;
        }
        return true;
    }
    return Widget::OnKeyEvent(event);
}

}

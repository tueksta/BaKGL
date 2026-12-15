#pragma once

#include "bak/layout.hpp"
#include "bak/saveManager.hpp"

#include "gui/clickButton.hpp"
#include "gui/contents.hpp"
#include "gui/preferencesScreen.hpp"
#include "gui/saveScreen.hpp"
#include "gui/core/widget.hpp"

#include <glm/glm.hpp>

#include <chrono>

namespace Gui {

class IGuiManager;
class Backgrounds;
class Icons;
class Font;

class MainMenuScreen: public Widget
{
public:
    static constexpr auto sMainMenuSong = 1015;

    static constexpr auto sLayoutFile = "REQ_OPT0.DAT";
    static constexpr auto sLayoutFileGameRunning = "REQ_OPT1.DAT";
    static constexpr auto sBackground = "OPTIONS0.SCX";
    static constexpr auto sBackgroundGameRunning = "OPTIONS1.SCX";
    static constexpr auto sBackgroundCredits = "CREDITS.SCX";
    // Clicks on the credits are ignored this long after they appear
    static constexpr auto sCreditsMinSeconds = 2.0;

    static constexpr auto sStartNew = 0;
    static constexpr auto sRestore = 1;
    static constexpr auto sSaveGame= 2;
    static constexpr auto sPreferences = 3;
    static constexpr auto sContents = 4;
    static constexpr auto sQuit = 5;
    static constexpr auto sContinue = 6;

    MainMenuScreen(
        IGuiManager& guiManager,
        Graphics::SpriteManager& spriteManager,
        const Backgrounds& backgrounds,
        const Icons& icons,
        const Font& font);

    void EnterMainMenu(bool gameRunning, std::optional<BAK::Chapter> currentChapter);
    void UpdateRestoreButton();
    [[nodiscard]] bool OnMouseEvent(const MouseEvent& event) override;
    bool OnKeyEvent(const KeyEvent& event) override;
    bool CanSaveBookmark() const;
    const BAK::SaveFile& SaveBookmark();
    std::optional<std::string> GetBookmarkPath();
    // Load the most recent save, if there is one
    bool ResumeLastSave();
    // End of the game: credits, a click goes on to the start screen
    void ShowCredits();
private:
    enum class State
    {
        MainMenu,
        Preferences,
        Save,
        Contents,
        Credits
    };

    void ShowPreferences();
    void ShowContents();
    unsigned GetUnlockedChapter();
    void ShowSaveOrLoad(bool isSave);
    void BackToMainMenu();
    void EnterMainView();
    void StartNewGame();
    void Load(std::string file);
    void AddChildren();
    void AddMainMenu();
    void AddPreferences();
    void AddContents();
    void AddSave();
    void AddCredits();

    IGuiManager& mGuiManager;
    const Font& mFont;
    const Backgrounds& mBackgrounds;

    BAK::Layout mLayout;
    BAK::Layout mLayoutGameRunning;

    Widget mFrame;
    ClickButton mStartNew;
    ClickButton mRestore;
    ClickButton mSaveGame;
    ClickButton mPreferences;
    ClickButton mContents;
    ClickButton mQuit;
    ClickButton mContinue;

    PreferencesScreen mPreferencesScreen;
    ContentsScreen mContentsScreen;
    BAK::SaveManager mSaveManager;
    SaveScreen mSaveScreen;

    State mState;
    bool mGameRunning;
    std::optional<BAK::Chapter> mCurrentChapter;
    std::chrono::steady_clock::time_point mCreditsShown;

    const Logging::Logger& mLogger;
};

}

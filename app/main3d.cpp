#include "app/celestial.hpp"
#include "app/frameLighting.hpp"
#include "app/mouselook.hpp"
#include "app/config.hpp"

#include "bak/worldFactory.hpp"
#include "bak/preferences.hpp"
#include "bak/backgroundSounds.hpp"
#include "bak/camera.hpp"
#include "bak/collision.hpp"
#include "bak/constants.hpp"
#include "bak/dialogJson.hpp"
#include "bak/lua/core.hpp"
#include "bak/movement.hpp"

#include "bak/encounter/encounter.hpp"
#include "bak/zone.hpp"
#include "bak/zoneParams.hpp"

extern "C" {
#include "com/getopt.h"
}

#include "com/logger.hpp"
#include "com/path.hpp"
#include "com/visit.hpp"

#include "game/console.hpp"
#include "game/gameRunner.hpp"
#include "game/screens.hpp"
#include "game/systems.hpp"



#include "graphics/postProcess.hpp"
#include "graphics/inputHandler.hpp"
#include "graphics/guiRenderer.hpp"
#include "graphics/glfw.hpp"
#include "graphics/renderer.hpp"
#include "graphics/sprites.hpp"

#include "gui/guiManager.hpp"
#include "gui/window.hpp"

#include "imgui/imguiWrapper.hpp"
#include "graphics/gpuTimer.hpp"

#include <GL/glew.h>

#include <GLFW/glfw3.h>

#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>
#include <utility>

#undef main
struct Options
{
    bool showImgui{true};
    std::string logLevel{""};
    std::string configFile{""};
};

Options Parse(int argc, char** argv)
{
    Options values{};

    struct option options[] = {
        {"help", no_argument,       0, 'h'},
        {"config", required_argument, 0, 'c'},
        {"log_level", required_argument, 0, 'l'},
        {"imgui", no_argument, 0, 'i'},
    };
    int optionIndex = 0;
    int opt;
    while ((opt = getopt_long(argc, argv, "hil:c:", options, &optionIndex)) != -1)
    {
        if (opt == 'h')
        {
            exit(0);
        }
        else if (opt == 'c')
        {
            if (optarg == nullptr)
            {
                std::cerr << "No argument provide to '-c/--config'" << std::endl;
                exit(1);
            }
            values.configFile = std::string{optarg};
        }
        else if (opt == 'i')
        {
            values.showImgui = false;
        }
        else if (opt == 'l')
        {
            if (optarg == nullptr)
            {
                std::cerr << "No argument provide to '-c/--config'" << std::endl;
                exit(1);
            }
            values.logLevel = std::string{optarg};
        }
    }

    return values;
}

// Path of the config file that was loaded, empty if none
std::string gLoadedConfigPath{};

Config::Config LoadConfigFile(std::string configPath)
{
    auto config = Config::Config{};
    auto TryLoad = [&config](std::string path)
    {
        try
        {
            std::cout << "Loading config file: " << path << std::endl;
            config = Config::LoadConfig(path);
            gLoadedConfigPath = path;
            return "";
        }
        catch (const std::exception& error)
        {
            std::cerr << "Failed to load config file due to: " << error.what() << std::endl;
            exit(1);
        }
    };

    const auto defaultConfig = (Paths::Get().GetBakDirectoryPath() / "config.json").string();
    const auto currentDirectoryConfig = "config.json";

    if (!configPath.empty())
    {
        TryLoad(configPath);
    }
    else if (std::filesystem::exists(currentDirectoryConfig))
    {
        TryLoad(currentDirectoryConfig);
    }
    else if (std::filesystem::exists(defaultConfig))
    {
        TryLoad(defaultConfig);
    }
    else
    {
        std::cout << "Not loading a config file.\n";
    }

    return config;
}

int main(int argc, char** argv)
{
    const auto options = Parse(argc, argv);
    const auto config = LoadConfigFile(options.configFile);
    Logging::LogState::SetLogTime(config.mLogging.mLogTime);
    Logging::LogState::SetLogColor(config.mLogging.mLogColours);
    if (options.logLevel != "")
    {
        Logging::LogState::SetLevel(options.logLevel);
    }
    else
    {
        Logging::LogState::SetLevel(config.mLogging.mLogLevel);
    }

    std::unique_ptr<std::ofstream> logFileStream{};

    if (config.mLogging.mLogToFile)
    {
        auto logFilePath = config.mLogging.mLogFilePath.empty()
            ? Paths::Get().GetBakDirectoryPath() / "main3d.log"
            : std::filesystem::path{config.mLogging.mLogFilePath};
        std::cout << "Will log to file: " << logFilePath << "\n";
        auto logDirectory = logFilePath;
        logDirectory.remove_filename();
        if (!std::filesystem::exists(logDirectory))
        {
            std::cerr << "Log file directory: " << logDirectory << " does not exist, will not log to file!\n";
        }
        else
        {
            logFileStream = std::make_unique<std::ofstream>(logFilePath.string(), std::ios::out);
            if (!logFileStream->is_open())
            {
                std::cerr << "Could not open log file: " << logFilePath << ", will not log to file!\n";
            }
            else 
            {
                Logging::LogState::AddStream(logFileStream.get());
            }
        }
    }

    const auto& logger = Logging::LogState::GetLogger("main");
    for (const auto& disabled : config.mLogging.mDisabledLoggers)
    {
        Logging::LogState::Disable(disabled);
    }
    for (const auto& enabled : config.mLogging.mEnabledLoggers)
    {
        Logging::LogState::Enable(enabled);
    }
    
    if (!config.mPaths.mGameData.empty())
    {
        Paths::Get().SetBakDirectory(config.mPaths.mGameData);
    }

    if (!config.mPaths.mGraphicsOverrides.empty())
    {
        Paths::Get().SetModDirectory(config.mPaths.mGraphicsOverrides);
    }

    {
        const auto defaultDialog = (Paths::Get().GetBakDirectoryPath() / "dialogMods").string();
        auto dialogsDir = config.mPaths.mDialogMods.empty()
            ? defaultDialog
            : config.mPaths.mDialogMods;
        logger.Info() << "Try to load dialog overrides from directory: " << dialogsDir << "\n";
        BAK::DialogJson::LoadAllFromDirectory(dialogsDir);
    }

    {
        const auto defaultLuaMods = (Paths::Get().GetBakDirectoryPath() / "luaMods").string();
        auto luaModsPath = config.mPaths.mLuaMods.empty()
            ? defaultLuaMods
            : config.mPaths.mLuaMods;
        logger.Info() << "Try to load lua mods from directory: " << luaModsPath << "\n";
        BAK::Lua::Initialize(luaModsPath);
    }

    if (config.mAudio.mEnableAudio)
    {
        auto& provider = AudioA::AudioManagerProvider::Get();
        auto audioManager = std::make_unique<AudioA::AudioManager>();
        audioManager->Set(audioManager.get());
        audioManager->SwitchMidiPlayer(AudioA::StringToMidiPlayer(config.mAudio.mMidiPlayer));
        provider.SetAudioManager(std::move(audioManager));
    }
    else
    {
        auto& provider = AudioA::AudioManagerProvider::Get();
        auto audioManager = std::make_unique<AudioA::NullAudioManager>();
        provider.SetAudioManager(std::move(audioManager));
    }


    bool showImgui = config.mGraphics.mEnableImGui;
    auto guiScalar = config.mGraphics.mResolutionScale;

    auto width = BAK::gNativeScreenWidth * guiScalar;
    auto height = BAK::gNativeScreenHeight * guiScalar;
    auto guiScaleInv = glm::vec2{1 / guiScalar, 1 / guiScalar};

    /* OPEN GL / GLFW SETUP  */

    auto window = Graphics::MakeGlfwWindow(
        height,
        width,
        "BaK");

    auto spriteManager = Graphics::SpriteManager{};
    auto guiRenderer = Graphics::GuiRenderer{
        width,
        height,
        guiScalar,
        spriteManager};

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window.get(), &framebufferWidth, &framebufferHeight);
    const float pixelRatio = framebufferWidth > 0
        ? static_cast<float>(framebufferWidth) / static_cast<float>(width)
        : 1.0f;
    guiRenderer.SetPixelRatio(pixelRatio);

    auto root = Gui::Window{
        spriteManager,
        width / guiScalar,
        height / guiScalar};
        
    auto gameState = BAK::GameState{};

    auto guiManager = Gui::GuiManager{
        root.GetCursor(),
        spriteManager,
        gameState
    };

    guiManager.SetDebugDisableFades(config.mGraphics.mDebugDisableFades);
    root.AddChildFront(&guiManager);
    // Continue where the player left off (config.json: ResumeLastSave)
    if (config.mGame.mResumeLastSave)
        guiManager.EnterMainMenuAndResume();
    else
        guiManager.EnterMainMenu(false);

    static constexpr auto sDefaultFocalLength = 512.f;
    const auto zoneViewport = BAK::LoadZoneViewport();
    const auto zoneViewportGL = BAK::ToGlViewport(zoneViewport, guiScalar);
    const auto zoneViewportScreen = BAK::ToGlViewport(zoneViewport, guiScalar * pixelRatio);
    const auto viewportDimensions = glm::vec2{zoneViewport.mWidth, zoneViewport.mHeight};
    const auto defaultFieldOfView = CalculateFieldOfView(
        viewportDimensions.y, sDefaultFocalLength);

    Camera lightCamera{
        viewportDimensions,
        defaultFieldOfView,
        static_cast<float>(config.mGame.mMoveUnitsPerSecond),
        2.0f};
    lightCamera.UseOrthoMatrix(400, 400);

    Camera partyCamera{
        viewportDimensions,
        defaultFieldOfView,
        static_cast<float>(config.mGame.mMoveUnitsPerSecond),
        1.0f};
    Camera viewCamera{
        viewportDimensions,
        defaultFieldOfView,
        static_cast<float>(config.mGame.mMoveUnitsPerSecond),
        1.0f};

    // Field of view and up/down tilt from config.json (saved on exit)
    partyCamera.SetFovZoom(static_cast<float>(config.mGame.mFovZoom));
    viewCamera.SetFovZoom(static_cast<float>(config.mGame.mFovZoom));
    partyCamera.SetAngle(glm::vec2{
        partyCamera.GetAngle().x,
        glm::radians(static_cast<float>(config.mGame.mCameraPitch))});
    Camera* cameraPtr = &partyCamera;

    guiManager.GetMainView().SetHeading(partyCamera.GetHeading());

    // OpenGL 3D Renderer
    constexpr auto sShadowDim = 4096;
    bool runningGame = false;
    auto gpuTimers = Graphics::GpuTimers{};
    double cpuFrameMs = 0.0;
    double lastFrameTime = glfwGetTime();

    auto renderer = Graphics::Renderer{
        width,
        height,
        zoneViewportGL,
        sShadowDim,
        sShadowDim,
        config.mGraphics.mDrawDistance};

    // The 3D view is drawn off-screen first, so post effects (god rays) can
    // read the whole image; same anti-aliasing as the window
    GLint windowSamples = 0;
    glGetIntegerv(GL_SAMPLES, &windowSamples);
    // With a margin around it (config.json Graphics "ViewMargin"), so the
    // ambient occlusion and god rays also see past the visible edges
    auto postProcess = Graphics::PostProcess{
        zoneViewportScreen.z, zoneViewportScreen.w, std::max(windowSamples, 1),
        config.mGraphics.mViewMargin};
    // View of the last drawn 3D picture (see drawWorld)
    auto lastDrawnView = glm::mat4{0.0f};

    // (before the first zone loads)
    BAK::SetDetailedTerrain(config.mGraphics.mDetailedTerrain);
    Game::GameRunner gameRunner{
        partyCamera,
        viewCamera,
        gameState,
        guiManager,
        config.mGraphics.mDebugRenderEncounters,
        config.mGame.mCombatSpeed,
        config.mGame.mNonRotatingMap};

    gameRunner.GetMovementManager().SetClipEnabled(config.mGame.mClipEnabled);
    gameRunner.GetMovementManager().SetWalkableRiverBanks(config.mGame.mWalkableRiverBanks);
    renderer.SetModelOverrides(&gameRunner.GetModelOverrides());

    // Remember the map orientation chosen in the game (click on the compass)
    gameRunner.SetNonRotatingMapChangedCallback([](bool nonRotatingMap){
        if (gLoadedConfigPath.empty())
        {
            Logging::LogWarn("main3d") << "No config file loaded, map orientation not saved\n";
            return;
        }
        Config::SaveNonRotatingMap(gLoadedConfigPath, nonRotatingMap);
    });

    // Mouselook (config.json Game "Mouselook", also on the preferences
    // screen): the mouse turns the view, clicks act on the crosshair
    BAK::InitExtraPreferences(config.mGame.mMouselook, config.mGame.mPhysicalAtmosphere);
    // Realistic Sky (config.json Game "PhysicalAtmosphere", also on the
    // preferences screen)
    bool physicalAtmosphere = config.mGame.mPhysicalAtmosphere;
    auto mouselook = Mouselook{
        config.mGame.mMouselook,
        static_cast<float>(config.mGame.mMouseSensitivity)};
    // Crosshair in the middle of the 3D view (GUI coordinates)
    const auto viewCentreGui = glm::vec2{
        zoneViewport.mX + zoneViewport.mWidth / 2.0f,
        zoneViewport.mY + zoneViewport.mHeight / 2.0f};
    const auto viewCentreWindow = viewCentreGui * guiScalar;
    static constexpr auto sCrosshairColor = glm::vec4{1.0f, 0.95f, 0.85f, 0.7f};
    auto crosshairHorizontal = Gui::Widget{
        Gui::RectTag{}, viewCentreGui - glm::vec2{2.0f, 0.125f},
        glm::vec2{4.0f, 0.25f}, sCrosshairColor, false};
    auto crosshairVertical = Gui::Widget{
        Gui::RectTag{}, viewCentreGui - glm::vec2{0.125f, 2.0f},
        glm::vec2{0.25f, 4.0f}, sCrosshairColor, false};

    // Apply the player's preferences (KRONDOR.CFG): now, and again
    // whenever they are changed on the preferences screen
    const auto ApplyPreferences = [&](const BAK::Preferences& prefs)
    {
        if (prefs.mMouselook != mouselook.IsEnabled())
        {
            mouselook.SetEnabled(prefs.mMouselook);
            if (!gLoadedConfigPath.empty())
                Config::SaveGameSetting(gLoadedConfigPath, "Mouselook",
                    prefs.mMouselook ? "true" : "false");
        }

        if (prefs.mPhysicalAtmosphere != physicalAtmosphere)
        {
            physicalAtmosphere = prefs.mPhysicalAtmosphere;
            if (!gLoadedConfigPath.empty())
                Config::SaveGameSetting(gLoadedConfigPath, "PhysicalAtmosphere",
                    physicalAtmosphere ? "true" : "false");
        }

        auto& audioManager = AudioA::GetAudioManager();
        audioManager.SetSoundEnabled(prefs.mSound);
        audioManager.SetMusicEnabled(prefs.mMusic);

        for (auto* camera : {&partyCamera, &viewCamera})
        {
            camera->SetMoveFactor(BAK::GetMoveFactor(prefs.mStepSize));
            camera->SetTurnFactor(BAK::GetTurnFactor(prefs.mTurnSize));
        }

        renderer.SetDrawDistance(static_cast<int>(
            config.mGraphics.mDrawDistance * BAK::GetDrawDistanceFactor(prefs.mDetail)));
    };
    ApplyPreferences(BAK::GetPreferences());
    BAK::SetPreferencesChangedListener(ApplyPreferences);
    gameRunner.GetMovementManager().SetWallSlide(config.mGame.mWallSlide);

    // Wire up the zone loader to the GUI manager
    guiManager.SetZoneLoader(&gameRunner);

    bool imGuiInitialised = false;

    Graphics::Light light{
        .mDirection =     glm::vec3{.0, -.25,  .00},
        .mAmbientColor =  glm::vec3{.5,  .5,   .5 },
        .mDiffuseColor =  glm::vec3{ 1,  .85,  .87},
        .mSpecularColor = glm::vec3{.2,  .2,   .2 },
        .mFogStrength = 0.0005f,
        .mFogColor =      glm::vec3{.15, .31,  .36}
    };

    const auto GetRenderCamera = [&]() -> const Camera& {
        if (guiManager.InMainView() && gameRunner.mGameState.GetOverheadView())
        {
            return viewCamera;
        }
        return partyCamera;
    };

    // This frame's light levels and sky (see Celestial::ComputeFrameLighting)
    auto frameLighting = Celestial::FrameLighting{};
    // The cloud dome over the current zone, worked out when the zone changes
    auto cloudDomeZone = std::optional<unsigned>{};
    auto cloudDome = std::optional<Celestial::CloudDome>{};

    const auto UpdateLightCamera = [&]{
        // Centre the shadow map ahead of the camera instead of on it, so its
        // resolution goes to what is in view rather than what is behind.
        constexpr auto sShadowAhead = 100.0f;
        const auto& camera = GetRenderCamera();
        auto forward = camera.GetDirection();
        forward.y = 0;
        if (glm::length(forward) > 0.0001f) forward = glm::normalize(forward);
        auto centre = camera.GetNormalisedPosition() + sShadowAhead * forward;

        const auto lightDir = glm::normalize(light.mDirection);
        const auto diff = -lightDir;
        const auto horizDistance = glm::sqrt((diff.x * diff.x) + (diff.z * diff.z));
        const auto yAngle = -glm::atan(diff.y / horizDistance);
        const auto xAngle = glm::atan(diff.x, diff.z) - ((180.0f / 360.0f) * (2 * 3.141592)) ;
        lightCamera.SetAngle(glm::vec2{xAngle, yAngle});

        // Snap the centre to whole shadow map texels, so shadow edges stay
        // put instead of crawling while the camera moves
        constexpr auto texelSize = 400.0f / static_cast<float>(sShadowDim);
        const auto right = glm::normalize(lightCamera.GetRight());
        const auto up = glm::normalize(lightCamera.GetUp());
        const auto r = glm::dot(centre, right);
        const auto u = glm::dot(centre, up);
        centre += right * (std::floor(r / texelSize) * texelSize - r);
        centre += up * (std::floor(u / texelSize) * texelSize - u);

        // The shadow camera starts this far back along the light. Its depth
        // range (1 to 1000) has to take in everything that can throw a shadow
        // into the square: with the square ahead of the camera, trees behind
        // the party lie far up the light ray (100 cut them off when the sun
        // was behind the party).
        constexpr auto sShadowBack = 450.0f;
        lightCamera.SetPosition((centre - sShadowBack * lightDir) * BAK::gWorldScale);
    };

    auto InputAllowed = [&]{
        return (guiManager.InMainView() || guiManager.InCombatView())
            && !gameRunner.InputDisabled();
    };
    // Walking, turning and tilting: only in the main view, and not during
    // a fade. The combat view is a fixed camera on the battle grid; it
    // borrows the party camera and is set up before the fade to it, so a
    // held key or mouselook used to move it until the combat screen came.
    auto MovementAllowed = [&]{
        return guiManager.InMainView() && !guiManager.IsFading()
            && !gameRunner.InputDisabled();
    };

    // The main view showing the 3D world (not the overhead map, no
    // bookmark question over it)
    auto InMainWorldView = [&]{
        return guiManager.InMainView()
            && !gameRunner.mGameState.GetOverheadView()
            && !guiManager.GetMainView().IsShowingPopup();
    };
    auto IsInViewport = [&](glm::vec2 guiPos){
        return guiPos.x >= zoneViewport.mX && guiPos.x < zoneViewport.mX + zoneViewport.mWidth
            && guiPos.y >= zoneViewport.mY && guiPos.y < zoneViewport.mY + zoneViewport.mHeight;
    };

    auto ShiftHeld = [&]{
        return glfwGetKey(window.get(), GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS
            || glfwGetKey(window.get(), GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
    };

    Graphics::InputHandler inputHandler{};

    // Escape closes the screen on top (inventory, chest, camp, ...) and
    // goes back to where you were. In the main view it opens the options
    // menu, like in the original game.
    static_assert(Gui::sKeyEscape == GLFW_KEY_ESCAPE);
    inputHandler.BindPressed(GLFW_KEY_ESCAPE, [&]{
        // Ctrl+Esc: quit (the original's "quit to DOS")
        if (inputHandler.GetPressedModifiers() & GLFW_MOD_CONTROL)
        {
            glfwSetWindowShouldClose(window.get(), GLFW_TRUE);
            return;
        }
        if (guiManager.InMainView())
        {
            if (!gameRunner.InputDisabled())
            {
                guiManager.EnterMainMenu(true);
            }
        }
        else if (root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_ESCAPE}))
        {
            ;
        }
    });

    // Cmd+Q (Ctrl+Q elsewhere) quits
    inputHandler.BindPressed(GLFW_KEY_Q, [&]{
        // Modifiers as reported with this key press; glfwGetKey can give
        // stale results for them because sticky keys are enabled
#if defined(__APPLE__)
        constexpr auto quitModifier = GLFW_MOD_SUPER;
#else
        constexpr auto quitModifier = GLFW_MOD_CONTROL;
#endif
        if (inputHandler.GetPressedModifiers() & quitModifier)
        {
            glfwSetWindowShouldClose(window.get(), GLFW_TRUE);
        }
    });
    // Page Up / Page Down zoom the overhead map out / in (Quick Reference card)
    inputHandler.BindPressed(GLFW_KEY_PAGE_UP, [&]{
        if (guiManager.InMainView() && gameRunner.mGameState.GetOverheadView())
            gameRunner.ZoomOut();
    });
    inputHandler.BindPressed(GLFW_KEY_PAGE_DOWN, [&]{
        if (guiManager.InMainView() && gameRunner.mGameState.GetOverheadView())
            gameRunner.ZoomIn();
    });
    // F5 / F9: save / restore the bookmark (handled by the travel screen)
    inputHandler.BindPressed(GLFW_KEY_F5, [&]{ (void) root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_F5}); });
    // Water debug view: off, depth and sea, flow
    int waterDebug = 0;
    inputHandler.BindPressed(GLFW_KEY_F7, [&]{ waterDebug = (waterDebug + 1) % 3; });
    inputHandler.BindPressed(GLFW_KEY_F9, [&]{ (void) root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_F9}); });
    inputHandler.Bind(GLFW_KEY_UP,   [&]{
        if (MovementAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = true;
            gameRunner.GetMovementManager().MoveForward(strafe);
        }
    });
    inputHandler.Bind(GLFW_KEY_DOWN, [&]{
        if (MovementAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = true;
            gameRunner.GetMovementManager().MoveBackward(strafe);
        }});
    // Sideways steps: running with Shift like forward and back
    const auto StepSideways = [&](bool right)
    {
        auto& movement = gameRunner.GetMovementManager();
        movement.SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
        if (right) movement.MoveRight();
        else movement.MoveLeft();
    };
    inputHandler.Bind(GLFW_KEY_LEFT, [&]{ if (MovementAllowed()) StepSideways(false); });
    inputHandler.Bind(GLFW_KEY_RIGHT,[&]{ if (MovementAllowed()) StepSideways(true); });

    inputHandler.Bind(GLFW_KEY_W, [&]{
        if (MovementAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            // Level with the ground also when the view is tilted
            auto strafe = mouselook.IsEnabled();
            gameRunner.GetMovementManager().MoveForward(strafe);
        }});
    inputHandler.Bind(GLFW_KEY_A, [&]{ if (MovementAllowed()) StepSideways(false); });
    inputHandler.Bind(GLFW_KEY_D, [&]{
        // Not when pressed with Cmd/Ctrl: Cmd+D toggles the debug windows.
        // The modifiers reported with the last key press, not glfwGetKey:
        // a Cmd release that the game never saw (e.g. a screenshot shortcut
        // took it) would otherwise block D for good.
        const auto modifierHeld = inputHandler.GetPressedModifiers()
            & (GLFW_MOD_SUPER | GLFW_MOD_CONTROL);
        if (MovementAllowed() && !modifierHeld) StepSideways(true); });
    inputHandler.Bind(GLFW_KEY_S, [&]{
        if (MovementAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            // Level with the ground also when the view is tilted
            auto strafe = mouselook.IsEnabled();
            gameRunner.GetMovementManager().MoveBackward(strafe);
        }});
    inputHandler.Bind(GLFW_KEY_Q, [&]{
        if (MovementAllowed())
        {
            cameraPtr->SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            cameraPtr->RotateLeft();
        }});
    inputHandler.Bind(GLFW_KEY_E, [&]{ 
        if (MovementAllowed())
        {
            cameraPtr->SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            cameraPtr->RotateRight();
        }});
    inputHandler.Bind(GLFW_KEY_X, [&]{ if (MovementAllowed()) cameraPtr->RotateVerticalUp(); });
    inputHandler.Bind(GLFW_KEY_Y, [&]{ if (MovementAllowed()) cameraPtr->RotateVerticalDown(); });
    // Cmd+D (Ctrl+D elsewhere): debug windows. Plain I opens the inventory.
    inputHandler.BindPressed(GLFW_KEY_D, [&]{
        if (!(inputHandler.GetPressedModifiers() & (GLFW_MOD_SUPER | GLFW_MOD_CONTROL)))
            return;
        if (!imGuiInitialised)
        {
            ImguiWrapper::Initialise(window.get());
            imGuiInitialised = true;
        }
        showImgui = !showImgui;
    });

    // Mouselook: Cmd (Alt elsewhere) gives the mouse back to the GUI
#if defined(__APPLE__)
    for (const auto key : {GLFW_KEY_LEFT_SUPER, GLFW_KEY_RIGHT_SUPER})
#else
    for (const auto key : {GLFW_KEY_LEFT_ALT, GLFW_KEY_RIGHT_ALT})
#endif
    {
        inputHandler.BindPressed(key, [&]{ mouselook.Release(); });
    }
    // Space: hop (held: hop again on landing)
    inputHandler.Bind(GLFW_KEY_SPACE, [&]{
        if (InMainWorldView() && MovementAllowed())
            gameRunner.GetMovementManager().Hop();
    });
    // C: crouch while held. Bind is polled, so this is reset every frame
    // before the input is handled and set again while the key is down.
    bool crouchHeld = false;
    inputHandler.Bind(GLFW_KEY_C, [&]{ crouchHeld = true; });

    inputHandler.Bind(GLFW_KEY_BACKSPACE,   [&]{ if (root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_BACKSPACE})){ ;} });
    inputHandler.BindCharacter([&](char character){ if(root.OnKeyEvent(Gui::Character{character})){ ;} });

    Graphics::InputHandler::BindKeyboardToWindow(window.get(), inputHandler);
    Graphics::InputHandler::BindMouseToWindow(window.get(), inputHandler);

    // Clicks on the world act on release, and only if the button is let go
    // over the same thing it was pressed on (like a GUI button). The pick is
    // made at the crosshair while mouselook has the mouse.
    struct WorldPress
    {
        unsigned mEntity;
        bool mAtCrosshair;
    };
    std::optional<WorldPress> leftPress{};
    std::optional<WorldPress> rightPress{};
    const auto PickWorld = [&](glm::vec2 clickPos, bool atCrosshair)
    {
        return renderer.GetClickedEntity(atCrosshair ? viewCentreWindow : clickPos);
    };
    const auto PressWorld = [&](glm::vec2 clickPos) -> std::optional<WorldPress>
    {
        if (!InputAllowed())
            return std::nullopt;
        const bool atCrosshair = mouselook.IsCaptured();
        return WorldPress{PickWorld(clickPos, atCrosshair), atCrosshair};
    };
    const auto ReleaseWorld = [&](
        std::optional<WorldPress>& press, glm::vec2 clickPos, bool isRightClick)
    {
        const auto pressed = std::exchange(press, std::nullopt);
        if (!pressed || !InputAllowed()
            || PickWorld(clickPos, pressed->mAtCrosshair) != pressed->mEntity)
        {
            return;
        }
        if (gameRunner.IsGridVisible())
            gameRunner.HandleGridCellClick(pressed->mEntity, isRightClick);
        else if (isRightClick)
            gameRunner.HandleRightClick(pressed->mEntity);
        else
            gameRunner.CheckClickable(pressed->mEntity);
    };

    // F: act on what is under the crosshair, like a left click (on release)
    std::optional<WorldPress> fPress{};
    inputHandler.BindPressed(GLFW_KEY_F, [&]{
        fPress = mouselook.IsCaptured() ? PressWorld(viewCentreWindow) : std::nullopt;
    });
    inputHandler.BindReleased(GLFW_KEY_F, [&]{
        ReleaseWorld(fPress, viewCentreWindow, false);
    });

    inputHandler.BindMouse(
        GLFW_MOUSE_BUTTON_LEFT,
        [&](auto clickPos)
        {
            leftPress.reset();
            if (mouselook.IsCaptured())
            {
                leftPress = PressWorld(clickPos);
                return;
            }
            bool guiHandled = root.OnMouseEvent(
                Gui::LeftMousePress{guiScaleInv * clickPos});
            // A click into the 3D view captures the mouse again
            if (!guiHandled && mouselook.IsEnabled() && InMainWorldView()
                && !gameRunner.InputDisabled() && IsInViewport(guiScaleInv * clickPos))
            {
                mouselook.Capture();
                return;
            }
            if (!guiHandled)
                leftPress = PressWorld(clickPos);
        },
        [&](auto clickPos)
        {
            if (!mouselook.IsCaptured())
            {
                root.OnMouseEvent(
                    Gui::LeftMouseRelease{guiScaleInv * clickPos});
            }
            ReleaseWorld(leftPress, clickPos, false);
        }
    );

    inputHandler.BindMouse(
        GLFW_MOUSE_BUTTON_RIGHT,
        [&](auto clickPos)
        {
            rightPress.reset();
            if (mouselook.IsCaptured())
            {
                rightPress = PressWorld(clickPos);
                return;
            }
            const auto guiHandled = root.OnMouseEvent(
                Gui::RightMousePress{guiScaleInv * clickPos});
            if (!guiHandled)
                rightPress = PressWorld(clickPos);
        },
        [&](auto clickPos)
        {
            if (!mouselook.IsCaptured())
            {
                root.OnMouseEvent(
                    Gui::RightMouseRelease{guiScaleInv * clickPos});
            }
            ReleaseWorld(rightPress, clickPos, true);
        }
    );

    inputHandler.BindMouseMotion(
        [&](auto pos)
        {
            if (mouselook.IsCaptured())
            {
                // Always tracked, applied only while the player may move
                const auto angle = mouselook.Turn(glm::vec2{pos}, partyCamera.GetAngle());
                if (MovementAllowed())
                    partyCamera.SetAngle(angle);
                return;
            }
            root.OnMouseEvent(
                Gui::MouseMove{guiScaleInv * pos});
        }
    );

    inputHandler.BindMouseScroll(
        [&](auto pos)
        {
            // Scroll wheel in the map view: zoom like the map's zoom buttons,
            // one step per notch (trackpads send many small steps, so add up)
            if (guiManager.InMainView()
                && gameRunner.mGameState.GetOverheadView()
                && pos.y != 0)
            {
                static float mapScroll = 0.0f;
                mapScroll += static_cast<float>(pos.y);
                while (mapScroll >= 1.0f) { gameRunner.ZoomIn(); mapScroll -= 1.0f; }
                while (mapScroll <= -1.0f) { gameRunner.ZoomOut(); mapScroll += 1.0f; }
            }
            // Scroll wheel in the 3D view: wider or narrower field of view
            if (guiManager.InMainView()
                && !gameRunner.mGameState.GetOverheadView()
                && pos.y != 0)
            {
                const auto zoom = std::clamp(
                    partyCamera.GetFovZoom() * (1.0f - 0.05f * static_cast<float>(pos.y)),
                    0.6f, 1.8f);
                partyCamera.SetFovZoom(zoom);
                viewCamera.SetFovZoom(zoom);
            }
            root.OnMouseEvent(
                Gui::MouseScroll{guiScaleInv * pos});
        }
    );

    double currentTime = 0;
    double lastTime = 0;
    float deltaTime = 0;
    // Render axes (x east, y up, z south; game units or not) to game axes
    // (x east, y north, z up)
    const auto GameUnits = [](glm::vec3 v){ return glm::vec3{v.x, -v.z, v.y}; };
    auto waterfallVolume = 0.0f;
    auto waterfallPan = 0.0f;
    auto backgroundSounds = BAK::BackgroundSounds{
        config.mAudio.mBackgroundSoundInterval, config.mAudio.mBackgroundSoundGap};

    glfwSetCursorPos(window.get(), width/2, height/2);
    //glfwSetInputMode(window.get(), GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    //glfwSetInputMode(window.get(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glEnable(GL_MULTISAMPLE);  

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    double pointerPosX, pointerPosY;

    bool consoleOpen = true;
    auto console = Console{};
    console.mCamera = &partyCamera;
    console.mGameRunner = &gameRunner;
    console.mGuiManager = &guiManager;
    console.mGameState = &gameState;
    console.ToggleLog();

    // Do this last so we don't blast Imgui's callback hooks
    if (showImgui)
    {
        ImguiWrapper::Initialise(window.get());
        imGuiInitialised = true;
    }

    do
    {
        currentTime = glfwGetTime();

        deltaTime = float(currentTime - lastTime);
        guiManager.OnTimeDelta(currentTime - lastTime);
        gameRunner.OnTimeDelta(currentTime - lastTime);
        lastTime = currentTime;

        gameRunner.SetHoveredEntity(
            renderer.GetHoveredEntity().transform(
                [](auto v){ return BAK::EntityIndex{v}; }));

        cameraPtr->SetDeltaTime(deltaTime);
        if (guiManager.InMainView())
        {
            gameState.SetLocation(cameraPtr->GetGameLocation());
            guiManager.GetMainView().SetHeading(cameraPtr->GetHeading());
        }

        glfwPollEvents();
        if (const auto captured = mouselook.Update(InMainWorldView()))
        {
            glfwSetInputMode(window.get(), GLFW_CURSOR,
                *captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            if (*captured)
            {
                root.HideCursor();
                root.AddChildBack(&crosshairHorizontal);
                root.AddChildBack(&crosshairVertical);
            }
            else
            {
                root.RemoveChild(&crosshairHorizontal);
                root.RemoveChild(&crosshairVertical);
                // Back where the crosshair was
                glfwSetCursorPos(window.get(), viewCentreWindow.x, viewCentreWindow.y);
                root.ShowCursor();
            }
        }
        glfwGetCursorPos(window.get(), &pointerPosX, &pointerPosY);
        if (mouselook.IsCaptured())
        {
            // Hover and picking at the crosshair
            pointerPosX = viewCentreWindow.x;
            pointerPosY = viewCentreWindow.y;
        }
        crouchHeld = false;
        inputHandler.HandleInput(window.get());

        // On-screen movement arrows: keep moving while the mouse button is held
        if (guiManager.InMainView())
        {
            auto& mainView = guiManager.GetMainView();
            if (glfwGetMouseButton(window.get(), GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS)
            {
                mainView.ClearHeldNavigationButton();
            }
            else if (MovementAllowed())
            {
                const auto speedScale = ShiftHeld() ? 3.0f : 1.0f;
                switch (mainView.GetHeldNavigationButton())
                {
                case Gui::NavigationButton::Forward:
                    gameRunner.GetMovementManager().SetSpeedScale(speedScale);
                    gameRunner.GetMovementManager().MoveForward(false);
                    break;
                case Gui::NavigationButton::Backward:
                    gameRunner.GetMovementManager().SetSpeedScale(speedScale);
                    gameRunner.GetMovementManager().MoveBackward(false);
                    break;
                case Gui::NavigationButton::TurnLeft:
                    cameraPtr->SetSpeedScale(speedScale);
                    cameraPtr->RotateLeft();
                    break;
                case Gui::NavigationButton::TurnRight:
                    cameraPtr->SetSpeedScale(speedScale);
                    cameraPtr->RotateRight();
                    break;
                case Gui::NavigationButton::None:
                    break;
                }
            }
        }

        if (guiManager.InMainView())
        {
            gameRunner.GetMovementManager().Update();
            gameRunner.GetMovementManager().SetCrouching(
                crouchHeld && InMainWorldView() && MovementAllowed());
            gameRunner.GetMovementManager().UpdateHeight(deltaTime);
        }

        // The 3D world is only drawn while it can change on screen: in the
        // main view and in combat. Behind menus, dialogs and other screens
        // the game is paused, so the last picture is shown again (much
        // cheaper). It is still drawn if there is no picture yet, or if the
        // view moved since (a teleport or new zone behind a fade).
        const bool viewChanged = gameState.GetGameData().IsLoaded()
            && GetRenderCamera().GetViewMatrix() != lastDrawnView;
        const bool drawWorld = guiManager.InMainView() || guiManager.InCombatView()
            || !postProcess.HasFrame() || viewChanged;
        if (drawWorld && gameState.GetGameData().IsLoaded())
            lastDrawnView = GetRenderCamera().GetViewMatrix();
        if (gameState.GetGameData().IsLoaded())
        {
            // { *** Draw 3D World ***
            gameRunner.UpdateViewCamera();

            glEnable(GL_BLEND);
            glEnable(GL_MULTISAMPLE);  

            // Light, sky and clouds for the time of day in this world:
            // Midkemia, or Timirianya (zone 9)
            const auto zoneNumber = gameRunner.mZoneData
                ? gameRunner.mZoneData->mZoneLabel.GetZoneNumber()
                : 1u;
            const auto& world = Celestial::ForZone(zoneNumber);
            if (!gameRunner.mZoneData)
            {
                cloudDomeZone.reset();
                cloudDome.reset();
            }
            else if (cloudDomeZone != zoneNumber)
            {
                cloudDomeZone = zoneNumber;
                cloudDome = Celestial::CloudDomeForZone(
                    gameRunner.mZoneData->mWorldTiles, world.mCloudSize);
            }
            frameLighting = Celestial::ComputeFrameLighting(Celestial::FrameLightingInput{
                .mWorld = world,
                .mWorldTime = gameState.GetWorldTime().GetTime().mTime,
                .mSeconds = glfwGetTime(),
                .mUnderground = gameRunner.mGameState.IsUnderground(),
                .mSkyTint = gameRunner.mZoneData && world.mUsePaletteTint
                    ? Celestial::PaletteSkyTint(gameRunner.mZoneData->mPalette)
                    : glm::vec3{1},
                .mSnow = Celestial::SnowCover(zoneNumber),
                .mDome = config.mGraphics.mClouds ? cloudDome : std::nullopt,
                .mPhysicalAtmosphere = physicalAtmosphere,
                .mAerialPerspective = config.mGraphics.mAerialPerspective});
            {
                // The fog strength is a setting of its own
                const auto fogStrength = light.mFogStrength;
                light = frameLighting.mLight;
                light.mFogStrength = fogStrength;
            }
            light.mWater = gameRunner.GetWaterField();
            renderer.SetWaterLayers(light.mWater);
            light.mWater.mDebug = waterDebug;
            // (config Game AnimatedWater; the map view stands still)
            light.mWater.mMotion = config.mGame.mAnimatedWater
                && !gameRunner.mGameState.GetOverheadView() ? 1.0f : 0.0f;
            // The shadow map follows this frame's sun (not the last frame's)
            UpdateLightCamera();

            if (drawWorld && gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::OnlyClips)
            {
                gpuTimers.Begin(Graphics::GpuTimers::Shadow);
                // (cleared only, with shadows off in config.json: all lit)
                renderer.BeginDepthMapDraw();
                if (config.mGraphics.mShadows)
                {
                    renderer.DrawDepthMap(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.mSystems->GetRenderables(),
                        lightCamera,
                        &gameRunner.mSystems->GetRenderableGrid(gameRunner.GetZoneRenderData()));
                }
                if (config.mGraphics.mShadows && !gameRunner.mGameState.GetOverheadView())
                {
                    renderer.DrawDepthMap(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.mSystems->GetSprites(),
                        lightCamera,
                        &gameRunner.mSystems->GetSpriteGrid(gameRunner.GetZoneRenderData()));
                }
                renderer.EndDepthMapDraw();
                gpuTimers.End(Graphics::GpuTimers::Shadow);
            }

            glViewport(zoneViewportScreen.x, zoneViewportScreen.y, zoneViewportScreen.z, zoneViewportScreen.w);
            // Black: the sky is drawn separately now, and this clear covers the
            // whole window, so a colour here showed through around full screen
            // pictures such as the book pages
            glClearColor(0, 0, 0, 0);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            if (!drawWorld)
            {
                // Paused behind another screen: the last picture again
                for (auto pass : {Graphics::GpuTimers::Shadow, Graphics::GpuTimers::Sky,
                    Graphics::GpuTimers::Scene, Graphics::GpuTimers::Picking})
                {
                    gpuTimers.Idle(pass);
                }
                gpuTimers.Begin(Graphics::GpuTimers::Post);
                postProcess.RedrawLast(zoneViewportScreen);
            }
            else
            {
                gpuTimers.Begin(Graphics::GpuTimers::Sky);
                // The scene is drawn with a wider view to fill the margin of
                // the post effect image; picking keeps the plain camera
                auto sceneCamera = GetRenderCamera();
                sceneCamera.WidenView(postProcess.GetViewScale());
                renderer.UpdateCloudShadows(light, GetRenderCamera());
                postProcess.BeginScene();
                if (!gameRunner.mGameState.IsUnderground())
                {
                    renderer.DrawSky(sceneCamera, frameLighting.mSky);
                }
                gpuTimers.End(Graphics::GpuTimers::Sky);
                gpuTimers.Begin(Graphics::GpuTimers::Scene);

                if (gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::OnlyClips)
                {
                    renderer.DrawWithShadow(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.mSystems->GetRenderables(),
                        light,
                        lightCamera,
                        sceneCamera,
                        false,
                        gameRunner.IsCombatCameraActive(),
                        &gameRunner.mSystems->GetRenderableGrid(gameRunner.GetZoneRenderData()));
                    renderer.DrawOcean(light, lightCamera, sceneCamera);

                    if (!gameRunner.mGameState.GetOverheadView())
                    {
                        renderer.DrawWithShadow(
                            gameRunner.GetZoneRenderData(),
                            gameRunner.mSystems->GetSprites(),
                            light,
                            lightCamera,
                            sceneCamera,
                            true,
                            false,
                            &gameRunner.mSystems->GetSpriteGrid(gameRunner.GetZoneRenderData()));

                        const auto& dynamicRenderables = gameRunner.mSystems->GetDynamicRenderables();
                        for (const auto& obj : dynamicRenderables)
                        {
                            // A view of one object: no vector built per object per frame
                            renderer.DrawWithShadow(
                                *obj.GetRenderData(),
                                std::span<const DynamicRenderable>{&obj, 1},
                                light,
                                lightCamera,
                                sceneCamera,
                                true);
                        }

                        renderer.DrawText3D(
                            gameRunner.mGlyphStore.GetRenderData(),
                            gameRunner.mSystems->GetTextRenderables(),
                            sceneCamera);
                    }
                    else
                    {
                        glDisable(GL_DEPTH_TEST);
                        renderer.DrawWithShadow(
                            gameRunner.GetMapIconsRenderData(),
                            gameRunner.GetPartyMarker(),
                            light,
                            lightCamera,
                            sceneCamera,
                            false);
                        glEnable(GL_DEPTH_TEST);
                    }
                }

                if (gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::Vanilla)
                {
                    renderer.DrawWithShadow(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.GetClipRenderables(),
                        light,
                        lightCamera,
                        sceneCamera,
                        false);
                }

                // God rays: where the sun is on the screen, strongest with the
                // sun in view, fading as it leaves the screen and with the
                // direct sunlight (none at night or underground)
                auto effects = Graphics::PostProcess::Effects{};
                auto& godRays = effects.mGodRays;
                const auto& camera = sceneCamera;
                const auto sunClip = camera.GetProjectionMatrix() * camera.GetViewMatrix()
                    * glm::vec4{frameLighting.mSky.mSunDirection, 0.0f};
                if (sunClip.w > 0.0f && !gameRunner.mGameState.IsUnderground())
                {
                    godRays.mSunPosition = glm::vec2{sunClip} / sunClip.w * 0.5f + 0.5f;
                    const auto outside = std::max(
                        std::max(-godRays.mSunPosition.x, godRays.mSunPosition.x - 1.0f),
                        std::max(-godRays.mSunPosition.y, godRays.mSunPosition.y - 1.0f));
                    godRays.mStrength = config.mGraphics.mGodRays * frameLighting.mDirectLight
                        * (1.0f - glm::smoothstep(0.0f, 0.4f, outside));
                }
                // Ambient occlusion: darker where things meet (objects on the
                // ground, corners); none in the map view from above
                effects.mAmbientOcclusion.mProjection = camera.GetProjectionMatrix();
                effects.mAmbientOcclusion.mStrength =
                    gameRunner.mGameState.GetOverheadView() ? 0.0f : config.mGraphics.mAmbientOcclusion;
                if (config.mGraphics.mColorGrading)
                {
                    effects.mGrade = Celestial::GradeFor(
                        world, frameLighting.mSunHeight, frameLighting.mDayAmount);
                }
                gpuTimers.End(Graphics::GpuTimers::Scene);
                gpuTimers.Begin(Graphics::GpuTimers::Post);
                postProcess.EndScene(effects, zoneViewportScreen);
            }
        }

        gpuTimers.End(Graphics::GpuTimers::Post);

        if (gameState.GetGameData().IsLoaded() && drawWorld)
        {
            gpuTimers.Begin(Graphics::GpuTimers::Picking);
            renderer.SetPickPosition({pointerPosX, pointerPosY});
            glDisable(GL_BLEND);
            glDisable(GL_MULTISAMPLE);

            if (gameRunner.mCombatManager.IsCombatActive())
            {
                auto emptyRenderables = std::vector<Renderable>{};
                auto emptyDynamicRenderables = std::vector<DynamicRenderable>{};
                renderer.DrawForPicking(
                    gameRunner.GetZoneRenderData(),
                    gameRunner.mGridCellRenderables,
                    emptyRenderables,
                    emptyDynamicRenderables,
                    GetRenderCamera());
            }
            else
            {
                renderer.DrawForPicking(
                    gameRunner.GetZoneRenderData(),
                    gameRunner.mSystems->GetRenderables(),
                    gameRunner.mSystems->GetSprites(),
                    gameRunner.mSystems->GetDynamicRenderables(),
                    GetRenderCamera(),
                    gameRunner.IsCombatCameraActive(),
                    &gameRunner.mSystems->GetRenderableGrid(gameRunner.GetZoneRenderData()),
                    &gameRunner.mSystems->GetSpriteGrid(gameRunner.GetZoneRenderData()));
            }
            renderer.StartPickReadback({pointerPosX, pointerPosY});
            gpuTimers.End(Graphics::GpuTimers::Picking);

            glEnable(GL_BLEND);
            glEnable(GL_MULTISAMPLE);
        }

        //// { *** Draw 2D GUI ***
        gpuTimers.Begin(Graphics::GpuTimers::Gui);
        guiRenderer.RenderGui(&root);
        gpuTimers.End(Graphics::GpuTimers::Gui);
        const auto drawStats = renderer.TakeStats();

        // { *** IMGUI START ***
        if (showImgui)
        {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            ShowLightGui(light);
            ShowClipDisplayGui(gameRunner);

            ShowCameraGui(partyCamera);
            console.Draw("Console", &consoleOpen);

            ImGui::Begin("Frame timings");
            ImGui::Text("Per pass (ms)      GPU    CPU");
            for (unsigned p = 0; p < Graphics::GpuTimers::PassCount; p++)
            {
                const auto pass = static_cast<Graphics::GpuTimers::Pass>(p);
                ImGui::Text("  %-12s  %6.2f %6.2f",
                    Graphics::GpuTimers::sNames[p].data(),
                    gpuTimers.GetMs(pass),
                    gpuTimers.GetCpuMs(pass));
            }
            ImGui::Text("  %-12s  %6.2f", "GPU total", gpuTimers.GetTotalMs());
            ImGui::Text("Objects drawn / culled:");
            ImGui::Text("  Shadow map   %5u / %5u", drawStats.mShadow.mDrawn, drawStats.mShadow.mCulled);
            ImGui::Text("  Scene        %5u / %5u", drawStats.mScene.mDrawn, drawStats.mScene.mCulled);
            ImGui::Text("  Picking      %5u / %5u", drawStats.mPick.mDrawn, drawStats.mPick.mCulled);
            ImGui::Text("Frame time: %6.2f ms (%.0f fps)", cpuFrameMs, cpuFrameMs > 0 ? 1000.0 / cpuFrameMs : 0.0);
            ImGui::End();
        }

        // The roar of the nearest waterfall, from its side (silent in menus,
        // in combat and in the map view)
        {
            auto volume = 0.0f;
            auto pan = 0.0f;
            const auto nearest = InMainWorldView() && !gameRunner.mGameState.GetOverheadView()
                ? gameRunner.GetWaterfalls().Nearest(GameUnits(partyCamera.GetPosition()))
                : std::nullopt;
            if (nearest)
            {
                const auto here = GameUnits(partyCamera.GetPosition());
                volume = static_cast<float>(config.mAudio.mWaterfallVolume)
                    * Game::WaterfallLoudness(glm::distance(*nearest, here));
                const auto towards = *nearest - here;
                const auto right = GameUnits(partyCamera.GetRight());
                if (glm::length(glm::vec2{towards}) > 1.0f)
                    pan = glm::dot(glm::normalize(glm::vec2{towards}), glm::normalize(glm::vec2{right}));
            }
            if (std::abs(volume - waterfallVolume) > 0.005f || std::abs(pan - waterfallPan) > 0.02f)
            {
                waterfallVolume = volume;
                waterfallPan = pan;
                AudioA::GetAudioManager().SetWaterfall(volume, pan);
            }
        }

        if (guiManager.InMainView() && !guiManager.GetCombatSequenceActive())
        {
            gameRunner.RunGameUpdate(config.mGame.mAdvanceTime);
            if (config.mAudio.mEnableBackgroundSounds)
            {
                backgroundSounds.Update(gameRunner.mGameState, deltaTime);
            }
        }

        if (showImgui && gameRunner.mActiveEncounter)
        {
            ImGui::Begin("Encounter");
            std::stringstream ss{};
            ss << "Encounter: " << *gameRunner.mActiveEncounter << std::endl;
            ImGui::TextWrapped(ss.str().c_str());
            ImGui::End();
            
            const auto& encounter = gameRunner.mActiveEncounter->GetEncounter();
            std::visit(
                overloaded{
                    [&](const BAK::Encounter::GDSEntry& gds){
                        ShowDialogGui(
                            gds.mEntryDialog,
                            BAK::DialogStore::Get());
                    },
                    [&](const BAK::Encounter::Block& e){
                        ShowDialogGui(
                            e.mDialog,
                            BAK::DialogStore::Get());
                    },
                    [&](const BAK::Encounter::Combat& e){
                        ShowDialogGui(
                            e.mEntryDialog,
                            BAK::DialogStore::Get());
                    },
                    [&](const BAK::Encounter::Dialog& e){
                        ShowDialogGui(
                            e.mDialog,
                            BAK::DialogStore::Get());
                    },
                    [](const BAK::Encounter::EventFlag&){
                    },
                    [&](const BAK::Encounter::Zone& e){
                        ShowDialogGui(
                            e.mDialog,
                            BAK::DialogStore::Get());
                    },
                },
                encounter);
        }

        if (showImgui)
        {
            ImguiWrapper::Draw(window.get());
        }

        if (showImgui)
        {
            auto& io = ImGui::GetIO();
            if (io.WantCaptureKeyboard || io.WantCaptureMouse)
            {
                inputHandler.SetHandleInput(false);
            }
            else
            {
                inputHandler.SetHandleInput(true);
            }
        }
        else
        {
            inputHandler.SetHandleInput(true);
        }

        // *** IMGUI END *** }
     
        glfwSwapBuffers(window.get());
        {
            const double now = glfwGetTime();
            const double ms = (now - lastFrameTime) * 1000.0;
            lastFrameTime = now;
            cpuFrameMs = cpuFrameMs == 0 ? ms : cpuFrameMs * 0.95 + ms * 0.05;
        }
    }
    while (glfwWindowShouldClose(window.get()) == 0);

    // Keep field of view and tilt for the next start
    if (!gLoadedConfigPath.empty())
    {
        auto pitch = partyCamera.GetAngle().y;
        if (pitch > glm::pi<float>()) pitch -= 2.0f * glm::pi<float>();
        const auto Format = [](double v){
            auto ss = std::ostringstream{};
            ss << std::fixed << std::setprecision(3) << v;
            return ss.str();
        };
        Config::SaveGameSetting(gLoadedConfigPath, "FovZoom", Format(partyCamera.GetFovZoom()));
        // With mouselook the tilt is wherever the player last looked
        if (!mouselook.IsEnabled())
            Config::SaveGameSetting(gLoadedConfigPath, "CameraPitch", Format(glm::degrees(pitch)));
    }

    if (showImgui)
    {
        ImguiWrapper::Shutdown();
    }

    if (logFileStream && logFileStream->is_open())
    {
        logFileStream->close();
    }

    return 0;
}

#include "app/celestial.hpp"
#include "app/config.hpp"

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
#include <iomanip>
#include <limits>
#include <span>
#include <sstream>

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

// Brightness of the light shafts from the sun (0 = off)
static constexpr auto sGodRayStrength = 3.0f;
// How much the ambient occlusion darkens corners and contact points (0 = off)
static constexpr auto sAmbientOcclusionStrength = 0.8f;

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
    auto postProcess = Graphics::PostProcess{
        zoneViewportScreen.z, zoneViewportScreen.w, std::max(windowSamples, 1)};
    // View of the last drawn 3D picture (see drawWorld)
    auto lastDrawnView = glm::mat4{0.0f};

    Game::GameRunner gameRunner{
        partyCamera,
        viewCamera,
        gameState,
        guiManager,
        config.mGraphics.mDebugRenderEncounters,
        config.mGame.mCombatSpeed,
        config.mGame.mNonRotatingMap};

    gameRunner.GetMovementManager().SetClipEnabled(config.mGame.mClipEnabled);

    // Remember the map orientation chosen in the game (click on the compass)
    gameRunner.SetNonRotatingMapChangedCallback([](bool nonRotatingMap){
        if (gLoadedConfigPath.empty())
        {
            Logging::LogWarn("main3d") << "No config file loaded, map orientation not saved\n";
            return;
        }
        Config::SaveNonRotatingMap(gLoadedConfigPath, nonRotatingMap);
    });

    // Apply the player's preferences (KRONDOR.CFG): now, and again
    // whenever they are changed on the preferences screen
    const auto ApplyPreferences = [&](const BAK::Preferences& prefs)
    {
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

    bool useLightCamera = false;
    const auto GetRenderCamera = [&]() -> const Camera& {
        if (useLightCamera)
        {
            return lightCamera;
        }
        if (guiManager.InMainView() && gameRunner.mGameState.GetOverheadView())
        {
            return viewCamera;
        }
        return partyCamera;
    };

    glm::vec3 skySunDirection{0, 1, 0};
    float skyBrightness = 1.0f;
    std::vector<Graphics::Renderer::SkyBody> skyBodies{};
    float moonLight = 0.0f;
    float skyAngle = 0.0f;
    glm::vec3 companionDirection{0, 1, 0};

    // Each zone's palette holds its sky colours at indices 232 to 238. All
    // Midkemian zones share Krondor's blue; the sky is tinted by how the
    // zone's sky hue differs from zone 1's (none for the Midkemian zones).
    const auto ZoneSkyTint = [](const BAK::Palette& palette) -> glm::vec3 {
        // Average of indices 232 to 238 in Z01.PAL, as 8 bit colour
        constexpr auto zone1Sky = glm::vec3{13.4f, 89.7f, 133.7f} / 255.0f;
        auto zoneSky = glm::vec3{0};
        for (unsigned i = 232; i <= 238; ++i)
            zoneSky += glm::vec3{palette.GetColor(i)};
        zoneSky /= 7.0f;
        if (glm::length(zoneSky) < 0.01f) return glm::vec3{1};
        const auto ratio = (zoneSky / glm::length(zoneSky))
            / (zone1Sky / glm::length(zone1Sky));
        // Keep the physical sky recognisable: limit and soften the shift
        return glm::vec3{1} + 0.7f * (glm::clamp(ratio, glm::vec3{0.5f}, glm::vec3{2.0f}) - glm::vec3{1});
    };
    glm::vec3 skyTint{1};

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

        lightCamera.SetPosition((centre - 100.0f * lightDir) * BAK::gWorldScale);
    };

    auto InputAllowed = [&]{
        return (guiManager.InMainView() || guiManager.InCombatView())
            && !gameRunner.InputDisabled();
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
    inputHandler.BindPressed(GLFW_KEY_G, [&]{
        if (glfwGetKey(window.get(), GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS
            || glfwGetKey(window.get(), GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS)
        {
            if (guiManager.InMainView()) useLightCamera = false;
        }
        else
        {
            gameRunner.ToggleDisplayAllCells();
        }
    });
    inputHandler.Bind(GLFW_KEY_H,     [&]{ if (guiManager.InMainView()) useLightCamera = true; });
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
    inputHandler.BindPressed(GLFW_KEY_F9, [&]{ (void) root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_F9}); });
    inputHandler.Bind(GLFW_KEY_UP,   [&]{
        if (InputAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = true;
            gameRunner.GetMovementManager().MoveForward(strafe);
        }
    });
    inputHandler.Bind(GLFW_KEY_DOWN, [&]{
        if (InputAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = true;
            gameRunner.GetMovementManager().MoveBackward(strafe);
        }});
    inputHandler.Bind(GLFW_KEY_LEFT, [&]{ if (InputAllowed()){gameRunner.GetMovementManager().MoveLeft();}});
    inputHandler.Bind(GLFW_KEY_RIGHT,[&]{ if (InputAllowed()){gameRunner.GetMovementManager().MoveRight();}});

    inputHandler.Bind(GLFW_KEY_W, [&]{
        if (InputAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = false;
            gameRunner.GetMovementManager().MoveForward(strafe);
        }});
    inputHandler.Bind(GLFW_KEY_A, [&]{ if (InputAllowed()){gameRunner.GetMovementManager().MoveLeft();}});
    inputHandler.Bind(GLFW_KEY_D, [&]{
        // Not while Cmd/Ctrl is held: Cmd+D toggles the debug windows
        const auto modifierHeld =
            glfwGetKey(window.get(), GLFW_KEY_LEFT_SUPER) == GLFW_PRESS
            || glfwGetKey(window.get(), GLFW_KEY_RIGHT_SUPER) == GLFW_PRESS
            || glfwGetKey(window.get(), GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS
            || glfwGetKey(window.get(), GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
        if (InputAllowed() && !modifierHeld){gameRunner.GetMovementManager().MoveRight();}});
    inputHandler.Bind(GLFW_KEY_S, [&]{
        if (InputAllowed())
        {
            gameRunner.GetMovementManager().SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            auto strafe = false;
            gameRunner.GetMovementManager().MoveBackward(strafe);
        }});
    inputHandler.Bind(GLFW_KEY_Q, [&]{
        if (InputAllowed())
        {
            cameraPtr->SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            cameraPtr->RotateLeft();
        }});
    inputHandler.Bind(GLFW_KEY_E, [&]{ 
        if (InputAllowed())
        {
            cameraPtr->SetSpeedScale(ShiftHeld() ? 3.0f : 1.0f);
            cameraPtr->RotateRight();
        }});
    inputHandler.Bind(GLFW_KEY_Z, [&]{ if (InputAllowed()) cameraPtr->StrafeUp(); });
    inputHandler.Bind(GLFW_KEY_V, [&]{ if (InputAllowed()) cameraPtr->StrafeDown(); });
    inputHandler.Bind(GLFW_KEY_X, [&]{ if (InputAllowed()) cameraPtr->RotateVerticalUp(); });
    inputHandler.Bind(GLFW_KEY_Y, [&]{ if (InputAllowed()) cameraPtr->RotateVerticalDown(); });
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

    inputHandler.Bind(GLFW_KEY_BACKSPACE,   [&]{ if (root.OnKeyEvent(Gui::KeyPress{GLFW_KEY_BACKSPACE})){ ;} });
    inputHandler.BindCharacter([&](char character){ if(root.OnKeyEvent(Gui::Character{character})){ ;} });

    Graphics::InputHandler::BindKeyboardToWindow(window.get(), inputHandler);
    Graphics::InputHandler::BindMouseToWindow(window.get(), inputHandler);

    inputHandler.BindMouse(
        GLFW_MOUSE_BUTTON_LEFT,
        [&](auto clickPos)
        {
            bool guiHandled = root.OnMouseEvent(
                Gui::LeftMousePress{guiScaleInv * clickPos});
            if (!guiHandled && InputAllowed())
            {
                const auto clickedId = renderer.GetClickedEntity(clickPos);
                if (gameRunner.IsGridVisible())
                {
                    gameRunner.HandleGridCellClick(clickedId, false);
                }
                else
                {
                    gameRunner.CheckClickable(clickedId);
                }
            }
        },
        [&](auto clickPos)
        {
            root.OnMouseEvent(
                Gui::LeftMouseRelease{guiScaleInv * clickPos});
        }
    );

    inputHandler.BindMouse(
        GLFW_MOUSE_BUTTON_RIGHT,
        [&](auto click)
        {
            auto guiHandled = root.OnMouseEvent(
                Gui::RightMousePress{guiScaleInv * click});
            if (!guiHandled && InputAllowed())
            {
                const auto clickedId = renderer.GetClickedEntity(click);
                if (gameRunner.IsGridVisible())
                {
                    gameRunner.HandleGridCellClick(clickedId, true);
                }
                else
                {
                    gameRunner.HandleRightClick(clickedId);
                }
            }
        },
        [&](auto click)
        {
            root.OnMouseEvent(
                Gui::RightMouseRelease{guiScaleInv * click});
        }
    );

    inputHandler.BindMouseMotion(
        [&](auto pos)
        {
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
        glfwGetCursorPos(window.get(), &pointerPosX, &pointerPosY);
        inputHandler.HandleInput(window.get());

        // On-screen movement arrows: keep moving while the mouse button is held
        if (guiManager.InMainView())
        {
            auto& mainView = guiManager.GetMainView();
            if (glfwGetMouseButton(window.get(), GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS)
            {
                mainView.ClearHeldNavigationButton();
            }
            else if (InputAllowed())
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
            UpdateLightCamera();

            glEnable(GL_BLEND);
            glEnable(GL_MULTISAMPLE);  

            double bakTimeOfDay = (gameState.GetWorldTime().GetTime().mTime % 43200);
            auto twoPi = std::numbers::pi_v<double> * 2.0;
            // light starts at 6 after midnight
            auto sixHours = 7200.0;
            auto beginDay = bakTimeOfDay - sixHours;
            bool isNight = bakTimeOfDay < 7200 || bakTimeOfDay > 36000;
            // The sun crosses the sky in a real arc, like in spring: it rises
            // due east, stands in the south at noon (as high as 90 degrees
            // minus the world's sun tilt) and sets due west. The arc is a
            // circle tilted towards the south (+z) by that angle.
            const auto& sunWorld = Celestial::ForZone(gameRunner.mZoneData
                ? gameRunner.mZoneData->mZoneLabel.GetZoneNumber() : 1u);
            const auto sunArc = beginDay * (twoPi / (28800 * 2));
            const auto sunTilt = static_cast<double>(sunWorld.mSunTilt);
            // Towards the sun, true position (below the horizon at night)
            const auto trueSun = glm::vec3{
                std::cos(sunArc),
                std::sin(sunArc) * std::cos(sunTilt),
                std::sin(sunArc) * std::sin(sunTilt)};
            // For the lighting the sun stays at least 10 degrees high, so
            // slopes never get grazing light with long, jagged shadows
            auto lightSun = trueSun;
            constexpr auto sMinLightHeight = 0.17365f; // sin 10 degrees
            if (lightSun.y < sMinLightHeight)
            {
                auto flat = glm::vec2{lightSun.x, lightSun.z};
                flat = glm::length(flat) > 1e-4f ? glm::normalize(flat) : glm::vec2{1, 0};
                const auto across = std::sqrt(1.0f - sMinLightHeight * sMinLightHeight);
                lightSun = glm::vec3{flat.x * across, sMinLightHeight, flat.y * across};
            }
            // Day and night blend smoothly with the sun's true height
            // (sine of its elevation, below 0 under the horizon) instead of
            // switching at 6:00 and 20:00:
            //  - direct sunlight fades in and out around sunrise and sunset
            //  - the light from the sky never drops below a twilight level
            //    while the sun is up, and crossfades to moonlight while the
            //    sun sinks to about 12 degrees below the horizon
            const auto sunHeight = static_cast<float>(std::sin(sunArc));
            const auto sunY = trueSun.y;
            const auto directLight = glm::smoothstep(-0.02f, 0.12f, sunY);
            const auto dayAmount = glm::smoothstep(-0.2f, 0.0f, sunY);
            const auto nightAmount = 1.0f - dayAmount;
            constexpr auto sTwilight = 0.22f;

            // x points east. Morning light travels west (-x), so the sun
            // rises in the east and sets in the west. (Once the sun is down
            // there is no direct light, the direction no longer matters.)
            light.mDirection = sunY < -0.05f
                ? glm::vec3{-std::cos(sunArc), .1, 0}
                : -lightSun;
            // Daylight level (scales the sky, fog and direct light)
            float ambient = std::max(sunHeight, sTwilight) * dayAmount;

            // How far the sky has turned: 0 at sunrise, pi at sunset, 2 pi
            // at the next sunrise (the night is shorter than the day)
            skyAngle = static_cast<float>(isNight
                ? std::numbers::pi + std::numbers::pi
                    * std::fmod(bakTimeOfDay - 36000.0 + 43200.0, 43200.0) / 14400.0
                : std::numbers::pi * beginDay / 28800.0);

            // Sun position for the sky, with its true height
            skySunDirection = trueSun;

            // This world's sky: Midkemia, or Timirianya (zone 9)
            const auto zoneNumber = gameRunner.mZoneData
                ? gameRunner.mZoneData->mZoneLabel.GetZoneNumber()
                : 1u;
            const auto& world = Celestial::ForZone(zoneNumber);
            const double days = gameState.GetWorldTime().GetTime().mTime / 43200.0;
            skyBodies = Celestial::PlaceBodies(world, days, skyAngle, skySunDirection, moonLight);
            companionDirection = Celestial::CompanionDirection(skySunDirection, days);

            // Moonlight: cool and blue, no shadows at night, dimmer than the
            // twilight before it. Harsher light under a hotter sun: darker
            // shade by day.
            const auto moonAmbient = (0.03f + 0.07f * moonLight) * world.mNightTint;
            light.mAmbientColor = glm::mix(
                moonAmbient,
                glm::vec3{std::max(sunHeight, sTwilight) * world.mAmbientScale},
                dayAmount);
            light.mDiffuseColor = ambient * directLight * glm::vec3{
                1.,
                std::sin(beginDay * (twoPi / (57600 * 2))),
                std::sin(beginDay * (twoPi / (57600 * 2)))
            };
            // Harsher light under a hotter sun: cooler direct light
            light.mDiffuseColor *= world.mDaylightTint * (2.0f - world.mAmbientScale);
            if (world.mDuskStrength > 0.0f)
            {
                // Blood red light on the land while the sun is low
                const auto low = (1.0f - glm::smoothstep(0.0f, 0.4f, skySunDirection.y))
                    * (1.0f - nightAmount);
                const auto red = glm::vec3{1.0f, 0.45f, 0.35f};
                light.mDiffuseColor *= glm::mix(glm::vec3{1.0f}, red, low);
                light.mAmbientColor *= glm::mix(glm::vec3{1.0f}, red, low * 0.7f);
            }
            // Heat shimmer at midday
            light.mHeatShimmer = world.mHeatShimmer
                * glm::smoothstep(0.3f, 0.7f, skySunDirection.y);
            light.mTime = static_cast<float>(glfwGetTime());

            // Clouds: the cover changes from day to day, the wind moves them.
            // Their shadows fade out with the sun and are off at night and
            // underground.
            light.mCloudCover = Celestial::CloudCover(world, days);
            if (gameRunner.mZoneData)
            {
                // The zone's extent from its tiles (64000 game units each,
                // world x = game x / 100, world z = -game y / 100)
                auto lo = glm::vec2{std::numeric_limits<float>::max()};
                auto hi = glm::vec2{std::numeric_limits<float>::lowest()};
                for (const auto& tile : gameRunner.mZoneData->mWorldTiles.GetTiles())
                {
                    const auto t = glm::vec2{tile.GetTile()} * (BAK::gTileSize / BAK::gWorldScale);
                    const auto size = BAK::gTileSize / BAK::gWorldScale;
                    lo = glm::min(lo, glm::vec2{t.x, -(t.y + size)});
                    hi = glm::max(hi, glm::vec2{t.x + size, -t.y});
                }
                if (lo.x <= hi.x)
                {
                    const auto dome = Celestial::MakeCloudDome(lo, hi, world.mCloudSize);
                    light.mDomeCentre = dome.mCentre;
                    light.mDomeRadii = dome.mRadii;
                    light.mCloudScale = dome.mCloudScale;
                    // Wind in proportion to the cloud size, so the clouds
                    // seem to move at the same speed on any dome
                    light.mCloudOffset = -world.mWind * light.mTime * (dome.mCloudScale / 250.0f);
                }
            }
            light.mCloudShadow = gameRunner.mGameState.IsUnderground()
                ? 0.0f
                : glm::smoothstep(0.05f, 0.25f, sunY);

            light.mSpecularColor = ambient * directLight * glm::vec3{
                1.,
                std::sin(beginDay * (twoPi / (57600 * 2))),
                std::sin(beginDay * (twoPi / (57600 * 2)))
            };
            // Distance haze has the colour of the horizon (seen side on to
            // the sun), so far hills fade into the sky
            skyBrightness = std::sqrt(std::clamp(ambient, 0.0f, 1.0f));
            skyTint = gameRunner.mZoneData && world.mUsePaletteTint
                ? ZoneSkyTint(gameRunner.mZoneData->mPalette)
                : glm::vec3{1};
            light.mFogColor = glm::min(
                Celestial::HorizonColor(world, skySunDirection, skyBrightness) * skyTint,
                glm::vec3{1});

            if (drawWorld && gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::OnlyClips)
            {
                gpuTimers.Begin(Graphics::GpuTimers::Shadow);
                renderer.BeginDepthMapDraw();
                renderer.DrawDepthMap(
                    gameRunner.GetZoneRenderData(),
                    gameRunner.mSystems->GetRenderables(),
                    lightCamera,
                    &gameRunner.mSystems->GetRenderableGrid(gameRunner.GetZoneRenderData()));
                if (!gameRunner.mGameState.GetOverheadView())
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
                renderer.UpdateCloudShadows(light, GetRenderCamera());
                postProcess.BeginScene();
                if (!gameRunner.mGameState.IsUnderground())
                {
                    const auto& world = Celestial::ForZone(gameRunner.mZoneData
                        ? gameRunner.mZoneData->mZoneLabel.GetZoneNumber() : 1u);
                    renderer.DrawSky(GetRenderCamera(), Graphics::Renderer::SkyState{
                        .mSunDirection = skySunDirection,
                        .mBrightness = skyBrightness,
                        .mBodies = skyBodies,
                        .mMoonLight = moonLight,
                        .mSkyAngle = skyAngle,
                        .mTint = skyTint,
                        .mBetaRayleigh = world.mBetaRayleigh,
                        .mBetaOzone = world.mBetaOzone,
                        .mBetaMie = world.mBetaMie,
                        .mSunAirOffset = world.mSunAirOffset,
                        .mDuskColor = world.mDuskColor,
                        .mDuskStrength = world.mDuskStrength,
                        .mExoticNight = world.mExoticNight,
                        .mSunRadius = world.mSunRadius,
                        .mSunColor = world.mSunColor,
                        .mCoronaColor = world.mCoronaColor,
                        .mCompanionDirection = companionDirection,
                        .mCompanionRadius = world.mCompanionRadius,
                        .mCompanionColor = world.mCompanionColor,
                        .mCloudCover = light.mCloudCover,
                        .mCloudOffset = light.mCloudOffset,
                        .mCloudScale = light.mCloudScale,
                        .mDomeCentre = light.mDomeCentre,
                        .mDomeRadii = light.mDomeRadii});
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
                        GetRenderCamera(),
                        false,
                        gameRunner.IsCombatCameraActive(),
                        &gameRunner.mSystems->GetRenderableGrid(gameRunner.GetZoneRenderData()));

                    if (!gameRunner.mGameState.GetOverheadView())
                    {
                        renderer.DrawWithShadow(
                            gameRunner.GetZoneRenderData(),
                            gameRunner.mSystems->GetSprites(),
                            light,
                            lightCamera,
                            GetRenderCamera(),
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
                                GetRenderCamera(),
                                true);
                        }

                        renderer.DrawText3D(
                            gameRunner.mGlyphStore.GetRenderData(),
                            gameRunner.mSystems->GetTextRenderables(),
                            GetRenderCamera());
                    }
                    else
                    {
                        glDisable(GL_DEPTH_TEST);
                        renderer.DrawWithShadow(
                            gameRunner.GetMapIconsRenderData(),
                            gameRunner.GetPartyMarker(),
                            light,
                            lightCamera,
                            GetRenderCamera(),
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
                        GetRenderCamera(),
                        false);
                }

                // God rays: where the sun is on the screen, strongest with the
                // sun in view, fading as it leaves the screen and with the
                // direct sunlight (none at night or underground)
                auto effects = Graphics::PostProcess::Effects{};
                auto& godRays = effects.mGodRays;
                const auto& camera = GetRenderCamera();
                const auto sunClip = camera.GetProjectionMatrix() * camera.GetViewMatrix()
                    * glm::vec4{skySunDirection, 0.0f};
                if (sunClip.w > 0.0f && !gameRunner.mGameState.IsUnderground())
                {
                    godRays.mSunPosition = glm::vec2{sunClip} / sunClip.w * 0.5f + 0.5f;
                    const auto outside = std::max(
                        std::max(-godRays.mSunPosition.x, godRays.mSunPosition.x - 1.0f),
                        std::max(-godRays.mSunPosition.y, godRays.mSunPosition.y - 1.0f));
                    godRays.mStrength = sGodRayStrength * directLight
                        * (1.0f - glm::smoothstep(0.0f, 0.4f, outside));
                }
                // Ambient occlusion: darker where things meet (objects on the
                // ground, corners); none in the map view from above
                effects.mAmbientOcclusion.mProjection = camera.GetProjectionMatrix();
                effects.mAmbientOcclusion.mStrength =
                    gameRunner.mGameState.GetOverheadView() ? 0.0f : sAmbientOcclusionStrength;
                effects.mGrade = Celestial::GradeFor(sunWorld, sunY, dayAmount);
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

        if (guiManager.InMainView() && !guiManager.GetCombatSequenceActive())
        {
            gameRunner.RunGameUpdate(config.mGame.mAdvanceTime);
            if (config.mAudio.mEnableBackgroundSounds)
            {
                BAK::PlayBackgroundSounds(gameRunner.mGameState);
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

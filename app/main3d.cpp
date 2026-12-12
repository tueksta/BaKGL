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



#include "graphics/inputHandler.hpp"
#include "graphics/guiRenderer.hpp"
#include "graphics/glfw.hpp"
#include "graphics/renderer.hpp"
#include "graphics/sprites.hpp"

#include "gui/guiManager.hpp"
#include "gui/window.hpp"

#include "imgui/imguiWrapper.hpp"

#include <GL/glew.h>

#include <GLFW/glfw3.h>

#include <cmath>
#include <filesystem>
#include <functional>
#include <memory>
#include <numbers>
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

    // Apply the player's sound and music preferences (KRONDOR.CFG)
    {
        const auto& prefs = BAK::GetPreferences();
        auto& audioManager = AudioA::GetAudioManager();
        audioManager.SetSoundEnabled(prefs.mSound);
        audioManager.SetMusicEnabled(prefs.mMusic);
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
    Camera* cameraPtr = &partyCamera;

    guiManager.GetMainView().SetHeading(partyCamera.GetHeading());

    // OpenGL 3D Renderer
    constexpr auto sShadowDim = 4096;
    bool runningGame = false;
    auto renderer = Graphics::Renderer{
        width,
        height,
        zoneViewportGL,
        sShadowDim,
        sShadowDim,
        config.mGraphics.mDrawDistance};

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
    std::array<glm::vec3, 3> moonDirections{};
    std::array<float, 3> moonPhases{};
    float moonLight = 0.0f;
    float skyAngle = 0.0f;

    // The three moons of Midkemia: Large, Middle and Small Moon
    struct MoonInfo
    {
        double mPeriodDays;  // new moon to new moon
        double mPhaseOffset; // phase on day 0
        double mMaxElevation;
        double mTilt;        // north/south offset of its path
        float mBrightness;   // light when full
    };
    static constexpr auto sMoons = std::array<MoonInfo, 3>{
        MoonInfo{28.0, 0.35, glm::radians(55.0), 0.15, 1.0f},
        MoonInfo{19.0, 0.70, glm::radians(65.0), -0.25, 0.5f},
        MoonInfo{11.0, 0.10, glm::radians(45.0), 0.35, 0.15f}};

    // Same scattering model as shaders/sky.frag.glsl, evaluated for a ray
    // just above the horizon at right angles to the sun
    // Each zone's palette holds its sky colours at indices 232 to 238. Most
    // zones share Krondor's blue; Timirianya (zone 9) has a mauve one. The
    // sky is tinted by how the zone's sky hue differs from zone 1's.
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

    const auto SkyHorizonColor = [](glm::vec3 sun, float brightness) -> glm::vec3 {
        sun = glm::normalize(sun);
        const auto ray = glm::normalize(glm::vec3{-sun.z, 0.03f, sun.x + 0.0001f});
        const auto betaRayleigh = glm::vec3{0.045f, 0.105f, 0.25f};
        const auto betaMie = glm::vec3{0.02f};
        const auto betaOzone = glm::vec3{0.035f, 0.07f, 0.003f};
        const auto airMass = [](float h){ return 1.0f / (std::max(h, 0.0f) + 0.035f); };
        const auto viewAir = airMass(ray.y);
        const auto sunAir = airMass(sun.y);
        const auto extinction = betaRayleigh + betaMie;
        const auto sunLight = glm::exp(-(extinction + betaOzone) * sunAir);
        const auto c = glm::dot(ray, sun);
        const auto phaseRayleigh = 0.75f * (1.0f + c * c);
        constexpr auto g = 0.75f;
        const auto phaseMie = 0.25f * (1.0f - g * g) / std::pow(1.0f + g * g - 2.0f * g * c, 1.5f);
        const auto viewScatter = glm::vec3{1.0f} - glm::exp(-extinction * viewAir);
        const auto inScatter = (betaRayleigh * phaseRayleigh + betaMie * phaseMie) / extinction * viewScatter;
        const auto fill = 0.05f * glm::vec3{0.25f, 0.45f, 1.0f} * viewScatter / extinction
            * ((extinction.x + extinction.y + extinction.z) / 3.0f)
            * glm::exp(-betaOzone * sunAir * 0.5f);
        const auto day = std::clamp(sun.y * 6.0f + 0.4f, 0.0f, 1.0f);
        auto sky = (sunLight * inScatter + fill) * day;
        sky *= brightness;
        sky = glm::vec3{1.0f} - glm::exp(-sky * 6.5f);
        return glm::max(sky, glm::vec3{0.01f, 0.015f, 0.035f});
    };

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
    inputHandler.Bind(GLFW_KEY_R,     [&]{
        if (guiManager.InMainView())
            UpdateLightCamera();
    });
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
    inputHandler.Bind(GLFW_KEY_D, [&]{ if (InputAllowed()){gameRunner.GetMovementManager().MoveRight();}});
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
    inputHandler.BindPressed(GLFW_KEY_I, [&]{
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
            // The sun crosses the sky from east to west in a real arc: low at
            // sunrise and sunset, 60 degrees high at noon. (It used to stay at
            // 14 to 20 degrees most of the day, so every slope got grazing
            // light and long, jagged shadows.)
            const auto sunArc = beginDay * (twoPi / (28800 * 2));
            const auto elevation = std::max(
                std::sin(sunArc) * glm::radians(60.0),
                glm::radians(10.0));
            // x points east. Morning light travels west (-x), so the sun
            // rises in the east and sets in the west.
            light.mDirection = isNight
                ? glm::vec3{-std::cos(sunArc), .1, 0}
                : glm::vec3{
                    -std::cos(sunArc) * std::cos(elevation),
                    -std::sin(elevation),
                    0};
            float ambient = isNight
                ? .05
                : std::sin(beginDay * (twoPi / 57600));

            // How far the sky has turned: 0 at sunrise, pi at sunset, 2 pi
            // at the next sunrise (the night is shorter than the day)
            skyAngle = static_cast<float>(isNight
                ? std::numbers::pi + std::numbers::pi
                    * std::fmod(bakTimeOfDay - 36000.0 + 43200.0, 43200.0) / 14400.0
                : std::numbers::pi * beginDay / 28800.0);

            // Moons: each has its phase from the game date. Like our Moon it
            // trails the sun by its phase: new moon next to the sun, full
            // moon opposite it, rising at sunset.
            const double days = gameState.GetWorldTime().GetTime().mTime / 43200.0;
            moonLight = 0.0f;
            for (unsigned i = 0; i < 3; ++i)
            {
                const auto& moon = sMoons[i];
                double phase = std::fmod(days / moon.mPeriodDays + moon.mPhaseOffset, 1.0);
                const double angle = skyAngle - twoPi * phase;
                const double el = std::sin(angle) * moon.mMaxElevation;
                moonDirections[i] = glm::normalize(glm::vec3{
                    std::cos(angle) * std::cos(el),
                    std::sin(el),
                    moon.mTilt * std::cos(el)});
                moonPhases[i] = static_cast<float>(phase);
                const auto illuminated = 0.5f * (1.0f - std::cos(static_cast<float>(twoPi * phase)));
                const auto aboveHorizon = glm::smoothstep(-0.05f, 0.1f, moonDirections[i].y);
                moonLight += moon.mBrightness * illuminated * aboveHorizon;
            }

            light.mAmbientColor = glm::vec3{ambient};
            if (isNight)
            {
                // Moonlight: cool and blue, no shadows at night
                const auto moonAmbient = 0.04f + 0.14f * moonLight;
                light.mAmbientColor = glm::max(
                    light.mAmbientColor,
                    moonAmbient * glm::vec3{0.75f, 0.85f, 1.15f});
            }
            light.mDiffuseColor = ambient * glm::vec3{
                1.,
                std::sin(beginDay * (twoPi / (57600 * 2))),
                std::sin(beginDay * (twoPi / (57600 * 2)))
            };
            if (isNight) light.mDiffuseColor = glm::vec3{0};

            light.mSpecularColor = isNight ? glm::vec3{0} : ambient * glm::vec3{
                1.,
                std::sin(beginDay * (twoPi / (57600 * 2))),
                std::sin(beginDay * (twoPi / (57600 * 2)))
            };
            // Sun position for the sky, with its true height (it may be below
            // the horizon), pointing towards the sun. Rises in the east (+x).
            const auto skyElevation = std::sin(sunArc) * glm::radians(60.0);
            skySunDirection = glm::vec3{
                std::cos(sunArc) * std::cos(skyElevation),
                std::sin(skyElevation),
                0};
            // Distance haze has the colour of the horizon (seen side on to
            // the sun), so far hills fade into the sky
            skyBrightness = std::sqrt(std::clamp(ambient, 0.0f, 1.0f));
            skyTint = gameRunner.mZoneData
                ? ZoneSkyTint(gameRunner.mZoneData->mPalette)
                : glm::vec3{1};
            light.mFogColor = glm::min(
                SkyHorizonColor(skySunDirection, skyBrightness) * skyTint,
                glm::vec3{1});

            if (gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::OnlyClips)
            {
                renderer.BeginDepthMapDraw();
                renderer.DrawDepthMap(
                    gameRunner.GetZoneRenderData(),
                    gameRunner.mSystems->GetRenderables(),
                    lightCamera);
                if (!gameRunner.mGameState.GetOverheadView())
                {
                    renderer.DrawDepthMap(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.mSystems->GetSprites(),
                        lightCamera);
                }
                renderer.EndDepthMapDraw();
            }

            glViewport(zoneViewportScreen.x, zoneViewportScreen.y, zoneViewportScreen.z, zoneViewportScreen.w);
            // Dark blue background
            if (gameRunner.mGameState.IsUnderground())
            {
                glClearColor(0, 0, 0, 0);
            }
            else
            {
                glClearColor(ambient * 0.15f, ambient * 0.31f, ambient * 0.36f, 0.0f);
            }
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            if (!gameRunner.mGameState.IsUnderground())
            {
                renderer.DrawSky(GetRenderCamera(), Graphics::Renderer::SkyState{
                    skySunDirection, skyBrightness,
                    moonDirections, moonPhases, moonLight, skyAngle, skyTint});
            }

            if (gameRunner.GetClipDisplayMode() != Game::ClipDisplayMode::OnlyClips)
            {
                renderer.DrawWithShadow(
                    gameRunner.GetZoneRenderData(),
                    gameRunner.mSystems->GetRenderables(),
                    light,
                    lightCamera,
                    GetRenderCamera(),
                    false,
                    gameRunner.IsCombatCameraActive());

                if (!gameRunner.mGameState.GetOverheadView())
                {
                    renderer.DrawWithShadow(
                        gameRunner.GetZoneRenderData(),
                        gameRunner.mSystems->GetSprites(),
                        light,
                        lightCamera,
                        GetRenderCamera(),
                        true);

                    const auto& dynamicRenderables = gameRunner.mSystems->GetDynamicRenderables();
                    for (const auto& obj : dynamicRenderables)
                    {
                        std::vector<DynamicRenderable> data{};
                        data.emplace_back(obj);
                        renderer.DrawWithShadow(
                            *obj.GetRenderData(),
                            data,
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
        }

        if (gameState.GetGameData().IsLoaded())
        {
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
                    gameRunner.IsCombatCameraActive());
            }
            renderer.StartPickReadback({pointerPosX, pointerPosY});

            glEnable(GL_BLEND);
            glEnable(GL_MULTISAMPLE);
        }

        //// { *** Draw 2D GUI ***
        guiRenderer.RenderGui(&root);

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
    }
    while (glfwWindowShouldClose(window.get()) == 0);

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

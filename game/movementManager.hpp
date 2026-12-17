#pragma once

#include "bak/coordinates.hpp"
#include "bak/entityType.hpp"
#include "bak/types.hpp"

#include "graphics/glm.hpp"

#include "com/logger.hpp"

#include <glm/glm.hpp>

#include <optional>
#include <unordered_map>
#include <vector>

class Camera;

class Systems;
class CollisionItem;

namespace BAK {
class GameState;
}

namespace Gui {
class GuiManager;
}

namespace Game {

using DoorLocationMap = std::unordered_map<glm::uvec2, BAK::DoorIndex, UVec2Hash>;

struct PitCross
{
    glm::uvec2 mLandingCell;
    BAK::GameHeading mHeading;
    unsigned mCellDistance;
};

class MovementManager
{
public:
    static constexpr float sAutoRotateSpeed = 6.0;

    MovementManager(
        Camera& camera,
        BAK::GameState& gameState,
        Gui::GuiManager& guiManager);

    void SetSystems(Systems* systems);
    void SetDoorLocations(const DoorLocationMap* doorLocations);

    void SetDefaultHeight(float height);
    float GetDefaultHeight() const;

    void MoveForward(bool strafe);
    void MoveBackward(bool strafe);
    void MoveLeft();
    void MoveRight();
    void SetSpeedScale(float scale);

    bool Update();

    void ApplyPendingTurn();

    bool IsPathFree(BAK::GamePositionAndHeading location, float distance) const;
    bool CannotMoveHere(BAK::GamePosition playerPos) const;
    // Whether a terrain outline covers this point (game units)
    bool HasGround(glm::vec2 position) const;
    bool IsOnRoad(BAK::GamePosition playerPos) const;
    bool IsOnPit(glm::uvec2 pos) const;
    std::optional<PitCross> GetPitCross(
        BAK::GamePosition playerPos, glm::uvec2 pitLocation) const;
    float ComputeTerrainHeight(BAK::GamePosition playerPos) const;
    std::optional<BAK::GameHeading> GetOpenDirection(
        BAK::GamePositionAndHeading playerLocation, float distance, bool followRoad) const;

    void ToggleFollowRoad();
    void SetFollowRoadButtonVisible(bool visible);
    void ClearFollowRoad();

    void RefreshAfterZoneLoad();
    void UpdateTerrainHeight();
    // A little hop (Space), just for fun: the view rises and falls back
    void Hop();
    // Crouch (C held): the view sinks, and rises again when let go
    // Also slows walking down while crouched
    void SetCrouching(bool crouching);
    // Advances the hop and the crouch, and sets the view height
    void UpdateHeight(double elapsedSeconds);

    void SetClipEnabled(bool clip) { mClipEnabled = clip; }
    // Whether the party may walk on river banks: the river models' outlines
    // block banks and water alike; the water alone blocks then (WaterMap)
    void SetWalkableRiverBanks(bool walkable) { mWalkableRiverBanks = walkable; }
    bool GetClipEnabled() const { return mClipEnabled; }
    void SetWallSlide(bool slide) { mWallSlide = slide; }
    bool GetWallSlide() const { return mWallSlide; }

private:
    std::optional<BAK::DoorIndex> GetDoorIndex(glm::uvec2 bakLocation) const;
    BAK::GamePosition GetFollowRoadCellCenter(BAK::GamePosition playerPos) const;
    std::optional<BAK::GamePosition> CanMoveFollowRoad(
        BAK::GamePositionAndHeading currentPos, unsigned distance) const;
    std::optional<BAK::GameHeading> GetOpenDirectionFollowRoad(
        BAK::GamePositionAndHeading playerLocation, float distance) const;
    void RotateTowardOpenHeading(
        BAK::GameHeading openHeading, BAK::GameHeading currentHeading);
    void CommitPendingMove();
    // Sets the camera speed from mSpeedScale, underground and crouching
    void ApplySpeedScale();

    Camera& mCamera;
    BAK::GameState& mGameState;
    Gui::GuiManager& mGuiManager;
    Systems* mSystems{nullptr};
    const DoorLocationMap* mDoorLocations{nullptr};
    float mDefaultHeight{BAK::gBakCameraHeight};
    // Seconds into the current hop; none while not hopping
    std::optional<double> mHopTime{};
    bool mCrouching{false};
    // Speed asked for by SetSpeedScale (Shift runs), before the slow-downs
    float mSpeedScale{1.0f};
    // 0 standing, 1 fully crouched
    float mCrouch{0.0f};
    bool mClipEnabled{false};
    bool mWalkableRiverBanks{true};
    bool mWallSlide{true};

    std::optional<BAK::GameHeading> mPendingTurnHeading;
    BAK::CardinalDirection mPendingTurnDirection{};

    const Logging::Logger& mLogger;
};

// The height the party stands at (eye height above the highest walkable
// area at centre, bridges also within the body's reach), from areas near
// it; baseHeight if on none
float TerrainHeight(
    const std::vector<CollisionItem>& areas,
    glm::vec2 centre,
    float baseHeight);

// The largest drop off a bridge the party may step down (game units)
constexpr float sMaxBridgeDrop = 40.0f;

// The bridge under a point (its height): at the point, or else within
// the body's reach (a bridge's pieces leave thin gaps between them)
std::optional<float> BridgeUnder(
    const std::vector<CollisionItem>& areas,
    glm::vec2 centre,
    float baseHeight);

// Whether a step from `from` to `to` leaves the bridge the party is on
// where it is high above the ground (more than a small step down): also
// for any point of the body, so the party keeps clear of the edge
bool DropsOffBridge(
    const std::vector<CollisionItem>& areas,
    glm::vec2 from,
    glm::vec2 to,
    float baseHeight);

}

#include "game/movementManager.hpp"

#include "bak/camera.hpp"
#include "bak/collision.hpp"

#include <glm/gtc/constants.hpp>

#include <cmath>
#include "bak/combat/combatModel.hpp"
#include "bak/constants.hpp"
#include "bak/coordinates.hpp"
#include "bak/gameState.hpp"
#include "bak/movement.hpp"
#include "bak/state/door.hpp"

#include "game/systems.hpp"

#include "gui/guiManager.hpp"
#include "gui/IMainView.hpp"

#include "com/logger.hpp"

#include <glm/glm.hpp>

#include <algorithm>

namespace Game {

MovementManager::MovementManager(
    Camera& camera,
    BAK::GameState& gameState,
    Gui::GuiManager& guiManager)
:
    mCamera{camera},
    mGameState{gameState},
    mGuiManager{guiManager},
    mLogger{Logging::LogState::GetLogger("Game::MovementManager")}
{}

void MovementManager::SetSystems(Systems* systems)
{
    mSystems = systems;
}

void MovementManager::SetDoorLocations(const DoorLocationMap* doorLocations)
{
    mDoorLocations = doorLocations;
}

namespace {
// Walking speed while crouched, as a part of the normal speed (Minecraft's sneak)
constexpr float sCrouchSpeed = 0.3f;
}

void MovementManager::SetSpeedScale(float scale)
{
    mSpeedScale = scale;
    ApplySpeedScale();
}

void MovementManager::SetCrouching(bool crouching)
{
    mCrouching = crouching;
    ApplySpeedScale();
}

void MovementManager::ApplySpeedScale()
{
    auto scale = mSpeedScale;
    if (mGameState.IsUnderground())
    {
        scale /= 2;
    }
    if (mCrouching)
    {
        scale *= sCrouchSpeed;
    }
    mCamera.SetSpeedScale(scale);
}

std::optional<BAK::DoorIndex> MovementManager::GetDoorIndex(glm::uvec2 bakLocation) const
{
    if (!mDoorLocations)
    {
        return std::nullopt;
    }
    auto it = mDoorLocations->find(bakLocation);
    if (it != mDoorLocations->end())
    {
        return it->second;
    }
    return std::nullopt;
}

namespace {
// The party's body for collision tests (game units; 100 = eye height): a
// blocker counts if it covers the centre or a point on this circle. As a
// single point the party slipped through the narrow gaps where the
// outlines of two river or coast pieces do not quite meet.
constexpr float sBodyRadius = 20.0f;
constexpr unsigned sBodyPoints = 8;

bool Covers(const CollisionItem& item, glm::vec2 point)
{
    const auto modelSpace = BAK::WorldToModelClipSpace(
        point,
        glm::vec2{item.GetBakLocation()},
        item.GetRotationY(),
        item.GetScale());
    return BAK::PointInModelClip(modelSpace, item.GetModelClip());
}
}

bool MovementManager::CannotMoveHere(BAK::GamePosition playerPos) const
{
    if (!mSystems)
    {
        return false;
    }

    const auto playerBakPos = glm::ivec2{playerPos};
    const auto centre = glm::vec2{playerBakPos};

    // Off a bridge only where it is barely above the ground: its sides
    // and the high parts of its ramps are closed (before anything below
    // lets the party through: the bridge itself is such an area)
    if (DropsOffBridge(
            mSystems->GetNearbyCollisions(mSystems->GetAllowables(), playerBakPos, sMaxCollisionDistSq),
            glm::vec2{glm::ivec2{mCamera.GetGameLocation().mPosition}},
            centre,
            mDefaultHeight))
    {
        return true;
    }

    // A bridge's walls, from off the bridge (on it, the rule above keeps
    // the party clear of its edges), unless already touching them. Before
    // the areas below too: any of them covering the ground beside a bridge
    // (such as the t... models, EXTERIOR) let the party into the walls.
    const auto currentBakPos = glm::ivec2{mCamera.GetGameLocation().mPosition};
    const auto& walls = mSystems->GetBridgeWalls();
    // DIAGNOSTIC
    {
        const auto nearest = walls.Nearest(centre, 2000.0f);
        static glm::ivec2 lastLogged{};
        if (nearest < 2000.0f && playerBakPos / 50 != lastLogged)
        {
            lastLogged = playerBakPos / 50;
            const auto areas = mSystems->GetNearbyCollisions(mSystems->GetAllowables(), currentBakPos, sMaxCollisionDistSq);
            const auto bridge = BridgeUnder(areas, glm::vec2{currentBakPos}, mDefaultHeight);
            mLogger.Info() << "DIAG at " << playerBakPos << " from " << currentBakPos
                << " wall " << nearest << " walls " << walls.Size()
                << " touchesFrom " << walls.Touches(glm::vec2{currentBakPos}, sBodyRadius)
                << " onBridge " << (bridge ? *bridge : -1.0f) << "\n";
        }
    }
    if (walls.Touches(centre, sBodyRadius)
        && !walls.Touches(glm::vec2{currentBakPos}, sBodyRadius)
        && !BridgeUnder(
            mSystems->GetNearbyCollisions(mSystems->GetAllowables(), currentBakPos, sMaxCollisionDistSq),
            glm::vec2{currentBakPos},
            mDefaultHeight))
    {
        return true;
    }

    // Areas that let the party through something that would otherwise
    // block it: bridges, tunnels, pits, open doors (tested at the centre:
    // on a bridge the body may touch the river).
    bool onGround = false;
    for (const auto& item : mSystems->GetNearbyCollisions(
            mSystems->GetAllowables(), playerBakPos, sMaxCollisionDistSq))
    {
        if (!Covers(item, centre))
        {
            continue;
        }
        // Terrain covers the whole ground, including under hills and
        // buildings, so it must not override blockers. Otherwise the party
        // walks through everything.
        if (item.GetEntityType() == BAK::EntityType::TERRAIN)
        {
            onGround = true;
            continue;
        }

        auto doorIndex = GetDoorIndex(item.GetBakLocation());
        if (doorIndex && !BAK::State::GetDoorState(mGameState, *doorIndex))
        {
            continue;
        }
        return false;
    }

    // Water (where it is drawn), unless the party stands in it already
    // (so it can always walk out)
    const auto& water = mSystems->GetWater();
    if (water.Touches(centre, sBodyRadius)
        && !water.Touches(glm::vec2{glm::ivec2{mCamera.GetGameLocation().mPosition}}, 0.0f))
    {
        return true;
    }

    for (const auto& item : mSystems->GetNearbyCollisions(
            mSystems->GetBlockables(), playerBakPos, sMaxCollisionDistSq))
    {
        auto doorIndex = GetDoorIndex(item.GetBakLocation());
        if (doorIndex && BAK::State::GetDoorState(mGameState, *doorIndex))
        {
            continue;
        }
        // River models (r0...): their outlines take in the banks too
        if (mWalkableRiverBanks && item.GetModelClip().mName.starts_with("r0"))
        {
            continue;
        }

        if (Covers(item, centre))
        {
            return true;
        }
        for (unsigned i = 0; i < sBodyPoints; i++)
        {
            const auto angle = glm::two_pi<float>() * i / sBodyPoints;
            if (Covers(item, centre + sBodyRadius * glm::vec2{std::cos(angle), std::sin(angle)}))
            {
                return true;
            }
        }
    }

    if (mGameState.GetFollowRoad() || mGameState.IsUnderground())
    {
        return true;
    }

    // No ground at all: past the edge of the world (through a gap wider
    // than the body). Not while the party itself stands without ground, so
    // it can always walk back (and is never stuck where the data lacks
    // ground). Logged once per place, to find such places.
    if (!onGround && HasGround(glm::vec2{glm::ivec2{mCamera.GetGameLocation().mPosition}}))
    {
        static glm::ivec2 lastLogged{};
        if (playerBakPos / 100 != lastLogged)
        {
            lastLogged = playerBakPos / 100;
            mLogger.Info() << "No ground at " << playerBakPos << ", blocked\n";
        }
        return true;
    }
    return false;
}

bool MovementManager::HasGround(glm::vec2 position) const
{
    for (const auto& item : mSystems->GetNearbyCollisions(
            mSystems->GetAllowables(), glm::ivec2{position}, sMaxCollisionDistSq))
    {
        if (item.GetEntityType() == BAK::EntityType::TERRAIN && Covers(item, position))
        {
            return true;
        }
    }
    return false;
}

BAK::GamePosition MovementManager::GetFollowRoadCellCenter(BAK::GamePosition playerPos) const
{
    auto center = BAK::SnapPositionToCellCenter(playerPos);
    if (!IsOnRoad(center))
    {
        center = BAK::FindNearestRoadCell(
            playerPos,
            [this](BAK::GamePosition pos) { return IsOnRoad(pos); });
    }
    return center;
}

std::optional<BAK::GamePosition> MovementManager::CanMoveFollowRoad(
    BAK::GamePositionAndHeading currentPos, unsigned distance) const
{
    if (!mSystems)
    {
        return std::nullopt;
    }

    auto cellPos = BAK::GetCellPosition(currentPos.mPosition);

    // Can only move on a compass heading
    auto direction = BAK::HeadingToDirection(currentPos.mHeading);
    if (BAK::DirectionToHeading(direction) != currentPos.mHeading)
    {
        return std::nullopt;
    }

    auto thisCellPos = currentPos;
    thisCellPos.mPosition = BAK::SnapPositionToCellCenter(currentPos.mPosition);

    auto movedPosition = BAK::MoveForward(currentPos, distance);
    movedPosition.mPosition = BAK::SnapToCellVector(movedPosition.mPosition, direction);
    if (!IsOnRoad(movedPosition.mPosition))
    {
        return std::nullopt;
    }

    auto nextCellPos = BAK::MoveForward(thisCellPos, BAK::gCellSize);
    nextCellPos.mPosition = BAK::SnapPositionToCellCenter(nextCellPos.mPosition);

    if (IsOnRoad(nextCellPos.mPosition))
    {
        return movedPosition.mPosition;
    }

    const auto centerPos = thisCellPos.mPosition;

    const auto distanceToCenter = glm::dot(
        glm::vec2{centerPos} - glm::vec2{currentPos.mPosition},
        BAK::GetForwardVector(currentPos.mHeading));
    if (distanceToCenter <= 0)
    {
        return std::nullopt;
    }

    auto target = BAK::MoveForward(
        currentPos,
        std::min(static_cast<float>(distance), distanceToCenter));
    return BAK::SnapToCellVector(target.mPosition, direction);
}

bool MovementManager::IsOnRoad(BAK::GamePosition playerPos) const
{
    if (!mSystems)
    {
        return false;
    }

    const auto playerBakPos = glm::ivec2{playerPos};

    for (const auto& item : mSystems->GetNearbyCollisions(
            mSystems->GetAllowables(), playerBakPos, sMaxCollisionDistSq))
    {
        auto modelSpace = BAK::WorldToModelClipSpace(
            glm::vec2{playerBakPos},
            glm::vec2{item.GetBakLocation()},
            item.GetRotationY(),
            item.GetScale());

        if (BAK::PointInModelClip(modelSpace, item.GetModelClip()))
        {
            auto type = item.GetEntityType();
            return type == BAK::EntityType::EXTERIOR
                || type == BAK::EntityType::BRIDGE;
        }
    }

    return false;
}

bool MovementManager::IsOnPit(glm::uvec2 pos) const
{
    const auto playerPos = glm::ivec2{pos};

    for (const auto& item : mSystems->GetNearbyCollisions(
            mSystems->GetAllowables(), playerPos, sMaxCollisionDistSq))
    {
        if (item.GetEntityType() != BAK::EntityType::PIT)
        {
            continue;
        }

        auto modelSpace = BAK::WorldToModelClipSpace(
            glm::vec2{playerPos},
            glm::vec2{item.GetBakLocation()},
            item.GetRotationY(),
            item.GetScale());

        if (BAK::PointInModelClip(modelSpace, item.GetModelClip()))
        {
            return true;
        }
    }
    return false;
}

std::optional<PitCross> MovementManager::GetPitCross(
    BAK::GamePosition playerPos, glm::uvec2 pitLocation) const
{
    const auto pitCellPos = BAK::SnapPositionToCellCenter(pitLocation);
    const auto partyCellPos = BAK::SnapPositionToCellCenter(playerPos);

    const auto heading = BAK::GetHeadingBetween(partyCellPos, pitCellPos);
    const auto direction = BAK::HeadingToDirection(heading);
    if (!BAK::IsCardinal(direction))
    {
        mLogger.Debug() << __FUNCTION__ << " Not adjacent to pit direction is: "
            << BAK::ToString(direction) << "\n";
        return std::nullopt;
    }

    const auto distance = glm::distance(glm::vec2{partyCellPos}, glm::vec2{pitCellPos});
    const auto cellDistance = static_cast<unsigned>(distance / BAK::gCellSize);

    if (distance > BAK::gCellSize * 2)
    {
        mLogger.Debug() << __FUNCTION__ << " Too far from pit: " << distance
            << " " << cellDistance << "\n";
        return std::nullopt;
    }
    const auto step = BAK::ToDelta(direction) * static_cast<int>(BAK::gCellSize);

    auto landingCell = glm::uvec2{glm::ivec2{pitCellPos}};
    unsigned i = 0;
    while (IsOnPit(landingCell))
    {
        landingCell = glm::uvec2{glm::ivec2{landingCell} + step};
        i++;
        if (i > 4)
        {
            mLogger.Error() << __FUNCTION__ << " Too many iterations to traverse pit!\n";
            break;
        }
    }

    mLogger.Spam() << __FUNCTION__ << " Pit cell center: " << pitCellPos
        << " party cell center: " << partyCellPos
        << " heading: " << heading
        << " landing: " << landingCell
        << " cell distance: " << cellDistance << "\n";

    return PitCross{landingCell, heading, cellDistance};
}

void MovementManager::SetFollowRoadButtonVisible(bool visible)
{
    mGuiManager.GetMainView().SetFollowRoadVisible(visible);
    if (visible)
    {
        mGuiManager.GetMainView().SetFollowRoadActive(mGameState.GetFollowRoad());
    }
}

namespace {

constexpr double sHopSeconds = 0.45;
// Highest point of a hop, as a part of the eye height
constexpr float sHopHeight = 0.8f;
// How far a crouch lowers the view, as a part of the eye height
constexpr float sCrouchDepth = 0.4f;
// Time to go fully down or back up
constexpr double sCrouchSeconds = 0.12;

}

void MovementManager::UpdateTerrainHeight()
{
    // A parabola: up and back down in sHopSeconds
    auto hop = 0.0f;
    if (mHopTime)
    {
        const auto t = static_cast<float>(*mHopTime / sHopSeconds);
        hop = 4.0f * t * (1.0f - t) * sHopHeight * mDefaultHeight;
    }
    const auto crouch = mCrouch * sCrouchDepth * mDefaultHeight;
    mCamera.SetHeight(
        ComputeTerrainHeight(mCamera.GetGameLocation().mPosition) + hop - crouch);
}

void MovementManager::Hop()
{
    if (!mHopTime)
    {
        mHopTime = 0.0;
    }
}

void MovementManager::UpdateHeight(double elapsedSeconds)
{
    const auto target = mCrouching ? 1.0f : 0.0f;
    if (!mHopTime && mCrouch == target)
    {
        return;
    }

    if (mHopTime)
    {
        *mHopTime += elapsedSeconds;
        if (*mHopTime >= sHopSeconds)
        {
            mHopTime.reset();
        }
    }

    const auto step = static_cast<float>(elapsedSeconds / sCrouchSeconds);
    mCrouch = mCrouching
        ? std::min(1.0f, mCrouch + step)
        : std::max(0.0f, mCrouch - step);
    UpdateTerrainHeight();
}

void MovementManager::RefreshAfterZoneLoad()
{
    UpdateTerrainHeight();
    SetFollowRoadButtonVisible(IsOnRoad(mGameState.GetLocation().mPosition));
}

void MovementManager::ToggleFollowRoad()
{
    mGameState.SetFollowRoad(!mGameState.GetFollowRoad());
    mGuiManager.GetMainView().SetFollowRoadActive(mGameState.GetFollowRoad());

    if (mGameState.GetFollowRoad())
    {
        auto location = mCamera.GetGameLocation();
        location.mPosition = BAK::FindNearestRoadCell(
            location.mPosition,
            [this](BAK::GamePosition pos) { return IsOnRoad(pos); });

        mCamera.SetGameLocation(location);
        UpdateTerrainHeight();
        auto playerPos = mCamera.GetGameLocation();
        auto cellPos = playerPos.mPosition % static_cast<unsigned>(BAK::gCellSize);
    }
}

void MovementManager::ClearFollowRoad()
{
    mGameState.SetFollowRoad(false);
    mGuiManager.GetMainView().SetFollowRoadActive(false);
}

float MovementManager::ComputeTerrainHeight(BAK::GamePosition playerPos) const
{
    if (!mSystems)
    {
        return mDefaultHeight;
    }

    const auto playerBakPos = glm::ivec2{playerPos};
    return TerrainHeight(
        mSystems->GetNearbyCollisions(mSystems->GetAllowables(), playerBakPos, sMaxCollisionDistSq),
        glm::vec2{playerBakPos},
        mDefaultHeight);
}

namespace {

// The height of an area at a point, if the point is on it. A bridge's
// piece without a height point is flat at its base height (the middle
// span of a bridge is such a piece: as no height it let the party sink to
// the ground under the bridge).
std::optional<float> HeightOn(const CollisionItem& item, glm::vec2 point, float baseHeight)
{
    const auto modelSpace = BAK::WorldToModelClipSpace(
        point,
        glm::vec2{item.GetBakLocation()},
        item.GetRotationY(),
        item.GetScale());
    for (const auto& element : item.GetModelClip().mElements)
    {
        if (!BAK::PointInClipElement(modelSpace, element)) continue;
        auto height = BAK::ComputeHeight(modelSpace, element);
        if (!height && item.GetEntityType() == BAK::EntityType::BRIDGE)
            height = static_cast<float>(element.mBaseHeight);
        if (!height) return std::nullopt;
        return BAK::ComputeWorldHeight(*height, item.GetScale(), baseHeight);
    }
    return std::nullopt;
}

// The highest of the bridges (or of the other areas) at a point
std::optional<float> Highest(
    const std::vector<CollisionItem>& areas,
    glm::vec2 point,
    float baseHeight,
    bool bridges)
{
    std::optional<float> best{};
    for (const auto& item : areas)
    {
        if ((item.GetEntityType() == BAK::EntityType::BRIDGE) != bridges) continue;
        if (const auto height = HeightOn(item, point, baseHeight))
            best = std::max(best.value_or(*height), *height);
    }
    return best;
}

glm::vec2 RingPoint(glm::vec2 centre, float radius, unsigned i)
{
    const auto angle = glm::two_pi<float>() * i / sBodyPoints;
    return centre + radius * glm::vec2{std::cos(angle), std::sin(angle)};
}

}

std::optional<float> BridgeUnder(
    const std::vector<CollisionItem>& areas,
    glm::vec2 centre,
    float baseHeight)
{
    if (const auto height = Highest(areas, centre, baseHeight, true))
        return height;
    std::optional<float> best{};
    for (unsigned i = 0; i < sBodyPoints; i++)
    {
        if (const auto height = Highest(areas, RingPoint(centre, sBodyRadius, i), baseHeight, true))
            best = std::max(best.value_or(*height), *height);
    }
    return best;
}

namespace {

// Half the widest gap between a bridge's pieces (11 to 14 units seen)
constexpr float sBridgeGap = 8.0f;

// Whether a point of the body is off the bridge (gaps count as bridge)
// where the ground is far below it
bool HighAboveGround(
    const std::vector<CollisionItem>& areas,
    glm::vec2 point,
    float bridgeHeight,
    float baseHeight)
{
    if (Highest(areas, point, baseHeight, true)) return false;
    for (unsigned i = 0; i < sBodyPoints; i++)
    {
        if (Highest(areas, RingPoint(point, sBridgeGap, i), baseHeight, true)) return false;
    }
    const auto ground = Highest(areas, point, baseHeight, false).value_or(baseHeight);
    return bridgeHeight - ground > sMaxBridgeDrop;
}

bool BodyHighAboveGround(
    const std::vector<CollisionItem>& areas,
    glm::vec2 centre,
    float bridgeHeight,
    float baseHeight)
{
    if (HighAboveGround(areas, centre, bridgeHeight, baseHeight)) return true;
    for (unsigned i = 0; i < sBodyPoints; i++)
    {
        if (HighAboveGround(areas, RingPoint(centre, sBodyRadius, i), bridgeHeight, baseHeight))
            return true;
    }
    return false;
}

}

float TerrainHeight(
    const std::vector<CollisionItem>& areas,
    glm::vec2 centre,
    float baseHeight)
{
    // The highest area here, not the first found: where a bridge and the
    // ground under it overlap, the party stands on the bridge
    const auto ground = Highest(areas, centre, baseHeight, false);
    const auto bridge = BridgeUnder(areas, centre, baseHeight);
    if (ground && bridge) return std::max(*ground, *bridge);
    return bridge.value_or(ground.value_or(baseHeight));
}

bool DropsOffBridge(
    const std::vector<CollisionItem>& areas,
    glm::vec2 from,
    glm::vec2 to,
    float baseHeight)
{
    const auto bridge = BridgeUnder(areas, from, baseHeight);
    if (!bridge) return false;
    // Already at the edge (as placed there by an older version or a save):
    // it may move along and away from it, only not off
    if (BodyHighAboveGround(areas, from, *bridge, baseHeight))
        return HighAboveGround(areas, to, *bridge, baseHeight);
    return BodyHighAboveGround(areas, to, *bridge, baseHeight);
}

// A heading only counts as open if the whole way ahead is free, not just
// the point at the end. Checking only the end point picks headings that
// still clip a corner of the obstacle, so wall sliding got stuck at the
// last rotation step until the party turned once more.
bool MovementManager::IsPathFree(
    BAK::GamePositionAndHeading location, float distance) const
{
    constexpr unsigned sSamples = 4;
    for (unsigned i = 1; i <= sSamples; i++)
    {
        const auto position = BAK::MoveForward(location, distance * i / sSamples);
        if (CannotMoveHere(position.mPosition))
        {
            return false;
        }
    }
    return true;
}

std::optional<BAK::GameHeading> MovementManager::GetOpenDirection(
    BAK::GamePositionAndHeading playerLocation, float distance, bool followRoad) const
{
    mLogger.Spam() << __FUNCTION__ << " Input: " << playerLocation << " distance: " << distance << " followRoad: " << followRoad << "\n";

    if (!mSystems)
    {
        mLogger.Spam() << __FUNCTION__ << " No systems, returning nullopt\n";
        return std::nullopt;
    }

    if (followRoad)
    {
        return GetOpenDirectionFollowRoad(playerLocation, distance);
    }

    const auto currentHeading = BAK::SnapHeading(
        playerLocation.mHeading, BAK::gBakSmallRotationBakHeading);

    std::int16_t leftStep  = BAK::gBakSmallRotationBakHeading;
    leftStep = -leftStep;
    std::int16_t rightStep = BAK::gBakSmallRotationBakHeading;
    std::int16_t negativeNinetyDegrees = BAK::gBakNinetyDegrees;
    negativeNinetyDegrees = -negativeNinetyDegrees;
    auto maxSearchAngleLeft  = BAK::RotateHeading(currentHeading, negativeNinetyDegrees);
    auto maxSearchAngleRight = BAK::RotateHeading(currentHeading, BAK::gBakNinetyDegrees);

    mLogger.Spam() << __FUNCTION__ << " currentHeading: " << currentHeading
        << " (" << BAK::ToString(BAK::HeadingToDirection(currentHeading)) << ")"
        << " leftStep: " << leftStep
        << " rightStep: " << rightStep
        << " maxSearchAngleLeft: " << maxSearchAngleLeft
        << " (" << BAK::ToString(BAK::HeadingToDirection(maxSearchAngleLeft)) << ")"
        << " maxSearchAngleRight: " << maxSearchAngleRight
        << " (" << BAK::ToString(BAK::HeadingToDirection(maxSearchAngleRight)) << ")"
        << "\n";

    auto currentSearchLeft  = currentHeading;
    auto currentSearchRight = currentHeading;

    auto headingToCheck = playerLocation;
    std::optional<BAK::GameHeading> openLeft;
    std::optional<BAK::GameHeading> openRight;

    unsigned iteration = 0;
    while (currentSearchLeft != maxSearchAngleLeft)
    {
        mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
            << " currentSearchLeft: " << currentSearchLeft
            << " (" << BAK::ToString(BAK::HeadingToDirection(currentSearchLeft)) << ")"
            << " currentSearchRight: " << currentSearchRight
            << " (" << BAK::ToString(BAK::HeadingToDirection(currentSearchRight)) << ")"
            << "\n";

        currentSearchLeft = BAK::RotateHeading(currentSearchLeft, leftStep);
        headingToCheck.mHeading = currentSearchLeft;
        auto positionToCheck = BAK::MoveForward(headingToCheck, distance);
        const bool leftFree = IsPathFree(headingToCheck, distance);

        mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
            << " Left check: heading=" << currentSearchLeft
            << " (" << BAK::ToString(BAK::HeadingToDirection(currentSearchLeft)) << ")"
            << " posToCheck=" << positionToCheck
            << " cannotMove=" << CannotMoveHere(positionToCheck.mPosition)
            << "\n";

        if (leftFree)
        {
            openLeft = currentSearchLeft;
            mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
                << " Left OPEN at heading " << *openLeft
                << " (" << BAK::ToString(BAK::HeadingToDirection(*openLeft)) << ")"
                << "\n";
        }

        currentSearchRight = BAK::RotateHeading(currentSearchRight, rightStep);
        headingToCheck.mHeading = currentSearchRight;
        positionToCheck = BAK::MoveForward(headingToCheck, distance);
        const bool rightFree = IsPathFree(headingToCheck, distance);

        mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
            << " Right check: heading=" << currentSearchRight
            << " (" << BAK::ToString(BAK::HeadingToDirection(currentSearchRight)) << ")"
            << " posToCheck=" << positionToCheck
            << " cannotMove=" << CannotMoveHere(positionToCheck.mPosition)
            << "\n";

        if (rightFree)
        {
            openRight = currentSearchRight;
            mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
                << " Right OPEN at heading " << *openRight
                << " (" << BAK::ToString(BAK::HeadingToDirection(*openRight)) << ")"
                << "\n";
        }

        if (openLeft || openRight)
        {
            mLogger.Spam() << __FUNCTION__ << " [" << iteration << "]"
                << " Found open direction, breaking"
                << " openLeft=" << (openLeft ? std::to_string(*openLeft) : "nullopt")
                << " openRight=" << (openRight ? std::to_string(*openRight) : "nullopt")
                << "\n";
            break;
        }

        iteration++;
    }

    if (openLeft && openRight)
    {
        mLogger.Spam() << __FUNCTION__ << " Both directions open (left=" << *openLeft
            << " right=" << *openRight << "), returning nullopt\n";
        return std::nullopt;
    }
    else if (openLeft)
    {
        mLogger.Spam() << __FUNCTION__ << " Returning left heading " << *openLeft
            << " (" << BAK::ToString(BAK::HeadingToDirection(*openLeft)) << ")\n";
        return *openLeft;
    }
    else if (openRight)
    {
        mLogger.Spam() << __FUNCTION__ << " Returning right heading " << *openRight
            << " (" << BAK::ToString(BAK::HeadingToDirection(*openRight)) << ")\n";
        return *openRight;
    }

    mLogger.Spam() << __FUNCTION__ << " No open direction found after " << iteration
        << " iterations, returning nullopt\n";
    return std::nullopt;
}

std::optional<BAK::GameHeading> MovementManager::GetOpenDirectionFollowRoad(
    BAK::GamePositionAndHeading playerLocation, float distance) const
{
    // 45 degree angle
    constexpr auto gDirectionStep = 32;

    const auto currentHeading = playerLocation.mHeading;
    const auto base = static_cast<BAK::GameHeading>((currentHeading / gDirectionStep) * gDirectionStep);
    const auto next = static_cast<BAK::GameHeading>((base + gDirectionStep) % BAK::gBakHeadingFullCircle);

    const auto distToBase = currentHeading - base;
    const auto distToNext = gDirectionStep - distToBase;
    const auto nearest = distToBase <= distToNext ? base : next;

    mLogger.Spam() << __FUNCTION__ << " current heading=" << currentHeading
        << " (" << BAK::ToString(BAK::HeadingToDirection(currentHeading)) << ")"
        << " nearest cardinal=" << nearest
        << " (" << BAK::ToString(BAK::HeadingToDirection(nearest)) << ")"
        << "\n";

    auto headingToCheck = playerLocation;

    const auto checkDirectionOpen = [&](BAK::GameHeading candidate)
    {
        headingToCheck.mHeading = candidate;
        auto pos = BAK::MoveForward(headingToCheck, distance);
        pos.mPosition = BAK::SnapPositionToCellCenter(pos.mPosition);
        const bool canMove = IsOnRoad(pos.mPosition);

        mLogger.Spam() << __FUNCTION__ << " checkDirectionOpen: heading=" << candidate
            << " (" << BAK::ToString(BAK::HeadingToDirection(candidate)) << ")"
            << " posToCheck=" << pos
            << " canMove=" << canMove
            << "\n";
        return canMove;
    };

    std::optional<BAK::GameHeading> openLeft;
    std::optional<BAK::GameHeading> openRight;

    for (auto step = 0; step <= 2; step++)
    {
        const auto right = static_cast<BAK::GameHeading>(
            (nearest + step * gDirectionStep) % BAK::gBakHeadingFullCircle);
        const auto left = static_cast<BAK::GameHeading>(
            (nearest + BAK::gBakHeadingFullCircle - step * gDirectionStep) % BAK::gBakHeadingFullCircle);

        if (step == 0)
        {
            // first step => pointing ahead, so return immediately
            if (checkDirectionOpen(right))
            {
                return right;
            }
            continue;
        }

        if (!openRight && checkDirectionOpen(right))
        {
            openRight = right;
        }

        if (!openLeft && checkDirectionOpen(left))
        {
            openLeft = left;
        }

        // If both directions are open the game stops and forces the user
        // to pick a direction, e.g. you are coming up a T intersection
        if (openLeft && openRight)
        {
            return std::nullopt;
        }
    }

    if (openLeft)
    {
        return *openLeft;
    }

    if (openRight)
    {
        return *openRight;
    }

    return std::nullopt;
}

void MovementManager::RotateTowardOpenHeading(
    BAK::GameHeading openHeading,
    BAK::GameHeading currentHeading)
{
    const auto oldHeading = mCamera.GetHeading();

    if (BAK::GetRotationDirection(currentHeading, openHeading) == BAK::CardinalDirection::West)
    {
        mCamera.RotateLeft();
    }
    else
    {
        mCamera.RotateRight();
    }

    const auto newHeading = mCamera.GetHeading();
    if (const auto snapped = BAK::SnapHeadingIfOvershot(oldHeading, newHeading, openHeading))
    {
        auto glAngle = BAK::ToGlAngle(*snapped);
        glAngle.y = mCamera.GetAngle().y;
        mCamera.SetAngle(glAngle);
    }
}

void MovementManager::CommitPendingMove()
{
    mCamera.AcceptPendingMove();
    UpdateTerrainHeight();
    SetFollowRoadButtonVisible(IsOnRoad(mCamera.GetGameLocation().mPosition));
}

void MovementManager::ApplyPendingTurn()
{
    const auto target = *mPendingTurnHeading;
    const auto oldHeading = mCamera.GetHeading();

    const auto delta = sAutoRotateSpeed * mCamera.GetDeltaTime();
    auto angle = mCamera.GetAngle();

    if (mPendingTurnDirection == BAK::CardinalDirection::West)
    {
        angle.x = BAK::NormaliseRadians(angle.x + delta);
    }
    else
    {
        angle.x = BAK::NormaliseRadians(angle.x - delta);
    }
    mCamera.SetAngle(angle);

    const auto newHeading = mCamera.GetHeading();
    if (const auto snapped = BAK::SnapHeadingIfOvershot(oldHeading, newHeading, target))
    {
        auto snappedAngle = BAK::ToGlAngle(*snapped);
        snappedAngle.y = mCamera.GetAngle().y;
        mCamera.SetAngle(snappedAngle);
    }

    if (mCamera.GetHeading() == target)
    {
        mPendingTurnHeading.reset();
    }
}

void MovementManager::MoveLeft()
{
    if (mGameState.GetFollowRoad())
    {
        return;
    }
    // Turning sets the camera speed directly, so set ours again
    ApplySpeedScale();
    mCamera.StrafeLeft();
}

void MovementManager::MoveRight()
{
    if (mGameState.GetFollowRoad())
    {
        return;
    }
    ApplySpeedScale();
    mCamera.StrafeRight();
}

void MovementManager::SetDefaultHeight(float height)
{
    mDefaultHeight = height;
}

float MovementManager::GetDefaultHeight() const
{
    return mDefaultHeight;
}

void MovementManager::MoveForward(bool strafe)
{
    if (mPendingTurnHeading)
    {
        return;
    }

    if (!mGameState.GetFollowRoad())
    {
        if (strafe)
        {
            mCamera.StrafeForward();
        }
        else
        {
            mCamera.MoveForward();
        }
        return;
    }

    const auto distance = static_cast<unsigned>(
        mCamera.GetScaledMoveSpeed() * mCamera.GetDeltaTime());
    const auto location = mCamera.GetGameLocation();

    const auto movePos = CanMoveFollowRoad(location, distance);
    if (movePos && *movePos != location.mPosition)
    {
        auto delta = BAK::ToGlCoord<float>(*movePos) - mCamera.GetPosition();
        delta.y = 0.0f;
        mCamera.SetPendingDelta(delta);
        return;
    }

    auto thisCellPos = location;
    thisCellPos.mPosition = GetFollowRoadCellCenter(location.mPosition);
    const auto openHeading = GetOpenDirection(thisCellPos, BAK::gCellSize, true);
    if (!openHeading || location.mHeading == *openHeading)
    {
        return;
    }

    // If we can't move forward, but there's a valid open direction from the
    // cell center, recenter and turn towards it.
    auto glPos = BAK::ToGlCoord<float>(thisCellPos.mPosition);
    glPos.y = mCamera.GetPosition().y;
    mCamera.SetPosition(glPos);
    UpdateTerrainHeight();
    RotateTowardOpenHeading(*openHeading, mCamera.GetHeading());
}

void MovementManager::MoveBackward(bool strafe)
{
    if (!mGameState.GetFollowRoad())
    {
        if (strafe)
        {
            mCamera.StrafeBackward();
        }
        else
        {
            mCamera.MoveBackward();
        }
        return;
    }

    const auto distance = static_cast<unsigned>(
        mCamera.GetScaledMoveSpeed() * mCamera.GetDeltaTime());
    const auto location = mCamera.GetGameLocation();

    auto backPos = location;
    backPos.mHeading = static_cast<BAK::GameHeading>(
        (location.mHeading + BAK::gBakHeadingHalfCircle) % BAK::gBakHeadingFullCircle);

    const auto movePos = CanMoveFollowRoad(backPos, distance);
    if (movePos && *movePos != location.mPosition)
    {
        auto delta = BAK::ToGlCoord<float>(*movePos) - mCamera.GetPosition();
        delta.y = 0.0f;
        mCamera.SetPendingDelta(delta);
    }
    else
    {
        // BaK doesn't do auto-turn when moving backwards in follow road mode
    }
}

bool MovementManager::Update()
{
    if (mPendingTurnHeading)
    {
        mCamera.RejectPendingMove();
        ApplyPendingTurn();
        return true;
    }

    if (!mCamera.HasPendingMove())
    {
        return false;
    }

    const auto gameLocation = mCamera.GetGameLocation();
    const auto targetPos = mCamera.GetPendingPosition();
    const auto bakTargetPos = glm::uvec2{targetPos.x, -targetPos.z};

    if (!CannotMoveHere(bakTargetPos) || !GetClipEnabled())
    {
        CommitPendingMove();
        return true;
    }

    if (mGameState.GetFollowRoad())
    {
        mCamera.RejectPendingMove();
        return false;
    }

    if (GetWallSlide())
    {
        // Slide along the obstacle in the direction of the move (forward,
        // backwards or sideways), without turning the view
        auto moveLocation = gameLocation;
        moveLocation.mHeading = BAK::GetHeadingBetween(
            gameLocation.mPosition, bakTargetPos);
        const auto openHeading = GetOpenDirection(
            moveLocation, BAK::gRotationSearchDistance, false);

        const auto originalDelta = mCamera.GetPendingPosition() - mCamera.GetPosition();
        mCamera.RejectPendingMove();
        if (!openHeading)
        {
            return false;
        }

        auto [projected, bakProjectedPos] = BAK::ProjectSlide(
            originalDelta, mCamera.GetPosition(), *openHeading,
            BAK::gRotationSearchDistance);
        if (!CannotMoveHere(bakProjectedPos))
        {
            mCamera.SetPendingDelta(projected);
            CommitPendingMove();
            return true;
        }
        return false;
    }

    // Without wall slide: turn toward the open direction, as the original
    const auto openHeading = GetOpenDirection(
        gameLocation, BAK::gRotationSearchDistance, false);

    if (openHeading)
    {
        if (mGameState.IsUnderground())
        {
            mPendingTurnHeading = *openHeading;
            mPendingTurnDirection = BAK::GetRotationDirection(
                gameLocation.mHeading, *openHeading);
        }
        else
        {
            RotateTowardOpenHeading(*openHeading, gameLocation.mHeading);
        }
    }
    else
    {
        mLogger.Spam() << "Could move in either direction or not at all\n";
    }

    mCamera.RejectPendingMove();
    return false;
}

}

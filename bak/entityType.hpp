#pragma once

#include <glm/glm.hpp>

#include <string_view>

namespace BAK {

enum class TerrainType : std::uint8_t
{
    T0 = 0,
    T6 = 6,
    T7 = 7,
    T8 = 8
};

enum class EntityType
{
    TERRAIN    =  0,
    EXTERIOR   =  1,
    BRIDGE     =  2,
    INTERIOR   =  3,
    HILL       =  4,
    TREE       =  5,
    CHEST      =  6,
    DEADBODY1  =  7,
    FENCE      =  8,
    GATE       =  9, // RIFT GATE
    BUILDING   = 10,
    TOMBSTONE  = 12,
    SIGN       = 13,
    TUNNEL1    = 14, // ALSO TUNNEL...
    PIT        = 15,
    DEADBODY2  = 16,
    DIRTPILE   = 17,
    CORN       = 18,
    FIRE       = 19,
    ENTRANCE   = 20,
    GROVE      = 21,
    FERN       = 22,
    DOOR       = 23,
    CRYST      = 24,
    ROCKPILE   = 25,
    BUSH1      = 26,
    BUSH2      = 27,
    BUSH3      = 28,
    SLAB       = 29,
    STUMP      = 30,
    WELL       = 31,
    ENGINE     = 33,
    SCARECROW  = 34,
    TRAP       = 35,
    CATAPULT   = 36,
    COLUMN     = 37,
    LANDSCAPE  = 38,
    TUNNEL2    = 39, // with tunnel
    BAG        = 41,
    LADDER     = 42,
    DEAD_COMBATANT = 106,
    LIVING_COMBATANT = 107
};

unsigned GetContainerTypeFromEntityType(EntityType);

// Context values of the "no room for this item" dialog
// (DialogSources::mContainerHasNoRoomForItem); each picks a text
namespace NoRoomDialogContext {
    constexpr unsigned Plain = 0;       // "There isn't enough room"
    constexpr unsigned PartyMember = 1; // "carry it yourself"
    constexpr unsigned Sack = 2;        // also 3
    constexpr unsigned Chest = 4;
    constexpr unsigned DeadBody = 5;    // also 7
    constexpr unsigned ShopShelves = 0xa;
    constexpr unsigned Buying = 0xb;    // no own text: the plain one
}

// The context when an item is put into a container of this kind: chests
// and dead bodies have their own text, other containers the plain one
unsigned GetNoRoomDialogContext(EntityType);
EntityType EntityTypeFromModelName(std::string_view name);
bool IsUndergroundEntity(EntityType et);
bool IsOverheadHidden(EntityType et);

enum class GridEffect
{
    None,
    NotWalkable,
    Hidden
};

GridEffect GetGridEffect(EntityType entityType);

glm::vec4 GetDebugColor(EntityType et);
std::string_view ToString(EntityType et);
std::string_view ToString(TerrainType t);

}

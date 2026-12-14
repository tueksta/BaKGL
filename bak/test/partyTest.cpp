#include "gtest/gtest.h"

#include "bak/character.hpp"
#include "bak/inventory.hpp"
#include "bak/inventoryItem.hpp"
#include "bak/itemNumbers.hpp"
#include "bak/keyContainer.hpp"
#include "bak/money.hpp"
#include "bak/party.hpp"

#include "com/logger.hpp"

namespace BAK {

struct PartyTestFixture : public ::testing::Test
{
    static constexpr auto sKeyIndex = 2;

    PartyTestFixture()
    :
        mObjects(sRoyals.mValue + 1)
    {
        mObjects[0] = GameObject{.mName = "Normal", .mImageSize = 1, .mType = ItemType::Other};
        mObjects[1] = GameObject{.mName = "Sword", .mImageSize = 2, .mType = ItemType::Sword};
        mObjects[sKeyIndex] = GameObject{.mName = "Key", .mImageSize = 1, .mType = ItemType::Key};
        mObjects[sSovereigns.mValue] = GameObject{
            .mName = "Sovereigns", .mFlags = 0x0800, .mImageSize = 1,
            .mStackSize = 1000, .mDefaultStackSize = 1, .mType = ItemType::Other};
    }

    InventoryItem MakeItem(unsigned index, unsigned condition)
    {
        return InventoryItem{
            &mObjects[index],
            ItemIndex{static_cast<std::uint8_t>(index)},
            static_cast<std::uint8_t>(condition),
            0,
            0};
    }

    // Two party members with a 24 slot inventory; the first one full
    Party MakeParty(bool firstFull)
    {
        auto inventories = std::vector<Inventory>{};
        inventories.reserve(3);
        inventories.emplace_back(24);
        inventories.emplace_back(24);
        inventories.emplace_back(24); // the party's keys
        if (firstFull)
            for (unsigned i = 0; i < 20; i++)
                inventories[0].AddItem(MakeItem(0, 1));

        auto characters = std::vector<Character>{};
        for (unsigned i = 0; i < 2; i++)
        {
            characters.emplace_back(
                i, "Character" + std::to_string(i),
                Skills{}, Spells{std::array<std::uint8_t, 6>{}},
                std::array<std::uint8_t, 2>{}, 0, MonsterIndex{0},
                std::array<std::uint8_t, 6>{}, Conditions{},
                &inventories[i], glm::uvec2{});
        }

        auto keys = KeyContainer{Inventory{24}};
        return Party{
            Royals{0},
            std::move(keys),
            std::move(inventories),
            std::move(characters),
            std::vector<CharIndex>{CharIndex{0}, CharIndex{1}}};
    }

    std::size_t Count(Party& party, unsigned character)
    {
        return party.GetCharacter(CharIndex{character}).GetInventory().GetNumberItems();
    }

protected:
    void SetUp() override
    {
        Logging::LogState::SetLevel(Logging::LogLevel::Fatal);
    }

    std::vector<GameObject> mObjects;
};

TEST_F(PartyTestFixture, GainedItemGoesToOnePartyMember)
{
    auto party = MakeParty(false);
    EXPECT_TRUE(party.GiveItemToFirstWithRoom(MakeItem(1, 100)));
    EXPECT_EQ(Count(party, 0), 1u);
    EXPECT_EQ(Count(party, 1), 0u);
}

TEST_F(PartyTestFixture, GainedItemGoesToFirstWithRoom)
{
    auto party = MakeParty(true);
    EXPECT_TRUE(party.GiveItemToFirstWithRoom(MakeItem(0, 1)));
    EXPECT_EQ(Count(party, 0), 20u);
    EXPECT_EQ(Count(party, 1), 1u);
}

TEST_F(PartyTestFixture, MoneyGoesToThePurse)
{
    auto party = MakeParty(true);
    const auto sovereigns = MakeItem(sSovereigns.mValue, 9);
    auto& full = party.GetCharacter(CharIndex{0});

    EXPECT_FALSE(full.CanAddItem(sovereigns));
    EXPECT_FALSE(full.GiveItem(sovereigns));
    EXPECT_TRUE(party.CanGiveItem(full, sovereigns));
    EXPECT_TRUE(party.GiveItem(full, sovereigns));

    EXPECT_EQ(Count(party, 0), 20u);
    EXPECT_EQ(party.GetGold().mValue, GetRoyals(Sovereigns{9}).mValue);
}

TEST_F(PartyTestFixture, KeysGoToTheKeyring)
{
    auto party = MakeParty(false);
    auto& character = party.GetCharacter(CharIndex{1});
    EXPECT_TRUE(party.GiveItem(character, MakeItem(sKeyIndex, 1)));
    EXPECT_EQ(Count(party, 1), 0u);
    EXPECT_EQ(party.GetKeys().GetInventory().GetNumberItems(), 1u);
}

}

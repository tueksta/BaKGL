# BaKGL code index: additions after the 2026-12-14 snapshot

Classes and methods added or changed by patches 0035 to 0065 (index 1 covers bak/, index 2 game/, gui/, graphics/, app/ as of patch 0034).

## bak/
- **bak/inventoryGrid.hpp** — `GridCell` (glm::vec<2, unsigned>), `sCharacterGrid` {5,4}, `sContainerGrid` {7,4}; `GetItemCells(imageSize | item)`, `LargerItemFirst`; **BAK::InventoryGrid** — FindSlot, Occupy, Place, Get, operator<<
- **BAK::Inventory** — FitsInGrid(const InventoryItem* extra, GridCell) (equipped items skipped), UnequipAll; CanAddCharacter also needs a grid place; CanAddContainerGrid
- **BAK::GenericContainer** — constructor clears equipped flags; GiveItem stores the item unequipped; CanAddItem uses the grid except for shops and inns
- **BAK::Character** — CanAddItem / GiveItem refuse money and keys
- **BAK::Party** — GiveItem(Character&, item), CanGiveItem (money to the purse, keys to the keyring), GiveItemToFirstWithRoom (used by GainItem)
- **bak/entityType.hpp** — `NoRoomDialogContext` (Plain 0, PartyMember 1, Sack 2, Chest 4, DeadBody 5, ShopShelves 0xa, Buying 0xb), GetNoRoomDialogContext(EntityType)
- **bak/backgroundSounds.hpp** — **BAK::BackgroundSounds**(averageInterval, sameSoundGap) — Update(GameState&, elapsedSeconds) (original chances at a fixed check rate; same sound not again within the gap)
- **bak/worldFactory.cpp** — terrain palette 0xc1 textures only for colour index < 8; blend faces past the texture count use colour
- Tests: bak/test/inventoryGridTest.cpp, entityTypeTest.cpp, partyTest.cpp (PartyTestFixture), inventoryTest.cpp (grid and container cases)

## audio/
- **AudioA::AudioManager** — LoadSound(index): `<GraphicsOverrides>/sounds/N.ogg|.flac|.wav|.mp3` if present, else the game sound (variant 0); used by GetMusic and GetSound

## game/
- **Game::CombatInitiative** (Party, Enemies); **CombatEncounterHandler** — GetInitiative (set in CheckAndDoCombatEncounter)
- **Game::Combat::CombatManager** — BeginCombat(bool partyFirst) (logged; enemies take no turns yet)
- **Game::GameRunner** — IsWithinReach lets living combatants through; ShowGrid blocks cells failing MovementManager::CannotMoveHere
- **Game::MovementManager** — Update: wall slide searches around the move's heading (GetHeadingBetween), no turning; WallSlide default on

## graphics/
- **graphics/model3d.hpp** — **Graphics::Model3D** — Load(.glb), SetInstances, Draw (instance buffer at attribute locations 4-7)
- **graphics/modelOverrides.hpp** — **Graphics::ModelOverrides** — BeginZone, TryReplace, Replaces, AddInstance, HasInstances, DrawInstances
- **Graphics::Renderer** — model and shadowModel programs (mModel3DShader, mShadowModel3DShader), DrawModelInstances, DrawModelShadows; Light.mSnow

## gui/
- **Gui::Widget** — GetParent, RaiseChildContaining(descendant) (draw a dragged item on top; not while iterating children)
- **Gui::InventoryScreen** — ShowNoRoomDialog(context, character); mDragSource raised after OnMouseEvent; mContainerEntityType
- **Gui::EquipmentSlot** — optional placeholder picture (weapon slot: none)
- **Gui::ItemArranger** — PlaceItems(begin, end, GridCell, slotDims, homogenous, addItem) using BAK::InventoryGrid (Gui::Grid removed)
- **Gui::InventorySlot** — lit picture (+44) only for the torch; size from the drawn picture
- **Gui::TextBox** — emphasised/italic words in bold text drawn with the shadow

## app/
- **list_sprites** (sprite names and pictures), **export_sounds** (sound variants, length, loudness, ADLMIDI rendering)
- **Config::Audio** — BackgroundSoundInterval (6), BackgroundSoundGap (5)
- shaders: model.vert/frag, shadowModel.vert/frag

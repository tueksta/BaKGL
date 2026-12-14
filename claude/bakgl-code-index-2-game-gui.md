# BaKGL code index

Per header: classes (`: bases`) and their methods. Generated from a graphify AST graph of bak/, game/, gui/, graphics/, audio/, app/main3d.cpp, app/config.*. Snapshot 2026-12-12 incl. Mac fixes; graphics/, app/ (lighting) and shaders/ updated 2026-12-14 (after cleanup patches 0032-0034).

## game/combat/ICombatStage.hpp
- **Game::Combat::ICombatStage** — DisplayText, CombatFinished, FlashCombatant, AnimateAttack, AnimateCombatant, SetCombatantUpdateIdle, SetCombatantDirection, SetCombatantAction, MoveCombatant

## game/combat/actionQueue.hpp
- **Game::Combat::ActionQueue** — HasAction, Pop, Push

## game/combat/actorStore.hpp
- **Game::Actor** — CalculateModelMatrix, ApplyFrame, GetAnimData, GetRenderData, GetRandomIdleInterval, AdvanceIdle, RandomiseIdleFrame, AdvanceIdleFrame, AdvanceAnimation, SetState, SetUpdateIdle, SetDirection, StartAnimation, Update, SetPosition
- **Game::ActorStore** — GetActors, Clear, SetSystems, GetActor, AddActor

## game/combat/combatManager.hpp
- **Game::Combat::CombatManager** : BAK::ICombatManager — CountCombatants, Cleanup, ClearGrid, SelectNextCombatantForTurn, SetCurrentCombatant, TickCombatEffectsAtEndOfTurn, ResurrectNighthawks, CheckCombatFinished, StartNextTurn, FinishTurn, Execute, ExecuteAction, CanAttack, CanMoveTo, ComputeGrid, GetCurrentCombatant, GetCombatants, GetCombatant, ToggleDisplayAllCells, SetDisplayAllCells, SetGridColor, GetGrid, GetGridCellColor, IsCombatActive, OnHoverChanged, CompleteAttack, CompleteMove, EndCombat, GridCellClicked, DisableCells, BeginCombat, AddCombatant, DoFlee, DoAutobattle, DoRest, DoDefend, SetUsingCrossbow, SetCastingSpell

## game/combat/combatStage.hpp
- **Game::Combat::CombatStage** : ICombatStage — GetActor, IsAnimationActive, GetActorStore, OnTimeDelta, SetSystems, SetCombatManager, FlashCombatant, DisplayText, CombatFinished, AnimateAttack, AnimateCombatant, SetCombatantUpdateIdle, SetCombatantDirection, SetCombatantAction, MoveCombatant

## game/combat/flashAnimator.hpp
- **Game::Combat::FlashAnimator** : Gui::IAnimator — IsAlive, OnTimeDelta

## game/combat/frameAnimator.hpp
- **Game::Combat::FrameAnimator** : Gui::IAnimator — IsAlive, OnTimeDelta

## game/combat/grid.hpp
- **Game::Combat::GridElem**
- **Game::Combat::Grid** — IsDisabled, CanAttack, CanMoveTo, WithinBounds, GetRows, GetCols, GetIndex, Get

## game/combat/moveAnimator.hpp
- **Game::Combat::MoveAnimator** : Gui::IAnimator — IsAlive, OnTimeDelta

## game/combat/types.hpp
- **Game::Combat::Combatant** — IsExorcised, IsFleeing, IsDefending, IsPoisoned, IsDead, GetTurnPending
- **Game::Combat::Move**
- **Game::Combat::Attack**
- **Game::Combat::AnimateDeath**

## game/combatEncounterHandler.hpp
- **Game::CombatCheckResult**
- **Game::CombatEncounterHandler** — UpdatePostEncounterFlags, SetEnterCombatCallback, CheckAndDoCombatEncounter, CheckAvoidCombatDueToStealth, CalculateAvoidanceStealth, CheckCombatEncounter, CombatIsUnavoidable

## game/combatModelLoader.hpp
- **Game::AnimationRequest**
- **Game::AnimationMeta**
- **Game::CombatModelData**
- **Game::CombatModelLoader** — LoadMonsterSprites

## game/doorFrameAnimator.hpp
- **Game::DoorFrameAnimator** : Gui::IAnimator — IsAlive, OnTimeDelta

## game/encounterHandler.hpp
- **Game::EncounterHandler** — DoEventFlagEncounter, DoGDSEncounter, DoZoneEncounter, DoDialogEncounter, DoBlockEncounter, StartDialog, GetCombatHandler, DoEncounter, SetTransitionCallback

## game/gameRunner.hpp
- **Game::GridCellInfo**
- **Game::ClickableEntity**
- **Game::GameRunner** : BAK::IZoneLoader, BAK::ICameraManager — UpdateGridCellColors, UpdateOrthoProjection, GetZoneFieldOfView, GetOrthoViewDimensions, CheckAndRestoreOverheadView, UpdatePartyMarker, UpdatePartyMarkerScale, AnimateCrossPit, TriggerPitDeath, CheckPitDeath, SetCatapultFrame, StartGateAnimation, IndexToGridPos, FindEncounterByCombatIndex, CleanCombatsOnNewZone, ClearCombatActors, LoadWorldActors, UnloadWorldActors, LoadTileActors, OnTimeDelta, GetZoneRenderData, ShowOverheadHidden, HideOverheadHidden, RestoreFirstPersonVisibility, UpdateOverheadVisibility, MarkVisibleObjects, OnEnterTile, EnterCombatFromEncounter, CombatCompleted, IsCombatCameraActive, RestoreCameraAfterCombat, SetupCombatCamera, GetPartyMarker, GetMapIconsRenderData, HandleGridCellClick, ToggleUndergroundModels, InputDisabled, IsAnimationActive, OnDoorStateChanged, GetClipDisplayMode, GetClipRenderables, SetClipDisplayMode, IsGridVisible, ToggleDisplayAllCells, RemoveUndergroundCombatFloor, ShowCombatFloor, HideGrid, ShowGrid, SetHoveredEntity, HandleRightClick, CheckClickable, GetMovementManager, UpdateViewCamera, RunGameUpdate, CheckAndDoEncounter, DoEncounter, DoGenericContainer, LoadSystems, DoTransition, LoadZoneData, ZoomIn, ZoomOut, ShowFirstPersonView, ShowOverheadView, ToggleFollowRoad, LoadGame, DoTeleport

## game/gateAnimator.hpp
- **Game::GateAnimator** : Gui::IAnimator — Stop, IsAlive, OnTimeDelta

## game/glyphStore.hpp
- **Game::GlyphStore** — GetGlyph, GetRenderData, Init

## game/interactable/IInteractable.hpp
- **Game::IInteractable** — EncounterFinished, BeginInteraction

## game/interactable/building.hpp
- **Game::Interactable::Building** : IInteractable — StartDialog, EncounterFinished, TryDoInventory, TryDoGDS, TryDoLock, TryDoEncounter, DialogFinished, LockFinished, BeginInteraction

## game/interactable/catapult.hpp
- **Game::Interactable::Catapult** : Generic — DialogFinished

## game/interactable/chest.hpp
- **Game::Interactable::Chest** : IInteractable — LockFinished, TryUnlockChest, ShowChestContents, Explode, TryDisarmTrap, StartDialog, TryOpenChest, DialogFinished, EncounterFinished, BeginInteraction

## game/interactable/combatant.hpp
- **Game::Interactable::Combatant** : IInteractable — StartDialog, EncounterFinished, DialogFinished, BeginInteraction

## game/interactable/corpse.hpp
- **Game::Interactable::Corpse** : IInteractable — StartDialog, EncounterFinished, DialogFinished, BeginInteraction

## game/interactable/description.hpp
- **Game::Interactable::Description** : IInteractable — EncounterFinished, BeginInteraction

## game/interactable/door.hpp
- **Game::Interactable::Door** : IInteractable — StartDialog, EncounterFinished, CloseDoor, OpenDoor, LockFinished, DialogFinished, BeginInteraction

## game/interactable/factory.hpp
- **Game::InteractableFactory** — MakeRightClickInteractable, MakeInteractable

## game/interactable/generic.hpp
- **Game::Interactable::Generic** : IInteractable — StartDialog, EncounterFinished, DialogFinished, DoEncounter, BeginInteraction

## game/interactable/ladder.hpp
- **Game::Interactable::Ladder** : IInteractable — StartDialog, EncounterFinished, DialogFinished, LockFinished, BeginInteraction

## game/interactable/pit.hpp
- **Game::Interactable::Pit** : IInteractable — EncounterFinished, StartDialog, DialogFinished, BeginInteraction

## game/interactable/tomb.hpp
- **Game::Interactable::Tomb** : IInteractable — ShowTombContents, StartDialog, EncounterFinished, DoEncounter, DigTomb, DialogFinished, BeginInteraction

## game/mapIcons.hpp
- **Game::MapIcons** — GetDimensions, GetObject, GetRenderData, Init

## game/movementManager.hpp
- **Game::PitCross**
- **Game::MovementManager** — CommitPendingMove, RotateTowardOpenHeading, GetOpenDirectionFollowRoad, CanMoveFollowRoad, GetFollowRoadCellCenter, GetDoorIndex, GetWallSlide, SetWallSlide, GetClipEnabled, SetClipEnabled, UpdateTerrainHeight, RefreshAfterZoneLoad, ClearFollowRoad, SetFollowRoadButtonVisible, ToggleFollowRoad, GetOpenDirection, ComputeTerrainHeight, GetPitCross, IsOnPit, IsOnRoad, CannotMoveHere, ApplyPendingTurn, Update, SetSpeedScale, MoveRight, MoveLeft, MoveBackward, MoveForward, GetDefaultHeight, SetDefaultHeight, SetDoorLocations, SetSystems

## game/pitAnimator.hpp
- **Game::PitAnimator** : Gui::IAnimator — GetPosition, IsAlive, OnTimeDelta

## game/systems.hpp
- **Intersectable** — GetLocation, Intersects, GetId
- **Clickable** — GetId
- **Renderable** — CalculateModelMatrix, SetObject, GetVisible, SetVisible, GetInstanceColor, GetObject, GetLocation, GetModelMatrix, GetId
- **Tickable** — GetId
- **DynamicRenderable** — GetVisible, SetVisible, GetInstanceColor, GetRenderData, GetObject, GetLocation, GetModelMatrix, GetId
- **CollisionItem** — GetEntityType, GetModelClip, GetScale, GetRotationY, GetBakLocation
- **Systems** — GetAllowables, GetBlockables, GetClickables, GetSprites, GetDynamicRenderables, GetRenderables, GetIntersectables, GetTextRenderables, ClearTextRenderables, RemoveTextRenderable, GetTextRenderable, AddTextRenderable, RunIntersection, GetNearbyCollisions, AddAllowable, AddBlockable, EnableSprite, AddSprite, RemoveClickable, RemoveDynamicRenderable, AddDynamicRenderable, SetRenderableFrame, EnableRenderable, RemoveRenderable, AddRenderable, AddClickable, AddIntersectable, GetNextItemId

## game/textAnimator.hpp
- **Game::TextAnimator** : Gui::IAnimator — IsAlive, OnTimeDelta

## game/zoomManager.hpp
- **Game::ZoomManager** — CanZoomOut, CanZoomIn, GetDefaultCameraHeight, GetFocalLengthScale, CalculateZoom, DefaultZoom, ZoomOut, ZoomIn, LoadZoneDefaults

## graphics/IGuiElement.hpp
- **Graphics::IGuiElement** — ClearChildren, RemoveChild, AddChildBack, AddChildFront, GetChildren, GetPositionInfo, GetDrawInfo

## graphics/cube.hpp
- **Graphics::Cuboid** — ToMeshObject

## graphics/framebuffer.hpp
- **Graphics::FrameBuffer** — GenFrameBufferGL, AttachTexture, AttachDepthTexture, UnbindGL, BindGL

## graphics/glfw.hpp
- **Graphics::DestroyGlfwWindow**

## graphics/frustum.hpp
- **Graphics::Frustum** — FromMatrix (planes from a view-projection), IntersectsSphere, IntersectsBox
- **Graphics::WorldRadius** (free) — bounding radius under a model matrix

## graphics/glResources.hpp
- **Graphics::GLObject<Type>** — Create, Get, Reset (owns one texture / framebuffer / renderbuffer / vertex array; aliases GLTexture, GLFramebuffer, GLRenderbuffer, GLVertexArray)
- **MakeTexture2D, MakeColorFramebuffer, CheckFramebuffer** (free)
- **Graphics::ScopedFramebuffer** — restores bound framebuffer + viewport
- **Graphics::ScopedCapability** — glEnable/glDisable for a scope, then restores

## graphics/glm.hpp
- **UVec2Hash**

## graphics/gpuTimer.hpp
- **Graphics::GpuTimers** — Begin, End, Idle, GetMs, GetCpuMs (GL_TIME_ELAPSED ring per pass: Shadow, Sky, Scene, Post, Picking, Gui; never blocks)

## graphics/guiRenderer.hpp
- **Graphics::GuiCamera** — DisableScissor, ScissorRegion, UpdateModelViewMatrix, CalculateMatrices
- **Graphics::GuiRenderer** — Draw, RenderGuiImpl, SetPixelRatio, RenderGui

## graphics/guiTypes.hpp
- **Graphics::DrawInfo**
- **Graphics::PositionInfo**

## graphics/inputHandler.hpp
- **Graphics::InputHandler** — CharacterAction, KeyboardAction, MouseScrollAction, MouseMotionAction, MouseAction, HandleMouseScrollCallback, HandleMouseMotionCallback, HandleMouseCallback, HandleCharacterCallback, HandleKeyboardCallback, HandleMouseInput, HandleInput, BindMouseScroll, BindMouseMotion, BindMouse, BindCharacter, BindPressed, Bind, SetHandleInput, BindKeyboardToWindow, BindMouseToWindow

## graphics/line.hpp
- **Graphics::Line** — draw, updateLine, setLine, setColor, setMVP

## graphics/meshObject.hpp
- **Graphics::MeshObject** — GetNumVertices
- **Graphics::MeshObjectStorage** — size, GetObject, AddObject

## graphics/opengl.hpp
- **Graphics::GLBuffer**
- **Graphics::VertexArrayObject** — GenVertexArrayGL, UnbindGL, BindGL
- **Graphics::GLBuffers** — SetAttribDivisor, BindArraysGL, BindAttribArrayGL, GenBufferGL, AddTextureBuffer, AddElementBuffer, AddBuffer, GetGLBuffer
- **Graphics::TextureBuffer** — LoadTexturesGL, MakeTexture2DArray, MakePickBuffer, MakeDepthBuffer, GetId, UnbindGL, BindGL
- **Graphics::PixelPackBuffer** — GenBufferGL, Unmap, Map, GetId, UnbindGL, BindGL

## graphics/postProcess.hpp
- **Graphics::PostProcess** — BeginScene, EndScene(Effects, viewport), RedrawLast, HasFrame, GetSize; private Composite, CopyToWindow (MSAA scene image -> resolve -> god rays + AO at half res -> composite/grade into final texture -> copy into window)
- **Graphics::PostProcess::GodRays / AmbientOcclusion / Grade / Effects**

## graphics/quad.hpp
- **Graphics::Quad** — ToMeshObject

## graphics/renderData.hpp
- **Graphics::RenderData** — Bind, LoadData

## graphics/renderer.hpp
- **Graphics::TextRenderable**
- **Graphics::Light** — direction, colours, fog, heat shimmer, time, mClouds (CloudLayer), mCloudShadow
- **Graphics::PickShaderUniforms**
- **Graphics::WorldShaderUniforms** — For(shader) (land and sprite programs)
- **Graphics::Text3DShaderUniforms**
- **Graphics::DepthMapShaderUniforms**
- **Graphics::DrawStats**
- **Graphics::Renderer** — DrawSky, UpdateCloudShadows (both forward to SkyRenderer), DrawWithShadow, DrawDepthMap, DrawForPicking, DrawText3D, SetPickPosition, TakeStats, SetDrawDistance, CheckHover, DecodeEntityId, EndDepthMapDraw, BeginDepthMapDraw, StartPickReadback, GetHoveredEntity, GetClickedEntity; private InFrustum, CullFrustum, ForEachCandidate (frustum + SpatialGrid culling)

## graphics/shaderProgram.hpp
- **ShaderProgramHandle** — GetHandle, GetUniformLocation, SetUniform, UseProgramGL
- **ShaderProgram** — LoadFileContents, FindFile, CompileShader, GetProgramId, Compile; LoadSource / AppendExpanded (#include "x.glsl", each file once, nested; #line keeps error lines; errors list "file number = name")

## graphics/skyRenderer.hpp
- **Graphics::CloudLayer** — cover, offset, scale, dome centre/radii; IsVisible
- **Graphics::SkyBody**, **Graphics::SkyState** (incl. mClouds)
- **Graphics::SkyRenderer** — Draw(viewProjection, cameraPosition, SkyState), UpdateCloudShadows, GetCloudShadows; private UpdateCloudCache (768^2 cube, one face per frame, all on a jump); texture units 4 (cloud cache), 5 (cloud shadows)

## graphics/spatialGrid.hpp
- **Graphics::SpatialGrid** — Build, IsBuiltFor, Invalidate, SetAlwaysTested, Query (frustum -> candidate indices)

## graphics/sphere.hpp
- **Sphere** — computeFaceNormal, addIndices, addTexCoord, addNormal, addVertex, clearArrays, buildInterleavedVertices, buildVerticesFlat, buildVerticesSmooth, printSelf, getInterleavedVertices, getInterleavedStride, getInterleavedVertexSize, getInterleavedVertexCount, getLineIndices, getIndices, getTexCoords, getNormals, getVertices, getLineIndexSize, getIndexSize, getTexCoordSize, getNormalSize, getVertexSize, getTriangleCount, getLineIndexCount, getIndexCount, getTexCoordCount, getNormalCount, getVertexCount, setSmooth, setStackCount, setSectorCount, setRadius, set, getStackCount, getSectorCount, getRadius

## graphics/spriteQuad.hpp
- **Graphics::SpriteQuad** — GetNumVertices
- **Graphics::SpriteQuadStorage** — size, GetObject, AddObject

## graphics/sprites.hpp
- **Graphics::Sprites** — GetDimensions, Get, GetRect, size, LoadTexturesGL, UnbindGL, BindGL
- **Graphics::TemporarySpriteHandle**
- **Graphics::DestroySpriteSheet**

## graphics/texture.hpp
- **Graphics::Texture** — SetRepeat, GetTexture, GetDims, GetTargetHeight, GetTargetWidth, GetHeight, GetWidth, GetRegion, Invert, SetPixel, GetPixel
- **Graphics::TextureStore** — size, GetMaxWidth, GetMaxHeight, GetMaxDim, GetTexture, GetTextures, AddTexture

## gui/IAnimator.hpp
- **Gui::IAnimator** — IsAlive, OnTimeDelta

## gui/IDialogDisplay.hpp
- **Gui::IDialogDisplay** — Clear, ShowFlavourText, DisplaySnippet, DisplayPlayer

## gui/IDialogScene.hpp
- **Gui::IDialogScene** — DialogFinished, DisplayPlayerBackground, DisplayNPCBackground
- **Gui::NullDialogScene** : IDialogScene — DialogFinished, DisplayPlayerBackground, DisplayNPCBackground
- **Gui::DynamicDialogScene** : IDialogScene — ResetDialogFinished, SetDialogFinished, DialogFinished, DisplayPlayerBackground, DisplayNPCBackground

## gui/IGuiManager.hpp
- **Gui::IGuiManager** — GetMainView, GetCameraManager, SetCameraManager, GetCombatManager, GetCombatUI, SetCombatManager, DoTeleport, SaveBookmark, SaveGame, LoadGame, GetScreenStack, AddAnimator, SetCombatSequenceActive, IsWordLockOpened, IsLockOpened, ExitLock, PartyDied, ShowCureScreen, ShowTeleport, ShowChapterRecap, ShowGameStartMap, ShowFullMap, ShowCast, ShowCamp, ShowLock, ExitInventory, SelectItem, ExitCombat, EnterCombat, ShowContainer, ShowInventory, ExitSimpleScreen, ShowCharacterPortrait, DoChapterTransition, PlayCutscene, StartDialog, ExitGDSScene, EnterGDSScene, EnterMainMenu, EnterMainView, InCombatView, InMainView, DoFade

## gui/IMainView.hpp
- **Gui::IMainView** — ClearHeldNavigationButton, GetHeldNavigationButton, SetInMapView, SetZoomInVisible, SetZoomOutVisible, SetFollowRoadActive, SetFollowRoadVisible, SetCanSaveBookmark, SetHeading

## gui/actors.hpp
- **Gui::Actors** — GetActorA, GetActor, GetSpriteSheet

## gui/animator.hpp
- **Gui::LinearAnimator** : IAnimator — IsAlive, OnTimeDelta

## gui/animatorStore.hpp
- **Gui::AnimatorStore** — OnTimeDelta, AddAnimator

## gui/backgrounds.hpp
- **Gui::Backgrounds** — GetScreen, GetSpriteSheet

## gui/bookPlayer.hpp
- **Gui::BookPlayer** — RenderPage, GetBackground, AdvancePage, PlayBook

## gui/button.hpp
- **Gui::Button** : Widget — SetDimensions

## gui/callbackDelay.hpp
- **Gui::CallbackDelay** : IAnimator — IsAlive, OnTimeDelta

## gui/camp/campScreen.hpp
- **Gui::Camp::CampScreen** : Widget, NullDialogScene — AddChildren, Exit, HandleButton, FinishedTicking, OnPostTick, HandleTick, StartCamping, GetHour, HandleDotClicked, AnyCharacterCanHeal, SetText, ShowInnDialog, GetInnCost, DialogFinished, BeginCamp, OnMouseEvent

## gui/camp/clock.hpp
- **Gui::Camp::detail::CampDest** : Widget — Exited, Entered, SetHighlighted, SetCurrent, GetCurrent

## gui/cast/castScreen.hpp
- **Gui::Cast::CastScreen** : Widget, NullDialogScene — AddChildren, ChangeSymbol, HandleButton, Exit, DialogFinished, HandleSpellHighlighted, CastSpell, HandleSpellPower, HandleSpellClicked, SetActiveCharacter, PrepareLayout, BeginCast, OnMouseEvent

## gui/cast/powerRing.hpp
- **Gui::Cast::detail::PowerTick** : Widget — Exited, Entered, SetSprite, Reset, SetEnabledState
- **Gui::Cast::PowerRing** : Widget — HandleTimeTick, Ready, HandleTickClicked, Animate

## gui/cast/symbol.hpp
- **Gui::Cast::detail::Icon** : Widget — Exited, Entered, SetHighlighted
- **Gui::Cast::Symbol** : Widget — AddChildren, GetSymbolIndex, GetSpells, OnMouseEvent, SetSymbol, SetActiveCharacter, Hide

## gui/centeredImage.hpp
- **Gui::CenteredImage** : Widget — AddChildren, SetImage

## gui/choiceScreen.hpp
- **Gui::ChoiceScreen** : Widget — Choose, StartChoices

## gui/clickButton.hpp
- **Gui::ClickButtonBase** : Widget — RightMousePressed, LeftMousePressed, OnMouseEvent
- **Gui::ClickButton** : ClickButtonBase — UpdateState, AddChildren, MouseMoved, LeftMouseReleased, LeftMousePressed, OnMouseEvent, SetDimensions, SetText
- **Gui::ClickButtonImage** : ClickButtonBase — AddChildren, SetColorMode, SetColor, SetTexture, CenterImage, MouseMoved, LeftMouseReleased, LeftMousePressed, OnMouseEvent

## gui/combat/combatScreen.hpp
- **Gui::Combat::CombatScreen** : Widget, BAK::ICombatUI — HandleButton, AddChildren, Retreat, ExitCombat, PrintCrossbowInformation, PrintCastInformation, PrintMeleeInformation, PrintCharacterInformation, UpdateActiveCharacter, RefreshGui, StartDialog, OnMouseEvent, ResetDisplay, DisplayMeleeInfo, SetSelectedCharacter

## gui/compass.hpp
- **Gui::Compass** : Widget — UpdateCompassHeading, SetHeading

## gui/contents.hpp
- **Gui::ContentsScreen** : Widget — ContinueCutscene, DismissTooltip, ShowTooltip, PlayChapter, AddChildren, SetUnlockedChapters

## gui/core/buttonTextures.hpp
- **Gui::ButtonTextures**

## gui/core/doubleClickStateMachine.hpp
- **Gui::DoubleClickStateMachine** — UpdateTime, HandleRelease, HandlePress

## gui/core/dragEvent.hpp
- **Gui::DragStarted**
- **Gui::Dragging**
- **Gui::DragEnded**

## gui/core/keyEvent.hpp
- **Gui::KeyPress**
- **Gui::Character**

## gui/core/line.hpp
- **Gui::Line** : Widget — CalculateLine, GetEnd, GetStart, SetPoints

## gui/core/mouseEvent.hpp
- **Gui::LeftMousePress**
- **Gui::LeftMouseRelease**
- **Gui::LeftMouseDoublePress**
- **Gui::RightMousePress**
- **Gui::RightMouseRelease**
- **Gui::MouseMove**
- **Gui::MouseScroll**

## gui/core/widget.hpp
- **Gui::ClipRegionTag**
- **Gui::ImageTag**
- **Gui::RectTag**
- **Gui::Widget** : Graphics::IGuiElement — InverseTransformEvent, TransformEvent, InverseTransformPosition, TransformPosition, Within, size, SetName, SetColor, SetColorMode, SetTexture, SetSpriteSheet, SetDimensions, SetRotation, AdjustPosition, SetPosition, GetDimensions, GetTopLeft, GetCenter, SetCenter, SetParent, ClearChildren, PopChild, RemoveChild, HaveChild, AddChildBack, AddChildFront, GetPositionInfo, GetDrawInfo, PropagateUp, OnMouseEvent, OnKeyEvent, OnDragEvent, SetInactive, SetActive

## gui/cursor.hpp
- **Gui::Cursor** : Widget — UpdateCursor, GetSprites, GetCursor, Show, Hide, PopCursor, PushCursor, Clear

## gui/cutscenePlayer.hpp
- **Gui::CutscenePlayer** : Widget — PlayBook, SceneFinished, BookFinished, Advance, OnMouseEvent, Play, QueueAction

## gui/dialogDisplay.hpp
- **Gui::DialogDisplay** : Widget, IDialogDisplay — SetActor, SetText, AddLabel, Clear, ShowFlavourText, DisplaySnippet, DisplayPlayer, ShowWorldViewPane

## gui/dialogRunner.hpp
- **Gui::DialogRunner** : Widget — GetAndPopTargetStack, CompleteDialog, RunDialog, ContinueDialogFromStack, ShowQueryChoices, ShowDialogChoices, MakeChoice, GetNextTarget, GetSnippet, DisplaySnippet, EvaluateSnippetActions, MouseMoved, LeftMousePressed, IsActive, OnMouseEvent, BeginDialog, SetInWorldView, SetDialogScene, GetAndResetPendingTeleport, GetLastChoice

## gui/dynamicTTM.hpp
- **Gui::DynamicTTM** : IDialogScene — GetPaletteColor, ClearText, Delay, FinishFrame, ShowNextFrame, StartFade, RenderDialog, DialogFinished, DisplayPlayerBackground, DisplayNPCBackground, AdvanceFrame, BeginScene, GetScene

## gui/fadeScreen.hpp
- **Gui::FadeScreen** : Widget — FadeOut, FadeIn, OnMouseEvent

## gui/fontManager.hpp
- **Gui::Font** — GetSpriteSheet, GetFont
- **Gui::FontManager** — GetSpellFont, GetPuzzleFont, GetGameFont, GetBookFont, GetAlienFont

## gui/fullMap.hpp
- **Gui::FullMap** : Widget — AddChildren, UpdatePlayerPositionIcon, StartPlayerPositionFlasher, DismissPopup, PopulatePopup, SetPlayerLocation, UpdateLocation, DisplayChapterRecap, DisplayGameStartMode, DisplayMapMode, OnMouseEvent

## gui/gdsScene.hpp
- **Gui::GDSScene** : Widget, IDialogScene — DoExit, DoGoto, DoTemple, DoTeleport, DoRepair, DoBard, DoInn, EnterContainer, EvaluateHotspotAction, AddStaticTTM, DialogFinished, StartDialog, HandleHotspotRightClicked, HandleHotspotLeftClicked2, HandleHotspotLeftClicked, GetSceneHotspots, DisplayPlayerBackground, DisplayNPCBackground, EnterGDSScene

## gui/guiManager.hpp
- **Gui::GuiManager** : Widget, IGuiManager — FadeOutDone, FadeInDone, StartFadeIn, NotifyPartyChanges, CacheState, GetMainView, GetCameraManager, SetCameraManager, GetCombatManager, GetCombatUI, SetCombatManager, PopOnExitCallback, GetFontManager, GetCombatSequenceActive, SetCombatSequenceActive, PopScreen, PushScreen, IsWordLockOpened, IsLockOpened, ExitLock, ShowTeleport, ShowCureScreen, ShowChapterRecap, ShowGameStartMap, ShowFullMap, ShowCast, ShowCamp, ShowLock, ExitInventory, SelectItem, ExitCombat, EnterCombat, ShowContainer, ShowInventory, ExitSimpleScreen, ShowCharacterPortrait, DoTeleport, DoChapterTransition, DialogFinished, StartDialog, RemoveGDSScene, ExitGDSScene, EnterGDSScene, AddAnimator, OnTimeDelta, TeleportToGDS, PartyDied, EnterMainMenu, EnterMainView, InCombatView, InMainView, CutsceneFinished, PlayCutscene, DoFade, SetDebugDisableFades, SetZoneLoader, SaveBookmark, SaveGame, LoadGame, GetScreenStack, OnMouseEvent

## gui/hotspot.hpp
- **Gui::detail::HotspotBase** : Widget — Exited, Entered

## gui/icons.hpp
- **Gui::Icons** — GetSize, GetCastIcon, GetEncampIcon, GetTeleportIcon, GetFullMapIcon, GetInventoryLockIcon, GetInventoryModifierIcon, GetInventoryMiscIcon, GetCompass, GetCharacterHead, GetStippledBorderVertical, GetStippledBorderHorizontal, GetInventoryIcon, GetButtonTextures, GetPressedButton, GetButton

## gui/info/infoScreen.hpp
- **Gui::InfoScreen** : Widget — AddChildren, ToggleSkill, AdvanceCharacter, UpdateCharacter, SetSelectedCharacter

## gui/info/portrait.hpp
- **Gui::Portrait** : Widget — SetCharacter

## gui/info/ratings.hpp
- **Gui::Ratings** : Widget — SetCharacter

## gui/info/skills.hpp
- **Gui::Blood** : Widget — UpdateValue
- **Gui::Skill** : Widget — AddChildren, LeftMousePressed, OnMouseEvent, UpdateValue
- **Gui::Skills** : ClickButtonBase — UpdateSkills, OnMouseEvent

## gui/info/spells.hpp
- **Gui::SpellList** : Button — SetSpells
- **Gui::SpellsScreen** : Widget — AddChildren, Exit, OnMouseEvent, SetSelectedCharacter

## gui/inventory/containerDisplay.hpp
- **Gui::ContainerDisplay** : Widget — AddChildren, UpdateInventoryContents, ShowItemDescription, RefreshGui, SetContainer

## gui/inventory/details.hpp
- **Gui::Details** : Widget — AddChildren, MousePressed, MakeMoreInfo, ShowMoreInfo, HasMoreInfo, AddItem, OnMouseEvent

## gui/inventory/equipmentSlot.hpp
- **Gui::EquipmentSlot** : Widget — GetInventorySlot, HasItem, ClearItem, PropagateUp

## gui/inventory/inventoryScreen.hpp
- **Gui::InventoryScreen** : Widget — HandleItemSelected, CheckExclusivity, AddChildren, UpdateInventoryContents, UpdateGold, UpdatePartyMembers, UnhighlightDrops, HighlightValidDrops, ShowItemDescription, AdvanceNextPage, UseItem, CompleteTransferStack, MoveItemToEquipmentSlot, SplitStackBeforeMoveItemToContainer, MoveItemToContainer, SplitStackBeforeTransferItemToCharacter, TransferItemToCharacter, TransferItemFromShopToCharacter, TransferItemToShop, HaggleItem, BuyItem, SellItem, TransferItemFromContainerToCharacter, TransferItemFromCharacterToCharacter, ShowCharacter, ShowContainer, SetContainerTypeImage, ExitDetails, RefreshGui, StartDialog, GetCharacter, GetSelectedItem, PropagateUp, OnMouseEvent, SetContainer, ClearContainer, SetSelectionMode, SetSelectedCharacter

## gui/inventory/itemArranger.hpp
- **Gui::Grid** — Get, GetGrid, GetNextSlot, Occupy
- **Gui::ItemArranger**

## gui/inventory/modifiers.hpp
- **Gui::Modifiers** : Widget — AddChildren, UpdateModifiers

## gui/inventory/shopDisplay.hpp
- **Gui::ShopDisplay** : Widget — AddChildren, UpdateInventoryContents, ClearDiscounts, ShowItemDescription, GetDiscount, SetItemDiscount, CanBuyItem, GetBuyPrice, GetSellPrice, GetMaxPages, AdvanceNextPage, RefreshGui, SetContainer

## gui/inventory/splitStackDialog.hpp
- **Gui::SplitStackDialog** : Widget — TransferItem, UpdateAmountText, Decrease, Increase, BeginSplitDialog

## gui/label.hpp
- **Gui::Label** : Widget — SetText

## gui/lock/lock.hpp
- **Gui::Lock** : Widget — AddChildren, SetImageBasedOnLockType, SetUnlocked, SetLocked, AdjustShacklePosition

## gui/lock/lockScreen.hpp
- **Gui::LockScreen** : Widget — AddChildren, UpdateGold, UpdatePartyMembers, ExitDetails, ShowItemDescription, Unlocked, AttemptLock, ShowLockDescription, GetCharacter, RefreshGui, PropagateUp, OnMouseEvent, SetContainer, GetContainer, IsUnlocked, ResetUnlocked, SetSelectedCharacter

## gui/lock/moredhelScreen.hpp
- **Gui::MoredhelScreen** : Widget — AddChildren, CantOpenLock, Unlocked, EvaluateLock, IncrementTumbler, UpdateTumblers, RefreshGui, SetContainer, GetContainer, IsUnlocked, ResetUnlocked

## gui/lock/tumbler.hpp
- **Gui::Tumbler** : Widget — AddChildren, SetDigit, GetDigit, NextDigit, SetDigits

## gui/mainMenuScreen.hpp
- **Gui::MainMenuScreen** : Widget — AddSave, AddContents, AddPreferences, AddMainMenu, AddChildren, Load, StartNewGame, EnterMainView, BackToMainMenu, ShowSaveOrLoad, GetUnlockedChapter, ShowContents, ShowPreferences, SaveBookmark, CanSaveBookmark, OnMouseEvent, UpdateRestoreButton, EnterMainMenu

## gui/mainView.hpp
- **Gui::MainView** : Widget, IMainView — HandleMapView, HandleExit, HandleCast, HandleBookmark, HandleButton, ShowPortrait, ShowInventory, AddChildren, OnMouseEvent, ClearHeldNavigationButton, GetHeldNavigationButton, SetInMapView, SetZoomInVisible, SetZoomOutVisible, SetFollowRoadActive, SetFollowRoadVisible, SetCanSaveBookmark, UpdatePartyMembers, SetHeading

## gui/preferencesScreen.hpp
- **Gui::PreferencesScreen** : Widget — AddChildren

## gui/repair.hpp
- **Gui::Repair** : IDialogScene — HandleItemSelected, StartDialog, DisplayPlayerBackground, DisplayNPCBackground, DialogFinished, EnterRepair

## gui/saveScreen.hpp
- **Gui::SaveScreen** : Widget — AddChildren, RefreshGui, SaveSelected, DirectorySelected, RestoreGame, SaveGame, RemoveFile, RemoveDirectory, SaveBookmark, CanSaveBookmark, GetSelectedDirectory, HasSaves, SetSaveOrLoad, OnMouseEvent

## gui/scene.hpp
- **Gui::EnableClipRegion**
- **Gui::DisableClipRegion**
- **Gui::SceneSprite**
- **Gui::SceneRect**

## gui/screenStack.hpp
- **Gui::ScreenStack** : Widget — LogStack, HasChildren, Top, PopScreen, PushScreen, OnMouseEvent

## gui/scrollBar.hpp
- **Gui::ScrollBar** : Widget — AddChildren, SetBarPosition, OnMouseEvent, SetScale, SetDimensions

## gui/staticTTM.hpp
- **Gui::StaticTTM** — GetBackground, GetScene

## gui/teleportDest.hpp
- **** : Widget — Exited, Entered, SetCanReach, IsCanReach, OnMouseEvent, SetUnselected, SetSelected

## gui/teleportScreen.hpp
- **Gui::TeleportScreen** : Widget, IDialogScene — CalculateCost, AddChildren, MakeCostString, MakeTempleString, HandleTempleHighlighted, HandleTempleClicked, SetSourceTemple, OnMouseEvent, DialogFinished, DisplayPlayerBackground, DisplayNPCBackground

## gui/temple/cureScreen.hpp
- **Gui::CureScreen** : Widget, IDialogScene — AddChildren, UpdateCharacter, CalculateCureCost, SetSelectedCharacter, AdvanceCharacter, CureCharacter, EnterScreen, DialogFinished, DisplayPlayerBackground, DisplayNPCBackground

## gui/temple/temple.hpp
- **Gui::Temple** : IDialogScene — HandleItemSelected, HandleUnblessChoice, HandleBlessChoice, StartDialog, DisplayPlayerBackground, DisplayNPCBackground, DialogFinished, EnterTemple

## gui/textBox.hpp
- **Gui::TextBox** : Widget — SetText

## gui/textInput.hpp
- **Gui::TextInput** : Widget — CharacterEntered, RefreshText, KeyPressed, LeftMousePressed, SetFocus, GetText, SetText, OnKeyEvent, OnMouseEvent

## gui/tickAnimator.hpp
- **Gui::TickAnimator** : IAnimator — Continue, Pause, Stop, IsAlive, OnTimeDelta

## gui/townLabel.hpp
- **Gui::detail::TownLabelBase** : Widget — Exited, Entered

## gui/window.hpp
- **Gui::Window** : Widget — GetCursor, HideCursor, ShowCursor, OnMouseEvent

## app/celestial.hpp (header only)
- **Celestial::Body**, **Celestial::World** (air, sun, moons, tints, sun tilt, clouds, wind) — Midkemia, Timirianya, ForZone
- **CloudCover, CloudDome / MakeCloudDome, GradeFor, HorizonColor, PlaceBodies, CompanionDirection** (free)

## app/frameLighting.hpp
- **Celestial::FrameLightingInput**, **Celestial::FrameLighting** (Light, SkyState, sun height, direct light, day amount)
- **ComputeFrameLighting, PaletteSkyTint, CloudDomeForZone** (free)

## app/config.hpp
- **Config::Paths / Graphics / Logging / Audio / Game / Config** — LoadConfig, SaveGameSetting, SaveNonRotatingMap. Graphics: ResolutionScale, EnableShadows, EnableImGui, DrawDistance, Clouds, GodRays, AmbientOcclusion, ColorGrading, Debug*

## shaders/ (GLSL 330)
- Programs: directional (land), sprite, sky, shadowMap, pick, pick.sprite, instance, gui, text3d; full screen passes with fullscreen.vert.glsl: godRays, ambientOcclusion, composite, copy, cloudShadow. see_norm (geometry shader) unused.
- Shared includes: noise.glsl (Hash, Hash2, ValueNoise), cloudDome.glsl (dome uniforms, CloudDomeHit), clouds.glsl (CloudField, CloudDensity), light.glsl (Light struct + uniform), heatShimmer.glsl, worldLighting.glsl (SurfaceColor, CloudShadowAt, ShadowCalculation, LightSurface).
- sky.frag: AirAlong, SkyColor, Clouds (cache pass only), SideClouds/SideCloudRow/SideCloudField (horizon cumulus); skyMode 0 = sky + cached clouds, 1 = draw a cache face.

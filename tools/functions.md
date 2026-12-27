# Functions of the game that the mod hooks, calls or was made from

The names are those of `game::` in the SDK (`targets/switch/game/addresses.hpp`), which has the addresses for every version the mod runs on.
Here is where they were found: version 1.5.0, which the mod does **not** run on, is the one that others have worked out by name.
It isn't a list of all: the others in the SDK's table were found in other ways, and what they do is said where they are used.
Those at the end of a group with an address for 1.9.0 are not in the SDK, because nothing calls or hooks them.

## Link

| Function | 1.5.0 | What it does |
|---|---|---|
| `isPlayerActionButtonTrig` | `0x8bd430` | was a button for this action just pressed? The player's code asks for actions by number, not for buttons |
| `isPlayerActionButtonHold` | `0x8bd3bc` | the same: is it held? |
| `Player_updateMtxFromPhysics` | `0x873374` | once a frame while Link exists and the game isn't paused |
| `Player_setMtx` | `0x867838` | moves him (matrix, true, true), as Player::respawnAtRestartPos does |
| `Player_canStartClimb` | `0x86cb30` | may he start to climb? Ladders are something else |
| `Player_checkStartFlurryRush` | `0x865650` | starts a flurry rush if one was asked for and he is dodging |
| `Player_updateDoCommandFromAttentionType` | `0x86b204` | decides what A would do now |
| `Player_updateGroundContactState` | `0x87f9fc` | what he stands on or swims in |
| `Player_canStartBowSlowTime` | `0x86dbd0` | may the bow slow time? |
| `Player_isShieldEquippedImpl` | `0x888294` | is there a shield on his arm or back? |
| `Player_drawShield` | `0x88a048` | takes the shield in his hand |
| `PlayerNormal_whistle` | `0x837d3c` | once a frame: the whistle |
| `PlayerInfo_setMaxHeartValue` | `0x8546f0` | sets the maximum, and the save flag |
| `HorseRideInfo_rideActorByLink` | `0xe7c054` | what every way to mount ends in, for all riders |
| `PlayerNormal::calc_` (1.9.0 `0xca8ed8`) | `0x82e8f0` | ends him on life <= 0, once fairies and Mipha's Grace are used up |
| `Player::updateHpStaminaStatusEffectToGameData` (1.9.0 `0xcf0b94`) | `0x88f9b4` | every frame; lowers his life to the maximum |

## Items and inventory

| Function | 1.5.0 | What it does |
|---|---|---|
| `act_triggerGetAnotherItemDemo` | `0x73b7b4` | hands over what was in a chest |
| `act_triggerGetItemDemo` | `0x73b870` | hands over an object that is touched |
| `OnUiActorMgr_playUseItemAnim` | `0x907c88` | Link eats, in the menu |
| `ScreenPauseMenu_equipOrUnequipSelectedPouchItem` | `0xa3b994` | puts on or takes off what is picked in the inventory |
| `ScreenPauseMenu_useInventoryItemAndApplyEffect` | `0xa3b2e8` | uses up what is picked |
| `ScreenSystemWindow00_updateInventoryUnequippedItemCommandButtons` | `0xa62044` | the buttons of an item's window: gear he doesn't wear |
| `ScreenSystemWindow00_updateInventoryItemCommandButtonsByItemType` | `0xa61f04` | the same: what can be used up |
| `ScreenSystemWindow00_onButtonDownEnd` | `0xa64864` | a button of that window was pressed |
| `CookPotRoot_handleMessage` | `0x358920` | messages to a cooking pot |
| `ScreenMessageGet::onOpenStart` (1.9.0 `0xe2a30c`) | `0xa24364` | the window that shows what was found |

## Actors and the map

| Function | 1.5.0 | What it does |
|---|---|---|
| `RootAi_getMapUnitParam_string` | `0xd66508` | a text from an actor's map object |
| `RootAi_getMapUnitParam_bool` | `0xd66694` | the same, yes or no |
| `RootAi_getMapUnitParam_int` | `0xd665a4` | the same, a whole number |
| `RootAi_getMapUnitParam_float` | `0xd665f4` | the same, a number |
| `LevelSensor_scaleActor` | `0xe42ce4` | should this map object be another, stronger actor? |
| `DropData_init` | `0x6db324` | rolls what an enemy drops, when it appears |
| `WeaponRootAI_enter` | `0xe1ef0c` | a weapon's AI starts: it has its place and hasn't moved |
| `InfoData_getInt` | `0xd30394` | a number from ActorInfo, by actor and key |
| `InfoData_getIntByKey` | `0xd2f078` | the same from a row already looked up |
| `Weapon_prepareInit` | `0x2e0884` | runs for every weapon, bow and shield made |
| `act_getArmorDefenceAddLevelForActor` | `0xe2bcc4` | the defence of a piece that is worn |
| `HiddenKorokRoot_callHiddenKorokFoundDemo` | `0x430214` | a hidden Korok was found |
| `AutoPlacementMgr::doSpawn` (1.9.0 `0xb1711c`) | `0x65714c` | makes the enemies that turn up around Link |
| `Actor::getMaxHp_` (1.9.0 `0x120b930`) |  | reads the life in the general parameters |
| `NPCClerkRoot::handleMessage_` (1.9.0 `0x98d814`) |  | messages to a seller, Link's hand on a good too |

## Events and scenes

| Function | 1.5.0 | What it does |
|---|---|---|
| `EventPlayer_handleEventSkip` | `0x8ade40` | once a frame for the event that is running: its skip |
| `DemoInfo_isForbidSkip` | `0xda5d08` | does the cutscene forbid to be skipped? |
| `ResEventFlowFile_ResCast` | `0xc8a318` | makes a loaded event flow ready: every pointer becomes an address |
| `ResEventFlowFile_Unrelocate` | `0xc8a358` | the way back, before the file goes |
| `Builder_Build` | `0xc8917c` | finds out which actions the entry of a flow can reach |
| `changeSceneForCDungeonToMainField` | `0x7be43c` | works out where a shrine is and changes the scene to there |
| `ChangeScene_enter` | `0xd8774` | event action: every other change of scene |
| `ChangeSceneBase_initWarpEventFlow` | `0xd8d70` | chooses the event that plays on arrival |
| `changeSceneImpl` | `0x7bbd98` | changes the scene |
| `startWarpDemo` | `0xa9ed78` | fast travel |
| `SceneMgr_getMapPosition` | `0x89646c` | where a place is, by its name |
| `isWarpProhibited` | `0x8fdb3c` | may Link travel now? The map asks before it offers to |
| `TimeMgr_calc` | `0x10e7264` | the clock, once a frame |
| `TimeMgr_setTime` | `0x10e7fe4` | sets the clock |
| `ToCDungeon` (1.9.0 `0x770ac0`) | `0x29aa98` | event action: a shrine's lift going down |
| `FromCDungeonToMainField` (1.9.0 `0x688d08`) | `0x17042c` | event action: the lift going up, or the monk |

## Text

| Function | 1.5.0 | What it does |
|---|---|---|
| `LetterAnimControl_Update` | `0xbd94d4` | writes out the letters of a dialog |
| `ScreenMessageDialog_onUpdate` | `0x10b3920` | a dialog's box, once a frame |
| `MessageMgr_getMessageSet` | `0xbe473c` | a message file by its name |
| `MessageMgr_getLayoutMessageSet` | `0xbe4854` | the message file of a layout |
| `TextSearcher_SearchText` | `0xbe72b4` | the text of one box of a layout |
| `UI_openDungeonTitleOrMessage` | `0x10a7774` | a voice from afar: text low on the screen |
| `UI::isDungeonMessageClosed` (1.9.0 `0x13e8c88`) | `0x10a5db0` | is no such text up? |

## Saves and menus

| Function | 1.5.0 | What it does |
|---|---|---|
| `SaveMgr_openSaveFile` | `0xe05560` | opens each file of a save, on the save thread |
| `ScreenTitle_onUpdate` | `0xa6a3f0` | the title screen, once a frame |
| `resetSaveSystemForNewGame` | `0xa6b178` | makes the flags those of a new game |
| `getGameOverScreenResult` | `0xa968b4` | what was chosen on the Game Over screen: 7 continue, 6 quit |
| `ScreenGameOver_onOpenStart` | `0xa0a5f4` | the Game Over screen opens |
| `formatDate` | `0xa9e034` | writes the date of a save |
| `ScreenSystemWindow01_setSaveSlotInfoPanes` | `0xa684cc` | fills in a slot of the save screen |
| `ScreenSystemWindow01_setSaveSlotButtonInfoPanes` | `0xa6889c` | the same for its button |
| `SaveSystem_getSlotInfoByRecency` | `0x914dc8` | which slot is the first, second... in the list |
| `TriggerParam::getVec3fFlag` (1.9.0 `0x1144ae8`) | `0xdf266c` | a flag that is a place; read by us in memory |
| `gdt::getF32ByKey` (1.9.0 `0xd3a170`) | `0x8ff2d4` | shows where the flags' manager is |
| `Title::stateFileSelect_run` (1.9.0 `0xd602d8`) | `0x92e8e8` | leaves the title screen when "done" is set |
| `Title::titleShowDlcWindowAndRecordAocVersion` (1.9.0 `0xd6011c`) |  | reads the DLC's version as dlc.hpp does |
| `aoc::Manager::loadAocMainFieldPack` (1.9.0 `0x10cc4c4`) |  | the overworld from the DLC |
| `eui::Screen::invokeSoundLink2Event_` (1.9.0 `0xde0888`) |  | plays a sound through a screen |
| `eui::Screen::isOpened` (1.9.0 `0xf6e08c`) |  | state 2; isOpening (f6e0a4): state 1 |

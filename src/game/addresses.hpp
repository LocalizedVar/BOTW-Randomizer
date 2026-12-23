#pragma once
// Where things are in `main` of game version 1.9.0, counted from its start: base::At(game::...).
// The names are those of the game's functions as far as they are known.
#include <cstdint>

namespace game {

// Functions
inline constexpr uint32_t Builder_Build = 0x00a3c70;                                                        // evfl::FlowchartContext::Builder::Build
inline constexpr uint32_t ResEventFlowFile_ResCast = 0x00a57a0;                                             // evfl::ResEventFlowFile::ResCast
inline constexpr uint32_t ResEventFlowFile_Unrelocate = 0x00a57e0;                                          // evfl::ResEventFlowFile::Unrelocate
inline constexpr uint32_t ChangeScene_enter = 0x0616cf4;                                                    // action::ChangeScene::enter_
inline constexpr uint32_t ChangeSceneBase_initWarpEventFlow = 0x06171f0;                                    // action::ChangeSceneBase::initWarpEventFlow
inline constexpr uint32_t takeArmorOff = 0x0766990;                                                         // take armor off (Undress)
inline constexpr uint32_t Weapon_prepareInit = 0x07a7924;                                                   // act::Weapon::prepareInit_
inline constexpr uint32_t CookPotRoot_handleMessage = 0x081af24;                                            // ai::CookPotRoot::handleMessage
inline constexpr uint32_t HiddenKorokRoot_callHiddenKorokFoundDemo = 0x08f682c;                             // ai::HiddenKorokRoot::callHiddenKorokFoundDemo
inline constexpr uint32_t TreasureBox_loadParams = 0x0a9d7a4;                                               // ai::TreasureBox::loadParams_
inline constexpr uint32_t DropData_init = 0x0b91134;                                                        // act::DropData::init
inline constexpr uint32_t startGetItemEvent = 0x0be1db0;                                                    // start the get-item event for an item actor (private)
inline constexpr uint32_t act_giveItem = 0x0be1630;                                                         // act::setItemDataToPouch(name, modifier): what events hand over
inline constexpr uint32_t act_triggerGetAnotherItemDemo = 0x0be1e30;                                        // act::triggerGetAnotherItemDemo
inline constexpr uint32_t act_triggerGetItemDemo = 0x0be1ee0;                                               // act::triggerGetItemDemo
inline constexpr uint32_t changeSceneImpl = 0x0c4d468;                                                      // changeSceneImpl
inline constexpr uint32_t changeSceneForCDungeonToMainField = 0x0c4e394;                                    // changeSceneForCDungeonToMainField
inline constexpr uint32_t PlayerPullSword_calc = 0x0c88eac;                                                 // action::PlayerPullSword::calc_
inline constexpr uint32_t PlayerNormal_whistle = 0x0cb1208;                                                 // act::PlayerNormal::x_6e (whistle)
inline constexpr uint32_t PlayerInfo_setMaxHeartValue = 0x0cc70e4;                                          // act::PlayerInfo::setMaxHeartValue
inline constexpr uint32_t PlayerInfo_setLifeForPlayerActor = 0x0cc7150;                                     // act::PlayerInfo::setLifeForPlayerActor
inline constexpr uint32_t PlayerInfo_getLifeFromPlayerActor = 0x0cc7184;                                    // act::PlayerInfo::getLifeFromPlayerActor
inline constexpr uint32_t Player_checkStartFlurryRush = 0x0cd4774;                                          // act::Player::checkStartFlurryRush
inline constexpr uint32_t Player_setMtx = 0x0cd6014;                                                        // act::Player::setMtx
inline constexpr uint32_t Player_updateDoCommandFromAttentionType = 0x0cd82d8;                              // act::Player::updateDoCommandFromAttentionType
inline constexpr uint32_t Player_canStartClimb = 0x0cd9244;                                                 // act::Player::canStartClimb
inline constexpr uint32_t Player_canStartBowSlowTime = 0x0cda080;                                           // act::Player::canStartBowSlowTime
inline constexpr uint32_t Player_updateMtxFromPhysics = 0x0cdd7bc;                                          // Player::updateMtxFromPhysics
inline constexpr uint32_t Player_updateGroundContactState = 0x0ce5240;                                      // act::Player::updateGroundContactState
inline constexpr uint32_t Player_isShieldEquippedImpl = 0x0cec33c;                                          // act::Player::isShieldEquippedImpl
inline constexpr uint32_t Player_drawShield = 0x0ced2c0;                                                    // act::Player::drawShield
inline constexpr uint32_t SceneMgr_getMapPosition = 0x0cf5dac;                                              // SceneMgr::getMapPosition
inline constexpr uint32_t EventPlayer_handleEventSkip = 0x0d0a244;                                          // event::EventPlayer::handleEventSkip
inline constexpr uint32_t isPlayerActionButtonHold = 0x0d16f0c;                                             // isPlayerActionButtonHold
inline constexpr uint32_t isPlayerActionButtonTrig = 0x0d16f74;                                             // isPlayerActionButtonTrig
inline constexpr uint32_t isWarpProhibited = 0x0d394c0;                                                     // gdt::isWarpProhibited
inline constexpr uint32_t getS32ByKey = 0x0d39780;                                                          // gdt::getS32ByKey
inline constexpr uint32_t setS32ByKey = 0x0d39ae0;                                                          // gdt::setS32ByKey
inline constexpr uint32_t setBoolByKey = 0x0d39ba0;                                                         // gdt::setBoolByKey
inline constexpr uint32_t getBoolByKey = 0x0d39c60;                                                         // gdt::getBoolByKey
inline constexpr uint32_t OnUiActorMgr_playUseItemAnim = 0x0d4279c;                                         // OnUiActorMgr::playUseItemAnim
inline constexpr uint32_t SaveSystem_getSlotInfoByRecency = 0x0d4ecc0;                                      // SaveSystem::getSlotInfoByRecency
inline constexpr uint32_t ShopList_fill = 0x0d51008;                                                        // makes a shop's list from its .bshop
inline constexpr uint32_t ShopList_saveStock = 0x0d51ae4;                                                   // writes what is left in the save
inline constexpr uint32_t MapAppDataMgr_placeIconByTypeAtPos = 0x0d8b6b8;                                   // ui::MapAppDataMgr::placeIconByTypeAtPos
inline constexpr uint32_t pouchTypeOfItem = 0x0d91414;                                                      // pouch item type of an item name
inline constexpr uint32_t PauseMenuDataMgr_cannotGetItem = 0x0d91198;                                       // ui::PauseMenuDataMgr::cannotGetItem
inline constexpr uint32_t PauseMenuDataMgr_hasItem = 0x0d940e8;                                             // ui::PauseMenuDataMgr::hasItem
inline constexpr uint32_t PauseMenuDataMgr_checkAddOrRemoveItem = 0x0d94c40;                                // ui::PauseMenuDataMgr::checkAddOrRemoveItem
inline constexpr uint32_t PauseMenuDataMgr_getEquippedItem = 0x0d9942c;                                     // ui::PauseMenuDataMgr::getEquippedItem
inline constexpr uint32_t ScreenGameOver_onOpenStart = 0x0e124a8;                                           // ui::ScreenGameOver::onOpenStart
inline constexpr uint32_t ScreenPauseMenu_useInventoryItemAndApplyEffect = 0x0e3ed1c;                       // ui::ScreenPauseMenu::useInventoryItemAndApplyEffect
inline constexpr uint32_t ScreenPauseMenu_equipOrUnequipSelectedPouchItem = 0x0e3f378;                      // ui::ScreenPauseMenu::equipOrUnequipSelectedPouchItem
inline constexpr uint32_t ScreenSystemWindow00_updateInventoryItemCommandButtonsByItemType = 0x0e57c68;     // ui::ScreenSystemWindow00::updateInventoryItemCommandButtonsByItemType
inline constexpr uint32_t ScreenSystemWindow00_updateInventoryUnequippedItemCommandButtons = 0x0e57d90;     // ui::ScreenSystemWindow00::updateInventoryUnequippedItemCommandButtons
inline constexpr uint32_t ScreenSystemWindow00_onButtonDownEnd = 0x0e59948;                                 // ui::ScreenSystemWindow00::onButtonDownEnd
inline constexpr uint32_t ScreenSystemWindow01_setSaveSlotInfoPanes = 0x0e5d3d8;                            // ScreenSystemWindow01::setSaveSlotInfoPanes
inline constexpr uint32_t ScreenSystemWindow01_setSaveSlotButtonInfoPanes = 0x0e5d760;                      // ScreenSystemWindow01::setSaveSlotButtonInfoPanes
inline constexpr uint32_t ScreenTitle_newGameCancelled = 0x0e5e7c0;                                         // title screen: New Game was cancelled
inline constexpr uint32_t ScreenTitle_onUpdate = 0x0e5f070;                                                 // ui::ScreenTitle::onUpdate
inline constexpr uint32_t resetSaveSystemForNewGame = 0x0e5f8bc;                                            // ui::resetSaveSystemForNewGame
inline constexpr uint32_t Manager_calcFrame = 0x0e666ec;                                                    // ui::Manager::calcFrame
inline constexpr uint32_t getCounterPrice = 0x0e77cd0;                                                      // price of an object that is for sale
inline constexpr uint32_t getGameOverScreenResult = 0x0e7b280;                                              // ui::getGameOverScreenResult
inline constexpr uint32_t formatDate = 0x0e80ea0;                                                           // ui::formatDate
inline constexpr uint32_t increasePouchNumImpl = 0x0e81250;                                                 // ui::increasePouchNumImpl
inline constexpr uint32_t startWarpDemo = 0x0e81a30;                                                        // ui::startWarpDemo
inline constexpr uint32_t makeItemIconPath = 0x0e85a90;                                                     // ui::makeItemIconPath
inline constexpr uint32_t makePouchItemIconPath = 0x0e85d00;                                                // ui::makePouchItemIconPath
inline constexpr uint32_t ByamlIter_tryGetStringByKey = 0x0e8b538;                                          // al::ByamlIter::tryGetStringByKey
inline constexpr uint32_t GameFrameworkNx_procDraw = 0x0e944a8;                                             // sead::GameFrameworkNx::procDraw_
inline constexpr uint32_t emitUiSound = 0x0f4405c;                                                          // emit a UI sound by name
inline constexpr uint32_t LetterAnimControl_Update = 0x0f55158;                                             // eui::LetterAnimControl::Update
inline constexpr uint32_t MessageMgr_getMessageSet = 0x0f691e0;                                             // eui::MessageMgr::getMessageSet
inline constexpr uint32_t MessageMgr_getLayoutMessageSet = 0x0f692d4;                                       // eui::MessageMgr::getLayoutMessageSet
inline constexpr uint32_t MessageSet_findMessage = 0x0f6a04c;                                               // eui::MessageSet::findMessage
inline constexpr uint32_t TextSearcher_SearchText = 0x0f6c25c;                                              // eui::TextSearcher::SearchText
inline constexpr uint32_t getItemBuyingPrice = 0x108d040;                                                   // act::getItemBuyingPrice
inline constexpr uint32_t getMonsterShopBuyMamo = 0x108d4e4;                                                // act::getMonsterShopBuyMamo
inline constexpr uint32_t InfoData_getActorIter = 0x108dc0c;                                                // act::InfoData::getActorIter
inline constexpr uint32_t InfoData_getIntByKey = 0x108e214;                                                 // act::InfoData::getIntByKey
inline constexpr uint32_t InfoData_hasTag = 0x108e8bc;                                                      // act::InfoData::hasTag(name, tag)
inline constexpr uint32_t InfoData_getInt = 0x108ef5c;                                                      // act::InfoData::getInt
inline constexpr uint32_t PreActor_getUnitConfigName = 0x10a4c78;                                           // map::PreActor::getUnitConfigName
inline constexpr uint32_t RootAi_getMapUnitParam_string = 0x10c9b1c;                                        // ai::RootAi::getMapUnitParam<SafeString>
inline constexpr uint32_t RootAi_getMapUnitParam_int = 0x10c9bb8;                                           // ai::RootAi::getMapUnitParam<int>
inline constexpr uint32_t RootAi_getMapUnitParam_bool = 0x10c9c9c;                                          // ai::RootAi::getMapUnitParam<bool>
inline constexpr uint32_t DemoInfo_isForbidSkip = 0x110574c;                                                // evt::DemoInfo::isForbidSkip
inline constexpr uint32_t SaveMgr_openSaveFile = 0x1152edc;                                                 // gdt::SaveMgr::openSaveFile
inline constexpr uint32_t WeaponRootAI_enter = 0x116a2f4;                                                   // ai::WeaponRootAI::enter_
inline constexpr uint32_t act_getArmorDefenceAddLevelForActor = 0x1173f9c;                                  // act::getArmorDefenceAddLevelForActor
inline constexpr uint32_t LevelSensor_scaleActor = 0x1186770;                                               // eco::LevelSensor::scaleActor
inline constexpr uint32_t HorseRideInfo_rideActorByLink = 0x11b74b0;                                        // act::HorseRideInfo::rideActorByLink
inline constexpr uint32_t StageInfo_getCurrentMapName = 0x12082f8;                                          // StageInfo::getCurrentMapName
inline constexpr uint32_t StageInfo_getCurrentMapType = 0x1208304;                                          // StageInfo::getCurrentMapType
inline constexpr uint32_t MubinIter_tryGetParamUIntByKey = 0x128d5b8;                                       // map::MubinIter::tryGetParamUIntByKey
inline constexpr uint32_t UiSoundMgr_playSound = 0x13949c0;                                                 // snd::UiSoundMgr::playSound
inline constexpr uint32_t UI_isDungeonMessageClosed = 0x13e8c88;                                            // ui::UI::isDungeonMessageClosed
inline constexpr uint32_t UI_openDungeonTitleOrMessage = 0x13e9ff4;                                         // ui::UI::openDungeonTitleOrMessage
inline constexpr uint32_t ScreenMessageDialog_onUpdate = 0x13f4584;                                         // ui::ScreenMessageDialog::onUpdate
inline constexpr uint32_t ActorParamMgr_allocParam = 0x14c3440;                                             // act::ActorParamMgr::allocParam
inline constexpr uint32_t ActorParamMgr_requestLoadActorPack = 0x14c3814;                                   // act::ActorParamMgr::requestLoadActorPack
inline constexpr uint32_t Actor_setMtx = 0x15337ac;                                                         // Actor::setMtx

inline constexpr uint32_t EventMgr_start = 0x110d500;                                                       // evt::Manager: starts the event of a Metadata, for an actor or none
inline constexpr uint32_t EventMetadata_construct = 0x1112508;                                              // evt::Metadata::Metadata()
inline constexpr uint32_t EventMetadata_setNames = 0x1112794;                                               // evt::Metadata: event flow, entry point, a third name
inline constexpr uint32_t EventMetadata_destruct = 0x11128b4;                                               // evt::Metadata::~Metadata()
inline constexpr uint32_t TriggerParam_findS32 = 0x1137010;                                                 // place of a number in a gdt::TriggerParam, by name
inline constexpr uint32_t countGoodsForSale = 0x1210890;                                                    // how many of a thing are linked to the seller
// Places a function is called from
inline constexpr uint32_t return_isShieldEquipped_pickUp = 0x0cd8c9c;                                       // return address: caller of isShieldEquipped while picking up a shield
inline constexpr uint32_t return_isShieldEquipped_second = 0x0cded40;                                       // return address: second such caller
inline constexpr uint32_t return_ScreenMessageGet_onOpenStart = 0x0e2a3d4;                                  // return address inside ScreenMessageGet::onOpenStart

// Pointers to the instances of the game's classes
inline constexpr uint32_t var_PlayerInfo = 0x1e13ed0;                                                       // act::PlayerInfo instance pointer
inline constexpr uint32_t var_MapData = 0x1e17ef8;                                                          // ui map data instance pointer (stamps)
inline constexpr uint32_t var_PauseMenuDataMgr = 0x1e18570;                                                 // ui::PauseMenuDataMgr instance pointer
inline constexpr uint32_t var_ScreenMgr = 0x1e374b8;                                                        // ui::ScreenMgr instance pointer
inline constexpr uint32_t var_EventMgr = 0x1e3a638;                                                         // event manager instance pointer
inline constexpr uint32_t var_GdtManager = 0x1e3b188;                                                       // gdt::Manager instance pointer
inline constexpr uint32_t var_UiSoundMgr = 0x1e95920;                                                       // snd::UiSoundMgr instance pointer

// Places holding the address of such a pointer, of a function pointer, or of a table
inline constexpr uint32_t slot_SafeStringVtable = 0x1d66260;                                                // GOT: vtable for sead::SafeStringBase<char>
inline constexpr uint32_t slot_InfoData = 0x1d66570;                                                        // GOT slot: act::InfoData instance
inline constexpr uint32_t slot_AocManager = 0x1d6a2a0;                                                      // GOT slot: aoc::Manager instance (DLC version at +0xd8)
inline constexpr uint32_t slot_GraphicsNvn = 0x1d6c3c0;                                                     // GraphicsNvn instance slot
inline constexpr uint32_t slot_nvnCommandBufferEndRecording = 0x1d6d828;                                    // nvnCommandBufferEndRecording

// Where `main` keeps the addresses of functions it imports from the SDK
inline constexpr uint32_t slot_OpenFile = 0x1d78440;                                                        // _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci
inline constexpr uint32_t slot_GetNpadStates_handheld = 0x1d78670;                                          // _ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj
inline constexpr uint32_t slot_GetNpadStates_joyDual = 0x1d78650;                                           // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj
inline constexpr uint32_t slot_GetNpadStates_fullKey = 0x1d78658;                                           // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj

}  // namespace game

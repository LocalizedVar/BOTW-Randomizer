#pragma once
// The places in the game's `main` that the mod uses, counted from its start, by name:
//
//   ClimbHook.Set(game::at->Player_canStartClimb, OnClimb);
//
// They differ from one version of the game to the next. The numbers are in versions/, one file
// for each version, and game::at leads to those of the version that is running. The names are
// those of the game's functions as far as they are known. A new one: here and in every file in
// versions/ (the build says which is missing one). A version can be without one: kAbsent, see layout.hpp.
#include <cstdint>
#include "layout.hpp"

namespace game {

struct Addresses {
    // Functions
    uint32_t Builder_Build;                                                      // evfl::FlowchartContext::Builder::Build
    uint32_t ResEventFlowFile_ResCast;                                           // evfl::ResEventFlowFile::ResCast
    uint32_t ResEventFlowFile_Unrelocate;                                        // evfl::ResEventFlowFile::Unrelocate
    uint32_t ChangeScene_enter;                                                  // action::ChangeScene::enter_
    uint32_t ChangeSceneBase_initWarpEventFlow;                                  // action::ChangeSceneBase::initWarpEventFlow
    uint32_t takeArmorOff;                                                       // take armor off (Undress)
    uint32_t Weapon_prepareInit;                                                 // act::Weapon::prepareInit_
    uint32_t CookPotRoot_handleMessage;                                          // ai::CookPotRoot::handleMessage
    uint32_t HiddenKorokRoot_callHiddenKorokFoundDemo;                           // ai::HiddenKorokRoot::callHiddenKorokFoundDemo
    uint32_t TreasureBox_loadParams;                                             // ai::TreasureBox::loadParams_
    uint32_t PlacementRequest_get;                                               // (no name; only AutoPlacementMgr::doSpawn calls it)
    uint32_t DropData_init;                                                      // act::DropData::init
    uint32_t startGetItemEvent;                                                  // start the get-item event for an item actor (private)
    uint32_t act_giveItem;                                                       // act::setItemDataToPouch(name, modifier): what events hand over
    uint32_t act_triggerGetAnotherItemDemo;                                      // act::triggerGetAnotherItemDemo
    uint32_t act_triggerGetItemDemo;                                             // act::triggerGetItemDemo
    uint32_t changeSceneImpl;                                                    // changeSceneImpl
    uint32_t changeSceneForCDungeonToMainField;                                  // changeSceneForCDungeonToMainField
    uint32_t PlayerPullSword_calc;                                               // action::PlayerPullSword::calc_
    uint32_t PlayerNormal_whistle;                                               // act::PlayerNormal::x_6e (whistle)
    uint32_t PlayerInfo_setMaxHeartValue;                                        // act::PlayerInfo::setMaxHeartValue
    uint32_t PlayerInfo_setLifeForPlayerActor;                                   // act::PlayerInfo::setLifeForPlayerActor
    uint32_t PlayerInfo_getLifeFromPlayerActor;                                  // act::PlayerInfo::getLifeFromPlayerActor
    uint32_t Player_checkStartFlurryRush;                                        // act::Player::checkStartFlurryRush
    uint32_t Player_setMtx;                                                      // act::Player::setMtx
    uint32_t Player_updateDoCommandFromAttentionType;                            // act::Player::updateDoCommandFromAttentionType
    uint32_t Player_canStartClimb;                                               // act::Player::canStartClimb
    uint32_t Player_canStartBowSlowTime;                                         // act::Player::canStartBowSlowTime
    uint32_t Player_updateMtxFromPhysics;                                        // Player::updateMtxFromPhysics
    uint32_t Player_updateGroundContactState;                                    // act::Player::updateGroundContactState
    uint32_t Player_isShieldEquippedImpl;                                        // act::Player::isShieldEquippedImpl
    uint32_t Player_drawShield;                                                  // act::Player::drawShield
    uint32_t SceneMgr_getMapPosition;                                            // SceneMgr::getMapPosition
    uint32_t EventPlayer_handleEventSkip;                                        // event::EventPlayer::handleEventSkip
    uint32_t isPlayerActionButtonHold;                                           // isPlayerActionButtonHold
    uint32_t isPlayerActionButtonTrig;                                           // isPlayerActionButtonTrig
    uint32_t isWarpProhibited;                                                   // gdt::isWarpProhibited
    uint32_t getS32ByKey;                                                        // gdt::getS32ByKey
    uint32_t setS32ByKey;                                                        // gdt::setS32ByKey
    uint32_t setBoolByKey;                                                       // gdt::setBoolByKey
    uint32_t getBoolByKey;                                                       // gdt::getBoolByKey
    uint32_t OnUiActorMgr_playUseItemAnim;                                       // OnUiActorMgr::playUseItemAnim
    uint32_t SaveSystem_getSlotInfoByRecency;                                    // SaveSystem::getSlotInfoByRecency
    uint32_t ShopList_fill;                                                      // makes a shop's list from its .bshop
    uint32_t ShopList_saveStock;                                                 // writes what is left in the save
    uint32_t MapAppDataMgr_placeIconByTypeAtPos;                                 // ui::MapAppDataMgr::placeIconByTypeAtPos
    uint32_t pouchTypeOfItem;                                                    // pouch item type of an item name
    uint32_t PauseMenuDataMgr_cannotGetItem;                                     // ui::PauseMenuDataMgr::cannotGetItem
    uint32_t PauseMenuDataMgr_hasItem;                                           // ui::PauseMenuDataMgr::hasItem
    uint32_t PauseMenuDataMgr_checkAddOrRemoveItem;                              // ui::PauseMenuDataMgr::checkAddOrRemoveItem
    uint32_t PauseMenuDataMgr_getEquippedItem;                                   // ui::PauseMenuDataMgr::getEquippedItem
    uint32_t ScreenGameOver_onOpenStart;                                         // ui::ScreenGameOver::onOpenStart
    uint32_t ScreenPauseMenu_useInventoryItemAndApplyEffect;                     // ui::ScreenPauseMenu::useInventoryItemAndApplyEffect
    uint32_t ScreenPauseMenu_equipOrUnequipSelectedPouchItem;                    // ui::ScreenPauseMenu::equipOrUnequipSelectedPouchItem
    uint32_t ScreenSystemWindow00_updateInventoryItemCommandButtonsByItemType;   // ui::ScreenSystemWindow00::updateInventoryItemCommandButtonsByItemType
    uint32_t ScreenSystemWindow00_updateInventoryUnequippedItemCommandButtons;   // ui::ScreenSystemWindow00::updateInventoryUnequippedItemCommandButtons
    uint32_t ScreenSystemWindow00_onButtonDownEnd;                               // ui::ScreenSystemWindow00::onButtonDownEnd
    uint32_t ScreenSystemWindow01_setSaveSlotInfoPanes;                          // ScreenSystemWindow01::setSaveSlotInfoPanes
    uint32_t ScreenSystemWindow01_setSaveSlotButtonInfoPanes;                    // ScreenSystemWindow01::setSaveSlotButtonInfoPanes
    uint32_t ScreenTitle_newGameCancelled;                                       // title screen: New Game was cancelled
    uint32_t ScreenTitle_onUpdate;                                               // ui::ScreenTitle::onUpdate
    uint32_t resetSaveSystemForNewGame;                                          // ui::resetSaveSystemForNewGame
    uint32_t Manager_calcFrame;                                                  // ui::Manager::calcFrame
    uint32_t getCounterPrice;                                                    // price of an object that is for sale
    uint32_t getGameOverScreenResult;                                            // ui::getGameOverScreenResult
    uint32_t formatDate;                                                         // ui::formatDate
    uint32_t increasePouchNumImpl;                                               // ui::increasePouchNumImpl
    uint32_t startWarpDemo;                                                      // ui::startWarpDemo
    uint32_t makeItemIconPath;                                                   // ui::makeItemIconPath
    uint32_t makePouchItemIconPath;                                              // ui::makePouchItemIconPath
    uint32_t ByamlIter_tryGetStringByKey;                                        // al::ByamlIter::tryGetStringByKey
    uint32_t GameFrameworkNx_procDraw;                                           // sead::GameFrameworkNx::procDraw_
    uint32_t emitUiSound;                                                        // emit a UI sound by name
    uint32_t LetterAnimControl_Update;                                           // eui::LetterAnimControl::Update
    uint32_t MessageMgr_getMessageSet;                                           // eui::MessageMgr::getMessageSet
    uint32_t MessageMgr_getLayoutMessageSet;                                     // eui::MessageMgr::getLayoutMessageSet
    uint32_t MessageSet_findMessage;                                             // eui::MessageSet::findMessage
    uint32_t TextSearcher_SearchText;                                            // eui::TextSearcher::SearchText
    uint32_t getItemBuyingPrice;                                                 // act::getItemBuyingPrice
    uint32_t getMonsterShopBuyMamo;                                              // act::getMonsterShopBuyMamo
    uint32_t InfoData_getActorIter;                                              // act::InfoData::getActorIter
    uint32_t InfoData_getIntByKey;                                               // act::InfoData::getIntByKey
    uint32_t InfoData_hasTag;                                                    // act::InfoData::hasTag(name, tag)
    uint32_t InfoData_getInt;                                                    // act::InfoData::getInt
    uint32_t PreActor_getUnitConfigName;                                         // map::PreActor::getUnitConfigName
    uint32_t RootAi_getMapUnitParam_string;                                      // ai::RootAi::getMapUnitParam<SafeString>
    uint32_t RootAi_getMapUnitParam_int;                                         // ai::RootAi::getMapUnitParam<int>
    uint32_t RootAi_getMapUnitParam_float;                                       // ai::RootAi::getMapUnitParam<float>
    uint32_t RootAi_getMapUnitParam_bool;                                        // ai::RootAi::getMapUnitParam<bool>
    uint32_t DemoInfo_isForbidSkip;                                              // evt::DemoInfo::isForbidSkip
    uint32_t SaveMgr_openSaveFile;                                               // gdt::SaveMgr::openSaveFile
    uint32_t WeaponRootAI_enter;                                                 // ai::WeaponRootAI::enter_
    uint32_t act_getArmorDefenceAddLevelForActor;                                // act::getArmorDefenceAddLevelForActor
    uint32_t LevelSensor_scaleActor;                                             // eco::LevelSensor::scaleActor
    uint32_t HorseRideInfo_rideActorByLink;                                      // act::HorseRideInfo::rideActorByLink
    uint32_t StageInfo_getCurrentMapName;                                        // StageInfo::getCurrentMapName
    uint32_t StageInfo_getCurrentMapType;                                        // StageInfo::getCurrentMapType
    uint32_t MubinIter_tryGetParamUIntByKey;                                     // map::MubinIter::tryGetParamUIntByKey
    uint32_t UiSoundMgr_playSound;                                               // snd::UiSoundMgr::playSound
    uint32_t UI_isDungeonMessageClosed;                                          // ui::UI::isDungeonMessageClosed
    uint32_t UI_openDungeonTitleOrMessage;                                       // ui::UI::openDungeonTitleOrMessage
    uint32_t ScreenMessageDialog_onUpdate;                                       // ui::ScreenMessageDialog::onUpdate
    uint32_t ActorParamMgr_allocParam;                                           // act::ActorParamMgr::allocParam
    uint32_t ActorParamMgr_requestLoadActorPack;                                 // act::ActorParamMgr::requestLoadActorPack
    uint32_t Actor_setMtx;                                                       // Actor::setMtx

    uint32_t EventMgr_start;                                                     // evt::Manager: starts the event of a Metadata, for an actor or none
    uint32_t EventMetadata_construct;                                            // evt::Metadata::Metadata()
    uint32_t EventMetadata_setNames;                                             // evt::Metadata: event flow, entry point, a third name
    uint32_t EventMetadata_destruct;                                             // evt::Metadata::~Metadata()
    uint32_t TriggerParam_findS32;                                               // place of a number in a gdt::TriggerParam, by name
    // Only where one of those above is kAbsent; what the mod makes up for it with
    uint32_t PauseMenuDataMgr_unequipAll;                                        // for takeArmorOff: of a kind of item
    uint32_t putOnDefaultArmor;                                                  // for takeArmorOff: Link's own skin
    uint32_t EventMetadata_setGetItem;                                           // for startGetItemEvent
    uint32_t SaveSystem_reset;                                                   // for the title's resetSaveSystemForNewGame
    uint32_t MessageSet_findMessageToo;                                          // a second copy of findMessage, with one caller of its own
    uint32_t var_ArmorOwner;                                                     // for takeArmorOff: what putOnDefaultArmor belongs to
    uint32_t act_giveItemToo;                                                    // for act_giveItem: (0, 0, name)
    uint32_t EventMetadata_constructNamed;                                       // for construct, setNames and destruct: (meta, flow, entry, "")
    uint32_t EventMgr_startEvent;                                                // for EventMgr_start: evt::Manager's own, (args, result)
    uint32_t TriggerParam_getBool;                                               // for the ...ByKey ones: gdt::TriggerParam's own
    uint32_t TriggerParam_getS32;
    uint32_t TriggerParam_setBool;
    uint32_t TriggerParam_setS32;
    uint32_t MapUnitParams_read;                                                 // for RootAi_getMapUnitParam_*: all of them, once
    uint32_t MessageSet_textSize;                                                // for findMessage: asked before each text is read
    uint32_t crc32;                                                              // for InfoData_getActorIter: of the name, before each search for its row
    uint32_t ByamlIter_tryGetDataByKey;                                          // for InfoData's numbers
    uint32_t var_MapType;                                                        // for StageInfo_getCurrentMapType: the SafeString itself
    uint32_t var_MapName;                                                        // for StageInfo_getCurrentMapName
    uint32_t countGoodsForSale;                                                  // how many of a thing are linked to the seller
    uint32_t TimeMgr_calc;                                                       // world::TimeMgr::calc_ (self_test.cpp only)
    uint32_t TimeMgr_setTime;                                                    // world::TimeMgr::setTimeWithoutDayChecks (self_test.cpp only)
    // Places a function is called from
    uint32_t return_isShieldEquipped_pickUp;                                     // return address: caller of isShieldEquipped while picking up a shield
    uint32_t return_isShieldEquipped_second;                                     // return address: second such caller
    uint32_t return_ScreenMessageGet_onOpenStart;                                // return address inside ScreenMessageGet::onOpenStart

    // Pointers to the instances of the game's classes
    uint32_t var_PlayerInfo;                                                     // act::PlayerInfo instance pointer
    uint32_t var_MapData;                                                        // ui map data instance pointer (stamps)
    uint32_t var_PauseMenuDataMgr;                                               // ui::PauseMenuDataMgr instance pointer
    uint32_t var_ScreenMgr;                                                      // ui::ScreenMgr instance pointer
    uint32_t var_EventMgr;                                                       // event manager instance pointer
    uint32_t var_GdtManager;                                                     // gdt::Manager instance pointer
    uint32_t var_UiSoundMgr;                                                     // snd::UiSoundMgr instance pointer

    // Places holding the address of such a pointer, of a function pointer, or of a table
    uint32_t slot_SafeStringVtable;                                              // GOT: vtable for sead::SafeStringBase<char>
    uint32_t slot_InfoData;                                                      // GOT slot: act::InfoData instance
    uint32_t slot_AocManager;                                                    // GOT slot: aoc::Manager instance (DLC version at +0xd8)
    uint32_t slot_GraphicsNvn;                                                   // GraphicsNvn instance slot
    uint32_t slot_nvnCommandBufferEndRecording;                                  // nvnCommandBufferEndRecording

    // Where `main` keeps the addresses of functions it imports from the SDK
    uint32_t slot_OpenFile;                                                      // _ZN2nn2fs8OpenFileEPNS0_10FileHandleEPKci
    uint32_t slot_GetNpadStates_handheld;                                        // _ZN2nn3hid13GetNpadStatesEPNS0_17NpadHandheldStateEiRKj
    uint32_t slot_GetNpadStates_joyDual;                                         // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadJoyDualStateEiRKj
    uint32_t slot_GetNpadStates_fullKey;                                         // _ZN2nn3hid13GetNpadStatesEPNS0_16NpadFullKeyStateEiRKj
};

// The running version's. Set by base::FindGame() before anything else of ours runs.
inline const Addresses* at = nullptr;

}  // namespace game

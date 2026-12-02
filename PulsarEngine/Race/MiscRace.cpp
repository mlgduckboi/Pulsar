#include <kamek.hpp>
#include <MarioKartWii/RKNet/RKNetController.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceBalloon.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceResult.hpp>
#include <MarioKartWii/GlobalFunctions.hpp>
#include <MarioKartWii/Driver/DriverManager.hpp>
#include <Settings/Settings.hpp>

namespace Pulsar {
namespace Race {

static void NonGhostPlayerCount(RacedataScenario& scenario, u8* playerCount, u8* screenCount, u8* localPlayerCount) {
    scenario.ComputePlayerCounts(playerCount, screenCount, localPlayerCount);
    System* system = System::sInstance;
    u8 realPlayers = *playerCount;
    if (scenario.settings.gamemode != MODE_TIME_TRIAL) for (int i = 0; i < 12; ++i) if (scenario.players[i].playerType == PLAYER_GHOST) --realPlayers;
    system->nonTTGhostPlayersCount = realPlayers;
}
kmCall(0x8052fc78, NonGhostPlayerCount);

kmWrite32(0x807997e0, 0x60000000);
//Starting item for OTT and TT, id is TRIPLE_MUSHROOM by default
static void SetStartingItem(Item::PlayerInventory& inventory, ItemId id, bool isItemForcedDueToCapacity) {
    register u32 playerId;
    asm(mr playerId, r29;);
    if (Racedata::sInstance->racesScenario.players[playerId].playerType == PLAYER_CPU) return;
    const System* system = System::sInstance;
    const bool isTT = DriverMgr::isTT;
    if (isTT || system->IsContext(PULSAR_MODE_OTT)) {
        bool isFeather;
        if (isTT) {
            const TTMode mode = system->ttMode;
            isFeather = (mode == TTMODE_150_FEATHER || mode == TTMODE_200_FEATHER);
        }
        else isFeather = system->IsContext(PULSAR_FEATHER);
        if (isFeather) id = BLOOPER;
        inventory.SetItem(id, isItemForcedDueToCapacity);
        if (isFeather) inventory.currentItemCount = 3;
    }
}
kmCall(0x80799808, SetStartingItem);

//From JoshuaMK, ported to C++ by Brawlbox and adapted as a setting
static int MiiHeads(Racedata* racedata, u32 unused, u32 unused2, u8 id) {
    CharacterId charId = racedata->racesScenario.players[id].characterId;
    if (System::sInstance->IsContext(PULSAR_MIIHEADS)) {
        if (charId < MII_M) {
            if (id == 0) charId = MII_M;
            else if (RKNet::Controller::sInstance->connectionState != 0) charId = MII_M;
        }
    }
    return charId;
}
kmCall(0x807eb154, MiiHeads);
kmWrite32(0x807eb15c, 0x60000000);
kmWrite32(0x807eb160, 0x88de01b4);

//credit to XeR for finding the float address
static void BattleGlitchEnable() {
    const u8 val = Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_RACE, SETTINGRACE_RADIO_BATTLE);
    float maxDistance = 7500.0f;
    if (val == RACESETTING_BATTLE_GLITCH_ENABLED) maxDistance = 75000.0f;
    System* system = System::sInstance;
    if (system->IsContext(PULSAR_MODE_OTT)) {
        const Input::RealControllerHolder* controllerHolder = SectionMgr::sInstance->pad.padInfos[0].controllerHolder;
        const ControllerType controllerType = controllerHolder->curController->GetType();
        const u16 inputs = controllerHolder->inputStates[0].buttonRaw;
        const u16 newInputs = (inputs & ~controllerHolder->inputStates[1].buttonRaw);
        u32 toggleInput = PAD::PAD_BUTTON_Y;
        switch (controllerType) {
        case NUNCHUCK:
            toggleInput = WPAD::WPAD_BUTTON_DOWN;
            break;
        case WHEEL:
            toggleInput = WPAD::WPAD_BUTTON_MINUS;
            break;
        case CLASSIC:
            toggleInput = WPAD::WPAD_CL_TRIGGER_ZL;
            break;
        }
        if ((newInputs & toggleInput) == toggleInput) system->ottHideNames = !system->ottHideNames;
        if (system->ottHideNames) maxDistance -= maxDistance;
    }
    RaceBalloons::maxDistanceNames = maxDistance;
}
RaceFrameHook BattleGlitch(BattleGlitchEnable);

kmWrite32(0x8085C914, 0x38000000); //times at the end of races in VS
static void DisplayTimesInsteadOfNames(CtrlRaceResult& result, u8 id) {
    result.FillFinishTime(id);
}
kmCall(0x8085d460, DisplayTimesInsteadOfNames); //for WWs

//don't hide position tracker (MrBean35000vr)
kmWrite32(0x807F4DB8, 0x38000001);

//Draggable blue shells
static void DraggableBlueShells(Item::PlayerObj& sub) {
    if (Settings::Mgr::Get().GetSettingValue(Settings::SETTINGSTYPE_RACE, SETTINGRACE_RADIO_BLUES) == RACESETTING_DRAGGABLE_BLUES_DISABLED) {
        sub.isNotDragged = true;
    }
}
kmBranch(0x807ae8ac, DraggableBlueShells);

void SetFrameRate(GameScene& scene, u8 mode)
{
    ESettingsFps frameSetting = static_cast<ESettingsFps>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_E), Pulsar::SETTING_E_RADIO_FPS));
    if (frameSetting == E_FPS_N_30_FPS) {
        mode = 1;
    } else if (frameSetting == E_FPS_N_60_FPS) {
        mode = 0;
    }
    scene.SetFramerate(mode);
}

kmCall(0x80554270, SetFrameRate);
kmCall(0x80554abc, SetFrameRate);


//Coloured Minimap
kmWrite32(0x807DFC24, 0x60000000);

//No Team Invincibility
kmWrite32(0x8056fd24, 0x38000000); //KartCollision::CheckKartCollision()
kmWrite32(0x80572618, 0x38000000); //KartCollision::CheckItemCollision()
kmWrite32(0x80573290, 0x38000000); //KartCollision::HandleFIBCollision()
kmWrite32(0x8068e2d0, 0x38000000); //PlayerEffects ctor
kmWrite32(0x8068e314, 0x38000000); //PlayerEffects ctor
kmWrite32(0x807a7f6c, 0x38c00000); //FIB are always red
kmWrite32(0x807b0bd4, 0x38000000); //pass TC to teammate
kmWrite32(0x807bd2bc, 0x38000000); //RaceGlobals
kmWrite32(0x807f18c8, 0x38000000); //TC alert

//Accurate Explosion Damage (MrBean, CLF)
kmWrite16(0x80572690, 0x4800);
kmWrite16(0x80569F68, 0x4800);


//CtrlItemWindow
kmWrite24(0x808A9C16, 'PUL'); //item_window_new -> item_window_PUL

const char* ChangeItemWindowPane(ItemId id, u32 itemCount) {
    const bool feather = System::sInstance->IsContext(PULSAR_FEATHER);
    const bool megaTC = System::sInstance->IsContext(PULSAR_MEGATC);
    const char* paneName;
    if (id == BLOOPER && feather) {
        if (itemCount == 2) paneName = "feather_2";
        else if (itemCount == 3) paneName = "feather_3";
        else paneName = "feather";
    }
    else if (id == BOBOMB && itemCount > 0) {
        if (itemCount == 1) paneName = "bomb_1";
        else if (itemCount == 2) paneName = "bomb_2";
        else if (itemCount == 3) paneName = "bomb_3";
        else if (itemCount == 4) paneName = "bomb_4";
        else if (itemCount == 5) paneName = "bomb_5";
        else if (itemCount == 6) paneName = "bomb_6";
        else if (itemCount == 7) paneName = "bomb_7";
        else if (itemCount == 8) paneName = "bomb_8";
        else if (itemCount == 9) paneName = "bomb_9";
        else if (itemCount == 10) paneName = "bomb_10";
        else paneName = "bomb_1";
    }
    else if (id == THUNDER_CLOUD && megaTC) paneName = "megaTC";
    //else if (id == MUSHROOM && itemCount == 4) paneName = "wanwan";
    //else if (id == 0x20) paneName = "wanwan";
    //else if (id == 0x21) paneName = "wanwan";
    //else if (id == 0x22) paneName = "wanwan"; //"hanachan" = fireball "hone_ball" = wiggler, "wanwan" = chainchomp
    else if (id == 0x23 || id == 0x2a) paneName = "deathnote";
    else if (id == 0x24) paneName = "backwards_b";
    else if (id == 0x25) paneName = "nuke_button";
    else if (id == 0x26) paneName = "nuke_mega";
    else if (id == 0x27) paneName = "nuke_reverse";
    else if (id == 0x28) paneName = "forg";
    else if (id == 0x29) paneName = "crazE";
    else if (id == 0x2b) paneName = "world";
    else if (id == 0x2c) paneName = "kame_golden";
    else if (id == 0x2d) paneName = "banana_golden";
    else if (id == 0x2e) paneName = "ultracut";
    else if (id == 0x2f) paneName = "boom_shroom";
    else if (id == 0x22) paneName = "baby_oil";
    else if (id == 0x21) paneName = "ender_pearl";
    else if (id == 0x38) paneName = "golden_ultra";
    else if (id == 0x39) paneName = "mouse";
    else if (id == 0x31) paneName = "crook";
    else if (id == 0x32) paneName = "crimelord";
    else if (id == 0x30) paneName = "joycon";
    else if (id >= ITEM_NONE) paneName = "wanwan";
    else paneName = GetItemIconPaneName(id, itemCount);
    return paneName;
}

kmCall(0x807f3648, ChangeItemWindowPane);
kmCall(0x807ef168, ChangeItemWindowPane);
kmCall(0x807ef3e0, ChangeItemWindowPane);
kmCall(0x807ef444, ChangeItemWindowPane);

kmWrite24(0x808A9FF3, 'PUL');
}//namespace Race
}//namespace Pulsar
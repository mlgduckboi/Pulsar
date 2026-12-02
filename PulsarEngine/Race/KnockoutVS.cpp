#include <kamek.hpp>
#include <PulsarSystem.hpp>
#include <MarioKartWii/Race/Raceinfo/RaceInfo.hpp>
#include <Race/KnockoutVS.hpp>
#include <MarioKartWii/Race/Racedata.hpp>
#include <MarioKartWii/Item/ItemManager.hpp>
#include <MarioKartWii/Item/ItemPlayer.hpp>
#include <MarioKartWii/System/Identifiers.hpp>
#include <Settings/Settings.hpp>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceTime.hpp>
#include <MarioKartWii/UI/Page/RaceHUD/RaceHUD.hpp>
#include <include/c_math.h>
#include <MarioKartWii/UI/Ctrl/CtrlRace/CtrlRaceRankNum.hpp>
#include <Race/FrontRunFrenzy.hpp>

#include <MarioKartWii/Kart/KartManager.hpp>
#include <MarioKartWii/Kart/KartPlayer.hpp>
#include <MarioKartWii/Kart/KartValues.hpp>
#include <MarioKartWii/Kart/KartMovement.hpp>
#include <MarioKartWii/Kart/KartPointers.hpp>
#include <MarioKartWii/Item/Obj/ObjProperties.hpp>

namespace Pulsar {
namespace Race {

int lapsPerKO = 2; //2
int numKOs = 4; //3
int graceLaps = 0;
int totalLaps = graceLaps + ((12 / numKOs) * lapsPerKO);
bool isKOmode = false;
bool isSupersonic = false;
bool isNukes = false;
float rampup = 0.0f;

void DetectKOMode() {
    RacedataSettings& settings = Racedata::sInstance->racesScenario.settings;
    ESettingsMode mode = static_cast<ESettingsMode>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_E), Pulsar::SETTING_E_SCROLL_MODE));
    if (settings.gamemode == MODE_VS_RACE) 
    {
        isKOmode = (mode == E_MODE_KO_VS);
        isSupersonic = (mode == E_MODE_SSS);
        isNukes = (mode == E_MODE_BBB);
    }
    ESettingsCcIncrease cc = static_cast<ESettingsCcIncrease>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_E), Pulsar::SETTING_E_SCROLL_CC_INCREASE));
    float increase[] = {0, .002, .01, .02, .05, .1, .2};
    rampup = increase[cc];
}
RaceLoadHook detectKOmode(DetectKOMode);

void ApplyNewFactorToPlayer(Kart::Stats* stats, float factor) {
    //stats->baseSpeed *= factor;
    stats->standard_acceleration_as[0] *= factor;
    stats->standard_acceleration_as[1] *= factor;
    stats->standard_acceleration_as[2] *= factor;
    stats->standard_acceleration_as[3] *= factor;
}

void ApplyNewFactorGlobal(float factor) {
    Item::greenShellSpeed *= factor;
    Item::redShellInitialSpeed *= factor;
    Item::redShellSpeed *= factor;
    Item::blueShellSpeed *= factor;
    Item::blueShellMinimumDiveDistance *= factor;
    Item::blueShellHomingSpeed *= factor;

    Kart::hardSpeedCap *= factor;
    Kart::bulletSpeed *= factor;
    Kart::starSpeed *= factor;
    Kart::megaTCSpeed *= factor;
    Kart::unknown_70 *= factor;
    Kart::regularBoostAccel *= factor;
}

// Port of CLF's from FKW
void DynamicHardSpeedCap(Kart::Movement* movement) {
    movement->hardSpeedLimit = Kart::hardSpeedCap * movement->speedMultiplier;
    OS::Report("hard speed upd: %f\n", movement->hardSpeedLimit);
    return;
}
//kmBranch(0x8057b9ac, DynamicHardSpeedCap);

void RampUpSpeed(RaceinfoPlayer &raceInfoPlayer) {
    Kart::Stats* stats = Kart::Manager::sInstance->players[raceInfoPlayer.id]->values->statsAndBsp.stats;
    Kart::Movement* movement = Kart::Manager::sInstance->players[raceInfoPlayer.id]->pointers.kartMovement;
    if (raceInfoPlayer.currentLap > 0) {
        float factor = movement->speedMultiplier;
        movement->speedMultiplier += rampup;
        factor = movement->speedMultiplier / factor;
        movement->baseSpeed *= factor;
        ApplyNewFactorToPlayer(stats, factor);
        
        DynamicHardSpeedCap(movement);
        if (raceInfoPlayer.position == 1) ApplyNewFactorGlobal(factor);
        OS::Report("%f\n", factor);
    }
    OS::Report("hardspeedcap: %f (player %d: %f soft: %f)\n", Kart::hardSpeedCap, raceInfoPlayer.id, movement->hardSpeedLimit, movement->softSpeedLimit);
    OS::Report("min drift speed %f\n", Kart::minDriftSpeedRatio);
}

void EndLapHook(RaceinfoPlayer raceInfoPlayer) {
    int lapsSinceGrace = raceInfoPlayer.currentLap - graceLaps;
    int isElimLap = lapsSinceGrace % lapsPerKO == 0;
    int elimRound = lapsSinceGrace / lapsPerKO;
    int safePosition = 12 - elimRound * numKOs;
    //OS::Report("finished lap %d in place %d, with completion %f\n", raceInfoPlayer.currentLap, raceInfoPlayer.position, raceInfoPlayer.raceCompletion);
    //Mode mode = static_cast<Mode>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_TEST), Pulsar::SETTINGTEST_SCROLL_MODE));
    if (isKOmode && isElimLap && raceInfoPlayer.position > safePosition) {
        /*raceInfoPlayer.raceFinishTime->minutes = 60 + raceInfoPlayer.position;
	    raceInfoPlayer.raceFinishTime->seconds = 0;
	    raceInfoPlayer.raceFinishTime->milliseconds = 0;*/

        // stop elim animation if last lap
        if (raceInfoPlayer.position > numKOs) {
            raceInfoPlayer.EndRace(*raceInfoPlayer.raceFinishTime, true, 0);
            raceInfoPlayer.Vanish();
            OS::Report("position %d less than %d", raceInfoPlayer.position, numKOs);
            OS::Report("player %d ko'd\n", raceInfoPlayer.id);

            // if you are second to last elimination, elim last player
            if (numKOs - (raceInfoPlayer.position - safePosition) == 1) {
                Raceinfo* ri = Raceinfo::sInstance;
                RaceinfoPlayer* lastPlayer = ri->players[ri->playerIdInEachPosition[raceInfoPlayer.position]];
                lastPlayer->EndRace(*lastPlayer->raceFinishTime, true, 0);
                lastPlayer->Vanish();
                OS::Report("player %d ko'd\n", lastPlayer->id);
            }
            return;
        }
    }
    RampUpSpeed(raceInfoPlayer);
    raceInfoPlayer.EndLap(); // TODO: remove lap noise for fr frenzy
}

kmCall(0x80534fbc, EndLapHook);
kmCall(0x805350d4, EndLapHook);

void CustomPositionTracking() {
    Racedata* raceData = Racedata::sInstance;
    Raceinfo* ri = Raceinfo::sInstance;
    u8 playerCount = raceData->racesScenario.playerCount;
    //Mode mode = static_cast<Mode>(Pulsar::Settings::Mgr::Get().GetUserSettingValue(static_cast<Pulsar::Settings::UserType>(Pulsar::Settings::SETTINGSTYPE_TEST), Pulsar::SETTINGTEST_SCROLL_MODE));
    //RacedataSettings& settings = raceData->racesScenario.settings;
    double metrics[12];
    u8 slotToPlayer[13]; // 1‑based: slotToPlayer[1] … slotToPlayer[playerCount]

    for (u8 pi = 0; pi < playerCount; ++pi) {
        RaceinfoPlayer* pl = ri->players[pi];
        u8 pos = pl->position;
        u8 slot = pos - 1; // zero‑based index in metrics[]

        // -- Branch A: Still racing?
        if ((pl->stateFlags & 0x02) == 0) {
            metrics[slot] = pl->raceCompletion;
        }
        // -- Branch B: Finished
        else {
            if (isKOmode) {
	            metrics[slot] = double((pl->currentLap) + 1); //playerFinalCompletion[pl->id];
	        } else {
                Timer* timer = pl->raceFinishTime;
                u32 total = timer->milliseconds + (timer->seconds + (timer->minutes & 0xFF)* 60)*1000;
                if (isFrontrunFrenzy) {
                    metrics[slot]  = 600000000+double(total);
                } else if (isHotPotato) {
                    metrics[slot]  = -600000000-double(total);
                } else {
                    metrics[slot]  = 600000000-double(total);
                }
            }
            //Timer* timer = pl->raceFinishTime;
            //u32 total = timer->milliseconds + (timer->seconds + (timer->minutes & 0xFF)* 60)*1000;
            //metrics[slot]  = -double(total);

        }
        slotToPlayer[pos] = pi;
    }
    // 5. Insertion‑sort 0..playerCount‑1 of metrics[] *descending*, shuffling slotToPlayer[]
    for (int out = 1; out < (int)playerCount; ++out) {
        double keyVal = metrics[out];
        u8 keyPlr = slotToPlayer[out + 1];
        int in = out - 1;

        while (in >= 0 && metrics[in] < keyVal) {
            metrics[in + 1] = metrics[in];
            slotToPlayer[in + 2] = slotToPlayer[in + 1];
            --in;
        }
        metrics[in + 1] = keyVal;
        slotToPlayer[in + 2] = keyPlr;
    }

    for (u8 rank = 1; rank <= playerCount; ++rank) {
        u8 pidx = slotToPlayer[rank];
        RaceinfoPlayer* pl = ri->players[pidx];
        pl->position = rank;
        ri->playerIdInEachPosition[rank - 1] = pidx;
    }
    return;
}
kmBranch(0x805336d8,CustomPositionTracking);

void BlockRacePosition(CtrlRaceRankNum* crrn) {
    RaceinfoPlayer* rip = Raceinfo::sInstance->players[crrn->playerId];
    u8 finalLap = Racedata::sInstance->racesScenario.settings.lapCount;
    float raceComp = rip->raceCompletion;
    u8 lapCount = rip->currentLap;
    raceComp -= lapCount;
    //OS::Report("lapcomp %f\n", raceComp);
    if (lapCount > 0) { // if we're at the end of the lap
        crrn->isHidden = (
                            (raceComp > .91) 
                            && ((lapCount == finalLap)
                            || (isKOmode && ((lapCount - graceLaps) % lapsPerKO) == 0)));
    }
    //if ((raceComp > .91) && (lapCount > 0)) return;
    CtrlRaceRankNum::OnUpdateReal(crrn);
}
kmWritePointer(0x808d3eb4, &BlockRacePosition);

}//namespace Race
}//namespace Pulsar
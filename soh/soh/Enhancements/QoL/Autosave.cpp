#include "Autosave.h"

#include <algorithm>
#include <chrono>
#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Notification/Notification.h"
#include "soh/ShipInit.hpp"
#include "soh/SaveManager.h"

extern "C" {
extern PlayState* gPlayState;
#include "functions.h"
#include "macros.h"
#include "variables.h"
}

static std::chrono::steady_clock::time_point lastSaveTimestamp;
static bool progressionSavePending;
static bool hadBombchus;

/**
 * @brief Checks whether the game can be autosaved safely, including on soft reset.
 */
static bool Autosave_CanSave() {
    // Don't save when in title screen or debug file
    // Don't save the first 60 frames to not save the magic meter when it's still in the animation of filling it.
    // Don't save in Chamber of Sages and the Cutscene map because of remember save location and cutscene item gives.
    // Don't save between obtaining Ocarina of Time and Song of Time because the latter would become unobtainable.
    if (!GameInteractor::IsSaveLoaded(false) || gPlayState->gameplayFrames < 60 ||
        gPlayState->sceneNum == SCENE_CHAMBER_OF_THE_SAGES || gPlayState->sceneNum == SCENE_CUTSCENE_MAP ||
        (!CHECK_QUEST_ITEM(QUEST_SONG_TIME) && (INV_CONTENT(ITEM_OCARINA_TIME) == ITEM_OCARINA_TIME))) {
        return false;
    }

    // Don't recreate a deleted save file (e.g. when a permadeath option deletes it).
    return SaveManager::Instance->SaveFile_Exist(gSaveContext.fileNum);
}

/**
 * @brief Performs the autosave.
 *
 * Saves the game and sends a notification.
 */
static void Autosave_PerformSave() {
    Play_PerformSave(gPlayState);

    // Send notification
    if (CVarGetInteger(CVAR_ENHANCEMENT("AutosaveNotification"), 1)) {
        Notification::Emit({
            .message = "Game autosaved",
        });
    }
}

/**
 * @brief Gets the configured autosave interval.
 *
 * @return The autosave interval in minutes.
 */
static std::chrono::minutes Autosave_GetInterval() {
    return std::chrono::minutes(std::clamp(CVarGetInteger(Autosave::INTERVAL_CVAR, Autosave::DEFAULT_INTERVAL_MINUTES),
                                           Autosave::MIN_INTERVAL_MINUTES, Autosave::MAX_INTERVAL_MINUTES));
}

/**
 * @brief Autosave frame update event handler
 *
 * Should called every frame.
 * Saves if the interval has passed or a progression save has been requested.
 */
static void Autosave_OnGameFrameUpdate() {
    const auto now = std::chrono::steady_clock::now();
    if (!progressionSavePending && now - lastSaveTimestamp < Autosave_GetInterval()) {
        return;
    }

    // Wait for cutscenes, transitions, and any shop payment to finish. A pending save can retry next frame.
    if (GameInteractor::IsGameplayPaused() || gPlayState->csCtx.state != CS_STATE_IDLE ||
        gSaveContext.cutsceneTrigger != 0 || gPlayState->transitionMode != TRANS_MODE_OFF ||
        gPlayState->gameOverCtx.state != GAMEOVER_INACTIVE || gSaveContext.rupeeAccumulator < 0 ||
        !Autosave_CanSave()) {
        return;
    }

    progressionSavePending = false;
    lastSaveTimestamp = now;
    Autosave_PerformSave();
}

/**
 * @brief Autosave soft reset event handler
 *
 * Should called when the player has soft reset the game.
 */
static void Autosave_OnSoftResetSave() {
    progressionSavePending = false;
    if (Autosave_CanSave()) {
        Autosave_PerformSave();
    }
}

/**
 * @brief Dispatches a save request to the autosave system.
 */
static void Autosave_DispatchSave() {
    // Item and flag hooks can run before the rest of the reward sequence has finished.
    if (GameInteractor::IsSaveLoaded(false)) {
        progressionSavePending = true;
    }
}

/**
 * @brief Autosave item receive event handler
 *
 * Should called when the player receives an item.
 * Checks if the item is a major item and dispatches a save request if it is.
 */
static void Autosave_OnItemReceive(GetItemEntry itemEntry) {
    if (!GameInteractor::IsSaveLoaded(false)) {
        return;
    }

    const bool hasBombchus = INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU;
    const bool unlockedBombchus = hasBombchus && !hadBombchus;
    hadBombchus = hasBombchus;

    // The vanilla item table marks these as major, even when they're just refills.
    if (itemEntry.modIndex == MOD_NONE) {
        switch (itemEntry.itemId) {
            case ITEM_BOMBCHU:
            case ITEM_BOMBCHUS_5:
            case ITEM_BOMBCHUS_20:
                if (unlockedBombchus) {
                    Autosave_DispatchSave();
                }
                return;
            case ITEM_BEAN:
                if (BEANS_BOUGHT == 1) {
                    Autosave_DispatchSave();
                }
                return;
        }
    }

    // Songs and dungeon rewards are already marked as major in the item table.
    if (itemEntry.getItemCategory == ITEM_CATEGORY_MAJOR || itemEntry.getItemCategory == ITEM_CATEGORY_BOSS_KEY) {
        Autosave_DispatchSave();
    }
}

/**
 * @brief Autosave flag set event handler
 *
 * Should called when the player clears an major event.
 * Checks if is a major flag and dispatches a save request if it is.
 */
static void Autosave_OnFlagSet(int16_t flagType, int16_t flag) {
    if (flagType != FLAG_EVENT_CHECK_INF) {
        return;
    }

    switch (flag) {
        case EVENTCHKINF_OPENED_THE_DOOR_OF_TIME:
        case EVENTCHKINF_PULLED_MASTER_SWORD_FROM_PEDESTAL:
        case EVENTCHKINF_RAINBOW_BRIDGE_BUILT:
            Autosave_DispatchSave();
            break;
    }
}

/**
 * @brief Resets the autosave sub-systems runtime state
 */
static void Autosave_Reset() {
    lastSaveTimestamp = std::chrono::steady_clock::now();
    progressionSavePending = false;
    hadBombchus = INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU;
}

/**
 * @brief Initializes the autosave sub-system
 */
static void RegisterAutosave() {
    Autosave_Reset();
    const bool enabled = CVarGetInteger(Autosave::ENABLED_CVAR, 0) != 0;
    COND_HOOK(OnLoadGame, enabled, [](int32_t) { Autosave_Reset(); });
    COND_HOOK(OnGameFrameUpdate, enabled, Autosave_OnGameFrameUpdate);
    COND_HOOK(OnExitGame, enabled, [](int32_t) { Autosave_OnSoftResetSave(); });
    COND_HOOK(OnItemReceive, enabled, Autosave_OnItemReceive);
    COND_HOOK(OnFlagSet, enabled, Autosave_OnFlagSet);
}

static RegisterShipInitFunc initFunc(RegisterAutosave, { Autosave::ENABLED_CVAR });

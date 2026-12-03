#include "ArchipelagoFileSelect.h"
#include "Archipelago.h"
#include "soh/Enhancements/FileSelectEnhancements.h"
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/SohGui/SohGui.hpp"
#include "soh/cvar_prefixes.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include <cstdio>

extern "C" {
#include "z64.h"
#include "functions.h"
#include "src/overlays/gamestates/ovl_file_choose/file_choose.h"

void FileChoose_UpdateStickDirectionPromptAnim(GameState* thisx);
}

enum ArchipelagoMenuEntry {
    AMENU_START,
    AMENU_CHANGE_CONNECTION_INFO,
    AMENU_COUNT,
};

// Values of the ConnectionStatus CVar the client keeps up to date
enum ArchipelagoConnectionStatus {
    ACS_NOT_CONNECTED = 0,
    ACS_CONNECTING = 1,
    ACS_CONNECTION_ERROR = 2,
    ACS_SLOT_CONNECTED = 3,
    ACS_LOADING_DATA = 4,
    ACS_DATA_LOADED = 5,
};

// True from pressing "Start Archipelago" until the new file's name entry opens or the attempt fails.
static bool sStartingNewFile = false;

static int GetConnectionStatus() {
    return CVarGetInteger(CVAR_REMOTE_ARCHIPELAGO("ConnectionStatus"), 0);
}

static bool HasConnectionInfo() {
    return strnlen(CVarGetString(CVAR_REMOTE_ARCHIPELAGO("ServerAddress"), ""), 1) > 0 &&
           strnlen(CVarGetString(CVAR_REMOTE_ARCHIPELAGO("SlotName"), ""), 1) > 0;
}

static void PlaySfx(u16 sfx) {
    Audio_PlaySfxGeneral(sfx, &gSfxDefaultPos, 4, &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale,
                         &gSfxDefaultReverb);
}

extern "C" void Archipelago_FileSelectMenuOpened(FileChooseContext* fileChooseContext) {
    sStartingNewFile = false;
    fileChooseContext->archipelagoIndex = AMENU_START;
}

// Connects, fetches the slot data and then opens the name entry. Runs every frame while sStartingNewFile is set.
static void AdvanceNewFile(FileChooseContext* fileChooseContext) {
    ArchipelagoClient& client = ArchipelagoClient::GetInstance();

    switch (GetConnectionStatus()) {
        case ACS_NOT_CONNECTED:
            // The connection failed or was closed, the reason is in the Archipelago console
            sStartingNewFile = false;
            PlaySfx(NA_SE_SY_FSEL_ERROR);
            break;
        case ACS_SLOT_CONNECTED:
            client.RequestInitData();
            break;
        case ACS_DATA_LOADED:
            sStartingNewFile = false;
            SetArchipelagoParsing(true);
            OTRGlobals::Instance->gRandoContext->ParseArchipelago();
            SetArchipelagoParsing(false);
            PlaySfx(NA_SE_SY_FSEL_DECIDE_L);
            SohFileSelect_ShowPresetModal();
            FileChoose_StartNameEntryFromMenu(fileChooseContext);
            break;
        default:
            break;
    }
}

extern "C" void FileChoose_UpdateArchipelagoMenu(GameState* gameState) {
    FileChoose_UpdateStickDirectionPromptAnim(gameState);
    FileChooseContext* fileChooseContext = (FileChooseContext*)gameState;
    Input* input = &fileChooseContext->state.input[0];

    FileChoose_UpdateListMenuAnim(&fileChooseContext->archipelagoUIAlpha, &fileChooseContext->archipelagoArrowOffset);
    FileChoose_MoveListCursor(fileChooseContext, &fileChooseContext->archipelagoIndex, nullptr, AMENU_COUNT, 0);

    if (CHECK_BTN_ALL(input->press.button, BTN_B)) {
        sStartingNewFile = false;
        fileChooseContext->configMode = CM_SETTINGS_MENU_TO_QUEST;
        return;
    }

    if (sStartingNewFile) {
        AdvanceNewFile(fileChooseContext);
        return;
    }

    if (!CHECK_BTN_ALL(input->press.button, BTN_A)) {
        return;
    }

    if (fileChooseContext->archipelagoIndex == AMENU_CHANGE_CONNECTION_INFO) {
        PlaySfx(NA_SE_SY_FSEL_DECIDE_L);
        SohGui::ShowArchipelagoSettingsMenu();
        return;
    }

    switch (GetConnectionStatus()) {
        case ACS_NOT_CONNECTED:
            if (!HasConnectionInfo()) {
                PlaySfx(NA_SE_SY_FSEL_ERROR);
                return;
            }
            ArchipelagoClient::GetInstance().StartClient();
            sStartingNewFile = true;
            break;
        case ACS_SLOT_CONNECTED:
        case ACS_DATA_LOADED:
            sStartingNewFile = true;
            break;
        default:
            // Already connecting
            sStartingNewFile = true;
            break;
    }
}

extern "C" void FileChoose_DrawArchipelagoMenuWindowContents(FileChooseContext* fileChooseContext) {
    GraphicsContext* gfxCtx = fileChooseContext->state.gfxCtx;
    int16_t textAlpha = fileChooseContext->archipelagoUIAlpha;
    const int status = GetConnectionStatus();
    const bool connected = status >= ACS_SLOT_CONNECTED;

    for (uint8_t index = 0; index < AMENU_COUNT; index++) {
        uint8_t colorR = 255;
        uint8_t colorG = 255;
        uint8_t colorB = fileChooseContext->archipelagoIndex == index ? 80 : 255;
        const char* text = "Change Connection Info";

        if (index == AMENU_START) {
            text = connected ? "Start Archipelago" : "Connect and Start Archipelago";
            if (sStartingNewFile || (!connected && !HasConnectionInfo())) {
                colorR = colorG = colorB = 100;
            }
        }

        Interface_DrawTextLine(gfxCtx, (char*)text, 70, 80 + index * 16, colorR, colorG, colorB, textAlpha, 0.8f, true);
    }

    Interface_DrawTextLine(gfxCtx, (char*)"Server Address:", 70, 120, 255, 255, 255, textAlpha, 0.8f, true);
    Interface_DrawTextLine(gfxCtx, (char*)CVarGetString(CVAR_REMOTE_ARCHIPELAGO("ServerAddress"), "No Data"), 70, 130,
                           185, 185, 185, textAlpha, 0.8f, true);
    Interface_DrawTextLine(gfxCtx, (char*)"Slot Name:", 70, 145, 255, 255, 255, textAlpha, 0.8f, true);
    Interface_DrawTextLine(gfxCtx, (char*)CVarGetString(CVAR_REMOTE_ARCHIPELAGO("SlotName"), "No Data"), 70, 155, 185,
                           185, 185, textAlpha, 0.8f, true);

    int statusX = 75 + Interface_DrawTextLine(gfxCtx, (char*)"Status:", 70, 175, 255, 255, 255, textAlpha, 0.8f, true);
    switch (status) {
        case ACS_NOT_CONNECTED:
            Interface_DrawTextLine(gfxCtx, (char*)"Not Connected", statusX, 175, 255, 120, 120, textAlpha, 0.8f, true);
            break;
        case ACS_CONNECTING:
        case ACS_CONNECTION_ERROR:
            Interface_DrawTextLine(gfxCtx, (char*)"Connecting...", statusX, 175, 185, 185, 185, textAlpha, 0.8f, true);
            break;
        case ACS_SLOT_CONNECTED:
            Interface_DrawTextLine(gfxCtx, (char*)"Connected", statusX, 175, 120, 255, 120, textAlpha, 0.8f, true);
            break;
        case ACS_LOADING_DATA: {
            int offset = Interface_DrawTextLine(gfxCtx, (char*)"Loading Data: ", statusX, 175, 185, 185, 185, textAlpha,
                                                0.8f, true);
            char progress[32];
            snprintf(progress, sizeof(progress), "(%zu/%zu)", Archipelago_FetchHintCurrent(),
                     Archipelago_FetchHintMax());
            Interface_DrawTextLine(gfxCtx, progress, statusX + offset, 175, 185, 185, 185, textAlpha, 0.8f, true);
            break;
        }
        case ACS_DATA_LOADED:
            Interface_DrawTextLine(gfxCtx, (char*)"Ready to begin", statusX, 175, 120, 255, 120, textAlpha, 0.8f, true);
            break;
    }

    FileChoose_DrawListCursorArrow(fileChooseContext, textAlpha, 62, 85 + 16 * fileChooseContext->archipelagoIndex,
                                   false);
}

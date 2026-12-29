#include "ArchipelagoStatusWindow.h"
#include "ArchipelagoTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/cvar_prefixes.h"

#include <algorithm>

#include <fast/Fast3dGui.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

extern "C" {
#include "z64.h"
#include "macros.h"
#include "variables.h"
extern PlayState* gPlayState;
}

static constexpr float kFullyVisibleSeconds = 10.0f;
static constexpr float kFadeSeconds = 3.0f;

void ArchipelagoStatusWindow::Draw() {
    if (!GameInteractor::IsSaveLoaded(true) || !IS_ARCHIPELAGO) {
        mSecondsConnected = 0.0f;
        return;
    }

    const char* text = "Connecting...";
    ImVec4 color = ImVec4(0.7f, 0.7f, 0.7f, 1.0f);
    bool connected = false;
    switch (CVarGetInteger(CVAR_REMOTE_ARCHIPELAGO("ConnectionStatus"), ACS_NOT_CONNECTED)) {
        case ACS_NOT_CONNECTED: {
            text = "Not Connected";
            color = ImVec4(1.0f, 0.47f, 0.47f, 1.0f);
            break;
        }
        case ACS_SLOT_CONNECTED:
        case ACS_DATA_LOADED: {
            text = "Connected";
            color = ImVec4(0.47f, 1.0f, 0.47f, 1.0f);
            connected = true;
            break;
        }
        default: {
            break;
        }
    }

    if (!connected || gPlayState->pauseCtx.state != 0) {
        mSecondsConnected = 0.0f;
    } else {
        mSecondsConnected += ImGui::GetIO().DeltaTime;
    }

    const float alpha = std::min((kFullyVisibleSeconds + kFadeSeconds - mSecondsConnected) / kFadeSeconds, 1.0f);
    if (alpha <= 0.0f) {
        return;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float margin = 30.0f;

    ImGui::PushStyleColor(ImGuiCol_WindowBg,
                          ImVec4(0, 0, 0, CVarGetFloat(CVAR_SETTING("Notifications.BgOpacity"), 0.5f)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);

    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x + margin, viewport->Pos.y + viewport->Size.y - margin),
                            ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::Begin("ArchipelagoStatusOverlay", nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings);
    ImGui::SetWindowFontScale(CVarGetFloat(CVAR_SETTING("Notifications.Size"), 1.8f));

    auto gui = std::dynamic_pointer_cast<Fast::Fast3dGui>(Ship::Context::GetRawInstance()->GetWindow()->GetGui());
    ImGui::Image(gui->GetTextureByName("Archipelago Progressive Icon"), ImVec2(24, 24));
    ImGui::SameLine();
    ImGui::TextColored(color, "%s", text);

    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

#pragma once

#include <ship/window/gui/GuiWindow.h>

// Connection status overlay of a loaded Archipelago file. It stays while the client is not connected or the game is
// paused and fades out otherwise.
class ArchipelagoStatusWindow final : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;

    void InitElement() override{};
    void DrawElement() override{};
    void Draw() override;
    void UpdateElement() override{};

  private:
    float mSecondsConnected = 0.0f;
};

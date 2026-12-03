#pragma once

#include <libultraship/libultra/types.h>

#ifdef __cplusplus
extern "C" {
#endif
struct GameState;
struct FileChooseContext;

// Writes the Archipelago data (connection info, scouted locations) of the connected slot into the new save file.
void Archipelago_InitSaveFile(void);

// Resets the menu state when the Archipelago menu opens on the file select screen.
void Archipelago_FileSelectMenuOpened(struct FileChooseContext* fileChooseContext);
void FileChoose_UpdateArchipelagoMenu(struct GameState* gameState);
void FileChoose_DrawArchipelagoMenuWindowContents(struct FileChooseContext* fileChooseContext);
#ifdef __cplusplus
};
#endif

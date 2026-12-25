// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define OF_SD_MOUNT "/sd"
#define OF_FOLDER   "/fodder"              // as the player sees it on the card
#define OF_GAME_DIR OF_SD_MOUNT OF_FOLDER  // Data, Campaigns, Saves, the log

// Shows a text until a key goes down, then starts the launcher.
typedef void (*of_fatal_fn)(const char* text);

// Starts the game on a task of its own and returns.
void of_tanmatsu_start(of_fatal_fn fatal);

#ifdef __cplusplus
}
#endif

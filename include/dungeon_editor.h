#ifndef __DUNGEON_EDITOR_H__
#define __DUNGEON_EDITOR_H__

#include "gf2d_windows.h"

/**
 * @brief opens the dungeon floor parameter editor window for randomdungeon1.json
 * @return pointer to the created Window, or NULL on error
 */
Window* dungeon_editor_open(void);

/**
 * @brief closes and frees the dungeon floor editor window if open
 */
void dungeon_editor_close(void);

/**
 * @brief checks whether the dungeon floor editor window is currently open
 * @return 1 if open, 0 otherwise
 */
Uint8 dungeon_editor_is_open(void);

#endif
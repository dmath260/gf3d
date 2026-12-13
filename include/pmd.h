#ifndef __PMD_H__
#define __PMD_H__

/**
* @brief starts up the game, loading a specified level in the process
* @param level the level to load
*/
void pmd_start(GFC_TextLine* level);

/**
* @brief cleans up the game and returns to the main menu
*/
void pmd_cleanup();

#endif
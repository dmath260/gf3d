#ifndef __PMD_H__
#define __PMD_H__

/**
* @brief starts up the game, loading a specified level in the process
* @param level the level to load
*/
void pmd_start(const char* level);

/**
* @brief advances to the next floor or quits to the main menu if the current floor is the last
*/
void pmd_next_floor();

/**
* @brief cleans up the game and returns to the main menu
*/
void pmd_cleanup();

#endif
#ifndef __POKEMON_H__
#define __POKEMON_H__

#include "entity.h"

/**
* @brief spawns a new Pokemon
* @param position the tile to spawn the Pokemon on
* @param pokemonName name of the Pokemon species to spawn
* @param team 0 for ally, 1 for enemy
* @param lv the level to spawn the Pokemon at (between 1 and 100)
* @return the Pokemon if successful or NULL on failure
*/
Entity* pokemon_spawn(GFC_Vector3D position, const char* pokemonName, Uint8 team, Uint8 lv);

/**
* @brief attempts to spawn a Pokemon at a random free tile in a room on the floor
* @return the Pokemon if successful or NULL on failure
* @note attempts to spawn the Pokemon 100 times before returning NULL
*/
Entity* pokemon_enemy_spawn_random();

/**
* @brief attempts to spawn a Pokemon at a fixed tile in a room on the floor
* @param tile the tile to spawn the Pokemon on
* @return the Pokemon if successful or NULL on failure
*/
Entity* pokemon_enemy_spawn(GFC_Vector2D tile);

/**
* @brief relegates the player to a regular Pokemon
* @note this means replacing its think/update/free/etc. functions
*/
void pokemon_relegate_player();

/**
* @brief increases a Pokemon's level if it has enough XP
*/
void pokemon_level_up(Entity* self);

#endif

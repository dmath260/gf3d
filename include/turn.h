#ifndef __TURN_H__
#define __TURN_H__

#include "entity.h"

/**
* @brief initializes the turn order
* @param maxPlayers the maximum number of players supported
* @param maxEnts the maximum number of entities supported (including players)
* @param maxTurns the maximum number of turns for a single floor
*/
void turn_init(Uint8 maxPlayers, Uint8 maxEnts, Uint16 maxTurns);

/**
 * @brief gets the maximum number of entities tracked by the turn system
 * @return maxEnts, as configured in turn_init
 */
Uint8 turn_get_max_ents();

/**
* @brief adds an entity to the turn order
* @param ent the entity to add
* @return 1 on success, 0 on failure
*/
Uint8 turn_order_add(Entity* ent);

/**
* @brief checks if it's an entity's turn
* @param ent the entity to add
* @return 1 if it's the entity's turn, 0 otherwise
*/
Uint8 turn_is_my(Entity* ent);

/**
* @brief increments to the turn order
* @param ent the entity trying to increment the turn order
* @return 0 if the entity doesn't exist or it's someone else's turn, 1 otherwise
*/
Uint8 turn_increment(Entity* ent);

/**
* @brief removes an entity from the turn order
* @param ent the entity to remove
* @return 1 on success, 0 on failure
*/
Uint8 turn_remove(Entity* ent);

/**
* @brief resets the turn counter
* @note call when arriving at a new floor
*/
void turn_reset();

/**
* @brief sets a player to become the current player (first in turn order)
* @param ent the entity to set as player
* @param swap 0 to keep current order the same, anything else swaps order
* @return 1 on success, 0 on failure
*/
Uint8 turn_set_player(Entity* ent, Uint8 swap);

/**
* @brief changes the player to the next available player if possible
* @return 1 on success, 0 on failure (no healthy players left)
*/
Uint8 turn_next_player();

/**
* @brief gives the entire player team a set amount of xp
* @param xp the amount of xp to give them
* @note only gives xp to players who are below level 100
*/
void turn_give_player_team_xp(int xp);

/**
* @brief checks if any entities that can take turns are currently moving
* @return 0 if everybody's stopped, 1 otherwise
* @note call when controlling the player or when an NPC is about to attack
*/
Uint8 turn_anybody_moving();

/**
* @brief returns the current turn order
* @return the current turn order
*/
Entity** turn_get_active_entities();

#endif

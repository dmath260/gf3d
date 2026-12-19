#ifndef __DUNGEON_H__
#define __DUNGEON_H__

#include "level.h"

#define FLOOR_WIDTH         56
#define FLOOR_HEIGHT        32
#define TILE_DIM            16
#define DUNGEON_MAX_ALLIES  4

typedef enum
{
    FL_Medium_Large,
    FL_Small,
    FL_One_Room,
    FL_Outer_Ring,
    FL_Crossroads,
    FL_Two_Rooms,
    FL_Line,
    FL_Cross,
    FL_Small_Medium,
    FL_Beetle,
    FL_Outer_Rooms,
    FL_Medium
} FloorLayout;

typedef struct
{
    GFC_TextLine skyFile;
    GFC_TextLine tileFile;
    GFC_TextLine wallFile;
    GFC_TextLine musicFile;

    FloorLayout layout;
    int floorConnectivity;
    int extraHallwayDensity;
    int roomDensity;
    Bool allowDeadEnds;
    Uint8 darkness;

    int initialEnemyDensity;
    int trapDensity;

    GFC_TextWord* enemyList;
    Uint8* enemyLevels;
    Uint8 enemyCount;

    Uint32 seed;
} DungeonGenParams;

typedef struct
{
    Level* level;
    int floorIndex;
    int floorCount;
    GFC_Vector2D playerSpawn;
    GFC_Vector2D allySpawns[DUNGEON_MAX_ALLIES];
    int allySpawnCount;
    GFC_Vector2D stairsSpawn;
    GFC_Vector2D* enemySpawns;
    int enemySpawnCount;
} GeneratedDungeon;

/**
 * @brief loads generation parameters from a multi-floor JSON file and generates a floor
 * @param filename path to the dungeon JSON file
 * @param floorIndex zero-based index of the floor inside the JSON "floors" array
 * @param seedOverride overrides the seed specified in the JSON if not 0
 * @return generated dungeon containing the built level and spawn coordinates
 */
GeneratedDungeon dungeon_load(
    const char* filename,
    int floorIndex,
    Uint32 seedOverride);

/**
 * @brief generates a procedural 56x32 Level using PMD's grid-cell algorithm
 * @param params configuration parameters for the floor
 * @return generated dungeon containing the built level and spawn coordinates
 */
GeneratedDungeon dungeon_generate(const DungeonGenParams* params);

/**
 * @brief spawns the player, up to 4 allies, and initial enemies onto the generated floor
 * @param dungeon pointer to the generated dungeon data
 * @param playerSpecies species name for the player leader
 * @param playerLevel level for the player leader
 * @param allySpecies array of species names for teammates (can be NULL)
 * @param allyLevels array of levels for teammates (can be NULL)
 * @param allyCount number of teammates to spawn (clamped to DUNGEON_MAX_ALLIES)
 */
void dungeon_spawn_entities(
    GeneratedDungeon* dungeon,
    const char* playerSpecies,
    Uint8 playerLevel,
    const GFC_TextWord* allySpecies,
    const Uint8* allyLevels,
    int allyCount);

/**
 * @brief frees allocated arrays inside a DungeonGenParams struct
 * @param params the parameters to clean up
 */
void dungeon_params_free(DungeonGenParams* params);

/**
 * @brief frees spawn arrays inside a GeneratedDungeon struct (does not free the Level itself)
 * @param dungeon the generated dungeon data to clean up
 */
void dungeon_generated_free(GeneratedDungeon* dungeon);

/**
 * @brief advances an active dungeon to the next floor, carrying over the player and allies
 * @param dungeon pointer to the current GeneratedDungeon
 * @param filename path to the dungeon JSON file
 * @param seedOverride overrides the seed specified in the JSON if not 0
 * @return 1 if advanced to the next floor, 0 if no floors remain or on error
 */
Uint8 dungeon_advance_floor(
    GeneratedDungeon* dungeon,
    const char* filename,
    Uint32 seedOverride);

#endif
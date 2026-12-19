#ifndef __LEVEL_H__
#define __LEVEL_H__

#include "gfc_audio.h"
#include "gfc_shape.h"

#include "model.h"
#include "entity.h"

typedef struct
{
	Model* sky;
	GFC_TextLine skyFile;
	Model* terrain;
	GFC_TextLine terrainFile;
	GFC_Matrix4 terrainMatrix;
	Model* tile;
	GFC_TextLine tileFile;
	Uint8 tileDim;
	Model* wall;
	GFC_TextLine wallFile;
	Model* bakedTiles;
	Model* bakedWalls;
	Model** bakedTraps;
	Uint8 lightRange;
	GFC_Box bounds; //don't let anything leave this
	Mix_Music* backgroundMusic;
	GFC_TextLine musicFile;
	SJson* json; // keep the json around in case we need to reference it
	Uint8* tileMap;
	int* trapMap;
	Entity** entityMap;
	GFC_Vector2I tileSize; // how many tiles wide and tall
	GFC_TextWord* enemyList;
	Uint8* enemyLevels;
	Uint8 enemyCount;
}Level;

/**
* @brief check if the bounding box provided is clipping or outside the level bounds
* @param level the level to compare
* @param aabb the bounding box in world space
*/
Uint8 level_bounds_check(Level* level, GFC_Box aabb);

Level* level_new();

/**
* @brief bakes all tiles that use a given model
* @param src the source model to bake
* @param offsets list of coordinates for each instance of the model
* @param count the number of instances of the model to bake
* @param name the name of the baked model once finished
* @return combined baked model or NULL on failure
*/
Model* level_bake_single_model(Model* src, GFC_Vector3D* offsets, Uint32 count, const char* name);

Level* level_load(const char* filename);

Level* level_get_the();

void level_set_the(Level* level);

GFC_Vector2I level_get_tile_size();

void level_free(Level* level);

void level_draw(Level* level);

/**
* @brief returns the tile index for a given x and y
* @param level the level to check
* @param x the x-position of the tile in the 2D tilemap
* @param y the y-position of the tile in the 2D tilemap
* @return -1 on failure, index of the tile otherwise
*/
Sint32 level_get_tile_index(Level* level, Uint16 x, Uint16 y);

/**
* @brief translates level coordinates to tilemap coordinates
* @param level the level to check
* @param pos the position in the coordinate space
* @return vector (-1, -1) on failure, coordinates on the tilemap otherwise
*/
GFC_Vector2D level_coords_to_tile(Level* level, GFC_Vector3D pos);

/**
* @brief checks if a specified tile can be walked on AND is not a trap
* @param level the level to check
* @param tile the tile to check
* @return 1 if the file is free, 0 otherwise
*/
Uint8 level_is_tile_free(Level* level, GFC_Vector2D tile);

/**
* @brief checks if a specified tile is a trap
* @param level the level to check
* @param tile the tile to check
* @return -1 if the tile is invalid or not walkable, 0 if not a trap, trap index otherwise
*/
int level_is_tile_trap(Level* level, GFC_Vector2D tile);

/**
* @brief gets the bounds of a room based on the current position (including all corners)
* @param level the level to check
* @param pos the position in the coordinate space
* @return rect (-1, -1, -1, -1) on failure, tilemap coords of opposite corners of the room otherwise
*/
GFC_Rect level_get_room_bounds(Level* level, GFC_Vector3D pos);

#endif

#include "simple_logger.h"
#include "simple_json.h"

#include "gfc_input.h"

#include "gf3d_obj_load.h"
#include "gf3d_lights.h"

#include "level.h"
#include "player.h"

static Level* theLevel = NULL;
static GFC_Vector2I tileSize = {0};

Uint8 level_bounds_check(Level* level, GFC_Box aabb)
{
	if (!level) return 0;
	if (
		aabb.x < level->bounds.x || aabb.x + aabb.w > level->bounds.x + level->bounds.w ||
		aabb.y < level->bounds.y || aabb.y + aabb.h > level->bounds.y + level->bounds.h ||
		aabb.z < level->bounds.z || aabb.z + aabb.d > level->bounds.z + level->bounds.d
	) return 1;
	return 0;
}

Level* level_new() {
	Level* level;
	level = gfc_allocate_array(sizeof(Level), 1);
	if (!level)
	{
		slog("Failed to allocate level data");
		return NULL;
	}
	tileSize.x = 56;
	tileSize.y = 32;

	// boilerplate init stuff
	gfc_matrix4_identity(level->terrainMatrix);
	return level;
}

Model* level_bake_single_model(Model* src, GFC_Vector3D* offsets, Uint32 count, const char* name)
{
	Model* out;
	Mesh* srcMesh, * dstMesh;
	MeshPrimitive* srcPrim, * dstPrim;
	Uint32 p, pCount, i, v, f, totalVerts, totalFaces, vCursor, fCursor;

	if ((!src) || (!offsets) || (count == 0)) return NULL;
	srcMesh = gfc_list_get_nth(src->mesh_list, 0);
	if (!srcMesh) return NULL;

	out = model_new();
	if (!out) return NULL;
	gfc_line_cpy(out->filename, name);

	if (src->texture) {
		out->texture = src->texture;
		out->texture->_refcount++;
	}
	if ((src->textures) && (src->textureCount > 0))
	{
		out->textureCount = src->textureCount;
		out->textures = gfc_allocate_array(sizeof(Texture*), src->textureCount);
		for (i = 0; i != src->textureCount; i++)
		{
			out->textures[i] = src->textures[i];
			if (out->textures[i]) out->textures[i]->_refcount++;
		}
	}
	if (src->material) {
		out->material = src->material;
		out->material->_refCount++;
	}

	dstMesh = gf3d_mesh_new();
	gfc_line_cpy(dstMesh->filename, name);
	pCount = gfc_list_get_count(srcMesh->primitives);

	for (p = 0; p != pCount; p++)
	{
		srcPrim = gfc_list_get_nth(srcMesh->primitives, p);
		if ((!srcPrim) || (!srcPrim->objData)) continue;

		totalVerts = srcPrim->objData->face_vert_count * count;
		totalFaces = srcPrim->objData->face_count * count;

		dstPrim = gf3d_mesh_primitive_new();
		dstPrim->objData = (ObjData*)gfc_allocate_array(sizeof(ObjData), 1);
		dstPrim->objData->face_vert_count = totalVerts;
		dstPrim->objData->face_count = totalFaces;
		dstPrim->objData->faceVertices = (Vertex*)gfc_allocate_array(sizeof(Vertex), totalVerts);
		dstPrim->objData->outFace = (Face*)gfc_allocate_array(sizeof(Face), totalFaces);
		
		vCursor = 0;
		fCursor = 0;
		for (i = 0; i != count; i++)
		{
			for (v = 0; v != srcPrim->objData->face_vert_count; v++)
			{
				dstPrim->objData->faceVertices[vCursor + v] = srcPrim->objData->faceVertices[v];
				gfc_vector3d_add(
					dstPrim->objData->faceVertices[vCursor + v].vertex,
					dstPrim->objData->faceVertices[vCursor + v].vertex,
					offsets[i]);
			}
			for (f = 0; f != srcPrim->objData->face_count; f++)
			{
				dstPrim->objData->outFace[fCursor + f].verts[0] = srcPrim->objData->outFace[f].verts[0] + vCursor;
				dstPrim->objData->outFace[fCursor + f].verts[1] = srcPrim->objData->outFace[f].verts[1] + vCursor;
				dstPrim->objData->outFace[fCursor + f].verts[2] = srcPrim->objData->outFace[f].verts[2] + vCursor;
			}
			vCursor += srcPrim->objData->face_vert_count;
			fCursor += srcPrim->objData->face_count;
		}
		gf3d_mesh_create_vertex_buffer_from_vertices(dstPrim);
		gfc_list_append(dstMesh->primitives, dstPrim);
	}
	gfc_list_append(out->mesh_list, dstMesh);
	return out;
}

Level* level_load(const char* filename)
{
	SJson* json, *data, *ent, *rows, *tiles, *tile;
	const char* str;
	Level* level;
	int i, j, index, enemyCount, maxCount;
	Uint8 lv;
	GFC_Vector3D* tileOffsets, *wallOffsets, **trapOffsets;
	Uint32 tileCount, wallCount, *trapCounts, trap;
	Model* trapModel;
	GFC_TextLine trapPath;

	json = sj_load(filename);
	if (!json)
	{
		slog("Failed to open level file %s", filename);
		return NULL;
	}
	data = sj_object_get_value(json, "level");
	if (!data)
	{
		sj_free(json);
		slog("File %s does not contain level data", filename);
		return NULL;
	}
	level = level_new();
	if (!level)
	{
		sj_free(json);
		return NULL;
	}

	str = sj_object_get_string(data, "sky");
	if (str)
	{
		level->sky = model_load(str);
		if (level->sky) gfc_line_cpy(level->skyFile, str);
	}
	str = sj_object_get_string(data, "terrain");
	if (str)
	{
		level->terrain = model_load(str);
		if (level->terrain) gfc_line_cpy(level->terrainFile, str);
	}
	str = sj_object_get_string(data, "tile");
	if (str)
	{
		level->tile = model_load(str);
		if (level->tile) gfc_line_cpy(level->tileFile, str);
	}
	str = sj_object_get_string(data, "wall");
	if (str)
	{
		level->wall = model_load(str);
		if (level->wall) gfc_line_cpy(level->wallFile, str);
	}
	sj_object_get_uint8(data, "tileDim", &level->tileDim);
	if (!level->tileDim)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}
	sj_object_get_uint8(data, "lightRange", &level->lightRange);
	if (!level->lightRange) level->lightRange = 2;

	rows = sj_object_get_value(data, "enemies");
	enemyCount = sj_array_count(rows);
	if (!enemyCount)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}
	level->enemyList = gfc_allocate_array(sizeof(GFC_TextWord), enemyCount);
	level->enemyLevels = gfc_allocate_array(sizeof(Uint8), enemyCount);
	for (i = 0; i < enemyCount; i++)
	{
		ent = sj_array_get_nth(rows, i);
		if (!ent) continue;
		str = sj_object_get_string(ent, "name");
		if (str)
		{
			gfc_word_cpy(level->enemyList[i], str);
			sj_object_get_uint8(ent, "level", &lv);
			if (!(lv >= 1 && lv <= 100)) lv = 10;
			level->enemyLevels[i] = lv;
		}
	}
	level->enemyCount = enemyCount;

	rows = sj_object_get_value(data, "tilemap");
	if (sj_array_count(rows) != tileSize.y)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	tiles = sj_array_nth(rows, 0);
	if (sj_array_count(tiles) != tileSize.x)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	level->tileMap = gfc_allocate_array(sizeof(Uint8), tileSize.x * tileSize.y);
	if (!level->tileMap)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	for (j = 0; j < tileSize.y; j++)
	{
		tiles = sj_array_get_nth(rows, j);
		if (!tiles) continue;
		for (i = 0; i < tileSize.x; i++)
		{
			tile = sj_array_get_nth(tiles, i);
			if (!tile) continue;
			index = level_get_tile_index(level, i, j);
			if (index == -1) continue;
			sj_get_uint8_value(tile, &level->tileMap[index]);
		}
	}

	rows = sj_object_get_value(data, "traps");
	if (sj_array_count(rows) != tileSize.y)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	tiles = sj_array_nth(rows, 0);
	if (sj_array_count(tiles) != tileSize.x)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	level->trapMap = gfc_allocate_array(sizeof(int), tileSize.x * tileSize.y);
	if (!level->trapMap)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	for (j = 0; j < tileSize.y; j++)
	{
		tiles = sj_array_get_nth(rows, j);
		if (!tiles) continue;
		for (i = 0; i < tileSize.x; i++)
		{
			tile = sj_array_get_nth(tiles, i);
			if (!tile) continue;
			index = level_get_tile_index(level, i, j);
			if (index == -1) continue;
			sj_get_integer_value(tile, &level->trapMap[index]);
		}
	}
	
	level->entityMap = gfc_allocate_array(sizeof(Entity *), tileSize.x * tileSize.y);
	if (!level->entityMap)
	{
		level_free(level);
		sj_free(json);
		return NULL;
	}

	level->bounds = gfc_box(
		0,
		0,
		-20,
		level->tileDim * tileSize.x,
		level->tileDim * tileSize.y,
		40
	);

	maxCount = (tileSize.x + 16) * (tileSize.y + 10);
	tileOffsets = gfc_allocate_array(sizeof(GFC_Vector3D), maxCount);
	wallOffsets = gfc_allocate_array(sizeof(GFC_Vector3D), maxCount);
	trapOffsets = gfc_allocate_array(sizeof(GFC_Vector3D *), 7);
	trapCounts = gfc_allocate_array(sizeof(Uint32), 7);
	for (i = 0; i < 7; i++) trapCounts[i] = 0;
	tileCount = 0;
	wallCount = 0;
	for (i = 0; i < 7; i++) trapOffsets[i] = gfc_allocate_array(sizeof(GFC_Vector3D*), maxCount);

	for (i = -8; i != tileSize.x + 8; i++)
	{
		for (j = -5; j != tileSize.y + 5; j++)
		{
			if (!(i < 0 || j < 0 || level_get_tile_index(level, i, j) == -1) &&
				level->trapMap[level_get_tile_index(level, i, j)] > 0)
			{
				trap = level->trapMap[level_get_tile_index(level, i, j)] - 1;
				if (trap >= 5 || gfc_input_command_down("show_traps"))
				{
					trapOffsets[trap][trapCounts[trap]++] = gfc_vector3d(
						level->tileDim * i + level->tileDim / 2,
						level->tileDim * j + level->tileDim / 2,
						-16);
					continue;
				}
			}
			tileOffsets[tileCount++] = gfc_vector3d(
				level->tileDim * i + level->tileDim / 2,
				level->tileDim * j + level->tileDim / 2,
				-16);
			if ((i < 0 || j < 0 || level_get_tile_index(level, i, j) == -1) ||
				!level->tileMap[level_get_tile_index(level, i, j)])
			{
				wallOffsets[wallCount++] = gfc_vector3d(
					level->tileDim * i + level->tileDim / 2,
					level->tileDim * j + level->tileDim / 2,
					-8);
			}
		}
	}
	level->bakedTiles = level_bake_single_model(level->tile, tileOffsets, tileCount, "baked_tiles");
	level->bakedWalls = level_bake_single_model(level->wall, wallOffsets, wallCount, "baked_walls");
	level->bakedTraps = gfc_allocate_array(sizeof(Model *), 7);
	for (i = 0; i < 7; i++)
	{
		if (trapCounts[i] > 0)
		{
			if (i == 6) gfc_line_cpy(trapPath, "models/traps/stairs.model");
			else sprintf(trapPath, "models/traps/trap%i.model", i + 1);
			trapModel = model_load(trapPath);
			level->bakedTraps[i] = level_bake_single_model(trapModel, trapOffsets[i], trapCounts[i], "baked_traps");
		}
		free(trapOffsets[i]);
	}
	free(tileOffsets);
	free(wallOffsets);
	free(trapOffsets);
	free(trapCounts);

	str = sj_object_get_string(data, "music");
	if (str)
	{
		level->backgroundMusic = gfc_sound_load_music(str);
		if (level->backgroundMusic)
		{
			gfc_line_cpy(level->musicFile, str);
			Mix_PlayMusic(level->backgroundMusic, -1);
		}
	}

	level->json = json;
	level->tileSize = tileSize;
	theLevel = level;
	return level;
}

Level* level_get_the()
{
	return theLevel;
}

void level_set_the(Level* level)
{
	Level* old_level;

	if (!level) return;

	old_level = theLevel;
	if (old_level && old_level != level)
	{
		if (!level->backgroundMusic &&
			old_level->backgroundMusic &&
			gfc_line_cmp(old_level->musicFile, level->musicFile) == 0)
		{
			level->backgroundMusic = old_level->backgroundMusic;
			old_level->backgroundMusic = NULL;
		}
		level_free(old_level);
	}

	theLevel = level;
	tileSize = level->tileSize;
}

GFC_Vector2I level_get_tile_size()
{
	return tileSize;
}

void level_free(Level* level)
{
	int i;
	if (!level) return;
	model_free(level->sky);
	model_free(level->terrain);
	model_free(level->tile);
	model_free(level->wall);
	model_free(level->bakedTiles);
	model_free(level->bakedWalls);
	for (i = 0; i < 7; i++)
	{
		if (level->bakedTraps[i]) model_free(level->bakedTraps[i]);
	}
	free(level->bakedTraps);
	if (level->backgroundMusic)
	{
		Mix_HaltMusic();
		Mix_FreeMusic(level->backgroundMusic);
	}
	sj_free(level->json);
	free(level->tileMap);
	free(level->trapMap);
	free(level->entityMap);
	free(level->enemyList);
	free(level->enemyLevels);
	free(level);
	theLevel = NULL;
}

void level_draw(Level* level)
{
	GFC_Matrix4 id;
	LightUBO light_ubo;
	int i;
	if (!level) return;
	light_ubo = gf3d_light_get_global_lights_ubo();
	gfc_matrix4_identity(id);
	model_draw_sky(level->sky, id, GFC_COLOR_WHITE);
	if (level->bakedTiles) model_draw(level->bakedTiles, id, GFC_COLOR_WHITE, &light_ubo, 0, 0, GFC_COLOR_WHITE);
	if (level->bakedWalls) model_draw(level->bakedWalls, id, GFC_COLOR_WHITE, &light_ubo, 0, 0, GFC_COLOR_WHITE);
	if (level->bakedTraps)
	{
		for (i = 0; i < 7; i++) {
			if (level->bakedTraps[i])
				model_draw(level->bakedTraps[i], id, GFC_COLOR_WHITE, &light_ubo, 0, 0, GFC_COLOR_WHITE);
		}
	}
}


Sint32 level_get_tile_index(Level *level, Uint16 x, Uint16 y)
{
	if (!level || !level->tileMap) return -1;
	if (x >= tileSize.x || y >= tileSize.y) return -1;
	return ((y * tileSize.x) + x);
}

GFC_Vector2D level_coords_to_tile(Level *level, GFC_Vector3D pos)
{
	if (!level || !level->tileMap) return gfc_vector2d(-1,-1);
	if (pos.x >= tileSize.x * level->tileDim) return gfc_vector2d(-1, -1);
	if (pos.y >= tileSize.y * level->tileDim) return gfc_vector2d(-1, -1);
	return gfc_vector2d(floor(pos.x / level->tileDim), floor(pos.y / level->tileDim));
}

Uint8 level_is_tile_free(Level* level, GFC_Vector2D tile)
{
	Sint32 idx;
	if (!level) return 0;
	idx = level_get_tile_index(level, tile.x, tile.y);
	if (idx == -1) return 0;
	if (!level->tileMap[idx] || level->entityMap[idx] || level->trapMap[idx]) return 0;
	return 1;
}

int level_is_tile_trap(Level* level, GFC_Vector2D tile)
{
	Sint32 idx;
	if (!level) return -1;
	idx = level_get_tile_index(level, tile.x, tile.y);
	if (idx == -1) return -1;
	return level->trapMap[idx];
}

GFC_Rect level_get_room_bounds(Level* level, GFC_Vector3D pos)
{
	GFC_Rect bounds;
	GFC_Vector2D pos_tile;
	Sint32 idx, d;
	Uint8 r;
	if (!level || !level->tileMap) return gfc_rect(-1, -1, -1, -1);
	pos_tile = level_coords_to_tile(level, pos);
	if (pos_tile.x == -1) return gfc_rect(-1, -1, -1, -1);
	bounds = gfc_rect(pos_tile.x, pos_tile.y, pos_tile.x, pos_tile.y);
	idx = level_get_tile_index(level, pos_tile.x, pos_tile.y);
	if (idx == -1) return gfc_rect(-1, -1, -1, -1);
	r = level->tileMap[idx];
	if (r < 2) return gfc_rect(-1, -1, -1, -1);
	for (d = pos_tile.x - 1; d >= 0; d--)
	{
		if (level->tileMap[idx - 1] != r) break;
		bounds.x = d;
		idx--;
	}
	idx = level_get_tile_index(level, pos_tile.x, pos_tile.y);
	for (d = pos_tile.x + 1; d < tileSize.x; d++)
	{
		if (level->tileMap[idx + 1] != r) break;
		bounds.w = d;
		idx++;
	}
	idx = level_get_tile_index(level, pos_tile.x, pos_tile.y);
	for (d = pos_tile.y - 1; d >= 0; d--)
	{
		if (level->tileMap[idx - tileSize.x] != r) break;
		bounds.y = d;
		idx -= tileSize.x;
	}
	idx = level_get_tile_index(level, pos_tile.x, pos_tile.y);
	for (d = pos_tile.y + 1; d < tileSize.y; d++)
	{
		if (level->tileMap[idx + tileSize.x] != r) break;
		bounds.h = d;
		idx += tileSize.x;
	}
	return bounds;
}
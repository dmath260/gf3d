#include "simple_logger.h"

#include "gf3d_lights.h"

#include "level.h"
#include "light.h"
#include "player.h"

#define MAX_LIGHTS 16

typedef struct {
    GF3D_Light* lights[MAX_LIGHTS];
    int active_count;
} LightManager;

static LightManager light_manager = { 0 };

void light_init() {
    gf3d_lights_init();
    for (int i = 0; i < MAX_LIGHTS; i++) {
        light_manager.lights[i] = gf3d_light_new();
        light_manager.lights[i]->color = gfc_vector4d(1, 0.95, 0.85, 1);
        light_manager.lights[i]->brightness = 0;
        light_manager.lights[i]->position.w = 1;
        light_manager.lights[i]->angle = 0;
    }
}

void light_update() {
    Level* level;
    Entity* player;
    GFC_Vector2D tile_coords;
    Sint32 tile_idx;
    GFC_Rect bounds;
    float radius, width, height, z, range;
    GF3D_Light* light;

    level = level_get_the();
    player = player_get_the();
    if (!level || !player) return;

    for (int i = 0; i < MAX_LIGHTS; i++) {
        light_manager.lights[i]->brightness = 0;
    }
    

    tile_coords = level_coords_to_tile(level, player->position);
    if (tile_coords.x == -1) return;
    tile_idx = level_get_tile_index(level, tile_coords.x, tile_coords.y);
    if (tile_idx == -1) return;
    z = level->tileDim * 3;

    if (level->tileMap[tile_idx] >= 2) {
        bounds = level_get_room_bounds(level, player->position);
        bounds.x = (bounds.x - 1) * level->tileDim;
        bounds.y = (bounds.y - 1) * level->tileDim;
        bounds.w = (bounds.w + 2) * level->tileDim;
        bounds.h = (bounds.h + 2) * level->tileDim;

        light = light_manager.lights[0];
        light->position = gfc_vector4d(
            0.5 * (bounds.w + bounds.x),
            0.5 * (bounds.h + bounds.y),
            z,
            1
        );

        width = bounds.w - bounds.x;
        height = bounds.h - bounds.y;
        radius = 0.5 * SDL_sqrtf(width * width + height * height);
        light->attenuation = 4 / (radius * radius + z * z);
        light->brightness = 5;
    }
    else {
        light = light_manager.lights[0];
        light->position = gfc_vector4d(
            player->position.x,
            player->position.y,
            z,
            1
        );
        light->angle = 0;
        range = level->lightRange * level->tileDim;
        light->attenuation = 4 / (range * range + z * z);
        light->brightness = .4 * level->lightRange;
    }
}
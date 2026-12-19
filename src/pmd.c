#include "simple_logger.h"

#include "gf2d_message_buffer.h"

#include "level.h"
#include "player.h"
#include "turn.h"
#include "main_menu.h"
#include "pmd.h"

extern void exitGame();

void pmd_start(GFC_TextLine* level)
{
    if (!level) exitGame();
    srand(SDL_GetTicks());
    level_load("levels/testlevel.json");
    player_spawn(gfc_vector3d(36, 28, 0), "Mudkip", 10);
    pokemon_spawn(gfc_vector3d(37, 28, 0), "Treecko", 0, 10);
    pokemon_spawn(gfc_vector3d(35, 28, 0), "Torchic (F)", 0, 10);
    pokemon_spawn(gfc_vector3d(36, 27, 0), "Pikachu (M)", 0, 10);
    pokemon_spawn(gfc_vector3d(37, 27, 0), "Skitty", 0, 10);
    pokemon_enemy_spawn_random();
    pokemon_enemy_spawn_random();
    pokemon_enemy_spawn_random();

    // consider adding a scroll bar? if so, increase ttl again
    window_message_buffer(10, 1000, GFC_COLOR_WHITE, FT_H6);
    message_buffer_set_latest_mode(1);
}

void pmd_cleanup()
{
    message_buffer_free_external();
    entity_reset_all();
    level_free(level_get_the());
    turn_reset();
    main_menu();
}
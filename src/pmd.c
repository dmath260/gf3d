#include "simple_logger.h"

#include "gfc_audio.h"

#include "gf2d_message_buffer.h"
#include "gf2d_windows_common.h"

#include "level.h"
#include "dungeon.h"
#include "player.h"
#include "turn.h"
#include "main_menu.h"
#include "pmd.h"

extern void exitGame();

static GeneratedDungeon currentDungeon = { 0 };
static GFC_TextLine currentDungeonFile = { 0 };
static Uint8 isProceduralDungeon = 0;
static Uint8 isShowingEndAlert = 0;
Mix_Music* victory, * defeat;

void pmd_start(const char* filename)
{
    victory = gfc_sound_load_music("sounds/victory.wav");
    defeat = gfc_sound_load_music("sounds/defeat.wav");
    const GFC_TextWord allies[DUNGEON_MAX_ALLIES] = {
        "Treecko",
        "Torchic (F)",
        "Pikachu (M)",
        "Skitty"
    };
    const Uint8 allyLevels[DUNGEON_MAX_ALLIES] = { 10, 10, 10, 10 };

    if (!filename) exitGame();

    gfc_line_cpy(currentDungeonFile, filename);
    currentDungeon = dungeon_load(filename, 0, 0);

    if (currentDungeon.level)
    {
        isProceduralDungeon = 1;
        level_set_the(currentDungeon.level);
        dungeon_spawn_entities(
            &currentDungeon,
            "Mudkip",
            10,
            allies,
            allyLevels,
            DUNGEON_MAX_ALLIES);
    }
    else
    {
        isProceduralDungeon = 0;
        srand(SDL_GetTicks());
        level_load(filename);
        player_spawn(gfc_vector3d(36, 28, 0), "Mudkip", 10);
        pokemon_spawn(gfc_vector3d(37, 28, 0), "Treecko", 0, 10);
        pokemon_spawn(gfc_vector3d(35, 28, 0), "Torchic (F)", 0, 10);
        pokemon_spawn(gfc_vector3d(36, 27, 0), "Pikachu (M)", 0, 10);
        pokemon_spawn(gfc_vector3d(37, 27, 0), "Skitty", 0, 10);
        pokemon_enemy_spawn_random();
        pokemon_enemy_spawn_random();
        pokemon_enemy_spawn_random();
    }

    window_message_buffer(10, 1000, GFC_COLOR_WHITE, FT_H6);
    message_buffer_set_latest_mode(1);
}

static void pmd_on_dungeon_clear_ok(void* data)
{
    isShowingEndAlert = 0;
    pmd_cleanup();
}

void pmd_defeat()
{
    Entity* player;
    GFC_TextLine buf;
    if (isShowingEndAlert) return;
    isShowingEndAlert = 1;

    Mix_HaltMusic();
    player = player_get_the();
    if (player)
    {
        gfc_line_sprintf(buf, "%s was defeated", player->name);
    }
    else
    {
        gfc_line_cpy(buf, "You were defeated");
    }
    window_alert("", buf, pmd_on_dungeon_clear_ok, NULL);
    if (defeat) Mix_PlayMusic(defeat, 0);
}

void pmd_next_floor()
{
    Entity* player;
    GFC_TextLine buf;

    if (!isProceduralDungeon)
    {
        message_new("There are no more floors here.");
        return;
    }

    if (dungeon_advance_floor(&currentDungeon, currentDungeonFile, 0))
    {
        gfc_line_sprintf(buf, "Proceeded to %iF", currentDungeon.floorIndex + 1);
        window_alert("", buf, NULL, NULL);
    }
    else
    {
        player = player_get_the();
        if (player)
        {
            gfc_line_sprintf(buf, "%s cleared the dungeon", player->name);
        }
        else
        {
            gfc_line_cpy(buf, "You cleared the dungeon");
        }
        isShowingEndAlert = 1;
        window_alert("", buf, pmd_on_dungeon_clear_ok, NULL);
        if (victory) Mix_PlayMusic(victory, 0);
    }
}

void pmd_cleanup()
{
    isShowingEndAlert = 0;
    Mix_HaltMusic();
    Mix_FreeMusic(victory);
    Mix_FreeMusic(defeat);
    message_buffer_free_external();
    dungeon_generated_free(&currentDungeon);
    isProceduralDungeon = 0;
    entity_reset_all();
    level_free(level_get_the());
    turn_reset();
    main_menu();
}

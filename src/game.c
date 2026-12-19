#include <SDL.h>            

#include "simple_json.h"
#include "simple_logger.h"

#include "gfc_input.h"
#include "gfc_config_def.h"
#include "gfc_vector.h"
#include "gfc_matrix.h"
#include "gfc_audio.h"
#include "gfc_string.h"
#include "gfc_actions.h"

#include "gf2d_sprite.h"
#include "gf2d_font.h"
#include "gf2d_draw.h"
#include "gf2d_actor.h"
#include "gf2d_mouse.h"
#include "gf2d_windows.h"
#include "gf2d_windows_common.h"
#include "gf2d_message_buffer.h"

#include "gf3d_vgraphics.h"
#include "gf3d_pipeline.h"
#include "gf3d_swapchain.h"
#include "gf3d_mesh.h"

#include "pmd.h"
#include "pmd_ui.h"
#include "player.h"
#include "main_menu.h"
#include "model.h"
#include "entity.h"
#include "level.h"
#include "draw_3d.h"
#include "turn.h"
#include "battle.h"
#include "light.h"

extern int __DEBUG;

static int _done = 0;
static Uint32 frame_delay = 16;
static float fps = 0;

void parse_arguments(int argc,char *argv[]);
void game_frame_delay();

void exitGame()
{
    _done = 1;
}


int main(int argc,char *argv[])
{
    //local variables
    Level* level;
    Entity* player;
    //initialization    
    parse_arguments(argc,argv);
    init_logger("gf3d.log",0);
    slog("gf3d begin");
    //gfc init
    gfc_input_init("config/input.cfg");
    gfc_config_def_init();
    gfc_action_init(1024);
    //gf3d init
    gf3d_vgraphics_init("config/setup.cfg");
    draw_3d_init();
    gf2d_draw_manager_init(1000);
    gf3d_armature_system_init(1000);
    gfc_sound_init_config("config/audio.cfg");
    gf2d_font_init("config/font.cfg");
    gf2d_actor_init(1000);
    gf2d_windows_init(128, "config/windows.cfg");
    gfc_config_def_load("defs/pokemon.json");
    gfc_config_def_load("defs/pokemonStats.json");
    gfc_config_def_load("defs/move.json");
    gfc_config_def_load("defs/type.json");
    gfc_config_def_load("defs/statChanges.json");
    entity_init(1000);
    turn_init(5, 20, 1000);
    battle_init();
    light_init();
    
    //game init
    slog_sync();
    gf2d_mouse_load("actors/mouse.actor");
    stat_list();
    move_list();
    main_menu();

    // main game loop    
    while(!_done)
    {
        gfc_input_update();
        gf2d_mouse_update();
        gf2d_font_update();
        gf2d_windows_update_all();

        // camera updates

        if (!gf2d_window_get_by_name("menus/alert_menu.json"))
        {
            // thinks
            entity_system_think();

            // entity updates
            entity_system_update();
        }

        light_update();

        // start draw
        gf3d_vgraphics_render_start();
        player = player_get_the();
        
        // 3D draws
        level = level_get_the();
        if (level) level_draw(level);
        entity_system_draw();

        // 2D draws
        pmd_ui_draw();
        gf2d_windows_draw_all();
        gf2d_mouse_draw();

        gf3d_vgraphics_render_end();
        if (!main_menu_is_open() && !_done)
        {
            if (gfc_input_command_pressed("exit"))
            {
                pmd_cleanup();
            }
            else if (!player)
            {
                pmd_defeat();
            }
        }

        game_frame_delay();
    }    
    vkDeviceWaitIdle(gf3d_vgraphics_get_default_logical_device());    
    //cleanup
    slog("gf3d program end");
    exit(0);
    slog_sync();
    return 0;
}

void parse_arguments(int argc,char *argv[])
{
    int a;

    for (a = 1; a < argc;a++)
    {
        if (strcmp(argv[a],"--debug") == 0)
        {
            __DEBUG = 1;
        }
    }    
}

void game_frame_delay()
{
    Uint32 diff;
    static Uint32 now;
    static Uint32 then;
    then = now;
    slog_sync();// make sure logs get written when we have time to write it
    now = SDL_GetTicks();
    diff = (now - then);
    if (diff < frame_delay)
    {
        SDL_Delay(frame_delay - diff);
    }
    fps = 1000.0/MAX(SDL_GetTicks() - then,0.001);
        //slog("fps: %f",fps);
}
/*eol@eof*/

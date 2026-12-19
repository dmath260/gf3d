#include <stdio.h>

#include "simple_logger.h"

#include "gfc_types.h"
#include "gfc_audio.h"

#include "gf2d_windows_common.h"
#include "gf2d_elements.h"
#include "gf2d_element_label.h"
#include "gf2d_draw.h"
#include "gf2d_mouse.h"

#include "main_menu.h"
#include "dungeon_editor.h"
#include "pmd.h"

extern void exitGame();
Window* MainMenu = NULL;

typedef struct
{
    Sprite *background;
    GFC_TextLine filename;
    Window *win;
    Mix_Music *music;
}MainMenuData;

void main_menu_close()
{
    MainMenuData* data;
    if (!MainMenu || !MainMenu->data)
    {
        MainMenu = NULL;
        return;
    }
    data = MainMenu->data;
    Mix_HaltMusic();
    Mix_FreeMusic(data->music);
    MainMenu = NULL;
}

void onFileLoadCancel(void *Data)
{
    MainMenuData* data;
    if (!Data)return;
    data = Data;
    gfc_line_cpy(data->filename,"saves/");
    return;
}

void onFileLoadOk(void *Data)
{
    MainMenuData* data;
    if (!Data)return;
    data = Data;

    main_menu_close();
    gf2d_window_free(data->win);
    return;
}


void main_menu_start_new_game()
{
    pmd_start("levels/randomdungeon1.json");
}

Uint8 main_menu_is_open()
{
    if (!MainMenu) return 0;
    return 1;
}

int main_menu_free(Window *win)
{
    MainMenuData *data;
    if (!win)return 0;
    if (!win->data)return 0;
    data = win->data;
    gf2d_sprite_free(data->background);
    free(data);

    return 0;
}

int main_menu_draw(Window *win)
{
    MainMenuData *data;
    if (!win)return 0;
    if (!win->data)return 0;
    data = win->data;
    gf2d_sprite_draw_image(data->background,gfc_vector2d(0,0));
    return 0;
}

int main_menu_update(Window* win, GFC_List* updateList)
{
    int i, count;
    Element* e;
    MainMenuData* data;
    if (!win)return 0;
    if (!updateList)return 0;
    if (dungeon_editor_is_open())return 0;
    data = (MainMenuData*)win->data;
    if (!data)return 0;

    count = gfc_list_get_count(updateList);
    for (i = 0; i < count; i++)
    {
        e = gfc_list_get_nth(updateList, i);
        if (!e)continue;
        switch (e->index)
        {
        case 51:
            main_menu_close();
            gf2d_window_free(win);
            main_menu_start_new_game();
            return 1;
        case 61:
            dungeon_editor_open();
            return 1;
        case 71:
            window_text_entry("Enter Save Game to Load", data->filename, win->data, GFCLINELEN, 1, 0, onFileLoadOk, onFileLoadCancel);
            return 1;
        case 81:
            main_menu_close();
            gf2d_window_free(win);
            exitGame();
            return 1;
        }
    }
    return 0;
}

Window *main_menu()
{
    Window *win;
    MainMenuData* data;
    Mix_Music* music;
    if (MainMenu) return NULL;
    win = gf2d_window_load("menus/main_menu.json");
    if (!win)
    {
        slog("failed to open main menu");
        return NULL;
    }
    win->update = main_menu_update;
    win->free_data = main_menu_free;
    win->draw = main_menu_draw;
    data = (MainMenuData*)gfc_allocate_array(sizeof(MainMenuData),1);
    data->background = gf2d_sprite_load_image("images/title.png");
    gfc_line_cpy(data->filename,"saves/");
    win->data = data;
    data->win = win;
    music = gfc_sound_load_music("sounds/music/menu.ogg");
    if (music) Mix_PlayMusic(music, -1);
    MainMenu = win;
    return win;
}

/*eol@eof*/
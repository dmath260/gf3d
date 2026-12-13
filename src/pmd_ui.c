#include "simple_logger.h"

#include "gfc_input.h"

#include "gf2d_font.h"
#include "gf2d_sprite.h"
#include "gf2d_windows_common.h"
#include "gf2d_element_label.h"

#include "pmd_ui.h"
#include "player.h"
#include "battle.h"

Window* MoveList = NULL;

typedef struct
{
    Sprite* textBG;
    GFC_Color textBGColor;
    char arrows[4];
}MoveListData;

int move_list_draw(Window* win)
{
    Entity* player;
    player = player_get_the();

    // only draw the window if the player has moves and is holding the show moves command
    if (!win || !win->data) return 1;
    if (!player || !player->moves[0]) return 1;
    if (!gfc_input_command_down("show_moves")) return 1;
    return 0;
}

int move_list_update(Window* win, GFC_List* updateList)
{
    GFC_TextLine text;
    Uint8 i;
    MoveListData* data;
    Entity* player;

    player = player_get_the();
    if (!win || !win->data || !updateList || !player) return 0;
    data = win->data;
    snprintf(
        text,
        sizeof(GFC_TextLine),
        "%s's Moves",
        player->name
    );
    gf2d_element_label_set_text(gf2d_window_get_element_by_id(win, 1), text);
    gf2d_element_set_color(
        gf2d_window_get_element_by_id(win, 1),
        battle_type_to_color(player->type1)
    );
    for (i = 0; i < 4; i++)
    {
        snprintf(
            text,
            sizeof(GFC_TextLine),
            "%c %s %i/%i PP",
            data->arrows[i],
            player->moves[i]->name,
            player->currentPP[i],
            player->moves[i]->maxPP
        );
        gf2d_element_label_set_text(gf2d_window_get_element_by_id(win, 51 + 10 * i), text);
        gf2d_element_set_color(
            gf2d_window_get_element_by_id(win, 51 + 10 * i),
            battle_type_to_color(player->moves[i]->type)
        );
    }
}

int move_list_free(Window* win)
{
    if (!win) return 0;
    MoveList = NULL;
}

Window* move_list()
{
    Window* win;
    MoveListData* data;
    if (MoveList) return NULL;
    win = gf2d_window_load("menus/move_list.json");
    if (!win)
    {
        slog("failed to main menu");
        return NULL;
    }
    win->update = move_list_update;
    win->free_data = move_list_free;
    win->draw = move_list_draw;
    data = (MoveListData*)gfc_allocate_array(sizeof(MoveListData), 1);
    data->textBG = gf2d_sprite_load("images/text_bg.png", 200, 160, 1);
    data->textBGColor = gfc_color8(0, 0, 64, 255);
    data->arrows[0] = '^';
    data->arrows[1] = '>';
    data->arrows[2] = 'v';
    data->arrows[3] = '<';
    win->data = data;
    MoveList = win;
    return win;
}

void pmd_ui_draw()
{
    GFC_TextLine text;
    GFC_Color textHPColor;
    Entity* player;
    Uint8 i;

    player = player_get_the();
    if (!player) return;

    snprintf(text, sizeof(GFC_TextLine), "%i/%i HP", player->hp, player->maxHP);
    if ((float)(player->hp) / player->maxHP <= 0.25) textHPColor = GFC_COLOR_RED;
    else if ((float)(player->hp) / player->maxHP <= 0.5) textHPColor = GFC_COLOR_YELLOW;
    else textHPColor = GFC_COLOR_DARKGREEN;
    gf2d_font_draw_line_tag(text, FT_H1, textHPColor, gfc_vector2d(10, 10));
}
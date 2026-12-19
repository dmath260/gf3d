#include "simple_logger.h"
#include "simple_json.h"

#include "gfc_types.h"
#include "gfc_string.h"
#include "gfc_config_def.h"

#include "gf2d_windows.h"
#include "gf2d_windows_common.h"
#include "gf2d_elements.h"
#include "gf2d_element_label.h"

#include "dungeon_editor.h"

#define EDITOR_DUNGEON_PATH "levels/randomdungeon1.json"
#define LAYOUT_TYPE_COUNT   12

typedef struct
{
    Window* win;
    SJson* rootJson;
    SJson* dungeonObj;
    SJson* floorsArray;
    int floorIndex;
    int enemyIndex;
    GFC_TextLine inputBuffer;
} DungeonEditorData;

static Window* sEditorWindow = NULL;

static void dungeon_editor_set_json_key(
    SJson* obj,
    const char* key,
    SJson* value)
{
    if (!obj || !key || !value) return;
    sj_object_delete_key(obj, key);
    sj_object_insert(obj, key, value);
}

static const char* dungeon_editor_layout_name(int layout)
{
    switch (layout)
    {
        case 0:
            return "0 Medium-Large";
        case 1:
            return "1 Small";
        case 2:
            return "2 One Room";
        case 3:
            return "3 Outer Ring";
        case 4:
            return "4 Crossroads";
        case 5:
            return "5 Two Rooms";
        case 6:
            return "6 Line";
        case 7:
            return "7 Cross";
        case 8:
            return "8 Small-Medium";
        case 9:
            return "9 Beetle";
        case 10:
            return "10 Outer Rooms";
        case 11:
            return "11 Medium";
        default:
            return "Unknown";
    }
}

static void dungeon_editor_set_label(
    Window* win,
    int elementId,
    const char* text)
{
    Element* label;

    if (!win || !text) return;

    label = gf2d_window_get_element_by_id(win, elementId);
    if (label)
    {
        gf2d_element_label_set_text(label, text);
    }
}

static SJson* dungeon_editor_current_floor(DungeonEditorData* data)
{
    int count;

    if (!data || !data->floorsArray) return NULL;

    count = sj_array_count(data->floorsArray);
    if (count <= 0) return NULL;

    if (data->floorIndex < 0) data->floorIndex = 0;
    if (data->floorIndex >= count) data->floorIndex = count - 1;

    return sj_array_get_nth(data->floorsArray, data->floorIndex);
}

static SJson* dungeon_editor_make_default_floor(void)
{
    SJson* floorObj;
    SJson* enemies;
    SJson* entry;

    floorObj = sj_object_new();
    if (!floorObj) return NULL;

    dungeon_editor_set_json_key(floorObj, "layout", sj_new_int(0));
    dungeon_editor_set_json_key(floorObj, "floorConnectivity", sj_new_int(15));
    dungeon_editor_set_json_key(floorObj, "extraHallwayDensity", sj_new_int(5));
    dungeon_editor_set_json_key(floorObj, "roomDensity", sj_new_int(6));
    dungeon_editor_set_json_key(floorObj, "allowDeadEnds", sj_new_bool(0));
    dungeon_editor_set_json_key(floorObj, "darkness", sj_new_int(6));
    dungeon_editor_set_json_key(floorObj, "initialEnemyDensity", sj_new_int(8));
    dungeon_editor_set_json_key(floorObj, "trapDensity", sj_new_int(12));
    dungeon_editor_set_json_key(floorObj, "seed", sj_new_uint32(0));

    enemies = sj_array_new();
    entry = sj_object_new();
    dungeon_editor_set_json_key(entry, "name", sj_new_str("Turtwig"));
    dungeon_editor_set_json_key(entry, "level", sj_new_int(10));
    sj_array_append(enemies, entry);

    dungeon_editor_set_json_key(floorObj, "enemies", enemies);
    return floorObj;
}

static void dungeon_editor_refresh(Window* win)
{
    DungeonEditorData* data;
    SJson* floorObj;
    SJson* enemies;
    SJson* enemyEntry;
    GFC_TextLine textBuf;
    const char* enemyName;
    int floorCount;
    int enemyCount;
    int layout;
    int conn;
    int extraHall;
    int roomDens;
    short int deadEnds;
    int darkness;
    int enemyDens;
    int trapDens;
    Uint32 seed;
    int enemyLv;

    if (!win || !win->data) return;

    data = (DungeonEditorData*)win->data;
    floorObj = dungeon_editor_current_floor(data);
    if (!floorObj) return;

    floorCount = sj_array_count(data->floorsArray);
    gfc_line_sprintf(
        textBuf,
        "Floor %i / %i",
        data->floorIndex + 1,
        floorCount);
    dungeon_editor_set_label(win, 2, textBuf);

    layout = 0;
    conn = 15;
    extraHall = 5;
    roomDens = 6;
    deadEnds = 0;
    darkness = 6;
    enemyDens = 8;
    trapDens = 12;
    seed = 0;

    sj_object_get_int(floorObj, "layout", &layout);
    sj_object_get_int(floorObj, "floorConnectivity", &conn);
    sj_object_get_int(floorObj, "extraHallwayDensity", &extraHall);
    sj_object_get_int(floorObj, "roomDensity", &roomDens);
    sj_object_get_bool(floorObj, "allowDeadEnds", &deadEnds);
    sj_object_get_int(floorObj, "darkness", &darkness);
    sj_object_get_int(floorObj, "initialEnemyDensity", &enemyDens);
    sj_object_get_int(floorObj, "trapDensity", &trapDens);
    sj_object_get_uint32(floorObj, "seed", &seed);

    gfc_line_sprintf(
        textBuf,
        "Layout: %s",
        dungeon_editor_layout_name(layout));
    dungeon_editor_set_label(win, 100, textBuf);

    gfc_line_sprintf(textBuf, "Floor Connectivity: %i", conn);
    dungeon_editor_set_label(win, 110, textBuf);

    gfc_line_sprintf(textBuf, "Extra Hallway Density: %i", extraHall);
    dungeon_editor_set_label(win, 120, textBuf);

    gfc_line_sprintf(textBuf, "Room Density: %i", roomDens);
    dungeon_editor_set_label(win, 130, textBuf);

    if (deadEnds)
    {
        gfc_line_cpy(textBuf, "Allow Dead Ends: True");
    }
    else
    {
        gfc_line_cpy(textBuf, "Allow Dead Ends: False");
    }
    dungeon_editor_set_label(win, 140, textBuf);

    gfc_line_sprintf(textBuf, "Darkness: %i", darkness);
    dungeon_editor_set_label(win, 150, textBuf);

    gfc_line_sprintf(textBuf, "Enemy Density: %i", enemyDens);
    dungeon_editor_set_label(win, 160, textBuf);

    gfc_line_sprintf(textBuf, "Trap Density: %i", trapDens);
    dungeon_editor_set_label(win, 170, textBuf);

    if (seed == 0)
    {
        gfc_line_cpy(textBuf, "Seed: 0 (Random)");
    }
    else
    {
        gfc_line_sprintf(textBuf, "Seed: %u", seed);
    }
    dungeon_editor_set_label(win, 180, textBuf);

    enemies = sj_object_get_value(floorObj, "enemies");
    enemyCount = sj_array_count(enemies);
    if (enemyCount <= 0)
    {
        data->enemyIndex = 0;
        dungeon_editor_set_label(win, 200, "Enemies: None");
        return;
    }

    if (data->enemyIndex < 0) data->enemyIndex = 0;
    if (data->enemyIndex >= enemyCount) data->enemyIndex = enemyCount - 1;

    enemyEntry = sj_array_get_nth(enemies, data->enemyIndex);
    enemyName = sj_object_get_string(enemyEntry, "name");
    if (!enemyName) enemyName = "Unknown";
    enemyLv = 10;
    sj_object_get_int(enemyEntry, "level", &enemyLv);

    gfc_line_sprintf(
        textBuf,
        "Enemy [%i / %i]: %s (Lv. %i)",
        data->enemyIndex + 1,
        enemyCount,
        enemyName,
        enemyLv);
    dungeon_editor_set_label(win, 200, textBuf);
}

static void dungeon_editor_adjust_int(
    SJson* floorObj,
    const char* key,
    int delta,
    int minVal,
    int maxVal,
    int defaultVal)
{
    int value;

    if (!floorObj || !key) return;

    value = defaultVal;
    sj_object_get_int(floorObj, key, &value);
    value += delta;

    if (value < minVal) value = minVal;
    if (value > maxVal) value = maxVal;

    dungeon_editor_set_json_key(floorObj, key, sj_new_int(value));
}

static void dungeon_editor_insert_floor(DungeonEditorData* data, int offset)
{
    SJson* newArray;
    SJson* templateFloor;
    SJson* insertedFloor;
    int count;
    int insertAt;
    int i;

    if (!data || !data->dungeonObj || !data->floorsArray) return;

    count = sj_array_count(data->floorsArray);
    insertAt = data->floorIndex + offset;
    if (insertAt < 0) insertAt = 0;
    if (insertAt > count) insertAt = count;

    templateFloor = dungeon_editor_current_floor(data);
    if (templateFloor)
    {
        insertedFloor = sj_copy(templateFloor);
    }
    else
    {
        insertedFloor = dungeon_editor_make_default_floor();
    }
    if (!insertedFloor) return;

    newArray = sj_array_new();
    for (i = 0; i < count; i++)
    {
        if (i == insertAt)
        {
            sj_array_append(newArray, insertedFloor);
        }
        sj_array_append(
            newArray,
            sj_copy(sj_array_get_nth(data->floorsArray, i)));
    }
    if (insertAt >= count)
    {
        sj_array_append(newArray, insertedFloor);
    }

    dungeon_editor_set_json_key(data->dungeonObj, "floors", newArray);
    data->floorsArray = newArray;
    data->floorIndex = insertAt;
    data->enemyIndex = 0;
}

static void dungeon_editor_swap_floors(
    DungeonEditorData* data,
    int indexA,
    int indexB)
{
    SJson* newArray;
    SJson* item;
    int count;
    int i;

    if (!data || !data->dungeonObj || !data->floorsArray) return;

    count = sj_array_count(data->floorsArray);
    if (indexA < 0 || indexA >= count || indexB < 0 || indexB >= count)
    {
        return;
    }

    newArray = sj_array_new();
    for (i = 0; i < count; i++)
    {
        if (i == indexA)
        {
            item = sj_array_get_nth(data->floorsArray, indexB);
        }
        else if (i == indexB)
        {
            item = sj_array_get_nth(data->floorsArray, indexA);
        }
        else
        {
            item = sj_array_get_nth(data->floorsArray, i);
        }
        sj_array_append(newArray, sj_copy(item));
    }

    dungeon_editor_set_json_key(data->dungeonObj, "floors", newArray);
    data->floorsArray = newArray;
    data->floorIndex = indexB;
}

static void dungeon_editor_delete_floor(DungeonEditorData* data)
{
    int count;

    if (!data || !data->floorsArray) return;

    count = sj_array_count(data->floorsArray);
    if (count <= 1)
    {
        window_alert("", "A dungeon must have at least 1 floor.", NULL, NULL);
        return;
    }

    sj_array_delete_nth(data->floorsArray, data->floorIndex);
    count = sj_array_count(data->floorsArray);
    if (data->floorIndex >= count)
    {
        data->floorIndex = count - 1;
    }
    data->enemyIndex = 0;
}

static void dungeon_editor_on_seed_ok(void* callbackData)
{
    DungeonEditorData* data;
    SJson* floorObj;
    unsigned long parsed;

    data = (DungeonEditorData*)callbackData;
    if (!data) return;

    floorObj = dungeon_editor_current_floor(data);
    if (!floorObj) return;

    parsed = strtoul(data->inputBuffer, NULL, 10);
    dungeon_editor_set_json_key(floorObj, "seed", sj_new_uint32((Uint32)parsed));
    dungeon_editor_refresh(data->win);
}

static void dungeon_editor_on_species_ok(void* callbackData)
{
    DungeonEditorData* data;
    SJson* floorObj;
    SJson* enemies;
    SJson* enemyEntry;

    data = (DungeonEditorData*)callbackData;
    if (!data || !data->inputBuffer[0]) return;

    if (!gfc_config_def_get_by_name("pokemon", data->inputBuffer))
    {
        window_alert("", "Unknown Pokémon species name.", NULL, NULL);
        return;
    }

    floorObj = dungeon_editor_current_floor(data);
    if (!floorObj) return;

    enemies = sj_object_get_value(floorObj, "enemies");
    enemyEntry = sj_array_get_nth(enemies, data->enemyIndex);
    if (!enemyEntry) return;

    dungeon_editor_set_json_key(
        enemyEntry,
        "name",
        sj_new_str(data->inputBuffer));
    dungeon_editor_refresh(data->win);
}

static int dungeon_editor_free(Window* win)
{
    DungeonEditorData* data;

    if (!win || !win->data) return 0;

    data = (DungeonEditorData*)win->data;
    if (data->rootJson)
    {
        sj_free(data->rootJson);
    }
    free(data);
    win->data = NULL;
    sEditorWindow = NULL;
    return 0;
}

static int dungeon_editor_update(Window* win, GFC_List* updateList)
{
    DungeonEditorData* data;
    SJson* floorObj;
    SJson* enemies;
    SJson* enemyEntry;
    Element* elem;
    const char* nameStr;
    int count;
    int floorCount;
    int enemyCount;
    int value;
    short int bool;
    Uint32 seed;
    int i;

    if (!win || !win->data || !updateList) return 0;

    data = (DungeonEditorData*)win->data;
    floorObj = dungeon_editor_current_floor(data);
    if (!floorObj) return 0;

    count = gfc_list_get_count(updateList);
    for (i = 0; i < count; i++)
    {
        elem = (Element*)gfc_list_get_nth(updateList, i);
        if (!elem) continue;

        floorCount = sj_array_count(data->floorsArray);
        switch (elem->index)
        {
        case 10:
            if (floorCount > 0)
            {
                data->floorIndex =
                    (data->floorIndex - 1 + floorCount) % floorCount;
                data->enemyIndex = 0;
                dungeon_editor_refresh(win);
            }
            return 1;
        case 11:
            if (floorCount > 0)
            {
                data->floorIndex = (data->floorIndex + 1) % floorCount;
                data->enemyIndex = 0;
                dungeon_editor_refresh(win);
            }
            return 1;
        case 12:
            if (data->floorIndex > 0)
            {
                dungeon_editor_swap_floors(
                    data,
                    data->floorIndex,
                    data->floorIndex - 1);
                dungeon_editor_refresh(win);
            }
            return 1;
        case 13:
            if (data->floorIndex + 1 < floorCount)
            {
                dungeon_editor_swap_floors(
                    data,
                    data->floorIndex,
                    data->floorIndex + 1);
                dungeon_editor_refresh(win);
            }
            return 1;
        case 14:
            dungeon_editor_insert_floor(data, 0);
            dungeon_editor_refresh(win);
            return 1;
        case 15:
            dungeon_editor_insert_floor(data, 1);
            dungeon_editor_refresh(win);
            return 1;
        case 16:
            dungeon_editor_delete_floor(data);
            dungeon_editor_refresh(win);
            return 1;
        case 105:
            value = 0;
            sj_object_get_int(floorObj, "layout", &value);
            value = (value - 1 + LAYOUT_TYPE_COUNT) % LAYOUT_TYPE_COUNT;
            dungeon_editor_set_json_key(floorObj, "layout", sj_new_int(value));
            dungeon_editor_refresh(win);
            return 1;
        case 106:
            value = 0;
            sj_object_get_int(floorObj, "layout", &value);
            value = (value + 1) % LAYOUT_TYPE_COUNT;
            dungeon_editor_set_json_key(floorObj, "layout", sj_new_int(value));
            dungeon_editor_refresh(win);
            return 1;
        case 115:
            dungeon_editor_adjust_int(
                floorObj,
                "floorConnectivity",
                -1,
                1,
                50,
                15);
            dungeon_editor_refresh(win);
            return 1;
        case 116:
            dungeon_editor_adjust_int(
                floorObj,
                "floorConnectivity",
                1,
                1,
                50,
                15);
            dungeon_editor_refresh(win);
            return 1;
        case 125:
            dungeon_editor_adjust_int(
                floorObj,
                "extraHallwayDensity",
                -1,
                0,
                30,
                5);
            dungeon_editor_refresh(win);
            return 1;
        case 126:
            dungeon_editor_adjust_int(
                floorObj,
                "extraHallwayDensity",
                1,
                0,
                30,
                5);
            dungeon_editor_refresh(win);
            return 1;
        case 135:
            dungeon_editor_adjust_int(
                floorObj,
                "roomDensity",
                -1,
                -20,
                32,
                6);
            dungeon_editor_refresh(win);
            return 1;
        case 136:
            dungeon_editor_adjust_int(
                floorObj,
                "roomDensity",
                1,
                -20,
                32,
                6);
            dungeon_editor_refresh(win);
            return 1;
        case 145:
            bool = 0;
            sj_object_get_bool(floorObj, "allowDeadEnds", &bool);
            if (bool)
            {
                dungeon_editor_set_json_key(floorObj, "allowDeadEnds", sj_new_bool(0));
            }
            else
            {
                dungeon_editor_set_json_key(floorObj, "allowDeadEnds", sj_new_bool(1));
            }
            dungeon_editor_refresh(win);
            return 1;
        case 155:
            dungeon_editor_adjust_int(floorObj, "darkness", -1, 1, 20, 6);
            dungeon_editor_refresh(win);
            return 1;
        case 156:
            dungeon_editor_adjust_int(floorObj, "darkness", 1, 1, 20, 6);
            dungeon_editor_refresh(win);
            return 1;
        case 165:
            dungeon_editor_adjust_int(
                floorObj,
                "initialEnemyDensity",
                -1,
                0,
                30,
                8);
            dungeon_editor_refresh(win);
            return 1;
        case 166:
            dungeon_editor_adjust_int(
                floorObj,
                "initialEnemyDensity",
                1,
                0,
                30,
                8);
            dungeon_editor_refresh(win);
            return 1;
        case 175:
            dungeon_editor_adjust_int(
                floorObj,
                "trapDensity",
                -1,
                0,
                56,
                12);
            dungeon_editor_refresh(win);
            return 1;
        case 176:
            dungeon_editor_adjust_int(
                floorObj,
                "trapDensity",
                1,
                0,
                56,
                12);
            dungeon_editor_refresh(win);
            return 1;
        case 185:
            seed = 0;
            sj_object_get_uint32(floorObj, "seed", &seed);
            gfc_line_sprintf(data->inputBuffer, "%u", seed);
            window_text_entry(
                "Enter Seed (0 for Random):",
                data->inputBuffer,
                data,
                GFCLINELEN,
                1,
                0,
                dungeon_editor_on_seed_ok,
                NULL);
            return 1;
        case 201:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyCount = sj_array_count(enemies);
            if (enemyCount > 0)
            {
                data->enemyIndex =
                    (data->enemyIndex - 1 + enemyCount) % enemyCount;
                dungeon_editor_refresh(win);
            }
            return 1;
        case 202:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyCount = sj_array_count(enemies);
            if (enemyCount > 0)
            {
                data->enemyIndex = (data->enemyIndex + 1) % enemyCount;
                dungeon_editor_refresh(win);
            }
            return 1;
        case 203:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyEntry = sj_array_get_nth(enemies, data->enemyIndex);
            if (enemyEntry)
            {
                dungeon_editor_adjust_int(enemyEntry, "level", -1, 1, 100, 10);
                dungeon_editor_refresh(win);
            }
            return 1;
        case 204:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyEntry = sj_array_get_nth(enemies, data->enemyIndex);
            if (enemyEntry)
            {
                dungeon_editor_adjust_int(enemyEntry, "level", 1, 1, 100, 10);
                dungeon_editor_refresh(win);
            }
            return 1;
        case 205:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyEntry = sj_array_get_nth(enemies, data->enemyIndex);
            if (enemyEntry)
            {
                nameStr = sj_object_get_string(enemyEntry, "name");
                if (nameStr)
                {
                    gfc_line_cpy(data->inputBuffer, nameStr);
                }
                else
                {
                    data->inputBuffer[0] = '\0';
                }
                window_text_entry(
                    "Enter Pokemon Species:",
                    data->inputBuffer,
                    data,
                    GFCLINELEN,
                    1,
                    0,
                    dungeon_editor_on_species_ok,
                    NULL);
            }
            return 1;
        case 206:
            enemies = sj_object_get_value(floorObj, "enemies");
            if (!enemies)
            {
                enemies = sj_array_new();
                dungeon_editor_set_json_key(floorObj, "enemies", enemies);
            }
            enemyEntry = sj_object_new();
            dungeon_editor_set_json_key(enemyEntry, "name", sj_new_str("Turtwig"));
            dungeon_editor_set_json_key(enemyEntry, "level", sj_new_int(10));
            sj_array_append(enemies, enemyEntry);
            data->enemyIndex = sj_array_count(enemies) - 1;
            dungeon_editor_refresh(win);
            return 1;
        case 207:
            enemies = sj_object_get_value(floorObj, "enemies");
            enemyCount = sj_array_count(enemies);
            if (enemyCount > 1)
            {
                sj_array_delete_nth(enemies, data->enemyIndex);
                enemyCount = sj_array_count(enemies);
                if (data->enemyIndex >= enemyCount)
                {
                    data->enemyIndex = enemyCount - 1;
                }
                dungeon_editor_refresh(win);
            }
            else
            {
                window_alert(
                    "",
                    "A floor must have at least 1 enemy.",
                    NULL,
                    NULL);
            }
            return 1;
        case 300:
            sj_save(data->rootJson, EDITOR_DUNGEON_PATH);
            window_alert("", "Saved randomdungeon1.json", NULL, NULL);
            return 1;
        case 301:
            dungeon_editor_close();
            return 1;
        default:
            break;
        }
    }
    return 1;
}

Window* dungeon_editor_open(void)
{
    Window* win;
    DungeonEditorData* data;
    SJson* root;
    SJson* dungeonObj;
    SJson* floors;

    if (sEditorWindow) return sEditorWindow;

    root = sj_load(EDITOR_DUNGEON_PATH);
    if (!root)
    {
        slog("Failed to load %s for editor", EDITOR_DUNGEON_PATH);
        return NULL;
    }

    dungeonObj = sj_object_get_value(root, "dungeon");
    floors = sj_object_get_value(dungeonObj, "floors");
    if (!dungeonObj || !sj_is_array(floors) || sj_array_count(floors) <= 0)
    {
        sj_free(root);
        slog("Invalid dungeon JSON structure in %s", EDITOR_DUNGEON_PATH);
        return NULL;
    }

    win = gf2d_window_load("menus/dungeon_editor.json");
    if (!win)
    {
        sj_free(root);
        slog("Failed to load menus/dungeon_editor.json");
        return NULL;
    }

    data = (DungeonEditorData*)gfc_allocate_array(
        sizeof(DungeonEditorData),
        1);
    if (!data)
    {
        sj_free(root);
        gf2d_window_free(win);
        return NULL;
    }

    data->win = win;
    data->rootJson = root;
    data->dungeonObj = dungeonObj;
    data->floorsArray = floors;
    data->floorIndex = 0;
    data->enemyIndex = 0;

    win->data = data;
    win->update = dungeon_editor_update;
    win->free_data = dungeon_editor_free;
    sEditorWindow = win;

    dungeon_editor_refresh(win);
    gf2d_window_bring_to_front(win);
    return win;
}

void dungeon_editor_close(void)
{
    if (!sEditorWindow) return;
    gf2d_window_free(sEditorWindow);
    sEditorWindow = NULL;
}

Uint8 dungeon_editor_is_open(void)
{
    if (sEditorWindow) return 1;
    return 0;
}
#include "simple_logger.h"
#include "simple_json.h"

#include "gfc_vector.h"
#include "gfc_string.h"
#include "gfc_types.h"
#include "gfc_input.h"

#include "dungeon.h"
#include "player.h"
#include "turn.h"

#define GRID_MAX        15
#define TILE_WALL       0
#define TILE_HALLWAY    1
#define TILE_ROOM_START 2

// Code largely based on Spike Chunsoft's Pokémon Mystery Dungeon series (specifically Red Rescue Team)

enum
{
    DIR_RIGHT = 0,
    DIR_UP = 1,
    DIR_LEFT = 2,
    DIR_DOWN = 3
};

typedef struct
{
    int startX;
    int startY;
    int endX;
    int endY;
    Uint8 isInvalid;
    Uint8 isRoom;
    Uint8 isConnected;
    Uint8 hasBeenMerged;
    Uint8 isMerged;
    Uint8 connTop;
    Uint8 connBottom;
    Uint8 connLeft;
    Uint8 connRight;
    Uint8 workTop;
    Uint8 workBottom;
    Uint8 workLeft;
    Uint8 workRight;
} GridCell;

static void dungeon_parse_floor_enemies(
    SJson* floorObj,
    DungeonGenParams* params)
{
    SJson* rows;
    SJson* ent;
    const char* str;
    int enemyCount;
    int i;
    Uint8 lv;

    if (!floorObj || !params) return;

    rows = sj_object_get_value(floorObj, "enemies");
    enemyCount = sj_array_count(rows);
    if (enemyCount <= 0) return;

    params->enemyList = gfc_allocate_array(
        sizeof(GFC_TextWord),
        enemyCount);
    params->enemyLevels = gfc_allocate_array(
        sizeof(Uint8),
        enemyCount);
    if (!params->enemyList || !params->enemyLevels)
    {
        dungeon_params_free(params);
        return;
    }

    params->enemyCount = (Uint8)enemyCount;
    for (i = 0; i < enemyCount; i++)
    {
        ent = sj_array_get_nth(rows, i);
        if (!ent) continue;

        str = sj_object_get_string(ent, "name");
        if (str)
        {
            gfc_word_cpy(params->enemyList[i], str);
            lv = 10;
            sj_object_get_uint8(ent, "level", &lv);
            if (lv < 1 || lv > 100)
            {
                lv = 10;
            }
            params->enemyLevels[i] = lv;
        }
    }
}

static void dungeon_parse_floor_json(
    SJson* data,
    SJson* floorObj,
    DungeonGenParams* params,
    Uint32 seedOverride)
{
    const char* str;
    int layoutVal;

    layoutVal = 0;
    str = sj_object_get_string(data, "sky");
    if (str) gfc_line_cpy(params->skyFile, str);

    str = sj_object_get_string(data, "tile");
    if (str) gfc_line_cpy(params->tileFile, str);

    str = sj_object_get_string(data, "wall");
    if (str) gfc_line_cpy(params->wallFile, str);

    str = sj_object_get_string(data, "music");
    if (str) gfc_line_cpy(params->musicFile, str);

    sj_object_get_int(floorObj, "layout", &layoutVal);
    params->layout = (FloorLayout)layoutVal;

    sj_object_get_int(
        floorObj,
        "floorConnectivity",
        &params->floorConnectivity);
    sj_object_get_int(
        floorObj,
        "extraHallwayDensity",
        &params->extraHallwayDensity);
    sj_object_get_int(
        floorObj,
        "roomDensity",
        &params->roomDensity);
    sj_object_get_bool(
        floorObj,
        "allowDeadEnds",
        &params->allowDeadEnds);

    params->darkness = 6;
    sj_object_get_uint8(floorObj, "darkness", &params->darkness);
    if (params->darkness == 0)
    {
        params->darkness = 6;
    }

    sj_object_get_int(
        floorObj,
        "initialEnemyDensity",
        &params->initialEnemyDensity);
    sj_object_get_int(
        floorObj,
        "trapDensity",
        &params->trapDensity);
    sj_object_get_uint32(
        floorObj,
        "seed",
        &params->seed);

    if (seedOverride != 0)
    {
        params->seed = seedOverride;
    }

    dungeon_parse_floor_enemies(floorObj, params);
}

GeneratedDungeon dungeon_load(
    const char* filename,
    int floorIndex,
    Uint32 seedOverride)
{
    GeneratedDungeon out;
    DungeonGenParams params;
    SJson* json;
    SJson* data;
    SJson* floors;
    SJson* floorObj;
    int floorCount;

    out = (GeneratedDungeon){ 0 };
    params = (DungeonGenParams){ 0 };
    out.playerSpawn = gfc_vector2d(-1.0f, -1.0f);
    out.stairsSpawn = gfc_vector2d(-1.0f, -1.0f);

    json = sj_load(filename);
    if (!json)
    {
        slog("Failed to open dungeon file %s", filename);
        return out;
    }

    data = sj_object_get_value(json, "dungeon");
    if (!data)
    {
        sj_free(json);
        slog("File %s does not contain dungeon data", filename);
        return out;
    }

    floors = sj_object_get_value(data, "floors");
    floorCount = sj_array_count(floors);
    if (floorCount <= 0 || floorIndex < 0 || floorIndex >= floorCount)
    {
        sj_free(json);
        slog("Invalid floorIndex %d in %s", floorIndex, filename);
        return out;
    }

    floorObj = sj_array_get_nth(floors, floorIndex);
    if (!floorObj)
    {
        sj_free(json);
        slog("Failed to read floor %d in %s", floorIndex, filename);
        return out;
    }

    dungeon_parse_floor_json(data, floorObj, &params, seedOverride);
    out = dungeon_generate(&params);
    out.floorIndex = floorIndex;
    out.floorCount = floorCount;

    if (out.level)
    {
        out.level->json = json;
    }
    else
    {
        sj_free(json);
    }

    dungeon_params_free(&params);
    return out;
}

void dungeon_params_free(DungeonGenParams* params)
{
    if (!params) return;

    if (params->enemyList)
    {
        free(params->enemyList);
        params->enemyList = NULL;
    }
    if (params->enemyLevels)
    {
        free(params->enemyLevels);
        params->enemyLevels = NULL;
    }
    params->enemyCount = 0;
}

void dungeon_generated_free(GeneratedDungeon* dungeon)
{
    if (!dungeon) return;

    if (dungeon->enemySpawns)
    {
        free(dungeon->enemySpawns);
        dungeon->enemySpawns = NULL;
    }
    dungeon->enemySpawnCount = 0;
}

static Uint32 sDungeonRngState = 1;

static void dungeon_seed_rng(Uint32 seed)
{
    if (seed == 0)
    {
        seed = SDL_GetTicks();
    }
    if (seed == 0)
    {
        seed = 1;
    }
    sDungeonRngState = seed;
}

static int dungeon_rand_int(int range)
{
    Uint32 mixed;
    float normalized;

    if (range <= 0)
    {
        return 0;
    }
    sDungeonRngState = (sDungeonRngState * 1664525u) + 1013904223u;
    mixed = (sDungeonRngState >> 8) & 0x00FFFFFFu;
    normalized = (float)mixed / 16777216.0f;
    return (int)(normalized * (float)range);
}

static int dungeon_rand_range(int minVal, int maxVal)
{
    if (maxVal <= minVal)
    {
        return minVal;
    }
    return minVal + dungeon_rand_int(maxVal - minVal);
}

static Sint32 dungeon_tile_index(int x, int y)
{
    if (x < 0 || x >= FLOOR_WIDTH || y < 0 || y >= FLOOR_HEIGHT)
    {
        return -1;
    }
    return (y * FLOOR_WIDTH) + x;
}

static void dungeon_reset_maps(Uint8* tileMap, int* trapMap)
{
    int i;
    int totalTiles;

    totalTiles = FLOOR_WIDTH * FLOOR_HEIGHT;
    for (i = 0; i < totalTiles; i++)
    {
        tileMap[i] = TILE_WALL;
        trapMap[i] = 0;
    }
}

static void dungeon_get_grid_positions(
    int* listX,
    int* listY,
    int gridX,
    int gridY)
{
    int i;
    int sum;

    sum = 0;
    for (i = 0; i < gridX; i++)
    {
        listX[i] = sum;
        sum += FLOOR_WIDTH / gridX;
    }
    listX[gridX] = sum;

    sum = 0;
    for (i = 0; i < gridY; i++)
    {
        listY[i] = sum;
        sum += FLOOR_HEIGHT / gridY;
    }
    listY[gridY] = sum;
}

static void dungeon_init_grid(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY)
{
    int i;
    int j;
    GridCell emptyCell;

    emptyCell = (GridCell){ 0 };
    for (i = 0; i < GRID_MAX; i++)
    {
        for (j = 0; j < GRID_MAX; j++)
        {
            grid[i][j] = emptyCell;
        }
    }

    for (i = 0; i < gridX; i++)
    {
        for (j = 0; j < gridY; j++)
        {
            grid[i][j].isRoom = 1;
        }
    }
}

static void dungeon_assign_rooms(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int roomDensity)
{
    Uint8 roomBits[256];
    Uint8 swapTemp;
    int targetCount;
    int maxCells;
    int idxA;
    int idxB;
    int bitIndex;
    int numRooms;
    int i;
    int j;

    for (i = 0; i < 256; i++)
    {
        roomBits[i] = 0;
    }

    if (roomDensity < 0)
    {
        targetCount = -roomDensity;
    }
    else
    {
        targetCount = roomDensity + dungeon_rand_int(3);
    }

    if (targetCount > 256)
    {
        targetCount = 256;
    }

    for (i = 0; i < targetCount; i++)
    {
        roomBits[i] = 1;
    }

    maxCells = gridX * gridY;
    for (i = 0; i < 64; i++)
    {
        idxA = dungeon_rand_int(maxCells);
        idxB = dungeon_rand_int(maxCells);
        swapTemp = roomBits[idxA];
        roomBits[idxA] = roomBits[idxB];
        roomBits[idxB] = swapTemp;
    }

    bitIndex = 0;
    numRooms = 0;
    for (i = 0; i < gridX; i++)
    {
        for (j = 0; j < gridY; j++)
        {
            if (grid[i][j].isInvalid) continue;

            if (numRooms >= 32)
            {
                grid[i][j].isRoom = 0;
            }
            else if (roomBits[bitIndex])
            {
                grid[i][j].isRoom = 1;
                numRooms++;
                if (gridX % 2 != 0 && i == (gridX - 1) / 2 && j == 1)
                {
                    grid[i][j].isRoom = 0;
                    numRooms--;
                }
            }
            else
            {
                grid[i][j].isRoom = 0;
            }
            bitIndex++;
        }
    }

    if (numRooms < 2)
    {
        for (i = 0; i < 200 && numRooms < 2; i++)
        {
            for (j = 0; j < maxCells && numRooms < 2; j++)
            {
                idxA = j / gridY;
                idxB = j % gridY;
                if (!grid[idxA][idxB].isInvalid &&
                    !grid[idxA][idxB].isRoom &&
                    dungeon_rand_int(100) < 60)
                {
                    grid[idxA][idxB].isRoom = 1;
                    numRooms++;
                }
            }
        }
    }
}

static void dungeon_create_rooms_and_anchors(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int* listX,
    int* listY,
    Uint8* tileMap)
{
    Uint8 roomId;
    int cellX;
    int cellY;
    int minX;
    int minY;
    int rangeX;
    int rangeY;
    int roomSizeX;
    int roomSizeY;
    int startX;
    int startY;
    int endX;
    int endY;
    int padLeft;
    int padTop;
    int padRight;
    int padBottom;
    int anchorX;
    int anchorY;
    int i;
    int j;
    Sint32 mapIdx;

    roomId = TILE_ROOM_START;
    for (cellY = 0; cellY < gridY; cellY++)
    {
        for (cellX = 0; cellX < gridX; cellX++)
        {
            if (grid[cellX][cellY].isInvalid) continue;

            minX = listX[cellX] + 2;
            minY = listY[cellY] + 2;
            rangeX = listX[cellX + 1] - listX[cellX] - 4;
            rangeY = listY[cellY + 1] - listY[cellY] - 3;

            if (grid[cellX][cellY].isRoom)
            {
                roomSizeX = dungeon_rand_range(5, rangeX);
                roomSizeY = dungeon_rand_range(4, rangeY);

                if ((roomSizeX | 1) < rangeX)
                {
                    roomSizeX |= 1;
                }
                if ((roomSizeY | 1) < rangeY)
                {
                    roomSizeY |= 1;
                }

                if (roomSizeX > (roomSizeY * 3) / 2)
                {
                    roomSizeX = (roomSizeY * 3) / 2;
                }
                if (roomSizeY > (roomSizeX * 3) / 2)
                {
                    roomSizeY = (roomSizeX * 3) / 2;
                }

                startX = dungeon_rand_int(rangeX - roomSizeX) + minX;
                startY = dungeon_rand_int(rangeY - roomSizeY) + minY;
                endX = startX + roomSizeX;
                endY = startY + roomSizeY;

                grid[cellX][cellY].startX = startX;
                grid[cellX][cellY].endX = endX;
                grid[cellX][cellY].startY = startY;
                grid[cellX][cellY].endY = endY;

                for (i = startX; i < endX; i++)
                {
                    for (j = startY; j < endY; j++)
                    {
                        mapIdx = dungeon_tile_index(i, j);
                        if (mapIdx != -1) tileMap[mapIdx] = roomId;
                    }
                }
                roomId++;
            }
            else
            {
                padLeft = 2;
                padTop = 2;
                padRight = 4;
                padBottom = 4;

                if (cellX == 0) padLeft = 1;
                if (cellY == 0) padTop = 1;
                if (cellX == gridX - 1) padRight = 2;
                if (cellY == gridY - 1) padBottom = 2;

                anchorX = dungeon_rand_range(
                    minX + padLeft,
                    minX + rangeX - padRight);
                anchorY = dungeon_rand_range(
                    minY + padTop,
                    minY + rangeY - padBottom);

                grid[cellX][cellY].startX = anchorX;
                grid[cellX][cellY].endX = anchorX + 1;
                grid[cellX][cellY].startY = anchorY;
                grid[cellX][cellY].endY = anchorY + 1;

                mapIdx = dungeon_tile_index(anchorX, anchorY);
                if (mapIdx != -1) tileMap[mapIdx] = TILE_HALLWAY;
            }
        }
    }
}

static void dungeon_assign_connections(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int connectivity,
    Bool allowDeadEnds)
{
    int curX;
    int curY;
    int dir;
    int connCount;
    int i;
    int j;
    int k;
    Uint8 validDir;
    Uint8 hasMore;
    Uint8 foundDir;

    curX = dungeon_rand_int(gridX);
    curY = dungeon_rand_int(gridY);
    dir = dungeon_rand_int(4);

    for (i = 0; i < connectivity; i++)
    {
        if (dungeon_rand_int(8) < 4)
        {
            dir = dungeon_rand_int(4);
        }

        validDir = 0;
        while (!validDir)
        {
            switch (dir & 3)
            {
            case DIR_RIGHT:
                if (curX < gridX - 1) validDir = 1;
                else dir++;
                break;
            case DIR_UP:
                if (curY > 0) validDir = 1;
                else dir++;
                break;
            case DIR_LEFT:
                if (curX > 0) validDir = 1;
                else dir++;
                break;
            case DIR_DOWN:
                if (curY < gridY - 1) validDir = 1;
                else dir++;
                break;
            }
        }

        switch (dir & 3)
        {
        case DIR_RIGHT:
            if (!grid[curX + 1][curY].isInvalid)
            {
                grid[curX][curY].connRight = 1;
                grid[curX + 1][curY].connLeft = 1;
                curX++;
            }
            break;
        case DIR_UP:
            if (!grid[curX][curY - 1].isInvalid)
            {
                grid[curX][curY].connTop = 1;
                grid[curX][curY - 1].connBottom = 1;
                curY--;
            }
            break;
        case DIR_LEFT:
            if (!grid[curX - 1][curY].isInvalid)
            {
                grid[curX][curY].connLeft = 1;
                grid[curX - 1][curY].connRight = 1;
                curX--;
            }
            break;
        case DIR_DOWN:
            if (!grid[curX][curY + 1].isInvalid)
            {
                grid[curX][curY].connBottom = 1;
                grid[curX][curY + 1].connTop = 1;
                curY++;
            }
            break;
        }
    }

    if (allowDeadEnds) return;

    hasMore = 1;
    while (hasMore)
    {
        hasMore = 0;
        for (i = 0; i < gridX; i++)
        {
            for (j = 0; j < gridY; j++)
            {
                if (grid[i][j].isInvalid || grid[i][j].isRoom) continue;

                connCount = grid[i][j].connTop +
                    grid[i][j].connBottom +
                    grid[i][j].connLeft +
                    grid[i][j].connRight;

                if (connCount == 1)
                {
                    dir = dungeon_rand_int(4);
                    foundDir = 0;
                    for (k = 0; k < 8 && !foundDir; k++)
                    {
                        switch (dir & 3)
                        {
                        case DIR_RIGHT:
                            if (i < gridX - 1 &&
                                !grid[i][j].connRight &&
                                !grid[i + 1][j].isInvalid)
                            {
                                foundDir = 1;
                            }
                            else
                            {
                                dir++;
                            }
                            break;
                        case DIR_UP:
                            if (j > 0 &&
                                !grid[i][j].connTop &&
                                !grid[i][j - 1].isInvalid)
                            {
                                foundDir = 1;
                            }
                            else
                            {
                                dir++;
                            }
                            break;
                        case DIR_LEFT:
                            if (i > 0 &&
                                !grid[i][j].connLeft &&
                                !grid[i - 1][j].isInvalid)
                            {
                                foundDir = 1;
                            }
                            else
                            {
                                dir++;
                            }
                            break;
                        case DIR_DOWN:
                            if (j < gridY - 1 &&
                                !grid[i][j].connBottom &&
                                !grid[i][j + 1].isInvalid)
                            {
                                foundDir = 1;
                            }
                            else
                            {
                                dir++;
                            }
                            break;
                        }
                    }

                    if (!foundDir) continue;

                    switch (dir & 3)
                    {
                    case DIR_RIGHT:
                        grid[i][j].connRight = 1;
                        grid[i + 1][j].connLeft = 1;
                        hasMore = 1;
                        break;
                    case DIR_UP:
                        grid[i][j].connTop = 1;
                        grid[i][j - 1].connBottom = 1;
                        hasMore = 1;
                        break;
                    case DIR_LEFT:
                        grid[i][j].connLeft = 1;
                        grid[i - 1][j].connRight = 1;
                        hasMore = 1;
                        break;
                    case DIR_DOWN:
                        grid[i][j].connBottom = 1;
                        grid[i][j + 1].connTop = 1;
                        hasMore = 1;
                        break;
                    }
                }
            }
        }
    }
}

static void dungeon_create_hallway(
    int x,
    int y,
    int endX,
    int endY,
    Uint8 vertical,
    int turnX,
    int turnY,
    Uint8* tileMap)
{
    int startX;
    int startY;
    int counter;
    Sint32 mapIdx;

    startX = x;
    startY = y;
    if (vertical)
    {
        counter = 0;
        while (y != turnY)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (y < turnY) y++;
            else y--;
        }

        counter = 0;
        while (x != endX)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (x < endX) x++;
            else x--;
        }

        counter = 0;
        while (y != endY)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (y < endY) y++;
            else y--;
        }
    }
    else
    {
        counter = 0;
        while (x != turnX)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (x < turnX) x++;
            else x--;
        }

        counter = 0;
        while (y != endY)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (y < endY) y++;
            else y--;
        }

        counter = 0;
        while (x != endX)
        {
            if (counter++ >= FLOOR_WIDTH) return;
            mapIdx = dungeon_tile_index(x, y);
            if (mapIdx == -1) return;

            if (tileMap[mapIdx] == TILE_WALL)
            {
                tileMap[mapIdx] = TILE_HALLWAY;
            }
            else if (x != startX || y != startY)
            {
                return;
            }

            if (x < endX) x++;
            else x--;
        }
    }
}

static void dungeon_merge_rooms_vertically(
    int rx,
    int ry1,
    int dy,
    GridCell grid[GRID_MAX][GRID_MAX],
    Uint8* tileMap)
{
    int xStart;
    int yStart;
    int xEnd;
    int yEnd;
    int i;
    int j;
    Uint8 roomId;
    Sint32 mapIdx;

    xStart = MIN(grid[rx][ry1].startX, grid[rx][ry1 + dy].startX);
    yStart = grid[rx][ry1].startY;
    xEnd = MAX(grid[rx][ry1].endX, grid[rx][ry1 + dy].endX);
    yEnd = grid[rx][ry1 + dy].endY;

    mapIdx = dungeon_tile_index(grid[rx][ry1].startX, grid[rx][ry1].startY);
    roomId = tileMap[mapIdx];

    for (i = xStart; i < xEnd; i++)
    {
        for (j = yStart; j < yEnd; j++)
        {
            tileMap[dungeon_tile_index(i, j)] = roomId;
        }
    }

    grid[rx][ry1].startX = xStart;
    grid[rx][ry1].endX = xEnd;
    grid[rx][ry1].startY = yStart;
    grid[rx][ry1].endY = yEnd;
    grid[rx][ry1].isMerged = 1;
    grid[rx][ry1 + dy].isMerged = 1;
    grid[rx][ry1 + dy].isConnected = 0;
    grid[rx][ry1 + dy].hasBeenMerged = 1;
}

static void dungeon_merge_adjacent_pair(
    GridCell grid[GRID_MAX][GRID_MAX],
    int cellX,
    int cellY,
    int targetX,
    int targetY,
    Uint8* tileMap)
{
    int srcX;
    int srcY;
    int dstX;
    int dstY;
    int i;
    int j;
    Uint8 mergeRoomId;
    Sint32 mapIdx;

    srcX = MIN(grid[cellX][cellY].startX, grid[targetX][targetY].startX);
    srcY = MIN(grid[cellX][cellY].startY, grid[targetX][targetY].startY);
    dstX = MAX(grid[cellX][cellY].endX, grid[targetX][targetY].endX);
    dstY = MAX(grid[cellX][cellY].endY, grid[targetX][targetY].endY);

    mapIdx = dungeon_tile_index(
        grid[cellX][cellY].startX,
        grid[cellX][cellY].startY);
    mergeRoomId = tileMap[mapIdx];

    for (i = srcX; i < dstX; i++)
    {
        for (j = srcY; j < dstY; j++)
        {
            tileMap[dungeon_tile_index(i, j)] = mergeRoomId;
        }
    }

    grid[cellX][cellY].startX = srcX;
    grid[cellX][cellY].startY = srcY;
    grid[cellX][cellY].endX = dstX;
    grid[cellX][cellY].endY = dstY;
    grid[cellX][cellY].isMerged = 1;
    grid[targetX][targetY].isMerged = 1;
    grid[targetX][targetY].isConnected = 0;
    grid[targetX][targetY].hasBeenMerged = 1;
}

static void dungeon_create_grid_connections(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int* listX,
    int* listY,
    Uint8 disableMerging,
    Uint8* tileMap)
{
    int cellX;
    int cellY;
    int ptX;
    int ptY;
    int pt2X;
    int pt2Y;
    int mergeDir;
    int targetX;
    int targetY;

    for (cellX = 0; cellX < gridX; cellX++)
    {
        for (cellY = 0; cellY < gridY; cellY++)
        {
            if (grid[cellX][cellY].isInvalid) continue;

            if (cellX <= 0) grid[cellX][cellY].connLeft = 0;
            if (cellY <= 0) grid[cellX][cellY].connTop = 0;
            if (cellX >= gridX - 1) grid[cellX][cellY].connRight = 0;
            if (cellY >= gridY - 1) grid[cellX][cellY].connBottom = 0;

            grid[cellX][cellY].workTop = grid[cellX][cellY].connTop;
            grid[cellX][cellY].workBottom = grid[cellX][cellY].connBottom;
            grid[cellX][cellY].workLeft = grid[cellX][cellY].connLeft;
            grid[cellX][cellY].workRight = grid[cellX][cellY].connRight;
        }
    }

    for (cellX = 0; cellX < gridX; cellX++)
    {
        for (cellY = 0; cellY < gridY; cellY++)
        {
            if (grid[cellX][cellY].isInvalid) continue;

            if (grid[cellX][cellY].isRoom)
            {
                ptX = dungeon_rand_range(
                    grid[cellX][cellY].startX + 1,
                    grid[cellX][cellY].endX - 1);
                ptY = dungeon_rand_range(
                    grid[cellX][cellY].startY + 1,
                    grid[cellX][cellY].endY - 1);
            }
            else
            {
                ptX = grid[cellX][cellY].startX;
                ptY = grid[cellX][cellY].startY;
            }

            if (grid[cellX][cellY].workTop && !grid[cellX][cellY - 1].isInvalid)
            {
                if (grid[cellX][cellY - 1].isRoom)
                {
                    pt2X = dungeon_rand_range(
                        grid[cellX][cellY - 1].startX + 1,
                        grid[cellX][cellY - 1].endX - 1);
                }
                else
                {
                    pt2X = grid[cellX][cellY - 1].startX;
                }

                dungeon_create_hallway(
                    ptX,
                    grid[cellX][cellY].startY,
                    pt2X,
                    grid[cellX][cellY - 1].endY - 1,
                    1,
                    listX[cellX],
                    listY[cellY],
                    tileMap);

                grid[cellX][cellY].workTop = 0;
                grid[cellX][cellY - 1].workBottom = 0;
                grid[cellX][cellY].isConnected = 1;
                grid[cellX][cellY - 1].isConnected = 1;
            }

            if (grid[cellX][cellY].workBottom &&
                !grid[cellX][cellY + 1].isInvalid)
            {
                if (grid[cellX][cellY + 1].isRoom)
                {
                    pt2X = dungeon_rand_range(
                        grid[cellX][cellY + 1].startX + 1,
                        grid[cellX][cellY + 1].endX - 1);
                }
                else
                {
                    pt2X = grid[cellX][cellY + 1].startX;
                }

                dungeon_create_hallway(
                    ptX,
                    grid[cellX][cellY].endY - 1,
                    pt2X,
                    grid[cellX][cellY + 1].startY,
                    1,
                    listX[cellX],
                    listY[cellY + 1] - 1,
                    tileMap);

                grid[cellX][cellY].workBottom = 0;
                grid[cellX][cellY + 1].workTop = 0;
                grid[cellX][cellY].isConnected = 1;
                grid[cellX][cellY + 1].isConnected = 1;
            }

            if (grid[cellX][cellY].workLeft &&
                !grid[cellX - 1][cellY].isInvalid)
            {
                if (grid[cellX - 1][cellY].isRoom)
                {
                    pt2Y = dungeon_rand_range(
                        grid[cellX - 1][cellY].startY + 1,
                        grid[cellX - 1][cellY].endY - 1);
                }
                else
                {
                    pt2Y = grid[cellX - 1][cellY].startY;
                }

                dungeon_create_hallway(
                    grid[cellX][cellY].startX,
                    ptY,
                    grid[cellX - 1][cellY].endX - 1,
                    pt2Y,
                    0,
                    listX[cellX],
                    listY[cellY],
                    tileMap);

                grid[cellX][cellY].workLeft = 0;
                grid[cellX - 1][cellY].workRight = 0;
                grid[cellX][cellY].isConnected = 1;
                grid[cellX - 1][cellY].isConnected = 1;
            }

            if (grid[cellX][cellY].workRight &&
                !grid[cellX + 1][cellY].isInvalid)
            {
                if (grid[cellX + 1][cellY].isRoom)
                {
                    pt2Y = dungeon_rand_range(
                        grid[cellX + 1][cellY].startY + 1,
                        grid[cellX + 1][cellY].endY - 1);
                }
                else
                {
                    pt2Y = grid[cellX + 1][cellY].startY;
                }

                dungeon_create_hallway(
                    grid[cellX][cellY].endX - 1,
                    ptY,
                    grid[cellX + 1][cellY].startX,
                    pt2Y,
                    0,
                    listX[cellX + 1] - 1,
                    listY[cellY],
                    tileMap);

                grid[cellX][cellY].workRight = 0;
                grid[cellX + 1][cellY].workLeft = 0;
                grid[cellX][cellY].isConnected = 1;
                grid[cellX + 1][cellY].isConnected = 1;
            }
        }
    }

    if (disableMerging) return;

    for (cellX = 0; cellX < gridX; cellX++)
    {
        for (cellY = 0; cellY < gridY; cellY++)
        {
            if (dungeon_rand_int(100) < 5 &&
                !grid[cellX][cellY].isInvalid &&
                grid[cellX][cellY].isConnected &&
                !grid[cellX][cellY].isMerged &&
                grid[cellX][cellY].isRoom)
            {
                mergeDir = dungeon_rand_int(4);
                targetX = cellX;
                targetY = cellY;

                if (mergeDir == 0) targetX = cellX - 1;
                else if (mergeDir == 1) targetY = cellY - 1;
                else if (mergeDir == 2) targetX = cellX + 1;
                else targetY = cellY + 1;

                if (targetX >= 0 && targetX < gridX &&
                    targetY >= 0 && targetY < gridY &&
                    !grid[targetX][targetY].isInvalid &&
                    grid[targetX][targetY].isConnected &&
                    grid[targetX][targetY].isRoom &&
                    !grid[targetX][targetY].isMerged)
                {
                    dungeon_merge_adjacent_pair(
                        grid,
                        cellX,
                        cellY,
                        targetX,
                        targetY,
                        tileMap);
                }
            }
        }
    }
}

static void dungeon_ensure_connected(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int* listX,
    int* listY,
    Uint8* tileMap)
{
    int cellX;
    int cellY;
    int randX;
    int randY;
    int targetPtX;
    int targetPtY;
    int i;
    int j;

    for (cellX = 0; cellX < gridX; cellX++)
    {
        for (cellY = 0; cellY < gridY; cellY++)
        {
            if (grid[cellX][cellY].isInvalid ||
                grid[cellX][cellY].hasBeenMerged ||
                grid[cellX][cellY].isConnected)
            {
                continue;
            }

            if (grid[cellX][cellY].isRoom)
            {
                randX = dungeon_rand_range(
                    grid[cellX][cellY].startX + 1,
                    grid[cellX][cellY].endX - 1);
                randY = dungeon_rand_range(
                    grid[cellX][cellY].startY + 1,
                    grid[cellX][cellY].endY - 1);

                if (cellY > 0 &&
                    !grid[cellX][cellY - 1].isInvalid &&
                    !grid[cellX][cellY - 1].isMerged &&
                    grid[cellX][cellY - 1].isConnected)
                {
                    if (grid[cellX][cellY - 1].isRoom)
                    {
                        targetPtX = dungeon_rand_range(
                            grid[cellX][cellY - 1].startX + 1,
                            grid[cellX][cellY - 1].endX - 1);
                    }
                    else
                    {
                        targetPtX = grid[cellX][cellY - 1].startX;
                    }

                    dungeon_create_hallway(
                        randX,
                        grid[cellX][cellY].startY,
                        targetPtX,
                        grid[cellX][cellY - 1].endY - 1,
                        1,
                        listX[cellX],
                        listY[cellY],
                        tileMap);
                    grid[cellX][cellY].isConnected = 1;
                }
                else if (cellY < gridY - 1 &&
                    !grid[cellX][cellY + 1].isInvalid &&
                    !grid[cellX][cellY + 1].isMerged &&
                    grid[cellX][cellY + 1].isConnected)
                {
                    if (grid[cellX][cellY + 1].isRoom)
                    {
                        targetPtX = dungeon_rand_range(
                            grid[cellX][cellY + 1].startX + 1,
                            grid[cellX][cellY + 1].endX - 1);
                    }
                    else
                    {
                        targetPtX = grid[cellX][cellY + 1].startX;
                    }

                    dungeon_create_hallway(
                        randX,
                        grid[cellX][cellY].endY - 1,
                        targetPtX,
                        grid[cellX][cellY + 1].startY,
                        1,
                        listX[cellX],
                        listY[cellY + 1] - 1,
                        tileMap);
                    grid[cellX][cellY].isConnected = 1;
                }
                else if (cellX > 0 &&
                    !grid[cellX - 1][cellY].isInvalid &&
                    !grid[cellX - 1][cellY].isMerged &&
                    grid[cellX - 1][cellY].isConnected)
                {
                    if (grid[cellX - 1][cellY].isRoom)
                    {
                        targetPtY = dungeon_rand_range(
                            grid[cellX - 1][cellY].startY + 1,
                            grid[cellX - 1][cellY].endY - 1);
                    }
                    else
                    {
                        targetPtY = grid[cellX - 1][cellY].startY;
                    }

                    dungeon_create_hallway(
                        grid[cellX][cellY].startX,
                        randY,
                        grid[cellX - 1][cellY].endX - 1,
                        targetPtY,
                        0,
                        listX[cellX],
                        listY[cellY],
                        tileMap);
                    grid[cellX][cellY].isConnected = 1;
                }
                else if (cellX < gridX - 1 &&
                    !grid[cellX + 1][cellY].isInvalid &&
                    !grid[cellX + 1][cellY].isMerged &&
                    grid[cellX + 1][cellY].isConnected)
                {
                    if (grid[cellX + 1][cellY].isRoom)
                    {
                        targetPtY = dungeon_rand_range(
                            grid[cellX + 1][cellY].startY + 1,
                            grid[cellX + 1][cellY].endY - 1);
                    }
                    else
                    {
                        targetPtY = grid[cellX + 1][cellY].startY;
                    }

                    dungeon_create_hallway(
                        grid[cellX][cellY].endX - 1,
                        randY,
                        grid[cellX + 1][cellY].startX,
                        targetPtY,
                        0,
                        listX[cellX + 1] - 1,
                        listY[cellY],
                        tileMap);
                    grid[cellX][cellY].isConnected = 1;
                }
            }
            else
            {
                tileMap[dungeon_tile_index(
                    grid[cellX][cellY].startX,
                    grid[cellX][cellY].startY)] = TILE_WALL;
            }
        }
    }

    for (cellX = 0; cellX < gridX; cellX++)
    {
        for (cellY = 0; cellY < gridY; cellY++)
        {
            if (grid[cellX][cellY].isInvalid ||
                grid[cellX][cellY].hasBeenMerged ||
                grid[cellX][cellY].isConnected)
            {
                continue;
            }

            for (i = grid[cellX][cellY].startX;
                i < grid[cellX][cellY].endX;
                i++)
            {
                for (j = grid[cellX][cellY].startY;
                    j < grid[cellX][cellY].endY;
                    j++)
                {
                    tileMap[dungeon_tile_index(i, j)] = TILE_WALL;
                }
            }
        }
    }
}

static Uint8 dungeon_creates_2x2_opening(
    int curX,
    int curY,
    const Uint8* tileMap)
{
    if (tileMap[dungeon_tile_index(curX + 1, curY)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX + 1, curY + 1)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX, curY + 1)] != TILE_WALL)
    {
        return 1;
    }
    if (tileMap[dungeon_tile_index(curX + 1, curY)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX + 1, curY - 1)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX, curY - 1)] != TILE_WALL)
    {
        return 1;
    }
    if (tileMap[dungeon_tile_index(curX - 1, curY)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX - 1, curY + 1)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX, curY + 1)] != TILE_WALL)
    {
        return 1;
    }
    if (tileMap[dungeon_tile_index(curX - 1, curY)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX - 1, curY - 1)] != TILE_WALL &&
        tileMap[dungeon_tile_index(curX, curY - 1)] != TILE_WALL)
    {
        return 1;
    }
    return 0;
}

static void dungeon_generate_extra_hallways(
    GridCell grid[GRID_MAX][GRID_MAX],
    int gridX,
    int gridY,
    int hallwayCount,
    Uint8* tileMap)
{
    const int offsetX[4] = { 1, 0, -1, 0 };
    const int offsetY[4] = { 0, -1, 0, 1 };
    int i;
    int cellX;
    int cellY;
    int curX;
    int curY;
    int dir;
    int ccwDir;
    int cwDir;
    int steps;
    Uint8 roomId;

    for (i = 0; i < hallwayCount; i++)
    {
        cellX = dungeon_rand_int(gridX);
        cellY = dungeon_rand_int(gridY);

        if (!grid[cellX][cellY].isRoom ||
            !grid[cellX][cellY].isConnected ||
            grid[cellX][cellY].isInvalid)
        {
            continue;
        }

        curX = dungeon_rand_range(
            grid[cellX][cellY].startX,
            grid[cellX][cellY].endX);
        curY = dungeon_rand_range(
            grid[cellX][cellY].startY,
            grid[cellX][cellY].endY);
        dir = dungeon_rand_int(4);
        roomId = tileMap[dungeon_tile_index(curX, curY)];

        while (dungeon_tile_index(curX, curY) != -1 &&
            tileMap[dungeon_tile_index(curX, curY)] == roomId)
        {
            curX += offsetX[dir];
            curY += offsetY[dir];
        }

        while (dungeon_tile_index(curX, curY) != -1 &&
            tileMap[dungeon_tile_index(curX, curY)] != TILE_WALL)
        {
            curX += offsetX[dir];
            curY += offsetY[dir];
        }

        if (curX < 2 || curX >= FLOOR_WIDTH - 2 ||
            curY < 2 || curY >= FLOOR_HEIGHT - 2)
        {
            continue;
        }

        ccwDir = (dir + 1) & 3;
        cwDir = (dir + 3) & 3;
        if (tileMap[dungeon_tile_index(
            curX + offsetX[ccwDir],
            curY + offsetY[ccwDir])] != TILE_WALL)
        {
            continue;
        }
        if (tileMap[dungeon_tile_index(
            curX + offsetX[cwDir],
            curY + offsetY[cwDir])] != TILE_WALL)
        {
            continue;
        }

        steps = dungeon_rand_int(3) + 3;
        while (1)
        {
            if (curX <= 1 || curY <= 1 ||
                curX >= FLOOR_WIDTH - 2 || curY >= FLOOR_HEIGHT - 2)
            {
                break;
            }
            if (tileMap[dungeon_tile_index(curX, curY)] != TILE_WALL)
            {
                break;
            }

            if (!dungeon_creates_2x2_opening(curX, curY, tileMap))
            {
                tileMap[dungeon_tile_index(curX, curY)] = TILE_HALLWAY;
            }

            ccwDir = (dir + 1) & 3;
            cwDir = (dir + 3) & 3;
            if (tileMap[dungeon_tile_index(
                curX + offsetX[ccwDir],
                curY + offsetY[ccwDir])] != TILE_WALL)
            {
                break;
            }
            if (tileMap[dungeon_tile_index(
                curX + offsetX[cwDir],
                curY + offsetY[cwDir])] != TILE_WALL)
            {
                break;
            }

            steps--;
            if (steps == 0)
            {
                steps = dungeon_rand_int(3) + 3;
                if (dungeon_rand_int(100) < 50)
                {
                    dir = ccwDir;
                }
                else
                {
                    dir = cwDir;
                }
            }

            curX += offsetX[dir];
            curY += offsetY[dir];
        }
    }
}

static void dungeon_generate_layout(
    const DungeonGenParams* params,
    Uint8* tileMap)
{
    GridCell grid[GRID_MAX][GRID_MAX];
    int listX[GRID_MAX];
    int listY[GRID_MAX];
    int gridX;
    int gridY;
    int minX;
    int minY;
    int rangeX;
    int rangeY;
    int roomSizeX;
    int roomSizeY;
    int startX;
    int startY;
    int i;
    int j;
    Uint8 useStandardGen;
    int ringX[7] = { 0, 5, 16, 28, 39, 51, 56 };
    int ringY[5] = { 2, 7, 16, 25, 30 };
    int crossRX[6] = { 0, 11, 22, 33, 44, 56 };
    int crossRY[5] = { 1, 9, 16, 23, 31 };
    int twoX[3] = { 2, 28, 54 };
    int twoY[2] = { 2, 30 };
    int lineX[6] = { 0, 11, 22, 33, 44, 56 };
    int lineY[2] = { 4, 15 };
    int crossX[4] = { 11, 22, 33, 44 };
    int crossY[4] = { 2, 11, 20, 30 };
    int beetleX[4] = { 5, 15, 35, 50 };
    int beetleY[4] = { 2, 11, 20, 30 };

    gridX = 4;
    gridY = 4;
    useStandardGen = 0;

    switch (params->layout)
    {
    case FL_Medium_Large:
        gridX = dungeon_rand_range(2, 7);
        gridY = dungeon_rand_range(2, 5);
        useStandardGen = 1;
        break;
    case FL_Small:
        gridX = 2;
        gridY = dungeon_rand_range(2, 4);
        useStandardGen = 1;
        break;
    case FL_Small_Medium:
        gridX = dungeon_rand_range(2, 5);
        gridY = 2;
        useStandardGen = 1;
        break;
    case FL_Medium:
        gridX = dungeon_rand_range(2, 4);
        gridY = dungeon_rand_range(2, 4);
        useStandardGen = 1;
        break;
    case FL_One_Room:
        dungeon_init_grid(grid, 1, 1);
        grid[0][0].startX = 2;
        grid[0][0].endX = FLOOR_WIDTH - 2;
        grid[0][0].startY = 2;
        grid[0][0].endY = FLOOR_HEIGHT - 2;
        grid[0][0].isConnected = 1;
        for (i = 2; i < FLOOR_WIDTH - 2; i++)
        {
            for (j = 2; j < FLOOR_HEIGHT - 2; j++)
            {
                tileMap[dungeon_tile_index(i, j)] = TILE_ROOM_START;
            }
        }
        break;
    case FL_Outer_Ring:
        gridX = 6;
        gridY = 4;
        for (i = 0; i <= gridX; i++) listX[i] = ringX[i];
        for (i = 0; i <= gridY; i++) listY[i] = ringY[i];
        dungeon_init_grid(grid, gridX, gridY);
        for (i = 0; i < gridX; i++)
        {
            for (j = 0; j < gridY; j++)
            {
                if (i > 0 && i < gridX - 1 && j > 0 && j < gridY - 1)
                {
                    grid[i][j].isRoom = 1;
                }
                else
                {
                    grid[i][j].isRoom = 0;
                }
            }
        }
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        for (i = 0; i < gridX - 1; i++)
        {
            grid[i][0].connRight = 1;
            grid[i + 1][0].connLeft = 1;
            grid[i][3].connRight = 1;
            grid[i + 1][3].connLeft = 1;
        }
        for (j = 0; j < gridY - 1; j++)
        {
            grid[0][j].connBottom = 1;
            grid[0][j + 1].connTop = 1;
            grid[5][j].connBottom = 1;
            grid[5][j + 1].connTop = 1;
        }
        dungeon_assign_connections(
            grid,
            gridX,
            gridY,
            params->floorConnectivity,
            params->allowDeadEnds);
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            0,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    case FL_Crossroads:
        gridX = 5;
        gridY = 4;
        for (i = 0; i <= gridX; i++) listX[i] = crossRX[i];
        for (i = 0; i <= gridY; i++) listY[i] = crossRY[i];
        dungeon_init_grid(grid, gridX, gridY);
        for (i = 0; i < gridX; i++)
        {
            for (j = 0; j < gridY; j++)
            {
                if (i > 0 && i < gridX - 1 && j > 0 && j < gridY - 1)
                {
                    grid[i][j].isRoom = 0;
                }
                else
                {
                    grid[i][j].isRoom = 1;
                }
            }
        }
        grid[0][0].isInvalid = 1;
        grid[4][0].isInvalid = 1;
        grid[0][3].isInvalid = 1;
        grid[4][3].isInvalid = 1;
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        for (i = 1; i < 4; i++)
        {
            for (j = 0; j < 3; j++)
            {
                grid[i][j].connBottom = 1;
                grid[i][j + 1].connTop = 1;
            }
        }
        for (j = 1; j < 3; j++)
        {
            for (i = 0; i < 4; i++)
            {
                grid[i][j].connRight = 1;
                grid[i + 1][j].connLeft = 1;
            }
        }
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            1,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    case FL_Two_Rooms:
        gridX = 2;
        gridY = 1;
        for (i = 0; i <= gridX; i++) listX[i] = twoX[i];
        for (i = 0; i <= gridY; i++) listY[i] = twoY[i];
        dungeon_init_grid(grid, gridX, gridY);
        for (i = 0; i < 2; i++)
        {
            minX = listX[i] + 1;
            minY = listY[0] + 1;
            rangeX = listX[i + 1] - listX[i] - 3;
            rangeY = listY[1] - listY[0] - 3;
            roomSizeX = dungeon_rand_range(10, rangeX);
            roomSizeY = dungeon_rand_range(16, rangeY);
            startX = dungeon_rand_int(rangeX - roomSizeX) + minX;
            startY = dungeon_rand_int(rangeY - roomSizeY) + minY;
            grid[i][0].startX = startX;
            grid[i][0].endX = startX + roomSizeX;
            grid[i][0].startY = startY;
            grid[i][0].endY = startY + roomSizeY;
            for (j = 0; j < roomSizeX * roomSizeY; j++)
            {
                tileMap[dungeon_tile_index(
                    startX + (j % roomSizeX),
                    startY + (j / roomSizeX))] = TILE_ROOM_START + i;
            }
        }
        grid[0][0].connRight = 1;
        grid[1][0].connLeft = 1;
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            0,
            tileMap);
        break;
    case FL_Line:
        gridX = 5;
        gridY = 1;
        for (i = 0; i <= gridX; i++) listX[i] = lineX[i];
        for (i = 0; i <= gridY; i++) listY[i] = lineY[i];
        dungeon_init_grid(grid, gridX, gridY);
        dungeon_assign_rooms(grid, gridX, gridY, params->roomDensity);
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        dungeon_assign_connections(
            grid,
            gridX,
            gridY,
            params->floorConnectivity,
            params->allowDeadEnds);
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            1,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    case FL_Cross:
        gridX = 3;
        gridY = 3;
        for (i = 0; i <= gridX; i++) listX[i] = crossX[i];
        for (i = 0; i <= gridY; i++) listY[i] = crossY[i];
        dungeon_init_grid(grid, gridX, gridY);
        grid[0][0].isInvalid = 1;
        grid[2][0].isInvalid = 1;
        grid[0][2].isInvalid = 1;
        grid[2][2].isInvalid = 1;
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        grid[0][1].connRight = 1;
        grid[1][1].connLeft = 1;
        grid[1][1].connRight = 1;
        grid[2][1].connLeft = 1;
        grid[1][0].connBottom = 1;
        grid[1][1].connTop = 1;
        grid[1][1].connBottom = 1;
        grid[1][2].connTop = 1;
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            1,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    case FL_Beetle:
        gridX = 3;
        gridY = 3;
        for (i = 0; i <= gridX; i++) listX[i] = beetleX[i];
        for (i = 0; i <= gridY; i++) listY[i] = beetleY[i];
        dungeon_init_grid(grid, gridX, gridY);
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        for (j = 0; j < 3; j++)
        {
            grid[0][j].connRight = 1;
            grid[1][j].connLeft = 1;
            grid[1][j].connRight = 1;
            grid[2][j].connLeft = 1;
        }
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            1,
            tileMap);
        dungeon_merge_rooms_vertically(1, 0, 1, grid, tileMap);
        dungeon_merge_rooms_vertically(1, 0, 2, grid, tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    case FL_Outer_Rooms:
        gridX = dungeon_rand_range(3, 7);
        gridY = dungeon_rand_range(3, 5);
        dungeon_get_grid_positions(listX, listY, gridX, gridY);
        dungeon_init_grid(grid, gridX, gridY);
        for (i = 1; i < gridX - 1; i++)
        {
            for (j = 1; j < gridY - 1; j++)
            {
                grid[i][j].isInvalid = 1;
            }
        }
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        for (i = 0; i < gridX - 1; i++)
        {
            grid[i][0].connRight = 1;
            grid[i + 1][0].connLeft = 1;
            grid[i][gridY - 1].connRight = 1;
            grid[i + 1][gridY - 1].connLeft = 1;
        }
        for (j = 0; j < gridY - 1; j++)
        {
            grid[0][j].connBottom = 1;
            grid[0][j + 1].connTop = 1;
            grid[gridX - 1][j].connBottom = 1;
            grid[gridX - 1][j + 1].connTop = 1;
        }
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            0,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
        break;
    default:
        useStandardGen = 1;
        break;
    }

    if (useStandardGen)
    {
        dungeon_get_grid_positions(listX, listY, gridX, gridY);
        dungeon_init_grid(grid, gridX, gridY);
        dungeon_assign_rooms(grid, gridX, gridY, params->roomDensity);
        dungeon_create_rooms_and_anchors(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            tileMap);
        dungeon_assign_connections(
            grid,
            gridX,
            gridY,
            params->floorConnectivity,
            params->allowDeadEnds);
        dungeon_create_grid_connections(
            grid,
            gridX,
            gridY,
            listX,
            listY,
            0,
            tileMap);
        dungeon_ensure_connected(grid, gridX, gridY, listX, listY, tileMap);
        dungeon_generate_extra_hallways(
            grid,
            gridX,
            gridY,
            params->extraHallwayDensity,
            tileMap);
    }

    for (i = 0; i < FLOOR_WIDTH; i++)
    {
        tileMap[dungeon_tile_index(i, 0)] = TILE_WALL;
        tileMap[dungeon_tile_index(i, 1)] = TILE_WALL;
        tileMap[dungeon_tile_index(i, FLOOR_HEIGHT - 1)] = TILE_WALL;
        tileMap[dungeon_tile_index(i, FLOOR_HEIGHT - 2)] = TILE_WALL;
    }
    for (j = 0; j < FLOOR_HEIGHT; j++)
    {
        tileMap[dungeon_tile_index(0, j)] = TILE_WALL;
        tileMap[dungeon_tile_index(1, j)] = TILE_WALL;
        tileMap[dungeon_tile_index(FLOOR_WIDTH - 1, j)] = TILE_WALL;
        tileMap[dungeon_tile_index(FLOOR_WIDTH - 2, j)] = TILE_WALL;
    }
}

static Uint8 dungeon_is_junction(int x, int y, const Uint8* tileMap)
{
    const int offsetX[4] = { 1, -1, 0, 0 };
    const int offsetY[4] = { 0, 0, 1, -1 };
    Sint32 mapIdx;
    Sint32 neighborIdx;
    int i;

    mapIdx = dungeon_tile_index(x, y);
    if (mapIdx == -1 || tileMap[mapIdx] < TILE_ROOM_START)
    {
        return 0;
    }

    for (i = 0; i < 4; i++)
    {
        neighborIdx = dungeon_tile_index(x + offsetX[i], y + offsetY[i]);
        if (neighborIdx != -1 && tileMap[neighborIdx] == TILE_HALLWAY)
        {
            return 1;
        }
    }
    return 0;
}

static Uint8 dungeon_verify_reachable(
    int stairsX,
    int stairsY,
    const Uint8* tileMap)
{
    const int offsetX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    const int offsetY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    Uint8 visited[FLOOR_WIDTH][FLOOR_HEIGHT];
    GFC_Vector2D queue[FLOOR_WIDTH * FLOOR_HEIGHT];
    GFC_Vector2D current;
    int head;
    int tail;
    int nextX;
    int nextY;
    int i;
    int j;

    for (i = 0; i < FLOOR_WIDTH; i++)
    {
        for (j = 0; j < FLOOR_HEIGHT; j++)
        {
            visited[i][j] = 0;
        }
    }

    head = 0;
    tail = 0;
    queue[tail++] = gfc_vector2d((float)stairsX, (float)stairsY);
    visited[stairsX][stairsY] = 1;

    while (head < tail)
    {
        current = queue[head++];
        for (i = 0; i < 8; i++)
        {
            nextX = (int)current.x + offsetX[i];
            nextY = (int)current.y + offsetY[i];

            if (nextX < 0 || nextX >= FLOOR_WIDTH ||
                nextY < 0 || nextY >= FLOOR_HEIGHT)
            {
                continue;
            }
            if (visited[nextX][nextY] ||
                tileMap[dungeon_tile_index(nextX, nextY)] == TILE_WALL)
            {
                continue;
            }
            if (i >= 4)
            {
                if (tileMap[dungeon_tile_index(nextX, (int)current.y)] ==
                    TILE_WALL ||
                    tileMap[dungeon_tile_index((int)current.x, nextY)] ==
                    TILE_WALL)
                {
                    continue;
                }
            }

            visited[nextX][nextY] = 1;
            queue[tail++] = gfc_vector2d((float)nextX, (float)nextY);
        }
    }

    for (i = 0; i < FLOOR_WIDTH; i++)
    {
        for (j = 0; j < FLOOR_HEIGHT; j++)
        {
            if (tileMap[dungeon_tile_index(i, j)] != TILE_WALL &&
                !visited[i][j])
            {
                return 0;
            }
        }
    }
    return 1;
}

static void dungeon_shuffle_coords(GFC_Vector2D* list, int count)
{
    int i;
    int idxA;
    int idxB;
    GFC_Vector2D swapTemp;

    for (i = 0; i < count * 2; i++)
    {
        idxA = dungeon_rand_int(count);
        idxB = dungeon_rand_int(count);
        swapTemp = list[idxA];
        list[idxA] = list[idxB];
        list[idxB] = swapTemp;
    }
}

static Uint8 dungeon_is_tile_reserved(
    GFC_Vector2D candidate,
    const GeneratedDungeon* dungeon)
{
    int i;

    if ((int)candidate.x == (int)dungeon->playerSpawn.x &&
        (int)candidate.y == (int)dungeon->playerSpawn.y)
    {
        return 1;
    }
    if ((int)candidate.x == (int)dungeon->stairsSpawn.x &&
        (int)candidate.y == (int)dungeon->stairsSpawn.y)
    {
        return 1;
    }

    for (i = 0; i < dungeon->allySpawnCount; i++)
    {
        if ((int)candidate.x == (int)dungeon->allySpawns[i].x &&
            (int)candidate.y == (int)dungeon->allySpawns[i].y)
        {
            return 1;
        }
    }
    return 0;
}

static void dungeon_select_ally_spawns(
    GeneratedDungeon* out,
    const Uint8* tileMap,
    const int* trapMap)
{
    GFC_Vector2D nearTiles[FLOOR_WIDTH * FLOOR_HEIGHT];
    GFC_Vector2D farTiles[FLOOR_WIDTH * FLOOR_HEIGHT];
    int nearCount;
    int farCount;
    int deltaX;
    int deltaY;
    int i;
    int j;
    Sint32 mapIdx;

    nearCount = 0;
    farCount = 0;
    out->allySpawnCount = 0;

    if (out->playerSpawn.x < 0 || out->playerSpawn.y < 0) return;

    for (i = 0; i < FLOOR_WIDTH; i++)
    {
        for (j = 0; j < FLOOR_HEIGHT; j++)
        {
            mapIdx = dungeon_tile_index(i, j);
            if (mapIdx == -1) continue;
            if (tileMap[mapIdx] < TILE_ROOM_START) continue;
            if (trapMap[mapIdx] != 0) continue;
            if (dungeon_is_junction(i, j, tileMap)) continue;
            if (i == (int)out->playerSpawn.x && j == (int)out->playerSpawn.y)
            {
                continue;
            }

            deltaX = i - (int)out->playerSpawn.x;
            deltaY = j - (int)out->playerSpawn.y;
            if (deltaX < 0) deltaX = -deltaX;
            if (deltaY < 0) deltaY = -deltaY;

            if (deltaX <= 4 && deltaY <= 4)
            {
                nearTiles[nearCount++] = gfc_vector2d((float)i, (float)j);
            }
            else
            {
                farTiles[farCount++] = gfc_vector2d((float)i, (float)j);
            }
        }
    }

    if (nearCount > 0)
    {
        dungeon_shuffle_coords(nearTiles, nearCount);
        for (i = 0;
            i < nearCount && out->allySpawnCount < DUNGEON_MAX_ALLIES;
            i++)
        {
            out->allySpawns[out->allySpawnCount++] = nearTiles[i];
        }
    }

    if (out->allySpawnCount < DUNGEON_MAX_ALLIES && farCount > 0)
    {
        dungeon_shuffle_coords(farTiles, farCount);
        for (i = 0;
            i < farCount && out->allySpawnCount < DUNGEON_MAX_ALLIES;
            i++)
        {
            out->allySpawns[out->allySpawnCount++] = farTiles[i];
        }
    }
}

static void dungeon_bake_models(Level* level, const DungeonGenParams* params)
{
    int maxCount;
    int trapIdx;
    int i;
    int j;
    Sint32 mapIdx;
    GFC_Vector3D* tileOffsets;
    GFC_Vector3D* wallOffsets;
    GFC_Vector3D* trapOffsets[7];
    Uint32 trapCounts[7];
    Uint32 tileCount;
    Uint32 wallCount;
    GFC_TextLine trapPath;
    Model* trapModel;
    Level* currentLevel;

    for (i = 0; i < 7; i++)
    {
        trapCounts[i] = 0;
        trapOffsets[i] = NULL;
    }

    if (params->skyFile[0])
    {
        level->sky = model_load(params->skyFile);
        if (level->sky) gfc_line_cpy(level->skyFile, params->skyFile);
    }
    if (params->tileFile[0])
    {
        level->tile = model_load(params->tileFile);
        if (level->tile) gfc_line_cpy(level->tileFile, params->tileFile);
    }
    if (params->wallFile[0])
    {
        level->wall = model_load(params->wallFile);
        if (level->wall) gfc_line_cpy(level->wallFile, params->wallFile);
    }

    maxCount = (FLOOR_WIDTH + 16) * (FLOOR_HEIGHT + 10);
    tileOffsets = gfc_allocate_array(sizeof(GFC_Vector3D), maxCount);
    wallOffsets = gfc_allocate_array(sizeof(GFC_Vector3D), maxCount);
    for (i = 0; i < 7; i++)
    {
        trapOffsets[i] = gfc_allocate_array(sizeof(GFC_Vector3D), maxCount);
    }

    tileCount = 0;
    wallCount = 0;
    for (i = -8; i < FLOOR_WIDTH + 8; i++)
    {
        for (j = -5; j < FLOOR_HEIGHT + 5; j++)
        {
            mapIdx = dungeon_tile_index(i, j);
            if (mapIdx != -1 && level->trapMap[mapIdx] > 0)
            {
                trapIdx = level->trapMap[mapIdx] - 1;
                if (trapIdx >= 0 &&
                    trapIdx < 7 &&
                    (trapIdx >= 5 || gfc_input_command_down("show_traps")))
                {
                    trapOffsets[trapIdx][trapCounts[trapIdx]++] =
                        gfc_vector3d(
                            (float)(level->tileDim * i + level->tileDim / 2),
                            (float)(level->tileDim * j + level->tileDim / 2),
                            -16.0f);
                    continue;
                }
            }

            tileOffsets[tileCount++] = gfc_vector3d(
                (float)(level->tileDim * i + level->tileDim / 2),
                (float)(level->tileDim * j + level->tileDim / 2),
                -16.0f);

            if (mapIdx == -1 || level->tileMap[mapIdx] == TILE_WALL)
            {
                wallOffsets[wallCount++] = gfc_vector3d(
                    (float)(level->tileDim * i + level->tileDim / 2),
                    (float)(level->tileDim * j + level->tileDim / 2),
                    -8.0f);
            }
        }
    }

    level->bakedTiles = level_bake_single_model(
        level->tile,
        tileOffsets,
        tileCount,
        "baked_tiles");
    level->bakedWalls = level_bake_single_model(
        level->wall,
        wallOffsets,
        wallCount,
        "baked_walls");
    level->bakedTraps = gfc_allocate_array(sizeof(Model*), 7);

    for (i = 0; i < 7; i++)
    {
        if (trapCounts[i] > 0)
        {
            if (i == 6)
            {
                gfc_line_cpy(trapPath, "models/traps/stairs.model");
            }
            else
            {
                snprintf(
                    trapPath,
                    sizeof(GFC_TextLine),
                    "models/traps/trap%i.model",
                    i + 1);
            }
            trapModel = model_load(trapPath);
            level->bakedTraps[i] = level_bake_single_model(
                trapModel,
                trapOffsets[i],
                trapCounts[i],
                "baked_traps");
        }
        free(trapOffsets[i]);
    }

    free(tileOffsets);
    free(wallOffsets);

    currentLevel = level_get_the();
    if (params->musicFile[0])
    {
        if (!currentLevel ||
            !currentLevel->backgroundMusic ||
            gfc_line_cmp(currentLevel->musicFile, params->musicFile) != 0)
        {
            level->backgroundMusic = gfc_sound_load_music(params->musicFile);
            if (level->backgroundMusic)
            {
                gfc_line_cpy(level->musicFile, params->musicFile);
                Mix_PlayMusic(level->backgroundMusic, -1);
            }
        }
        else
        {
            gfc_line_cpy(level->musicFile, params->musicFile);
        }
    }
}

GeneratedDungeon dungeon_generate(const DungeonGenParams* params)
{
    GeneratedDungeon out;
    Level* level;
    int spawnAttempt;
    int genAttempt;
    int roomTiles;
    int uniqueRooms;
    int minRooms;
    int validCount;
    int numTraps;
    int numEnemies;
    int maxEnemies;
    int i;
    int j;
    Sint32 mapIdx;
    Uint8 tileVal;
    Uint8 genSuccess;
    Uint8 roomSeen[256];
    GFC_Vector2D validTiles[FLOOR_WIDTH * FLOOR_HEIGHT];
    GFC_Vector2D pickedTile;
    DungeonGenParams fallbackParams;

    out = (GeneratedDungeon){ 0 };
    out.playerSpawn = gfc_vector2d(-1.0f, -1.0f);
    out.stairsSpawn = gfc_vector2d(-1.0f, -1.0f);

    if (!params) return out;

    dungeon_seed_rng(params->seed);

    level = level_new();
    if (!level) return out;

    level->tileDim = TILE_DIM;
    if (params->darkness != 0)
    {
        level->lightRange = params->darkness;
    }
    else
    {
        level->lightRange = 6;
    }

    level->tileSize.x = FLOOR_WIDTH;
    level->tileSize.y = FLOOR_HEIGHT;
    level->bounds = gfc_box(
        0.0f,
        0.0f,
        -20.0f,
        (float)(TILE_DIM * FLOOR_WIDTH),
        (float)(TILE_DIM * FLOOR_HEIGHT),
        40.0f);

    level->tileMap = gfc_allocate_array(
        sizeof(Uint8),
        FLOOR_WIDTH * FLOOR_HEIGHT);
    level->trapMap = gfc_allocate_array(
        sizeof(int),
        FLOOR_WIDTH * FLOOR_HEIGHT);
    level->entityMap = gfc_allocate_array(
        sizeof(Entity*),
        FLOOR_WIDTH * FLOOR_HEIGHT);

    if (!level->tileMap || !level->trapMap || !level->entityMap)
    {
        level_free(level);
        return out;
    }

    if (params->enemyCount > 0 && params->enemyList && params->enemyLevels)
    {
        level->enemyCount = params->enemyCount;
        level->enemyList = gfc_allocate_array(
            sizeof(GFC_TextWord),
            params->enemyCount);
        level->enemyLevels = gfc_allocate_array(
            sizeof(Uint8),
            params->enemyCount);
        for (i = 0; i < params->enemyCount; i++)
        {
            gfc_word_cpy(level->enemyList[i], params->enemyList[i]);
            level->enemyLevels[i] = params->enemyLevels[i];
        }
    }

    genSuccess = 0;
    for (spawnAttempt = 0; spawnAttempt < 10 && !genSuccess; spawnAttempt++)
    {
        for (genAttempt = 0; genAttempt < 10; genAttempt++)
        {
            dungeon_reset_maps(level->tileMap, level->trapMap);
            dungeon_generate_layout(params, level->tileMap);

            for (i = 0; i < 256; i++) roomSeen[i] = 0;
            roomTiles = 0;
            uniqueRooms = 0;

            for (i = 0; i < FLOOR_WIDTH * FLOOR_HEIGHT; i++)
            {
                tileVal = level->tileMap[i];
                if (tileVal >= TILE_ROOM_START)
                {
                    roomTiles++;
                    if (!roomSeen[tileVal])
                    {
                        roomSeen[tileVal] = 1;
                        uniqueRooms++;
                    }
                }
            }

            if (params->layout == FL_One_Room)
            {
                minRooms = 1;
            }
            else
            {
                minRooms = 2;
            }

            if (roomTiles >= 30 && uniqueRooms >= minRooms) break;
        }

        if (genAttempt == 10)
        {
            dungeon_reset_maps(level->tileMap, level->trapMap);
            fallbackParams = *params;
            fallbackParams.layout = FL_One_Room;
            dungeon_generate_layout(&fallbackParams, level->tileMap);
        }

        validCount = 0;
        for (i = 0; i < FLOOR_WIDTH; i++)
        {
            for (j = 0; j < FLOOR_HEIGHT; j++)
            {
                mapIdx = dungeon_tile_index(i, j);
                if (level->tileMap[mapIdx] >= TILE_ROOM_START &&
                    !dungeon_is_junction(i, j, level->tileMap))
                {
                    validTiles[validCount++] = gfc_vector2d(
                        (float)i,
                        (float)j);
                }
            }
        }

        if (validCount > 0)
        {
            pickedTile = validTiles[dungeon_rand_int(validCount)];
            out.stairsSpawn = pickedTile;
            level->trapMap[dungeon_tile_index(
                (int)pickedTile.x,
                (int)pickedTile.y)] = 7;
        }

        validCount = 0;
        for (i = 0; i < FLOOR_WIDTH; i++)
        {
            for (j = 0; j < FLOOR_HEIGHT; j++)
            {
                mapIdx = dungeon_tile_index(i, j);
                if (level->tileMap[mapIdx] >= TILE_ROOM_START &&
                    level->trapMap[mapIdx] == 0 &&
                    !dungeon_is_junction(i, j, level->tileMap))
                {
                    validTiles[validCount++] = gfc_vector2d(
                        (float)i,
                        (float)j);
                }
            }
        }

        if (validCount > 0 && params->trapDensity > 0)
        {
            numTraps = dungeon_rand_range(
                params->trapDensity / 2,
                params->trapDensity);
            if (numTraps > 56) numTraps = 56;
            if (numTraps > validCount) numTraps = validCount;

            dungeon_shuffle_coords(validTiles, validCount);
            for (i = 0; i < numTraps; i++)
            {
                level->trapMap[dungeon_tile_index(
                    (int)validTiles[i].x,
                    (int)validTiles[i].y)] = dungeon_rand_range(1, 7);
            }
        }

        validCount = 0;
        for (i = 0; i < FLOOR_WIDTH; i++)
        {
            for (j = 0; j < FLOOR_HEIGHT; j++)
            {
                mapIdx = dungeon_tile_index(i, j);
                if (level->tileMap[mapIdx] >= TILE_ROOM_START &&
                    level->trapMap[mapIdx] == 0 &&
                    !dungeon_is_junction(i, j, level->tileMap))
                {
                    validTiles[validCount++] = gfc_vector2d(
                        (float)i,
                        (float)j);
                }
            }
        }

        if (validCount > 0)
        {
            pickedTile = validTiles[dungeon_rand_int(validCount)];
            out.playerSpawn = pickedTile;
        }

        if (out.playerSpawn.x >= 0.0f &&
            out.stairsSpawn.x >= 0.0f &&
            dungeon_verify_reachable(
                (int)out.stairsSpawn.x,
                (int)out.stairsSpawn.y,
                level->tileMap))
        {
            genSuccess = 1;
        }
    }

    dungeon_select_ally_spawns(&out, level->tileMap, level->trapMap);

    validCount = 0;
    for (i = 0; i < FLOOR_WIDTH; i++)
    {
        for (j = 0; j < FLOOR_HEIGHT; j++)
        {
            mapIdx = dungeon_tile_index(i, j);
            if (level->tileMap[mapIdx] >= TILE_ROOM_START &&
                level->trapMap[mapIdx] == 0 &&
                !dungeon_is_junction(i, j, level->tileMap))
            {
                pickedTile = gfc_vector2d((float)i, (float)j);
                if (!dungeon_is_tile_reserved(pickedTile, &out))
                {
                    validTiles[validCount++] = pickedTile;
                }
            }
        }
    }

    if (validCount > 0 && params->initialEnemyDensity > 0)
    {
        maxEnemies = (int)turn_get_max_ents() - (DUNGEON_MAX_ALLIES + 1);
        if (maxEnemies <= 0)
        {
            maxEnemies = 15;
        }

        numEnemies = dungeon_rand_range(
            params->initialEnemyDensity / 2,
            params->initialEnemyDensity);
        if (numEnemies < 1) numEnemies = 1;
        if (numEnemies > maxEnemies) numEnemies = maxEnemies;
        if (numEnemies > validCount) numEnemies = validCount;

        dungeon_shuffle_coords(validTiles, validCount);
        out.enemySpawns = gfc_allocate_array(
            sizeof(GFC_Vector2D),
            numEnemies);
        if (out.enemySpawns)
        {
            out.enemySpawnCount = numEnemies;
            for (i = 0; i < numEnemies; i++)
            {
                out.enemySpawns[i] = validTiles[i];
            }
        }
    }

    dungeon_bake_models(level, params);
    out.level = level;
    return out;
}

static void dungeon_place_existing_entity(
    Entity* ent,
    GFC_Vector2D tile,
    Level* level)
{
    Sint32 mapIdx;

    if (!ent || !level) return;

    ent->positionTile = tile;
    ent->thinkPosTile = tile;
    ent->position = gfc_vector3d(
        (float)(level->tileDim * (int)tile.x + level->tileDim / 2),
        (float)(level->tileDim * (int)tile.y + level->tileDim / 2),
        0.0f);
    ent->thinkPos = ent->position;
    ent->velocity = gfc_vector3d(0.0f, 0.0f, 0.0f);

    mapIdx = dungeon_tile_index((int)tile.x, (int)tile.y);
    if (mapIdx != -1 && level->entityMap)
    {
        level->entityMap[mapIdx] = ent;
    }
}

void dungeon_spawn_entities(
    GeneratedDungeon* dungeon,
    const char* playerSpecies,
    Uint8 playerLevel,
    const GFC_TextWord* allySpecies,
    const Uint8* allyLevels,
    int allyCount)
{
    Level* level;
    Entity* leader;
    GFC_Vector3D tilePos3D;
    Uint8 lv;
    int maxAllies;
    int i;

    if (!dungeon || !dungeon->level) return;

    level = dungeon->level;
    leader = player_get_the();

    if (dungeon->playerSpawn.x >= 0.0f &&
        dungeon->playerSpawn.y >= 0.0f)
    {
        if (leader)
        {
            dungeon_place_existing_entity(
                leader,
                dungeon->playerSpawn,
                level);
        }
        else if (playerSpecies)
        {
            tilePos3D = gfc_vector2dz(dungeon->playerSpawn, 0.0f);
            player_spawn(tilePos3D, playerSpecies, playerLevel);
        }
    }

    if (allySpecies && allyCount > 0)
    {
        maxAllies = allyCount;
        if (maxAllies > DUNGEON_MAX_ALLIES) maxAllies = DUNGEON_MAX_ALLIES;
        if (maxAllies > dungeon->allySpawnCount)
        {
            maxAllies = dungeon->allySpawnCount;
        }

        for (i = 0; i < maxAllies; i++)
        {
            if (!allySpecies[i][0]) continue;

            if (allyLevels)
            {
                lv = allyLevels[i];
            }
            else
            {
                lv = playerLevel;
            }

            tilePos3D = gfc_vector2dz(dungeon->allySpawns[i], 0.0f);
            pokemon_spawn(tilePos3D, allySpecies[i], 0, lv);
        }
    }

    if (dungeon->enemySpawns &&
        dungeon->enemySpawnCount > 0 &&
        level->enemyCount > 0)
    {
        for (i = 0; i < dungeon->enemySpawnCount; i++)
        {
            pokemon_enemy_spawn(dungeon->enemySpawns[i]);
        }
    }
}

static void dungeon_collect_and_clear_floor_entities(
    Entity* leader,
    Entity** outAllies,
    int* outAllyCount)
{
    Entity** activeEnts;
    Entity* snapshot[256];
    int maxEnts;
    int totalCount;
    int allyCount;
    int i;

    allyCount = 0;
    totalCount = 0;
    activeEnts = turn_get_active_entities();
    maxEnts = (int)turn_get_max_ents();
    if (maxEnts > 256)
    {
        maxEnts = 256;
    }

    if (activeEnts && maxEnts > 0)
    {
        for (i = 0; i < maxEnts; i++)
        {
            if (activeEnts[i])
            {
                snapshot[totalCount++] = activeEnts[i];
            }
        }
    }

    for (i = 0; i < totalCount; i++)
    {
        if (!snapshot[i] || !snapshot[i]->_inuse) continue;

        if (snapshot[i]->team == 0)
        {
            if (snapshot[i] != leader && allyCount < DUNGEON_MAX_ALLIES)
            {
                outAllies[allyCount++] = snapshot[i];
            }
        }
        else
        {
            entity_free(snapshot[i]);
        }
    }

    *outAllyCount = allyCount;
}


Uint8 dungeon_advance_floor(
    GeneratedDungeon* dungeon,
    const char* filename,
    Uint32 seedOverride)
{
    Entity* leader;
    Entity* survivingAllies[DUNGEON_MAX_ALLIES];
    GeneratedDungeon nextFloor;
    int nextIndex;
    int allyCount;
    int i;

    if (!dungeon || !filename) return 0;

    nextIndex = dungeon->floorIndex + 1;
    if (nextIndex >= dungeon->floorCount) return 0;

    leader = player_get_the();
    allyCount = 0;
    dungeon_collect_and_clear_floor_entities(
        leader,
        survivingAllies,
        &allyCount);

    dungeon_generated_free(dungeon);

    nextFloor = dungeon_load(filename, nextIndex, seedOverride);
    if (!nextFloor.level) return 0;

    level_set_the(nextFloor.level);
    turn_reset();

    if (leader &&
        nextFloor.playerSpawn.x >= 0.0f &&
        nextFloor.playerSpawn.y >= 0.0f)
    {
        dungeon_place_existing_entity(
            leader,
            nextFloor.playerSpawn,
            nextFloor.level);
        turn_order_add(leader);
        turn_set_player(leader, 1);
    }

    for (i = 0; i < allyCount && i < nextFloor.allySpawnCount; i++)
    {
        dungeon_place_existing_entity(
            survivingAllies[i],
            nextFloor.allySpawns[i],
            nextFloor.level);
        turn_order_add(survivingAllies[i]);
    }

    dungeon_spawn_entities(&nextFloor, NULL, 0, NULL, NULL, 0);

    *dungeon = nextFloor;
    return 1;
}
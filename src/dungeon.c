#include "simple_logger.h"

#include "level.h"
#include "dungeon.h"

FloorType dungeon_floor_type_to_enum(const char* type)
{
	if (!type) return FT_Error;
	if (!gfc_stricmp(type, "Half Width")) return FT_HalfWidth;
	if (!gfc_stricmp(type, "One Room")) return FT_OneRoom;
	if (!gfc_stricmp(type, "Outer Ring")) return FT_OuterRing;
	if (!gfc_stricmp(type, "Crossroads")) return FT_Crossroads;
	if (!gfc_stricmp(type, "Two Rooms")) return FT_TwoRooms;
	if (!gfc_stricmp(type, "Line")) return FT_Line;
	if (!gfc_stricmp(type, "Cross")) return FT_Cross;
	if (!gfc_stricmp(type, "Full Width")) return FT_FullWidth;
	if (!gfc_stricmp(type, "Beetle")) return FT_Beetle;
	if (!gfc_stricmp(type, "Outer Rooms")) return FT_OuterRooms;
	if (!gfc_stricmp(type, "Three Quarters")) return FT_ThreeQuarters;
	if (!gfc_stricmp(type, "Medium-Large")) return FT_MediumLarge;
	if (!gfc_stricmp(type, "Small")) return FT_Small;
	if (!gfc_stricmp(type, "Small-Medium")) return FT_SmallMedium;
	if (!gfc_stricmp(type, "Medium")) return FT_Medium;
	return FT_Error;
}

GFC_Vector2I dungeon_get_floor_cells(FloorType floor)
{
	GFC_Vector2I dims;
	switch (floor)
	{
	case FT_HalfWidth:
		break;
	case FT_OneRoom:
		break;
	case FT_OuterRing:
		break;
	case FT_Crossroads:
		break;
	case FT_TwoRooms:
		break;
	case FT_Line:
		break;
	case FT_Cross:
		break;
	case FT_FullWidth:
		break;
	case FT_Beetle:
		break;
	case FT_OuterRooms:
		break;
	case FT_ThreeQuarters:
		break;
	case FT_MediumLarge:
		dims.x = 6;
		dims.y = 4;
		break;
	case FT_Small:
		dims.x = 2;
		dims.y = 3;
		break;
	case FT_SmallMedium:
		dims.x = 4;
		dims.y = 2;
		break;
	case FT_Medium:
		dims.x = 3;
		dims.y = 3;
		break;
	default:
		dims.x = 0;
		dims.y = 0;
	}
	return dims;
}

Uint8* dungeon_generate(const char* filename)
{
	Uint8* tileMap, i, j;
	GFC_Vector2I tileSize;
	const char* str;
	FloorType type;

	tileSize = level_get_tile_size();
	tileMap = gfc_allocate_array(sizeof(Uint8), tileSize.x * tileSize.y);

	// READ FROM FILE
	str = "Full Width";
	type = dungeon_floor_type_to_enum(str);
	if (type == FT_Error)
	{
		// free anything this function owns
		free(tileMap);
		return NULL;
	}
}
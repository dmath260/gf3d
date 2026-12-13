#ifndef __DUNGEON_H__
#define __DUNGEON_H__

typedef enum
{
	FT_HalfWidth,
	FT_OneRoom,
	FT_OuterRing,
	FT_Crossroads,
	FT_TwoRooms,
	FT_Line,
	FT_Cross,
	FT_FullWidth,
	FT_Beetle,
	FT_OuterRooms,
	FT_ThreeQuarters,
	// ignore these
	FT_MediumLarge,
	FT_Small,
	FT_SmallMedium,
	FT_Medium,
	FT_Error
}FloorType;

#endif

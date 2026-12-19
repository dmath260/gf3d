#ifndef __BATTLE_ENUMS_H__
#define __BATTLE_ENUMS_H__

#include "gfc_color.h"

typedef enum
{
	BT_NORMAL,
	BT_FIRE,
	BT_WATER,
	BT_GRASS,
	BT_ELECTRIC,
	BT_ICE,
	BT_FIGHTING,
	BT_POISON,
	BT_GROUND,
	BT_FLYING,
	BT_PSYCHIC,
	BT_BUG,
	BT_ROCK,
	BT_GHOST,
	BT_DRAGON,
	BT_DARK,
	BT_STEEL,
	BT_NONE,
	BT_TOTAL // used solely as a constant for # of types
}BattleType;

typedef enum
{
	BC_PHYSICAL,
	BC_SPECIAL,
	BC_STATUS,
	BC_ERROR // invalid only
} BattleCategory;

typedef enum
{
	BTG_USER,
	BTG_ENEMY,
	BTG_ALL,
	// there are more but this should be good for now
	BTG_ERROR // invalid only
} BattleTarget;

typedef enum
{
	BS_ATTACK,
	BS_DEFENSE,
	BS_ACCURACY,
	BS_EVASIVENESS,
	BS_SPECIALATTACK,
	BS_SPECIALDEFENSE,
	BS_ERROR
} BattleStat;

typedef struct
{
	BattleStat stat;
	Sint8 statChange;
	BattleTarget target;
} BattleStatChanges;

typedef struct
{
	GFC_TextWord name;
	BattleType type;
	BattleCategory category;
	Uint8 power;
	Uint8 maxPP;
	float accuracy;
	// move range
	BattleTarget target;
	// cuts corners (boolean)
	// secondary effect rate (float)
	Uint8 criticalHitRate;
	BattleStatChanges* statChanges; // one for now, change if adding moves w/ multiple
}BattleMove;

#define BATTLE_COLOR_NORMAL gfc_color8(251, 253, 251, 255);
#define BATTLE_COLOR_FIRE gfc_color8(233, 94, 42, 255);
#define BATTLE_COLOR_WATER gfc_color8(19, 141, 211, 255);
#define BATTLE_COLOR_GRASS gfc_color8(63, 175, 47, 255);
#define BATTLE_COLOR_ELECTRIC gfc_color8(253, 203, 0, 255);
#define BATTLE_COLOR_ICE gfc_color8(28, 174, 175, 255);
#define BATTLE_COLOR_FIGHTING gfc_color8(238, 152, 0, 255);
#define BATTLE_COLOR_POISON gfc_color8(151, 89, 192, 255);
#define BATTLE_COLOR_GROUND gfc_color8(167, 116, 53, 255);
#define BATTLE_COLOR_FLYING gfc_color8(116, 194, 240, 255);
#define BATTLE_COLOR_PSYCHIC gfc_color8(231, 95, 122, 255);
#define BATTLE_COLOR_BUG gfc_color8(163, 204, 35, 255);
#define BATTLE_COLOR_ROCK gfc_color8(137, 138, 101, 255);
#define BATTLE_COLOR_GHOST gfc_color8(101, 64, 98, 255);
#define BATTLE_COLOR_DRAGON gfc_color8(77, 103, 170, 255);
#define BATTLE_COLOR_DARK gfc_color8(26, 12, 11, 255);
#define BATTLE_COLOR_STEEL gfc_color8(125, 164, 180, 255);
#define BATTLE_COLOR_NONE gfc_color8(238, 157, 192, 255); // fairy-type color bc wynaut

#endif
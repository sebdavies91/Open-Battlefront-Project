// Copyright (C) 1999-2000 Id Software, Inc.
//
/*
=======================================================================

USER INTERFACE MAIN

=======================================================================
*/

// use this to get a demo build without an explicit demo build, i.e. to get the demo ui files to build
//#define PRE_RELEASE_TADEMO

#include "../ghoul2/g2.h"
#include "ui_local.h"
#include "../game/obp_localization.h"
#include "../game/obp_loading_map.h"
#include "../qcommon/qfiles.h"
#include "../qcommon/obp_ui_typography.h"
#include "../qcommon/game_version.h"
#include "ui_force.h"
#include "../cgame/animtable.h" //we want this to be compiled into the module because we access it in the shared module.
#include "../game/bg_saga.h"
#include "../game/bg_campaign.h"

#include "../cgame/holocronicons.h"

extern void UI_SaberAttachToChar( itemDef_t *item );

uiRank_t uiRank[NUM_TOTAL_SKILLS] = 
{
	{3,UI_FORCE_RANK_HEAL,FP_HEAL,FORCE_LIGHTSIDE,qfalse,0},
	{3,UI_FORCE_RANK_LEVITATION,FP_LEVITATION,0,qfalse,0},
	{3,UI_FORCE_RANK_SPEED,FP_SPEED,0,qfalse,0},
	{3,UI_FORCE_RANK_PUSH,FP_PUSH,0,qfalse,0},
	{3,UI_FORCE_RANK_PULL,FP_PULL,0,qfalse,0},
	{3,UI_FORCE_RANK_TELEPATHY,FP_TELEPATHY,FORCE_LIGHTSIDE,qfalse,0},
	{3,UI_FORCE_RANK_GRIP,FP_GRIP,FORCE_DARKSIDE,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTNING,FP_LIGHTNING,FORCE_DARKSIDE,qfalse,0},
	{3,UI_FORCE_RANK_RAGE,FP_RAGE,FORCE_DARKSIDE,qfalse,0},
	{3,UI_FORCE_RANK_PROTECT,FP_PROTECT,FORCE_LIGHTSIDE,qfalse,0},
	{3,UI_FORCE_RANK_ABSORB,FP_ABSORB,FORCE_LIGHTSIDE,qfalse,0},
	{3,UI_FORCE_RANK_TEAM_HEAL,FP_TEAM_HEAL,FORCE_LIGHTSIDE,qfalse,0},
	{3,UI_FORCE_RANK_TEAM_FORCE,FP_TEAM_FORCE,FORCE_DARKSIDE,qfalse,0},
	{3,UI_FORCE_RANK_DRAIN,FP_DRAIN,FORCE_DARKSIDE,qfalse,0},
	{3,UI_FORCE_RANK_SEE,FP_SEE,0,qfalse,0},
	{3,UI_FORCE_RANK_SABERATTACK,FP_SABER_OFFENSE,0,qfalse,0},
	{3,UI_FORCE_RANK_SABERDEFEND,FP_SABER_DEFENSE,0,qfalse,0},
	{3,UI_FORCE_RANK_SABERTHROW,FP_SABERTHROW,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACK,NUM_FORCE_POWERS+SK_JETPACK,0,qfalse,0},
	{3,UI_FORCE_RANK_PISTOL,NUM_FORCE_POWERS+SK_PISTOL,0,qfalse,0},
	{3,UI_FORCE_RANK_BLASTER,NUM_FORCE_POWERS+SK_BLASTER,0,qfalse,0},
	{3,UI_FORCE_RANK_THERMALS,NUM_FORCE_POWERS+SK_THERMAL,0,qfalse,0},
	{3,UI_FORCE_RANK_ROCKETS,NUM_FORCE_POWERS+SK_ROCKET,0,qfalse,0},
	{3,UI_FORCE_RANK_BACTA,NUM_FORCE_POWERS+SK_BACTA,0,qfalse,0},
	{3,UI_FORCE_RANK_FLAMETHROWER,NUM_FORCE_POWERS+SK_FLAMETHROWER,0,qfalse,0},
	{3,UI_FORCE_RANK_BOWCASTER,NUM_FORCE_POWERS+SK_BOWCASTER,0,qfalse,0},
	{3,UI_FORCE_RANK_FORCEFIELD,NUM_FORCE_POWERS+SK_FORCEFIELD,0,qfalse,0},
	{3,UI_FORCE_RANK_CLOAK,NUM_FORCE_POWERS+SK_CLOAK,0,qfalse,0},
	{3,UI_FORCE_RANK_SEEKER,NUM_FORCE_POWERS+SK_SEEKER,0,qfalse,0},
	{3,UI_FORCE_RANK_SENTRY,NUM_FORCE_POWERS+SK_SENTRY,0,qfalse,0},
	{3,UI_FORCE_RANK_DETPACK,NUM_FORCE_POWERS+SK_DETPACK,0,qfalse,0},
	{3,UI_FORCE_RANK_REPEATER,NUM_FORCE_POWERS+SK_REPEATER,0,qfalse,0},
	{3,UI_FORCE_RANK_DISRUPTOR,NUM_FORCE_POWERS+SK_DISRUPTOR,0,qfalse,0},
	{1,UI_FORCE_RANK_BLUESTYLE,NUM_FORCE_POWERS+SK_BLUESTYLE,0,qfalse,0},
	{1,UI_FORCE_RANK_REDSTYLE,NUM_FORCE_POWERS+SK_REDSTYLE,0,qfalse,0},
	{1,UI_FORCE_RANK_PURPLESTYLE,NUM_FORCE_POWERS+SK_PURPLESTYLE,0,qfalse,0},
	{1,UI_FORCE_RANK_GREENSTYLE,NUM_FORCE_POWERS+SK_GREENSTYLE,0,qfalse,0},
	{1,UI_FORCE_RANK_DUALSTYLE,NUM_FORCE_POWERS+SK_DUALSTYLE,0,qfalse,0},
	{1,UI_FORCE_RANK_STAFFSTYLE,NUM_FORCE_POWERS+SK_STAFFSTYLE,0,qfalse,0},
	{3,UI_FORCE_RANK_FLECHETTE,NUM_FORCE_POWERS+SK_FLECHETTE,0,qfalse,0},
	{3,UI_FORCE_RANK_TRIPMINE,NUM_FORCE_POWERS + SK_TRIPMINE,0,qfalse,0},
	{3,UI_FORCE_RANK_DEMP2,NUM_FORCE_POWERS+SK_DEMP2,0,qfalse,0},
	{3,UI_FORCE_RANK_CONCUSSION,NUM_FORCE_POWERS+SK_CONCUSSION,0,qfalse,0},
	{3,UI_FORCE_RANK_OLD,NUM_FORCE_POWERS+SK_OLD,0,qfalse,0},
	{3,UI_FORCE_RANK_EWEB,NUM_FORCE_POWERS+SK_EWEB,0,qfalse,0},
	{3,UI_FORCE_RANK_BINOCULARS,NUM_FORCE_POWERS+SK_BINOCULARS,0,qfalse,0},
	{3,UI_FORCE_RANK_WRIST,NUM_FORCE_POWERS+SK_WRIST,0,qfalse,0},
	{3,UI_FORCE_RANK_HEALTH,NUM_FORCE_POWERS+SK_HEALTH,0,qfalse,0},
	{3,UI_FORCE_RANK_SHIELDS,NUM_FORCE_POWERS+SK_SHIELDS,0,qfalse,0},
	{3,UI_FORCE_RANK_REPAIR,NUM_FORCE_POWERS+SK_REPAIR,0,qfalse,0},
	{3,UI_FORCE_RANK_ELECTROSHOCKER,NUM_FORCE_POWERS+SK_ELECTROSHOCKER,0,qfalse,0},
	{3,UI_FORCE_RANK_SPHERESHIELD,NUM_FORCE_POWERS+SK_SPHERESHIELD,0,qfalse,0},			
	{3,UI_FORCE_RANK_OVERLOAD,NUM_FORCE_POWERS+SK_OVERLOAD,0,qfalse,0},		
	{3,UI_FORCE_RANK_SQUADTEAM,NUM_FORCE_POWERS+SK_SQUADTEAM,0,qfalse,0},	
	{3,UI_FORCE_RANK_SQUADTEAMA,NUM_FORCE_POWERS+SK_SQUADTEAMA,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMB,NUM_FORCE_POWERS+SK_SQUADTEAMB,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMC,NUM_FORCE_POWERS+SK_SQUADTEAMC,0,qfalse,0},
	{3,UI_FORCE_RANK_VEHICLEMOUNT,NUM_FORCE_POWERS+SK_VEHICLEMOUNT,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLEA,NUM_FORCE_POWERS+SK_LIGHTVEHICLEA,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLEA,NUM_FORCE_POWERS+SK_MEDIUMVEHICLEA,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLEA,NUM_FORCE_POWERS+SK_HEAVYVEHICLEA,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPA,NUM_FORCE_POWERS+SK_FIGHTERSHIPA,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPA,NUM_FORCE_POWERS+SK_BOMBERSHIPA,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPA,NUM_FORCE_POWERS+SK_TRANSPORTSHIPA,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLEB,NUM_FORCE_POWERS+SK_LIGHTVEHICLEB,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLEB,NUM_FORCE_POWERS+SK_MEDIUMVEHICLEB,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLEB,NUM_FORCE_POWERS+SK_HEAVYVEHICLEB,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPB,NUM_FORCE_POWERS+SK_FIGHTERSHIPB,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPB,NUM_FORCE_POWERS+SK_BOMBERSHIPB,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPB,NUM_FORCE_POWERS+SK_TRANSPORTSHIPB,0,qfalse,0},	
	{3,UI_FORCE_RANK_GRAPPLE,NUM_FORCE_POWERS+SK_GRAPPLE,0,qfalse,0},
	{3,UI_FORCE_RANK_AGILITY,NUM_FORCE_POWERS+SK_AGILITY,0,qfalse,0},
	{3,UI_FORCE_RANK_STRENGTH,NUM_FORCE_POWERS+SK_STRENGTH,0,qfalse,0},	
	{3,UI_FORCE_RANK_BACKPACKROCKET,NUM_FORCE_POWERS+SK_BACKPACKROCKET,0,qfalse,0},
	{3,UI_FORCE_RANK_BACKPACKROCKETA,NUM_FORCE_POWERS+SK_BACKPACKROCKETA,0,qfalse,0},
	{3,UI_FORCE_RANK_SPECIALCHARACTERA,NUM_FORCE_POWERS+SK_SPECIALCHARACTERA,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACKA,NUM_FORCE_POWERS+SK_JETPACKA,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACKB,NUM_FORCE_POWERS+SK_JETPACKB,0,qfalse,0},	
	{3,UI_FORCE_RANK_JETPACKC,NUM_FORCE_POWERS+SK_JETPACKC,0,qfalse,0},
	{3,UI_FORCE_RANK_PISTOLA,NUM_FORCE_POWERS+SK_PISTOLA,0,qfalse,0},
	{3,UI_FORCE_RANK_PISTOLB,NUM_FORCE_POWERS+SK_PISTOLB,0,qfalse,0},
	{3,UI_FORCE_RANK_BLASTERA,NUM_FORCE_POWERS+SK_BLASTERA,0,qfalse,0},
	{3,UI_FORCE_RANK_BLASTERB,NUM_FORCE_POWERS+SK_BLASTERB,0,qfalse,0},
	{3,UI_FORCE_RANK_DISRUPTORA,NUM_FORCE_POWERS+SK_DISRUPTORA,0,qfalse,0},
	{3,UI_FORCE_RANK_DISRUPTORB,NUM_FORCE_POWERS+SK_DISRUPTORB,0,qfalse,0},
	{3,UI_FORCE_RANK_BOWCASTERA,NUM_FORCE_POWERS+SK_BOWCASTERA,0,qfalse,0},
	{3,UI_FORCE_RANK_BOWCASTERB,NUM_FORCE_POWERS+SK_BOWCASTERB,0,qfalse,0},
	{3,UI_FORCE_RANK_REPEATERA,NUM_FORCE_POWERS+SK_REPEATERA,0,qfalse,0},
	{3,UI_FORCE_RANK_REPEATERB,NUM_FORCE_POWERS+SK_REPEATERB,0,qfalse,0},
	{3,UI_FORCE_RANK_DEMP2A,NUM_FORCE_POWERS+SK_DEMP2A,0,qfalse,0},
	{3,UI_FORCE_RANK_DEMP2B,NUM_FORCE_POWERS+SK_DEMP2B,0,qfalse,0},
	{3,UI_FORCE_RANK_FLECHETTEA,NUM_FORCE_POWERS+SK_FLECHETTEA,0,qfalse,0},
	{3,UI_FORCE_RANK_FLECHETTEB,NUM_FORCE_POWERS+SK_FLECHETTEB,0,qfalse,0},
	{3,UI_FORCE_RANK_CONCUSSIONA,NUM_FORCE_POWERS+SK_CONCUSSIONA,0,qfalse,0},
	{3,UI_FORCE_RANK_CONCUSSIONB,NUM_FORCE_POWERS+SK_CONCUSSIONB,0,qfalse,0},
	{3,UI_FORCE_RANK_ROCKETSA,NUM_FORCE_POWERS+SK_ROCKETA,0,qfalse,0},
	{3,UI_FORCE_RANK_ROCKETSB,NUM_FORCE_POWERS+SK_ROCKETB,0,qfalse,0},
	{3,UI_FORCE_RANK_THERMALSA,NUM_FORCE_POWERS+SK_THERMALA,0,qfalse,0},
	{3,UI_FORCE_RANK_THERMALSB,NUM_FORCE_POWERS+SK_THERMALB,0,qfalse,0},	
	{3,UI_FORCE_RANK_TRIPMINEA,NUM_FORCE_POWERS+SK_TRIPMINEA,0,qfalse,0},
	{3,UI_FORCE_RANK_TRIPMINEB,NUM_FORCE_POWERS+SK_TRIPMINEB,0,qfalse,0},
	{3,UI_FORCE_RANK_DETPACKA,NUM_FORCE_POWERS+SK_DETPACKA,0,qfalse,0},
	{3,UI_FORCE_RANK_DETPACKB,NUM_FORCE_POWERS+SK_DETPACKB,0,qfalse,0},
	{3,UI_FORCE_RANK_OLDA,NUM_FORCE_POWERS+SK_OLDA,0,qfalse,0},
	{3,UI_FORCE_RANK_OLDB,NUM_FORCE_POWERS+SK_OLDB,0,qfalse,0},
	{3,UI_FORCE_RANK_FLAMETHROWERA,NUM_FORCE_POWERS+SK_FLAMETHROWERA,0,qfalse,0},
	{3,UI_FORCE_RANK_ELECTROSHOCKERA,NUM_FORCE_POWERS+SK_ELECTROSHOCKERA,0,qfalse,0},
	{2,UI_FORCE_RANK_LIGHTNINGA,NUM_FORCE_POWERS+SK_LIGHTNINGA,0,qfalse,0},
	{2,UI_FORCE_RANK_DRAINA,NUM_FORCE_POWERS+SK_DRAINA,0,qfalse,0},
	{2,UI_FORCE_RANK_GRIPA,NUM_FORCE_POWERS+SK_GRIPA,0,qfalse,0},
	{2,UI_FORCE_RANK_ABSORBA,NUM_FORCE_POWERS+SK_ABSORBA,0,qfalse,0},
	{2,UI_FORCE_RANK_PROTECTA,NUM_FORCE_POWERS+SK_PROTECTA,0,qfalse,0},
	{2,UI_FORCE_RANK_DESTRUCTIONA,NUM_FORCE_POWERS+SK_DESTRUCTIONA,0,qfalse,0},
	{2,UI_FORCE_RANK_HEALA,NUM_FORCE_POWERS+SK_HEALA,0,qfalse,0},
	{2,UI_FORCE_RANK_RAGEA,NUM_FORCE_POWERS+SK_RAGEA,0,qfalse,0},
	{2,UI_FORCE_RANK_TELEPATHYA,NUM_FORCE_POWERS+SK_TELEPATHYA,0,qfalse,0},
	{2,UI_FORCE_RANK_STASISA,NUM_FORCE_POWERS+SK_STASISA,0,qfalse,0},
	{2,UI_FORCE_RANK_PUSHA,NUM_FORCE_POWERS+SK_PUSHA,0,qfalse,0},
	{2,UI_FORCE_RANK_PULLA,NUM_FORCE_POWERS+SK_PULLA,0,qfalse,0},
	{3,UI_FORCE_RANK_POWER,NUM_FORCE_POWERS+SK_POWER,0,qfalse,0},
	{3,UI_FORCE_RANK_RESISTANCE,NUM_FORCE_POWERS+SK_RESISTANCE,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLEC,NUM_FORCE_POWERS+SK_LIGHTVEHICLEC,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLEC,NUM_FORCE_POWERS+SK_MEDIUMVEHICLEC,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLEC,NUM_FORCE_POWERS+SK_HEAVYVEHICLEC,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPC,NUM_FORCE_POWERS+SK_FIGHTERSHIPC,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPC,NUM_FORCE_POWERS+SK_BOMBERSHIPC,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPC,NUM_FORCE_POWERS+SK_TRANSPORTSHIPC,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLED,NUM_FORCE_POWERS+SK_LIGHTVEHICLED,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLED,NUM_FORCE_POWERS+SK_MEDIUMVEHICLED,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLED,NUM_FORCE_POWERS+SK_HEAVYVEHICLED,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPD,NUM_FORCE_POWERS+SK_FIGHTERSHIPD,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPD,NUM_FORCE_POWERS+SK_BOMBERSHIPD,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPD,NUM_FORCE_POWERS+SK_TRANSPORTSHIPD,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLEE,NUM_FORCE_POWERS+SK_LIGHTVEHICLEE,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLEE,NUM_FORCE_POWERS+SK_MEDIUMVEHICLEE,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLEE,NUM_FORCE_POWERS+SK_HEAVYVEHICLEE,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPE,NUM_FORCE_POWERS+SK_FIGHTERSHIPE,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPE,NUM_FORCE_POWERS+SK_BOMBERSHIPE,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPE,NUM_FORCE_POWERS+SK_TRANSPORTSHIPE,0,qfalse,0},
	{3,UI_FORCE_RANK_LIGHTVEHICLEF,NUM_FORCE_POWERS+SK_LIGHTVEHICLEF,0,qfalse,0},
	{3,UI_FORCE_RANK_MEDIUMVEHICLEF,NUM_FORCE_POWERS+SK_MEDIUMVEHICLEF,0,qfalse,0},
	{3,UI_FORCE_RANK_HEAVYVEHICLEF,NUM_FORCE_POWERS+SK_HEAVYVEHICLEF,0,qfalse,0},
	{3,UI_FORCE_RANK_FIGHTERSHIPF,NUM_FORCE_POWERS+SK_FIGHTERSHIPF,0,qfalse,0},
	{3,UI_FORCE_RANK_BOMBERSHIPF,NUM_FORCE_POWERS+SK_BOMBERSHIPF,0,qfalse,0},
	{3,UI_FORCE_RANK_TRANSPORTSHIPF,NUM_FORCE_POWERS+SK_TRANSPORTSHIPF,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMD,NUM_FORCE_POWERS+SK_SQUADTEAMD,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAME,NUM_FORCE_POWERS+SK_SQUADTEAME,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMF,NUM_FORCE_POWERS+SK_SQUADTEAMF,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMG,NUM_FORCE_POWERS+SK_SQUADTEAMG,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMH,NUM_FORCE_POWERS+SK_SQUADTEAMH,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMI,NUM_FORCE_POWERS+SK_SQUADTEAMI,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMJ,NUM_FORCE_POWERS+SK_SQUADTEAMJ,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAMK,NUM_FORCE_POWERS+SK_SQUADTEAMK,0,qfalse,0},
	{3,UI_FORCE_RANK_SQUADTEAML,NUM_FORCE_POWERS+SK_SQUADTEAML,0,qfalse,0},
	{3,UI_FORCE_RANK_RADAR,NUM_FORCE_POWERS+SK_RADAR,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACKD,NUM_FORCE_POWERS+SK_JETPACKD,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACKE,NUM_FORCE_POWERS+SK_JETPACKE,0,qfalse,0},
	{3,UI_FORCE_RANK_JETPACKF,NUM_FORCE_POWERS+SK_JETPACKF,0,qfalse,0},	
	{3,UI_FORCE_RANK_SPECIALCHARACTER,NUM_FORCE_POWERS+SK_SPECIALCHARACTER,0,qfalse,0},
	{3,UI_FORCE_RANK_SPECIALCHARACTERB,NUM_FORCE_POWERS+SK_SPECIALCHARACTERB,0,qfalse,0},
	//Add new skills here
};

char *forcepowerDesc[NUM_FORCE_POWERS] = 
{
"@MENUS_OF_EFFECT_JEDI_ONLY_NEFFECT",
"@MENUS_DURATION_IMMEDIATE_NAREA",
"@MENUS_DURATION_5_SECONDS_NAREA",
"@MENUS_DURATION_INSTANTANEOUS",
"@MENUS_INSTANTANEOUS_EFFECT_NAREA",
"@MENUS_DURATION_VARIABLE_20",
"@MENUS_DURATION_INSTANTANEOUS_NAREA",
"@MENUS_OF_EFFECT_LIVING_PERSONS",
"@MENUS_DURATION_VARIABLE_10",
"@MENUS_DURATION_VARIABLE_NAREA",
"@MENUS_DURATION_CONTINUOUS_NAREA",
"@MENUS_OF_EFFECT_JEDI_ALLIES_NEFFECT",
"@MENUS_EFFECT_JEDI_ALLIES_NEFFECT",
"@MENUS_VARIABLE_NAREA_OF_EFFECT",
"@MENUS_EFFECT_NAREA_OF_EFFECT",
"@SP_INGAME_FORCE_SABER_OFFENSE_DESC",
"@SP_INGAME_FORCE_SABER_DEFENSE_DESC",
"@SP_INGAME_FORCE_SABER_THROW_DESC"
};

// Movedata Sounds
enum
{
	MDS_NONE = 0,
	MDS_FORCE_JUMP,
	MDS_ROLL,
	MDS_SABER,
	MDS_MOVE_SOUNDS_MAX
};

enum
{
	MD_ACROBATICS = 0,
	MD_SINGLE_FAST,
	MD_SINGLE_MEDIUM,
	MD_SINGLE_STRONG,
	MD_DUAL_SABERS,
	MD_SABER_STAFF,
	MD_MOVE_TITLE_MAX
} ;

// Some hard coded badness
// At some point maybe this should be externalized to a .dat file
char *datapadMoveTitleData[MD_MOVE_TITLE_MAX] =
{
"@MENUS_ACROBATICS",
"@MENUS_SINGLE_FAST",
"@MENUS_SINGLE_MEDIUM",
"@MENUS_SINGLE_STRONG",
"@MENUS_DUAL_SABERS",
"@MENUS_SABER_STAFF",
};

char *datapadMoveTitleBaseAnims[MD_MOVE_TITLE_MAX] =
{
"BOTH_RUN1",
"BOTH_SABERFAST_STANCE",
"BOTH_STAND2",
"BOTH_SABERSLOW_STANCE",
"BOTH_SABERDUAL_STANCE",
"BOTH_SABERSTAFF_STANCE",
};

#define MAX_MOVES 16

typedef struct 
{
	char	*title;	
	char	*desc;	
	char	*anim;
	short	sound;
} datpadmovedata_t;

static datpadmovedata_t datapadMoveData[MD_MOVE_TITLE_MAX][MAX_MOVES] = 
{
	{
// Acrobatics
{"@MENUS_FORCE_JUMP1",				"@MENUS_FORCE_JUMP1_DESC",			"BOTH_FORCEJUMP1",				MDS_FORCE_JUMP},
{"@MENUS_FORCE_FLIP",				"@MENUS_FORCE_FLIP_DESC",			"BOTH_FLIP_F",					MDS_FORCE_JUMP},
{"@MENUS_ROLL",						"@MENUS_ROLL_DESC",					"BOTH_ROLL_F",					MDS_ROLL},
{"@MENUS_BACKFLIP_OFF_WALL",			"@MENUS_BACKFLIP_OFF_WALL_DESC",	"BOTH_WALL_FLIP_BACK1",			MDS_FORCE_JUMP},
{"@MENUS_SIDEFLIP_OFF_WALL",			"@MENUS_SIDEFLIP_OFF_WALL_DESC",	"BOTH_WALL_FLIP_RIGHT",			MDS_FORCE_JUMP},
{"@MENUS_WALL_RUN",					"@MENUS_WALL_RUN_DESC",				"BOTH_WALL_RUN_RIGHT",			MDS_FORCE_JUMP},
{"@MENUS_WALL_GRAB_JUMP",			"@MENUS_WALL_GRAB_JUMP_DESC",		"BOTH_FORCEWALLREBOUND_FORWARD",MDS_FORCE_JUMP},
{"@MENUS_RUN_UP_WALL_BACKFLIP",		"@MENUS_RUN_UP_WALL_BACKFLIP_DESC",	"BOTH_FORCEWALLRUNFLIP_START",	MDS_FORCE_JUMP},
{"@MENUS_JUMPUP_FROM_KNOCKDOWN",		"@MENUS_JUMPUP_FROM_KNOCKDOWN_DESC","BOTH_KNOCKDOWN3",				MDS_NONE},
{"@MENUS_JUMPKICK_FROM_KNOCKDOWN",	"@MENUS_JUMPKICK_FROM_KNOCKDOWN_DESC","BOTH_KNOCKDOWN2",			MDS_NONE},
{"@MENUS_ROLL_FROM_KNOCKDOWN",		"@MENUS_ROLL_FROM_KNOCKDOWN_DESC",	"BOTH_KNOCKDOWN1",				MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	},
	{
//Single Saber, Fast Style
{"@MENUS_STAB_BACK",					"@MENUS_STAB_BACK_DESC",			"BOTH_A2_STABBACK1",			MDS_SABER},
{"@MENUS_LUNGE_ATTACK",				"@MENUS_LUNGE_ATTACK_DESC",			"BOTH_LUNGE2_B__T_",			MDS_SABER},
{"@MENUS_FAST_ATTACK_KATA",			"@MENUS_FAST_ATTACK_KATA_DESC",		"BOTH_A1_SPECIAL",				MDS_SABER},
{"@MENUS_ATTACK_ENEMYONGROUND",		"@MENUS_ATTACK_ENEMYONGROUND_DESC", "BOTH_STABDOWN",				MDS_FORCE_JUMP},
{"@MENUS_CARTWHEEL",					"@MENUS_CARTWHEEL_DESC",			"BOTH_ARIAL_RIGHT",				MDS_FORCE_JUMP},
{"@MENUS_BOTH_ROLL_STAB",			"@MENUS_BOTH_ROLL_STAB2_DESC",		"BOTH_ROLL_STAB",				MDS_SABER},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	},
	{

//Single Saber, Medium Style
{"@MENUS_SLASH_BACK",				"@MENUS_SLASH_BACK_DESC",			"BOTH_ATTACK_BACK",				MDS_SABER},
{"@MENUS_FLIP_ATTACK",				"@MENUS_FLIP_ATTACK_DESC",			"BOTH_JUMPFLIPSLASHDOWN1",		MDS_FORCE_JUMP},
{"@MENUS_MEDIUM_ATTACK_KATA",		"@MENUS_MEDIUM_ATTACK_KATA_DESC",	"BOTH_A2_SPECIAL",				MDS_SABER},
{"@MENUS_ATTACK_ENEMYONGROUND",		"@MENUS_ATTACK_ENEMYONGROUND_DESC", "BOTH_STABDOWN",				MDS_FORCE_JUMP},
{"@MENUS_CARTWHEEL",					"@MENUS_CARTWHEEL_DESC",			"BOTH_ARIAL_RIGHT",				MDS_FORCE_JUMP},
{"@MENUS_BOTH_ROLL_STAB",			"@MENUS_BOTH_ROLL_STAB2_DESC",		"BOTH_ROLL_STAB",				MDS_SABER},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	},
	{

//Single Saber, Strong Style
{"@MENUS_SLASH_BACK",				"@MENUS_SLASH_BACK_DESC",			"BOTH_ATTACK_BACK",				MDS_SABER},
{"@MENUS_JUMP_ATTACK",				"@MENUS_JUMP_ATTACK_DESC",			"BOTH_FORCELEAP2_T__B_",		MDS_FORCE_JUMP},
{"@MENUS_STRONG_ATTACK_KATA",		"@MENUS_STRONG_ATTACK_KATA_DESC",	"BOTH_A3_SPECIAL",				MDS_SABER},
{"@MENUS_ATTACK_ENEMYONGROUND",		"@MENUS_ATTACK_ENEMYONGROUND_DESC", "BOTH_STABDOWN",				MDS_FORCE_JUMP},
{"@MENUS_CARTWHEEL",					"@MENUS_CARTWHEEL_DESC",			"BOTH_ARIAL_RIGHT",				MDS_FORCE_JUMP},
{"@MENUS_BOTH_ROLL_STAB",			"@MENUS_BOTH_ROLL_STAB2_DESC",		"BOTH_ROLL_STAB",				MDS_SABER},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	},
	{

//Dual Sabers
{"@MENUS_SLASH_BACK",				"@MENUS_SLASH_BACK_DESC",			"BOTH_ATTACK_BACK",				MDS_SABER},
{"@MENUS_FLIP_FORWARD_ATTACK",		"@MENUS_FLIP_FORWARD_ATTACK_DESC",	"BOTH_JUMPATTACK6",				MDS_FORCE_JUMP},
{"@MENUS_DUAL_SABERS_TWIRL",			"@MENUS_DUAL_SABERS_TWIRL_DESC",	"BOTH_SPINATTACK6",				MDS_SABER},
{"@MENUS_ATTACK_ENEMYONGROUND",		"@MENUS_ATTACK_ENEMYONGROUND_DESC", "BOTH_STABDOWN_DUAL",				MDS_FORCE_JUMP},
{"@MENUS_DUAL_SABER_BARRIER",		"@MENUS_DUAL_SABER_BARRIER_DESC",	"BOTH_A6_SABERPROTECT",			MDS_SABER},
{"@MENUS_DUAL_STAB_FRONT_BACK",		"@MENUS_DUAL_STAB_FRONT_BACK_DESC", "BOTH_A6_FB",					MDS_SABER},
{"@MENUS_DUAL_STAB_LEFT_RIGHT",		"@MENUS_DUAL_STAB_LEFT_RIGHT_DESC", "BOTH_A6_LR",					MDS_SABER},
{"@MENUS_CARTWHEEL",					"@MENUS_CARTWHEEL_DESC",			"BOTH_ARIAL_RIGHT",				MDS_FORCE_JUMP},
{"@MENUS_BOTH_ROLL_STAB",			"@MENUS_BOTH_ROLL_STAB_DESC",		"BOTH_ROLL_STAB",				MDS_SABER},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	},
	{

// Saber Staff
{"@MENUS_STAB_BACK",					"@MENUS_STAB_BACK_DESC",			"BOTH_A2_STABBACK1",			MDS_SABER},
{"@MENUS_BACK_FLIP_ATTACK",			"@MENUS_BACK_FLIP_ATTACK_DESC",		"BOTH_JUMPATTACK7",				MDS_FORCE_JUMP},
{"@MENUS_SABER_STAFF_TWIRL",			"@MENUS_SABER_STAFF_TWIRL_DESC",	"BOTH_SPINATTACK7",				MDS_SABER},
{"@MENUS_ATTACK_ENEMYONGROUND",		"@MENUS_ATTACK_ENEMYONGROUND_DESC", "BOTH_STABDOWN_STAFF",			MDS_FORCE_JUMP},
{"@MENUS_SPINNING_KATA",				"@MENUS_SPINNING_KATA_DESC",		"BOTH_A7_SOULCAL",				MDS_SABER},
{"@MENUS_KICK1",						"@MENUS_KICK1_DESC",				"BOTH_A7_KICK_F",				MDS_FORCE_JUMP},
{"@MENUS_JUMP_KICK",					"@MENUS_JUMP_KICK_DESC",			"BOTH_A7_KICK_F_AIR",			MDS_FORCE_JUMP},
{"@MENUS_BUTTERFLY_ATTACK",			"@MENUS_BUTTERFLY_ATTACK_DESC",		"BOTH_BUTTERFLY_FR1",			MDS_SABER},
{"@MENUS_BOTH_ROLL_STAB",			"@MENUS_BOTH_ROLL_STAB2_DESC",		"BOTH_ROLL_STAB",				MDS_SABER},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
{NULL, NULL, NULL,	MDS_NONE},
	}
};


/*
================
vmMain

This is the only way control passes into the module.
!!! This MUST BE THE VERY FIRST FUNCTION compiled into the .qvm file !!!
================
*/
vmCvar_t  ui_debug;
vmCvar_t  ui_initialized;
vmCvar_t	ui_char_color_red;
vmCvar_t	ui_char_color_green;
vmCvar_t	ui_char_color_blue;
vmCvar_t	ui_PrecacheModels;
vmCvar_t	ui_char_anim;

void _UI_Init( qboolean );
void _UI_Shutdown( void );
void _UI_KeyEvent( int key, qboolean down );
void _UI_MouseEvent( int dx, int dy );
void _UI_Refresh( int realtime );
qboolean _UI_IsFullscreen( void );
void UI_SetSiegeTeams(void);
extern qboolean UI_SaberModelForSaber( const char *saberName, char *saberModel );
void UI_SiegeSetCvarsForClass(siegeClass_t *scl);
int UI_SiegeClassNum(siegeClass_t *scl);
//[VS2005]
//VS2005's C doesn't assume int type anymore.
void UI_UpdateCvarsForClass(const int team,const int baseClass,const int index);
//void UI_UpdateCvarsForClass(const int team,const baseClass,const int index);
//[/VS2005]
void	UI_UpdateSiegeStatusIcons(void);
void UI_ClampMaxPlayers(void);
static void UI_CheckServerName( void );
static qboolean UI_CheckPassword( void );
static void UI_JoinServer( void );

//[DynamicMemory_Sabers]
void UI_AllocMem(void **ptr, int sze);
void UI_FreeMem(void *ptr);
void UI_ReaAllocMem(void **ptr, int sze, int count);
char *UI_GetSaberHiltInfo(qboolean TwoHanded, int index);
//[/DynamicMemory_Sabers]

// Functions in BG or ui_shared
void Menu_ShowGroup (menuDef_t *menu, char *itemName, qboolean showFlag);
void Menu_ItemDisable(menuDef_t *menu, char *name,int disableFlag);
int Menu_ItemsMatchingGroup(menuDef_t *menu, const char *name);
itemDef_t *Menu_GetMatchingItemByNumber(menuDef_t *menu, int index, const char *name);

int BG_GetUIPortrait(const int team, const short classIndex, const short cntIndex);
char *BG_GetUIPortraitFile(const int team, const short classIndex, const short cntIndex);

siegeClass_t *BG_GetClassOnBaseClass(const int team, const short classIndex, const short cntIndex);


/*
 * Native module ABI/capacity signature checked by the OBP engine before the
 * module is allowed to initialise. This prevents stale DLLs from an older
 * executable or OBPS_Engine.pk3 from corrupting shared state.
 */
Q_EXPORT const char *QDECL OBP_GetModuleCompatibility( void )
{
	return OBP_MODULE_COMPATIBILITY_SIGNATURE;
}

Q_EXPORT intptr_t vmMain( int command, int arg0, intptr_t arg1, intptr_t arg2, intptr_t arg3, intptr_t arg4, intptr_t arg5, intptr_t arg6, intptr_t arg7, intptr_t arg8, intptr_t arg9, intptr_t arg10, intptr_t arg11  ) {
  //char buffer[MAX_QPATH]="";//[AutoUpdate]
	switch ( command ) {
	  case UI_GETAPIVERSION:
		  return UI_API_VERSION;

	  case UI_INIT:
		   
		  //trap_Cvar_VariableStringBuffer("fs_basepath",buffer,sizeof(buffer));
		  //system(va("%s\\openbattlefrontproject\\update.exe",buffer));//[AutoUpdate]
		  _UI_Init(arg0);
		  return 0;

	  case UI_SHUTDOWN:
		  _UI_Shutdown();
		  return 0;

	  case UI_KEY_EVENT:
		  _UI_KeyEvent( arg0, arg1 );
		  return 0;

	  case UI_MOUSE_EVENT:
		  _UI_MouseEvent( arg0, arg1 );
		  return 0;

	  case UI_REFRESH:
		  _UI_Refresh( arg0 );
		  return 0;

	  case UI_IS_FULLSCREEN:
		  return _UI_IsFullscreen();

	  case UI_SET_ACTIVE_MENU:
		  _UI_SetActiveMenu( arg0 );
		  return 0;

	  case UI_CONSOLE_COMMAND:
		  return UI_ConsoleCommand(arg0);

	  case UI_DRAW_CONNECT_SCREEN:
		  UI_DrawConnectScreen( arg0 );
		  return 0;
	  case UI_HASUNIQUECDKEY: // mod authors need to observe this
	    return qtrue; // bk010117 - change this to qfalse for mods!
	  case UI_MENU_RESET:
		  Menu_Reset();
		  return 0;
	}

	return -1;
}

siegeClassDesc_t g_UIClassDescriptions[MAX_SIEGE_CLASSES];
siegeTeam_t *siegeTeam1 = NULL;
siegeTeam_t *siegeTeam2 = NULL;
int g_UIGloballySelectedSiegeClass = -1;

//Cut down version of the stuff used in the game code
//This is just the bare essentials of what we need to load animations properly for ui ghoul2 models.
//This function doesn't need to be sync'd with the BG_ version in bg_panimate.c unless some sort of fundamental change
//is made. Just make sure the variables/functions accessed in ui_shared.c exist in both modules.
qboolean	UIPAFtextLoaded = qfalse;
animation_t	uiHumanoidAnimations[MAX_TOTALANIMATIONS]; //humanoid animations are the only ones that are statically allocated.

bgLoadedAnim_t bgAllAnims[MAX_ANIM_FILES];
int uiNumAllAnims = 1; //start off at 0, because 0 will always be assigned to humanoid.

animation_t *UI_AnimsetAlloc(void)
{
	assert (uiNumAllAnims < MAX_ANIM_FILES);
	bgAllAnims[uiNumAllAnims].anims = (animation_t *) BG_Alloc(sizeof(animation_t)*MAX_TOTALANIMATIONS);

	return bgAllAnims[uiNumAllAnims].anims;
}

//[SIEGECVARFIX]
char *siege_Str(void) {
	static int cur;
	static char strings[1024][256];
	return strings[cur++];
}

/*
===============
siege_Cvar_Set
replacement for the trap to reduce cvar usage
===============
*/
void siege_Cvar_Set(const char* cvarName, const char* value)
{
	char** tmp;
	char ui_siegeInfo[MAX_STRING_CHARS];
	int i;

	if (!ui_siegeStruct)
	{
		trap_Cvar_VariableStringBuffer("ui_siegeInfo", ui_siegeInfo, MAX_STRING_CHARS);

		// Check the return value of sscanf to ensure we successfully parsed the pointer
		if (sscanf(ui_siegeInfo, "%p", &ui_siegeStruct) != 1)
		{
			return;  // If parsing fails, exit the function early
		}

		if (!ui_siegeStruct)
			return;
	}

	for (tmp = ui_siegeStruct; *tmp; tmp += 2)
	{
		if (*tmp && !strcmp(*tmp, cvarName))  // cvar already exists, overwrite existing value
		{
			Q_strncpyz(*(tmp + 1), value, 256);  // :nervou
			return;
		}
	}

	i = tmp - ui_siegeStruct;
	ui_siegeStruct[i] = siege_Str();
	Q_strncpyz(ui_siegeStruct[i], cvarName, 256);
	ui_siegeStruct[i + 1] = siege_Str();
	Q_strncpyz(ui_siegeStruct[i + 1], value, 256);
	ui_siegeStruct[i + 2] = 0;
	return;
}


void siege_Cvar_VariableStringBuffer(char* var_name, char* buffer, int bufsize)
{
    char **tmp;
    if (bufsize <= 0) return;
    buffer[0] = 0;
    // The UI owns this array. Never sscanf a pointer into its first entry.
    for (tmp = ui_siegeStruct; tmp < ui_siegeStruct + 1022 && *tmp; tmp += 2) {
        if (!strcmp(*tmp, var_name)) {
            Q_strncpyz(buffer, *(tmp+1), bufsize);
            return;
        }
    }
    trap_Cvar_VariableStringBuffer(var_name, buffer, bufsize);
}

int siege_Cvar_VariableValue(char* var_name)
{
    char value[256];
    siege_Cvar_VariableStringBuffer(var_name, value, sizeof(value));
    return atoi(value);
}
//[/SIEGECVARFIX]

/*
======================
UI_ParseAnimationFile

Read a configuration file containing animation coutns and rates
models/players/visor/animation.cfg, etc

======================
*/
static char UIPAFtext[60000];
int UI_ParseAnimationFile(const char *filename, animation_t *animset, qboolean isHumanoid) 
{
	char		*text_p;
	int			len;
	int			i;
	char		*token;
	float		fps;
	int			skip;
	int			usedIndex = -1;
	int			nextIndex = uiNumAllAnims;

	fileHandle_t	f;
	int				animNum;

	if (!isHumanoid)
	{
		i = 1;
		while (i < uiNumAllAnims)
		{ //see if it's been loaded already
			if (!Q_stricmp(bgAllAnims[i].filename, filename))
			{
				animset = bgAllAnims[i].anims;
				return i; //alright, we already have it.
			}
			i++;
		}

		//Looks like it has not yet been loaded. Allocate space for the anim set if we need to, and continue along.
		if (!animset)
		{
			if (strstr(filename, "players/_humanoid/"))
			{ //then use the static humanoid set.
				animset = uiHumanoidAnimations;
				isHumanoid = qtrue;
				nextIndex = 0;
			}
			else
			{
				animset = UI_AnimsetAlloc();

				if (!animset)
				{
					assert(!"Anim set alloc failed!");
					return -1;
				}
			}
		}
	}
#ifdef _DEBUG
	else
	{
		assert(animset);
	}
#endif

	// load the file
	if (!UIPAFtextLoaded || !isHumanoid)
	{ //rww - We are always using the same animation config now. So only load it once.
		len = trap_FS_FOpenFile( filename, &f, FS_READ );
		if ( (len <= 0) || (len >= sizeof( UIPAFtext ) - 1) ) 
		{
			if (len > 0)
			{
				Com_Error(ERR_DROP, "%s exceeds the allowed ui-side animation buffer!", filename);
			}
			return -1;
		}

		trap_FS_Read( UIPAFtext, len, f );
		UIPAFtext[len] = 0;
		trap_FS_FCloseFile( f );
	}
	else
	{
		return 0; //humanoid index
	}

	// parse the text
	text_p = UIPAFtext;
	skip = 0;	// quiet the compiler warning

	//FIXME: have some way of playing anims backwards... negative numFrames?

	//initialize anim array so that from 0 to MAX_ANIMATIONS, set default values of 0 1 0 100
	for(i = 0; i < MAX_ANIMATIONS; i++)
	{
		animset[i].firstFrame = 0;
		animset[i].numFrames = 0;
		animset[i].loopFrames = -1;
		animset[i].frameLerp = 100;
//		animset[i].initialLerp = 100;
	}

	// read information for each frame
	while(1) 
	{
		token = COM_Parse( (const char **)(&text_p) );

		if ( !token || !token[0]) 
		{
			break;
		}

		animNum = GetIDForString(animTable, token);
		if(animNum == -1)
		{
//#ifndef FINAL_BUILD
#ifdef _DEBUG
			//Com_Printf(S_COLOR_RED"WARNING: Unknown token %s in %s\n", token, filename);
#endif
			continue;
		}

		token = COM_Parse( (const char **)(&text_p) );
		if ( !token[0] )  //[TicketFix143]
		{
			break;
		}
		animset[animNum].firstFrame = atoi( token );

		token = COM_Parse( (const char **)(&text_p) );
		if ( !token[0] )  //[TicketFix143]
		{
			break;
		}
		animset[animNum].numFrames = atoi( token );

		token = COM_Parse( (const char **)(&text_p) );
		if ( !token[0] )  //[TicketFix143]
		{
			break;
		}
		animset[animNum].loopFrames = atoi( token );

		token = COM_Parse( (const char **)(&text_p) );
		if ( !token[0] )  //[TicketFix143]
		{
			break;
		}
		fps = atof( token );
		if ( fps == 0 ) 
		{
			fps = 1;//Don't allow divide by zero error
		}
		if ( fps < 0 )
		{//backwards
			animset[animNum].frameLerp = floor(1000.0f / fps);
		}
		else
		{
			animset[animNum].frameLerp = ceil(1000.0f / fps);
		}

//		animset[animNum].initialLerp = ceil(1000.0f / fabs(fps));
	}

#ifdef _DEBUG
	//Check the array, and print the ones that have nothing in them.
	/*
	for(i = 0; i < MAX_ANIMATIONS; i++)
	{	
		if (animTable[i].name != NULL)		// This animation reference exists.
		{
			if (animset[i].firstFrame <= 0 && animset[i].numFrames <=0)
			{	// This is an empty animation reference.
				Com_Printf("***ANIMTABLE reference #%d (%s) is empty!\n", i, animTable[i].name);
			}
		}
	}
	*/
#endif // _DEBUG

	if (isHumanoid)
	{
		bgAllAnims[0].anims = animset;
		Q_strncpyz( bgAllAnims[0].filename, filename, sizeof( bgAllAnims[0].filename ) );
		UIPAFtextLoaded = qtrue;

		usedIndex = 0;
	}
	else
	{
		bgAllAnims[nextIndex].anims = animset;
		Q_strncpyz( bgAllAnims[nextIndex].filename, filename, sizeof( bgAllAnims[nextIndex].filename ) );

		usedIndex = nextIndex;

		if (nextIndex)
		{ //don't bother increasing the number if this ended up as a humanoid load.
			uiNumAllAnims++;
		}
		else
		{
			UIPAFtextLoaded = qtrue;
			usedIndex = 0;
		}
	}

	return usedIndex;
}

//menuDef_t *Menus_FindByName(const char *p);
void Menu_ShowItemByName(menuDef_t *menu, const char *p, qboolean bShow);

void UpdateForceUsed();

char holdSPString[MAX_STRING_CHARS]={0};
char holdSPString2[MAX_STRING_CHARS]={0};

uiInfo_t uiInfo;

static void UI_StartServerRefresh(qboolean full);
static void UI_StopServerRefresh( void );
static void UI_DoServerRefresh( void );
static void UI_BuildServerDisplayList(qboolean force);
static void UI_BuildServerStatus(qboolean force);
static void UI_BuildFindPlayerList(qboolean force);
static int QDECL UI_ServersQsortCompare( const void *arg1, const void *arg2 );
static int UI_MapCountByGameType(qboolean singlePlayer);
static int UI_HeadCountByColor( void );
static void UI_ParseGameInfo(const char *teamFile);
static const char *UI_SelectedMap(int index, int *actual);
static int UI_GetIndexFromSelection(int actual);
static void UI_SiegeClassCnt( const int team );


int ProcessNewUI( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6 );
int	uiSkinColor=TEAM_FREE;
int	uiHoldSkinColor=TEAM_FREE;	// Stores the skin color so that in non-team games, the player screen remembers the team you chose, in case you're coming back from the force powers screen.

#define OBP_SKIN_FACTION_TOR	0
#define OBP_SKIN_FACTION_TSE	1
#define OBP_SKIN_FACTION_CIV	2
#define OBP_SKIN_FACTION_REP	3
#define OBP_SKIN_FACTION_CIS	4
#define OBP_SKIN_FACTION_MAN	5
#define OBP_SKIN_FACTION_REB	6
#define OBP_SKIN_FACTION_EMP	7
#define OBP_SKIN_FACTION_BH		8
#define OBP_SKIN_FACTION_RES	9
#define OBP_SKIN_FACTION_FO		10
#define OBP_SKIN_FACTION_PIR	11
#define OBP_SKIN_FACTION_ALL	12
#define OBP_SKIN_FACTION_MAX	13

typedef struct obpSkinFaction_s
{
	const char *tag;
	const char *displayName;
} obpSkinFaction_t;

static const obpSkinFaction_t obpSkinFactions[OBP_SKIN_FACTION_MAX] =
{
	{ "TOR", "Old Republic"      },
	{ "TSE", "Sith Empire"       },
	{ "MAN", "Mandalorians"      },
	{ "REP", "Republic"          },
	{ "CIS", "Confederacy"       },
	{ "BH",  "Bounty Hunters"    },
	{ "REB", "Rebellion"         },
	{ "EMP", "Empire"            },
	{ "PIR", "Pirates"           },
	{ "RES", "Resistance"        },
	{ "FO",  "First Order"       },
	{ "CIV", "Civilians"         },
	{ "ALL", "ALL"               }
};

static int uiSkinFaction = OBP_SKIN_FACTION_TOR;
static unsigned int uiQ3HeadFactionBits[MAX_Q3PLAYERMODELS];
static qboolean uiSkinFactionAvailable[OBP_SKIN_FACTION_MAX];

static const serverFilter_t serverFilters[] = {
	//[SERVERFILTERS]
	// Game=All requests the standard public list; the OBP option requests
	// the protocol-34 Open Battlefront Project list. Connection validation is
	// unchanged and remains the responsibility of the normal handshake.
	{"MENUS_ALL", "" },
	{"OBP_MENUS_OPENBATTLEFRONTPROJECT", "openbattlefrontproject"},
	//[/SERVERFILTERS]
};
static const int numServerFilters = sizeof(serverFilters) / sizeof(serverFilter_t);

#define UI_JA_STANDARD_PROTOCOL 26

static int UI_ServerBrowserProtocol( void )
{
	if ( ui_serverFilterType.integer > 0 && ui_serverFilterType.integer < numServerFilters &&
		!Q_stricmp( serverFilters[ui_serverFilterType.integer].basedir, "openbattlefrontproject" ) ) {
		return (int)trap_Cvar_VariableValue( "protocol" );
	}

	return UI_JA_STANDARD_PROTOCOL;
}

static const char *skillLevels[] = {
  "SKILL1",//"I Can Win",
  "SKILL2",//"Bring It On",
  "SKILL3",//"Hurt Me Plenty",
  "SKILL4",//"Hardcore",
  "SKILL5"//"Nightmare"
};
static const int numSkillLevels = sizeof(skillLevels) / sizeof(const char*);



static const char *teamArenaGameTypes[] = {
	"Singleplayer",
	"FFA",
	"Holocron",
	"JediMaster",
	"Duel",
	"PowerDuel",
	"Cooperative",
	"Team FFA",
	"Siege",
	"CTF",
	"CTY"
};
static int const numTeamArenaGameTypes = sizeof(teamArenaGameTypes) / sizeof(const char*);



static char* netnames[] = {
	"???",
	"UDP",
	"IPX",
	NULL
};

static int gamecodetoui[] = {4,2,3,0,5,1,6};
static int uitogamecode[] = {4,6,2,3,1,5,7};

const char *UI_GetStringEdString(const char *refSection, const char *refName);

const char *UI_TeamName(int team)  {
	if (team==TEAM_RED)
		return "RED";
	else if (team==TEAM_BLUE)
		return "BLUE";
	else if (team==TEAM_SPECTATOR)
		return "SPECTATOR";
	return "FREE";
}

// returns either string or NULL for OOR...
//
static const char *GetCRDelineatedString( const char *psStripFileRef, const char *psStripStringRef, int iIndex)
{
	static char sTemp[256];
	const char *psList = UI_GetStringEdString(psStripFileRef, psStripStringRef);
	char *p;

	while (iIndex--)
	{
		psList = strchr(psList,'\n');
		if (!psList){
			return NULL;	// OOR
		}
		psList++;
	}

	Q_strncpyz( sTemp, psList, sizeof(sTemp) );	p = strchr(sTemp,'\n');
	if (p) {
		*p = '\0';
	}

	return sTemp;
}


static const char *GetMonthAbbrevString( int iMonth )
{
	const char *p = GetCRDelineatedString("MP_INGAME","MONTHS", iMonth);
	
	return p ? p : "Jan";	// sanity
}




/*
static const char *netSources[] = {
	"Local",
	"Internet",
	"Favorites"
//	"Mplayer"
};
static const int numNetSources = sizeof(netSources) / sizeof(const char*);
*/
static const int numNetSources = 3;	// now hard-entered in StringEd file
static const char *GetNetSourceString(int iSource)
{
	const char *p = GetCRDelineatedString("MP_INGAME","NET_SOURCES", iSource);

	return p ? p : "??";
}




void AssetCache() {
	int n;
	//if (Assets.textFont == NULL) {
	//}
	//Assets.background = trap_R_RegisterShaderNoMip( ASSET_BACKGROUND );
	//Com_Printf("Menu Size: %i bytes\n", sizeof(Menus));
	uiInfo.uiDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( ASSET_GRADIENTBAR );
	uiInfo.uiDC.Assets.fxBasePic = trap_R_RegisterShaderNoMip( ART_FX_BASE );
	uiInfo.uiDC.Assets.fxPic[0] = trap_R_RegisterShaderNoMip( ART_FX_RED );
	uiInfo.uiDC.Assets.fxPic[1] = trap_R_RegisterShaderNoMip( ART_FX_ORANGE );//trap_R_RegisterShaderNoMip( ART_FX_YELLOW );
	uiInfo.uiDC.Assets.fxPic[2] = trap_R_RegisterShaderNoMip( ART_FX_YELLOW );//trap_R_RegisterShaderNoMip( ART_FX_GREEN );
	uiInfo.uiDC.Assets.fxPic[3] = trap_R_RegisterShaderNoMip( ART_FX_GREEN );//trap_R_RegisterShaderNoMip( ART_FX_TEAL );
	uiInfo.uiDC.Assets.fxPic[4] = trap_R_RegisterShaderNoMip( ART_FX_BLUE );
	uiInfo.uiDC.Assets.fxPic[5] = trap_R_RegisterShaderNoMip( ART_FX_PURPLE );//trap_R_RegisterShaderNoMip( ART_FX_CYAN );
	uiInfo.uiDC.Assets.fxPic[6] = trap_R_RegisterShaderNoMip( ART_FX_WHITE );
	uiInfo.uiDC.Assets.scrollBar = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR );
	uiInfo.uiDC.Assets.scrollBarArrowDown = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWDOWN );
	uiInfo.uiDC.Assets.scrollBarArrowUp = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWUP );
	uiInfo.uiDC.Assets.scrollBarArrowLeft = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWLEFT );
	uiInfo.uiDC.Assets.scrollBarArrowRight = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWRIGHT );
	uiInfo.uiDC.Assets.scrollBarThumb = trap_R_RegisterShaderNoMip( ASSET_SCROLL_THUMB );
	uiInfo.uiDC.Assets.sliderBar = trap_R_RegisterShaderNoMip( ASSET_SLIDER_BAR );
	uiInfo.uiDC.Assets.sliderThumb = trap_R_RegisterShaderNoMip( ASSET_SLIDER_THUMB );

	// Icons for various server settings.
	uiInfo.uiDC.Assets.needPass = trap_R_RegisterShaderNoMip( "gfx/menus/needpass" );
	uiInfo.uiDC.Assets.noForce = trap_R_RegisterShaderNoMip( "gfx/menus/noforce" );
	uiInfo.uiDC.Assets.forceRestrict = trap_R_RegisterShaderNoMip( "gfx/menus/forcerestrict" );
	uiInfo.uiDC.Assets.saberOnly = trap_R_RegisterShaderNoMip( "gfx/menus/saberonly" );
	uiInfo.uiDC.Assets.trueJedi = trap_R_RegisterShaderNoMip( "gfx/menus/truejedi" );
							
	for( n = 0; n < NUM_CROSSHAIRS; n++ ) {
		uiInfo.uiDC.Assets.crosshairShader[n] = trap_R_RegisterShaderNoMip( va("gfx/2d/crosshair%c", 'a' + n ) );
	}

	uiInfo.newHighScoreSound = 0;//trap_S_RegisterSound("sound/feedback/voc_newhighscore.wav");
}

void _UI_DrawSides(float x, float y, float w, float h, float size) {
	size *= uiInfo.uiDC.xscale;
	trap_R_DrawStretchPic( x, y, size, h, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
	trap_R_DrawStretchPic( x + w - size, y, size, h, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
}

void _UI_DrawTopBottom(float x, float y, float w, float h, float size) {
	size *= uiInfo.uiDC.yscale;
	trap_R_DrawStretchPic( x, y, w, size, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
	trap_R_DrawStretchPic( x, y + h - size, w, size, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
}
/*
================
UI_DrawRect

Coordinates are 640*480 virtual values
=================
*/
void _UI_DrawRect( float x, float y, float width, float height, float size, const float *color ) {
	trap_R_SetColor( color );

  _UI_DrawTopBottom(x, y, width, height, size);
  _UI_DrawSides(x, y, width, height, size);

	trap_R_SetColor( NULL );
}

int MenuFontToHandle(int iMenuFont)
{
	switch (iMenuFont)
	{
		case 1: return uiInfo.uiDC.Assets.qhSmallFont;
		case 2: return uiInfo.uiDC.Assets.qhMediumFont;
		case 3: return uiInfo.uiDC.Assets.qhBigFont;
		case 4: return uiInfo.uiDC.Assets.qhSmall2Font;
	}

	return uiInfo.uiDC.Assets.qhMediumFont;	// 0;
}

#define UI_TEXT_COLOR_BUFFER_SIZE 4096

int Text_Width(const char *text, float scale, int iMenuFont) 
{	
	int iFontIndex = MenuFontToHandle(iMenuFont);
	char cleanText[UI_TEXT_COLOR_BUFFER_SIZE];

	Q_StripColorStrings( text, cleanText, sizeof( cleanText ) );
	return trap_R_Font_StrLenPixels(cleanText, iFontIndex, scale);
}

int Text_Height(const char *text, float scale, int iMenuFont) 
{
	int iFontIndex = MenuFontToHandle(iMenuFont);

	return trap_R_Font_HeightPixels(iFontIndex, scale);
}

void Text_Paint(float x, float y, float scale, vec4_t color, const char *text, float adjust, int limit, int style, int iMenuFont)
{
	int iStyleOR = 0;
	int iFontIndex = MenuFontToHandle(iMenuFont);
	int remainingChars = limit ? limit : -1;
	const char *segmentStart;
	const char *scan;
	float drawX = x;
	vec4_t currentColor;
	char segment[UI_TEXT_COLOR_BUFFER_SIZE];

	if ( !text ) {
		return;
	}

	//
	// kludge.. convert JK2 menu styles to SOF2 printstring ctrl codes...
	//	
	switch (style & ~STYLE_TOP_ALIGN)
	{
	case  ITEM_TEXTSTYLE_NORMAL:			iStyleOR = 0;break;					// JK2 normal text
	case  ITEM_TEXTSTYLE_BLINK:				iStyleOR = (int)STYLE_BLINK;break;		// JK2 fast blinking
	case  ITEM_TEXTSTYLE_PULSE:				iStyleOR = (int)STYLE_BLINK;break;		// JK2 slow pulsing
	case  ITEM_TEXTSTYLE_SHADOWED:			iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow
	case  ITEM_TEXTSTYLE_OUTLINED:			iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow
	case  ITEM_TEXTSTYLE_OUTLINESHADOWED:	iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow
	case  ITEM_TEXTSTYLE_SHADOWEDMORE:		iStyleOR = (int)STYLE_DROPSHADOW;break;	// JK2 drop shadow
	}

	iStyleOR |= style & STYLE_TOP_ALIGN;

	memcpy( currentColor, color, sizeof( currentColor ) );
	segmentStart = text;
	scan = text;

	while ( 1 ) {
		int colorLength = *scan ? Q_ColorStringLength( scan ) : 0;

		if ( !*scan || colorLength ) {
			int segmentLength = (int)( scan - segmentStart );

			if ( segmentLength > 0 && remainingChars != 0 ) {
				int segmentChars;
				int drawLimit;

				if ( segmentLength >= (int)sizeof( segment ) ) {
					segmentLength = sizeof( segment ) - 1;
				}

				memcpy( segment, segmentStart, segmentLength );
				segment[segmentLength] = '\0';
				segmentChars = trap_R_Font_StrLenChars( segment );
				drawLimit = remainingChars < 0 ? -1 : remainingChars;

				trap_R_Font_DrawString( (int)drawX, (int)y, segment, currentColor,
					iStyleOR | iFontIndex, drawLimit, scale );

				if ( remainingChars >= 0 ) {
					if ( segmentChars >= remainingChars ) {
						break;
					}
					remainingChars -= segmentChars;
				}

				drawX += trap_R_Font_StrLenPixels( segment, iFontIndex, scale );
			}

			if ( !*scan || remainingChars == 0 ) {
				break;
			}

			Q_ColorStringColor( scan, currentColor );
			currentColor[3] = color[3];
			scan += colorLength;
			segmentStart = scan;
			continue;
		}

		scan++;
	}
}


void Text_PaintWithCursor(float x, float y, float scale, vec4_t color, const char* text, int cursorPos, char cursor, int limit, int style, int iMenuFont)
{
	Text_Paint(x, y, scale, color, text, 0, limit, style, iMenuFont);

	// Now print the cursor as well...
	{
		char sTemp[1024];
		int iCopyCount = limit ? MIN(strlen(text), limit) : strlen(text);
		iCopyCount = MIN(iCopyCount, cursorPos);
		iCopyCount = MIN(iCopyCount, sizeof(sTemp) - 1);  // Ensure iCopyCount does not exceed sTemp size

		// Copy text into temp buffer for pixel measure...
		strncpy(sTemp, text, iCopyCount);
		sTemp[iCopyCount] = '\0';  // Null-terminate string

		{
			int iNextXpos = Text_Width(sTemp, scale, iMenuFont);

			Text_Paint(x + iNextXpos, y, scale, color, va("%c", cursor), 0, limit, style | ITEM_TEXTSTYLE_BLINK, iMenuFont);
		}
	}
}


// maxX param is initially an X limit, but is also used as feedback. 0 = text was clipped to fit within, else maxX = next pos
//
static void Text_Paint_Limit(float *maxX, float x, float y, float scale, vec4_t color, const char* text, float adjust, int limit, int iMenuFont) 
{
	// this is kinda dirty, but...
	//
	
	//float fMax = *maxX;
	int iPixelLen = Text_Width(text, scale, iMenuFont);
	if (x + iPixelLen > *maxX)
	{
		// whole text won't fit, so we need to print just the amount that does...
		//  Ok, this is slow and tacky, but only called occasionally, and it works...
		//
		char sTemp[4096]={0};	// lazy assumption
		const char *psText = text;
		char *psOut = &sTemp[0];
		char *psOutLastGood = psOut;
		unsigned int uiLetter;

		while (*psText && (x + Text_Width(sTemp, scale, iMenuFont)<=*maxX) 
			   && psOut < &sTemp[sizeof(sTemp)-1]	// sanity
				)
		{
			int iAdvanceCount;
			int colorLength = Q_ColorStringLength( psText );
			psOutLastGood = psOut;

			if ( colorLength ) {
				if ( psOut + colorLength >= &sTemp[sizeof(sTemp)] ) {
					break;
				}
				memcpy( psOut, psText, colorLength );
				psOut += colorLength;
				psText += colorLength;
				continue;
			}
			
			uiLetter = trap_AnyLanguage_ReadCharFromString(psText, &iAdvanceCount, NULL);
			psText += iAdvanceCount;

			if (uiLetter > 255)
			{
				*psOut++ = uiLetter>>8;
				*psOut++ = uiLetter&0xFF;
			}
			else
			{
				*psOut++ = uiLetter&0xFF;
			}
		}
		*psOutLastGood = '\0';

		*maxX = 0;	// feedback
		Text_Paint(x, y, scale, color, sTemp, adjust, limit, ITEM_TEXTSTYLE_NORMAL, iMenuFont);
	}
	else
	{
		// whole text fits fine, so print it all...
		//
		*maxX = x + iPixelLen;	// feedback the next position, as the caller expects		
		Text_Paint(x, y, scale, color, text, adjust, limit, ITEM_TEXTSTYLE_NORMAL, iMenuFont);
	}
}


void UI_ShowPostGame(qboolean newHigh) {
	trap_Cvar_Set ("cg_cameraOrbit", "0");
	trap_Cvar_Set("cg_thirdPerson", "0");
	trap_Cvar_Set( "sv_killserver", "1" );
	uiInfo.soundHighScore = newHigh;
  _UI_SetActiveMenu(UIMENU_POSTGAME);
}
/*
=================
_UI_Refresh
=================
*/

void UI_DrawCenteredPic(qhandle_t image, int w, int h) {
  int x, y;
  x = (SCREEN_WIDTH - w) / 2;
  y = (SCREEN_HEIGHT - h) / 2;
  UI_DrawHandlePic(x, y, w, h, image);
}

int frameCount = 0;
int startTime;

vmCvar_t	ui_rankChange;
vmCvar_t	ui_loadoutReset;
static void UI_BuildPlayerList();
//[UITweaks]
/* not used in basejka code
//char parsedFPMessage[1024];

extern int FPMessageTime;
*/
//[/UITweaks]

void Text_PaintCenter(float x, float y, float scale, vec4_t color, const char *text, float adjust, int iMenuFont);

const char *UI_GetStringEdString(const char *refSection, const char *refName)
{
	static char text[1024]={0};

	trap_SP_GetStringTextString(va("%s_%s", refSection, refName), text, sizeof(text));
	return text;
}

#define	UI_FPS_FRAMES	4
static void UI_UpdateCampaignSaves(void);
static void UI_UpdateCampaignFailure(void);
static void UI_UpdateCampaignComplete(void);

static qboolean UI_CampaignCheckpointProfilePending(void)
{
	uiClientState_t state;
	trap_GetClientState(&state);
	return state.connState == CA_ACTIVE &&
		trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER &&
		!trap_Cvar_VariableValue("ui_demoPlayback") &&
		trap_Cvar_VariableValue("ui_campaignCheckpointProfile") == 1;
}

/* A checkpoint load keeps the player in spectator while the server retains
 * the saved actor/world. The profile uses the restored skill-point allowance.
 * Consume this once before opening or painting the menu; repeated spSync and
 * Escape/reopen must preserve the selections currently being edited. */
static void UI_PrepareCheckpointProfile(void)
{
	if (!UI_CampaignCheckpointProfilePending() ||
		!trap_Cvar_VariableValue("ui_campaignCheckpointReset")) return;
	trap_Cvar_Update(&ui_rankChange);
	uiMaxRank = uiForceRank = ui_rankChange.integer;
	trap_Cvar_Set("ui_campaignCheckpointReset", "0");
	trap_Cvar_Set("ui_loadoutReset", "0");
	ui_loadoutReset.integer = 0;
	UI_ReloadCheckpointLoadout();
}

static void UI_UpdateCheckpointProfile(void)
{
	if (!UI_CampaignCheckpointProfilePending()) return;
	UI_PrepareCheckpointProfile();
	/* Match Restart Mission's spectator flow. Escape and the ordinary ingame
	 * shell own navigation while the world continues. The player remains a
	 * spectator until an explicit Join. Do not reopen a profile-only menu after closing
	 * settings, character, saber or skill pages. */
}

/* The UI loads before cgame receives obpmapreset on an initial connection.
 * Clear the profile before menu initialization as well as on map_restart.
 * A normal in-game vid_restart initializes the UI in CA_ACTIVE, so it keeps
 * this map's selections. Saved games and demo playback also keep their profile. */
static qboolean UI_InitMapLoadout(qboolean inGameLoad)
{
	uiClientState_t state;

	if (!inGameLoad)
	{
		return qfalse;
	}
	if (trap_Cvar_VariableValue("g_campaignLoading") ||
		trap_Cvar_VariableValue("ui_demoPlayback"))
	{
		trap_Cvar_Set("ui_loadoutReset", "0");
		ui_loadoutReset.integer = 0;
		return qfalse;
	}
	trap_GetClientState(&state);
	if (state.connState != CA_LOADING)
	{
		return qfalse;
	}
	trap_Cvar_Set("ui_loadoutReset", "0");
	ui_loadoutReset.integer = 0;
	UI_ResetMapLoadout();
	return qtrue;
}

// Only the Siege Mission panel is affected. Its authored mappos values are
// in the original map canvas (90,42,180,348); translate to the right panel.
static void UI_SiegeMissionImage(menuDef_t *menu, const char *itemName, const char *cvarName, const char *positionCvar)
{
	itemDef_t *item = Menu_FindItemByName(menu, itemName);
	char path[MAX_QPATH], position[128], extra;
	float x, y, w, h;
	qhandle_t shader = 0;
	if (!item) return;
	trap_Cvar_VariableStringBuffer(cvarName, path, sizeof(path));
	if (path[0] && Q_stricmp(path, "UNSPECIFIED")) shader = trap_R_RegisterShaderNoMip(path);
	if (positionCvar) {
		itemDef_t *map = Menu_FindItemByName(menu, "mappic");
		trap_Cvar_VariableStringBuffer(positionCvar, position, sizeof(position));
		if (!map || !map->window.background || sscanf(position, "%f %f %f %f %c", &x, &y, &w, &h, &extra) != 4 ||
			!(x >= 90 && y >= 42 && w > 0 && h > 0 && x+w <= 270 && y+h <= 390)) shader = 0;
		else {
			item->window.rectClient.x = map->window.rectClient.x + (x - 90) * map->window.rectClient.w / 180;
			item->window.rectClient.y = map->window.rectClient.y + (y - 42) * map->window.rectClient.h / 348;
			item->window.rectClient.w = w * map->window.rectClient.w / 180;
			item->window.rectClient.h = h * map->window.rectClient.h / 348;
			item->window.rect = item->window.rectClient;
			item->window.rect.x += menu->window.rect.x + (menu->window.border ? menu->window.borderSize : 0);
			item->window.rect.y += menu->window.rect.y + (menu->window.border ? menu->window.borderSize : 0);
		}
	}
	item->window.background = shader;
	item->window.style = shader ? WINDOW_STYLE_SHADER : WINDOW_STYLE_EMPTY;
	// No default white/missing texture, including when an action later shows it.
	item->window.border = shader && !positionCvar ? WINDOW_BORDER_FULL : 0;
}

static void UI_RefreshSiegeMission(void)
{
	static menuDef_t *lastMenu;
	static int lastRevision = -1;
	menuDef_t *menu = Menus_FindByName("ingame_siegeobjectives");
	int i, revision;
	if (!menu || !(menu->window.flags & WINDOW_VISIBLE) || (int)trap_Cvar_VariableValue("g_gametype") != GT_SIEGE) {
		lastMenu = NULL; return;
	}
	revision = (int)trap_Cvar_VariableValue("ui_siegeMissionRevision");
	if (lastMenu == menu && lastRevision == revision) return;
	lastMenu = menu; lastRevision = revision;
	UI_SiegeMissionImage(menu, "mappic", "siege_mapgraphic", NULL);
	UI_SiegeMissionImage(menu, "primepic", "siege_primobj_gfx", NULL);
	UI_SiegeMissionImage(menu, "primeicon", "siege_primobj_mapicon", "siege_primobj_mappos");
	for (i = 0; i < 7; ++i) {
		char item[MAX_QPATH], cvar[MAX_QPATH], pos[MAX_QPATH];
		Com_sprintf(item, sizeof(item), "secondpic%c", 'A'+i);
		Com_sprintf(cvar, sizeof(cvar), "siege_objective%d_gfx", i+1);
		UI_SiegeMissionImage(menu, item, cvar, NULL);
		Com_sprintf(item, sizeof(item), "secondicon%c", 'A'+i);
		Com_sprintf(cvar, sizeof(cvar), "siege_objective%d_mapicon", i+1);
		Com_sprintf(pos, sizeof(pos), "siege_objective%d_mappos", i+1);
		UI_SiegeMissionImage(menu, item, cvar, pos);
	}
}

// Implemented in ui_shared.c; unlike focus, visibility survives page changes.
extern int Display_VisibleMenuCount(void);

// Keep a single pause request for the entire in-game menu session.
static qboolean ui_menuPauseRequested = qfalse;

static qboolean UI_CampaignWorldMustRemainLive(void)
{
    uiClientState_t state;
    trap_GetClientState(&state);
    if (state.connState != CA_ACTIVE ||
        !BG_IsCooperativeGametype((int)trap_Cvar_VariableValue("g_gametype")) ||
        trap_Cvar_VariableValue("ui_demoPlayback")) return qfalse;
    // Preserve actual campaign pre-join/checkpoint flow and cinematics.
    // Merely opening character, saber, skill or class menus is not a cinematic.
    return trap_Cvar_VariableValue("g_campaignProfileSelecting") ||
        trap_Cvar_VariableValue("ui_myteam") == TEAM_SPECTATOR ||
        UI_CampaignCheckpointProfilePending() ||
        trap_Cvar_VariableValue("cg_campaignCinematic") ||
        trap_Cvar_VariableValue("g_campaignVideo");
}

static void UI_RequestMenuPause(qboolean requested)
{
    ui_menuPauseRequested = requested;
    trap_Cvar_Set("cl_paused", requested && !UI_CampaignWorldMustRemainLive() ? "1" : "0");
}

static void UI_SyncMenuPause(void)
{
    uiClientState_t state;
    const qboolean paused = trap_Cvar_VariableValue("cl_paused") != 0;

    if (ui_menuPauseRequested) {
        trap_GetClientState(&state);
        if (state.connState != CA_ACTIVE || !(trap_Key_GetCatcher() & KEYCATCH_UI) ||
            !Display_VisibleMenuCount()) {
            UI_RequestMenuPause(qfalse);
            return;
        }
    }

    // Real campaign presentation must remain live, including if Escape
    // was opened before the cinematic/pre-join state was published.
    if (UI_CampaignWorldMustRemainLive()) {
        if (paused) trap_Cvar_Set("cl_paused", "0");
        return;
    }
    if (!ui_menuPauseRequested) return;

    // Restore the same pause request after any in-session page transition.
    // SV_CheckPaused still decides whether the local server may actually pause.
    if (!paused) trap_Cvar_Set("cl_paused", "1");
}

void _UI_Refresh( int realtime )
{
	static int index;
	static int	previousTimes[UI_FPS_FRAMES];

	//if ( !( trap_Key_GetCatcher() & KEYCATCH_UI ) ) {
	//	return;
	//}

	trap_G2API_SetTime(realtime, 0);
	trap_G2API_SetTime(realtime, 1);
	//ghoul2 timer must be explicitly updated during ui rendering.

	uiInfo.uiDC.frameTime = realtime - uiInfo.uiDC.realTime;
	uiInfo.uiDC.realTime = realtime;

	previousTimes[index % UI_FPS_FRAMES] = uiInfo.uiDC.frameTime;
	index++;
	if ( index > UI_FPS_FRAMES ) {
		int i, total;
		// average multiple frames together to smooth changes out a bit
		total = 0;
		for ( i = 0 ; i < UI_FPS_FRAMES ; i++ ) {
			total += previousTimes[i];
		}
		if ( !total ) {
			total = 1;
		}
		uiInfo.uiDC.FPS = 1000 * UI_FPS_FRAMES / total;
	}



	UI_UpdateCvars();
	UI_UpdateCheckpointProfile();
	UI_SyncMenuPause();

	/* cgame raises this once when a human client enters a new map or
	 * map_restart. map_restart does not necessarily recreate the UI VM, so the
	 * old uiRank[] array must be explicitly rebuilt from the cleared cvar. */
	if (ui_loadoutReset.integer)
	{
		trap_Cvar_Set("ui_loadoutReset", "0");
		ui_loadoutReset.integer = 0;
		if (!UI_CampaignCheckpointProfilePending() && !trap_Cvar_VariableValue("g_campaignLoading"))
			UI_ResetMapLoadout();
	}

	if (Menu_Count() > 0) {
		UI_UpdateCampaignSaves();
		UI_UpdateCampaignFailure();
		UI_UpdateCampaignComplete();
		UI_RefreshSiegeMission();
		// paint all the menus
		Menu_PaintAll();
		// refresh server browser list
		UI_DoServerRefresh();
		// refresh server status
		UI_BuildServerStatus(qfalse);
		// refresh find player list
		UI_BuildFindPlayerList(qfalse);
	} 
	// draw cursor
	UI_SetColor( NULL );
	if (Menu_Count() > 0) {
		uiClientState_t	cstate;
		trap_GetClientState( &cstate );
		if(cstate.connState <= CA_DISCONNECTED || cstate.connState >= CA_ACTIVE) {
			UI_DrawHandlePic( uiInfo.uiDC.cursorx, uiInfo.uiDC.cursory, 48, 48, uiInfo.uiDC.Assets.cursor);
		}
	}

#ifndef NDEBUG
	if (uiInfo.uiDC.debug)
	{
		// cursor coordinates
		//FIXME
		//UI_DrawString( 0, 0, va("(%d,%d)",uis.cursorx,uis.cursory), UI_LEFT|UI_SMALLFONT, colorRed );
	}
#endif

	//[ExpSys]
	//only do this stuff when the your point total has changed.
	if (ui_rankChange.integer != uiMaxRank)
	//if (ui_rankChange.integer)
	//[/ExpSys]
	{

		//if (uiMaxRank > ui_rankChange.integer)
		{
			uiMaxRank = ui_rankChange.integer;
			uiForceRank = uiMaxRank;

			/*
			while (x < NUM_FORCE_POWERS)
			{
				//For now just go ahead and clear force powers upon rank change
				uiRank[x].uiForcePowersRank = 0;
				x++;
			}
			uiRank[FP_LEVITATION].uiForcePowersRank = 1;
			uiForceUsed = 0;
			*/

			//Use BG_LegalizedForcePowers and transfer the result into the UI force settings
			UI_ReadLegalForce();
		}
	char info[MAX_INFO_VALUE];
	int wDisable = 0;
	int	gametype = 0;

	info[0] = '\0';
	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));

	if (gametype == GT_DUEL || gametype == GT_POWERDUEL)
	{
		wDisable = atoi(Info_ValueForKey(info, "g_duelWeaponDisable"));
	}
	else
	{
		wDisable = atoi(Info_ValueForKey(info, "g_weaponDisable"));
	}	
	if ( wDisable == WP_SABERSONLY )
	{
		if (ui_freeSaber.integer && uiRank[FP_SABER_OFFENSE].uiForcePowersRank < 1)
		{
			uiRank[FP_SABER_OFFENSE].uiForcePowersRank = 1;
		}
		if (ui_freeSaber.integer && uiRank[FP_SABER_DEFENSE].uiForcePowersRank < 1)
		{
			uiRank[FP_SABER_DEFENSE].uiForcePowersRank = 1;
		}
	}

		//[ExpSys]
		//ui_rankChange is now treated like a variable rather than a message sender
		//trap_Cvar_Set("ui_rankChange", "0");
		//[/ExpSys]

		//remember to update the force power count after changing the max rank
		UpdateForceUsed();
	}

	if (ui_freeSaber.integer)
	{
//		bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = 0;
//		bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = 0;
	}
	else
	{
		//[ExpSys]
		//use defines since we're tweaking these values for the experience system.
		bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = SABER_OFFENSE_L1;
		bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = SABER_DEFENSE_L1;
		//bgForcePowerCost[FP_SABER_OFFENSE][FORCE_LEVEL_1] = 1;
		//bgForcePowerCost[FP_SABER_DEFENSE][FORCE_LEVEL_1] = 1;
		//[/ExpSys]
	}

	/*
	if (parsedFPMessage[0] && FPMessageTime > realtime)
	{
		vec4_t txtCol;
		int txtStyle = ITEM_TEXTSTYLE_SHADOWED;

		if ((FPMessageTime - realtime) < 2000)
		{
			txtCol[0] = colorWhite[0];
			txtCol[1] = colorWhite[1];
			txtCol[2] = colorWhite[2];
			txtCol[3] = (((float)FPMessageTime - (float)realtime)/2000);

			txtStyle = 0;
		}
		else
		{
			txtCol[0] = colorWhite[0];
			txtCol[1] = colorWhite[1];
			txtCol[2] = colorWhite[2];
			txtCol[3] = colorWhite[3];
		}

		Text_Paint(10, 0, 1, txtCol, parsedFPMessage, 0, 1024, txtStyle, FONT_MEDIUM);
	}
	*/
	//For now, don't bother.
}

/*
=================
_UI_Shutdown
=================
*/
void UI_CleanupGhoul2(void);

//[DynamicMemory_Sabers]
void UI_FreeSabers(void);
//[/DynamicMemory_Sabers]

void _UI_Shutdown( void ) {
	trap_LAN_SaveCachedServers();
	UI_CleanupGhoul2();

	//[DynamicMemory_Sabers]
	UI_FreeSabers();
	//[/DynamicMemory_Sabers]
}

char *defaultMenu = NULL;

char *GetMenuBuffer(const char *filename) {
	int	len;
	fileHandle_t	f;
	static char buf[MAX_MENUFILE];

	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( !f ) {
		trap_Print( va( S_COLOR_RED "menu file not found: %s, using default\n", filename ) );
		return defaultMenu;
	}
	if ( len >= MAX_MENUFILE ) {
		trap_Print( va( S_COLOR_RED "menu file too large: %s is %i, max allowed is %i", filename, len, MAX_MENUFILE ) );
		trap_FS_FCloseFile( f );
		return defaultMenu;
	}

	trap_FS_Read( buf, len, f );
	buf[len] = 0;
	trap_FS_FCloseFile( f );
	//COM_Compress(buf);
  return buf;

}

qboolean Asset_Parse(int handle) {
	pc_token_t token;

	if (!trap_PC_ReadToken(handle, &token))
		return qfalse;
	if (Q_stricmp(token.string, "{") != 0) {
		return qfalse;
	}
    
	while ( 1 ) {

		memset(&token, 0, sizeof(pc_token_t));

		if (!trap_PC_ReadToken(handle, &token))
			return qfalse;

		if (Q_stricmp(token.string, "}") == 0) {
			return qtrue;
		}

		// font
		if (Q_stricmp(token.string, "font") == 0) {
			int pointSize;
			if (!trap_PC_ReadToken(handle, &token) || !PC_Int_Parse(handle,&pointSize)) {
				return qfalse;
			}			
			//trap_R_RegisterFont(tempStr, pointSize, &uiInfo.uiDC.Assets.textFont);
			uiInfo.uiDC.Assets.qhMediumFont = trap_R_RegisterFont(token.string);
			uiInfo.uiDC.Assets.fontRegistered = qtrue;
			continue;
		}

		if (Q_stricmp(token.string, "smallFont") == 0) {
			int pointSize;
			if (!trap_PC_ReadToken(handle, &token) || !PC_Int_Parse(handle,&pointSize)) {
				return qfalse;
			}
			//trap_R_RegisterFont(token, pointSize, &uiInfo.uiDC.Assets.smallFont);
			uiInfo.uiDC.Assets.qhSmallFont = trap_R_RegisterFont(token.string);
			continue;
		}

		if (Q_stricmp(token.string, "small2Font") == 0) {
			int pointSize;
			if (!trap_PC_ReadToken(handle, &token) || !PC_Int_Parse(handle,&pointSize)) {
				return qfalse;
			}
			//trap_R_RegisterFont(token, pointSize, &uiInfo.uiDC.Assets.smallFont);
			uiInfo.uiDC.Assets.qhSmall2Font = trap_R_RegisterFont(token.string);
			continue;
		}

		if (Q_stricmp(token.string, "bigFont") == 0) {
			int pointSize;
			if (!trap_PC_ReadToken(handle, &token) || !PC_Int_Parse(handle,&pointSize)) {
				return qfalse;
			}
			//trap_R_RegisterFont(token, pointSize, &uiInfo.uiDC.Assets.bigFont);
			uiInfo.uiDC.Assets.qhBigFont = trap_R_RegisterFont(token.string);
			continue;
		}

		if (Q_stricmp(token.string, "cursor") == 0) 
		{
			if (!PC_String_Parse(handle, &uiInfo.uiDC.Assets.cursorStr))
			{
				Com_Printf(S_COLOR_YELLOW,"Bad 1st parameter for keyword 'cursor'");
				return qfalse;
			}
			uiInfo.uiDC.Assets.cursor = trap_R_RegisterShaderNoMip( uiInfo.uiDC.Assets.cursorStr);
			continue;
		}

		// gradientbar
		if (Q_stricmp(token.string, "gradientbar") == 0) {
			if (!trap_PC_ReadToken(handle, &token)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.gradientBar = trap_R_RegisterShaderNoMip(token.string);
			continue;
		}

		// enterMenuSound
		if (Q_stricmp(token.string, "menuEnterSound") == 0) {
			if (!trap_PC_ReadToken(handle, &token)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuEnterSound = trap_S_RegisterSound( token.string );
			continue;
		}

		// exitMenuSound
		if (Q_stricmp(token.string, "menuExitSound") == 0) {
			if (!trap_PC_ReadToken(handle, &token)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuExitSound = trap_S_RegisterSound( token.string );
			continue;
		}

		// itemFocusSound
		if (Q_stricmp(token.string, "itemFocusSound") == 0) {
			if (!trap_PC_ReadToken(handle, &token)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.itemFocusSound = trap_S_RegisterSound( token.string );
			continue;
		}

		// menuBuzzSound
		if (Q_stricmp(token.string, "menuBuzzSound") == 0) {
			if (!trap_PC_ReadToken(handle, &token)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuBuzzSound = trap_S_RegisterSound( token.string );
			continue;
		}

		if (Q_stricmp(token.string, "fadeClamp") == 0) {
			if (!PC_Float_Parse(handle, &uiInfo.uiDC.Assets.fadeClamp)) {
				return qfalse;
			}
			continue;
		}

		if (Q_stricmp(token.string, "fadeCycle") == 0) {
			if (!PC_Int_Parse(handle, &uiInfo.uiDC.Assets.fadeCycle)) {
				return qfalse;
			}
			continue;
		}

		if (Q_stricmp(token.string, "fadeAmount") == 0) {
			if (!PC_Float_Parse(handle, &uiInfo.uiDC.Assets.fadeAmount)) {
				return qfalse;
			}
			continue;
		}

		if (Q_stricmp(token.string, "shadowX") == 0) {
			if (!PC_Float_Parse(handle, &uiInfo.uiDC.Assets.shadowX)) {
				return qfalse;
			}
			continue;
		}

		if (Q_stricmp(token.string, "shadowY") == 0) {
			if (!PC_Float_Parse(handle, &uiInfo.uiDC.Assets.shadowY)) {
				return qfalse;
			}
			continue;
		}

		if (Q_stricmp(token.string, "shadowColor") == 0) {
			if (!PC_Color_Parse(handle, &uiInfo.uiDC.Assets.shadowColor)) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.shadowFadeClamp = uiInfo.uiDC.Assets.shadowColor[3];
			continue;
		}

		if (Q_stricmp(token.string, "moveRollSound") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.moveRollSound = trap_S_RegisterSound( token.string );
			}
			continue;
		}

		if (Q_stricmp(token.string, "moveJumpSound") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.moveJumpSound = trap_S_RegisterSound( token.string );
			}

			continue;
		}
		if (Q_stricmp(token.string, "datapadmoveSaberSound1") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound1 = trap_S_RegisterSound( token.string );
			}

			continue;
		}

		if (Q_stricmp(token.string, "datapadmoveSaberSound2") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound2 = trap_S_RegisterSound( token.string );
			}

			continue;
		}

		if (Q_stricmp(token.string, "datapadmoveSaberSound3") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound3 = trap_S_RegisterSound( token.string );
			}

			continue;
		}

		if (Q_stricmp(token.string, "datapadmoveSaberSound4") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound4 = trap_S_RegisterSound( token.string );
			}

			continue;
		}

		if (Q_stricmp(token.string, "datapadmoveSaberSound5") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound5 = trap_S_RegisterSound( token.string );
			}

			continue;
		}

		if (Q_stricmp(token.string, "datapadmoveSaberSound6") == 0) 
		{
			if (trap_PC_ReadToken(handle,&token))
			{
				uiInfo.uiDC.Assets.datapadmoveSaberSound6 = trap_S_RegisterSound( token.string );
			}

			continue;
		}


		// precaching various sound files used in the menus
		if (Q_stricmp(token.string, "precacheSound") == 0)
		{
			const char *tempStr;
			if (PC_Script_Parse(handle, &tempStr)) 
			{
				char *soundFile;
				do
				{
					soundFile = COM_ParseExt(&tempStr, qfalse);	
					if (soundFile[0] != 0 && soundFile[0] != ';') {
						trap_S_RegisterSound( soundFile);
					}
				} while (soundFile[0]);
			}
			continue;
		}
	}
	return qfalse;
}


void UI_Report() {
  String_Report();
  //Font_Report();

}

void UI_ParseMenu(const char *menuFile) {
	int handle;
	pc_token_t token;

	//Com_Printf("Parsing menu file: %s\n", menuFile);

	handle = trap_PC_LoadSource(menuFile);
	if (!handle) {
		return;
	}

	while ( 1 ) {
		memset(&token, 0, sizeof(pc_token_t));
		if (!trap_PC_ReadToken( handle, &token )) {
			break;
		}

		//if ( Q_stricmp( token, "{" ) ) {
		//	Com_Printf( "Missing { in menu file\n" );
		//	break;
		//}

		//if ( menuCount == MAX_MENUS ) {
		//	Com_Printf( "Too many menus!\n" );
		//	break;
		//}

		if ( token.string[0] == '}' ) {
			break;
		}

		if (Q_stricmp(token.string, "assetGlobalDef") == 0) {
			if (Asset_Parse(handle)) {
				continue;
			} else {
				break;
			}
		}

		if (Q_stricmp(token.string, "menudef") == 0) {
			// start a new menu
			Menu_New(handle);
		}
	}
	trap_PC_FreeSource(handle);
}


//[CoOp]
void UI_LoadSingleMenuFile(const char *menuFile)
{//load in a single menu file
	trap_PC_LoadGlobalDefines ( "ui/jamp/menudef.h" );	//Load globaldefines for parsing.
	UI_ParseMenu(menuFile);
	trap_PC_RemoveAllGlobalDefines ( );  //Close globaldefines.
}
//[/CoOp]


qboolean Load_Menu(int handle) {
	pc_token_t token;

	if (!trap_PC_ReadToken(handle, &token))
		return qfalse;
	if (token.string[0] != '{') {
		return qfalse;
	}

	while ( 1 ) {

		if (!trap_PC_ReadToken(handle, &token))
			return qfalse;
    
		if ( token.string[0] == 0 ) {
			return qfalse;
		}

		if ( token.string[0] == '}' ) {
			return qtrue;
		}

		UI_ParseMenu(token.string); 
	}
	return qfalse;
}

void UI_LoadMenus(const char *menuFile, qboolean reset) {
	pc_token_t token;
	int handle;
	int start;

	start = trap_Milliseconds();

	trap_PC_LoadGlobalDefines ( "ui/jamp/menudef.h" );

	handle = trap_PC_LoadSource( menuFile );
	if (!handle) {
		Com_Printf( S_COLOR_YELLOW "menu file not found: %s, using default\n", menuFile );
		handle = trap_PC_LoadSource( "ui/jampmenus.txt" );
		
		if (!handle) {
			trap_Error( va( S_COLOR_RED "default menu file not found: ui/menus.txt, unable to continue!\n", menuFile ) );
			
		}
		
	}

	if (reset) {
		Menu_Reset();
	}

	while ( 1 ) {
		if (!trap_PC_ReadToken(handle, &token))
			break;
		if( token.string[0] == 0 || token.string[0] == '}') {
			break;
		}

		if ( token.string[0] == '}' ) {
			break;
		}

		if (Q_stricmp(token.string, "loadmenu") == 0) {
			if (Load_Menu(handle)) {
				continue;
			} else {
				break;
			}
		}
	}

//	Com_Printf("UI menu load time = %d milli seconds\n", trap_Milliseconds() - start);

	trap_PC_FreeSource( handle );

	trap_PC_RemoveAllGlobalDefines ( );
}

void UI_Load() {
	char *menuSet;
	char lastName[1024];
	menuDef_t *menu = Menu_GetFocused();

	if (menu && menu->window.name) {
		Q_strncpyz( lastName, menu->window.name, sizeof(lastName) );	}
	else
	{
		lastName[0] = 0;
	}

	if (uiInfo.inGameLoad)
	{
		menuSet= "ui/jampingame.txt";
	}
	else
	{
		menuSet= UI_Cvar_VariableString("ui_menuFilesMP");
	}
	if (menuSet == NULL || menuSet[0] == '\0') {
		menuSet = "ui/jampmenus.txt";
	}

	String_Init();

#ifdef PRE_RELEASE_TADEMO
	UI_ParseGameInfo("demogameinfo.txt");
#else
	UI_ParseGameInfo("ui/jamp/gameinfo.txt");
#endif
	UI_LoadArenas();
	UI_LoadBots();

	UI_LoadMenus(menuSet, qtrue);
	Menus_CloseAll();
	Menus_ActivateByName(lastName);

}

static const char *handicapValues[] = {"None","95","90","85","80","75","70","65","60","55","50","45","40","35","30","25","20","15","10","5",NULL};

static void UI_DrawHandicap(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  int i, h;

  h = Com_Clamp( 5, 100, trap_Cvar_VariableValue("handicap") );
  i = 20 - h / 5;

  Text_Paint(rect->x, rect->y, scale, color, handicapValues[i], 0, 0, textStyle, iMenuFont);
}

static void UI_DrawClanName(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  Text_Paint(rect->x, rect->y, scale, color, UI_Cvar_VariableString("ui_teamName"), 0, 0, textStyle, iMenuFont);
}


static void UI_SetCapFragLimits(qboolean uiVars) {
	int cap = 5;
	int frag = 10;

	if (uiVars) {
		trap_Cvar_Set("ui_captureLimit", va("%d", cap));
		trap_Cvar_Set("ui_fragLimit", va("%d", frag));
	} else {
		trap_Cvar_Set("capturelimit", va("%d", cap));
		trap_Cvar_Set("fraglimit", va("%d", frag));
	}
}

/* Multiplayer selector indices are independent of the network gametype enum.
 * Singleplayer has no entry in gameinfo.txt and is launched only by New Game. */
static int UI_GameTypeIndexForEnum(int gametype)
{
	int i;
	for (i = 0; i < uiInfo.numGameTypes; i++) {
		if (uiInfo.gameTypes[i].gtEnum == gametype) {
			return i;
		}
	}
	return -1;
}

/* These temporary launch overrides must not become the next multiplayer
 * server's settings after returning from a one-player game. */
static void UI_SaveMultiplayerSettings(void)
{
	if (!trap_Cvar_VariableValue("ui_spServerSettingsSaved")) {
		trap_Cvar_Set("ui_spSavedMaxClients", UI_Cvar_VariableString("sv_maxclients"));
		trap_Cvar_Set("ui_spSavedBotMinPlayers", UI_Cvar_VariableString("bot_minplayers"));
		trap_Cvar_Set("ui_spSavedBotEnable", UI_Cvar_VariableString("bot_enable"));
		trap_Cvar_Set("ui_spServerSettingsSaved", "1");
	}
}

static void UI_RestoreMultiplayerSettings(void)
{
	if (trap_Cvar_VariableValue("ui_spServerSettingsSaved")) {
		const int clients = (int)trap_Cvar_VariableValue("ui_spSavedMaxClients");
		trap_Cvar_Set("sv_maxclients", va("%d", (int)Com_Clamp(2, MAX_CLIENTS, clients)));
		trap_Cvar_Set("bot_minplayers", UI_Cvar_VariableString("ui_spSavedBotMinPlayers"));
		trap_Cvar_Set("bot_enable", UI_Cvar_VariableString("ui_spSavedBotEnable"));
		trap_Cvar_Set("ui_spServerSettingsSaved", "0");
	}
}

static const char* UI_GetGameTypeName(int gtEnum)
{
	switch ( gtEnum ) 
	{
	case -1:
		return UI_GetStringEdString("MENUS", "ALL");
	case GT_SINGLEPLAYER:
	{
		const char *label = UI_GetStringEdString("OBP_MENUS", "SINGLEPLAYER");
		/* Older asset packs do not define this newly separated mode. */
		return label[0] ? label : "Singleplayer";
	}
	case GT_FFA:
		return UI_GetStringEdString("MENUS", "FREE_FOR_ALL");//"Free For All";
	case GT_HOLOCRON:
		return UI_GetStringEdString("MENUS", "HOLOCRON_FFA");//"Holocron FFA";
	case GT_JEDIMASTER:
		//[OLDGAMETYPES]
		//return UI_GetStringEdString("MENUS", "SAGA");//"Jedi Master";??
		return UI_GetStringEdString("OBP_MENUS", "JEDIMASTER");//"Jedi Master";??
		//[/OLDGAMETYPES]
	case GT_COOPERATIVE:
		//[CoOp]
		return UI_GetStringEdString("OBP_MENUS", "COOP");
		//return UI_GetStringEdString("MENUS", "SAGA");//"Team FFA";
		//[/CoOp]
	case GT_DUEL:
		return UI_GetStringEdString("MENUS", "DUEL");//"Team FFA";
	case GT_POWERDUEL:
		return UI_GetStringEdString("MENUS", "POWERDUEL");//"Team FFA";
	case GT_TEAM:
		return UI_GetStringEdString("MENUS", "TEAM_FFA");//"Team FFA";
	case GT_SIEGE:
		return UI_GetStringEdString("MENUS", "SIEGE");//"Siege";
	case GT_CTF:
		return UI_GetStringEdString("MENUS", "CAPTURE_THE_FLAG");//"Capture the Flag";
	case GT_CTY:
		return UI_GetStringEdString("MENUS", "CAPTURE_THE_YSALIMARI");//"Capture the Ysalamiri";
	}
	return "Unknown";
}

/* Gametype IDs are full decimal enum values, not selector indices or a
 * single digit. Validate before using them in labels, bitsets or arrays. */
static qboolean UI_ParseGameTypeEnum(const char *text, int *gtEnum)
{
	int value = 0;
	if (!text || !text[0]) {
		return qfalse;
	}
	while (*text) {
		if (*text < '0' || *text > '9') {
			return qfalse;
		}
		value = value * 10 + (*text++ - '0');
		if (value >= GT_MAX_GAME_TYPE) {
			return qfalse;
		}
	}
	*gtEnum = value;
	return qtrue;
}

const char *UI_GetCurrentGameTypeName(void)
{
	char info[MAX_INFO_STRING] = {0};
	char gameType[MAX_CVAR_VALUE_STRING] = {0};
	const char *serverGameType;
	int gtEnum;

	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));
	serverGameType = Info_ValueForKey(info, "g_gametype");
	if (!serverGameType[0]) {
		/* A local game can open its menus before serverinfo arrives. */
		trap_Cvar_VariableStringBuffer("g_gametype", gameType, sizeof(gameType));
		serverGameType = gameType;
	}
	if (!UI_ParseGameTypeEnum(serverGameType, &gtEnum)) {
		return "Unknown";
	}
	return UI_GetGameTypeName(gtEnum);
}



// ui_gameType is a multiplayer selector index, not a gametype enum.
static void UI_DrawGameType(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) 
{
	if (ui_gameType.integer >= 0 && ui_gameType.integer < uiInfo.numGameTypes) {
		Text_Paint(rect->x, rect->y, scale, color, UI_GetGameTypeName(uiInfo.gameTypes[ui_gameType.integer].gtEnum), 0, 0, textStyle, iMenuFont);
	}
}

static void UI_DrawNetGameType(rectDef_t* rect, float scale, vec4_t color, int textStyle, int iMenuFont)
{
	// Ensure ui_netGameType.integer is within valid range before using it
	if (ui_netGameType.integer < 0 || ui_netGameType.integer >= uiInfo.numGameTypes)
	{
		ui_netGameType.integer = 0;
		ui_actualNetGameType.integer = uiInfo.numGameTypes > 0 ? uiInfo.gameTypes[0].gtEnum : GT_FFA;
		trap_Cvar_Set("ui_netGameType", "0");
		trap_Cvar_Set("ui_actualNetGameType", va("%d", ui_actualNetGameType.integer));
	}

	// Ensure the index is valid before accessing the game type name
	if (ui_netGameType.integer >= 0 && ui_netGameType.integer < uiInfo.numGameTypes)
	{
		Text_Paint(rect->x, rect->y, scale, color, UI_GetGameTypeName(uiInfo.gameTypes[ui_netGameType.integer].gtEnum), 0, 0, textStyle, iMenuFont);
	}
}


static void UI_DrawAutoSwitch(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
	int switchVal = trap_Cvar_VariableValue("cg_autoswitch");
	const char *switchString = "AUTOSWITCH1";
	const char *stripString = NULL;

	switch(switchVal)
	{
	case 2:
		switchString = "AUTOSWITCH2";
		break;
	case 3:
		switchString = "AUTOSWITCH3";
		break;
	case 0:
		switchString = "AUTOSWITCH0";
		break;
	default:
		break;
	}

	stripString = UI_GetStringEdString("MP_INGAME", (char *)switchString);

	if (stripString)
	{
		Text_Paint(rect->x, rect->y, scale, color, stripString, 0, 0, textStyle, iMenuFont);
	}
}

static void UI_DrawJoinGameType(rectDef_t* rect, float scale, vec4_t color, int textStyle, int iMenuFont)
{
	if (ui_joinGameType.integer < 0 || ui_joinGameType.integer >= uiInfo.numJoinGameTypes)
	{
		ui_joinGameType.integer = 0;
		trap_Cvar_Set("ui_joinGameType", "0");
	}

	// Ensure ui_joinGameType.integer is within the valid range
	int gameTypeIndex = ui_joinGameType.integer;
	if (gameTypeIndex >= 0 && gameTypeIndex < uiInfo.numJoinGameTypes)
	{
		Text_Paint(rect->x, rect->y, scale, color, UI_GetGameTypeName(uiInfo.joinGameTypes[gameTypeIndex].gtEnum), 0, 0, textStyle, iMenuFont);
	}
}



static int UI_TeamIndexFromName(const char *name) {
  int i;

  if (name && *name) {
    for (i = 0; i < uiInfo.teamCount; i++) {
      if (Q_stricmp(name, uiInfo.teamList[i].teamName) == 0) {
        return i;
      }
    }
  } 

  return 0;

}

// Map the (non-contiguous) UI_BLUETEAM#/UI_REDTEAM# ownerDraw IDs to a 1-based
// team member slot index.
//
// Historically the UI used a few separate numeric ranges for these ownerDraw
// IDs (1-5, 6-8, etc). This helper keeps that legacy layout while allowing us
// to extend the list without relying on brittle arithmetic hacks.
static int UI_TeamMemberDrawType(int ownerDraw, int *slot)
{
	static const int firstBlue[] = {
		UI_BLUETEAM1, UI_BLUETEAM2, UI_BLUETEAM3, UI_BLUETEAM4,
		UI_BLUETEAM5, UI_BLUETEAM6, UI_BLUETEAM7, UI_BLUETEAM8,
		UI_BLUETEAM9, UI_BLUETEAM10, UI_BLUETEAM11, UI_BLUETEAM12,
		UI_BLUETEAM13, UI_BLUETEAM14, UI_BLUETEAM15, UI_BLUETEAM16
	};
	static const int firstRed[] = {
		UI_REDTEAM1, UI_REDTEAM2, UI_REDTEAM3, UI_REDTEAM4,
		UI_REDTEAM5, UI_REDTEAM6, UI_REDTEAM7, UI_REDTEAM8,
		UI_REDTEAM9, UI_REDTEAM10, UI_REDTEAM11, UI_REDTEAM12,
		UI_REDTEAM13, UI_REDTEAM14, UI_REDTEAM15, UI_REDTEAM16
	};
	int i;

	if (ownerDraw >= UI_BLUETEAM33 && ownerDraw <= UI_REDTEAM64) {
		if (ownerDraw >= UI_REDTEAM33) {
			*slot = 33 + ownerDraw - UI_REDTEAM33;
			return UI_REDTEAM1;
		}
		*slot = 33 + ownerDraw - UI_BLUETEAM33;
		return UI_BLUETEAM1;
	}
	if (ownerDraw >= UI_BLUETEAM17 && ownerDraw <= UI_REDTEAM32) {
		if (ownerDraw >= UI_REDTEAM17) {
			*slot = 17 + ownerDraw - UI_REDTEAM17;
			return UI_REDTEAM1;
		}
		*slot = 17 + ownerDraw - UI_BLUETEAM17;
		return UI_BLUETEAM1;
	}
	if (ownerDraw >= UI_BLUETEAM1 && ownerDraw <= UI_REDTEAM16) {
		for (i = 0; i < 16; ++i) {
			if (ownerDraw == firstBlue[i] || ownerDraw == firstRed[i]) {
				*slot = i + 1;
				return ownerDraw == firstBlue[i] ? UI_BLUETEAM1 : UI_REDTEAM1;
			}
		}
	}
	return ownerDraw;
}

static void UI_DrawClanLogo(rectDef_t *rect, float scale, vec4_t color) {
  int i;
  i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
  if (i >= 0 && i < uiInfo.teamCount) {
  	trap_R_SetColor( color );

		if (uiInfo.teamList[i].teamIcon == -1) {
      uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
      uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
      uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
		}

  	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon);
    trap_R_SetColor(NULL);
  }
}

static void UI_DrawClanCinematic(rectDef_t *rect, float scale, vec4_t color) {
  int i;
  i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
  if (i >= 0 && i < uiInfo.teamCount) {

		if (uiInfo.teamList[i].cinematic >= -2) {
			if (uiInfo.teamList[i].cinematic == -1) {
				uiInfo.teamList[i].cinematic = trap_CIN_PlayCinematic(va("%s.roq", uiInfo.teamList[i].imageName), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
			}
			if (uiInfo.teamList[i].cinematic >= 0) {
			  trap_CIN_RunCinematic(uiInfo.teamList[i].cinematic);
				trap_CIN_SetExtents(uiInfo.teamList[i].cinematic, rect->x, rect->y, rect->w, rect->h);
	 			trap_CIN_DrawCinematic(uiInfo.teamList[i].cinematic);
			} else {
			  	trap_R_SetColor( color );
				UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon_Metal);
				trap_R_SetColor(NULL);
				uiInfo.teamList[i].cinematic = -2;
			}
		} else {
	  	trap_R_SetColor( color );
			UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon);
			trap_R_SetColor(NULL);
		}
	}

}

static void UI_DrawPreviewCinematic(rectDef_t *rect, float scale, vec4_t color) {
	if (uiInfo.previewMovie > -2) {
		uiInfo.previewMovie = trap_CIN_PlayCinematic(va("%s.roq", uiInfo.movieList[uiInfo.movieIndex]), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
		if (uiInfo.previewMovie >= 0) {
		  trap_CIN_RunCinematic(uiInfo.previewMovie);
			trap_CIN_SetExtents(uiInfo.previewMovie, rect->x, rect->y, rect->w, rect->h);
 			trap_CIN_DrawCinematic(uiInfo.previewMovie);
		} else {
			uiInfo.previewMovie = -2;
		}
	} 

}

static void UI_DrawSkill(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  int i;
	i = trap_Cvar_VariableValue( "g_spSkill" );
  if (i < 1 || i > numSkillLevels) {
    i = 1;
  }
  Text_Paint(rect->x, rect->y, scale, color, (char *)UI_GetStringEdString("MP_INGAME", (char *)skillLevels[i-1]),0, 0, textStyle, iMenuFont);
}


static void UI_DrawGenericNum(rectDef_t *rect, float scale, vec4_t color, int textStyle, int val, int min, int max, int type,int iMenuFont) 
{
	int i;
	char s[256];

	i = val;
	if (i < min || i > max) 
	{
		i = min;
	}

	Com_sprintf(s, sizeof(s), "%i", val);
	Text_Paint(rect->x, rect->y, scale, color, s,0, 0, textStyle, iMenuFont);
}

static void UI_DrawForceMastery(rectDef_t *rect, float scale, vec4_t color, int textStyle, int val, int min, int max, int iMenuFont)
{//racc - renders the player's current force mastery level to the screen.
	int i;
	//[ExpSys]
	int x;
	//[/ExpSys]
	char *s;

	i = val;
	if (i < min)
	{
		i = min;
	}
	//[ExpSys]
	//initialize s to make the compiler happy.  However, the below code shouldn't ever NOT set s.
	s = (char *)UI_GetStringEdString("MP_INGAME", forceMasteryLevels[0]);

	//allowing for dynamic skill point totals.  Determine rank based on the highest mastery
	//level the player has points for.
	for(x = NUM_FORCE_MASTERY_LEVELS-1; x >= 0; x--)
	{
		if(i >= forceMasteryPoints[x])
		{//we've found the highest level mastery that we have the skill points for.
			s = (char *)UI_GetStringEdString("MP_INGAME", forceMasteryLevels[x]);
			break;
		}
	}

	/* basejka code
	if (i > max)
	{
		i = max;
	}

	s = (char *)UI_GetStringEdString("MP_INGAME", forceMasteryLevels[i]);
	*/
	//[/ExpSys]
	Text_Paint(rect->x, rect->y, scale, color, s, 0, 0, textStyle, iMenuFont);
}


static const char *UI_SelectedTeamHead(int index, int *actual);

static const char *UI_SkinFactionDisplayName(int faction)
{
	if (faction < 0 || faction >= OBP_SKIN_FACTION_MAX)
	{
		faction = OBP_SKIN_FACTION_ALL;
	}

	return obpSkinFactions[faction].displayName;
}

static qboolean UI_SkinFactionAnyFactionAvailable(void)
{
	int i;

	for (i = 0; i < OBP_SKIN_FACTION_ALL; i++)
	{
		if (uiSkinFactionAvailable[i])
		{
			return qtrue;
		}
	}

	return qfalse;
}

static qboolean UI_Q3HeadMatchesSkinFaction(int index, int faction)
{
	if (index < 0 || index >= uiInfo.q3HeadCount)
	{
		return qfalse;
	}

	if (faction == OBP_SKIN_FACTION_ALL)
	{
		/* ALL is the union of all non-empty faction lists.  If no faction list
		 * has loaded yet, fall back to showing every discovered skin instead of
		 * leaving the model menu empty/broken.
		 */
		if (!UI_SkinFactionAnyFactionAvailable())
		{
			return qtrue;
		}

		return (uiQ3HeadFactionBits[index] != 0);
	}

	if (faction < 0 || faction >= OBP_SKIN_FACTION_ALL)
	{
		return qfalse;
	}

	return ((uiQ3HeadFactionBits[index] & (1u << faction)) != 0);
}

static qboolean UI_SkinFactionHasSkins(int faction)
{
	if (faction == OBP_SKIN_FACTION_ALL)
	{
		return UI_SkinFactionAnyFactionAvailable();
	}

	if (faction < 0 || faction >= OBP_SKIN_FACTION_ALL)
	{
		return qfalse;
	}

	return uiSkinFactionAvailable[faction];
}

static void UI_EnsureValidSkinFaction(void)
{
	int i;

	if (UI_SkinFactionHasSkins(uiSkinFaction))
	{
		return;
	}

	for (i = 0; i < OBP_SKIN_FACTION_MAX; i++)
	{
		if (UI_SkinFactionHasSkins(i))
		{
			uiSkinFaction = i;
			return;
		}
	}

	uiSkinFaction = OBP_SKIN_FACTION_ALL;
}

static int UI_GetSkinFactionVisibleIndexForActualHead(int actual)
{
	int i;
	int c = 0;

	if (actual < 0 || actual >= uiInfo.q3HeadCount)
	{
		return -1;
	}

	for (i = 0; i < uiInfo.q3HeadCount; i++)
	{
		if (UI_Q3HeadMatchesSkinFaction(i, uiSkinFaction))
		{
			if (i == actual)
			{
				return c;
			}
			c++;
		}
	}

	return -1;
}

static qboolean UI_SkinFaction_HandleKey(int flags, float *special, int key, int type)
{
	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER)
	{
		int i;
		int oldActual = -1;
		int newVisible;
		int step = (key == A_MOUSE2) ? -1 : 1;

		UI_SelectedTeamHead(uiInfo.q3SelectedHead, &oldActual);

		for (i = 0; i < OBP_SKIN_FACTION_MAX; i++)
		{
			uiSkinFaction += step;

			if (uiSkinFaction < 0)
			{
				uiSkinFaction = OBP_SKIN_FACTION_MAX - 1;
			}
			else if (uiSkinFaction >= OBP_SKIN_FACTION_MAX)
			{
				uiSkinFaction = 0;
			}

			if (UI_SkinFactionHasSkins(uiSkinFaction))
			{
				break;
			}
		}

		if (!UI_SkinFactionHasSkins(uiSkinFaction))
		{
			uiSkinFaction = OBP_SKIN_FACTION_ALL;
		}

		newVisible = UI_GetSkinFactionVisibleIndexForActualHead(oldActual);
		if (newVisible < 0)
		{
			newVisible = 0;
		}

		uiInfo.q3SelectedHead = newVisible;
		trap_Cvar_Set("ui_selectedModelIndex", va("%i", newVisible));
		UI_FeederSelection(FEEDER_Q3HEADS, uiInfo.q3SelectedHead, NULL);
		return qtrue;
	}

	return qfalse;
}

static void UI_DrawSkinColor(rectDef_t *rect, float scale, vec4_t color, int textStyle, int val, int min, int max, int iMenuFont)
{
	UI_EnsureValidSkinFaction();
	Text_Paint(rect->x, rect->y, scale, color, UI_SkinFactionDisplayName(uiSkinFaction), 0, 0, textStyle, iMenuFont);
}

static void UI_DrawForceSide(rectDef_t *rect, float scale, vec4_t color, int textStyle, int val, int min, int max, int iMenuFont)
{
	char s[256];
	menuDef_t *menu;
	menuDef_t* menu2;
	char info[MAX_INFO_VALUE];

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if (atoi( Info_ValueForKey( info, "g_forceBasedTeams" ) ))
	{
		switch((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			uiForceSide = FORCE_DARKSIDE;
			color[0] = 0.2;
			color[1] = 0.2;
			color[2] = 0.2;
			break;
		case TEAM_BLUE:
			uiForceSide = FORCE_LIGHTSIDE;
			color[0] = 0.2;
			color[1] = 0.2;
			color[2] = 0.2;
			break;
		default:
			break;
		}
	}

	if (val == FORCE_LIGHTSIDE)
	{
		trap_SP_GetStringTextString("MENUS_FORCEDESC_LIGHT",s, sizeof(s));
		menu = Menus_FindByName("forcealloc");
		if (menu)
		{
			Menu_ShowItemByName(menu, "lightpowers", qtrue);
			Menu_ShowItemByName(menu, "darkpowers", qfalse);
			Menu_ShowItemByName(menu, "darkpowers_team", qfalse);

			Menu_ShowItemByName(menu, "lightpowers_team", qtrue);//(ui_gameType.integer >= GT_TEAM));

		}
		menu = Menus_FindByName("ingame_playerforce1");
		menu2 = Menus_FindByName("ingame_playerforce2");
		if (menu )
		{
			
			
			
			
		}
		if ( menu2)
		{
			
			Menu_ShowItemByName(menu2, "lightpowers", qtrue);
			Menu_ShowItemByName(menu2, "darkpowers", qfalse);
			Menu_ShowItemByName(menu2, "darkpowers_team", qfalse);

			Menu_ShowItemByName(menu2, "lightpowers_team", qtrue);//(ui_gameType.integer >= GT_TEAM));
		}
	}
	else
	{
		trap_SP_GetStringTextString("MENUS_FORCEDESC_DARK",s, sizeof(s));
		menu = Menus_FindByName("forcealloc");
		if (menu)
		{
			Menu_ShowItemByName(menu, "lightpowers", qfalse);
			Menu_ShowItemByName(menu, "lightpowers_team", qfalse);
			Menu_ShowItemByName(menu, "darkpowers", qtrue);

			Menu_ShowItemByName(menu, "darkpowers_team", qtrue);//(ui_gameType.integer >= GT_TEAM));
		}
		menu = Menus_FindByName("ingame_playerforce1");
		menu2 = Menus_FindByName("ingame_playerforce2");
		if (menu )
		{

			
		}
		if ( menu2 )
		{
			
			Menu_ShowItemByName(menu2, "lightpowers", qfalse);
			Menu_ShowItemByName(menu2, "lightpowers_team", qfalse);
			Menu_ShowItemByName(menu2, "darkpowers", qtrue);

			Menu_ShowItemByName(menu2, "darkpowers_team", qtrue);//(ui_gameType.integer >= GT_TEAM));
		}
	}


	Text_Paint(rect->x, rect->y, scale, color, s,0, 0, textStyle, iMenuFont);
}

qboolean UI_HasSetSaberOnly( void )
{
	char	info[MAX_INFO_STRING];
	int i = 0;
	int wDisable = 0;
	int	gametype = 0;

	info[0] = '\0';
	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));

	if ( gametype == GT_JEDIMASTER )
	{ //set to 0 
		return qfalse;
	}

	if (gametype == GT_DUEL || gametype == GT_POWERDUEL)
	{
		wDisable = atoi(Info_ValueForKey(info, "g_duelWeaponDisable"));
	}
	else
	{
		wDisable = atoi(Info_ValueForKey(info, "g_weaponDisable"));
	}

	while (i < WP_NUM_WEAPONS)
	{
		if (!(wDisable & (1 << i)) &&
			i != WP_SABER && i != WP_NONE)
		{
			return qfalse;
		}

		i++;
	}





	int iDisable = 0;
	iDisable = atoi(Info_ValueForKey(info, "g_itemDisable"));
	

	while (i < HI_NUM_HOLDABLE)
	{
		if (!(iDisable & (1 << i)) &&
			i != HI_NONE )
		{
			return qfalse;
		}

		i++;
	}

	
	return qtrue;
}

static qboolean UI_AllForceDisabled(int force)
{
	int i;

	if (force)
	{
		for (i=0;i<NUM_FORCE_POWERS;i++)
		{
			if (!(force & (1<<i)))
			{
				return qfalse;
			}
		}

		return qtrue;
	}

	return qfalse;
}

qboolean UI_TrueJediEnabled( void )
{
	char	info[MAX_INFO_STRING];
	int		gametype = 0, disabledForce = 0, trueJedi = 0;
	qboolean saberOnly = qfalse, allForceDisabled = qfalse;

	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

	//already have serverinfo at this point for stuff below. Don't bother trying to use ui_forcePowerDisable.
	//if (ui_forcePowerDisable.integer)
	//if (atoi(Info_ValueForKey(info, "g_forcePowerDisable")))
	disabledForce = atoi(Info_ValueForKey(info, "g_forcePowerDisable"));
	allForceDisabled = UI_AllForceDisabled(disabledForce);
	gametype = atoi(Info_ValueForKey(info, "g_gametype"));
	saberOnly = UI_HasSetSaberOnly();

	if ( gametype == GT_HOLOCRON 
		|| gametype == GT_JEDIMASTER 
		|| saberOnly 
		|| allForceDisabled )
	{
		trueJedi = 0;
	}
	else
	{
		trueJedi = atoi( Info_ValueForKey( info, "g_jediVmerc" ) );
	}
	return (trueJedi != 0);
}

static void UI_DrawJediNonJedi(rectDef_t *rect, float scale, vec4_t color, int textStyle, int val, int min, int max, int iMenuFont)
{
	int i;
	char s[256];
	//menuDef_t *menu;
	
	char info[MAX_INFO_VALUE];

	i = val;
	if (i < min || i > max) 
	{
		i = min;
	}

	info[0] = '\0';
	trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

	if ( !UI_TrueJediEnabled() )
	{//true jedi mode is not on, do not draw this button type
		return;
	}

	if ( val == FORCE_NONJEDI )
	{
		trap_SP_GetStringTextString("MENUS_NO",s, sizeof(s));
	}
	else
	{
		trap_SP_GetStringTextString("MENUS_YES",s, sizeof(s));
	}

	Text_Paint(rect->x, rect->y, scale, color, s,0, 0, textStyle, iMenuFont);
}

static void UI_DrawTeamName(rectDef_t *rect, float scale, vec4_t color, qboolean blue, int textStyle, int iMenuFont) {
  int i;
  i = UI_TeamIndexFromName(UI_Cvar_VariableString((blue) ? "ui_blueTeam" : "ui_redTeam"));
  if (i >= 0 && i < uiInfo.teamCount) {
    Text_Paint(rect->x, rect->y, scale, color, va("%s: %s", (blue) ? "Blue" : "Red", uiInfo.teamList[i].teamName),0, 0, textStyle, iMenuFont);
  }
}


/* Fixed typography, measured width: long display strings must not overlap.
 * Callers choose the text colour independently of this colour-stripping fitter. */
static void UI_FitMenuLine(const char *text, char *out, int size, float width, float scale, int font)
{
	char clean[1024];
	const char *scan;
	int used = 0;
	Q_StripColorStrings(text ? text : "", clean, sizeof(clean));
	for (scan = clean; *scan; ++scan)
		if (*scan == '\n' || *scan == '\r' || *scan == '\t') ((char *)scan)[0] = ' ';
	if (Text_Width(clean, scale, font) <= width) {
		Q_strncpyz(out, clean, size);
		return;
	}
	out[0] = 0;
	if (Text_Width("...", scale, font) > width) return;
	scan = clean;
	while (*scan) {
		int advance = 0;
		trap_AnyLanguage_ReadCharFromString(scan, &advance, NULL);
		if (advance < 1 || advance > 4 || advance > (int)strlen(scan)) advance = 1;
		if (used + advance + 4 >= size) break;
		memcpy(out + used, scan, advance);
		memcpy(out + used + advance, "...", 4);
		if (Text_Width(out, scale, font) > width) break;
		used += advance;
		scan += advance;
	}
	memcpy(out + used, "...", 4);
}
static void UI_DrawTeamMember(rectDef_t *rect, float scale, vec4_t color, qboolean blue, int num, int textStyle, int iMenuFont)
{
    // Values 0/1 are human slots; valid bot indices start at 2.
    int value = trap_Cvar_VariableValue(va(blue ? "ui_blueteam%i" : "ui_redteam%i", num));
    const char *text;
    char fitted[1024];
    vec4_t finalColor;

    // The menu paints the slot number in a neutral colour. Only the HUMAN
    // value uses the assigned team hue. Never apply the team hue to a bot.
    memcpy(finalColor, color, sizeof(finalColor));
    if (value <= 1 || value - 2 >= UI_GetNumBots()) {
        text = UI_GetStringEdString("MENUS", "HUMAN");
        finalColor[0] = blue ? 0.25f : 1.0f;
        finalColor[1] = blue ? 0.35f : 0.25f;
        finalColor[2] = blue ? 1.0f : 0.25f;
    } else {
        const char *rawName = UI_GetBotNameByNumber(value - 2);
        const char *prefix = rawName;
        int codeLength;
        // The bot definition's leading colour code is its faction identity.
        // Resolve it before localization and before fitting removes colour codes.
        // The shared parser also recognizes the extended faction codes ^10..^13.
        while (prefix && (codeLength = Q_ColorStringLength(prefix)) > 0) {
            Q_ColorStringColor(prefix, finalColor);
            prefix += codeLength;
        }
        // Preserve the item's opacity; the faction code controls RGB only.
        finalColor[3] = color[3];
        text = OBP_LocalName("BOT", rawName);
    }

    /* Shared ownerdraw passes the original width after the number label.
     * Reserve the widest slot prefix and a margin from the next column. */
    UI_FitMenuLine(text, fitted, sizeof(fitted),
        rect->w - Text_Width("128.", scale, iMenuFont) - 12, scale, iMenuFont);
    Text_Paint(rect->x, rect->y, scale, finalColor, fitted, 0, 0, textStyle, iMenuFont);
}

static void UI_DrawEffects(rectDef_t *rect, float scale, vec4_t color) 
{
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiSaberColorShaders[uiInfo.effectsColor]);
}

static void UI_DrawMapPreview(rectDef_t *rect, float scale, vec4_t color, qboolean net) {
	int map = (net) ? ui_currentNetMap.integer : ui_currentMap.integer;
	if (map < 0 || map > uiInfo.mapCount) {
		if (net) {
			ui_currentNetMap.integer = 0;
			trap_Cvar_Set("ui_currentNetMap", "0");
		} else {
			ui_currentMap.integer = 0;
			trap_Cvar_Set("ui_currentMap", "0");
		}
		map = 0;
	}

	if (uiInfo.mapList[map].levelShot == -1) {
		uiInfo.mapList[map].levelShot = trap_R_RegisterShaderNoMip(uiInfo.mapList[map].imageName);
	}

	if (uiInfo.mapList[map].levelShot > 0) {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.mapList[map].levelShot);
	} else {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, trap_R_RegisterShaderNoMip("menu/art/unknownmap_mp"));
	}
}						 


static void UI_DrawMapTimeToBeat(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
	int minutes, seconds, time;
	if (ui_currentMap.integer < 0 || ui_currentMap.integer > uiInfo.mapCount) {
		ui_currentMap.integer = 0;
		trap_Cvar_Set("ui_currentMap", "0");
	}

	time = uiInfo.mapList[ui_currentMap.integer].timeToBeat[uiInfo.gameTypes[ui_gameType.integer].gtEnum];

	minutes = time / 60;
	seconds = time % 60;

  Text_Paint(rect->x, rect->y, scale, color, va("%02i:%02i", minutes, seconds), 0, 0, textStyle, iMenuFont);
}



static void UI_DrawMapCinematic(rectDef_t *rect, float scale, vec4_t color, qboolean net) {

	int map = (net) ? ui_currentNetMap.integer : ui_currentMap.integer; 
	if (map < 0 || map > uiInfo.mapCount) {
		if (net) {
			ui_currentNetMap.integer = 0;
			trap_Cvar_Set("ui_currentNetMap", "0");
		} else {
			ui_currentMap.integer = 0;
			trap_Cvar_Set("ui_currentMap", "0");
		}
		map = 0;
	}

	if (uiInfo.mapList[map].cinematic >= -1) {
		if (uiInfo.mapList[map].cinematic == -1) {
			uiInfo.mapList[map].cinematic = trap_CIN_PlayCinematic(va("%s.roq", uiInfo.mapList[map].mapLoadName), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
		}
		if (uiInfo.mapList[map].cinematic >= 0) {
		  trap_CIN_RunCinematic(uiInfo.mapList[map].cinematic);
		  trap_CIN_SetExtents(uiInfo.mapList[map].cinematic, rect->x, rect->y, rect->w, rect->h);
 			trap_CIN_DrawCinematic(uiInfo.mapList[map].cinematic);
		} else {
			uiInfo.mapList[map].cinematic = -2;
		}
	} else {
		UI_DrawMapPreview(rect, scale, color, net);
	}
}

static void UI_SetForceDisabled(int force)
{//racc - Disables force powers in the menus based on current force powers disabled.  
	//This disables the individual force skill items in the menus and locks them to their desired "disabled" value.
	int i = 0;

	if (force)
	{
		while (i < NUM_FORCE_POWERS)
		{
			if (force & (1 << i))
			{
				uiRank[i].disabled = qtrue;

				//[ExpSys]
				//don't force Force Jump on players when that power is disabled.
				if (i != FP_SABER_OFFENSE && i != FP_SABER_DEFENSE )
				//if (i != FP_LEVITATION && i != FP_SABER_OFFENSE && i != FP_SABER_DEFENSE)
				//[/ExpSys]
				{
					uiRank[i].uiForcePowersRank = 0;
				}
				else
				{
					//[ExpSys]
					//don't force Force Jump on players when that power is disabled.
					/*
					if (i == FP_LEVITATION)
					{
						uiRank[i].uiForcePowersRank = 1;
					}
					else
					*/
					//[/ExpSys]
					{
						uiRank[i].uiForcePowersRank = 3;
					}
				}
			}
			else
			{
				uiRank[i].disabled = qfalse;
			}
			i++;
		}
	}
	else
	{
		i = 0;

		while (i < NUM_FORCE_POWERS)
		{
			uiRank[i].disabled = qfalse;
			i++;
		}
	}
}
#include "ui_botarmies.inc"

// Show one 16-slot page while preserving the existing Siege human-only mode.
static void UI_SetBotRosterPage(int page)
{
	menuDef_t *menu;
	int i;
	qboolean siege;

	menu = Menu_GetFocused();
	if (!menu)
	{
		return;
	}

	if (page < 1 || page > MAX_CLIENTS / 16)
	{
		page = 1;
	}
	trap_Cvar_Set("ui_botRosterPage", va("%i", page));
	siege = qfalse;
	if (ui_netGameType.integer >= 0 && ui_netGameType.integer < uiInfo.numGameTypes)
	{
		siege = (uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_SIEGE);
	}

	Menu_ShowItemByName(menu, "armyselectors", siege ? qfalse : qtrue);

	for (i = 1; i <= MAX_CLIENTS / 16; i++)
	{
		Menu_ShowItemByName(menu, va("botpage%i_field", i), qfalse);
		Menu_ShowItemByName(menu, va("botpage%i_nonfield", i), qfalse);
		Menu_ShowItemByName(menu, va("botpage%i_selected", i), (i == page));
	}

	if (Menu_ItemsMatchingGroup(menu, va("botpage%i_field", page)) > 0 ||
		Menu_ItemsMatchingGroup(menu, va("botpage%i_nonfield", page)) > 0)
	{
		Menu_ShowItemByName(menu, va(siege ? "botpage%i_nonfield" : "botpage%i_field", page), qtrue);
	}
	else
	{
		// Compatibility fallback for an older assets package.
		Menu_ShowItemByName(menu, "humanbotfield", siege ? qfalse : qtrue);
		Menu_ShowItemByName(menu, "humanbotnonfield", siege ? qtrue : qfalse);
	}
}

// The game type on create server has changed - refresh the visible roster page.
void UpdateBotButtons(void)
{
	int page = trap_Cvar_VariableValue("ui_botRosterPage");
	UI_SetBotRosterPage(page);
}

void UpdateForceStatus()
{
	menuDef_t *menu;

	// Currently we don't make a distinction between those that wish to play Jedi of lower than maximum skill.
/*	if (ui_forcePowerDisable.integer)
	{
		uiForceRank = 0;
		uiForceAvailable = 0;
		uiForceUsed = 0;
	}
	else
	{
		uiForceRank = uiMaxRank;
		uiForceUsed = 0;
		uiForceAvailable = forceMasteryPoints[uiForceRank];
	}
*/
	menu = Menus_FindByName("ingame_player");
	if (menu)
	{
		char	info[MAX_INFO_STRING];
		int		disabledForce = 0;
		qboolean trueJedi = qfalse, allForceDisabled = qfalse;

		trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

		//already have serverinfo at this point for stuff below. Don't bother trying to use ui_forcePowerDisable.
		//if (ui_forcePowerDisable.integer)
		//if (atoi(Info_ValueForKey(info, "g_forcePowerDisable")))
		disabledForce = atoi(Info_ValueForKey(info, "g_forcePowerDisable"));
		allForceDisabled = UI_AllForceDisabled(disabledForce);
		trueJedi = UI_TrueJediEnabled();

		if ( !trueJedi || allForceDisabled )
		{
			Menu_ShowItemByName(menu, "jedinonjedi", qfalse);
		}
		else
		{
			Menu_ShowItemByName(menu, "jedinonjedi", qtrue);
		}
		if ( allForceDisabled == qtrue || (trueJedi && uiJediNonJedi == FORCE_NONJEDI) )
		{	// No force stuff
			Menu_ShowItemByName(menu, "noforce", qtrue);
			Menu_ShowItemByName(menu, "yesforce", qfalse);
			// We don't want the saber explanation to say "configure saber attack 1" since we can't.
			Menu_ShowItemByName(menu, "sabernoneconfigme", qfalse);
		}
		else
		{
			UI_SetForceDisabled(disabledForce);
			Menu_ShowItemByName(menu, "noforce", qfalse);
			Menu_ShowItemByName(menu, "yesforce", qtrue);
		}

		//[ExpSys]
		//Made Force Seeing Level 1 a pre-req to taking any additional force powers, except in the case of free sabers.
		if(uiRank[FP_SEE].uiForcePowersRank <= FORCE_LEVEL_0)
		{//player isn't force sensitive
			Menu_ShowItemByName(menu, "notforcesensitive", qtrue);
			Menu_ShowItemByName(menu, "neutralpowers", qfalse);
			Menu_ShowItemByName(menu, "darkpowers", qfalse);
			Menu_ShowItemByName(menu, "lightpowers", qfalse);

			Menu_ShowItemByName(menu, "nosaber", qtrue);
			Menu_ShowItemByName(menu, "yessaber", qfalse);
		}
		else
		{
			Menu_ShowItemByName(menu, "notforcesensitive", qfalse);
			Menu_ShowItemByName(menu, "neutralpowers", qtrue);
			Menu_ShowItemByName(menu, "darkpowers", qtrue);
			Menu_ShowItemByName(menu, "lightpowers", qtrue);

			if(uiRank[FP_SABER_OFFENSE].uiForcePowersRank > 0 || ui_freeSaber.integer)
			{	// Show lightsaber stuff.
				Menu_ShowItemByName(menu, "nosaber", qfalse);
				Menu_ShowItemByName(menu, "yessaber", qtrue);
			}
			else
			{
				Menu_ShowItemByName(menu, "nosaber", qtrue);
				Menu_ShowItemByName(menu, "yessaber", qfalse);
			}
		}

		/* basejka code
		//Moved this to happen after it's done with force power disabling stuff
		if (uiRank[FP_SABER_OFFENSE].uiForcePowersRank > 0 || ui_freeSaber.integer)
		{	// Show lightsaber stuff.
			Menu_ShowItemByName(menu, "nosaber", qfalse);
			Menu_ShowItemByName(menu, "yessaber", qtrue);
		}
		else
		{
			Menu_ShowItemByName(menu, "nosaber", qtrue);
			Menu_ShowItemByName(menu, "yessaber", qfalse);
		}
		*/
		//[/ExpSys]

		/* All non-Siege modes share the Join Game control. In Singleplayer,
		 * setForce "free" joins a spectator, but only updates an active player's
		 * profile. The campaign faction/checkpoint rules remain server-owned. */
		{
			const int gametype = atoi(Info_ValueForKey(info, "g_gametype"));
			const qboolean singleplayer = (gametype == GT_SINGLEPLAYER);
			const qboolean showTeamButtons =
				(BG_IsTeamGametype(gametype) && gametype != GT_SIEGE && !singleplayer);
			Menu_ShowItemByName(menu, "playerapply", qfalse);
			Menu_ShowItemByName(menu, "playerforcejoin", gametype != GT_SIEGE);
			Menu_ShowItemByName(menu, "playerforcered", showTeamButtons);
			Menu_ShowItemByName(menu, "playerforceblue", showTeamButtons);
			Menu_ShowItemByName(menu, "playerforcespectate", !singleplayer);
		}
	}


	if ( !UI_TrueJediEnabled() )
	{// Take the current team and force a skin color based on it.
		char	info[MAX_INFO_STRING];
		//[CoOp]
		int gametype;

		trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

		gametype = atoi(Info_ValueForKey(info, "g_gametype"));

		if (gametype == GT_SINGLEPLAYER)
		{
			/* Campaign alliances must not replace the chosen profile colors. */
			uiSkinColor = uiHoldSkinColor;
			uiInfo.effectsColor = (int)trap_Cvar_VariableValue("color1");
			return;
		}

		switch((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			uiSkinColor = TEAM_RED;
			uiInfo.effectsColor = SABER_RED;
			break;
		case TEAM_BLUE:
			uiSkinColor = TEAM_BLUE;
			uiInfo.effectsColor = SABER_BLUE;
			break;
		default:
			//trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

			if(BG_IsTeamGametype(gametype))
			//if (atoi(Info_ValueForKey(info, "g_gametype")) >= GT_TEAM)
			{
				uiSkinColor = TEAM_FREE;
			}
			else	// A bit of a hack so non-team games will remember which skin set you chose in the player menu
			{
				uiSkinColor = uiHoldSkinColor;
			}
			break;
		}

		/* basejka code
		switch((int)(trap_Cvar_VariableValue("ui_myteam")))
		{
		case TEAM_RED:
			uiSkinColor = TEAM_RED;
			uiInfo.effectsColor = SABER_RED;
			break;
		case TEAM_BLUE:
			uiSkinColor = TEAM_BLUE;
			uiInfo.effectsColor = SABER_BLUE;
			break;
		default:
			trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );

			if (atoi(Info_ValueForKey(info, "g_gametype")) >= GT_TEAM)
			{
				uiSkinColor = TEAM_FREE;
			}
			else	// A bit of a hack so non-team games will remember which skin set you chose in the player menu
			{
				uiSkinColor = uiHoldSkinColor;
			}
			break;
		}
		*/
		//[/CoOp]
	}
}



static void UI_DrawNetSource(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) 
{
	if (ui_netSource.integer < 0 || ui_netSource.integer > uiInfo.numGameTypes) 
	{
		ui_netSource.integer = 0;
	}

	trap_SP_GetStringTextString("MENUS_SOURCE", holdSPString, sizeof(holdSPString) );
	Text_Paint(rect->x, rect->y, scale, color, va("%s %s",holdSPString,
		 GetNetSourceString(ui_netSource.integer)), 0, 0, textStyle, iMenuFont);
}

static void UI_DrawNetMapPreview(rectDef_t *rect, float scale, vec4_t color) {

	if (uiInfo.serverStatus.currentServerPreview > 0) {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.serverStatus.currentServerPreview);
	} else {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, trap_R_RegisterShaderNoMip("menu/art/unknownmap_mp"));
	}
}

static void UI_DrawNetMapCinematic(rectDef_t *rect, float scale, vec4_t color) {
	if (ui_currentNetMap.integer < 0 || ui_currentNetMap.integer > uiInfo.mapCount) {
		ui_currentNetMap.integer = 0;
		trap_Cvar_Set("ui_currentNetMap", "0");
	}

	if (uiInfo.serverStatus.currentServerCinematic >= 0) {
	  trap_CIN_RunCinematic(uiInfo.serverStatus.currentServerCinematic);
	  trap_CIN_SetExtents(uiInfo.serverStatus.currentServerCinematic, rect->x, rect->y, rect->w, rect->h);
 	  trap_CIN_DrawCinematic(uiInfo.serverStatus.currentServerCinematic);
	} else {
		UI_DrawNetMapPreview(rect, scale, color);
	}
}



static void UI_DrawNetFilter(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) 
{

	if (ui_serverFilterType.integer < 0 || ui_serverFilterType.integer >= numServerFilters) 
	{
		ui_serverFilterType.integer = 0;
	}

	trap_SP_GetStringTextString("MENUS_GAME", holdSPString, sizeof(holdSPString));

	trap_SP_GetStringTextString(serverFilters[ui_serverFilterType.integer].description, holdSPString2, sizeof(holdSPString2));

	Text_Paint(rect->x, rect->y, scale, color, va("%s %s",holdSPString,
		 holdSPString2), 0, 0, textStyle, iMenuFont);
}


static void UI_DrawTier(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  int i;
	i = trap_Cvar_VariableValue( "ui_currentTier" );
  if (i < 0 || i >= uiInfo.tierCount) {
    i = 0;
  }
  Text_Paint(rect->x, rect->y, scale, color, va((char *)OBP_LocalText("OBP_RUNTIME_TIER_S_A74972BD2D", "Tier: %s"), uiInfo.tierList[i].tierName),0, 0, textStyle, iMenuFont);
}

static void UI_DrawTierMap(rectDef_t *rect, int index) {
  int i;
	i = trap_Cvar_VariableValue( "ui_currentTier" );
  if (i < 0 || i >= uiInfo.tierCount) {
    i = 0;
  }

	if (uiInfo.tierList[i].mapHandles[index] == -1) {
		uiInfo.tierList[i].mapHandles[index] = trap_R_RegisterShaderNoMip(va("levelshots/%s", uiInfo.tierList[i].maps[index]));
	}
												 
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.tierList[i].mapHandles[index]);
}

static const char *UI_EnglishMapName(const char *map) {
	int i;
	for (i = 0; i < uiInfo.mapCount; i++) {
		if (Q_stricmp(map, uiInfo.mapList[i].mapLoadName) == 0) {
			return uiInfo.mapList[i].mapName;
		}
	}
	return "";
}

static void UI_DrawTierMapName(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  int i, j;
	i = trap_Cvar_VariableValue( "ui_currentTier" );
  if (i < 0 || i >= uiInfo.tierCount) {
    i = 0;
  }
	j = trap_Cvar_VariableValue("ui_currentMap");
	if (j < 0 || j > MAPS_PER_TIER) {
		j = 0;
	}

  Text_Paint(rect->x, rect->y, scale, color, OBP_LocalName("MAP", UI_EnglishMapName(uiInfo.tierList[i].maps[j])), 0, 0, textStyle, iMenuFont);
}

static void UI_DrawTierGameType(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  int i, j;
	i = trap_Cvar_VariableValue( "ui_currentTier" );
  if (i < 0 || i >= uiInfo.tierCount) {
    i = 0;
  }
	j = trap_Cvar_VariableValue("ui_currentMap");
	if (j < 0 || j > MAPS_PER_TIER) {
		j = 0;
	}

  Text_Paint(rect->x, rect->y, scale, color, uiInfo.gameTypes[uiInfo.tierList[i].gameTypes[j]].gameType , 0, 0, textStyle,iMenuFont);
}


static const char *UI_AIFromName(const char *name) {
	int j;
	for (j = 0; j < uiInfo.aliasCount; j++) {
		if (Q_stricmp(uiInfo.aliasList[j].name, name) == 0) {
			return uiInfo.aliasList[j].ai;
		}
	}
	return "Kyle";
}


/*
static qboolean updateOpponentModel = qtrue;
static void UI_DrawOpponent(rectDef_t *rect) {
  static playerInfo_t info2;
  char model[MAX_QPATH];
  char headmodel[MAX_QPATH];
  char team[256];
	vec3_t	viewangles;
	vec3_t	moveangles;
  
	if (updateOpponentModel) {
		
		Q_strncpyz( model, UI_Cvar_VariableString("ui_opponentModel"), sizeof(model) );	  Q_strncpyz( headmodel, UI_Cvar_VariableString("ui_opponentModel"), sizeof(headmodel) );		team[0] = '\0';

  	memset( &info2, 0, sizeof(playerInfo_t) );
  	viewangles[YAW]   = 180 - 10;
  	viewangles[PITCH] = 0;
  	viewangles[ROLL]  = 0;
  	VectorClear( moveangles );
    UI_PlayerInfo_SetModel( &info2, model, headmodel, "");
    UI_PlayerInfo_SetInfo( &info2, TORSO_WEAPONREADY3, TORSO_WEAPONREADY3, viewangles, vec3_origin, WP_BRYAR_PISTOL, qfalse );
		UI_RegisterClientModelname( &info2, model, headmodel, team);
    updateOpponentModel = qfalse;
  }

  UI_DrawPlayer( rect->x, rect->y, rect->w, rect->h, &info2, uiInfo.uiDC.realTime / 2);

}
*/
static void UI_NextOpponent() {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
  int j = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
	i++;
	if (i >= uiInfo.teamCount) {
		i = 0;
	}
	if (i == j) {
		i++;
		if ( i >= uiInfo.teamCount) {
			i = 0;
		}
	}
 	trap_Cvar_Set( "ui_opponentName", uiInfo.teamList[i].teamName );
}

static void UI_PriorOpponent() {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
  int j = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
	i--;
	if (i < 0) {
		i = uiInfo.teamCount - 1;
	}
	if (i == j) {
		i--;
		if ( i < 0) {
			i = uiInfo.teamCount - 1;
		}
	}
 	trap_Cvar_Set( "ui_opponentName", uiInfo.teamList[i].teamName );
}

static void	UI_DrawPlayerLogo(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));

	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon );
 	trap_R_SetColor( NULL );
}

static void	UI_DrawPlayerLogoMetal(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon_Metal );
 	trap_R_SetColor( NULL );
}

static void	UI_DrawPlayerLogoName(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon_Name );
 	trap_R_SetColor( NULL );
}

static void	UI_DrawOpponentLogo(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon );
 	trap_R_SetColor( NULL );
}

static void	UI_DrawOpponentLogoMetal(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon_Metal );
 	trap_R_SetColor( NULL );
}

static void	UI_DrawOpponentLogoName(rectDef_t *rect, vec3_t color) {
  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
	if (uiInfo.teamList[i].teamIcon == -1) {
    uiInfo.teamList[i].teamIcon = trap_R_RegisterShaderNoMip(uiInfo.teamList[i].imageName);
    uiInfo.teamList[i].teamIcon_Metal = trap_R_RegisterShaderNoMip(va("%s_metal",uiInfo.teamList[i].imageName));
    uiInfo.teamList[i].teamIcon_Name = trap_R_RegisterShaderNoMip(va("%s_name", uiInfo.teamList[i].imageName));
	}

 	trap_R_SetColor( color );
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.teamList[i].teamIcon_Name );
 	trap_R_SetColor( NULL );
}

static void UI_DrawAllMapsSelection(rectDef_t *rect, float scale, vec4_t color, int textStyle, qboolean net, int iMenuFont) {
	int map = (net) ? ui_currentNetMap.integer : ui_currentMap.integer;
	if (map >= 0 && map < uiInfo.mapCount) {
	  Text_Paint(rect->x, rect->y, scale, color, OBP_LocalName("MAP", uiInfo.mapList[map].mapName), 0, 0, textStyle, iMenuFont);
	}
}

static void UI_DrawOpponentName(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
  Text_Paint(rect->x, rect->y, scale, color, UI_Cvar_VariableString("ui_opponentName"), 0, 0, textStyle, iMenuFont);
}

static int UI_OwnerDrawWidth(int ownerDraw, float scale) {
	int i, h, value, findex, iUse = 0;
	const char *text;
	const char *s = NULL;

	//[NewUI]
	if(IsForceRank(ownerDraw))
	{
				findex = UI_ForceRankIndexForOwnerDraw(ownerDraw);
		//findex = (ownerDraw - UI_FORCE_RANK)-1;
	//[/ExpSys]
		//this will give us the index as long as UI_FORCE_RANK is always one below the first force rank index
		i = uiRank[findex].uiForcePowersRank;

		if (i < 0 || i > NUM_FORCE_POWER_LEVELS-1)
		{
			i = 0;
		}

		s = va("%i",uiRank[findex].uiForcePowersRank);
	}
	//[/NewUI]
	else
	{

  switch (UI_TeamMemberDrawType(ownerDraw, &iUse)) {
    case UI_ARMIES:
      s = UI_BotArmyLabel();
      break;
    case UI_HANDICAP:
			  h = Com_Clamp( 5, 100, trap_Cvar_VariableValue("handicap") );
				i = 20 - h / 5;
				s = handicapValues[i];
      break;
    case UI_SKIN_COLOR:
		UI_EnsureValidSkinFaction();
		s = UI_SkinFactionDisplayName(uiSkinFaction);
		break;
    case UI_FORCE_SIDE:
		i = uiForceSide;
		if (i < 1 || i > 2) {
			i = 1;
		}

		if (i == FORCE_LIGHTSIDE)
		{
//			s = "Light";
			s = (char *)UI_GetStringEdString("MENUS", "FORCEDESC_LIGHT");
		}
		else
		{
//			s = "Dark";
			s = (char *)UI_GetStringEdString("MENUS", "FORCEDESC_DARK");
		}
		break;
    case UI_JEDI_NONJEDI:
		i = uiJediNonJedi;
		if (i < 0 || i > 1)
		{
			i = 0;
		}

		if (i == FORCE_NONJEDI)
		{
//			s = "Non-Jedi";
			s = (char *)UI_GetStringEdString("MENUS", "NO");
		}
		else
		{
//			s = "Jedi";
			s = (char *)UI_GetStringEdString("MENUS", "YES");
		}
		break;
    case UI_FORCE_RANK:
		i = uiForceRank;
		//[ExpSys]
		//display rank based on player's current relative rank based on their current points.
		for(findex = NUM_FORCE_MASTERY_LEVELS-1; findex >= 0; findex--)
		{
			if(i >= forceMasteryPoints[findex])
			{//we've found the highest level mastery that we have the skill points for.
				s = (char *)UI_GetStringEdString("MP_INGAME", forceMasteryLevels[findex]);
				break;
			}
		}
		/* basejka code
		if (i < 1 || i > MAX_FORCE_RANK) {
			i = 1;
		}

		s = (char *)UI_GetStringEdString("MP_INGAME", forceMasteryLevels[i]);
		*/
		//[/ExpSys]
		break;

    case UI_CLANNAME:
				s = UI_Cvar_VariableString("ui_teamName");
      break;
    case UI_GAMETYPE:
				s = uiInfo.gameTypes[ui_gameType.integer].gameType;
      break;
    case UI_SKILL:
				i = trap_Cvar_VariableValue( "g_spSkill" );
				if (i < 1 || i > numSkillLevels) {
					i = 1;
				}
			  s = (char *)UI_GetStringEdString("MP_INGAME", (char *)skillLevels[i-1]);
      break;
    case UI_BLUETEAMNAME:
			  i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_blueTeam"));
			  if (i >= 0 && i < uiInfo.teamCount) {
			    s = va("%s: %s", (char *)UI_GetStringEdString("MENUS", "TEAM_BLUE"), uiInfo.teamList[i].teamName);
			  }
      break;
    case UI_REDTEAMNAME:
			  i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_redTeam"));
			  if (i >= 0 && i < uiInfo.teamCount) {
			    s = va("%s: %s",  (char *)UI_GetStringEdString("MENUS", "TEAM_RED"), uiInfo.teamList[i].teamName);
			  }
      break;
	case UI_BLUETEAM1:
			value = trap_Cvar_VariableValue(va("ui_blueteam%i", iUse));
			if (value <= 1) {
				text = "Human";
			} else {
				value -= 2;
				if (value >= uiInfo.aliasCount) {
					value = 1;
				}
				text = uiInfo.aliasList[value].name;
			}
			s = va("%i. %s", iUse, text);
      break;
	case UI_REDTEAM1:
			value = trap_Cvar_VariableValue(va("ui_redteam%i", iUse));
			if (value <= 1) {
				text = "Human";
			} else {
				value -= 2;
				if (value >= uiInfo.aliasCount) {
					value = 1;
				}
				text = uiInfo.aliasList[value].name;
			}
			s = va("%i. %s", iUse, text);
      break;
		case UI_NETSOURCE:
			if (ui_netSource.integer < 0 || ui_netSource.integer > uiInfo.numJoinGameTypes) {
				ui_netSource.integer = 0;
			}
			trap_SP_GetStringTextString("MENUS_SOURCE", holdSPString, sizeof(holdSPString));
			s = va("%s %s", holdSPString, GetNetSourceString(ui_netSource.integer));
			break;
		case UI_NETFILTER:
			if (ui_serverFilterType.integer < 0 || ui_serverFilterType.integer >= numServerFilters) {
				ui_serverFilterType.integer = 0;
			}
			trap_SP_GetStringTextString("MENUS_GAME", holdSPString, sizeof(holdSPString));
			trap_SP_GetStringTextString(serverFilters[ui_serverFilterType.integer].description, holdSPString2, sizeof(holdSPString2));

			s = va("%s %s", holdSPString, holdSPString2 );
			break;
		case UI_TIER:
			break;
		case UI_TIER_MAPNAME:
			break;
		case UI_TIER_GAMETYPE:
			break;
		case UI_ALLMAPS_SELECTION:
			break;
		case UI_OPPONENT_NAME:
			break;
		case UI_KEYBINDSTATUS:
			if (Display_KeyBindPending()) {
				s = UI_GetStringEdString("MP_INGAME", "WAITING_FOR_NEW_KEY");
			} else {
			//	s = "Press ENTER or CLICK to change, Press BACKSPACE to clear";
			}
			break;
		case UI_SERVERREFRESHDATE:
			s = UI_Cvar_VariableString(va("ui_lastServerRefresh_%i", ui_netSource.integer));
			break;
    default:
      break;
  }
}
	if (s) {
		return Text_Width(s, scale, 0);
	}
	return 0;
}

static void UI_DrawPlayerName(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) 
{
	int value = uiInfo.playerIndex;
	const char *text = "";
	if (value >= uiInfo.playerCount) {
		value = 0;
	}
	text = uiInfo.playerNames[value];
	Text_Paint(rect->x, rect->y, scale, color, text, 0, 0, textStyle,iMenuFont);
}

static void UI_DrawBotName(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) 
{
	int value = uiInfo.botIndex;
	const char *text = "";
	if (value >= UI_GetNumBots()) {
		value = 0;
	}
	text = OBP_LocalName("BOT", UI_GetBotNameByNumber(value));
	Text_Paint(rect->x, rect->y, scale, color, text, 0, 0, textStyle,iMenuFont);
}

static void UI_DrawBotSkill(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) 
{
	if (uiInfo.skillIndex >= 0 && uiInfo.skillIndex < numSkillLevels) 
	{
		Text_Paint(rect->x, rect->y, scale, color, (char *)UI_GetStringEdString("MP_INGAME", (char *)skillLevels[uiInfo.skillIndex]), 0, 0, textStyle,iMenuFont);
	}
}

static void UI_DrawRedBlue(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) 
{
	//[CoOp]
	if ((int)trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER)
	{// Cooperative uses the same Red/Blue selector labels as other team games.
		Text_Paint(rect->x, rect->y, scale, color, (uiInfo.redBlue == 0) ? UI_GetStringEdString("OBP_MENUS","ENEMYTEAM") : UI_GetStringEdString("OBP_MENUS","PLAYERTEAM"), 0, 0, textStyle,iMenuFont);
	}
	else
	{
	Text_Paint(rect->x, rect->y, scale, color, (uiInfo.redBlue == 0) ? UI_GetStringEdString("MP_INGAME","RED") : UI_GetStringEdString("MP_INGAME","BLUE"), 0, 0, textStyle,iMenuFont);
	}
	//Text_Paint(rect->x, rect->y, scale, color, (uiInfo.redBlue == 0) ? UI_GetStringEdString("MP_INGAME","RED") : UI_GetStringEdString("MP_INGAME","BLUE"), 0, 0, textStyle,iMenuFont);
	//[/CoOp]
}

static void UI_DrawCrosshair(rectDef_t *rect, float scale, vec4_t color) {
 	trap_R_SetColor( color );
	if (uiInfo.currentCrosshair < 0 || uiInfo.currentCrosshair >= NUM_CROSSHAIRS) {
		uiInfo.currentCrosshair = 0;
	}
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.uiDC.Assets.crosshairShader[uiInfo.currentCrosshair]);
 	trap_R_SetColor( NULL );
}

/*
===============
UI_BuildPlayerList
===============
*/
static void UI_BuildPlayerList() {
	uiClientState_t	cs;
	int		n, count, team, team2, playerTeamNumber;
	char	info[MAX_INFO_STRING];

	trap_GetClientState( &cs );
	trap_GetConfigString( CS_PLAYERS + cs.clientNum, info, MAX_INFO_STRING );
	uiInfo.playerNumber = cs.clientNum;
	uiInfo.teamLeader = atoi(Info_ValueForKey(info, "tl"));
	team = atoi(Info_ValueForKey(info, "t"));
	trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) );
	count = atoi( Info_ValueForKey( info, "sv_maxclients" ) );
	if (count > MAX_CLIENTS) count = MAX_CLIENTS;
	uiInfo.playerCount = 0;
	uiInfo.myTeamCount = 0;
	playerTeamNumber = 0;
	for( n = 0; n < count; n++ ) {
		trap_GetConfigString( CS_PLAYERS + n, info, MAX_INFO_STRING );

		if (info[0]) {
			Q_strncpyz( uiInfo.playerNames[uiInfo.playerCount], Info_ValueForKey( info, "n" ), MAX_NAME_LENGTH );
			Q_CleanStr( uiInfo.playerNames[uiInfo.playerCount] );
			uiInfo.playerIndexes[uiInfo.playerCount] = n;
			uiInfo.playerCount++;
			team2 = atoi(Info_ValueForKey(info, "t"));
			if (team2 == team && n != uiInfo.playerNumber) {
				Q_strncpyz( uiInfo.teamNames[uiInfo.myTeamCount], Info_ValueForKey( info, "n" ), MAX_NAME_LENGTH );
				Q_CleanStr( uiInfo.teamNames[uiInfo.myTeamCount] );
				uiInfo.teamClientNums[uiInfo.myTeamCount] = n;
				if (uiInfo.playerNumber == n) {
					playerTeamNumber = uiInfo.myTeamCount;
				}
				uiInfo.myTeamCount++;
			}
		}
	}

	if (!uiInfo.teamLeader) {
		trap_Cvar_Set("cg_selectedPlayer", va("%d", playerTeamNumber));
	}

	n = trap_Cvar_VariableValue("cg_selectedPlayer");
	if (n < 0 || n > uiInfo.myTeamCount) {
		n = 0;
	}


	if (n < uiInfo.myTeamCount) {
		trap_Cvar_Set("cg_selectedPlayerName", uiInfo.teamNames[n]);
	}
	else
	{
		trap_Cvar_Set("cg_selectedPlayerName", "Everyone");
	}

	if (!team || team == TEAM_SPECTATOR || !uiInfo.teamLeader)
	{
		n = uiInfo.myTeamCount;
		trap_Cvar_Set("cg_selectedPlayer", va("%d", n));
		trap_Cvar_Set("cg_selectedPlayerName", "N/A");
	}
}


static void UI_DrawSelectedPlayer(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) {
	if (uiInfo.uiDC.realTime > uiInfo.playerRefresh) {
		uiInfo.playerRefresh = uiInfo.uiDC.realTime + 3000;
		UI_BuildPlayerList();
	}
  Text_Paint(rect->x, rect->y, scale, color, UI_Cvar_VariableString("cg_selectedPlayerName"), 0, 0, textStyle, iMenuFont);
}

static void UI_DrawServerRefreshDate(rectDef_t *rect, float scale, vec4_t color, int textStyle, int iMenuFont) 
{
	/* R13: the server-filter sidebar is narrower than the date and label
	 * combined. Its taller refresh item opts into two fitted lines. */
	if (rect->h >= 32.0f && rect->w > 0.0f)
	{
		char fitted[256], buff[64];
		float lineHeight = Text_Height("Ag", scale, iMenuFont) + 3.0f;
		if (uiInfo.serverStatus.refreshActive)
		{
			vec4_t lowLight, newColor;
			int i;
			for (i = 0; i < 4; ++i) lowLight[i] = 0.8f * color[i];
			LerpColor(color, lowLight, newColor, 0.5+0.5*sin((float)(uiInfo.uiDC.realTime / PULSE_DIVISOR)));
			trap_SP_GetStringTextString("MP_INGAME_GETTINGINFOFORSERVERS", holdSPString, sizeof(holdSPString));
			UI_FitMenuLine(va((char *)holdSPString, trap_LAN_GetServerCount(ui_netSource.integer)),
				fitted, sizeof(fitted), rect->w - 2, scale, iMenuFont);
			Text_Paint(rect->x, rect->y, scale, newColor, fitted, 0, 0, textStyle | STYLE_TOP_ALIGN, iMenuFont);
		}
		else
		{
			Q_strncpyz(buff, UI_Cvar_VariableString(va("ui_lastServerRefresh_%i", ui_netSource.integer)), sizeof(buff));
			trap_SP_GetStringTextString("MP_INGAME_SERVER_REFRESHTIME", holdSPString, sizeof(holdSPString));
			UI_FitMenuLine(va("%s:", holdSPString), fitted, sizeof(fitted), rect->w - 2, scale, iMenuFont);
			Text_Paint(rect->x, rect->y, scale, color, fitted, 0, 0, textStyle | STYLE_TOP_ALIGN, iMenuFont);
			UI_FitMenuLine(buff, fitted, sizeof(fitted), rect->w - 2, scale, iMenuFont);
			Text_Paint(rect->x, rect->y + lineHeight, scale, color, fitted, 0, 0, textStyle | STYLE_TOP_ALIGN, iMenuFont);
		}
		return;
	}
	if (uiInfo.serverStatus.refreshActive) 
	{
		vec4_t lowLight, newColor;
		lowLight[0] = 0.8 * color[0]; 
		lowLight[1] = 0.8 * color[1]; 
		lowLight[2] = 0.8 * color[2]; 
		lowLight[3] = 0.8 * color[3]; 
		LerpColor(color,lowLight,newColor,0.5+0.5*sin((float)(uiInfo.uiDC.realTime / PULSE_DIVISOR)));

		trap_SP_GetStringTextString("MP_INGAME_GETTINGINFOFORSERVERS", holdSPString, sizeof(holdSPString));
		Text_Paint(rect->x, rect->y, scale, newColor, va((char *) holdSPString, trap_LAN_GetServerCount(ui_netSource.integer)), 0, 0, textStyle, iMenuFont);
	} 
	else 
	{
		char buff[64];
		Q_strncpyz(buff, UI_Cvar_VariableString(va("ui_lastServerRefresh_%i", ui_netSource.integer)), 64);
		trap_SP_GetStringTextString("MP_INGAME_SERVER_REFRESHTIME", holdSPString, sizeof(holdSPString));

		Text_Paint(rect->x, rect->y, scale, color, va("%s: %s", holdSPString, buff), 0, 0, textStyle, iMenuFont);
	}
}

static void UI_DrawServerMOTD(rectDef_t *rect, float scale, vec4_t color, int iMenuFont) {
	if (uiInfo.serverStatus.motdLen) {
		float maxX;
	 
		if (uiInfo.serverStatus.motdWidth == -1) {
			uiInfo.serverStatus.motdWidth = 0;
			uiInfo.serverStatus.motdPaintX = rect->x + 1;
			uiInfo.serverStatus.motdPaintX2 = -1;
		}

		if (uiInfo.serverStatus.motdOffset > uiInfo.serverStatus.motdLen) {
			uiInfo.serverStatus.motdOffset = 0;
			uiInfo.serverStatus.motdPaintX = rect->x + 1;
			uiInfo.serverStatus.motdPaintX2 = -1;
		}

		if (uiInfo.uiDC.realTime > uiInfo.serverStatus.motdTime) {
			uiInfo.serverStatus.motdTime = uiInfo.uiDC.realTime + 10;
			if (uiInfo.serverStatus.motdPaintX <= rect->x + 2) {
				if (uiInfo.serverStatus.motdOffset < uiInfo.serverStatus.motdLen) {
					uiInfo.serverStatus.motdPaintX += Text_Width(&uiInfo.serverStatus.motd[uiInfo.serverStatus.motdOffset], scale, 1) - 1;
					uiInfo.serverStatus.motdOffset++;
				} else {
					uiInfo.serverStatus.motdOffset = 0;
					if (uiInfo.serverStatus.motdPaintX2 >= 0) {
						uiInfo.serverStatus.motdPaintX = uiInfo.serverStatus.motdPaintX2;
					} else {
						uiInfo.serverStatus.motdPaintX = rect->x + rect->w - 2;
					}
					uiInfo.serverStatus.motdPaintX2 = -1;
				}
			} else {
				//serverStatus.motdPaintX--;
				uiInfo.serverStatus.motdPaintX -= 2;
				if (uiInfo.serverStatus.motdPaintX2 >= 0) {
					//serverStatus.motdPaintX2--;
					uiInfo.serverStatus.motdPaintX2 -= 2;
				}
			}
		}

		maxX = rect->x + rect->w - 2;
		Text_Paint_Limit(&maxX, uiInfo.serverStatus.motdPaintX, rect->y + rect->h - 3, scale, color, &uiInfo.serverStatus.motd[uiInfo.serverStatus.motdOffset], 0, 0, iMenuFont); 
		if (uiInfo.serverStatus.motdPaintX2 >= 0) {
			float maxX2 = rect->x + rect->w - 2;
			Text_Paint_Limit(&maxX2, uiInfo.serverStatus.motdPaintX2, rect->y + rect->h - 3, scale, color, uiInfo.serverStatus.motd, 0, uiInfo.serverStatus.motdOffset, iMenuFont); 
		}
		if (uiInfo.serverStatus.motdOffset && maxX > 0) {
			// if we have an offset ( we are skipping the first part of the string ) and we fit the string
			if (uiInfo.serverStatus.motdPaintX2 == -1) {
						uiInfo.serverStatus.motdPaintX2 = rect->x + rect->w - 2;
			}
		} else {
			uiInfo.serverStatus.motdPaintX2 = -1;
		}

	}
}

static void UI_DrawKeyBindStatus(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) {
//	int ofs = 0; TTimo: unused
	if (Display_KeyBindPending()) 
	{
		Text_Paint(rect->x, rect->y, scale, color, UI_GetStringEdString("MP_INGAME", "WAITING_FOR_NEW_KEY"), 0, 0, textStyle,iMenuFont);
	} else {
//		Text_Paint(rect->x, rect->y, scale, color, "Press ENTER or CLICK to change, Press BACKSPACE to clear", 0, 0, textStyle,iMenuFont);
	}
}

static void UI_DrawGLInfo(rectDef_t *rect, float scale, vec4_t color, int textStyle,int iMenuFont) 
{
	char * eptr;
	char buff[4096];
	const char *lines[128];
	int y, numLines, i;

	Text_Paint(rect->x + 2, rect->y, scale, color, va((char *)OBP_LocalText("OBP_RUNTIME_GL_VENDOR_S_6628E843F2", "GL_VENDOR: %s"), uiInfo.uiDC.glconfig.vendor_string), 0, rect->w, textStyle,iMenuFont);
	Text_Paint(rect->x + 2, rect->y + 15, scale, color, va((char *)OBP_LocalText("OBP_RUNTIME_GL_VERSION_S_S_DF76165F26", "GL_VERSION: %s: %s"), uiInfo.uiDC.glconfig.version_string,uiInfo.uiDC.glconfig.renderer_string), 0, rect->w, textStyle,iMenuFont);
	Text_Paint(rect->x + 2, rect->y + 30, scale, color, va ((char *)OBP_LocalText("OBP_RUNTIME_GL_PIXELFORMAT_COLOR_D_BITS_Z_D_BITS_STENCIL_D_BITS_D0914F0C5F", "GL_PIXELFORMAT: color(%d-bits) Z(%d-bits) stencil(%d-bits)"), uiInfo.uiDC.glconfig.colorBits, uiInfo.uiDC.glconfig.depthBits, uiInfo.uiDC.glconfig.stencilBits), 0, rect->w, textStyle,iMenuFont);

	// build null terminated extension strings
	Q_strncpyz(buff, uiInfo.uiDC.glconfig.extensions_string, 4096);
	eptr = buff;
	y = rect->y + 45;
	numLines = 0;
	while ( y < rect->y + rect->h && *eptr )
	{
		while ( *eptr && *eptr == ' ' )
			*eptr++ = '\0';

		// track start of valid string
		if (*eptr && *eptr != ' ') 
		{
			lines[numLines++] = eptr;
		}

		while ( *eptr && *eptr != ' ' )
			eptr++;
	}

	i = 0;
	while (i < numLines) 
	{
		Text_Paint(rect->x + 2, y, scale, color, lines[i++], 0, (rect->w/2), textStyle,iMenuFont);
		if (i < numLines) 
		{
			Text_Paint(rect->x + rect->w / 2, y, scale, color, lines[i++], 0, (rect->w/2), textStyle,iMenuFont);
		}
		y += 10;
		if (y > rect->y + rect->h - 11) 
		{
			break;
		}
	}


}

/*
=================
UI_Version
=================
*/
static void UI_Version(rectDef_t *rect, float scale, vec4_t color, int iMenuFont) 
{
	int width;
	
	width = uiInfo.uiDC.textWidth(Q3_VERSION, scale, iMenuFont);

	uiInfo.uiDC.drawText(rect->x - width, rect->y, scale, color, Q3_VERSION, 0, 0, 0, iMenuFont);
}

/*
=================
UI_OwnerDraw
=================
*/
// FIXME: table drive
//
/* Consume one font-measured objective line. Wrapping belongs to the UI font and
 * panel, rather than the unrelated cgame caption font or a fixed character count. */
static const char *UI_CampaignObjectiveLine(const char *text, char *line, int size,
    float width, float scale, int font, char *color)
{
    const char *wordBreak = NULL;
    char breakColor[16] = "";
    int used, breakUsed = 0, prefix;
    while (*text == ' ' || *text == '\r') ++text;
    Q_strncpyz(line, color, size);
    prefix = used = (int)strlen(line);
    while (*text && *text != '\n') {
        int advance = Q_ColorStringLength(text);
        qboolean isColor = advance > 0;
        if (!advance) {
            trap_AnyLanguage_ReadCharFromString(text, &advance, NULL);
            if (advance < 1 || advance > 4 || advance > (int)strlen(text)) advance = 1;
        }
        if (used + advance >= size) break;
        memcpy(line + used, text, advance);
        line[used + advance] = 0;
        if (!isColor && Text_Width(line, scale, font) > width && used > prefix) {
            line[used] = 0;
            if (wordBreak) {
                text = wordBreak;
                used = breakUsed;
                Q_strncpyz(color, breakColor, 16);
            }
            break;
        }
        if (isColor) {
            int n = advance < 15 ? advance : 15;
            memcpy(color, text, n); color[n] = 0;
        }
        used += advance;
        text += advance;
        if (!isColor && (text[-1] == ' ' || !trap_Language_UsesSpaces())) {
            wordBreak = text;
            breakUsed = used;
            Q_strncpyz(breakColor, color, sizeof(breakColor));
        }
    }
    line[used] = 0;
    if (*text == '\n') ++text;
    return text;
}

/* These clues are authored parts of the JK2 objectives, not decorative icons.
 * Preserve the original texture/aspect ratio from codeJK2/cgame/cg_info.cpp. */
static const char *UI_CampaignObjectiveGraphic(int id, float *width, float *height)
{
    const char *name;
    if (id < 0 || id >= CAMPAIGN_OBJECTIVE_COUNT) return NULL;
    name = campaignObjectives[id];
    *width = *height = 32;
    if (!strcmp(name, "DOOM_COMM_OBJ4")) {
        *width = 128;
        return "textures/system/securitycode";
    }
    if (!strcmp(name, "KEJIM_POST_OBJ3")) return "textures/system/securitycode_red";
    if (!strcmp(name, "KEJIM_POST_OBJ4")) return "textures/system/securitycode_green";
    if (!strcmp(name, "KEJIM_POST_OBJ5")) return "textures/system/securitycode_blue";
    return NULL;
}

static void UI_DrawCampaignObjectives(rectDef_t *rect, float scale, vec4_t color, int style, int font)
{
    char states[CAMPAIGN_OBJECTIVE_COUNT + 1], text[4096], entry[4352], line[512];
    int pass, i, total = 0, pages = 1, page, first, rows;
    float height = Text_Height("A", scale, font), step;
    if (!BG_IsCooperativeGametype((int)trap_Cvar_VariableValue("g_gametype"))) return;
    if (rect->w < 16 || rect->h < 16) return;
    if (height < 1) height = 14;
    step = height + 4;
    rows = (int)(rect->h / step);
    if (rows < 1) rows = 1;
    page = (int)trap_Cvar_VariableValue("ui_campaignObjectivePage");
    if (page < 0) page = 0;
    states[0] = 0;
    trap_GetConfigString(CS_CAMPAIGN_OBJECTIVES, states, sizeof(states));
    // Count before drawing: every visible objective remains reachable, including
    // long translations and objectives from the end of either campaign's table.
    for (pass = 0; pass < 2; ++pass) {
        int index = 0;
        first = page * rows;
        for (i = 0; i < CAMPAIGN_OBJECTIVE_COUNT && states[i]; ++i) {
            const char *cursor, *graphic;
            float graphicWidth, graphicHeight;
            char activeColor[16] = "";
            int state = states[i] - '0';
            if (state < 1 || state > 5 || !(state & 1)) continue;
            text[0] = 0;
            if (!trap_SP_GetStringTextString(va("OBJECTIVES_%s", campaignObjectives[i]), text, sizeof(text)) ||
                !*text || !strncmp(text, "??", 2)) Q_strncpyz(text, campaignObjectives[i], sizeof(text));
            Com_sprintf(entry, sizeof(entry), "%s %s", state == 3 ? "^2[+]^7" : state == 5 ? "^1[x]^7" : "[ ]", text);
            cursor = entry;
            while (*cursor) {
                cursor = UI_CampaignObjectiveLine(cursor, line, sizeof(line), rect->w, scale, font, activeColor);
                if (pass && index >= first && index < first + rows)
                    Text_Paint(rect->x, rect->y + (index - first) * step, scale, color, line, 0, 0, style, font);
                ++index;
            }
            graphic = UI_CampaignObjectiveGraphic(i, &graphicWidth, &graphicHeight);
            if (graphic) {
                /* Start five units after the previous text's measured bottom.
                 * Reserve complete rows, including a five-unit lower gap, in
                 * both passes. A clue moves intact to the next page if needed. */
                const float top = height + 5 - step;
                float available = rows * step;
                int graphicRows;
                if (available > rect->h) available = rect->h;
                available -= top + 5;
                if (available <= 0) continue;
                if (graphicWidth > rect->w) {
                    graphicHeight *= rect->w / graphicWidth;
                    graphicWidth = rect->w;
                }
                if (graphicHeight > available) {
                    graphicWidth *= available / graphicHeight;
                    graphicHeight = available;
                }
                graphicRows = (int)ceilf((top + graphicHeight + 5) / step);
                if (graphicRows > rows) graphicRows = rows;
                if (index % rows + graphicRows > rows) index += rows - index % rows;
                if (pass && index >= first && index + graphicRows <= first + rows) {
                    qhandle_t shader = trap_R_RegisterShaderNoMip(graphic);
                    if (shader) {
                        trap_R_SetColor(NULL);
                        UI_DrawHandlePic(rect->x + (rect->w - graphicWidth) * .5f,
                            rect->y + (index - first) * step + top,
                            graphicWidth, graphicHeight, shader);
                    }
                }
                index += graphicRows;
            }
        }
        if (!pass) {
            total = index;
            pages = total ? (total + rows - 1) / rows : 1;
            if (page >= pages) page = pages - 1;
        }
    }
    if (!total) {
        text[0] = 0;
        if (!trap_SP_GetStringTextString("SP_INGAME_OBJNONE", text, sizeof(text)) || !*text || !strncmp(text, "??", 2))
            Q_strncpyz(text, "No mission objectives.", sizeof(text));
        // An empty-state translation uses the same panel width as an objective.
        {
            const char *cursor = text;
            char activeColor[16] = "";
            for (i = 0; *cursor && i < rows; ++i) {
                cursor = UI_CampaignObjectiveLine(cursor, line, sizeof(line), rect->w, scale, font, activeColor);
                Text_Paint(rect->x, rect->y + i * step, scale, color, line, 0, 0, style, font);
            }
        }
    }
    trap_Cvar_Set("ui_campaignObjectivePage", va("%d", page));
    trap_Cvar_Set("ui_campaignObjectivePages", va("%d", pages));
    trap_Cvar_Set("ui_campaignObjectivePageLabel", va("%d / %d", page + 1, pages));
    trap_Cvar_Set("ui_campaignObjectivePrevious", page > 0 ? "1" : "0");
    trap_Cvar_Set("ui_campaignObjectiveNext", page + 1 < pages ? "1" : "0");
}

static void UI_OwnerDraw(float x, float y, float w, float h, float text_x, float text_y, int ownerDraw, int ownerDrawFlags, int align, float special, float scale, vec4_t color, qhandle_t shader, int textStyle,int iMenuFont) 
{
	rectDef_t rect;
	int findex;
	int drawRank = 0, iUse = 0;

	rect.x = x + text_x;
	rect.y = y + text_y;
	rect.w = w;
	rect.h = h;

	//[NewUI]
	if(IsForceRank(ownerDraw))
	{
		//[ExpSys]
		findex = UI_ForceRankIndexForOwnerDraw(ownerDraw);
		//findex = (ownerDraw - UI_FORCE_RANK)-1;
		//[/ExpSys]
		//this will give us the index as long as UI_FORCE_RANK is always one below the first force rank index
		//[ForceSys]
		//allow dark/light powers at the same time.
		if (uiRank[findex].forceSide)
		//if (uiForcePowerDarkLight[findex] && uiForceSide != uiForcePowerDarkLight[findex])
		//[/ForceSys]
		{
			color[0] *= 0.5;
			color[1] *= 0.5;
			color[2] *= 0.5;
		}
		/*
		else if (uiForceRank < UI_ForceColorMinRank[bgForcePowerCost[findex][FORCE_LEVEL_1]])
		{
			color[0] *= 0.5;
			color[1] *= 0.5;
			color[2] *= 0.5;
		}
		*/
	drawRank = uiRank[findex].uiForcePowersRank;

		UI_DrawForceStars(&rect, scale, color, textStyle, findex, drawRank, 0, NUM_FORCE_POWER_LEVELS-1);
		return;
	}
	//[/NewUI]

  switch (UI_TeamMemberDrawType(ownerDraw, &iUse)) 
  {
    case UI_ARMIES:
      UI_DrawBotArmy(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_CAMPAIGN_OBJECTIVES:
      UI_DrawCampaignObjectives(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_HANDICAP:
      UI_DrawHandicap(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_SKIN_COLOR:
      UI_DrawSkinColor(&rect, scale, color, textStyle, uiSkinColor, TEAM_FREE, TEAM_BLUE, iMenuFont);
      break;
	case UI_FORCE_SIDE:
      UI_DrawForceSide(&rect, scale, color, textStyle, uiForceSide, 1, 2, iMenuFont);
      break;
	case UI_JEDI_NONJEDI:
      UI_DrawJediNonJedi(&rect, scale, color, textStyle, uiJediNonJedi, 0, 1, iMenuFont);
      break;
    case UI_FORCE_POINTS:
      UI_DrawGenericNum(&rect, scale, color, textStyle, uiForceAvailable, 1, forceMasteryPoints[MAX_FORCE_RANK], ownerDraw,iMenuFont);
      break;
	//racc - this shouldn't be used anymore since the experience system uses g_forceMaxRank differently.
	case UI_FORCE_MASTERY_SET:
      UI_DrawForceMastery(&rect, scale, color, textStyle, uiForceRank, 0, MAX_FORCE_RANK, iMenuFont);
      break;
    case UI_FORCE_RANK:
      UI_DrawForceMastery(&rect, scale, color, textStyle, uiForceRank, 0, MAX_FORCE_RANK, iMenuFont);
      break;
    case UI_EFFECTS:
      UI_DrawEffects(&rect, scale, color);
      break;
    case UI_PLAYERMODEL:
      //UI_DrawPlayerModel(&rect);
      break;
    case UI_CLANNAME:
      UI_DrawClanName(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_CLANLOGO:
      UI_DrawClanLogo(&rect, scale, color);
      break;
    case UI_CLANCINEMATIC:
      UI_DrawClanCinematic(&rect, scale, color);
      break;
    case UI_PREVIEWCINEMATIC:
      UI_DrawPreviewCinematic(&rect, scale, color);
      break;
    case UI_GAMETYPE:
      UI_DrawGameType(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_NETGAMETYPE:
      UI_DrawNetGameType(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_AUTOSWITCHLIST:
      UI_DrawAutoSwitch(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_JOINGAMETYPE:
	  UI_DrawJoinGameType(&rect, scale, color, textStyle, iMenuFont);
	  break;
    case UI_MAPPREVIEW:
      UI_DrawMapPreview(&rect, scale, color, qtrue);
      break;
    case UI_MAP_TIMETOBEAT:
      UI_DrawMapTimeToBeat(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_MAPCINEMATIC:
      UI_DrawMapCinematic(&rect, scale, color, qfalse);
      break;
    case UI_STARTMAPCINEMATIC:
      UI_DrawMapCinematic(&rect, scale, color, qtrue);
      break;
    case UI_SKILL:
      UI_DrawSkill(&rect, scale, color, textStyle, iMenuFont);
      break;
    case UI_TOTALFORCESTARS:
//      UI_DrawTotalForceStars(&rect, scale, color, textStyle);
      break;
    case UI_BLUETEAMNAME:
      UI_DrawTeamName(&rect, scale, color, qtrue, textStyle, iMenuFont);
      break;
    case UI_REDTEAMNAME:
      UI_DrawTeamName(&rect, scale, color, qfalse, textStyle, iMenuFont);
      break;
	case UI_BLUETEAM1:
      UI_DrawTeamMember(&rect, scale, color, qtrue, iUse, textStyle, iMenuFont);
      break;
	case UI_REDTEAM1:
      UI_DrawTeamMember(&rect, scale, color, qfalse, iUse, textStyle, iMenuFont);
      break;
		case UI_NETSOURCE:
      UI_DrawNetSource(&rect, scale, color, textStyle, iMenuFont);
			break;
    case UI_NETMAPPREVIEW:
      UI_DrawNetMapPreview(&rect, scale, color);
      break;
    case UI_NETMAPCINEMATIC:
      UI_DrawNetMapCinematic(&rect, scale, color);
      break;
		case UI_NETFILTER:
      UI_DrawNetFilter(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_TIER:
			UI_DrawTier(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_OPPONENTMODEL:
			//UI_DrawOpponent(&rect);
			break;
		case UI_TIERMAP1:
			UI_DrawTierMap(&rect, 0);
			break;
		case UI_TIERMAP2:
			UI_DrawTierMap(&rect, 1);
			break;
		case UI_TIERMAP3:
			UI_DrawTierMap(&rect, 2);
			break;
		case UI_PLAYERLOGO:
			UI_DrawPlayerLogo(&rect, color);
			break;
		case UI_PLAYERLOGO_METAL:
			UI_DrawPlayerLogoMetal(&rect, color);
			break;
		case UI_PLAYERLOGO_NAME:
			UI_DrawPlayerLogoName(&rect, color);
			break;
		case UI_OPPONENTLOGO:
			UI_DrawOpponentLogo(&rect, color);
			break;
		case UI_OPPONENTLOGO_METAL:
			UI_DrawOpponentLogoMetal(&rect, color);
			break;
		case UI_OPPONENTLOGO_NAME:
			UI_DrawOpponentLogoName(&rect, color);
			break;
		case UI_TIER_MAPNAME:
			UI_DrawTierMapName(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_TIER_GAMETYPE:
			UI_DrawTierGameType(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_ALLMAPS_SELECTION:
			UI_DrawAllMapsSelection(&rect, scale, color, textStyle, qtrue, iMenuFont);
			break;
		case UI_MAPS_SELECTION:
			UI_DrawAllMapsSelection(&rect, scale, color, textStyle, qfalse, iMenuFont);
			break;
		case UI_OPPONENT_NAME:
			UI_DrawOpponentName(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_PLAYERNAME:
			UI_DrawPlayerName(&rect, scale, color, textStyle,iMenuFont);
			break;
		case UI_BOTNAME:
			UI_DrawBotName(&rect, scale, color, textStyle,iMenuFont);
			break;
		case UI_BOTSKILL:
			UI_DrawBotSkill(&rect, scale, color, textStyle,iMenuFont);
			break;
		case UI_REDBLUE:
			UI_DrawRedBlue(&rect, scale, color, textStyle,iMenuFont);
			break;
		case UI_CROSSHAIR:
			UI_DrawCrosshair(&rect, scale, color);
			break;
		case UI_SELECTEDPLAYER:
			UI_DrawSelectedPlayer(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_SERVERREFRESHDATE:
			UI_DrawServerRefreshDate(&rect, scale, color, textStyle, iMenuFont);
			break;
		case UI_SERVERMOTD:
			UI_DrawServerMOTD(&rect, scale, color, iMenuFont);
			break;
		case UI_GLINFO:
			UI_DrawGLInfo(&rect,scale, color, textStyle, iMenuFont);
			break;
		case UI_KEYBINDSTATUS:
			UI_DrawKeyBindStatus(&rect,scale, color, textStyle,iMenuFont);
			break;
		case UI_VERSION:
			UI_Version(&rect, scale, color, iMenuFont);
			break;
    default:
      break;
  }

}

static qboolean UI_OwnerDrawVisible(int flags) {
	qboolean vis = qtrue;

	while (flags) {

		if (flags & UI_SHOW_FFA) {
			if (trap_Cvar_VariableValue("g_gametype") != GT_FFA && trap_Cvar_VariableValue("g_gametype") != GT_HOLOCRON && trap_Cvar_VariableValue("g_gametype") != GT_JEDIMASTER) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_FFA;
		}

		if (flags & UI_SHOW_NOTFFA) {
			if (trap_Cvar_VariableValue("g_gametype") == GT_FFA || trap_Cvar_VariableValue("g_gametype") == GT_HOLOCRON || trap_Cvar_VariableValue("g_gametype") != GT_JEDIMASTER) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NOTFFA;
		}

		if (flags & UI_SHOW_LEADER) {
			// these need to show when this client can give orders to a player or a group
			if (!uiInfo.teamLeader) {
				vis = qfalse;
			} else {
				// if showing yourself
				if (ui_selectedPlayer.integer < uiInfo.myTeamCount && uiInfo.teamClientNums[ui_selectedPlayer.integer] == uiInfo.playerNumber) { 
					vis = qfalse;
				}
			}
			flags &= ~UI_SHOW_LEADER;
		} 
		if (flags & UI_SHOW_NOTLEADER) {
			// these need to show when this client is assigning their own status or they are NOT the leader
			if (uiInfo.teamLeader) {
				// if not showing yourself
				if (!(ui_selectedPlayer.integer < uiInfo.myTeamCount && uiInfo.teamClientNums[ui_selectedPlayer.integer] == uiInfo.playerNumber)) { 
					vis = qfalse;
				}
				// these need to show when this client can give orders to a player or a group
			}
			flags &= ~UI_SHOW_NOTLEADER;
		} 
		if (flags & UI_SHOW_FAVORITESERVERS) {
			// this assumes you only put this type of display flag on something showing in the proper context
			if (ui_netSource.integer != AS_FAVORITES) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_FAVORITESERVERS;
		} 
		if (flags & UI_SHOW_NOTFAVORITESERVERS) {
			// this assumes you only put this type of display flag on something showing in the proper context
			if (ui_netSource.integer == AS_FAVORITES) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NOTFAVORITESERVERS;
		} 
		if (flags & UI_SHOW_ANYTEAMGAME) {
			if (!BG_IsTeamGametype(uiInfo.gameTypes[ui_gameType.integer].gtEnum)) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_ANYTEAMGAME;
		} 
		if (flags & UI_SHOW_ANYNONTEAMGAME) {
			if (BG_IsTeamGametype(uiInfo.gameTypes[ui_gameType.integer].gtEnum)) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_ANYNONTEAMGAME;
		} 
		if (flags & UI_SHOW_NETANYTEAMGAME) {
			if (!BG_IsTeamGametype(uiInfo.gameTypes[ui_netGameType.integer].gtEnum)) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NETANYTEAMGAME;
		} 
		if (flags & UI_SHOW_NETANYNONTEAMGAME) {
			if (BG_IsTeamGametype(uiInfo.gameTypes[ui_netGameType.integer].gtEnum)) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NETANYNONTEAMGAME;
		} 
		if (flags & UI_SHOW_NEWHIGHSCORE) {
			if (uiInfo.newHighScoreTime < uiInfo.uiDC.realTime) {
				vis = qfalse;
			} else {
				if (uiInfo.soundHighScore) {
					if (trap_Cvar_VariableValue("sv_killserver") == 0) {
						// wait on server to go down before playing sound
						//trap_S_StartLocalSound(uiInfo.newHighScoreSound, CHAN_ANNOUNCER);
						uiInfo.soundHighScore = qfalse;
					}
				}
			}
			flags &= ~UI_SHOW_NEWHIGHSCORE;
		} 
		if (flags & UI_SHOW_NEWBESTTIME) {
			if (uiInfo.newBestTime < uiInfo.uiDC.realTime) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NEWBESTTIME;
		} 
		if (flags & UI_SHOW_DEMOAVAILABLE) {
			if (!uiInfo.demoAvailable) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_DEMOAVAILABLE;
		} else {
			flags = 0;
		}
	}
  return vis;
}

static qboolean UI_Handicap_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
    int h;
    h = Com_Clamp( 5, 100, trap_Cvar_VariableValue("handicap") );
		if (key == A_MOUSE2) {
	    h -= 5;
		} else {
	    h += 5;
		}
    if (h > 100) {
      h = 5;
    } else if (h < 0) {
			h = 100;
		}
  	trap_Cvar_Set( "handicap", va( "%i", h) );
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_Effects_HandleKey(int flags, float *special, int key) {
	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		
		if ( !UI_TrueJediEnabled() )
		{
			char info[MAX_INFO_STRING];
			int team = (int)(trap_Cvar_VariableValue("ui_myteam"));
			trap_GetConfigString(CS_SERVERINFO, info, sizeof(info));

			if (atoi(Info_ValueForKey(info, "g_gametype")) != GT_SINGLEPLAYER &&
				(team == TEAM_RED || team == TEAM_BLUE))
			{
				return qfalse;
			}
		}
				
		if (key == A_MOUSE2) {
			uiInfo.effectsColor--;
		} else {
			uiInfo.effectsColor++;
		}
		
		if( uiInfo.effectsColor > 5 ) {
			uiInfo.effectsColor = 0;
		} else if (uiInfo.effectsColor < 0) {
			uiInfo.effectsColor = 5;
		}
		
		trap_Cvar_SetValue( "color1", /*uitogamecode[uiInfo.effectsColor]*/uiInfo.effectsColor );
		return qtrue;
	}
	return qfalse;
}

extern void	Item_RunScript(itemDef_t *item, const char *s);		//from ui_shared;

// For hot keys on the chat main menu.
static qboolean UI_Chat_Main_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "attack");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "defend");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "request");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "reply");
	}
	else if ((key == A_5) || ( key == A_PERCENT))
	{
		item = Menu_FindItemByName(menu, "spot");
	}
	else if ((key == A_6) || ( key == A_CARET))
	{
		item = Menu_FindItemByName(menu, "tactics");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Attack_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "att_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "att_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "att_03");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Defend_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "def_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "def_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "def_03");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "def_04");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Request_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "req_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "req_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "req_03");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "req_04");
	}
	else if ((key == A_5) || ( key == A_PERCENT))
	{
		item = Menu_FindItemByName(menu, "req_05");
	}
	else if ((key == A_6) || ( key == A_CARET))
	{
		item = Menu_FindItemByName(menu, "req_06");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Reply_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "rep_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "rep_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "rep_03");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "rep_04");
	}
	else if ((key == A_5) || ( key == A_PERCENT))
	{
		item = Menu_FindItemByName(menu, "rep_05");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Spot_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "spot_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "spot_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "spot_03");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "spot_04");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

// For hot keys on the chat main menu.
static qboolean UI_Chat_Tactical_HandleKey(int key) 
{
	menuDef_t *menu;
	itemDef_t *item;

	menu = Menu_GetFocused();	

	if (!menu)
	{
		return (qfalse);
	}

	if ((key == A_1) || ( key == A_PLING))
	{
		item = Menu_FindItemByName(menu, "tac_01");
	}
	else if ((key == A_2) || ( key == A_AT))
	{
		item = Menu_FindItemByName(menu, "tac_02");
	}
	else if ((key == A_3) || ( key == A_HASH))
	{
		item = Menu_FindItemByName(menu, "tac_03");
	}
	else if ((key == A_4) || ( key == A_STRING))
	{
		item = Menu_FindItemByName(menu, "tac_04");
	}
	else if ((key == A_5) || ( key == A_PERCENT))
	{
		item = Menu_FindItemByName(menu, "tac_05");
	}
	else if ((key == A_6) || ( key == A_CARET))
	{
		item = Menu_FindItemByName(menu, "tac_06");
	}
	else
	{
		return (qfalse);
	}

	if (item)
	{
	    Item_RunScript(item, item->action);
	}

	return (qtrue);
}

static qboolean UI_GameType_HandleKey(int flags, float *special, int key, qboolean resetMap) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		int oldCount = UI_MapCountByGameType(qtrue);

		// hard coded mess here
		if (key == A_MOUSE2) {
			ui_gameType.integer--;
			if (ui_gameType.integer == 2) {
				ui_gameType.integer = 1;
			} else if (ui_gameType.integer < 2) {
				ui_gameType.integer = uiInfo.numGameTypes - 1;
			}
		} else {
			ui_gameType.integer++;
			if (ui_gameType.integer >= uiInfo.numGameTypes) {
				ui_gameType.integer = 1;
			} else if (ui_gameType.integer == 2) {
				ui_gameType.integer = 3;
			}
		}
    
		trap_Cvar_Set("ui_gameType", va("%d", ui_gameType.integer));
		UI_SetCapFragLimits(qtrue);
		UI_LoadBestScores(uiInfo.mapList[ui_currentMap.integer].mapLoadName, uiInfo.gameTypes[ui_gameType.integer].gtEnum);
		if (resetMap && oldCount != UI_MapCountByGameType(qtrue)) {
	  	trap_Cvar_Set( "ui_currentMap", "0");
			Menu_SetFeederSelection(NULL, FEEDER_MAPS, 0, NULL);
		}
    return qtrue;
  }
  return qfalse;
}

//[UITweaks]
//we want to be able to select seige in solo mode.
/*
// If we're in the solo menu, don't let them see siege maps.
static qboolean UI_InSoloMenu( void )
{
	menuDef_t *menu;
	itemDef_t *item;
	char *name = "solo_gametypefield";

	menu = Menu_GetFocused();	// Get current menu (either video or ingame video, I would assume)

	if (!menu)
	{
		return (qfalse);
	}

	item = Menu_FindItemByName(menu, name);
	if (item)
	{
		return qtrue;
	}

	return (qfalse);
}
*/
//[/UITweaks]

static qboolean UI_NetGameType_HandleKey(int flags, float *special, int key) 
{
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) 
  {
	if (key == A_MOUSE2) 
	{
		ui_netGameType.integer--;
		//[UITweaks]
		//we want to be able to select seige in solo mode.
		/*
		if (UI_InSoloMenu())
		{
			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_SIEGE)
			{
				ui_netGameType.integer--;
			}
		}
		*/
		//[/UITweaks]
	} 
	else 
	{
		ui_netGameType.integer++;
		//[UITweaks]
		//we want to be able to select seige in solo mode.
		/*
		if (UI_InSoloMenu())
		{
			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_SIEGE)
			{
				ui_netGameType.integer++;
			}
		}
		*/
		//[/UITweaks]
	}

    if (ui_netGameType.integer < 0) 
	{
		ui_netGameType.integer = uiInfo.numGameTypes - 1;
	} 
	else if (ui_netGameType.integer >= uiInfo.numGameTypes) 
	{
		ui_netGameType.integer = 0;
    } 

  	trap_Cvar_Set( "ui_netGameType", va("%d", ui_netGameType.integer));
  	trap_Cvar_Set( "ui_actualnetGameType", va("%d", uiInfo.gameTypes[ui_netGameType.integer].gtEnum));
  	trap_Cvar_Set( "ui_currentNetMap", "0");
		UI_MapCountByGameType(qfalse);
		Menu_SetFeederSelection(NULL, FEEDER_ALLMAPS, 0, NULL);
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_AutoSwitch_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
	 int switchVal = trap_Cvar_VariableValue("cg_autoswitch");

		if (key == A_MOUSE2) {
			switchVal--;
		} else {
			switchVal++;
		}

    if (switchVal < 0)
	{
		switchVal = 2;
	}
	else if (switchVal >= 3)
	{
      switchVal = 0;
    } 

  	trap_Cvar_Set( "cg_autoswitch", va("%i", switchVal));
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_JoinGameType_HandleKey(int flags, float *special, int key) {
	if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {

		if (key == A_MOUSE2) {
			ui_joinGameType.integer--;
		} else {
			ui_joinGameType.integer++;
		}

		if (ui_joinGameType.integer < 0) {
			ui_joinGameType.integer = uiInfo.numJoinGameTypes - 1;
		} else if (ui_joinGameType.integer >= uiInfo.numJoinGameTypes) {
			ui_joinGameType.integer = 0;
		}

		trap_Cvar_Set( "ui_joinGameType", va("%d", ui_joinGameType.integer));
		UI_BuildServerDisplayList(qtrue);
		return qtrue;
	}
	return qfalse;
}



static qboolean UI_Skill_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
  	int i = trap_Cvar_VariableValue( "g_spSkill" );

		if (key == A_MOUSE2) {
	    i--;
		} else {
	    i++;
		}

    if (i < 1) {
			i = numSkillLevels;
		} else if (i > numSkillLevels) {
      i = 1;
    }

    trap_Cvar_Set("g_spSkill", va("%i", i));
    return qtrue;
  }
  return qfalse;
}


static qboolean UI_TeamName_HandleKey(int flags, float *special, int key, qboolean blue) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
    int i;
    i = UI_TeamIndexFromName(UI_Cvar_VariableString((blue) ? "ui_blueTeam" : "ui_redTeam"));

		if (key == A_MOUSE2) {
	    i--;
		} else {
	    i++;
		}

    if (i >= uiInfo.teamCount) {
      i = 0;
    } else if (i < 0) {
			i = uiInfo.teamCount - 1;
		}

    trap_Cvar_Set( (blue) ? "ui_blueTeam" : "ui_redTeam", uiInfo.teamList[i].teamName);

    return qtrue;
  }
  return qfalse;
}

static qboolean UI_TeamMember_HandleKey(int flags, float *special, int key, qboolean blue, int num) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		// 0 - None
		// 1 - Human
		// 2..NumCharacters - Bot
		char *cvar = va(blue ? "ui_blueteam%i" : "ui_redteam%i", num);
		int value = trap_Cvar_VariableValue(cvar);

		if (value < 1)
		{
			value = 1;
		}

		if (key == A_MOUSE2) {
			value--;
		} else {
			value++;
		}

		if (value >= UI_GetNumBots() + 2) {
			value = 1;
		} else if (value < 1) {
			value = UI_GetNumBots() + 2 - 1;
		}

		trap_Cvar_Set(cvar, va("%i", value));
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_NetSource_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		
		if (key == A_MOUSE2) {
			ui_netSource.integer--;
		} else {
			ui_netSource.integer++;
		}
    
		if (ui_netSource.integer >= numNetSources) {
      ui_netSource.integer = 0;
    } else if (ui_netSource.integer < 0) {
      ui_netSource.integer = numNetSources - 1;
		}

		trap_Cvar_Set( "ui_netSource", va("%d", ui_netSource.integer));
		UI_StartServerRefresh(qtrue);
		UI_BuildServerDisplayList(qtrue);
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_NetFilter_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {

		if (key == A_MOUSE2) {
			ui_serverFilterType.integer--;
		} else {
			ui_serverFilterType.integer++;
		}

    if (ui_serverFilterType.integer >= numServerFilters) {
      ui_serverFilterType.integer = 0;
    } else if (ui_serverFilterType.integer < 0) {
      ui_serverFilterType.integer = numServerFilters - 1;
		}
		trap_Cvar_Set( "ui_serverFilterType", va("%d", ui_serverFilterType.integer));
		UI_StartServerRefresh(qtrue);
		UI_BuildServerDisplayList(qtrue);
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_OpponentName_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		if (key == A_MOUSE2) {
			UI_PriorOpponent();
		} else {
			UI_NextOpponent();
		}
    return qtrue;
  }
  return qfalse;
}


static qboolean UI_PlayerName_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
//		int game = trap_Cvar_VariableValue("g_gametype");
		int value = uiInfo.playerIndex;

		if (key == A_MOUSE2) {
			value--;
		} else {
			value++;
		}

		/*
		if (game >= GT_TEAM) {
			if (value >= uiInfo.characterCount + 2) {
				value = 0;
			} else if (value < 0) {
				value = uiInfo.characterCount + 2 - 1;
			}
		} else {
		*/
			if (value >= uiInfo.playerCount/* + 2*/) {
				value = 0;
			} else if (value < 0) {
				value = uiInfo.playerCount/* + 2*/ - 1;
			}
		//}
		uiInfo.playerIndex = value;
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_BotName_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
//		int game = trap_Cvar_VariableValue("g_gametype");
		int value = uiInfo.botIndex;

		if (key == A_MOUSE2) {
			value--;
		} else {
			value++;
		}

		/*
		if (game >= GT_TEAM) {
			if (value >= uiInfo.characterCount + 2) {
				value = 0;
			} else if (value < 0) {
				value = uiInfo.characterCount + 2 - 1;
			}
		} else {
		*/
			if (value >= UI_GetNumBots()/* + 2*/) {
				value = 0;
			} else if (value < 0) {
				value = UI_GetNumBots()/* + 2*/ - 1;
			}
		//}
		uiInfo.botIndex = value;
    return qtrue;
  }
  return qfalse;
}

static qboolean UI_BotSkill_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		if (key == A_MOUSE2) {
			uiInfo.skillIndex--;
		} else {
			uiInfo.skillIndex++;
		}
		if (uiInfo.skillIndex >= numSkillLevels) {
			uiInfo.skillIndex = 0;
		} else if (uiInfo.skillIndex < 0) {
			uiInfo.skillIndex = numSkillLevels-1;
		}
    return qtrue;
  }
	return qfalse;
}

static qboolean UI_RedBlue_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		uiInfo.redBlue ^= 1;
		return qtrue;
	}
	return qfalse;
}

static qboolean UI_Crosshair_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		if (key == A_MOUSE2) {
			uiInfo.currentCrosshair--;
		} else {
			uiInfo.currentCrosshair++;
		}

		if (uiInfo.currentCrosshair >= NUM_CROSSHAIRS) {
			uiInfo.currentCrosshair = 0;
		} else if (uiInfo.currentCrosshair < 0) {
			uiInfo.currentCrosshair = NUM_CROSSHAIRS - 1;
		}
		trap_Cvar_Set("cg_drawCrosshair", va("%d", uiInfo.currentCrosshair)); 
		return qtrue;
	}
	return qfalse;
}



static qboolean UI_SelectedPlayer_HandleKey(int flags, float *special, int key) {
  if (key == A_MOUSE1 || key == A_MOUSE2 || key == A_ENTER || key == A_KP_ENTER) {
		int selected;

		UI_BuildPlayerList();
		if (!uiInfo.teamLeader) {
			return qfalse;
		}
		selected = trap_Cvar_VariableValue("cg_selectedPlayer");
		
		if (key == A_MOUSE2) {
			selected--;
		} else {
			selected++;
		}

		if (selected > uiInfo.myTeamCount) {
			selected = 0;
		} else if (selected < 0) {
			selected = uiInfo.myTeamCount;
		}

		if (selected == uiInfo.myTeamCount) {
		 	trap_Cvar_Set( "cg_selectedPlayerName", "Everyone");
		} else {
		 	trap_Cvar_Set( "cg_selectedPlayerName", uiInfo.teamNames[selected]);
		}
	 	trap_Cvar_Set( "cg_selectedPlayer", va("%d", selected));
	}
	return qfalse;
}

/*
static qboolean UI_VoiceChat_HandleKey(int flags, float *special, int key)
{

	qboolean ret = qfalse;

	switch(key)
	{
		case A_1:
		case A_KP_1:
			ret = qtrue;
			break;
		case A_2:
		case A_KP_2:
			ret = qtrue;
			break;

	}
  
	return ret;
}
*/


static qboolean UI_OwnerDrawHandleKey(int ownerDraw, int flags, float *special, int key) {
	int findex, iUse = 0;

	//[NewUI]
	if(IsForceRank(ownerDraw))
	{
		findex = UI_ForceRankIndexForOwnerDraw(ownerDraw);
		//this will give us the index as long as UI_FORCE_RANK is always one below the first force rank index
		return UI_ForcePowerRank_HandleKey(flags, special, key, uiRank[findex].uiForcePowersRank, 0, NUM_FORCE_POWER_LEVELS-1, ownerDraw);
	}
	//[/NewUI]

  switch (UI_TeamMemberDrawType(ownerDraw, &iUse)) {
    case UI_ARMIES:
      return UI_BotArmyHandleKey(key);
    case UI_HANDICAP:
      return UI_Handicap_HandleKey(flags, special, key);
      break;
    case UI_SKIN_COLOR:
      return UI_SkinFaction_HandleKey(flags, special, key, ownerDraw);
      break;
    case UI_FORCE_SIDE:
      return UI_ForceSide_HandleKey(flags, special, key, uiForceSide, 1, 2, ownerDraw);
      break;
    case UI_JEDI_NONJEDI:
      return UI_JediNonJedi_HandleKey(flags, special, key, uiJediNonJedi, 0, 1, ownerDraw);
      break;
	//racc - this shouldn't be used anymore since the experience system uses g_forceMaxRank differently.
	case UI_FORCE_MASTERY_SET:
      return UI_ForceMaxRank_HandleKey(flags, special, key, uiForceRank, 1, MAX_FORCE_RANK, ownerDraw);
      break;
    case UI_FORCE_RANK:
		break;		
	case UI_CHAT_MAIN:
		return UI_Chat_Main_HandleKey(key);
		break;
	case UI_CHAT_ATTACK:
		return UI_Chat_Attack_HandleKey(key);
		break;
	case UI_CHAT_DEFEND:
		return UI_Chat_Defend_HandleKey(key);
		break;
	case UI_CHAT_REQUEST:
		return UI_Chat_Request_HandleKey(key);
		break;
	case UI_CHAT_REPLY:
		return UI_Chat_Reply_HandleKey(key);
		break;
	case UI_CHAT_SPOT:
		return UI_Chat_Spot_HandleKey(key);
		break;
	case UI_CHAT_TACTICAL:
		return UI_Chat_Tactical_HandleKey(key);
		break;
    case UI_EFFECTS:
      return UI_Effects_HandleKey(flags, special, key);
      break;
    case UI_GAMETYPE:
      return UI_GameType_HandleKey(flags, special, key, qtrue);
      break;
    case UI_NETGAMETYPE:
      return UI_NetGameType_HandleKey(flags, special, key);
      break;
    case UI_AUTOSWITCHLIST:
      return UI_AutoSwitch_HandleKey(flags, special, key);
      break;
    case UI_JOINGAMETYPE:
      return UI_JoinGameType_HandleKey(flags, special, key);
      break;
    case UI_SKILL:
      return UI_Skill_HandleKey(flags, special, key);
      break;
    case UI_BLUETEAMNAME:
      return UI_TeamName_HandleKey(flags, special, key, qtrue);
      break;
    case UI_REDTEAMNAME:
      return UI_TeamName_HandleKey(flags, special, key, qfalse);
      break;
	case UI_BLUETEAM1:
      UI_TeamMember_HandleKey(flags, special, key, qtrue, iUse);
      break;
	case UI_REDTEAM1:
      UI_TeamMember_HandleKey(flags, special, key, qfalse, iUse);
      break;
		case UI_NETSOURCE:
      UI_NetSource_HandleKey(flags, special, key);
			break;
		case UI_NETFILTER:
      UI_NetFilter_HandleKey(flags, special, key);
			break;
		case UI_OPPONENT_NAME:
			UI_OpponentName_HandleKey(flags, special, key);
			break;
		case UI_PLAYERNAME:
			return UI_PlayerName_HandleKey(flags, special, key);
			break;
		case UI_BOTNAME:
			return UI_BotName_HandleKey(flags, special, key);
			break;
		case UI_BOTSKILL:
			return UI_BotSkill_HandleKey(flags, special, key);
			break;
		case UI_REDBLUE:
			UI_RedBlue_HandleKey(flags, special, key);
			break;
		case UI_CROSSHAIR:
			UI_Crosshair_HandleKey(flags, special, key);
			break;
		case UI_SELECTEDPLAYER:
			UI_SelectedPlayer_HandleKey(flags, special, key);
			break;
	//	case UI_VOICECHAT:
	//		UI_VoiceChat_HandleKey(flags, special, key);
	//		break;
    default:
      break;
  }

  return qfalse;
}


static float UI_GetValue(int ownerDraw) {
  return 0;
}

/*
=================
UI_ServersQsortCompare
=================
*/
static int QDECL UI_ServersQsortCompare( const void *arg1, const void *arg2 ) {
	return trap_LAN_CompareServers( ui_netSource.integer, uiInfo.serverStatus.sortKey, uiInfo.serverStatus.sortDir, *(int*)arg1, *(int*)arg2);
}


/*
=================
UI_ServersSort
=================
*/
void UI_ServersSort(int column, qboolean force) {

	if ( !force ) {
		if ( uiInfo.serverStatus.sortKey == column ) {
			return;
		}
	}

	uiInfo.serverStatus.sortKey = column;
	qsort( &uiInfo.serverStatus.displayServers[0], uiInfo.serverStatus.numDisplayServers, sizeof(int), UI_ServersQsortCompare);
}

/*
static void UI_StartSinglePlayer() {
	int i,j, k, skill;
	char buff[1024];
	i = trap_Cvar_VariableValue( "ui_currentTier" );
  if (i < 0 || i >= tierCount) {
    i = 0;
  }
	j = trap_Cvar_VariableValue("ui_currentMap");
	if (j < 0 || j > MAPS_PER_TIER) {
		j = 0;
	}

 	trap_Cvar_SetValue( "singleplayer", 1 );
 	trap_Cvar_SetValue( "g_gametype", Com_Clamp( 0, 7, tierList[i].gameTypes[j] ) );
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait ; wait ; map %s\n", tierList[i].maps[j] ) );
	skill = trap_Cvar_VariableValue( "g_spSkill" );

	if (j == MAPS_PER_TIER-1) {
		k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
		Com_sprintf( buff, sizeof(buff), "wait ; addbot %s %i %s 250 %s\n", UI_AIFromName(teamList[k].teamMembers[0]), skill, "", teamList[k].teamMembers[0]);
	} else {
		k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));
		for (i = 0; i < PLAYERS_PER_TEAM; i++) {
			Com_sprintf( buff, sizeof(buff), "wait ; addbot %s %i %s 250 %s\n", UI_AIFromName(teamList[k].teamMembers[i]), skill, "Blue", teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
		}

		k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
		for (i = 1; i < PLAYERS_PER_TEAM; i++) {
			Com_sprintf( buff, sizeof(buff), "wait ; addbot %s %i %s 250 %s\n", UI_AIFromName(teamList[k].teamMembers[i]), skill, "Red", teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
		}
		trap_Cmd_ExecuteText( EXEC_APPEND, "wait 5; team Red\n" );
	}
	

}
*/

/*
===============
UI_LoadMods
===============
*/
static void UI_LoadMods() {
	int		numdirs;
	char	dirlist[2048];
	char	*dirptr;
  char  *descptr;
	int		i;
	int		dirlen;

	uiInfo.modCount = 0;
	numdirs = trap_FS_GetFileList( "$modlist", "", dirlist, sizeof(dirlist) );
	dirptr  = dirlist;
	for( i = 0; i < numdirs; i++ ) {
		dirlen = strlen( dirptr ) + 1;
    descptr = dirptr + dirlen;
		uiInfo.modList[uiInfo.modCount].modName = String_Alloc(dirptr);
		uiInfo.modList[uiInfo.modCount].modDescr = String_Alloc(descptr);
    dirptr += dirlen + strlen(descptr) + 1;
		uiInfo.modCount++;
		if (uiInfo.modCount >= MAX_MODS) {
			break;
		}
	}

}


/*
===============
UI_LoadMovies
===============
*/
static void UI_LoadMovies() {
	char	movielist[4096];
	char	*moviename;
	int		i, len;

	uiInfo.movieCount = trap_FS_GetFileList( "video", "roq", movielist, 4096 );

	if (uiInfo.movieCount) {
		if (uiInfo.movieCount > MAX_MOVIES) {
			uiInfo.movieCount = MAX_MOVIES;
		}
		moviename = movielist;
		for ( i = 0; i < uiInfo.movieCount; i++ ) {
			len = strlen( moviename );
			if (!Q_stricmp(moviename +  len - 4,".roq")) {
				moviename[len-4] = '\0';
			}
			Q_strupr(moviename);
			uiInfo.movieList[i] = String_Alloc(moviename);
			moviename += len + 1;
		}
	}

}



/*
===============
UI_LoadDemos
===============
*/
static void UI_LoadDemos() {
	char	demolist[4096];
	char demoExt[32];
	char	*demoname;
	int		i, len;

	Com_sprintf(demoExt, sizeof(demoExt), "dm_%d", (int)trap_Cvar_VariableValue("protocol"));

	uiInfo.demoCount = trap_FS_GetFileList( "demos", demoExt, demolist, 4096 );

	Com_sprintf(demoExt, sizeof(demoExt), ".dm_%d", (int)trap_Cvar_VariableValue("protocol"));

	if (uiInfo.demoCount) {
		if (uiInfo.demoCount > MAX_DEMOS) {
			uiInfo.demoCount = MAX_DEMOS;
		}
		demoname = demolist;
		for ( i = 0; i < uiInfo.demoCount; i++ ) {
			len = strlen( demoname );
			if (!Q_stricmp(demoname +  len - strlen(demoExt), demoExt)) {
				demoname[len-strlen(demoExt)] = '\0';
			}
			Q_strupr(demoname);
			uiInfo.demoList[i] = String_Alloc(demoname);
			demoname += len + 1;
		}
	}

}


static qboolean UI_SetNextMap(int actual, int index) {
	int i;
	for (i = actual + 1; i < uiInfo.mapCount; i++) {
		if (uiInfo.mapList[i].active) {
			Menu_SetFeederSelection(NULL, FEEDER_MAPS, index + 1, "skirmish");
			return qtrue;
		}
	}
	return qfalse;
}


static void UI_StartSkirmish(qboolean next) {
	int i, k, g, delay, temp;
	float skill;
	char buff[MAX_STRING_CHARS];

	temp = UI_GameTypeIndexForEnum((int)trap_Cvar_VariableValue("g_gametype"));
	if (temp < 0) {
		return;
	}
	ui_gameType.integer = temp;
	trap_Cvar_Set("ui_gameType", va("%i", temp));
	UI_RestoreMultiplayerSettings();
	trap_Cvar_Set("bot_enable", "1");

	if (next) {
		int actual;
		int index = trap_Cvar_VariableValue("ui_mapIndex");
	 	UI_MapCountByGameType(qtrue);
		UI_SelectedMap(index, &actual);
		if (UI_SetNextMap(actual, index)) {
		} else {
			UI_GameType_HandleKey(0, 0, A_MOUSE1, qfalse);
			UI_MapCountByGameType(qtrue);
			Menu_SetFeederSelection(NULL, FEEDER_MAPS, 0, "skirmish");
		}
	}

	g = uiInfo.gameTypes[ui_gameType.integer].gtEnum;
	trap_Cvar_SetValue( "g_gametype", g );
	trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait ; wait ; map %s\n", uiInfo.mapList[ui_currentMap.integer].mapLoadName) );
	skill = trap_Cvar_VariableValue( "g_spSkill" );
	trap_Cvar_Set("ui_scoreMap", uiInfo.mapList[ui_currentMap.integer].mapName);

	k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_opponentName"));

	trap_Cvar_Set("ui_singlePlayerActive", "1");

	// set up sp overrides, will be replaced on postgame
	temp = trap_Cvar_VariableValue( "capturelimit" );
	trap_Cvar_Set("ui_saveCaptureLimit", va("%i", temp));
	temp = trap_Cvar_VariableValue( "fraglimit" );
	trap_Cvar_Set("ui_saveFragLimit", va("%i", temp));
	temp = trap_Cvar_VariableValue( "duel_fraglimit" );
	trap_Cvar_Set("ui_saveDuelLimit", va("%i", temp));

	UI_SetCapFragLimits(qfalse);

	temp = trap_Cvar_VariableValue( "cg_drawTimer" );
	trap_Cvar_Set("ui_drawTimer", va("%i", temp));
	temp = trap_Cvar_VariableValue( "g_doWarmup" );
	trap_Cvar_Set("ui_doWarmup", va("%i", temp));
	temp = trap_Cvar_VariableValue( "g_friendlyFire" );
	trap_Cvar_Set("ui_friendlyFire", va("%i", temp));
	temp = trap_Cvar_VariableValue( "sv_maxclients" );
	trap_Cvar_Set("ui_maxClients", va("%i", temp));
	temp = trap_Cvar_VariableValue( "g_warmup" );
	trap_Cvar_Set("ui_Warmup", va("%i", temp));
	temp = trap_Cvar_VariableValue( "sv_pure" );
	trap_Cvar_Set("ui_pure", va("%i", temp));

	trap_Cvar_Set("cg_cameraOrbit", "0");
	trap_Cvar_Set("cg_thirdPerson", "0");
	trap_Cvar_Set("cg_drawTimer", "1");
	trap_Cvar_Set("g_doWarmup", "1");
	trap_Cvar_Set("g_warmup", "15");
	trap_Cvar_Set("sv_pure", "0");
	trap_Cvar_Set("g_friendlyFire", "0");
//	trap_Cvar_Set("g_redTeam", UI_Cvar_VariableString("ui_teamName"));
//	trap_Cvar_Set("g_blueTeam", UI_Cvar_VariableString("ui_opponentName"));

	if (trap_Cvar_VariableValue("ui_recordSPDemo")) {
		Com_sprintf(buff, MAX_STRING_CHARS, "%s_%i", uiInfo.mapList[ui_currentMap.integer].mapLoadName, g);
		trap_Cvar_Set("ui_recordSPDemoName", buff);
	}

	delay = 500;

	if (g == GT_DUEL || g == GT_POWERDUEL) {
		temp = uiInfo.mapList[ui_currentMap.integer].teamMembers * 2;
		trap_Cvar_Set("sv_maxclients", va("%d", temp));
		Com_sprintf( buff, sizeof(buff), "wait ; addbot %s %f "", %i \n", uiInfo.mapList[ui_currentMap.integer].opponentName, skill, delay);
		trap_Cmd_ExecuteText( EXEC_APPEND, buff );
	} else if (g == GT_HOLOCRON || g == GT_JEDIMASTER) {
		temp = uiInfo.mapList[ui_currentMap.integer].teamMembers * 2;
		trap_Cvar_Set("sv_maxclients", va("%d", temp));
		for (i =0; i < uiInfo.mapList[ui_currentMap.integer].teamMembers; i++) {
			Com_sprintf( buff, sizeof(buff), "addbot \"%s\" %f %s %i %s\n", UI_AIFromName(uiInfo.teamList[k].teamMembers[i]), skill, (g == GT_HOLOCRON) ? "" : "Blue", delay, uiInfo.teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
			delay += 500;
		}
		k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
		for (i =0; i < uiInfo.mapList[ui_currentMap.integer].teamMembers-1; i++) {
			Com_sprintf( buff, sizeof(buff), "addbot \"%s\" %f %s %i %s\n", UI_AIFromName(uiInfo.teamList[k].teamMembers[i]), skill, (g == GT_HOLOCRON) ? "" : "Red", delay, uiInfo.teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
			delay += 500;
		}
	} else {
		temp = uiInfo.mapList[ui_currentMap.integer].teamMembers * 2;
		trap_Cvar_Set("sv_maxclients", va("%d", temp));
		for (i =0; i < uiInfo.mapList[ui_currentMap.integer].teamMembers; i++) {
			Com_sprintf( buff, sizeof(buff), "addbot \"%s\" %f %s %i %s\n", UI_AIFromName(uiInfo.teamList[k].teamMembers[i]), skill, (g == GT_FFA) ? "" : "Blue", delay, uiInfo.teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
			delay += 500;
		}
		k = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
		for (i =0; i < uiInfo.mapList[ui_currentMap.integer].teamMembers-1; i++) {
			Com_sprintf( buff, sizeof(buff), "addbot \"%s\" %f %s %i %s\n", UI_AIFromName(uiInfo.teamList[k].teamMembers[i]), skill, (g == GT_FFA) ? "" : "Red", delay, uiInfo.teamList[k].teamMembers[i]);
			trap_Cmd_ExecuteText( EXEC_APPEND, buff );
			delay += 500;
		}
	}
	if (BG_IsTeamGametype(g) ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "wait 5; team Red\n" );
	}
}

// Resolution dropdown index used by the menus. Keep this in sync with
// ui_resPresets[] below.  The menu then adds Desktop/Native and Custom.
#ifndef UI_RES_DESKTOP_INDEX
#define UI_RES_DESKTOP_INDEX 16
#endif
#ifndef UI_RES_CUSTOM_INDEX
#define UI_RES_CUSTOM_INDEX 17
#endif

static int UI_FindResolutionPresetIndex( int mode, int cw, int ch );
static void UI_ApplyResolutionPresetIndex( int idx );

static void UI_Update(const char *name) {
	int	val = trap_Cvar_VariableValue(name);

	/*
	Modern resolution support (UI-side wrapper):
	- Keep using the engine's r_mode for legacy 4:3 modes.
	- For modern/widescreen modes, drive r_mode = -1 + r_customwidth/height.
	This avoids relying on undocumented r_mode indices and is backward-safe:
	engines that don't support custom modes will simply ignore r_customwidth/height.
	*/

	if (Q_stricmp(name, "s_khz") == 0) 
	{
		trap_Cmd_ExecuteText( EXEC_APPEND, "snd_restart\n" );
		return;
	}

 	if (Q_stricmp(name, "ui_SetName") == 0) {
		trap_Cvar_Set( "name", UI_Cvar_VariableString("ui_Name"));
 	} else if (Q_stricmp(name, "ui_setRate") == 0) {
		float rate = trap_Cvar_VariableValue("rate");
		if (rate >= 5000) {
			trap_Cvar_Set("cl_maxpackets", "30");
			trap_Cvar_Set("cl_packetdup", "1");
		} else if (rate >= 4000) {
			trap_Cvar_Set("cl_maxpackets", "15");
			trap_Cvar_Set("cl_packetdup", "2");		// favor less prediction errors when there's packet loss
		} else {
			trap_Cvar_Set("cl_maxpackets", "15");
			trap_Cvar_Set("cl_packetdup", "1");		// favor lower bandwidth
		}
 	} 
	else if (Q_stricmp(name, "ui_GetName") == 0) 
	{
		trap_Cvar_Set( "ui_Name", UI_Cvar_VariableString("name"));
	}
	else if (Q_stricmp(name, "ui_r_resolution") == 0)
	{
		UI_ApplyResolutionPresetIndex( val );
	}
	else if (Q_stricmp(name, "ui_r_customwidth") == 0 || Q_stricmp(name, "ui_r_customheight") == 0)
	{
		// If the user edits custom dimensions, ensure we're in custom mode.
		if ((int)trap_Cvar_VariableValue("ui_r_resolution") == UI_RES_CUSTOM_INDEX)
		{
			UI_ApplyResolutionPresetIndex( UI_RES_CUSTOM_INDEX );
		}
	}
	else if (Q_stricmp(name, "ui_r_colorbits") == 0) 
	{
		switch (val) 
		{
			case 0:
				trap_Cvar_SetValue( "ui_r_depthbits", 0 );
				break;

			case 16:
				trap_Cvar_SetValue( "ui_r_depthbits", 16 );
				break;

			case 32:
				trap_Cvar_SetValue( "ui_r_depthbits", 24 );
				break;
		}
	} 
	else if (Q_stricmp(name, "ui_r_lodbias") == 0) 
	{
		switch (val) 
		{
			case 0:
				trap_Cvar_SetValue( "ui_r_subdivisions", 4 );
				break;
			case 1:
				trap_Cvar_SetValue( "ui_r_subdivisions", 12 );
				break;

			case 2:
				trap_Cvar_SetValue( "ui_r_subdivisions", 20 );
				break;
		}
	} 
	else if (Q_stricmp(name, "ui_r_glCustom") == 0) 
	{
		// A quality preset must not replace the user's selected resolution.
		// Resolution is owned exclusively by ui_r_resolution/ui_r_mode.
		switch (val) 
		{
			case 0:	// high quality

				trap_Cvar_SetValue( "ui_r_fullScreen", 1 );
				trap_Cvar_SetValue( "ui_r_subdivisions", 4 );
				trap_Cvar_SetValue( "ui_r_lodbias", 0 );
				trap_Cvar_SetValue( "ui_r_colorbits", 32 );
				trap_Cvar_SetValue( "ui_r_depthbits", 24 );
				trap_Cvar_SetValue( "ui_r_picmip", 0 );
				trap_Cvar_SetValue( "ui_r_texturebits", 32 );
				trap_Cvar_SetValue( "ui_r_fastSky", 0 );
				trap_Cvar_SetValue( "ui_r_inGameVideo", 1 );
				//trap_Cvar_SetValue( "ui_cg_shadows", 2 );//stencil
				trap_Cvar_Set( "ui_r_texturemode", "GL_LINEAR_MIPMAP_LINEAR" );
				break;

			case 1: // normal 
				trap_Cvar_SetValue( "ui_r_fullScreen", 1 );
				trap_Cvar_SetValue( "ui_r_subdivisions", 4 );
				trap_Cvar_SetValue( "ui_r_lodbias", 0 );
				trap_Cvar_SetValue( "ui_r_colorbits", 0 );
				trap_Cvar_SetValue( "ui_r_depthbits", 24 );
				trap_Cvar_SetValue( "ui_r_picmip", 1 );
				trap_Cvar_SetValue( "ui_r_texturebits", 0 );
				trap_Cvar_SetValue( "ui_r_fastSky", 0 );
				trap_Cvar_SetValue( "ui_r_inGameVideo", 1 );
				//trap_Cvar_SetValue( "ui_cg_shadows", 2 );
				trap_Cvar_Set( "ui_r_texturemode", "GL_LINEAR_MIPMAP_LINEAR" );
				break;

			case 2: // fast

				trap_Cvar_SetValue( "ui_r_fullScreen", 1 );
				trap_Cvar_SetValue( "ui_r_subdivisions", 12 );
				trap_Cvar_SetValue( "ui_r_lodbias", 1 );
				trap_Cvar_SetValue( "ui_r_colorbits", 0 );
				trap_Cvar_SetValue( "ui_r_depthbits", 0 );
				trap_Cvar_SetValue( "ui_r_picmip", 2 );
				trap_Cvar_SetValue( "ui_r_texturebits", 0 );
				trap_Cvar_SetValue( "ui_r_fastSky", 1 );
				trap_Cvar_SetValue( "ui_r_inGameVideo", 0 );
				//trap_Cvar_SetValue( "ui_cg_shadows", 1 );
				trap_Cvar_Set( "ui_r_texturemode", "GL_LINEAR_MIPMAP_NEAREST" );
				break;

			case 3: // fastest

				trap_Cvar_SetValue( "ui_r_fullScreen", 1 );
				trap_Cvar_SetValue( "ui_r_subdivisions", 20 );
				trap_Cvar_SetValue( "ui_r_lodbias", 2 );
				trap_Cvar_SetValue( "ui_r_colorbits", 16 );
				trap_Cvar_SetValue( "ui_r_depthbits", 16 );
				trap_Cvar_SetValue( "ui_r_picmip", 3 );
				trap_Cvar_SetValue( "ui_r_texturebits", 16 );
				trap_Cvar_SetValue( "ui_r_fastSky", 1 );
				trap_Cvar_SetValue( "ui_r_inGameVideo", 0 );
				//trap_Cvar_SetValue( "ui_cg_shadows", 0 );
				trap_Cvar_Set( "ui_r_texturemode", "GL_LINEAR_MIPMAP_NEAREST" );
			break;
		}
	} 
	else if (Q_stricmp(name, "ui_mousePitch") == 0) 
	{
		if (val == 0) 
		{
			trap_Cvar_SetValue( "m_pitch", 0.022f );
		} 
		else 
		{
			trap_Cvar_SetValue( "m_pitch", -0.022f );
		}
	}
	else if (Q_stricmp(name, "ui_mousePitchVeh") == 0) 
	{
		if (val == 0) 
		{
			trap_Cvar_SetValue( "m_pitchVeh", 0.022f );
		} 
		else 
		{
			trap_Cvar_SetValue( "m_pitchVeh", -0.022f );
		}
	}
}

int gUISelectedMap = 0;

/*
===============
UI_DeferMenuScript

Return true if the menu script should be deferred for later
===============
*/
static qboolean UI_DeferMenuScript ( char **args )
{
	const char* name;

	// Whats the reason for being deferred?
	if (!String_Parse( (char**)args, &name)) 
	{
		return qfalse;
	}

	// Handle the custom cases
	if ( !Q_stricmp ( name, "VideoSetup" ) )
	{
		const char* warningMenuName;
		qboolean	deferred;

		// No warning menu specified
		if ( !String_Parse( (char**)args, &warningMenuName) )
		{
			return qfalse;
		}

		// Defer if the video options were modified
		deferred = trap_Cvar_VariableValue ( "ui_r_modified" ) ? qtrue : qfalse;

		if ( deferred )
		{
			// Open the warning menu
			Menus_OpenByName(warningMenuName);
		}

		return deferred;
	}
	else if ( !Q_stricmp ( name, "RulesBackout" ) )
	{
		qboolean deferred;
		
		deferred = trap_Cvar_VariableValue ( "ui_rules_backout" ) ? qtrue : qfalse ;

		trap_Cvar_Set ( "ui_rules_backout", "0" );

		return deferred;
	}

	return qfalse;
}

/*
=================
UI_UpdateVideoSetup

Copies the temporary user interface version of the video cvars into
their real counterparts.  This is to create a interface which allows 
you to discard your changes if you did something you didnt want
=================
*/
void UI_UpdateVideoSetup ( void )
{
	// Custom (modern) resolutions use r_mode = -1 + r_customwidth/height.
	// Legacy modes still use the engine's r_mode indices.
	trap_Cvar_Set ( "r_mode", UI_Cvar_VariableString ( "ui_r_mode" ) );
	trap_Cvar_Set ( "r_customwidth", UI_Cvar_VariableString ( "ui_r_customwidth" ) );
	trap_Cvar_Set ( "r_customheight", UI_Cvar_VariableString ( "ui_r_customheight" ) );
	trap_Cvar_Set ( "r_fullscreen", UI_Cvar_VariableString ( "ui_r_fullscreen" ) );
	trap_Cvar_Set ( "r_colorbits", UI_Cvar_VariableString ( "ui_r_colorbits" ) );
	trap_Cvar_Set ( "r_lodbias", UI_Cvar_VariableString ( "ui_r_lodbias" ) );
	trap_Cvar_Set ( "r_picmip", UI_Cvar_VariableString ( "ui_r_picmip" ) );
	trap_Cvar_Set ( "r_texturebits", UI_Cvar_VariableString ( "ui_r_texturebits" ) );
	trap_Cvar_Set ( "r_texturemode", UI_Cvar_VariableString ( "ui_r_texturemode" ) );
	trap_Cvar_Set ( "r_detailtextures", UI_Cvar_VariableString ( "ui_r_detailtextures" ) );
	trap_Cvar_Set ( "r_ext_compress_textures", UI_Cvar_VariableString ( "ui_r_ext_compress_textures" ) );
	trap_Cvar_Set ( "r_depthbits", UI_Cvar_VariableString ( "ui_r_depthbits" ) );
	trap_Cvar_Set ( "r_subdivisions", UI_Cvar_VariableString ( "ui_r_subdivisions" ) );
	trap_Cvar_Set ( "r_fastSky", UI_Cvar_VariableString ( "ui_r_fastSky" ) );
	trap_Cvar_Set ( "r_inGameVideo", UI_Cvar_VariableString ( "ui_r_inGameVideo" ) );
	trap_Cvar_Set ( "r_allowExtensions", UI_Cvar_VariableString ( "ui_r_allowExtensions" ) );
	trap_Cvar_Set ( "cg_shadows", UI_Cvar_VariableString ( "ui_cg_shadows" ) );
	trap_Cvar_Set ( "cl_renderer", UI_Cvar_VariableString ( "ui_cl_renderer" ) );
	trap_Cvar_Set ( "ui_r_modified", "0" );

	trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
}

// ---------------------------------------------------------------------------
// Resolution presets (UI side)
// ---------------------------------------------------------------------------

typedef struct uiResolutionPreset_s {
	int	w;
	int	h;
	int	mode; // >=0 legacy engine mode, -1 => use r_customwidth/height
} uiResolutionPreset_t;

// NOTE: Indices here must match the order used in the .menu cvarFloatList.
static const uiResolutionPreset_t ui_resPresets[] = {
	{ 0,    0,    3  }, // 640x480
	{ 0,    0,    4  }, // 800x600
	{ 0,    0,    6  }, // 1024x768
	{ 0,    0,    7  }, // 1152x864
	{ 1280, 720,  -1 },
	{ 0,    0,    8  }, // 1280x1024
	{ 1366, 768,  -1 },
	{ 1600, 900,  -1 },
	{ 0,    0,    9  }, // 1600x1200
	{ 1920, 1080, -1 },
	{ 1920, 1200, -1 },
	{ 0,    0,    10 }, // 2048x1536
	{ 0,    0,    12 }, // 2400x600 (legacy/triplehead)
	{ 2560, 1440, -1 },
	{ 3440, 1440, -1 },
	{ 3840, 2160, -1 },
};

// Indices 0-15 are ui_resPresets[].  Index 16 is Desktop/Native (r_mode -2)
// and index 17 is the editable Custom entry (r_mode -1).

static int UI_FindResolutionPresetIndex( int mode, int cw, int ch )
{
	int i;

	if ( mode == -2 )
	{
		return UI_RES_DESKTOP_INDEX;
	}

	if (mode != -1)
	{
		for (i = 0; i < (int)(sizeof(ui_resPresets)/sizeof(ui_resPresets[0])); i++)
		{
			if (ui_resPresets[i].mode == mode)
			{
				return i;
			}
		}
		return UI_RES_CUSTOM_INDEX;
	}

	// Custom mode: try to match known modern presets.
	if (cw <= 0 || ch <= 0)
	{
		return UI_RES_CUSTOM_INDEX;
	}

	for (i = 0; i < (int)(sizeof(ui_resPresets)/sizeof(ui_resPresets[0])); i++)
	{
		if (ui_resPresets[i].mode == -1 && ui_resPresets[i].w == cw && ui_resPresets[i].h == ch)
		{
			return i;
		}
	}

	return UI_RES_CUSTOM_INDEX;
}

static void UI_ApplyResolutionPresetIndex( int idx )
{
	int w = (int)trap_Cvar_VariableValue("ui_r_customwidth");
	int h = (int)trap_Cvar_VariableValue("ui_r_customheight");

	if (idx < 0)
	{
		idx = 0;
	}

	if ( idx == UI_RES_DESKTOP_INDEX )
	{
		trap_Cvar_SetValue( "ui_r_mode", -2 );
		return;
	}

	if (idx >= 0 && idx < (int)(sizeof(ui_resPresets)/sizeof(ui_resPresets[0])))
	{
		const uiResolutionPreset_t *p = &ui_resPresets[idx];
		if (p->mode != -1)
		{
			trap_Cvar_SetValue("ui_r_mode", p->mode);
			return;
		}

		trap_Cvar_SetValue("ui_r_mode", -1);
		trap_Cvar_SetValue("ui_r_customwidth",  p->w);
		trap_Cvar_SetValue("ui_r_customheight", p->h);
		return;
	}

	// Custom entry: force custom mode and ensure some sane defaults.
	trap_Cvar_SetValue("ui_r_mode", -1);
	if (w < 320)  w = 1920;
	if (h < 240)  h = 1080;
	if (w > 8192) w = 8192;
	if (h > 4320) h = 4320;
	trap_Cvar_SetValue("ui_r_customwidth",  w);
	trap_Cvar_SetValue("ui_r_customheight", h);
}

/*
=================
UI_GetVideoSetup

Retrieves the current actual video settings into the temporary user
interface versions of the cvars.
=================
*/
void UI_GetVideoSetup ( void )
{
	// Make sure the cvars are registered as read only.
	trap_Cvar_Register ( NULL, "ui_r_glCustom",				"4", CVAR_ROM|CVAR_INTERNAL|CVAR_ARCHIVE );

	trap_Cvar_Register ( NULL, "ui_r_resolution",            "0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_mode",					"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_customwidth",           "0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_customheight",          "0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_fullscreen",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_colorbits",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_lodbias",				"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_picmip",				"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_texturebits",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_texturemode",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_detailtextures",		"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_ext_compress_textures","0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_depthbits",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_subdivisions",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_fastSky",				"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_inGameVideo",			"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_allowExtensions",		"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_cg_shadows",				"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_r_modified",				"0", CVAR_ROM|CVAR_INTERNAL );
	trap_Cvar_Register ( NULL, "ui_cl_renderer",			"rd-vanilla", CVAR_ROM|CVAR_INTERNAL );
	
	// Copy over the real video cvars into their temporary counterparts
	trap_Cvar_Set ( "ui_r_mode",		UI_Cvar_VariableString ( "r_mode" ) );
	trap_Cvar_Set ( "ui_r_customwidth", UI_Cvar_VariableString ( "r_customwidth" ) );
	trap_Cvar_Set ( "ui_r_customheight", UI_Cvar_VariableString ( "r_customheight" ) );
	trap_Cvar_Set ( "ui_r_colorbits",	UI_Cvar_VariableString ( "r_colorbits" ) );
	trap_Cvar_Set ( "ui_r_fullscreen",	UI_Cvar_VariableString ( "r_fullscreen" ) );
	trap_Cvar_Set ( "ui_r_lodbias",		UI_Cvar_VariableString ( "r_lodbias" ) );
	trap_Cvar_Set ( "ui_r_picmip",		UI_Cvar_VariableString ( "r_picmip" ) );
	trap_Cvar_Set ( "ui_r_texturebits", UI_Cvar_VariableString ( "r_texturebits" ) );
	trap_Cvar_Set ( "ui_r_texturemode", UI_Cvar_VariableString ( "r_texturemode" ) );
	trap_Cvar_Set ( "ui_r_detailtextures", UI_Cvar_VariableString ( "r_detailtextures" ) );
	trap_Cvar_Set ( "ui_r_ext_compress_textures", UI_Cvar_VariableString ( "r_ext_compress_textures" ) );
	trap_Cvar_Set ( "ui_r_depthbits", UI_Cvar_VariableString ( "r_depthbits" ) );
	trap_Cvar_Set ( "ui_r_subdivisions", UI_Cvar_VariableString ( "r_subdivisions" ) );
	trap_Cvar_Set ( "ui_r_fastSky", UI_Cvar_VariableString ( "r_fastSky" ) );
	trap_Cvar_Set ( "ui_r_inGameVideo", UI_Cvar_VariableString ( "r_inGameVideo" ) );
	trap_Cvar_Set ( "ui_r_allowExtensions", UI_Cvar_VariableString ( "r_allowExtensions" ) );
	trap_Cvar_Set ( "ui_cg_shadows", UI_Cvar_VariableString ( "cg_shadows" ) );
	trap_Cvar_Set ( "ui_r_modified", "0" );
	trap_Cvar_Set ( "ui_cl_renderer", UI_Cvar_VariableString ( "cl_renderer" ) );

	// Resolve the current mode into a resolution list index (drives the dropdown).
	{
		const int mode = (int)trap_Cvar_VariableValue("r_mode");
		const int cw = (int)trap_Cvar_VariableValue("r_customwidth");
		const int ch = (int)trap_Cvar_VariableValue("r_customheight");
		const int idx = UI_FindResolutionPresetIndex(mode, cw, ch);
		trap_Cvar_SetValue("ui_r_resolution", idx);
	}
}

/* Singleplayer has no bot, team-chat or voting menus. Re-evaluate on
 * every open so the same UI VM can return to normal multiplayer controls. */
static void UI_SetBotButton(void)
{
	const int gameType = (int)trap_Cvar_VariableValue("g_gametype");
	const qboolean singleplayer = (gameType == GT_SINGLEPLAYER);
	const qboolean server = (trap_Cvar_VariableValue("sv_running") != 0);
	menuDef_t *menu = Menu_GetFocused();
	if (!menu) {
		return;
	}
	Menu_ShowItemByName(menu, "addBot", (server && !singleplayer));
	Menu_ShowItemByName(menu, "chat", !singleplayer);
	Menu_ShowItemByName(menu, "vote", !singleplayer);
	Menu_ShowItemByName(menu, "callvote", !singleplayer);
}

// Update the model cvar and everything is good.
static void UI_UpdateCharacterCvars ( void )
{
	char skin[MAX_QPATH];
	char model[MAX_QPATH];
	char head[MAX_QPATH];
	char torso[MAX_QPATH];
	char legs[MAX_QPATH];

	trap_Cvar_VariableStringBuffer("ui_char_model", model, sizeof(model));
	trap_Cvar_VariableStringBuffer("ui_char_skin_head", head, sizeof(head));
	trap_Cvar_VariableStringBuffer("ui_char_skin_torso", torso, sizeof(torso));
	trap_Cvar_VariableStringBuffer("ui_char_skin_legs", legs, sizeof(legs));

	Com_sprintf( skin, sizeof( skin ), "%s/%s|%s|%s", 
										model, 
										head, 
										torso, 
										legs 
				);

	trap_Cvar_Set ( "model", skin );

	trap_Cvar_Set ( "char_color_red", UI_Cvar_VariableString ( "ui_char_color_red" ) );
	trap_Cvar_Set ( "char_color_green", UI_Cvar_VariableString ( "ui_char_color_green" ) );
	trap_Cvar_Set ( "char_color_blue", UI_Cvar_VariableString ( "ui_char_color_blue" ) );
	trap_Cvar_Set ( "ui_selectedModelIndex", "-1");

}

static void UI_GetCharacterCvars ( void )
{
	char *model;
	char *skin;
	int i;

	trap_Cvar_Set ( "ui_char_color_red", UI_Cvar_VariableString ( "char_color_red" ) );
	trap_Cvar_Set ( "ui_char_color_green", UI_Cvar_VariableString ( "char_color_green" ) );
	trap_Cvar_Set ( "ui_char_color_blue", UI_Cvar_VariableString ( "char_color_blue" ) );

	model = UI_Cvar_VariableString ( "model" );
	skin = strrchr(model,'/');
	if (skin && strchr(model,'|'))	//we have a multipart custom jedi
	{
		char skinhead[MAX_QPATH];
		char skintorso[MAX_QPATH];
		char skinlower[MAX_QPATH];
		char *p2;

		*skin=0;
		skin++;
		//now get the the individual files

		//advance to second
		p2 = strchr(skin, '|'); 
		assert(p2);
		*p2=0;
		p2++;
		Q_strncpyz( skinhead, skin, sizeof(skinhead) );

		//advance to third
		skin = strchr(p2, '|');
		assert(skin);
		*skin=0;
		skin++;
		Q_strncpyz( skintorso, p2, sizeof(skintorso) );
		Q_strncpyz( skinlower, skin, sizeof(skinlower) );


		trap_Cvar_Set("ui_char_model", model);
		trap_Cvar_Set("ui_char_skin_head", skinhead);
		trap_Cvar_Set("ui_char_skin_torso", skintorso);
		trap_Cvar_Set("ui_char_skin_legs", skinlower);

		for (i = 0; i < uiInfo.playerSpeciesCount; i++)
		{
			if ( !Q_stricmp(model, uiInfo.playerSpecies[i].Name) )
			{
				uiInfo.playerSpeciesIndex = i;
				break;
			}
		}
	}
	else
	{
		model = UI_Cvar_VariableString ( "ui_char_model" );
		for (i = 0; i < uiInfo.playerSpeciesCount; i++)
		{
			if ( !Q_stricmp(model, uiInfo.playerSpecies[i].Name) )
			{
				uiInfo.playerSpeciesIndex = i;
				return;	//FOUND IT, don't fall through
			}
		}
		//nope, didn't find it.
		uiInfo.playerSpeciesIndex = 0;//jic
		trap_Cvar_Set("ui_char_model", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name);
		trap_Cvar_Set("ui_char_skin_head", "head_a1");
		trap_Cvar_Set("ui_char_skin_torso","torso_a1");
		trap_Cvar_Set("ui_char_skin_legs", "lower_a1");
	}
}

void UI_SetSiegeObjectiveGraphicPos(menuDef_t *menu,const char *itemName,const char *cvarName)
{
	itemDef_t	*item;
	char		cvarBuf[1024];
	const char	*holdVal;
	char		*holdBuf;

	item = Menu_FindItemByName(menu, itemName);

	if (item)
	{
		// get cvar data
		//[SIEGECVARFIX]
		siege_Cvar_VariableStringBuffer((char *)cvarName, cvarBuf, sizeof(cvarBuf));
		//trap_Cvar_VariableStringBuffer(cvarName, cvarBuf, sizeof(cvarBuf));
		//[/SIEGECVARFIX]
		
		holdBuf = cvarBuf;
		if (String_Parse(&holdBuf,&holdVal))
		{
			item->window.rectClient.x = atof(holdVal);
			if (String_Parse(&holdBuf,&holdVal))
			{
				item->window.rectClient.y = atof(holdVal);
				if (String_Parse(&holdBuf,&holdVal))
				{
					item->window.rectClient.w = atof(holdVal);
					if (String_Parse(&holdBuf,&holdVal))
					{
						item->window.rectClient.h = atof(holdVal);

						item->window.rect.x = item->window.rectClient.x;
						item->window.rect.y = item->window.rectClient.y;

						item->window.rect.w = item->window.rectClient.w;
						item->window.rect.h = item->window.rectClient.h;
					}
				}
			}
		}
	}
}

void UI_FindCurrentSiegeTeamClass( void )
{
	menuDef_t *menu;
	int myTeam = (int)(trap_Cvar_VariableValue("ui_myteam"));
	char *itemname;
	itemDef_t *item;
	int	baseClass;

	menu = Menu_GetFocused();	// Get current menu

	if (!menu)
	{
		return;
	}

	if (( myTeam != TEAM_RED ) && ( myTeam != TEAM_BLUE ))
	{
		return;
	}

	// If the player is on a team, 
	if ( myTeam == TEAM_RED )
	{			
		itemDef_t *item;
		item = (itemDef_t *) Menu_FindItemByName(menu, "onteam1" );
		if (item)
		{
		    Item_RunScript(item, item->action);
		}
	}
	else if ( myTeam == TEAM_BLUE )
	{			
		itemDef_t *item;
		item = (itemDef_t *) Menu_FindItemByName(menu, "onteam2" );
		if (item)
		{
		    Item_RunScript(item, item->action);
		}
	}	

	//[SIEGECVARFIX]
	baseClass = (int)siege_Cvar_VariableValue("ui_siege_class");
	//baseClass = (int)trap_Cvar_VariableValue("ui_siege_class");
	//[/SIEGECVARFIX]

	// Find correct class button and activate it.
	if (baseClass == SPC_INFANTRY)
	{
		itemname = "class1_button";
	}
	else if (baseClass == SPC_HEAVY_WEAPONS)
	{
		itemname = "class2_button";
	}
	else if (baseClass == SPC_DEMOLITIONIST)
	{
		itemname = "class3_button";
	}
	else if (baseClass == SPC_VANGUARD)
	{
		itemname = "class4_button";
	}
	else if (baseClass == SPC_SUPPORT)
	{
		itemname = "class5_button";
	}
	else if (baseClass == SPC_SUPPORT)
	{
		itemname = "class5_button";
	}
	else if (baseClass == SPC_JEDI)
	{
		itemname = "class6_button";
	}
	else 
	{
		return;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, itemname );
	if (item)
	{
		Item_RunScript(item, item->action);
	}

}

void UI_UpdateSiegeObjectiveGraphics( void )
{
	menuDef_t *menu;
	int	teamI,objI;

	menu = Menu_GetFocused();	// Get current menu

	if (!menu)
	{
		return;
	}

	// Hiding a bunch of fields because the opening section of the siege menu was getting too long
	Menu_ShowGroup(menu,"class_button",qfalse);
	Menu_ShowGroup(menu,"class_count",qfalse);
	Menu_ShowGroup(menu,"feeders",qfalse);
	Menu_ShowGroup(menu,"classdescription",qfalse);
	Menu_ShowGroup(menu,"minidesc",qfalse);
	Menu_ShowGroup(menu,"obj_longdesc",qfalse);
	Menu_ShowGroup(menu,"objective_pic",qfalse);
	Menu_ShowGroup(menu,"stats",qfalse);
	Menu_ShowGroup(menu,"forcepowerlevel",qfalse);

	// Get objective icons for each team
	for (teamI=1;teamI<3;teamI++)
	{
		for (objI=1;objI<8;objI++)
		{
			Menu_SetItemBackground(menu,va("tm%i_icon%i",teamI,objI),va("*team%i_objective%i_mapicon",teamI,objI));
			Menu_SetItemBackground(menu,va("tm%i_l_icon%i",teamI,objI),va("*team%i_objective%i_mapicon",teamI,objI));
		}
	}

	// Now get their placement on the map
	for (teamI=1;teamI<3;teamI++)
	{
		for (objI=1;objI<8;objI++)
		{
			UI_SetSiegeObjectiveGraphicPos(menu,va("tm%i_icon%i",teamI,objI),va("team%i_objective%i_mappos",teamI,objI));
		}
	}

}

saber_colors_t TranslateSaberColor( const char *name );

static void UI_UpdateSaberCvars ( void )
{
	saber_colors_t colorI;

	trap_Cvar_Set ( "saber1", UI_Cvar_VariableString ( "ui_saber" ) );
	trap_Cvar_Set ( "saber2", UI_Cvar_VariableString ( "ui_saber2" ) );

	colorI = TranslateSaberColor( UI_Cvar_VariableString ( "ui_saber_color" ) );
	trap_Cvar_Set ( "color1", va("%d",colorI));
	trap_Cvar_Set ( "g_saber_color", UI_Cvar_VariableString ( "ui_saber_color" ));

	colorI = TranslateSaberColor( UI_Cvar_VariableString ( "ui_saber2_color" ) );
	trap_Cvar_Set ( "color2", va("%d",colorI) );
	trap_Cvar_Set ( "g_saber2_color", UI_Cvar_VariableString ( "ui_saber2_color" ));
}

// More hard coded goodness for the menus.
static void UI_SetSaberBoxesandHilts (void)
{
	menuDef_t *menu;
	itemDef_t *item;
	qboolean	getBig = qfalse;
	char sType[MAX_QPATH];

	menu = Menu_GetFocused();	// Get current menu (either video or ingame video, I would assume)

	if (!menu)
	{
		return;
	}

	trap_Cvar_VariableStringBuffer( "ui_saber_type", sType, sizeof(sType) );

	if ( Q_stricmp( "dual", sType ) != 0 )
	{
//		trap_Cvar_Set("ui_saber", "single_1");
//		trap_Cvar_Set("ui_saber2", "single_1");
		getBig = qtrue;
	}

	else if (Q_stricmp( "staff", sType ) != 0 )
	{
//		trap_Cvar_Set("ui_saber", "dual_1");
//		trap_Cvar_Set("ui_saber2", "none");
		getBig = qtrue;
	}

	if (!getBig)
	{
		return;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "box2middle" );

	if(item)
	{
		item->window.rect.x = 212;
		item->window.rect.y = 126;
		item->window.rect.w = 219;
		item->window.rect.h = 44;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "box2bottom" );

	if(item)
	{
		item->window.rect.x = 212;
		item->window.rect.y = 170;
		item->window.rect.w = 219;
		item->window.rect.h = 60;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "box3middle" );

	if(item)
	{
		item->window.rect.x = 418;
		item->window.rect.y = 126;
		item->window.rect.w = 219;
		item->window.rect.h = 44;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "box3bottom" );

	if(item)
	{
		item->window.rect.x = 418;
		item->window.rect.y = 170;
		item->window.rect.w = 219;
		item->window.rect.h = 60;
	}
}

//extern qboolean UI_SaberModelForSaber( const char *saberName, char *saberModel );
extern qboolean UI_SaberSkinForSaber( const char *saberName, char *saberSkin );
extern qboolean ItemParse_asset_model_go( itemDef_t *item, const char *name,int *runTimeLength );
extern qboolean ItemParse_model_g2skin_go( itemDef_t *item, const char *skinName );

static void UI_UpdateSaberType( void )
{
	char sType[MAX_QPATH];
	trap_Cvar_VariableStringBuffer( "ui_saber_type", sType, sizeof(sType) );

	if ( Q_stricmp( "single", sType ) == 0 ||
		Q_stricmp( "staff", sType ) == 0 )
	{
		trap_Cvar_Set( "ui_saber2", "" );
	}
}

static void UI_UpdateSaberHilt(qboolean secondSaber)
{
	menuDef_t* menu;
	itemDef_t* item;
	char model[MAX_QPATH];
	char modelPath[MAX_QPATH];
	char skinPath[MAX_QPATH];
	char* itemName;
	char* saberCvarName;
	int animRunLength;

	menu = Menu_GetFocused();  // Get current menu (either video or ingame video, I would assume)

	if (!menu)
	{
		return;
	}

	if (secondSaber)
	{
		itemName = "saber2";
		saberCvarName = "ui_saber2";
	}
	else
	{
		itemName = "saber";
		saberCvarName = "ui_saber";
	}

	// Attempt to find the item by name
	item = (itemDef_t*)Menu_FindItemByName(menu, itemName);

	// Check if the item is NULL, if it is, return early or handle the error gracefully
	if (!item)
	{
		Com_Error(ERR_FATAL, "UI_UpdateSaberHilt: Could not find item (%s) in menu (%s)", itemName, menu->window.name);
		return;  // Or you can return early instead of proceeding to the code that dereferences 'item'
	}

	trap_Cvar_VariableStringBuffer(saberCvarName, model, sizeof(model));

	/* R96: publish the selected hilt to the real archived/userinfo saber cvar
	 * immediately.  Previously it was deferred until the saber submenu closed;
	 * a Join/Apply/map-start path could therefore spawn once with the old hilt
	 * and only pick up the selection on the next respawn. */
	trap_Cvar_Set(secondSaber ? "saber2" : "saber1", model);

	item->text = model;

	// Read this from the sabers.cfg
	if (UI_SaberModelForSaber(model, modelPath))
	{ // Successfully found a model
		ItemParse_asset_model_go(item, modelPath, &animRunLength);  // Set the model

		// Get the customSkin, if any
		// COM_StripExtension(modelPath, skinPath);
		// COM_DefaultExtension(skinPath, sizeof(skinPath), ".skin");

		if (UI_SaberSkinForSaber(model, skinPath))
		{
			ItemParse_model_g2skin_go(item, skinPath);  // Apply the skin
		}
		else
		{
			ItemParse_model_g2skin_go(item, NULL);  // Apply the skin
		}
	}
}


static void UI_UpdateSaberColor( qboolean secondSaber )
{
	//[RGBSabers]
	char str[33];

	Com_sprintf(str,sizeof(str),"%i,%i,%i",ui_sab1_r.integer,ui_sab1_g.integer,ui_sab1_b.integer);
	trap_Cvar_Set("rgb_saber1", str);

	Com_sprintf(str,sizeof(str),"%i,%i,%i",ui_sab2_r.integer,ui_sab2_g.integer,ui_sab2_b.integer);
	trap_Cvar_Set("rgb_saber2", str);

//	Com_Printf("update saber : %i\n",secondSaber);
	//[/RGBSabers]
}

extern char * SaberColorToString(saber_colors_t color);

//[RGBSabers]
void ParseRGBSaber(char * str, vec3_t c);
void UI_ParseScriptedSaber(char *script, int snum);
//[/RGBSabers]
static void UI_GetSaberCvars ( void )
{
//[RGBSabers]
	char strgb1[64],strgb2[64];
	char scr1[256],scr2[256];
	vec3_t c1,c2;
//[/RGBSabers]

//	trap_Cvar_Set ( "ui_saber_type", UI_Cvar_VariableString ( "g_saber_type" ) );
	trap_Cvar_Set ( "ui_saber", UI_Cvar_VariableString ( "saber1" ) );
	trap_Cvar_Set ( "ui_saber2", UI_Cvar_VariableString ( "saber2" ));

	trap_Cvar_Set("g_saber_color", SaberColorToString(trap_Cvar_VariableValue("color1")));
	trap_Cvar_Set("g_saber2_color", SaberColorToString(trap_Cvar_VariableValue("color2")));

	trap_Cvar_Set ( "ui_saber_color", UI_Cvar_VariableString ( "g_saber_color" ) );
	trap_Cvar_Set ( "ui_saber2_color", UI_Cvar_VariableString ( "g_saber2_color" ) );

//[RGBSabers]
	strncpy(strgb1, UI_Cvar_VariableString("rgb_saber1"),sizeof(strgb1));
	strncpy(strgb2, UI_Cvar_VariableString("rgb_saber2"),sizeof(strgb2));

	ParseRGBSaber(strgb1,c1);
	ParseRGBSaber(strgb2,c2);

	trap_Cvar_Set("ui_sab1_r", va("%f",c1[0]));
	trap_Cvar_Set("ui_sab1_g", va("%f",c1[1]));
	trap_Cvar_Set("ui_sab1_b", va("%f",c1[2]));

	trap_Cvar_Set("ui_sab2_r", va("%f",c2[0]));
	trap_Cvar_Set("ui_sab2_g", va("%f",c2[1]));
	trap_Cvar_Set("ui_sab2_b", va("%f",c2[2]));

	/*
	fs(set,"%f",c1[0]);
	trap_Cvar_Set("ui_sab1_r",set);
	fs(set,"%f",c1[1]);
	trap_Cvar_Set("ui_sab1_g",set);
	fs(set,"%f",c1[2]);
	trap_Cvar_Set("ui_sab1_b",set);

	fs(set,"%f",c2[0]);
	trap_Cvar_Set("ui_sab2_r",set);
	fs(set,"%f",c2[1]);
	trap_Cvar_Set("ui_sab2_g",set);
	fs(set,"%f",c2[2]);
	trap_Cvar_Set("ui_sab2_b",set);
	*/

	strncpy(scr1, UI_Cvar_VariableString("rgb_script1"),sizeof(scr1));
	strncpy(scr2, UI_Cvar_VariableString("rgb_script2"),sizeof(scr2));

	if(scr1[0] != ':')
	{
		trap_Cvar_Set("rgb_script1",":255,0,255:500:0,0,255:500:");
		strncpy(scr1,":255,0,255:500:0,0,255:500:\0",sizeof(scr1));
	}
	if(scr2[0] != ':')
	{
		trap_Cvar_Set("rgb_script2",":0,255,255:500:0,0,255:500:");
		strncpy(scr2,":0,255,255:500:0,0,255:500:\0",sizeof(scr2));
	}

	UI_ParseScriptedSaber(scr1,0);
	UI_ParseScriptedSaber(scr2,1);

//	Com_Printf("ui_getsabercvar > %i,%i,%i %i,%i,%i\n",ui_sab1_r.integer,ui_sab1_g.integer,ui_sab1_b.integer,ui_sab2_r.integer,ui_sab2_g.integer,ui_sab2_b.integer);
//[/RGBSabers]

}


//extern qboolean ItemParse_model_g2skin_go( itemDef_t *item, const char *skinName );
extern qboolean ItemParse_model_g2anim_go( itemDef_t *item, const char *animName );
//extern qboolean ItemParse_asset_model_go( itemDef_t *item, const char *name );

void UI_UpdateCharacterSkin( void )
{
	menuDef_t *menu;
	itemDef_t *item;
	char skin[MAX_QPATH];
	char model[MAX_QPATH];
	char head[MAX_QPATH];
	char torso[MAX_QPATH];
	char legs[MAX_QPATH];

	menu = Menu_GetFocused();	// Get current menu

	if (!menu)
	{
		return;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "character");

	if (!item)
	{
		Com_Error( ERR_FATAL, "UI_UpdateCharacterSkin: Could not find item (character) in menu (%s)", menu->window.name);
	}

	trap_Cvar_VariableStringBuffer("ui_char_model", model, sizeof(model));
	trap_Cvar_VariableStringBuffer("ui_char_skin_head", head, sizeof(head));
	trap_Cvar_VariableStringBuffer("ui_char_skin_torso", torso, sizeof(torso));
	trap_Cvar_VariableStringBuffer("ui_char_skin_legs", legs, sizeof(legs));

	Com_sprintf( skin, sizeof( skin ), "models/players/%s/|%s|%s|%s", 
										model, 
										head, 
										torso, 
										legs 
				);

	if (item->ghoul2 && (item->flags & ITF_G2VALID) && item->typeData &&
		!Q_stricmp(((modelDef_t *)item->typeData)->g2PreviewSkin, skin))
		return;
	ItemParse_model_g2skin_go( item, skin );
}

static void UI_ResetCharacterListBoxes( void )
{

	itemDef_t *item;
	menuDef_t *menu;
	listBoxDef_t *listPtr;

	menu = Menu_GetFocused();

	if (menu)
	{
		item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "headlistbox");
		if (item)
		{
			listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
			if( listPtr )
			{
				listPtr->cursorPos = 0;
			}
			item->cursorPos = 0;
		}

		item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "torsolistbox");
		if (item)
		{
			listPtr = (listBoxDef_t*)item->typeData;
			if( listPtr )
			{
				listPtr->cursorPos = 0;
			}
			item->cursorPos = 0;
		}

		item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "lowerlistbox");
		if (item)
		{
			listPtr = (listBoxDef_t*)item->typeData;
			if( listPtr )
			{
				listPtr->cursorPos = 0;
			}
			item->cursorPos = 0;
		}

		item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "colorbox");
		if (item)
		{
			listPtr = (listBoxDef_t*)item->typeData;
			if( listPtr )
			{
				listPtr->cursorPos = 0;
			}
			item->cursorPos = 0;
		}
	}
}

//[DynamicMemory_Sabers]
/*moved all saber code into ui_saber.c
#define MAX_SABER_HILTS	64

char *saberSingleHiltInfo [MAX_SABER_HILTS];
char *saberStaffHiltInfo [MAX_SABER_HILTS];
*/

void UI_SaberGetHiltInfo(void);
qboolean UI_SaberProperNameForSaber( const char *saberName, char *saberProperName );
//[/DynamicMemory_Sabers]

static void UI_UpdateCharacter( qboolean changedModel )
{
	menuDef_t *menu;
	itemDef_t *item;
	char modelPath[MAX_QPATH];
	int	animRunLength;
	modelDef_t *preview;
	qboolean modelChanged;

	menu = Menu_GetFocused();	// Get current menu

	if (!menu)
	{
		return;
	}

	item = (itemDef_t *) Menu_FindItemByName(menu, "character");

	if (!item)
	{
		Com_Error( ERR_FATAL, "UI_UpdateCharacter: Could not find item (character) in menu (%s)", menu->window.name);
	}

	ItemParse_model_g2anim_go( item, ui_char_anim.string );

	Com_sprintf( modelPath, sizeof( modelPath ), "models/players/%s/model.glm", UI_Cvar_VariableString ( "ui_char_model" ) );
	preview = (modelDef_t *)item->typeData;
	modelChanged = !item->ghoul2 || !(item->flags & ITF_G2VALID) || !preview ||
		Q_stricmp(preview->g2PreviewModel, modelPath);
	if (modelChanged || preview->g2PreviewAnim != preview->g2anim)
	{
		int start = trap_Milliseconds();
		ItemParse_asset_model_go( item, modelPath, &animRunLength );
		if (trap_Milliseconds() - start >= 100)
			Com_Printf("OBP character preview load: %s (%d ms)\n", modelPath, trap_Milliseconds() - start);
	}

	if ( changedModel && modelChanged )
	{//set all skins to first skin since we don't know you always have all skins
		//FIXME: could try to keep the same spot in each list as you swtich models
		UI_FeederSelection(FEEDER_PLAYER_SKIN_HEAD, 0, item);	//fixme, this is not really the right item!!
		UI_FeederSelection(FEEDER_PLAYER_SKIN_TORSO, 0, item);
		UI_FeederSelection(FEEDER_PLAYER_SKIN_LEGS, 0, item);
		UI_FeederSelection(FEEDER_COLORCHOICES, 0, item);
	}
	UI_UpdateCharacterSkin();
}

static qboolean UI_CampaignIndex(char **args, int *index, int maximum)
{
    const char *text;
    int value=0;
    if (!String_Parse(args,&text) || !*text) return qfalse;
    for (;*text;++text) {
        if (*text<'0' || *text>'9') return qfalse;
        value=value*10+(*text-'0');
        if (value>maximum) return qfalse;
    }
    *index=value;
    return qtrue;
}

static void UI_OpenCampaignSaves(qboolean saving)
{
    uiClientState_t state;
    trap_GetClientState(&state);
    if (saving && (state.connState != CA_ACTIVE || trap_Cvar_VariableValue("g_gametype") != GT_SINGLEPLAYER)) return;
    trap_Cvar_Set("ui_spSaveIngame", state.connState == CA_ACTIVE ? "1" : "0");
    trap_Cvar_Set("ui_spSaveStatus", "");
    trap_Cvar_Set("ui_spSaveSelected", "-1");
    trap_Cvar_Set("ui_spSaveDeleteSlot", "-1");
    trap_Cmd_ExecuteText(EXEC_APPEND, "sp_saves\n");
    Menus_CloseAll();
    if (state.connState == CA_ACTIVE) Menus_ActivateByName("ingame");
    Menus_ActivateByName(saving ? "sp_savegame" : state.connState == CA_ACTIVE ? "sp_loadgame" : "sp_loadgame_front");
    UI_UpdateCampaignSaves();
}

static const char *UI_CampaignSaveName(int slot)
{
    static const char *const names[] = {"slot1","slot2","slot3","slot4","slot5","slot6","quick","auto"};
    return slot >= 0 && slot < (int)(sizeof(names)/sizeof(names[0])) ? names[slot] : NULL;
}

static menuDef_t *UI_CampaignSaveMenu(void)
{
    static const char *const names[] = {"sp_savegame", "sp_loadgame", "sp_loadgame_front"};
    int i;
    for (i = 0; i < (int)(sizeof(names)/sizeof(names[0])); ++i) {
        menuDef_t *menu = Menus_FindByName(names[i]);
        if (menu && (menu->window.flags & WINDOW_VISIBLE)) return menu;
    }
    return NULL;
}

static int UI_CampaignSelectedSlot(const char *cvar)
{
    char value[32], *cursor = value;
    int slot;
    trap_Cvar_VariableStringBuffer(cvar, value, sizeof(value));
    return UI_CampaignIndex(&cursor, &slot, 7) ? slot : -1;
}

/* Save metadata is read-only text. Fit its single displayed line to the OBP
 * panel, retaining the timestamp when a map name needs an ellipsis. */
static void UI_CampaignSaveLabel(const char *raw, char *label, int capacity, int width)
{
    char prefix[1024], suffix[128];
    const char *stamp;
    int length;
        if (!strcmp(raw, "Incompatible or damaged save")) raw = OBP_LocalText("OBP_RUNTIME_INCOMPATIBLE_OR_DAMAGED_SAVE_39EED05B2E", raw);
    if (!strcmp(raw, "Incomplete save")) raw = OBP_LocalText("OBP_RUNTIME_INCOMPLETE_SAVE_F6A54E270E", raw);
    if (!strcmp(raw, "Empty")) raw = OBP_LocalText("OBP_RUNTIME_EMPTY_C6C094BC00", raw);
    Q_strncpyz(label, raw, capacity);
    if (Text_Width(label, .65f, 2) <= width) return;
    Q_strncpyz(prefix, raw, sizeof(prefix));
    suffix[0] = 0;
    stamp = strstr(raw, "  ");
    if (stamp) {
        Q_strncpyz(suffix, stamp, sizeof(suffix));
        prefix[stamp - raw] = 0;
    }
    length = strlen(prefix);
    do {
        /* Keep whole UTF-8 codepoints if a localized status needs trimming. */
        if (length) {
            --length;
            while (length && ((unsigned char)prefix[length] & 0xc0) == 0x80) --length;
            prefix[length] = 0;
        }
        Com_sprintf(label, capacity, "%s...%s", prefix, suffix);
    } while (length && Text_Width(label, .65f, 2) > width);
    if (Text_Width(label, .65f, 2) > width) Q_strncpyz(label, "...", capacity);
}

static void UI_UpdateCampaignSaves(void)
{
    menuDef_t *menu = UI_CampaignSaveMenu();
    char raw[1024], label[1024], old[1024], cvar[64];
    int i, selected, width;
    qboolean saving, selectable;
    if (!menu) return;
    saving = !Q_stricmp(menu->window.name, "sp_savegame");
    width = menu->fullScreen ? 380 : 230;
    for (i = 0; i < 8; ++i) {
        trap_Cvar_VariableStringBuffer(va("ui_spSaveSlot%d", i), raw, sizeof(raw));
        UI_CampaignSaveLabel(raw, label, sizeof(label), width);
        Com_sprintf(cvar, sizeof(cvar), "ui_spSaveDisplay%d", i);
        trap_Cvar_VariableStringBuffer(cvar, old, sizeof(old));
        if (strcmp(old, label)) trap_Cvar_Set(cvar, label);
    }
    selected = UI_CampaignSelectedSlot("ui_spSaveSelected");
    selectable = selected >= 0 && (!saving || selected < 7);
    trap_Cvar_Set("ui_spSaveSelectedWritable", selectable && saving && trap_Cvar_VariableValue("ui_spCanSave") ? "1" : "0");
    trap_Cvar_Set("ui_spSaveSelectedValid", selectable && !saving && trap_Cvar_VariableValue(va("ui_spSaveValid%d", selected)) ? "1" : "0");
    trap_Cvar_Set("ui_spSaveSelectedPresent", selectable && !saving && trap_Cvar_VariableValue(va("ui_spSavePresent%d", selected)) ? "1" : "0");
}

static void UI_SelectCampaignSaveSlot(char **args)
{
    menuDef_t *menu = UI_CampaignSaveMenu();
    int slot;
    if (!menu || !UI_CampaignIndex(args, &slot, !Q_stricmp(menu->window.name, "sp_savegame") ? 6 : 7)) return;
    trap_Cvar_Set("ui_spSaveSelected", va("%d", slot));
    UI_UpdateCampaignSaves();
}

static void UI_CampaignSaveSlot(char **args, qboolean saving)
{
    int slot;
    uiClientState_t state;
    if (!UI_CampaignIndex(args, &slot, 7)) return;
    trap_GetClientState(&state);
    if (saving) {
        if (slot >= 7 || state.connState != CA_ACTIVE || trap_Cvar_VariableValue("g_gametype") != GT_SINGLEPLAYER) return;
        trap_Cmd_ExecuteText(EXEC_APPEND, va("save %s\n", UI_CampaignSaveName(slot)));
    } else {
        if (!trap_Cvar_VariableValue(va("ui_spSaveValid%d",slot))) return;
        UI_SaveMultiplayerSettings();
        trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_UI);
        trap_Key_ClearStates();
        UI_RequestMenuPause(qfalse);
        Menus_CloseAll();
        trap_Cmd_ExecuteText(EXEC_APPEND, va("load %s\n", UI_CampaignSaveName(slot)));
    }
}

static void UI_CampaignSelectedSave(qboolean saving)
{
    menuDef_t *menu = UI_CampaignSaveMenu();
    int slot = UI_CampaignSelectedSlot("ui_spSaveSelected");
    char value[16], *cursor = value;
    if (!menu || slot < 0 || saving != !Q_stricmp(menu->window.name, "sp_savegame")) return;
    if (saving && !trap_Cvar_VariableValue("ui_spCanSave")) return;
    Com_sprintf(value, sizeof(value), "%d", slot);
    UI_CampaignSaveSlot(&cursor, saving);
}

static void UI_CampaignDeleteSave(qboolean confirmed)
{
    menuDef_t *menu = UI_CampaignSaveMenu();
    int slot = UI_CampaignSelectedSlot(confirmed ? "ui_spSaveDeleteSlot" : "ui_spSaveSelected");
    if (!menu || (Q_stricmp(menu->window.name, "sp_loadgame") && Q_stricmp(menu->window.name, "sp_loadgame_front")) || slot < 0 ||
        !trap_Cvar_VariableValue(va("ui_spSavePresent%d", slot))) return;
    if (confirmed) {
        menuDef_t *popup = Menus_FindByName("sp_delete_confirm");
        if (!popup || !(popup->window.flags & WINDOW_VISIBLE)) return;
        trap_Cmd_ExecuteText(EXEC_APPEND, va("sp_delete %s\nsp_saves\n", UI_CampaignSaveName(slot)));
        trap_Cvar_Set("ui_spSaveDeleteSlot", "-1");
        Menus_CloseByName("sp_delete_confirm");
    } else {
        char raw[1024], label[1024];
        trap_Cvar_Set("ui_spSaveDeleteSlot", va("%d", slot));
        trap_Cvar_Set("ui_spSaveDeleteLabel", slot < 6 ? va("@OBP_MENUS_SAVE_SLOT_%d", slot + 1) :
            slot == 6 ? "@OBP_MENUS_QUICK_SAVE" : "@OBP_MENUS_AUTOSAVE");
        trap_Cvar_VariableStringBuffer(va("ui_spSaveSlot%d", slot), raw, sizeof(raw));
        UI_CampaignSaveLabel(raw, label, sizeof(label), 360);
        trap_Cvar_Set("ui_spSaveDeleteInfo", label);
        Menus_ActivateByName("sp_delete_confirm");
    }
}

static qboolean UI_CampaignFailureActive(void)
{
    uiClientState_t state;
    trap_GetClientState(&state);
    return state.connState == CA_ACTIVE &&
        BG_IsCooperativeGametype((int)trap_Cvar_VariableValue("g_gametype")) &&
        !trap_Cvar_VariableValue("ui_demoPlayback") &&
        trap_Cvar_VariableValue("ui_campaignMissionFailed") == 1;
}

static void UI_UpdateCampaignFailure(void)
{
    menuDef_t *menu = Menus_FindByName("missionfailed_menu");
    char reason[4096], line[512], color[16] = "", previous[512], name[64], status[1024];
    const char *cursor;
    int i;
    qboolean ready;
    if (!menu || !(menu->window.flags & WINDOW_VISIBLE)) return;
    // The failed-mission overlay captures input, not simulation time. A
    // previously open pause menu must not leave the live world paused.
    if (UI_CampaignFailureActive() && trap_Cvar_VariableValue("cl_paused"))
        UI_RequestMenuPause(qfalse);
    ready = UI_CampaignFailureActive() && trap_Cvar_VariableValue("ui_campaignChoicesKnown") == 1 &&
        !trap_Cvar_VariableValue("ui_campaignRetryPending");
    trap_Cvar_Set("ui_campaignRetryReady", ready && trap_Cvar_VariableValue("ui_campaignRestartAllowed") == 1 ? "1" : "0");
    trap_Cvar_Set("ui_campaignCheckpointReady", ready &&
        trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER &&
        trap_Cvar_VariableValue("ui_campaignCheckpointAllowed") == 1 &&
        trap_Cvar_VariableValue("ui_spCheckpointAvailable") ? "1" : "0");
    trap_Cvar_Set("ui_campaignMissingCheckpoint", trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER &&
        !trap_Cvar_VariableValue("ui_spCheckpointAvailable") ? "1" : "0");
    trap_Cvar_Set("ui_campaignCoopCheckpoint", trap_Cvar_VariableValue("g_gametype") == GT_COOPERATIVE ? "1" : "0");
    trap_Cvar_VariableStringBuffer("ui_spSaveStatus", status, sizeof(status));
    if (!*status) trap_Cvar_VariableStringBuffer("ui_campaignChoiceStatus", status, sizeof(status));
    trap_Cvar_Set("ui_campaignFailureStatus", status);
    trap_Cvar_VariableStringBuffer("ui_campaignFailureReason", reason, sizeof(reason));
    cursor = reason;
    for (i = 0; i < 5; ++i) {
        line[0] = 0;
        if (*cursor) cursor = UI_CampaignObjectiveLine(cursor, line, sizeof(line), 336, .65f, 2, color);
        if (i == 4 && *cursor) {
            char ending[sizeof(line) + 4];
            Com_sprintf(ending, sizeof(ending), "%s...", line);
            UI_CampaignSaveLabel(ending, line, sizeof(line), 336);
        }
        Com_sprintf(name, sizeof(name), "ui_campaignFailureLine%d", i);
        trap_Cvar_VariableStringBuffer(name, previous, sizeof(previous));
        if (strcmp(previous, line)) trap_Cvar_Set(name, line);
    }
}

static void UI_OpenCampaignFailure(void)
{
    if (!UI_CampaignFailureActive()) return;
    if (!Menus_FindByName("missionfailed_menu")) UI_LoadSingleMenuFile("ui/missionfailed.menu");
    if (!Menus_FindByName("missionfailed_menu")) return;
    trap_Cvar_Set("ui_spSaveStatus", "");
    trap_Cvar_Set("ui_spCheckpointAvailable", "0");
    UI_RequestMenuPause(qfalse);
    trap_Key_ClearStates();
    trap_Key_SetCatcher(KEYCATCH_UI);
    Menus_CloseAll();
    Menus_ActivateByName("missionfailed_menu");
    if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER)
        trap_Cmd_ExecuteText(EXEC_APPEND, "sp_saves\n");
    UI_UpdateCampaignFailure();
}


// Keep the published millisecond identity as decimal text: cvar float values
// lose integer precision during a long session. The server validates it again.
static qboolean UI_CampaignChoiceTime(char *text, int capacity)
{
    const unsigned char *p;
    unsigned int value = 0;
    trap_Cvar_VariableStringBuffer("ui_campaignChoiceTime", text, capacity);
    if (!*text) return qfalse;
    for (p = (const unsigned char *)text; *p; ++p) {
        unsigned int digit;
        if (*p < '0' || *p > '9') return qfalse;
        digit = *p - '0';
        if (value > (2147483647u - digit) / 10u) return qfalse;
        value = value * 10u + digit;
    }
    return qtrue;
}

static qboolean UI_CampaignCompleteActive(void)
{
    uiClientState_t state;
    trap_GetClientState(&state);
    return state.connState == CA_ACTIVE &&
        trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER &&
        !trap_Cvar_VariableValue("ui_demoPlayback") &&
        trap_Cvar_VariableValue("ui_campaignMissionComplete") == 1;
}

static void UI_UpdateCampaignComplete(void)
{
    menuDef_t *menu = Menus_FindByName("missioncomplete_menu");
    qboolean ready;
    if (!menu || !(menu->window.flags & WINDOW_VISIBLE)) return;
    if (UI_CampaignCompleteActive() && trap_Cvar_VariableValue("cl_paused"))
        UI_RequestMenuPause(qfalse);
    ready = UI_CampaignCompleteActive() && trap_Cvar_VariableValue("ui_campaignChoicesKnown") == 1 &&
        !trap_Cvar_VariableValue("ui_campaignRetryPending");
    trap_Cvar_Set("ui_campaignNextReady", ready && trap_Cvar_VariableValue("ui_campaignNextAllowed") == 1 ? "1" : "0");
    trap_Cvar_Set("ui_campaignCompleteRestartReady", ready && trap_Cvar_VariableValue("ui_campaignRestartAllowed") == 1 ? "1" : "0");
}

static void UI_OpenCampaignComplete(void)
{
    if (!UI_CampaignCompleteActive()) return;
    if (!Menus_FindByName("missioncomplete_menu")) UI_LoadSingleMenuFile("ui/missioncomplete.menu");
    if (!Menus_FindByName("missioncomplete_menu")) return;
    UI_RequestMenuPause(qfalse);
    trap_Key_ClearStates();
    trap_Key_SetCatcher(KEYCATCH_UI);
    Menus_CloseAll();
    Menus_ActivateByName("missioncomplete_menu");
    UI_UpdateCampaignComplete();
}

static void UI_CampaignCompleteChoice(char **args)
{
    const char *choice;
    char time[32];
    menuDef_t *menu = Menus_FindByName("missioncomplete_menu");
    if (!menu || !(menu->window.flags & WINDOW_VISIBLE) || !UI_CampaignCompleteActive() ||
        trap_Cvar_VariableValue("ui_campaignChoicesKnown") != 1 ||
        trap_Cvar_VariableValue("ui_campaignRetryPending") || !String_Parse(args, &choice) ||
        !UI_CampaignChoiceTime(time, sizeof(time))) return;
    if (!strcmp(choice, "next")) {
        if (trap_Cvar_VariableValue("ui_campaignNextAllowed") != 1) return;
    } else if (!strcmp(choice, "restart")) {
        if (trap_Cvar_VariableValue("ui_campaignRestartAllowed") != 1) return;
    } else return;
    trap_Key_ClearStates();
    UI_RequestMenuPause(qfalse);
    // Keep the result visible until the server accepts the exact result/action.
    trap_Cmd_ExecuteText(EXEC_APPEND, va("cmd spMissionComplete %s %s\n", choice, time));
}

static void UI_CampaignFailureChoice(char **args)
{
    const char *choice;
    char time[32];
    menuDef_t *menu = Menus_FindByName("missionfailed_menu");
    if (!menu || !(menu->window.flags & WINDOW_VISIBLE) || !UI_CampaignFailureActive() ||
        trap_Cvar_VariableValue("ui_campaignChoicesKnown") != 1 ||
        trap_Cvar_VariableValue("ui_campaignRetryPending") || !String_Parse(args, &choice) ||
        !UI_CampaignChoiceTime(time, sizeof(time))) return;
    if (!strcmp(choice, "checkpoint")) {
        if (trap_Cvar_VariableValue("g_gametype") != GT_SINGLEPLAYER ||
            trap_Cvar_VariableValue("ui_campaignCheckpointAllowed") != 1 ||
            !trap_Cvar_VariableValue("ui_spCheckpointAvailable")) return;
    } else if (!strcmp(choice, "restart")) {
        if (trap_Cvar_VariableValue("ui_campaignRestartAllowed") != 1) return;
    } else return;
    trap_Cvar_Set("ui_spSaveStatus", "");
    trap_Key_ClearStates();
    UI_RequestMenuPause(qfalse);
    trap_Cmd_ExecuteText(EXEC_APPEND, va("cmd spMissionRetry %s %s\n", choice, time));
}

static void UI_RunMenuScript(char **args) 
{
	const char *name, *name2;
	char buff[1024];

	if (String_Parse(args, &name)) 
	{
		if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER &&
			(!Q_stricmp(name, "addBot") || !Q_stricmp(name, "orders") ||
			 !Q_stricmp(name, "voiceOrders") || !Q_stricmp(name, "voiceOrdersTeam") ||
			 !Q_stricmp(name, "voteLeader") || !Q_stricmp(name, "voteTeamKick") ||
			 !Q_stricmp(name, "voteGame") || !Q_stricmp(name, "voteMap") ||
			 !Q_stricmp(name, "voteKick") || !Q_stricmp(name, "setsiegeclassandteam"))) {
			return;
		}
		if (Q_stricmp(name, "StartServer") == 0) 
		{//racc - UI script for starting game.
			int i, added = 0;
			int requestedBots = 0;
			int requiredClients = 0;
			int maxcl = 0;
			float skill;
			int reserveLocalClient = 0;
			int privateClients = 0;
			int warmupTime = 0;
			int doWarmup = 0;
			qboolean useBotList;
			
			if (ui_netGameType.integer < 0 || ui_netGameType.integer >= uiInfo.numGameTypes ||
				ui_currentNetMap.integer < 0 || ui_currentNetMap.integer >= uiInfo.mapCount) {
				return;
			}
			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum < GT_FFA ||
				uiInfo.gameTypes[ui_netGameType.integer].gtEnum > GT_CTY) {
				return;
			}
			UI_RestoreMultiplayerSettings();
			trap_Cvar_Set("bot_enable", "1");
			ui_actualNetGameType.integer = uiInfo.gameTypes[ui_netGameType.integer].gtEnum;
			trap_Cvar_Set("ui_actualNetGameType", va("%d", ui_actualNetGameType.integer));

			// Preserve the existing human-only Siege create-menu policy without
			// touching the roster stored for other gametypes.
			useBotList = (ui_actualNetGameType.integer != GT_SIEGE &&
				trap_Cvar_VariableValue("ui_botList") != 0.0f) ? qtrue : qfalse;
			// An explicitly chosen army is a fixed starting roster, not a random population target.
			trap_Cvar_Set("g_obpArmyRosterLock", (useBotList && UI_BotArmySelected()) ? "1" : "0");

			trap_Cvar_Set("cg_thirdPerson", "0");
			trap_Cvar_Set("cg_cameraOrbit", "0");
			// for Solo games I set this to 1 in the menu and don't want it stomped here,
			// this cvar seems to be reset to 0 in all the proper places so... -dmv
		//	trap_Cvar_Set("ui_singlePlayerActive", "0");

			// if a solo game is started, automatically turn dedicated off here (don't want to do it in the menu, might get annoying)
			if( trap_Cvar_VariableValue( "ui_singlePlayerActive" ) )
			{
				trap_Cvar_Set( "dedicated", "0" );
			}
			else
			{
				trap_Cvar_SetValue( "dedicated", Com_Clamp( 0, 2, ui_dedicated.integer ) );
			}
			//[OLDGAMETYPES]
			trap_Cvar_SetValue( "g_gametype", Com_Clamp( GT_FFA, GT_CTY, uiInfo.gameTypes[ui_netGameType.integer].gtEnum ) );
			//trap_Cvar_SetValue( "g_gametype", Com_Clamp( 0, 8, uiInfo.gameTypes[ui_netGameType.integer].gtEnum ) );
			//[/OLDGAMETYPES]
			//trap_Cvar_Set("g_redTeam", UI_Cvar_VariableString("ui_teamName"));
			//trap_Cvar_Set("g_blueTeam", UI_Cvar_VariableString("ui_opponentName"));

			// Only inspect the saved bot roster when List is enabled. Turning
			// List off deliberately leaves every ui_blueteam/ui_redteam slot untouched
			// so a bot-free map can be launched without rebuilding the roster later.
			if (useBotList)
			{
				// Count all requested pregame bots first and reserve enough client slots
				// before the map/addbot commands are queued. When the pregame team list
				// was extended beyond the vanilla 16-slot setup, the old logic would try
				// to add bots against the current sv_maxclients and only bump the cvar
				// after hitting the limit, which truncates or reshuffles the startup
				// roster in GT_TEAM.
				for (i = 0; i < PLAYERS_PER_TEAM; i++)
				{
					if (trap_Cvar_VariableValue(va("ui_blueteam%i", i+1)) > 1)
					{
						requestedBots++;
					}
					if (trap_Cvar_VariableValue(va("ui_redteam%i", i+1)) > 1)
					{
						requestedBots++;
					}
				}
			}

			/*
			The solo path forces dedicated off above, even when ui_dedicated still
			contains an old menu value.  Reserve the listen-server host from the
			actual launch mode, not only from that cached UI cvar.
			*/
			reserveLocalClient =
				trap_Cvar_VariableValue("ui_singlePlayerActive") || !ui_dedicated.integer;

			/* Private client slots are not available to bots.  They have no useful
			   purpose in a locally-created listen server and can silently reduce the
			   number of selected bots that trap_BotAllocateClient can allocate. */
			if (reserveLocalClient)
			{
				trap_Cvar_Set("sv_privateClients", "0");
			}
			else
			{
				privateClients = trap_Cvar_VariableValue("sv_privateClients");
				privateClients = Com_Clamp(0, MAX_CLIENTS, privateClients);
			}

			requiredClients = requestedBots + (reserveLocalClient ? 1 : 0) + privateClients;
			if (requiredClients < 2)
			{
				requiredClients = 2;
			}
			if (requiredClients > MAX_CLIENTS)
			{
				requiredClients = MAX_CLIENTS;
			}
			if (trap_Cvar_VariableValue("sv_maxclients") < requiredClients)
			{
				trap_Cvar_Set("sv_maxclients", va("%i", requiredClients));
			}

			/*
			g_maxGameClients is an independent latched cap on active players.
			A stale archived value of 16 makes every later bot connect as a
			spectator even when sv_maxclients is higher.  Non-duel matches created
			from this menu are intentionally uncapped; sv_maxclients remains the
			only population limit.
			*/
			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum != GT_DUEL &&
				uiInfo.gameTypes[ui_netGameType.integer].gtEnum != GT_POWERDUEL)
			{
				trap_Cvar_Set("g_maxGameClients", "0");
			}

			/*
			Use the computed value for this launch. sv_maxclients is latched, so
			reading it back immediately can still return the previous map's value,
			which truncates the preloaded team-bot roster even though the new map
			has been asked to start with a higher client count.
			*/
			maxcl = requiredClients;

			trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait ; wait ; map %s\n", uiInfo.mapList[ui_currentNetMap.integer].mapLoadName ) );
			skill = trap_Cvar_VariableValue( "g_spSkill" );

			//Cap the warmup values in case the user tries a dumb setting.
			warmupTime = trap_Cvar_VariableValue( "g_warmup" );
			doWarmup = trap_Cvar_VariableValue( "g_doWarmup" );

			if (doWarmup && warmupTime < 1)
			{
				trap_Cvar_Set("g_doWarmup", "0");
			}
			if (warmupTime < 5)
			{
				trap_Cvar_Set("g_warmup", "5");
			}
			if (warmupTime > 120)
			{
				trap_Cvar_Set("g_warmup", "120");
			}

			if (trap_Cvar_VariableValue( "g_gametype" ) == GT_DUEL ||
				trap_Cvar_VariableValue( "g_gametype" ) == GT_POWERDUEL)
			{ //always set fraglimit 1 when starting a duel game
				trap_Cvar_Set("fraglimit", "1");
				trap_Cvar_Set("timelimit", "0");
			}

			{
				int botCapacity = maxcl;
				int delay = 100;
				const int delayStep = 100;

				/* Disarm any transient roster left by an older build. */
				trap_Cvar_Set("ui_pregameBotCount", "0");
				trap_Cvar_Set("ui_pregameBotMap", "");

				if (reserveLocalClient && botCapacity > 0)
				{
					botCapacity--;
				}
				if (privateClients > 0)
				{
					botCapacity -= privateClients;
					if (botCapacity < 0)
					{
						botCapacity = 0;
					}
				}

				if (useBotList)
				{
					/*
					Queue the complete roster immediately, as in the confirmed working
					pre-eFlags2 build.  G_AddBot allocates and connects every bot through
					the normal client path at once; only ClientBegin is staggered.
					*/
					for (i = 0; i < PLAYERS_PER_TEAM && added < botCapacity; i++)
					{
						int bot = trap_Cvar_VariableValue(va("ui_blueteam%i", i + 1));
						const char *botName;

						if (bot > 1 && added < botCapacity)
						{
							botName = UI_GetBotNameByNumber(bot - 2);
							if (BG_IsTeamGametype(ui_actualNetGameType.integer))
							{
								Com_sprintf(buff, sizeof(buff),
									"addbot \"%s\" %f Blue %i \"%s\"\n",
									botName, skill, delay, botName);
							}
							else
							{
								Com_sprintf(buff, sizeof(buff),
									"addbot \"%s\" %f \"\" %i \"%s\"\n",
									botName, skill, delay, botName);
							}
							trap_Cmd_ExecuteText(EXEC_APPEND, buff);
							added++;
							delay += delayStep;
						}

						bot = trap_Cvar_VariableValue(va("ui_redteam%i", i + 1));
						if (bot > 1 && added < botCapacity)
						{
							botName = UI_GetBotNameByNumber(bot - 2);
							if (BG_IsTeamGametype(ui_actualNetGameType.integer))
							{
								Com_sprintf(buff, sizeof(buff),
									"addbot \"%s\" %f Red %i \"%s\"\n",
									botName, skill, delay, botName);
							}
							else
							{
								Com_sprintf(buff, sizeof(buff),
									"addbot \"%s\" %f \"\" %i \"%s\"\n",
									botName, skill, delay, botName);
							}
							trap_Cmd_ExecuteText(EXEC_APPEND, buff);
							added++;
							delay += delayStep;
						}
					}
				}
			}

        } else if (Q_stricmp(name, "openCampaignMission") == 0) {
            if ((int)trap_Cvar_VariableValue("g_gametype") == GT_SIEGE) {
                Menus_CloseAll();
                Menus_ActivateByName("ingame");
                Menus_ActivateByName("ingame_siegeobjectives");
                return;
            }
            if (trap_Cvar_VariableValue("g_gametype") != GT_SINGLEPLAYER &&
                trap_Cvar_VariableValue("g_gametype") != GT_COOPERATIVE) return;
            if (trap_Cvar_VariableValue("ui_campaignSelectionActive")) {
                Menus_CloseAll();
                Menus_ActivateByName("ingame");
                Menus_ActivateByName("ingameMissionSelect");
            } else {
                trap_Cvar_Set("ui_campaignObjectivePage", "0");
                Menus_CloseAll();
                Menus_ActivateByName("ingame");
                Menus_ActivateByName("ingame_campaign_objectives");
            }
        } else if (Q_stricmp(name, "campaignObjectivesPrevious") == 0) {
            int page = (int)trap_Cvar_VariableValue("ui_campaignObjectivePage");
            trap_Cvar_Set("ui_campaignObjectivePage", va("%d", page > 0 ? page - 1 : 0));
        } else if (Q_stricmp(name, "campaignObjectivesNext") == 0) {
            int page = (int)trap_Cvar_VariableValue("ui_campaignObjectivePage");
            int pages = (int)trap_Cvar_VariableValue("ui_campaignObjectivePages");
            if (page >= 0 && page + 1 < pages) trap_Cvar_Set("ui_campaignObjectivePage", va("%d", page + 1));
        } else if (Q_stricmp(name, "chooseCampaignMission") == 0) {
            int choice;
            if(!UI_CampaignIndex(args,&choice,5) || choice != 5) return;
            if (trap_Cvar_VariableValue("g_gametype") != GT_SINGLEPLAYER &&
                trap_Cvar_VariableValue("g_gametype") != GT_COOPERATIVE) return;
            if (!trap_Cvar_VariableValue("ui_campaignSelectionActive") ||
                !trap_Cvar_VariableValue("ui_campaignContinue")) return;
            trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_UI);
            trap_Key_ClearStates();
            UI_RequestMenuPause(qfalse);
            Menus_CloseAll();
            trap_Cmd_ExecuteText(EXEC_APPEND,va("cmd spMissionChoose %d\n",choice));
        } else if (Q_stricmp(name, "openSaveGame") == 0) {
            UI_OpenCampaignSaves(qtrue);
        } else if (Q_stricmp(name, "openLoadGame") == 0) {
            UI_OpenCampaignSaves(qfalse);
        } else if (Q_stricmp(name, "saveCampaignSlot") == 0) {
            UI_CampaignSaveSlot(args,qtrue);
        } else if (Q_stricmp(name, "loadCampaignSlot") == 0) {
            UI_CampaignSaveSlot(args,qfalse);
        } else if (Q_stricmp(name, "selectCampaignSaveSlot") == 0) {
            UI_SelectCampaignSaveSlot(args);
        } else if (Q_stricmp(name, "saveSelectedCampaignSlot") == 0) {
            UI_CampaignSelectedSave(qtrue);
        } else if (Q_stricmp(name, "loadSelectedCampaignSlot") == 0) {
            UI_CampaignSelectedSave(qfalse);
        } else if (Q_stricmp(name, "deleteCampaignSave") == 0) {
            UI_CampaignDeleteSave(qfalse);
        } else if (Q_stricmp(name, "confirmCampaignDelete") == 0) {
            UI_CampaignDeleteSave(qtrue);
        } else if (Q_stricmp(name, "cancelCampaignDelete") == 0) {
            trap_Cvar_Set("ui_spSaveDeleteSlot", "-1");
            Menus_CloseByName("sp_delete_confirm");
        } else if (Q_stricmp(name, "refreshCampaignFailure") == 0) {
            UI_UpdateCampaignFailure();
        } else if (Q_stricmp(name, "campaignFailureChoice") == 0) {
            UI_CampaignFailureChoice(args);
        } else if (Q_stricmp(name, "refreshCampaignComplete") == 0) {
            UI_UpdateCampaignComplete();
        } else if (Q_stricmp(name, "campaignCompleteChoice") == 0) {
            UI_CampaignCompleteChoice(args);
        } else if (Q_stricmp(name, "closeCampaignSaves") == 0) {
            trap_Cvar_Set("ui_spSaveDeleteSlot", "-1");
            Menus_CloseAll();
            if (trap_Cvar_VariableValue("ui_spSaveIngame")) {
                Menus_ActivateByName("ingame");
                Menus_ActivateByName("ingame_about");
            } else Menus_ActivateByName("singleplayerMenu");
        } else if (Q_stricmp(name, "loadSingleplayerMaps") == 0) {
            int i;
            int count;
            int selected = -1;

            /* Separate singleplayer selector: do not modify ui_netGameType,
             * ui_currentNetMap or any of the multiplayer bot roster. */
            UI_LoadArenas();
            count = UI_MapCountByGameType(qtrue);

            if (count > 0) {
                if (ui_currentMap.integer >= 0 &&
                    ui_currentMap.integer < uiInfo.mapCount &&
                    uiInfo.mapList[ui_currentMap.integer].active) {
                    selected = ui_currentMap.integer;
                } else {
                    for (i = 0; i < uiInfo.mapCount; i++) {
                        if (uiInfo.mapList[i].active) {
                            selected = i;
                            break;
                        }
                    }
                }
                if (selected >= 0) {
                    ui_currentMap.integer = selected;
                    trap_Cvar_Set("ui_currentMap", va("%d", selected));
                    ui_mapIndex.integer = UI_GetIndexFromSelection(selected);
                    trap_Cvar_Set("ui_mapIndex", va("%d", ui_mapIndex.integer));
                    Menu_SetFeederSelection(NULL, FEEDER_MAPS,
                                            ui_mapIndex.integer, "newgame_sp");
                }
            } else {
                Com_Printf(S_COLOR_YELLOW "Singleplayer: no maps tagged singleplayer were found.\n");
            }
        } else if (Q_stricmp(name, "StartSingleplayerGame") == 0) {
            const int selected = (int)trap_Cvar_VariableValue("ui_currentMap");
            const char *mapName = NULL;

            /* Recheck the chosen map against the fixed game type.  Never
             * launch the multiplayer roster or a map from another mode. */
            if (UI_MapCountByGameType(qtrue) > 0 &&
                selected >= 0 && selected < uiInfo.mapCount &&
                uiInfo.mapList[selected].active) {
                mapName = uiInfo.mapList[selected].mapLoadName;
            }
            if (!mapName || !mapName[0]) {
                Com_Printf(S_COLOR_YELLOW "Singleplayer: select a compatible map before starting.\n");
                trap_Cvar_Set("com_errorMessage",
                    "No Singleplayer-compatible map selected. Install a map with type singleplayer in its arena definition.");
                Menus_ActivateByName("error_popmenu");
            } else {
                trap_Cvar_Set("ui_singlePlayerActive", "1");
                trap_Cvar_Set("dedicated", "0");
                UI_SaveMultiplayerSettings();
                trap_Cvar_Set("g_gametype", va("%d", GT_SINGLEPLAYER));
                trap_Cvar_Set("sv_maxclients", "1");
                trap_Cvar_Set("bot_enable", "0");
                trap_Cvar_Set("bot_minplayers", "0");
                trap_Cvar_Set("g_obpArmyRosterLock", "0");
                trap_Cvar_Set("ui_pregameBotCount", "0");
                trap_Cvar_Set("ui_pregameBotMap", "");
                trap_Cvar_Set("g_maxGameClients", "0");
                trap_Cvar_Set("sv_privateClients", "0");
                trap_Cvar_Set("tiers_complete", "");
                trap_Cvar_Set("tier_storyinfo", "1");
                trap_Cvar_Set("g_spCarryMap", "");
                trap_Cvar_Set("g_spCarrySpawn", "");
                trap_Cvar_Set("g_spCarryLight", "0");
                /* No ui_botList or addbot calls: New Game is map-only. */
                trap_Cmd_ExecuteText(EXEC_APPEND,
                    va("wait ; wait ; map %s\n", mapName));
            }
		} else if (Q_stricmp(name, "updateSPMenu") == 0) {
			UI_SetCapFragLimits(qtrue);
			UI_MapCountByGameType(qtrue);
			ui_mapIndex.integer = UI_GetIndexFromSelection(ui_currentMap.integer);
			trap_Cvar_Set("ui_mapIndex", va("%d", ui_mapIndex.integer));
			Menu_SetFeederSelection(NULL, FEEDER_MAPS, ui_mapIndex.integer, "skirmish");
			UI_GameType_HandleKey(0, 0, A_MOUSE1, qfalse);
			UI_GameType_HandleKey(0, 0, A_MOUSE2, qfalse);
		} else if (Q_stricmp(name, "resetDefaults") == 0) {
			trap_Cmd_ExecuteText( EXEC_APPEND, "cvar_restart\n");
			trap_Cmd_ExecuteText( EXEC_APPEND, "exec mpdefault.cfg\n");
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart\n" );
			trap_Cvar_Set("com_introPlayed", "1" );
#ifdef USE_CD_KEY
		} else if (Q_stricmp(name, "getCDKey") == 0) {
			char out[17];
			trap_GetCDKey(buff, 17);
			trap_Cvar_Set("cdkey1", "");
			trap_Cvar_Set("cdkey2", "");
			trap_Cvar_Set("cdkey3", "");
			trap_Cvar_Set("cdkey4", "");
			if (strlen(buff) == CDKEY_LEN) {
				Q_strncpyz(out, buff, 5);
				trap_Cvar_Set("cdkey1", out);
				Q_strncpyz(out, buff + 4, 5);
				trap_Cvar_Set("cdkey2", out);
				Q_strncpyz(out, buff + 8, 5);
				trap_Cvar_Set("cdkey3", out);
				Q_strncpyz(out, buff + 12, 5);
				trap_Cvar_Set("cdkey4", out);
			}

		} else if (Q_stricmp(name, "verifyCDKey") == 0) {
			buff[0] = '\0';
			Q_strcat(buff, 1024, UI_Cvar_VariableString("cdkey1")); 
			Q_strcat(buff, 1024, UI_Cvar_VariableString("cdkey2")); 
			Q_strcat(buff, 1024, UI_Cvar_VariableString("cdkey3")); 
			Q_strcat(buff, 1024, UI_Cvar_VariableString("cdkey4")); 
			trap_Cvar_Set("cdkey", buff);
			if (trap_VerifyCDKey(buff, UI_Cvar_VariableString("cdkeychecksum"))) {
				trap_Cvar_Set("ui_cdkeyvalid", "CD Key Appears to be valid.");
				trap_SetCDKey(buff);
			} else {
				trap_Cvar_Set("ui_cdkeyvalid", "CD Key does not appear to be valid.");
			}
#endif // USE_CD_KEY
		} else if (Q_stricmp(name, "loadArenas") == 0) {
			if (!uiInfo.inGameLoad) {
				UI_RestoreMultiplayerSettings();
			}
			UI_LoadArenas();
			UI_MapCountByGameType(qfalse);
			Menu_SetFeederSelection(NULL, FEEDER_ALLMAPS, gUISelectedMap, "createserver");
			uiForceRank = trap_Cvar_VariableValue("g_maxForceRank");
		} else if (Q_stricmp(name, "saveControls") == 0) {
			Controls_SetConfig(qtrue);
		} else if (Q_stricmp(name, "loadControls") == 0) {
			Controls_GetConfig();
		} else if (Q_stricmp(name, "clearError") == 0) {
			trap_Cvar_Set("com_errorMessage", "");
		} else if (Q_stricmp(name, "loadGameInfo") == 0) {
			UI_ParseGameInfo("ui/jamp/gameinfo.txt");
			UI_LoadBestScores(uiInfo.mapList[ui_currentMap.integer].mapLoadName, uiInfo.gameTypes[ui_gameType.integer].gtEnum);
		} else if (Q_stricmp(name, "resetScores") == 0) {
			UI_ClearScores();
		} else if (Q_stricmp(name, "RefreshServers") == 0) {
			UI_StartServerRefresh(qtrue);
			UI_BuildServerDisplayList(qtrue);
		} else if (Q_stricmp(name, "RefreshFilter") == 0) {
			UI_StartServerRefresh(qfalse);
			UI_BuildServerDisplayList(qtrue);
		} else if (Q_stricmp(name, "RunSPDemo") == 0) {
			if (uiInfo.demoAvailable) {
			  trap_Cmd_ExecuteText( EXEC_APPEND, va("demo %s_%i\n", uiInfo.mapList[ui_currentMap.integer].mapLoadName, uiInfo.gameTypes[ui_gameType.integer].gtEnum));
			}
		} else if (Q_stricmp(name, "LoadDemos") == 0) {
			UI_LoadDemos();
		} else if (Q_stricmp(name, "LoadMovies") == 0) {
			UI_LoadMovies();
		} else if (Q_stricmp(name, "LoadMods") == 0) {
			UI_LoadMods();
		} else if (Q_stricmp(name, "playMovie") == 0) {
			if (uiInfo.previewMovie >= 0) {
			  trap_CIN_StopCinematic(uiInfo.previewMovie);
			}
			trap_Cmd_ExecuteText( EXEC_APPEND, va("cinematic %s.roq 2\n", uiInfo.movieList[uiInfo.movieIndex]));
		} else if (Q_stricmp(name, "RunMod") == 0) {
			trap_Cvar_Set( "fs_game", uiInfo.modList[uiInfo.modIndex].modName);
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
		} else if (Q_stricmp(name, "RunDemo") == 0) {
			trap_Cmd_ExecuteText( EXEC_APPEND, va("demo \"%s\"\n", uiInfo.demoList[uiInfo.demoIndex]));
		} else if (Q_stricmp(name, "Quake3") == 0) {
			trap_Cvar_Set( "fs_game", "");
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
		} else if (Q_stricmp(name, "closeJoin") == 0) {
			if (uiInfo.serverStatus.refreshActive) {
				UI_StopServerRefresh();
				uiInfo.serverStatus.nextDisplayRefresh = 0;
				uiInfo.nextServerStatusRefresh = 0;
				uiInfo.nextFindPlayerRefresh = 0;
				UI_BuildServerDisplayList(qtrue);
			} else {
				Menus_CloseByName("joinserver");
				Menus_OpenByName("main");
			}
		} else if (Q_stricmp(name, "StopRefresh") == 0) {
			UI_StopServerRefresh();
			uiInfo.serverStatus.nextDisplayRefresh = 0;
			uiInfo.nextServerStatusRefresh = 0;
			uiInfo.nextFindPlayerRefresh = 0;
		} else if (Q_stricmp(name, "UpdateFilter") == 0) {
			UI_StartServerRefresh(qtrue);
			UI_BuildServerDisplayList(qtrue);
			UI_FeederSelection(FEEDER_SERVERS, 0, NULL );

		} else if (Q_stricmp(name, "ServerStatus") == 0) {
			trap_LAN_GetServerAddressString(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], uiInfo.serverStatusAddress, sizeof(uiInfo.serverStatusAddress));
			UI_BuildServerStatus(qtrue);
		} else if (Q_stricmp(name, "FoundPlayerServerStatus") == 0) {
			Q_strncpyz(uiInfo.serverStatusAddress, uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer], sizeof(uiInfo.serverStatusAddress));
			UI_BuildServerStatus(qtrue);
			Menu_SetFeederSelection(NULL, FEEDER_FINDPLAYER, 0, NULL);
		} else if (Q_stricmp(name, "FindPlayer") == 0) {
			UI_BuildFindPlayerList(qtrue);
			// clear the displayed server status info
			uiInfo.serverStatusInfo.numLines = 0;
			Menu_SetFeederSelection(NULL, FEEDER_FINDPLAYER, 0, NULL);
		}
		else if (Q_stricmp(name, "checkservername") == 0)
		{
			UI_CheckServerName();
			
		}
		else if (Q_stricmp(name, "checkpassword") == 0)
		{
			if( UI_CheckPassword() )
			{
				UI_JoinServer();
			}
			
		}
		else if (Q_stricmp(name, "JoinServer") == 0)
		{
			UI_JoinServer();
		}
		else if (Q_stricmp(name, "FoundPlayerJoinServer") == 0) {
			trap_Cvar_Set("ui_singlePlayerActive", "0");
			if (uiInfo.currentFoundPlayerServer >= 0 && uiInfo.currentFoundPlayerServer < uiInfo.numFoundPlayerServers) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "connect %s\n", uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer] ) );
			}
		} else if (Q_stricmp(name, "Quit") == 0) {
			trap_Cvar_Set("ui_singlePlayerActive", "0");
			trap_Cmd_ExecuteText( EXEC_NOW, "quit");
		} else if (Q_stricmp(name, "Controls") == 0) {
		  UI_RequestMenuPause(qtrue);
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("setup_menu2");
		} 
		else if (Q_stricmp(name, "Leave") == 0) 
		{
			trap_Cmd_ExecuteText( EXEC_APPEND, "disconnect\n" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("main");
		} 
		else if (Q_stricmp(name, "getvideosetup") == 0) 
		{
			UI_GetVideoSetup ( );
		}
		else if (Q_stricmp(name, "getsaberhiltinfo") == 0) 
		{
			//[DynamicMemory_Sabers]
			UI_SaberGetHiltInfo();
			//UI_SaberGetHiltInfo(saberSingleHiltInfo,saberStaffHiltInfo);
			///[DynamicMemory_Sabers]
		}
		// On the solo game creation screen, we can't see siege maps
		else if (Q_stricmp(name, "checkforsiege") == 0) 
		{
			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_SIEGE)
			{
				// fake out the handler to advance to the next game type
				UI_NetGameType_HandleKey(0, NULL, A_MOUSE1);
			}
		}
		else if (Q_stricmp(name, "updatevideosetup") == 0)
		{
			UI_UpdateVideoSetup ( );
		}
		else if (Q_stricmp(name, "ServerSort") == 0) 
		{
			int sortColumn;
			if (Int_Parse(args, &sortColumn)) {
				// if same column we're already sorting on then flip the direction
				if (sortColumn == uiInfo.serverStatus.sortKey) {
					uiInfo.serverStatus.sortDir = !uiInfo.serverStatus.sortDir;
				}
				// make sure we sort again
				UI_ServersSort(sortColumn, qtrue);
			}
		} else if (Q_stricmp(name, "nextSkirmish") == 0) {
			UI_StartSkirmish(qtrue);
		} else if (Q_stricmp(name, "SkirmishStart") == 0) {
			UI_StartSkirmish(qfalse);
		} else if (Q_stricmp(name, "closeingame") == 0) {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			UI_RequestMenuPause(qfalse);
			Menus_CloseAll();
		} else if (Q_stricmp(name, "voteMap") == 0) {
			if (ui_currentNetMap.integer >=0 && ui_currentNetMap.integer < uiInfo.mapCount) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va("callvote map %s\n",uiInfo.mapList[ui_currentNetMap.integer].mapLoadName) );
			}
		} else if (Q_stricmp(name, "voteKick") == 0) {
			if (uiInfo.playerIndex >= 0 && uiInfo.playerIndex < uiInfo.playerCount) {
				//trap_Cmd_ExecuteText( EXEC_APPEND, va("callvote kick \"%s\"\n",uiInfo.playerNames[uiInfo.playerIndex]) );
				trap_Cmd_ExecuteText( EXEC_APPEND, va("callvote clientkick \"%i\"\n",uiInfo.playerIndexes[uiInfo.playerIndex]) );
			}
		} else if (Q_stricmp(name, "voteGame") == 0) {
			if (ui_netGameType.integer >= 0 && ui_netGameType.integer < uiInfo.numGameTypes) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va("callvote g_gametype %i\n",uiInfo.gameTypes[ui_netGameType.integer].gtEnum) );
			}
		} else if (Q_stricmp(name, "voteLeader") == 0) {
			if (uiInfo.teamIndex >= 0 && uiInfo.teamIndex < uiInfo.myTeamCount) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va("callteamvote leader \"%s\"\n",uiInfo.teamNames[uiInfo.teamIndex]) );
			}
		//[Asteroids]
		} else if (Q_stricmp(name, "voteTeamKick") == 0) {
			if (uiInfo.teamIndex >= 0 && uiInfo.teamIndex < uiInfo.myTeamCount) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va("callteamvote kick \"%s\"\n",uiInfo.teamNames[uiInfo.teamIndex]) );
			}
		//[/Asteroids]
		} else if (Q_stricmp(name, "addBot") == 0) {
			//[TABBot]
			int bottype = trap_Cvar_VariableValue("ui_bottype");
			//[CoOp]
			//allow team bot selection in CoOp Games.
			if (BG_IsTeamGametype((int)trap_Cvar_VariableValue("g_gametype"))) {
			//if (trap_Cvar_VariableValue("g_gametype") >= GT_TEAM) {
			//[/CoOp]
				
				trap_Cmd_ExecuteText( EXEC_APPEND, va("addbot \"%s\" %i %s 0 \"%s\" %i\n", UI_GetBotNameByNumber(uiInfo.botIndex), uiInfo.skillIndex+1, (uiInfo.redBlue == 0) ? "Red" : "Blue", UI_GetBotNameByNumber(uiInfo.botIndex), bottype) );
				//trap_Cmd_ExecuteText( EXEC_APPEND, va("addbot \"%s\" %i %s\n", UI_GetBotNameByNumber(uiInfo.botIndex), uiInfo.skillIndex+1, (uiInfo.redBlue == 0) ? "Red" : "Blue") );
			} else {
				trap_Cmd_ExecuteText( EXEC_APPEND, va("addbot \"%s\" %i %s 0 \"%s\" %i\n", UI_GetBotNameByNumber(uiInfo.botIndex), uiInfo.skillIndex+1, (uiInfo.redBlue == 0) ? "Red" : "Blue", UI_GetBotNameByNumber(uiInfo.botIndex), bottype) );
				//trap_Cmd_ExecuteText( EXEC_APPEND, va("addbot \"%s\" %i %s\n", UI_GetBotNameByNumber(uiInfo.botIndex), uiInfo.skillIndex+1, (uiInfo.redBlue == 0) ? "Red" : "Blue") );
			//[/TABBot]
			}
			UI_GetNumBots();
			Menu_SetFeederSelection(NULL, FEEDER_ALLBOTS, 0, NULL);
		} else if (Q_stricmp(name, "addFavorite") == 0) 
		{
			if (ui_netSource.integer != AS_FAVORITES) 
			{
				char name[MAX_NAME_LENGTH];
				char addr[MAX_NAME_LENGTH];
				int res;

				trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, MAX_STRING_CHARS);
				name[0] = addr[0] = '\0';
				Q_strncpyz(name, 	Info_ValueForKey(buff, "hostname"), MAX_NAME_LENGTH);
				Q_strncpyz(addr, 	Info_ValueForKey(buff, "addr"), MAX_NAME_LENGTH);
				if (strlen(name) > 0 && strlen(addr) > 0) 
				{
					res = trap_LAN_AddServer(AS_FAVORITES, name, addr);
					if (res == 0) 
					{
						// server already in the list
						Com_Printf("Favorite already in list\n");
					}
					else if (res == -1) 
					{
						// list full
						Com_Printf("Favorite list full\n");
					}
					else 
					{
						// successfully added
						Com_Printf("Added favorite server %s\n", addr);


//						trap_SP_GetStringTextString((char *)va("%s_GETTINGINFOFORSERVERS",uiInfo.uiDC.Assets.stringedFile), holdSPString, sizeof(holdSPString));
//						Text_Paint(rect->x, rect->y, scale, newColor, va((char *) holdSPString, trap_LAN_GetServerCount(ui_netSource.integer)), 0, 0, textStyle);

					}
				}
			}
		} 
		else if (Q_stricmp(name, "deleteFavorite") == 0) 
		{
			if (ui_netSource.integer == AS_FAVORITES) 
			{
				char addr[MAX_NAME_LENGTH];
				trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, MAX_STRING_CHARS);
				addr[0] = '\0';
				Q_strncpyz(addr, 	Info_ValueForKey(buff, "addr"), MAX_NAME_LENGTH);
				if (strlen(addr) > 0) 
				{
					trap_LAN_RemoveServer(AS_FAVORITES, addr);
				}
			}
		} 
		else if (Q_stricmp(name, "createFavorite") == 0) 
		{
		//	if (ui_netSource.integer == AS_FAVORITES) 
		//rww - don't know why this check was here.. why would you want to only add new favorites when the filter was favorites?
			{
				char name[MAX_NAME_LENGTH];
				char addr[MAX_NAME_LENGTH];
				int res;

				name[0] = addr[0] = '\0';
				Q_strncpyz(name, 	UI_Cvar_VariableString("ui_favoriteName"), MAX_NAME_LENGTH);
				Q_strncpyz(addr, 	UI_Cvar_VariableString("ui_favoriteAddress"), MAX_NAME_LENGTH);
				if (/*strlen(name) > 0 &&*/ strlen(addr) > 0) {
					res = trap_LAN_AddServer(AS_FAVORITES, name, addr);
					if (res == 0) {
						// server already in the list
						Com_Printf("Favorite already in list\n");
					}
					else if (res == -1) {
						// list full
						Com_Printf("Favorite list full\n");
					}
					else {
						// successfully added
						Com_Printf("Added favorite server %s\n", addr);
					}
				}
			}
		} else if (Q_stricmp(name, "orders") == 0) {
			const char *orders;
			if (String_Parse(args, &orders)) {
				int selectedPlayer = trap_Cvar_VariableValue("cg_selectedPlayer");
				if (selectedPlayer < uiInfo.myTeamCount) {
					Q_strncpyz( buff, orders, sizeof(buff) );					trap_Cmd_ExecuteText( EXEC_APPEND, va(buff, uiInfo.teamClientNums[selectedPlayer]) );
					trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
				} else {
					int i;
					for (i = 0; i < uiInfo.myTeamCount; i++) {
						if (Q_stricmp(UI_Cvar_VariableString("name"), uiInfo.teamNames[i]) == 0) {
							continue;
						}
						Q_strncpyz( buff, orders, sizeof(buff) );						trap_Cmd_ExecuteText( EXEC_APPEND, va(buff, uiInfo.teamNames[i]) );
						trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
					}
				}
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				UI_RequestMenuPause(qfalse);
				Menus_CloseAll();
			}
		} else if (Q_stricmp(name, "voiceOrdersTeam") == 0) {
			const char *orders;
			if (String_Parse(args, &orders)) {
				int selectedPlayer = trap_Cvar_VariableValue("cg_selectedPlayer");
				if (selectedPlayer == uiInfo.myTeamCount) {
					trap_Cmd_ExecuteText( EXEC_APPEND, orders );
					trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
				}
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				UI_RequestMenuPause(qfalse);
				Menus_CloseAll();
			}
		} else if (Q_stricmp(name, "voiceOrders") == 0) {
			const char *orders;
			if (String_Parse(args, &orders)) {
				int selectedPlayer = trap_Cvar_VariableValue("cg_selectedPlayer");

				if (selectedPlayer == uiInfo.myTeamCount)
				{
					selectedPlayer = -1;
					Q_strncpyz( buff, orders, sizeof(buff) );					trap_Cmd_ExecuteText( EXEC_APPEND, va(buff, selectedPlayer) );
				}
				else
				{
					Q_strncpyz( buff, orders, sizeof(buff) );					trap_Cmd_ExecuteText( EXEC_APPEND, va(buff, uiInfo.teamClientNums[selectedPlayer]) );
				}
				trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );

				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				UI_RequestMenuPause(qfalse);
				Menus_CloseAll();
			}
		}
		else if (Q_stricmp(name, "setForce") == 0)
		{
			const char *teamArg;

			if (String_Parse(args, &teamArg))
			{
				/* R97: publish both selected hilts before forcechanged/team join.
				 * The command itself also carries them, eliminating the first-spawn
				 * race between userinfo propagation and ClientSpawn. */
				UI_UpdateSaberCvars();
				gTouchedForce = qtrue;

				if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER)
				{
					/* Join only after the full profile and both sabers are sent.
					 * The server chooses the faction; no manual team is exposed. */
					const qboolean joining =
						((int)trap_Cvar_VariableValue("ui_myteam") == TEAM_SPECTATOR &&
						 !Q_stricmp("free", teamArg));
					UI_UpdateClientForcePowers(joining ? "auto" : NULL);
				}
				else if (Q_stricmp("none", teamArg) == 0)
				{
					UI_UpdateClientForcePowers(NULL);
				}
				else if ( Q_stricmp( "same", teamArg ) == 0 )
				{//stay on current team
					int myTeam = (int)(trap_Cvar_VariableValue("ui_myteam"));
					if ( myTeam != TEAM_SPECTATOR )
					{
						UI_UpdateClientForcePowers(UI_TeamName(myTeam));//will cause him to respawn, if it's been 5 seconds since last one
					}
					else
					{
						UI_UpdateClientForcePowers(NULL);//just update powers
					}
				}
				else
				{
					//[ExpSys]
					//somehow my experience system changes broke the join game button.  
					//Manually setting the approprate variable to send the team change command.
					gTouchedForce = qtrue;
					//[/ExpSys]
					UI_UpdateClientForcePowers(teamArg);
				}
			}
			else
			{
				UI_UpdateClientForcePowers(NULL);
			}
		}
		else if (Q_stricmp(name, "setsiegeclassandteam") == 0)
		{
			//[SIEGECVARFIX]
			int team = (int)siege_Cvar_VariableValue("ui_holdteam");
			int oldteam = (int)siege_Cvar_VariableValue("ui_startsiegeteam");
//			int team = (int)trap_Cvar_VariableValue("ui_holdteam");
//			int oldteam = (int)trap_Cvar_VariableValue("ui_startsiegeteam");
			//[/SIEGECVARFIX]
			qboolean	goTeam = qtrue;
			char	newclassString[512];
			char	startclassString[512];

			//[SIEGECVARFIX]
			siege_Cvar_VariableStringBuffer( "ui_mySiegeClass", newclassString, sizeof(newclassString) );
			siege_Cvar_VariableStringBuffer( "ui_startsiegeclass", startclassString, sizeof(startclassString) );
			//trap_Cvar_VariableStringBuffer( "ui_mySiegeClass", newclassString, sizeof(newclassString) );
			//trap_Cvar_VariableStringBuffer( "ui_startsiegeclass", startclassString, sizeof(startclassString) );
			//[/SIEGECVARFIX]

			// Was just a spectator - is still just a spectator
			if ((oldteam == team) && (oldteam == 3))
			{
				goTeam = qfalse;
			}
			// If new team and class match old team and class, just return to the game.
			else if ((oldteam == team))
			{	// Classes match?
				if (g_UIGloballySelectedSiegeClass != -1)
				{	
					if (!strcmp(startclassString,bgSiegeClasses[g_UIGloballySelectedSiegeClass].name))
					{
						goTeam = qfalse;
					}
				}
			}

			if (goTeam)
			{
				if (team == 1)	// Team red
				{
					trap_Cvar_Set("ui_team", va("%d", team));
				}
				else if (team == 2)	// Team blue
				{
					trap_Cvar_Set("ui_team", va("%d", team));
				}
				else if (team == 3)	// Team spectator
				{
					trap_Cvar_Set("ui_team", va("%d", team));
				}

				if (g_UIGloballySelectedSiegeClass != -1)
				{
					trap_Cmd_ExecuteText( EXEC_APPEND, va("siegeclass \"%s\"\n", bgSiegeClasses[g_UIGloballySelectedSiegeClass].name) );
				}
			}
		}
		else if (Q_stricmp(name, "setBotButton") == 0) 
		{
			UI_SetBotButton();
		}
		else if (Q_stricmp(name, "saveTemplate") == 0) {
			UI_SaveForceTemplate();
		} else if (Q_stricmp(name, "refreshForce") == 0) {
			/* Reopening a checkpoint's native menu must keep its uncommitted
			 * choices. UI_PrepareCheckpointProfile restores the saved selection once. */
			if (!UI_CampaignCheckpointProfilePending()) UI_UpdateForcePowers();
		} else if (Q_stricmp(name, "glCustom") == 0) {
			trap_Cvar_Set("ui_r_glCustom", "4");
		} 
		else if (Q_stricmp(name, "setMovesListDefault") == 0) 
		{
			uiInfo.movesTitleIndex = 2;
		}
		else if (Q_stricmp(name, "resetMovesList") == 0) 
		{
			menuDef_t *menu;
			menu = Menus_FindByName("rulesMenu_moves");
			//update saber models
			if (menu)
			{
				itemDef_t *item  = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "character");
				if (item)
				{
					UI_SaberAttachToChar( item );
				}
			}

			trap_Cvar_Set( "ui_move_desc", " " );
		}
		else if (Q_stricmp(name, "resetcharacterlistboxes") == 0) 
		{
			UI_ResetCharacterListBoxes();
		}
		else if (Q_stricmp(name, "setMoveCharacter") == 0) 
		{
			itemDef_t *item;
			menuDef_t *menu;
			modelDef_t *modelPtr;
			int	animRunLength;

			UI_GetCharacterCvars();

			uiInfo.movesTitleIndex = 0;

			menu = Menus_FindByName("rulesMenu_moves");

			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "character");
				if (item)
				{
					modelPtr = (modelDef_t*)item->typeData;
					if (modelPtr)
					{
						char modelPath[MAX_QPATH];

						uiInfo.movesBaseAnim = datapadMoveTitleBaseAnims[uiInfo.movesTitleIndex];
						ItemParse_model_g2anim_go( item,  uiInfo.movesBaseAnim );
						uiInfo.moveAnimTime = 0 ;

						Com_sprintf( modelPath, sizeof( modelPath ), "models/players/%s/model.glm", UI_Cvar_VariableString ( "ui_char_model" ) );
						ItemParse_asset_model_go( item, modelPath, &animRunLength);

						UI_UpdateCharacterSkin();
						UI_SaberAttachToChar( item );
					}
				}
			} 
		}
		else if (Q_stricmp(name, "character") == 0) 
		{
			UI_UpdateCharacter( qfalse );
		}
		else if (Q_stricmp(name, "characterchanged") == 0) 
		{
			UI_UpdateCharacter( qtrue );
		}
		else if (Q_stricmp(name, "updatecharcvars") == 0
			|| (Q_stricmp(name, "updatecharmodel") == 0) )
		{
			UI_UpdateCharacterCvars();
		}
		else if (Q_stricmp(name, "getcharcvars") == 0) 
		{
			UI_GetCharacterCvars();
		}
		else if (Q_stricmp(name, "char_skin") == 0) 
		{
			UI_UpdateCharacterSkin();
		}
		//[/MOREFORCEOPTIONS]
		//Don't need this stuff anymore with the new menu items.
		/*
		else if (Q_stricmp(name, "setui_dualforcepower") == 0) 
		{
			int forcePowerDisable = trap_Cvar_VariableValue("g_forcePowerDisable");
			int	i, forceBitFlag=0;

			// Turn off all powers but a few
			for (i=0;i<NUM_FORCE_POWERS;i++)
			{
				if ((i != FP_LEVITATION) &&
					(i != FP_PUSH) &&
					(i != FP_PULL) &&
					(i != FP_SABERTHROW) &&
					(i != FP_SABER_DEFENSE) &&
					(i != FP_SABER_OFFENSE))
				{
					forceBitFlag |= (1<<i);
				}
			}


			if (forcePowerDisable==0)
			{
				trap_Cvar_Set("ui_dualforcepower", "0");
			}
			else if (forcePowerDisable==forceBitFlag)
			{
				trap_Cvar_Set("ui_dualforcepower", "2");
			}
			else 
			{
				trap_Cvar_Set("ui_dualforcepower", "1");
			}

		}
		else if (Q_stricmp(name, "dualForcePowers") == 0) 
		{
			int	dualforcePower,i, forcePowerDisable;
			dualforcePower = trap_Cvar_VariableValue("ui_dualforcepower");

			if (dualforcePower==0)	// All force powers
			{
				forcePowerDisable = 0;
			}
			else if (dualforcePower==1)	// Remove All force powers
			{
				// It was set to something, so might as well make sure it got all flags set.
				for (i=0;i<NUM_FORCE_POWERS;i++)
				{
					forcePowerDisable |= (1<<i);
				}
			}
			else if (dualforcePower==2)	// Limited force powers
			{
				forcePowerDisable = 0;						
				
				// Turn off all powers but a few
				for (i=0;i<NUM_FORCE_POWERS;i++)
				{
					if ((i != FP_LEVITATION) &&
						(i != FP_PUSH) &&
						(i != FP_PULL) &&
						(i != FP_SABERTHROW) &&
						(i != FP_SABER_DEFENSE) &&
						(i != FP_SABER_OFFENSE))
					{
						forcePowerDisable |= (1<<i);
					}
				}
			}

			trap_Cvar_Set("g_forcePowerDisable", va("%i",forcePowerDisable));
		}
		else if (Q_stricmp(name, "forcePowersDisable") == 0) 
		{
			int	forcePowerDisable,i;

			forcePowerDisable = trap_Cvar_VariableValue("g_forcePowerDisable");

			// It was set to something, so might as well make sure it got all flags set.
			if (forcePowerDisable)
			{
				for (i=0;i<NUM_FORCE_POWERS;i++)
				{
					forcePowerDisable |= (1<<i);
				}

				trap_Cvar_Set("g_forcePowerDisable", va("%i",forcePowerDisable));
			}

		} 
		*/
		//[/MOREFORCEOPTIONS]

		//[MOREWEAPOPTIONS]
		/*
		else if (Q_stricmp(name, "weaponDisable") == 0) 
		{
			int	weaponDisable,i;
			const char *cvarString;

			if (uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_DUEL ||
				uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_POWERDUEL)
			{
				cvarString = "g_duelWeaponDisable";
			}
			else
			{
				cvarString = "g_weaponDisable";
			}

			weaponDisable = trap_Cvar_VariableValue(cvarString);

			// It was set to something, so might as well make sure it got all flags set.
			if (weaponDisable)
			{
				for (i=0;i<WP_NUM_WEAPONS;i++)
				{
					if (i!=WP_SABER)
					{
						weaponDisable |= (1<<i);
					}
				}

				trap_Cvar_Set(cvarString, va("%i",weaponDisable));
			}
		} 
		*/
		//[/MOREWEAPOPTIONS]
		else if (Q_stricmp(name, "loadBotArmies") == 0)
		{
			UI_LoadBotArmies();
		}
		// Invoked only by the explicit Default button in the two bot roster menus.
		else if (Q_stricmp(name, "resetBotRoster") == 0)
		{
			int slot;
			UI_ResetBotArmies();
			for (slot = 1; slot <= PLAYERS_PER_TEAM; ++slot) {
				trap_Cvar_Set(va("ui_blueteam%d", slot), "1");
				trap_Cvar_Set(va("ui_redteam%d", slot), "1");
			}
		}
		// Legacy create-menu hook. Siege settings must never rewrite the saved
		// roster; StartServer suppresses preselected bots in Siege without clearing it.
		else if (Q_stricmp(name, "setSiegeNoBots") == 0)
		{
			if (ui_netGameType.integer >= 0 && ui_netGameType.integer < uiInfo.numGameTypes &&
				uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_SIEGE)
				trap_Cvar_Set("bot_minplayers", "0");
		}
		else if (Q_stricmp(name, "clearmouseover") == 0) 
		{
			itemDef_t *item;
			menuDef_t *menu = Menu_GetFocused();

			if (menu) 
			{
				int count,j;
				const char *itemName;
				String_Parse(args, &itemName);

				count = Menu_ItemsMatchingGroup(menu, itemName);

				for (j = 0; j < count; j++) 
				{
					item = Menu_GetMatchingItemByNumber( menu, j, itemName);
					if (item != NULL) 
					{
							item->window.flags &= ~WINDOW_MOUSEOVER;
					}
				}
			}

		}
        else if (Q_stricmp(name, "updateSpecialCharacter") == 0)
        {
            UpdateForceUsed();
        }
		else if (Q_stricmp(name, "updateForceStatus") == 0)
		{
			UpdateForceStatus();
		}
		else if (Q_stricmp(name, "update") == 0) 
		{
			if (String_Parse(args, &name2)) 
			{
				UI_Update(name2);
			}
		}
		else if (Q_stricmp(name, "setBotButtons") == 0)
		{
			UpdateBotButtons();
		}
		else if (Q_stricmp(name, "setBotRosterPage") == 0)
		{
			if (String_Parse(args, &name2))
			{
				UI_SetBotRosterPage(atoi(name2));
			}
		}
		else if (Q_stricmp(name, "getsabercvars") == 0) 
		{
			UI_GetSaberCvars();
		}
		else if (Q_stricmp(name, "setsaberboxesandhilts") == 0) 
		{
			UI_SetSaberBoxesandHilts();
		}
		else if (Q_stricmp(name, "saber_type") == 0) 
		{
			UI_UpdateSaberType();
		}
		else if (Q_stricmp(name, "saber_hilt") == 0) 
		{
			UI_UpdateSaberHilt( qfalse );
		}
		else if (Q_stricmp(name, "saber_color") == 0) 
		{
			UI_UpdateSaberColor( qfalse );
		}
		else if (Q_stricmp(name, "setscreensaberhilt") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "hiltbut");
				if (item)
				{
					//[DynamicMemory_Sabers]
					if (UI_GetSaberHiltInfo(qfalse, item->cursorPos))
					//if (saberSingleHiltInfo[item->cursorPos])
					{
						trap_Cvar_Set( "ui_saber", UI_GetSaberHiltInfo(qfalse, item->cursorPos));
						//trap_Cvar_Set( "ui_saber", saberSingleHiltInfo[item->cursorPos] );
					}
					//[/DynamicMemory_Sabers]
				}
			}
		}
		else if (Q_stricmp(name, "setscreensaberhilt1") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "hiltbut1");
				if (item)
				{
					//[DynamicMemory_Sabers]
					if (UI_GetSaberHiltInfo(qfalse, item->cursorPos))
					//if (saberSingleHiltInfo[item->cursorPos])
					{
						trap_Cvar_Set( "ui_saber", UI_GetSaberHiltInfo(qfalse, item->cursorPos));
						//trap_Cvar_Set( "ui_saber", saberSingleHiltInfo[item->cursorPos] );
					}
					//[/DynamicMemory_Sabers]
				}
			}
		}
		else if (Q_stricmp(name, "setscreensaberhilt2") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "hiltbut2");
				if (item)
				{
					//[DynamicMemory_Sabers]
					if (UI_GetSaberHiltInfo(qfalse, item->cursorPos))
					//if (saberSingleHiltInfo[item->cursorPos])
					{
						trap_Cvar_Set( "ui_saber2", UI_GetSaberHiltInfo(qfalse, item->cursorPos));
						//trap_Cvar_Set( "ui_saber2", saberSingleHiltInfo[item->cursorPos] );
					}
					//[/DynamicMemory_Sabers]
				}
			}
		}
		else if (Q_stricmp(name, "setscreensaberstaff") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "hiltbut_staves");
				if (item)
				{
					//[DynamicMemory_Sabers]
					if (UI_GetSaberHiltInfo(qtrue, item->cursorPos))
					//there was a bug here, we were checking for a single hilt, but we ment to check for staff
					//if (saberSingleHiltInfo[item->cursorPos])
					{
						trap_Cvar_Set( "ui_saber", UI_GetSaberHiltInfo(qtrue, item->cursorPos));
						//trap_Cvar_Set( "ui_saber", saberStaffHiltInfo[item->cursorPos] );
					}
					//[/DynamicMemory_Sabers]
				}
			}
		}
		else if (Q_stricmp(name, "saber2_hilt") == 0) 
		{
			UI_UpdateSaberHilt( qtrue );
		}
		else if (Q_stricmp(name, "saber2_color") == 0) 
		{
			UI_UpdateSaberColor( qtrue );
		}
		else if (Q_stricmp(name, "updatesabercvars") == 0) 
		{
			UI_UpdateSaberCvars();
		}
		else if (Q_stricmp(name, "updatesiegeobjgraphics") == 0) 
		{
			int team = (int)trap_Cvar_VariableValue("ui_team");
			trap_Cvar_Set("ui_holdteam", va("%d", team));

			UI_UpdateSiegeObjectiveGraphics();
		}
		else if (Q_stricmp(name, "setsiegeobjbuttons") == 0) 
		{
			const char *itemArg;
			const char *cvarLitArg;
			const char *cvarNormalArg;
			char	string[512];
			char	string2[512];
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				// Set the new item to the background 
				if (String_Parse(args, &itemArg))
				{

					// Set the old button to it's original background
					//[SIEGECVARFIX]
					siege_Cvar_VariableStringBuffer( "currentObjMapIconItem", string, sizeof(string) );
					//trap_Cvar_VariableStringBuffer( "currentObjMapIconItem", string, sizeof(string) );
					//[/SIEGECVARFIX]
					item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, string);
					if (item)
					{
							// A cvar holding the name of a cvar - how crazy is that?
							//[SIEGECVARFIX]
							siege_Cvar_VariableStringBuffer( "currentObjMapIconBackground", string, sizeof(string) );
							siege_Cvar_VariableStringBuffer( string, string2, sizeof(string2) );
							//trap_Cvar_VariableStringBuffer( "currentObjMapIconBackground", string, sizeof(string) );
							//trap_Cvar_VariableStringBuffer( string, string2, sizeof(string2) );
							//[/SIEGECVARFIX]
							Menu_SetItemBackground(menu, item->window.name, string2);

							// Re-enable this button
							Menu_ItemDisable(menu,(char *) item->window.name, qfalse);
					}

					// Set the new item to the given background
					item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, itemArg);
					if (item)
					{	// store item name
						//[SIEGECVARFIX]
						siege_Cvar_Set("currentObjMapIconItem",	item->window.name);
						//trap_Cvar_Set("currentObjMapIconItem",	 item->window.name);
						//[/SIEGECVARFIX]
						if (String_Parse(args, &cvarNormalArg))
						{	// Store normal background
							//[SIEGECVARFIX]
							siege_Cvar_Set("currentObjMapIconBackground", (char *)cvarNormalArg);
							//trap_Cvar_Set("currentObjMapIconBackground", cvarNormalArg);
							//[/SIEGECVARFIX]
							// Get higlight background
							if (String_Parse(args, &cvarLitArg))
							{	// set hightlight background
								//[SIEGECVARFIX]
								siege_Cvar_VariableStringBuffer( (char *)cvarLitArg, string, sizeof(string) );
								//trap_Cvar_VariableStringBuffer( cvarLitArg, string, sizeof(string) );
								//[/SIEGECVARFIX]
								Menu_SetItemBackground(menu, item->window.name, string);
								// Disable button
								Menu_ItemDisable(menu,(char *) item->window.name, qtrue);
							}
						}
					}
				}
			}


		}
		else if (Q_stricmp(name, "updatesiegeclasscnt") == 0) 
		{
			const char *teamArg;

			if (String_Parse(args, &teamArg))
			{
					UI_SiegeClassCnt(atoi(teamArg));
			}
		}
		else if (Q_stricmp(name, "updatesiegecvars") == 0) 
		{
			int team,baseClass; 
	
			team = (int)trap_Cvar_VariableValue("ui_holdteam");
			//[SIEGECVARFIX]
			baseClass = (int)siege_Cvar_VariableValue("ui_siege_class");
			//baseClass = (int)trap_Cvar_VariableValue("ui_siege_class");
			//[/SIEGECVARFIX]

			UI_UpdateCvarsForClass(team, baseClass, 0);

		}
		// Save current team and class
		else if (Q_stricmp(name, "setteamclassicons") == 0)
		{
			int team = (int)trap_Cvar_VariableValue("ui_holdteam");
			char	classString[512];

			//[SIEGECVARFIX]
			siege_Cvar_VariableStringBuffer( "ui_mySiegeClass", classString, sizeof(classString) );

			siege_Cvar_Set("ui_startsiegeteam", va("%d", team));
		 	siege_Cvar_Set( "ui_startsiegeclass", classString);	
			//trap_Cvar_VariableStringBuffer( "ui_mySiegeClass", classString, sizeof(classString) );

			//trap_Cvar_Set("ui_startsiegeteam", va("%d", team));
		 	//trap_Cvar_Set( "ui_startsiegeclass", classString);
			//[/SIEGECVARFIX]

			// If player is already on a team, set up icons to show it.
			UI_FindCurrentSiegeTeamClass();

		}
		else if (Q_stricmp(name, "updatesiegeweapondesc") == 0)
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_weapons_feed");
				if (item)
				{
					char	info[MAX_INFO_VALUE];
					//[SIEGECVARFIX]
					siege_Cvar_VariableStringBuffer( va("ui_class_weapondesc%i", item->cursorPos), info, sizeof(info) );
					//trap_Cvar_VariableStringBuffer( va("ui_class_weapondesc%i", item->cursorPos), info, sizeof(info) );
					//[/SIEGECVARFIX]
					trap_Cvar_Set( "ui_itemforceinvdesc", info );
				}
			}
		}
		else if (Q_stricmp(name, "updatesiegeinventorydesc") == 0)
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_inventory_feed");
				if (item)
				{
					char info[MAX_INFO_VALUE];
					//[SIEGECVARFIX]
					siege_Cvar_VariableStringBuffer( va("ui_class_itemdesc%i", item->cursorPos), info, sizeof(info) );
					//trap_Cvar_VariableStringBuffer( va("ui_class_itemdesc%i", item->cursorPos), info, sizeof(info) );
					//[/SIEGECVARFIX]
					trap_Cvar_Set( "ui_itemforceinvdesc", info );
				}
			}
		}
		else if (Q_stricmp(name, "updatesiegeforcedesc") == 0)
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_force_feed");
				if (item)
				{
					int i;
					char info[MAX_STRING_CHARS];

					//[SIEGECVARFIX]
					siege_Cvar_VariableStringBuffer( va("ui_class_power%i", item->cursorPos), info, sizeof(info) );
					//trap_Cvar_VariableStringBuffer( va("ui_class_power%i", item->cursorPos), info, sizeof(info) );
					//[SIEGECVARFIX]

					//count them up
					for (i=0;i< NUM_FORCE_POWERS;i++)
					{
						if (!strcmp(HolocronIcons[i],info))
						{
							trap_Cvar_Set( "ui_itemforceinvdesc", forcepowerDesc[i] );
						}
					}
				}
			}
		}
		else if (Q_stricmp(name, "resetitemdescription") == 0)
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{

				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "itemdescription");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						listPtr->startPos = 0;
						listPtr->cursorPos = 0;
					}
					item->cursorPos = 0;
				}
			}
		}
		else if (Q_stricmp(name, "resetsiegelistboxes") == 0)
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "description");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						listPtr->startPos = 0;
					}
					item->cursorPos = 0;
				}
			}

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_weapons_feed");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						listPtr->startPos = 0;
					}
					item->cursorPos = 0;
				}

				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_inventory_feed");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						listPtr->startPos = 0;
					}
					item->cursorPos = 0;
				}

				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_force_feed");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						listPtr->startPos = 0;
					}
					item->cursorPos = 0;
				}	
			}
		}
		else if (Q_stricmp(name, "updatesiegestatusicons") == 0) 
		{
			UI_UpdateSiegeStatusIcons();
		}
		else if (Q_stricmp(name, "setcurrentNetMap") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;

			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "maplist");
				if (item)
				{
					listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
					if (listPtr)
					{
						trap_Cvar_Set("ui_currentNetMap", va("%d",listPtr->cursorPos));
					}
				}
			}
		}
		else if (Q_stricmp(name, "resetmaplist") == 0) 
		{
			menuDef_t *menu;
			itemDef_t *item;
		
			menu = Menu_GetFocused();	// Get current menu
			if (menu)
			{
				item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "maplist");
				if (item)
				{
					uiInfo.uiDC.feederSelection(item->special, item->cursorPos, item);
				}
			}
		}
		else if (Q_stricmp(name, "getmousepitch") == 0)
		{
			trap_Cvar_Set("ui_mousePitch", (trap_Cvar_VariableValue("m_pitch") >= 0) ? "0" : "1");
		}
		else if (Q_stricmp(name, "clampmaxplayers") == 0)
		{
			UI_ClampMaxPlayers();
		}
		//[CoOp]
		else if (Q_stricmp(name, "loadmissionselectmenu") == 0)
		{//used by menus to load up the approprate menus for the mission selection menus
			//for now, I'm just going to buckshot load stuff at this point.
			//UI_LoadSingleMenuFile("ui/ingameforcestatus.menu");
			//UI_LoadSingleMenuFile("ui/ingameMissionSelect1.menu");
			//UI_LoadSingleMenuFile("ui/ingameMissionSelect2.menu");
			//UI_LoadSingleMenuFile("ui/ingameMissionSelect3.menu");
		}
		//[/CoOp]
		else 
		{
			Com_Printf("unknown UI script %s\n", name);
		}
	}
}

static void UI_GetTeamColor(vec4_t *color) {
}

int BG_SiegeCountBaseClass(const int team, const short classIndex);

static void UI_SiegeClassCnt( const int team )
{
	UI_SetSiegeTeams();

	//[SIEGECVARFIX]
	siege_Cvar_Set("ui_infantry_cnt", va("%d", BG_SiegeCountBaseClass(team,0)));
	siege_Cvar_Set("ui_vanguard_cnt", va("%d", BG_SiegeCountBaseClass(team,1)));
	siege_Cvar_Set("ui_support_cnt", va("%d", BG_SiegeCountBaseClass(team,2)));
	siege_Cvar_Set("ui_jedi_cnt", va("%d", BG_SiegeCountBaseClass(team,3)));
	siege_Cvar_Set("ui_demo_cnt", va("%d", BG_SiegeCountBaseClass(team,4)));
	siege_Cvar_Set("ui_heavy_cnt", va("%d", BG_SiegeCountBaseClass(team,5)));
	/*trap_Cvar_Set("ui_infantry_cnt", va("%d", BG_SiegeCountBaseClass(team,0)));
	trap_Cvar_Set("ui_vanguard_cnt", va("%d", BG_SiegeCountBaseClass(team,1)));
	trap_Cvar_Set("ui_support_cnt", va("%d", BG_SiegeCountBaseClass(team,2)));
	trap_Cvar_Set("ui_jedi_cnt", va("%d", BG_SiegeCountBaseClass(team,3)));
	trap_Cvar_Set("ui_demo_cnt", va("%d", BG_SiegeCountBaseClass(team,4)));
	trap_Cvar_Set("ui_heavy_cnt", va("%d", BG_SiegeCountBaseClass(team,5)));*/
	//[/SIEGECVARFIX]

}

void UI_ClampMaxPlayers(void)
{
	char	buf[32];
	// min checks
	//
	if( uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_DUEL ) //DUEL
	{
		if( trap_Cvar_VariableValue("sv_maxclients") < 2 )
		{
			trap_Cvar_Set("sv_maxclients", "2");
		}
	}
	else if( uiInfo.gameTypes[ui_netGameType.integer].gtEnum == GT_POWERDUEL ) // POWER DUEL
	{
		if( trap_Cvar_VariableValue("sv_maxclients") < 3 )
		{
			trap_Cvar_Set("sv_maxclients", "3");
		}
	}

	
	// max check for all game types
	if( trap_Cvar_VariableValue("sv_maxclients") > MAX_CLIENTS )
	{
		Com_sprintf(buf, sizeof(buf), "%d", MAX_CLIENTS);
		trap_Cvar_Set("sv_maxclients", buf);
	}

}

void	UI_UpdateSiegeStatusIcons(void)
{
    menuDef_t *menu = Menu_GetFocused();
	int i;

	menu = Menu_GetFocused();	// Get current menu

	if (!menu)
	{
		return;
	}

	for (i=0;i<7;i++)
	{

		Menu_SetItemBackground(menu,va("wpnicon0%d",i), va("*ui_class_weapon%d",i));
	}

	for (i=0;i<7;i++)
	{
		Menu_SetItemBackground(menu,va("itemicon0%d",i), va("*ui_class_item%d",i));
	}

	for (i=0;i<10;i++)
	{
		Menu_SetItemBackground(menu,va("forceicon0%d",i), va("*ui_class_power%d",i));
	}

	for (i=10;i<15;i++)
	{
		Menu_SetItemBackground(menu,va("forceicon%d",i), va("*ui_class_power%d",i));
	}

}

/*
==================
UI_MapCountByGameType
==================
*/
static int UI_MapCountByGameType(qboolean singlePlayer) {
    int i, c = 0, game = GT_SINGLEPLAYER;

    /* New Game has a fixed gametype. It does not borrow a Cooperative selector
     * index, and still works when the multiplayer list is empty or reordered. */
    if (!singlePlayer) {
        const int selected = ui_netGameType.integer;
        if (selected < 0 || selected >= uiInfo.numGameTypes) {
            for (i = 0; i < uiInfo.mapCount; ++i)
                uiInfo.mapList[i].active = qfalse;
            return 0;
        }
        game = uiInfo.gameTypes[selected].gtEnum;
        if (game < 0 || game >= GT_MAX_GAME_TYPE) {
            for (i = 0; i < uiInfo.mapCount; ++i)
                uiInfo.mapList[i].active = qfalse;
            return 0;
        }
        /* Preserve the existing Capture the Ysalamiri / CTF map rule. */
        if (game == GT_CTY)
            game = GT_CTF;
    }

    for (i = 0; i < uiInfo.mapCount; ++i) {
        uiInfo.mapList[i].active = (uiInfo.mapList[i].typeBits & (1 << game)) != 0;
        if (uiInfo.mapList[i].active)
            ++c;
    }
    return c;
}

qboolean UI_hasSkinForBase(const char *base, const char *team) {
	char	test[1024];
	fileHandle_t	f;
	
	Com_sprintf( test, sizeof( test ), "models/players/%s/%s/lower_default.skin", base, team );
	trap_FS_FOpenFile(test, &f, FS_READ);
	if (f != 0) {
		trap_FS_FCloseFile(f);
		return qtrue;
	}
	Com_sprintf( test, sizeof( test ), "models/players/characters/%s/%s/lower_default.skin", base, team );
	trap_FS_FOpenFile(test, &f, FS_READ);
	if (f != 0) {
		trap_FS_FCloseFile(f);
		return qtrue;
	}
	return qfalse;
}

/*
==================
UI_HeadCountByColor
==================
*/
static int UI_HeadCountByColor() {
	int i, c;

	UI_EnsureValidSkinFaction();
	c = 0;

	for (i = 0; i < uiInfo.q3HeadCount; i++)
	{
		if (UI_Q3HeadMatchesSkinFaction(i, uiSkinFaction))
		{
			c++;
		}
	}

	return c;
}

/*
==================
UI_InsertServerIntoDisplayList
==================
*/
static void UI_InsertServerIntoDisplayList(int num, int position) {
	int i;

	if (position < 0 || position > uiInfo.serverStatus.numDisplayServers ) {
		return;
	}
	//
	uiInfo.serverStatus.numDisplayServers++;
	for (i = uiInfo.serverStatus.numDisplayServers; i > position; i--) {
		uiInfo.serverStatus.displayServers[i] = uiInfo.serverStatus.displayServers[i-1];
	}
	uiInfo.serverStatus.displayServers[position] = num;
}

/*
==================
UI_RemoveServerFromDisplayList
==================
*/
static void UI_RemoveServerFromDisplayList(int num) {
	int i, j;

	for (i = 0; i < uiInfo.serverStatus.numDisplayServers; i++) {
		if (uiInfo.serverStatus.displayServers[i] == num) {
			uiInfo.serverStatus.numDisplayServers--;
			for (j = i; j < uiInfo.serverStatus.numDisplayServers; j++) {
				uiInfo.serverStatus.displayServers[j] = uiInfo.serverStatus.displayServers[j+1];
			}
			return;
		}
	}
}

/*
==================
UI_BinaryServerInsertion
==================
*/
static void UI_BinaryServerInsertion(int num) {
	int mid, offset, res, len;

	// use binary search to insert server
	len = uiInfo.serverStatus.numDisplayServers;
	mid = len;
	offset = 0;
	res = 0;
	while(mid > 0) {
		mid = len >> 1;
		//
		res = trap_LAN_CompareServers( ui_netSource.integer, uiInfo.serverStatus.sortKey,
					uiInfo.serverStatus.sortDir, num, uiInfo.serverStatus.displayServers[offset+mid]);
		// if equal
		if (res == 0) {
			UI_InsertServerIntoDisplayList(num, offset+mid);
			return;
		}
		// if larger
		else if (res == 1) {
			offset += mid;
			len -= mid;
		}
		// if smaller
		else {
			len -= mid;
		}
	}
	if (res == 1) {
		offset++;
	}
	UI_InsertServerIntoDisplayList(num, offset);
}

/*
==================
UI_BuildServerDisplayList
==================
*/
static void UI_BuildServerDisplayList(qboolean force) {
	int i, count, clients, maxClients, ping, game, len/*, visible*/;
	char info[MAX_STRING_CHARS];
//	qboolean startRefresh = qtrue; TTimo: unused
	static int numinvisible;

	if (!(force || uiInfo.uiDC.realTime > uiInfo.serverStatus.nextDisplayRefresh)) {
		return;
	}
	// if we shouldn't reset
	if ( force == 2 ) {
		force = 0;
	}

	// do motd updates here too
	trap_Cvar_VariableStringBuffer( "cl_motdString", uiInfo.serverStatus.motd, sizeof(uiInfo.serverStatus.motd) );
	len = strlen(uiInfo.serverStatus.motd);
	if (len == 0) {
		Q_strncpyz( uiInfo.serverStatus.motd, OBP_LocalText("OBP_RUNTIME_WELCOME_TO_JEDI_ACADEMY_MP_B32448AD52", "Welcome to Jedi Academy MP!"), sizeof( uiInfo.serverStatus.motd ) );
		len = strlen(uiInfo.serverStatus.motd);
	} 
	if (len != uiInfo.serverStatus.motdLen) {
		uiInfo.serverStatus.motdLen = len;
		uiInfo.serverStatus.motdWidth = -1;
	} 

	if (force) {
		numinvisible = 0;
		// clear number of displayed servers
		uiInfo.serverStatus.numDisplayServers = 0;
		uiInfo.serverStatus.numPlayersOnServers = 0;
		// set list box index to zero
		Menu_SetFeederSelection(NULL, FEEDER_SERVERS, 0, NULL);
		// mark all servers as visible so we store ping updates for them
		trap_LAN_MarkServerVisible(ui_netSource.integer, -1, qtrue);
	}

	// get the server count (comes from the master)
	count = trap_LAN_GetServerCount(ui_netSource.integer);
	if (count == -1 || (ui_netSource.integer == AS_LOCAL && count == 0) ) {
		// still waiting on a response from the master
		uiInfo.serverStatus.numDisplayServers = 0;
		uiInfo.serverStatus.numPlayersOnServers = 0;
		uiInfo.serverStatus.nextDisplayRefresh = uiInfo.uiDC.realTime + 500;
		return;
	}

//	visible = qfalse;
	for (i = 0; i < count; i++) {
		// if we already got info for this server
		if (!trap_LAN_ServerIsVisible(ui_netSource.integer, i)) {
			continue;
		}
//		visible = qtrue;
		// get the ping for this server
		ping = trap_LAN_GetServerPing(ui_netSource.integer, i);
		if (ping > 0 || ui_netSource.integer == AS_FAVORITES) {

			trap_LAN_GetServerInfo(ui_netSource.integer, i, info, MAX_STRING_CHARS);
			game = GT_MAX_GAME_TYPE;
			UI_ParseGameTypeEnum(Info_ValueForKey(info, "gametype"), &game);
			if (game == GT_SINGLEPLAYER) {
				/* Never list a singleplayer session, even under the All filter. */
				trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
				UI_RemoveServerFromDisplayList(i);
				continue;
			}

			clients = atoi(Info_ValueForKey(info, "clients"));
			uiInfo.serverStatus.numPlayersOnServers += clients;

			if (ui_browserShowEmpty.integer == 0) {
				if (clients == 0) {
					trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
					continue;
				}
			}

			if (ui_browserShowFull.integer == 0) {
				maxClients = atoi(Info_ValueForKey(info, "sv_maxclients"));
				if (clients == maxClients) {
					trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
					continue;
				}
			}

			if (uiInfo.joinGameTypes[ui_joinGameType.integer].gtEnum != -1) {
				if (game != uiInfo.joinGameTypes[ui_joinGameType.integer].gtEnum) {
					trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
					continue;
				}
			}
			
			//[SERVERFILTERS]
			// Filter 0 is "All".  Only compare fs_game when a specific mod filter is selected.
			if (ui_serverFilterType.integer > 0) {
				if (Q_stricmp(Info_ValueForKey(info, "game"), serverFilters[ui_serverFilterType.integer].basedir) != 0) {
					trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
					continue;
				}
			}
			//[/SERVERFILTERS]

			// make sure we never add a favorite server twice
			if (ui_netSource.integer == AS_FAVORITES) {
				UI_RemoveServerFromDisplayList(i);
			}
			// insert the server into the list
			UI_BinaryServerInsertion(i);
			// done with this server
			if (ping > 0) {
				trap_LAN_MarkServerVisible(ui_netSource.integer, i, qfalse);
				numinvisible++;
			}
		}
	}

	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime;

	// if there were no servers visible for ping updates
//	if (!visible) {
//		UI_StopServerRefresh();
//		uiInfo.serverStatus.nextDisplayRefresh = 0;
//	}
}

typedef struct
{
	char *name, *altName;
} serverStatusCvar_t;

serverStatusCvar_t serverStatusCvars[] = {
	{"sv_hostname", "Name"},
	{"Address", ""},
	{"gamename", "Game name"},
	{"g_gametype", "Game type"},
	{"mapname", "Map"},
	{"version", ""},
	{"protocol", ""},
	{"timelimit", ""},
	{"fraglimit", ""},
	{NULL, NULL}
};

/*
==================
UI_SortServerStatusInfo
==================
*/
static void UI_SortServerStatusInfo( serverStatusInfo_t *info ) {
	int i, j, index;
	char *tmp1, *tmp2;

	// FIXME: if "gamename" == "base" or "missionpack" then
	// replace the gametype number by FFA, CTF etc.
	//
	index = 0;
	for (i = 0; serverStatusCvars[i].name; i++) {
		for (j = 0; j < info->numLines; j++) {
			if ( !info->lines[j][1] || info->lines[j][1][0] ) {
				continue;
			}
			if ( !Q_stricmp(serverStatusCvars[i].name, info->lines[j][0]) ) {
				// swap lines
				tmp1 = info->lines[index][0];
				tmp2 = info->lines[index][3];
				info->lines[index][0] = info->lines[j][0];
				info->lines[index][3] = info->lines[j][3];
				info->lines[j][0] = tmp1;
				info->lines[j][3] = tmp2;
				//
				if ( strlen(serverStatusCvars[i].altName) ) {
					info->lines[index][0] = serverStatusCvars[i].altName;
				}
				index++;
			}
		}
	}
}


/*
==================
UI_CheckPassword
==================
*/
static qboolean UI_CheckPassword( void )
{
	static char info[MAX_STRING_CHARS];
	
	int index = uiInfo.serverStatus.currentServer;
	if( (index < 0) || (index >= uiInfo.serverStatus.numDisplayServers) )
	{	// warning?
		return qfalse;
	}
	
	trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[index], info, MAX_STRING_CHARS);

	if ( atoi(Info_ValueForKey(info, "needpass")) )
	{

		Menus_OpenByName("password_request");
		return qfalse;
		
	}

	// This isn't going to make it (too late in dev), like James said I should check to see when we receive
	// a packet *if* we do indeed get a 0 ping just make it 1 so then a 0 ping is guaranteed to be bad
	/*
	// also check ping!
    ping = atoi(Info_ValueForKey(info, "ping"));
	// NOTE : PING -- it's very questionable as to whether a ping of < 0 or <= 0 indicates a bad server
	// what I do know, is that getting "ping" from the ServerInfo on a bad server returns 0.
	// So I'm left with no choice but to not allow you to enter a server with a ping of 0
	if( ping <= 0 )
	{
		Menus_OpenByName("bad_server");
		return qfalse;
	}
	*/


	return qtrue;
	

}

/*
==================
UI_JoinServer
==================
*/
static void UI_JoinServer( void )
{
	char buff[1024];

	trap_Cvar_Set("cg_thirdPerson", "0");
	trap_Cvar_Set("cg_cameraOrbit", "0");
	trap_Cvar_Set("ui_singlePlayerActive", "0");
	if (uiInfo.serverStatus.currentServer >= 0 && uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers)
	{
		trap_LAN_GetServerAddressString(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, 1024);
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "connect %s\n", buff ) );
	}
}



/*
==================
UI_CheckServerName
==================
*/
static void UI_CheckServerName( void )
{
	qboolean	changed = qfalse;
	
	char hostname[MAX_INFO_STRING];
	char *c = hostname;
			
	trap_Cvar_VariableStringBuffer( "sv_hostname", hostname, MAX_INFO_STRING );
	
	while( *c )
	{
		if ( (*c == '\\') || (*c == ';') || (*c == '"'))
		{
			*c = '.';
			changed = qtrue;
		}
		c++;
	}
	if( changed )
	{
		trap_Cvar_Set("sv_hostname", hostname );
	}
	
}


/*
==================
UI_GetServerStatusInfo
==================
*/
static int UI_GetServerStatusInfo( const char *serverAddress, serverStatusInfo_t *info ) {
	char *p, *score, *ping, *name;
	int i;

	if (!info) {
		trap_LAN_ServerStatus( serverAddress, NULL, 0);
		return qfalse;
	}
	memset(info, 0, sizeof(*info));
	if ( trap_LAN_ServerStatus( serverAddress, info->text, sizeof(info->text)) ) {
		Q_strncpyz(info->address, serverAddress, sizeof(info->address));
		p = info->text;
		info->numLines = 0;
		info->lines[info->numLines][0] = "Address";
		info->lines[info->numLines][1] = "";
		info->lines[info->numLines][2] = "";
		info->lines[info->numLines][3] = info->address;
		info->numLines++;
		// get the cvars
		while (p && *p) {
			p = strchr(p, '\\');
			if (!p) break;
			*p++ = '\0';
			if (*p == '\\')
				break;
			info->lines[info->numLines][0] = p;
			info->lines[info->numLines][1] = "";
			info->lines[info->numLines][2] = "";
			p = strchr(p, '\\');
			if (!p) break;
			*p++ = '\0';
			info->lines[info->numLines][3] = p;

			info->numLines++;
			if (info->numLines >= MAX_SERVERSTATUS_LINES)
				break;
		}
		// get the player list
		if (info->numLines < MAX_SERVERSTATUS_LINES-3) {
			// empty line
			info->lines[info->numLines][0] = "";
			info->lines[info->numLines][1] = "";
			info->lines[info->numLines][2] = "";
			info->lines[info->numLines][3] = "";
			info->numLines++;
			// header
			info->lines[info->numLines][0] = "num";
			info->lines[info->numLines][1] = "score";
			info->lines[info->numLines][2] = "ping";
			info->lines[info->numLines][3] = "name";
			info->numLines++;
			// parse players
			i = 0;
			while (p && *p && i < MAX_CLIENTS) {
				if (*p == '\\')
					*p++ = '\0';
				if (!p)
					break;
				score = p;
				p = strchr(p, ' ');
				if (!p)
					break;
				*p++ = '\0';
				ping = p;
				p = strchr(p, ' ');
				if (!p)
					break;
				*p++ = '\0';
				name = p;
				Com_sprintf(info->pings[i], sizeof(info->pings[i]), "%d", i);
				info->lines[info->numLines][0] = info->pings[i];
				info->lines[info->numLines][1] = score;
				info->lines[info->numLines][2] = ping;
				info->lines[info->numLines][3] = name;
				info->numLines++;
				if (info->numLines >= MAX_SERVERSTATUS_LINES)
					break;
				p = strchr(p, '\\');
				if (!p)
					break;
				*p++ = '\0';
				//
				i++;
			}
		}
		UI_SortServerStatusInfo( info );
		return qtrue;
	}
	return qfalse;
}

/*
==================
stristr
==================
*/
static char *stristr(char *str, char *charset) {
	int i;

	while(*str) {
		for (i = 0; charset[i] && str[i]; i++) {
			if (toupper(charset[i]) != toupper(str[i])) break;
		}
		if (!charset[i]) return str;
		str++;
	}
	return NULL;
}

/*
==================
UI_BuildFindPlayerList
==================
*/
static void UI_BuildFindPlayerList(qboolean force) {
	static int numFound, numTimeOuts;
	int i, j, resend;
	serverStatusInfo_t info;
	char name[MAX_NAME_LENGTH+2];
	char infoString[MAX_STRING_CHARS];

	if (!force) {
		if (!uiInfo.nextFindPlayerRefresh || uiInfo.nextFindPlayerRefresh > uiInfo.uiDC.realTime) {
			return;
		}
	}
	else {
		memset(&uiInfo.pendingServerStatus, 0, sizeof(uiInfo.pendingServerStatus));
		uiInfo.numFoundPlayerServers = 0;
		uiInfo.currentFoundPlayerServer = 0;
		trap_Cvar_VariableStringBuffer( "ui_findPlayer", uiInfo.findPlayerName, sizeof(uiInfo.findPlayerName));
		Q_CleanStr(uiInfo.findPlayerName);
		// should have a string of some length
		if (!strlen(uiInfo.findPlayerName)) {
			uiInfo.nextFindPlayerRefresh = 0;
			return;
		}
		// set resend time
		resend = ui_serverStatusTimeOut.integer / 2 - 10;
		if (resend < 50) {
			resend = 50;
		}
		trap_Cvar_Set("cl_serverStatusResendTime", va("%d", resend));
		// reset all server status requests
		trap_LAN_ServerStatus( NULL, NULL, 0);
		//
		uiInfo.numFoundPlayerServers = 1;

		trap_SP_GetStringTextString("MENUS_SEARCHING", holdSPString, sizeof(holdSPString));
				trap_Cvar_Set( "ui_playerServersFound", va(	holdSPString,uiInfo.pendingServerStatus.num, numFound));
	//	Com_sprintf(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1],
	//					sizeof(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1]),
	//						"searching %d...", uiInfo.pendingServerStatus.num);
		numFound = 0;
		numTimeOuts++;
	}
	for (i = 0; i < MAX_SERVERSTATUSREQUESTS; i++) {
		// if this pending server is valid
		if (uiInfo.pendingServerStatus.server[i].valid) {
			// try to get the server status for this server
			if (UI_GetServerStatusInfo( uiInfo.pendingServerStatus.server[i].adrstr, &info ) ) {
				//
				numFound++;
				// parse through the server status lines
				for (j = 0; j < info.numLines; j++) {
					// should have ping info
					if ( !info.lines[j][2] || !info.lines[j][2][0] ) {
						continue;
					}
					// clean string first
					Q_strncpyz(name, info.lines[j][3], sizeof(name));
					Q_CleanStr(name);
					// if the player name is a substring
					if (stristr(name, uiInfo.findPlayerName)) {
						// add to found server list if we have space (always leave space for a line with the number found)
						if (uiInfo.numFoundPlayerServers < MAX_FOUNDPLAYER_SERVERS-1) {
							//
							Q_strncpyz(uiInfo.foundPlayerServerAddresses[uiInfo.numFoundPlayerServers-1],
										uiInfo.pendingServerStatus.server[i].adrstr,
											sizeof(uiInfo.foundPlayerServerAddresses[0]));
							Q_strncpyz(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1],
										uiInfo.pendingServerStatus.server[i].name,
											sizeof(uiInfo.foundPlayerServerNames[0]));
							uiInfo.numFoundPlayerServers++;
						}
						else {
							// can't add any more so we're done
							uiInfo.pendingServerStatus.num = uiInfo.serverStatus.numDisplayServers;
						}
					}
				}

				trap_SP_GetStringTextString("MENUS_SEARCHING", holdSPString, sizeof(holdSPString));
				trap_Cvar_Set( "ui_playerServersFound", va(	holdSPString,uiInfo.pendingServerStatus.num, numFound));
			//	Com_sprintf(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1],
			//					sizeof(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1]),
			//						"searching %d/%d...", uiInfo.pendingServerStatus.num, numFound);
				// retrieved the server status so reuse this spot
				uiInfo.pendingServerStatus.server[i].valid = qfalse;
			}
		}
		// if empty pending slot or timed out
		if (!uiInfo.pendingServerStatus.server[i].valid ||
			uiInfo.pendingServerStatus.server[i].startTime < uiInfo.uiDC.realTime - ui_serverStatusTimeOut.integer) {
			if (uiInfo.pendingServerStatus.server[i].valid) {
				numTimeOuts++;
			}
			// reset server status request for this address
			UI_GetServerStatusInfo( uiInfo.pendingServerStatus.server[i].adrstr, NULL );
			// reuse pending slot
			uiInfo.pendingServerStatus.server[i].valid = qfalse;
			// if we didn't try to get the status of all servers in the main browser yet
			if (uiInfo.pendingServerStatus.num < uiInfo.serverStatus.numDisplayServers) {
				uiInfo.pendingServerStatus.server[i].startTime = uiInfo.uiDC.realTime;
				trap_LAN_GetServerAddressString(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.pendingServerStatus.num],
							uiInfo.pendingServerStatus.server[i].adrstr, sizeof(uiInfo.pendingServerStatus.server[i].adrstr));
				trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.pendingServerStatus.num], infoString, sizeof(infoString));
				Q_strncpyz(uiInfo.pendingServerStatus.server[i].name, Info_ValueForKey(infoString, "hostname"), sizeof(uiInfo.pendingServerStatus.server[0].name));
				uiInfo.pendingServerStatus.server[i].valid = qtrue;
				uiInfo.pendingServerStatus.num++;

				trap_SP_GetStringTextString("MENUS_SEARCHING", holdSPString, sizeof(holdSPString));
				trap_Cvar_Set( "ui_playerServersFound", va(	holdSPString,uiInfo.pendingServerStatus.num, numFound));
														
			//	Com_sprintf(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1],
			//					sizeof(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1]),
			//						"searching %d/%d...", uiInfo.pendingServerStatus.num, numFound);
			}
		}
	}
	for (i = 0; i < MAX_SERVERSTATUSREQUESTS; i++) {
		if (uiInfo.pendingServerStatus.server[i].valid) {
			break;
		}
	}
	// if still trying to retrieve server status info
	if (i < MAX_SERVERSTATUSREQUESTS) {
		uiInfo.nextFindPlayerRefresh = uiInfo.uiDC.realTime + 25;
	}
	else {
		// add a line that shows the number of servers found
		if (!uiInfo.numFoundPlayerServers) 
		{
			Com_sprintf(uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers-1], sizeof(uiInfo.foundPlayerServerAddresses[0]), "no servers found");
		}
		else 
		{
			trap_SP_GetStringTextString("MENUS_SERVERS_FOUNDWITH", holdSPString, sizeof(holdSPString));
			trap_Cvar_Set( "ui_playerServersFound", va(	holdSPString,
														uiInfo.numFoundPlayerServers-1,
														uiInfo.numFoundPlayerServers == 2 ? "":"s",
														uiInfo.findPlayerName) );
		}
		uiInfo.nextFindPlayerRefresh = 0;
		// show the server status info for the selected server
		UI_FeederSelection(FEEDER_FINDPLAYER, uiInfo.currentFoundPlayerServer, NULL);
	}
}

/*
==================
UI_BuildServerStatus
==================
*/
static void UI_BuildServerStatus(qboolean force) {

	if (uiInfo.nextFindPlayerRefresh) {
		return;
	}
	if (!force) {
		if (!uiInfo.nextServerStatusRefresh || uiInfo.nextServerStatusRefresh > uiInfo.uiDC.realTime) {
			return;
		}
	}
	else {
		Menu_SetFeederSelection(NULL, FEEDER_SERVERSTATUS, 0, NULL);
		uiInfo.serverStatusInfo.numLines = 0;
		// reset all server status requests
		trap_LAN_ServerStatus( NULL, NULL, 0);
	}
	if (uiInfo.serverStatus.currentServer < 0 || uiInfo.serverStatus.currentServer > uiInfo.serverStatus.numDisplayServers || uiInfo.serverStatus.numDisplayServers == 0) {
		return;
	}
	if (UI_GetServerStatusInfo( uiInfo.serverStatusAddress, &uiInfo.serverStatusInfo ) ) {
		uiInfo.nextServerStatusRefresh = 0;
		UI_GetServerStatusInfo( uiInfo.serverStatusAddress, NULL );
	}
	else {
		uiInfo.nextServerStatusRefresh = uiInfo.uiDC.realTime + 500;
	}
}

int UI_SiegeClassNum(siegeClass_t *scl)
{
	int i = 0;

	while (i < bgNumSiegeClasses)
	{
		if (&bgSiegeClasses[i] == scl)
		{
			return i;
		}
		i++;
	}

	return 0;
}

void UI_SetSiegeTeams(void)
{
    char            info[MAX_INFO_VALUE];
    char* mapname = NULL;
    char            levelname[MAX_QPATH];
    char* btime;
    char* teams;
    char* teamInfo;
    char* team1;
    char* team2;
    char* buf;
    int             len = 0;
    int             gametype;
    fileHandle_t    f;

    // Use UI_AllocMem for memory allocation
    UI_AllocMem((void**)&btime, 1024);
    UI_AllocMem((void**)&teams, 2048);
    UI_AllocMem((void**)&teamInfo, MAX_SIEGE_INFO_SIZE);
    UI_AllocMem((void**)&team1, 1024);
    UI_AllocMem((void**)&team2, 1024);
    UI_AllocMem((void**)&buf, 1024);

    // Check if any memory allocation failed
    if (!btime || !teams || !teamInfo || !team1 || !team2 || !buf) {
        // Allocation failed
        goto cleanup;
    }

    if (trap_GetConfigString(CS_SERVERINFO, info, sizeof(info))) {
        mapname = Info_ValueForKey(info, "mapname");
    }

    if (!mapname || !mapname[0]) {
        goto cleanup;
    }

    gametype = atoi(Info_ValueForKey(info, "g_gametype"));

    if (gametype != GT_SIEGE) {
        goto cleanup;
    }

    Com_sprintf(levelname, sizeof(levelname), "maps/%s.siege", mapname);

    len = trap_FS_FOpenFile(levelname, &f, FS_READ);
    if (!f || len >= MAX_SIEGE_INFO_SIZE) {
        goto cleanup;
    }

    trap_FS_Read(siege_info, len, f);
    siege_info[len] = 0;
    trap_FS_FCloseFile(f);

    if (BG_SiegeGetValueGroup(siege_info, "Teams", teams)) {
        char defaultTeam1[1024];
        char defaultTeam2[1024];

        defaultTeam1[0] = '\0';
        defaultTeam2[0] = '\0';
        BG_SiegeGetPairedValue(teams, "team1", defaultTeam1);
        BG_SiegeGetPairedValue(teams, "team2", defaultTeam2);

        siege_Cvar_VariableStringBuffer("cg_siegeTeam1", buf, 1024);
        if (buf[0] && Q_stricmp(buf, "none")) {
            Q_strncpyz(team1, buf, 1024);
        }
        else {
            Q_strncpyz(team1, defaultTeam1, 1024);
        }

        /* OBP: cg_siegeTeam1 can persist from a previous Siege map. If the
         * chosen block is not present in this map's .siege file, fall back to
         * the map-defined default instead of leaving team1Theme NULL. This is
         * especially important for generated .siege files with different team
         * block names. */
        if (!BG_SiegeGetValueGroup(siege_info, team1, teamInfo) && defaultTeam1[0]) {
            Q_strncpyz(team1, defaultTeam1, 1024);
        }

        siege_Cvar_VariableStringBuffer("cg_siegeTeam2", buf, 1024);
        if (buf[0] && Q_stricmp(buf, "none")) {
            Q_strncpyz(team2, buf, 1024);
        }
        else {
            Q_strncpyz(team2, defaultTeam2, 1024);
        }

        if (!BG_SiegeGetValueGroup(siege_info, team2, teamInfo) && defaultTeam2[0]) {
            Q_strncpyz(team2, defaultTeam2, 1024);
        }
    }
    else {
        goto cleanup;
    }

    if (BG_SiegeGetValueGroup(siege_info, team1, teamInfo)) {
        if (BG_SiegeGetPairedValue(teamInfo, "UseTeam", btime)) {
            BG_SiegeSetTeamTheme(SIEGETEAM_TEAM1, btime);
        }
    }
    if (BG_SiegeGetValueGroup(siege_info, team2, teamInfo)) {
        if (BG_SiegeGetPairedValue(teamInfo, "UseTeam", btime)) {
            BG_SiegeSetTeamTheme(SIEGETEAM_TEAM2, btime);
        }
    }

    siegeTeam1 = BG_SiegeFindThemeForTeam(SIEGETEAM_TEAM1);
    siegeTeam2 = BG_SiegeFindThemeForTeam(SIEGETEAM_TEAM2);

    if (!siegeTeam1 || !siegeTeam1->classes[0] || !siegeTeam2 || !siegeTeam2->classes[0]) {
        Com_Error(ERR_DROP, "Error loading teams in UI for map '%s': team1 block '%s', team2 block '%s'", mapname, team1, team2);
    }

    Menu_SetFeederSelection(NULL, FEEDER_SIEGE_TEAM1, 0, NULL);
    Menu_SetFeederSelection(NULL, FEEDER_SIEGE_TEAM2, -1, NULL);

cleanup:
    // Use UI_FreeMem to free the allocated memory
    UI_FreeMem(btime);
    UI_FreeMem(teams);
    UI_FreeMem(teamInfo);
    UI_FreeMem(team1);
    UI_FreeMem(team2);
    UI_FreeMem(buf);
}



/*
==================
UI_FeederCount
==================
*/

//[DynamicMemory_Sabers]
int UI_GetSaberCount(qboolean TwoHanded);
//[/DynamicMemory_Sabers]
static int UI_FeederCount(float feederID) 
{
	int team,baseClass,count=0,i; 
	static char info[MAX_STRING_CHARS];
	
	switch ( (int)feederID )
	{

		case FEEDER_SABER_SINGLE_INFO:
			//[DynamicMemory_Sabers]
			/*
			for (i=0;i<MAX_SABER_HILTS;i++)
			{
				if (saberSingleHiltInfo[i])
				{
					count++;
				}
				else
				{//done
					break;
				}
			}
			return count;
			*/
			return UI_GetSaberCount(qfalse);
			//[/DynamicMemory_Sabers]
		case FEEDER_SABER_STAFF_INFO:
			//[DynamicMemory_Sabers]
			/*
			for (i=0;i<MAX_SABER_HILTS;i++)
			{
				if (saberStaffHiltInfo[i])
				{
					count++;
				}
				else
				{//done
					break;
				}
			}
			return count;
			*/
			return UI_GetSaberCount(qtrue);
			//[/DynamicMemory_Sabers]
		case FEEDER_Q3HEADS:
			return UI_HeadCountByColor();

		case FEEDER_SIEGE_TEAM1:
			if (!siegeTeam1)
			{
				UI_SetSiegeTeams();
				if (!siegeTeam1)
				{
					return 0;
				}
			}
			return siegeTeam1->numClasses;
		case FEEDER_SIEGE_TEAM2:
			if (!siegeTeam2)
			{
				UI_SetSiegeTeams();
				if (!siegeTeam2)
				{
					return 0;
				}
			}
			return siegeTeam2->numClasses;

		case FEEDER_FORCECFG:
			if (uiForceSide == FORCE_LIGHTSIDE)
			{
				return uiInfo.forceConfigCount-uiInfo.forceConfigLightIndexBegin;
			}
			else
			{
				return uiInfo.forceConfigLightIndexBegin+1;
			}
			//return uiInfo.forceConfigCount;

		case FEEDER_CINEMATICS:
			return uiInfo.movieCount;

		case FEEDER_MAPS:
		case FEEDER_ALLMAPS:
			return UI_MapCountByGameType(feederID == FEEDER_MAPS ? qtrue : qfalse);
	
		case FEEDER_SERVERS:
			return uiInfo.serverStatus.numDisplayServers;
	
		case FEEDER_SERVERSTATUS:
			return uiInfo.serverStatusInfo.numLines;
	
		case FEEDER_FINDPLAYER:
			return uiInfo.numFoundPlayerServers;

		case FEEDER_PLAYER_LIST:
			if (uiInfo.uiDC.realTime > uiInfo.playerRefresh) 
			{
				uiInfo.playerRefresh = uiInfo.uiDC.realTime + 3000;
				UI_BuildPlayerList();
			}
			return uiInfo.playerCount;

		case FEEDER_ALLBOTS:
			return UI_GetNumBots();
			
		case FEEDER_TEAM_LIST:
			if (uiInfo.uiDC.realTime > uiInfo.playerRefresh) 
			{
				uiInfo.playerRefresh = uiInfo.uiDC.realTime + 3000;
				UI_BuildPlayerList();
			}
			return uiInfo.myTeamCount;

		case FEEDER_MODS:
			return uiInfo.modCount;
	
		case FEEDER_DEMOS:
			return uiInfo.demoCount;

		case FEEDER_MOVES :

			for (i=0;i<MAX_MOVES;i++)
			{
				if (datapadMoveData[uiInfo.movesTitleIndex][i].title)
				{
					count++;
				}
			}

			return count;

		case FEEDER_MOVES_TITLES :
			return (MD_MOVE_TITLE_MAX);

		case FEEDER_PLAYER_SPECIES:
			return uiInfo.playerSpeciesCount;

		case FEEDER_PLAYER_SKIN_HEAD:
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadCount;

		case FEEDER_PLAYER_SKIN_TORSO:
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoCount;

		case FEEDER_PLAYER_SKIN_LEGS:
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount;

		case FEEDER_COLORCHOICES:
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount;

		case FEEDER_SIEGE_BASE_CLASS:		
			team = (int)trap_Cvar_VariableValue("ui_team");
			
			//[SIEGECVARFIX]
			baseClass = (int)siege_Cvar_VariableValue("ui_siege_class");
			//baseClass = (int)trap_Cvar_VariableValue("ui_siege_class");
			//[/SIEGECVARFIX]

			if ((team == SIEGETEAM_TEAM1) || 
				(team == SIEGETEAM_TEAM2)) 
			{
				// Is it a valid base class?
				if ((baseClass >= SPC_INFANTRY) && (baseClass < SPC_MAX))
				{
					return (BG_SiegeCountBaseClass( team, baseClass ));
				}
			}
			return 0;

		// Get the count of weapons
		case FEEDER_SIEGE_CLASS_WEAPONS:	
			//count them up
			for (i=0;i< WP_NUM_WEAPONS;i++)
			{
				//[SIEGECVARFIX]
				siege_Cvar_VariableStringBuffer( va("ui_class_weapon%i", i), info, sizeof(info) );
				//trap_Cvar_VariableStringBuffer( va("ui_class_weapon%i", i), info, sizeof(info) );
				//[/SIEGECVARFIX]
				if (Q_stricmp(info,"gfx/2d/select")!=0)
				{
					count++;
				}
			}

			return count;

		// Get the count of inventory
		case FEEDER_SIEGE_CLASS_INVENTORY:	
			//count them up
			for (i=0;i< HI_NUM_HOLDABLE;i++)
			{
				//[SIEGECVARFIX]
				siege_Cvar_VariableStringBuffer( va("ui_class_item%i", i), info, sizeof(info) );
				//trap_Cvar_VariableStringBuffer( va("ui_class_item%i", i), info, sizeof(info) );
				//[/SIEGECVARFIX]
				// A hack so health and ammo dispenser icons don't show up.
				if ((Q_stricmp(info,"gfx/2d/select")!=0) && (Q_stricmp(info,"gfx/hud/i_icon_healthdisp")!=0) &&
					(Q_stricmp(info,"gfx/hud/i_icon_ammodisp")!=0))
				{
					count++;
				}
			}
			return count;

		// Get the count of force powers
		case FEEDER_SIEGE_CLASS_FORCE:	
			//count them up
			for (i=0;i< NUM_FORCE_POWERS;i++)
			{
				//[SIEGECVARFIX]
				siege_Cvar_VariableStringBuffer( va("ui_class_power%i", i), info, sizeof(info) );
				//trap_Cvar_VariableStringBuffer( va("ui_class_power%i", i), info, sizeof(info) );
				//[/SIEGECVARFIX]
				if (Q_stricmp(info,"gfx/2d/select")!=0)
				{
					count++;
				}
			}
			return count;
	}

	return 0;
}

static const char *UI_SelectedMap(int index, int *actual) {
	int i, c;
	c = 0;
	*actual = 0;

	for (i = 0; i < uiInfo.mapCount; i++) {
		if (uiInfo.mapList[i].active) {
			if (c == index) {
				*actual = i;
				return uiInfo.mapList[i].mapName;
			} else {
				c++;
			}
		}
	}
	return "";
}

/*
==================
UI_HeadCountByColor
==================
*/
static const char *UI_SelectedTeamHead(int index, int *actual) {
	int i, c = 0;

	UI_EnsureValidSkinFaction();
	*actual = -1;

	for (i = 0; i < uiInfo.q3HeadCount; i++)
	{
		if (UI_Q3HeadMatchesSkinFaction(i, uiSkinFaction))
		{
			if (c == index)
			{
				*actual = i;
				return uiInfo.q3HeadNames[i];
			}
			c++;
		}
	}

	*actual = -1;
	return "";
}


static int UI_GetIndexFromSelection(int actual) {
	int i, c;
	c = 0;
	for (i = 0; i < uiInfo.mapCount; i++) {
		if (uiInfo.mapList[i].active) {
			if (i == actual) {
				return c;
			}
				c++;
		}
	}
  return 0;
}

static void UI_UpdatePendingPings() { 
	trap_LAN_ResetPings(ui_netSource.integer);
	uiInfo.serverStatus.refreshActive = qtrue;
	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;



}

static const char *UI_FeederItemText(float feederID, int index, int column, 
									 qhandle_t *handle1, qhandle_t *handle2, qhandle_t *handle3) {
	static char info[MAX_STRING_CHARS]; // don't change this size without changing the sizes inside the SaberProperName calls
	static char hostname[1024];
	static char clientBuff[32];
	static char needPass[32];
	static int lastColumn = -1;
	static int lastTime = 0;
	*handle1 = *handle2 = *handle3 = -1;

	if (feederID == FEEDER_SABER_SINGLE_INFO)
	{
		//char *saberProperName=0;
		//[DynamicMemory_Sabers]
		UI_SaberProperNameForSaber( UI_GetSaberHiltInfo(qfalse, index), info );
		return OBP_LocalName("SABER", info);
		//UI_SaberProperNameForSaber( saberSingleHiltInfo[index], info );
		//[/DynamicMemory_Sabers]
		
	}
	else if	(feederID == FEEDER_SABER_STAFF_INFO)
	{
		//char *saberProperName=0;
		//[DynamicMemory_Sabers]
		UI_SaberProperNameForSaber( UI_GetSaberHiltInfo(qtrue, index), info );
		return OBP_LocalName("SABER", info);
		//UI_SaberProperNameForSaber( saberStaffHiltInfo[index], info );
		//[/DynamicMemory_Sabers]
		
	}
	else if (feederID == FEEDER_Q3HEADS) {
		int actual;
		return UI_SelectedTeamHead(index, &actual);
	} 
	else if (feederID == FEEDER_SIEGE_TEAM1)
	{
		return ""; //nothing I guess, the description part can cover this
		/*
		if (!siegeTeam1)
		{
			UI_SetSiegeTeams();
			if (!siegeTeam1)
			{
				return "";
			}
		}

		if (siegeTeam1->classes[index])
		{
			return siegeTeam1->classes[index]->name;
		}
		return "";
		*/
	}
	else if (feederID == FEEDER_SIEGE_TEAM2)
	{
		return ""; //nothing I guess, the description part can cover this
		/*
		if (!siegeTeam1)
		{
			UI_SetSiegeTeams();
			if (!siegeTeam1)
			{
				return "";
			}
		}

		if (siegeTeam2->classes[index])
		{
			return siegeTeam2->classes[index]->name;
		}
		return "";
		*/
	}
	else if (feederID == FEEDER_FORCECFG) {
		if (index >= 0 && index < uiInfo.forceConfigCount) {
			if (index == 0)
			{ //always show "custom"
				return uiInfo.forceConfigNames[index];
			}
			else
			{
				if (uiForceSide == FORCE_LIGHTSIDE)
				{
					index += uiInfo.forceConfigLightIndexBegin;
					if (index < 0)
					{
						return NULL;
					}
					if (index >= uiInfo.forceConfigCount)
					{
						return NULL;
					}
					return uiInfo.forceConfigNames[index];
				}
				else if (uiForceSide == FORCE_DARKSIDE)
				{
					index += uiInfo.forceConfigDarkIndexBegin;
					if (index < 0)
					{
						return NULL;
					}
					if (index > uiInfo.forceConfigLightIndexBegin)
					{ //dark gets read in before light
						return NULL;
					}
					if (index >= uiInfo.forceConfigCount)
					{
						return NULL;
					}
					return uiInfo.forceConfigNames[index];
				}
				else
				{
					return NULL;
				}
			}
		}
	} else if (feederID == FEEDER_MAPS || feederID == FEEDER_ALLMAPS) {
		int actual;
		return OBP_LocalName("MAP", UI_SelectedMap(index, &actual));
	} else if (feederID == FEEDER_SERVERS) {
		if (index >= 0 && index < uiInfo.serverStatus.numDisplayServers) {
			int ping, game;
			if (lastColumn != column || lastTime > uiInfo.uiDC.realTime + 5000) {
				trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[index], info, MAX_STRING_CHARS);
				lastColumn = column;
				lastTime = uiInfo.uiDC.realTime;
			}
			ping = atoi(Info_ValueForKey(info, "ping"));
			if (ping == -1) {
				// if we ever see a ping that is out of date, do a server refresh
				// UI_UpdatePendingPings();
			}
			switch (column) {
				case SORT_HOST : 
					if (ping <= 0) {
						return Info_ValueForKey(info, "addr");
					} else {
						int gametype = 0;
						//check for password
						if ( atoi(Info_ValueForKey(info, "needpass")) )
						{
							*handle3 = uiInfo.uiDC.Assets.needPass;
						}
						//check for saberonly and restricted force powers
						gametype = atoi(Info_ValueForKey(info, "gametype"));
						if ( gametype != GT_JEDIMASTER )
						{
							qboolean saberOnly = qtrue;
							qboolean restrictedForce = qfalse;
							qboolean allForceDisabled = qfalse;
							int wDisable, i = 0;

							//check force
							restrictedForce = atoi(Info_ValueForKey(info, "fdisable"));
							if ( UI_AllForceDisabled( restrictedForce ) )
							{//all force powers are disabled
								allForceDisabled = qtrue;
								*handle2 = uiInfo.uiDC.Assets.noForce;
							}
							else if ( restrictedForce )
							{//at least one force power is disabled
								*handle2 = uiInfo.uiDC.Assets.forceRestrict;
							}
							
							//check weaps
							wDisable = atoi(Info_ValueForKey(info, "wdisable"));

							while ( i < WP_NUM_WEAPONS )
							{
								if ( !(wDisable & (1 << i)) && i != WP_SABER && i != WP_NONE )
								{
									saberOnly = qfalse;
								}

								i++;
							}
							if ( saberOnly )
							{
								*handle1 = uiInfo.uiDC.Assets.saberOnly;
							}
							else if ( atoi(Info_ValueForKey(info, "truejedi")) != 0 )
							{
								if ( gametype != GT_HOLOCRON 
									&& gametype != GT_JEDIMASTER 
									&& !saberOnly 
									&& !allForceDisabled )
								{//truejedi is on and allowed in this mode
									*handle1 = uiInfo.uiDC.Assets.trueJedi;
								}
							}
						}
						if ( ui_netSource.integer == AS_LOCAL ) {
							Com_sprintf( hostname, sizeof(hostname), "%s [%s]",
											Info_ValueForKey(info, "hostname"),
											netnames[atoi(Info_ValueForKey(info, "nettype"))] );
							return hostname;
						}
						else {
							if (atoi(Info_ValueForKey(info, "sv_allowAnonymous")) != 0) {				// anonymous server
								Com_sprintf( hostname, sizeof(hostname), "(A) %s",
												Info_ValueForKey(info, "hostname"));
							} else {
								Com_sprintf( hostname, sizeof(hostname), "%s",
												Info_ValueForKey(info, "hostname"));
							}
							return hostname;
						}
					}
				case SORT_MAP : 
					return Info_ValueForKey(info, "mapname");
				case SORT_CLIENTS : 
					Com_sprintf( clientBuff, sizeof(clientBuff), "%s/%s", Info_ValueForKey(info, "clients"), Info_ValueForKey(info, "sv_maxclients"));
					return clientBuff;
				case SORT_GAME : 
					game = GT_MAX_GAME_TYPE;
					UI_ParseGameTypeEnum(Info_ValueForKey(info, "gametype"), &game);
					if (game >= 0 && game < numTeamArenaGameTypes) {
						Q_strncpyz( needPass, OBP_LocalName("GAMETYPE", teamArenaGameTypes[game]), sizeof(needPass) );					} else {
						if (ping <= 0)
						{
							Q_strncpyz( needPass, OBP_LocalText("OBP_RUNTIME_INACTIVE_AC7C949F12", "Inactive"), sizeof(needPass) );						}
						Q_strncpyz( needPass, OBP_LocalText("OBP_RUNTIME_UNKNOWN_B764CDC0EA", "Unknown"), sizeof(needPass) );					}

					return needPass;
				case SORT_PING : 
					if (ping <= 0) {
						return "...";
					} else {
						return Info_ValueForKey(info, "ping");
					}
			}
		}
	} else if (feederID == FEEDER_SERVERSTATUS) {
		if ( index >= 0 && index < uiInfo.serverStatusInfo.numLines ) {
			if ( column >= 0 && column < 4 ) {
				return uiInfo.serverStatusInfo.lines[index][column];
			}
		}
	} else if (feederID == FEEDER_FINDPLAYER) {
		if ( index >= 0 && index < uiInfo.numFoundPlayerServers ) {
			//return uiInfo.foundPlayerServerAddresses[index];
			return uiInfo.foundPlayerServerNames[index];
		}
	} else if (feederID == FEEDER_PLAYER_LIST) {
		if (index >= 0 && index < uiInfo.playerCount) {
			return uiInfo.playerNames[index];
		}
	} else if (feederID == FEEDER_ALLBOTS) {
		if (index >= 0 && index < UI_GetNumBots()) {
			return OBP_LocalName("BOT", UI_GetBotNameByNumber(index));
		}
	} else if (feederID == FEEDER_TEAM_LIST) {
		if (index >= 0 && index < uiInfo.myTeamCount) {
			return uiInfo.teamNames[index];
		}
	} else if (feederID == FEEDER_MODS) {
		if (index >= 0 && index < uiInfo.modCount) {
			if (uiInfo.modList[index].modDescr && *uiInfo.modList[index].modDescr) {
				return uiInfo.modList[index].modDescr;
			} else {
				return uiInfo.modList[index].modName;
			}
		}
	} else if (feederID == FEEDER_CINEMATICS) {
		if (index >= 0 && index < uiInfo.movieCount) {
			return uiInfo.movieList[index];
		}
	} else if (feederID == FEEDER_DEMOS) {
		if (index >= 0 && index < uiInfo.demoCount) {
			return uiInfo.demoList[index];
		}
	} 
	else if (feederID == FEEDER_MOVES) 
	{
		return datapadMoveData[uiInfo.movesTitleIndex][index].title;
	}
	else if (feederID == FEEDER_MOVES_TITLES) 
	{
		return datapadMoveTitleData[index];
	}
	else if (feederID == FEEDER_PLAYER_SPECIES) 
	{
		return uiInfo.playerSpecies[index].Name;
	} 
	else if (feederID == FEEDER_LANGUAGES) 
	{
		return 0;
	} 
	else if (feederID == FEEDER_COLORCHOICES)
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount) 
		{
			*handle1 = trap_R_RegisterShaderNoMip( uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorShader[index]);
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorShader[index];
		}
	}
	else if (feederID == FEEDER_PLAYER_SKIN_HEAD)
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadCount) 
		{
			*handle1 = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]));
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index];
		}
	}
	else if (feederID == FEEDER_PLAYER_SKIN_TORSO)
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoCount) 
		{
			*handle1 = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoNames[index]));
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoNames[index];
		}
	}
	else if (feederID == FEEDER_PLAYER_SKIN_LEGS)
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount) 
		{
			*handle1 = trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[index]));
			return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[index];
		}
	}
	else if (feederID == FEEDER_SIEGE_BASE_CLASS)
	{
		return ""; 
	}
	else if (feederID == FEEDER_SIEGE_CLASS_WEAPONS)
	{
		return ""; 
	}

	return "";
}


static qhandle_t UI_FeederItemImage(float feederID, int index) {
	int	validCnt,i;
	static char info[MAX_STRING_CHARS];

	if (feederID == FEEDER_SABER_SINGLE_INFO) 
	{
		return 0;
	}
	else if (feederID == FEEDER_SABER_STAFF_INFO)
	{
		return 0;
	}
	else if (feederID == FEEDER_Q3HEADS) 
	{
		int actual;
		UI_SelectedTeamHead(index, &actual);
		index = actual;

		if (index >= 0 && index < uiInfo.q3HeadCount)
		{ //we want it to load them as it draws them, like the TA feeder
		      //return uiInfo.q3HeadIcons[index];
			int selModel = trap_Cvar_VariableValue("ui_selectedModelIndex");

			if (selModel != -1)
			{
				if (uiInfo.q3SelectedHead != selModel)
				{
					uiInfo.q3SelectedHead = selModel;
					//UI_FeederSelection(FEEDER_Q3HEADS, uiInfo.q3SelectedHead);
					Menu_SetFeederSelection(NULL, FEEDER_Q3HEADS, selModel, NULL);
				}
			}

			if (!uiInfo.q3HeadIcons[index])
			{ //this isn't the best way of doing this I guess, but I didn't want a whole seperate string array
			  //for storing shader names. I can't just replace q3HeadNames with the shader name, because we
			  //print what's in q3HeadNames and the icon name would look funny.
				char iconNameFromSkinName[256];
				int i = 0;
				int skinPlace;

				i = strlen(uiInfo.q3HeadNames[index]);

				while (uiInfo.q3HeadNames[index][i] != '/')
				{
					i--;
				}

				i++;
				skinPlace = i; //remember that this is where the skin name begins

				//now, build a full path out of what's in q3HeadNames, into iconNameFromSkinName
				Com_sprintf(iconNameFromSkinName, sizeof(iconNameFromSkinName), "models/players/%s", uiInfo.q3HeadNames[index]);

				i = strlen(iconNameFromSkinName);

				while (iconNameFromSkinName[i] != '/')
				{
					i--;
				}
				
				i++;
				iconNameFromSkinName[i] = 0; //terminate, and append..
				Q_strcat(iconNameFromSkinName, 256, "icon_");

				//and now, for the final step, append the skin name from q3HeadNames onto the end of iconNameFromSkinName
				i = strlen(iconNameFromSkinName);

				while (uiInfo.q3HeadNames[index][skinPlace])
				{
					iconNameFromSkinName[i] = uiInfo.q3HeadNames[index][skinPlace];
					i++;
					skinPlace++;
				}
				iconNameFromSkinName[i] = 0;

				//and now we are ready to register (thankfully this will only happen once)
				uiInfo.q3HeadIcons[index] = trap_R_RegisterShaderNoMip(iconNameFromSkinName);
			}
			return uiInfo.q3HeadIcons[index];
		}
    }
	else if (feederID == FEEDER_SIEGE_TEAM1) 
	{
		if (!siegeTeam1)
		{
			UI_SetSiegeTeams();
			if (!siegeTeam1)
			{
				return 0;
			}
		}

		if (siegeTeam1->classes[index])
		{
			return siegeTeam1->classes[index]->uiPortraitShader;
		}
		return 0;
	}
	else if (feederID == FEEDER_SIEGE_TEAM2) 
	{
		if (!siegeTeam2)
		{
			UI_SetSiegeTeams();
			if (!siegeTeam2)
			{
				return 0;
			}
		}

		if (siegeTeam2->classes[index])
		{
			return siegeTeam2->classes[index]->uiPortraitShader;
		}
		return 0;
	}
	else if (feederID == FEEDER_ALLMAPS || feederID == FEEDER_MAPS) 
	{
		int actual;
		UI_SelectedMap(index, &actual);
		index = actual;
		if (index >= 0 && index < uiInfo.mapCount) {
			if (uiInfo.mapList[index].levelShot == -1) {
				uiInfo.mapList[index].levelShot = trap_R_RegisterShaderNoMip(uiInfo.mapList[index].imageName);
			}
			return uiInfo.mapList[index].levelShot;
		}
	}
	else if (feederID == FEEDER_PLAYER_SKIN_HEAD) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadCount) 
		{
			//return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadIcons[index];
			return trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]));
		}
	} 
	else if (feederID == FEEDER_PLAYER_SKIN_TORSO) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoCount) 
		{
			//return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoIcons[index];
			return trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoNames[index]));
		}
	} 
	else if (feederID == FEEDER_PLAYER_SKIN_LEGS) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount) 
		{
			//return uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegIcons[index];
			return trap_R_RegisterShaderNoMip(va("models/players/%s/icon_%s", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].Name, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[index]));
		}
	} 
	else if (feederID == FEEDER_COLORCHOICES)
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount) 
		{
			return trap_R_RegisterShaderNoMip( uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorShader[index]);
		}
	}

	else if ( feederID == FEEDER_SIEGE_BASE_CLASS)
	{
		int team,baseClass; 

		team = (int)trap_Cvar_VariableValue("ui_team");
		//[SIEGECVARFIX]
		baseClass = (int)siege_Cvar_VariableValue("ui_siege_class");
		//baseClass = (int)trap_Cvar_VariableValue("ui_siege_class");
		//[/SIEGECVARFIX]

		if ((team == SIEGETEAM_TEAM1) || 
			(team == SIEGETEAM_TEAM2)) 
		{
			// Is it a valid base class?
			if ((baseClass >= SPC_INFANTRY) && (baseClass < SPC_MAX))
			{
				if (index >= 0) 
				{
					return(BG_GetUIPortrait(team, baseClass, index));
				}
			}
		}
	}
	else if ( feederID == FEEDER_SIEGE_CLASS_WEAPONS)
	{
		validCnt = 0;
		//count them up
		for (i=0;i< WP_NUM_WEAPONS;i++)
		{
			//[SIEGECVARFIX]
			siege_Cvar_VariableStringBuffer( va("ui_class_weapon%i", i), info, sizeof(info) );
			//trap_Cvar_VariableStringBuffer( va("ui_class_weapon%i", i), info, sizeof(info) );
			//[/SIEGECVARFIX]
			if (Q_stricmp(info,"gfx/2d/select")!=0)
			{
				if (validCnt == index)
				{
					return(trap_R_RegisterShaderNoMip(info));
				}
				validCnt++;
			}
		}
	}
	else if ( feederID == FEEDER_SIEGE_CLASS_INVENTORY)
	{
		validCnt = 0;
		//count them up
		for (i=0;i< HI_NUM_HOLDABLE;i++)
		{
			//[SIEGECVARFIX]
			siege_Cvar_VariableStringBuffer( va("ui_class_item%i", i), info, sizeof(info) );
			//trap_Cvar_VariableStringBuffer( va("ui_class_item%i", i), info, sizeof(info) );
			//[/SIEGECVARFIX]
			// A hack so health and ammo dispenser icons don't show up.
			if ((Q_stricmp(info,"gfx/2d/select")!=0) && (Q_stricmp(info,"gfx/hud/i_icon_healthdisp")!=0) &&
				(Q_stricmp(info,"gfx/hud/i_icon_ammodisp")!=0))
			{
				if (validCnt == index)
				{
					return(trap_R_RegisterShaderNoMip(info));
				}
				validCnt++;
			}
		}
	}
	else if ( feederID == FEEDER_SIEGE_CLASS_FORCE)
	{
		int slotI=0;
		static char info2[MAX_STRING_CHARS];
		menuDef_t *menu;
		itemDef_t *item;


		validCnt = 0;


		menu = Menu_GetFocused();	// Get current menu
		if (menu)
		{
			item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "base_class_force_feed");
			if (item)
			{
				listBoxDef_t *listPtr = (listBoxDef_t*)item->typeData;
				if (listPtr)
				{
					slotI = listPtr->startPos;
				}
			}
		}

		//count them up
		for (i=0;i< NUM_FORCE_POWERS;i++)
		{
			//[SIEGECVARFIX]
			siege_Cvar_VariableStringBuffer( va("ui_class_power%i", i), info, sizeof(info) );
			//trap_Cvar_VariableStringBuffer( va("ui_class_power%i", i), info, sizeof(info) );
			//[/SIEGECVARFIX]
			if (Q_stricmp(info,"gfx/2d/select")!=0)
			{
				if (validCnt == index)
				{
					//[SIEGECVARFIX]
					siege_Cvar_VariableStringBuffer( va("ui_class_powerlevel%i", validCnt), info2, sizeof(info2) );
					//trap_Cvar_VariableStringBuffer( va("ui_class_powerlevel%i", validCnt), info2, sizeof(info2) );

					siege_Cvar_Set(va("ui_class_powerlevelslot%i", index-slotI), info2);
					//trap_Cvar_Set(va("ui_class_powerlevelslot%i", index-slotI), info2);
					//[/SIEGECVARFIX]
					return(trap_R_RegisterShaderNoMip(info));
				}
				validCnt++;
			}
		}
	}

  return 0;
}



//called every time a class is selected from a feeder, sets info
//for shaders to be displayed in the menu about the class -rww
extern qboolean UI_SaberTypeForSaber( const char *saberName, char *saberType );
void UI_SiegeSetCvarsForClass(siegeClass_t *scl)
{
	int i = 0;
	int count = 0;
	char shader[MAX_QPATH];

	//let's clear the things out first
	while (i < WP_NUM_WEAPONS)
	{
		//[SIEGECVARFIX]
		siege_Cvar_Set(va("ui_class_weapon%i", i), "gfx/2d/select");
		//trap_Cvar_Set(va("ui_class_weapon%i", i), "gfx/2d/select");
		//[/SIEGECVARFIX]
		i++;
	}
	//now for inventory items
	i = 0;
	while (i < HI_NUM_HOLDABLE)
	{
		//[SIEGECVARFIX]
		siege_Cvar_Set(va("ui_class_item%i", i), "gfx/2d/select");
		//trap_Cvar_Set(va("ui_class_item%i", i), "gfx/2d/select");
		//[/SIEGECVARFIX]
		i++;
	}
	//now for force powers
	i = 0;
	while (i < NUM_FORCE_POWERS)
	{
		//[SIEGECVARFIX]
		siege_Cvar_Set(va("ui_class_force%i", i), "gfx/2d/select");
		//trap_Cvar_Set(va("ui_class_power%i", i), "gfx/2d/select");
		//[/SIEGECVARFIX]
		i++;
	}

	//now health and armor
	trap_Cvar_Set("ui_class_health", "0");
	trap_Cvar_Set("ui_class_armor", "0");

	trap_Cvar_Set("ui_class_icon", "");

	if (!scl)
	{ //no select?
		return;
	}

	//set cvars for which weaps we have
	i = 0;
	//[SIEGECVARFIX]
	siege_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
	//trap_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
	//[/SIEGECVARFIX]
	while (i < WP_NUM_WEAPONS)
	{

		if (scl->weapons & (1<<i))
		{

			if (i == WP_SABER)
			{ //we want to see what kind of saber they have, and set the cvar based on that
				char saberType[1024];

				if (scl->saber1[0] &&
					scl->saber2[0])
				{
					Q_strncpyz( saberType, "gfx/hud/w_icon_duallightsaber", sizeof(saberType) );				} //fixme: need saber data access on ui to determine if staff, "gfx/hud/w_icon_saberstaff"
				else
				{
					char buf[1024];
					if (scl->saber1[0] && UI_SaberTypeForSaber(scl->saber1, buf))
					{
						if ( !Q_stricmp( buf, "SABER_STAFF" ) )
						{
							Q_strncpyz( saberType, "gfx/hud/w_icon_saberstaff", sizeof(saberType) );						}
						else
						{
							Q_strncpyz( saberType, "gfx/hud/w_icon_lightsaber", sizeof(saberType) );						}
					}
					else
					{
						Q_strncpyz( saberType, "gfx/hud/w_icon_lightsaber", sizeof(saberType) );					}
				}

				//[SIEGECVARFIX]
				siege_Cvar_Set(va("ui_class_weapon%i", count), saberType);
				siege_Cvar_Set(va("ui_class_weapondesc%i", count), "@MENUS_AN_ELEGANT_WEAPON_FOR");
				//trap_Cvar_Set(va("ui_class_weapon%i", count), saberType);
				//trap_Cvar_Set(va("ui_class_weapondesc%i", count), "@MENUS_AN_ELEGANT_WEAPON_FOR");
				//[/SIEGECVARFIX]
				count++;
				//[SIEGECVARFIX]
				siege_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
				//trap_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
				//[SIEGECVARFIX]
			}
			else
			{
				gitem_t *item = BG_FindItemForWeapon( i );
				//[SIEGECVARFIX]
				siege_Cvar_Set(va("ui_class_weapon%i", count), item->icon);
				siege_Cvar_Set(va("ui_class_weapondesc%i", count), item->description);
				//trap_Cvar_Set(va("ui_class_weapon%i", count), item->icon);
				//trap_Cvar_Set(va("ui_class_weapondesc%i", count), item->description);
				//[/SIEGECVARFIX]
				count++;
				//[SIEGECVARFIX]
				siege_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
				//trap_Cvar_Set(va("ui_class_weapondesc%i", count), " ");	// Blank it out to start with
				//[/SIEGECVARFIX]
			}
		}

		i++;
	}

	//now for inventory items
	i = 0;
	count = 0;

	while (i < HI_NUM_HOLDABLE)
	{
		if (scl->invenItems & (1<<i))
		{
			gitem_t *item = BG_FindItemForHoldable(i);
			//[SIEGECVARFIX]
			siege_Cvar_Set(va("ui_class_item%i", count), item->icon);
			siege_Cvar_Set(va("ui_class_itemdesc%i", count), item->description);
			//trap_Cvar_Set(va("ui_class_item%i", count), item->icon);
			//trap_Cvar_Set(va("ui_class_itemdesc%i", count), item->description);
			//[/SIEGECVARFIX]
			count++;
		}
		else
		{
			//[SIEGECVARFIX]
			siege_Cvar_Set(va("ui_class_itemdesc%i", count), " ");
			//trap_Cvar_Set(va("ui_class_itemdesc%i", count), " ");
			//[/SIEGECVARFIX]
		}
		i++;
	}

	//now for force powers
	i = 0;
	count = 0;

	while (i < NUM_FORCE_POWERS)
	{
		//[SIEGECVARFIX]
		siege_Cvar_Set(va("ui_class_powerlevel%i", i), "0");	// Zero this out to start.
		//trap_Cvar_Set(va("ui_class_powerlevel%i", i), "0");	// Zero this out to start.
		//[/SIEGECVARFIX]
		if (i<9)
		{
			//[SIEGECVARFIX]
			siege_Cvar_Set(va("ui_class_powerlevelslot%i", i), "0");	// Zero this out to start.
			//trap_Cvar_Set(va("ui_class_powerlevelslot%i", i), "0");	// Zero this out to start.
			//[/SIEGECVARFIX]
		}

		if (scl->forcePowerLevels[i])
		{
			//[SIEGECVARFIX]
			siege_Cvar_Set(va("ui_class_powerlevel%i", count), va("%i",scl->forcePowerLevels[i]));
			siege_Cvar_Set(va("ui_class_power%i", count), HolocronIcons[i]);
			//trap_Cvar_Set(va("ui_class_powerlevel%i", count), va("%i",scl->forcePowerLevels[i]));
			//trap_Cvar_Set(va("ui_class_power%i", count), HolocronIcons[i]);
			//[/SIEGECVARFIX]
			count++;
		}

		i++;
	}

	//now health and armor
	trap_Cvar_Set("ui_class_health", va("%i", scl->maxhealth));
	trap_Cvar_Set("ui_class_armor", va("%i", scl->maxarmor));
	trap_Cvar_Set("ui_class_speed", va("%3.2f", scl->speed));

	//now get the icon path based on the shader index
	if (scl->classShader)
	{
		trap_R_ShaderNameFromIndex(shader, scl->classShader);
	}
	else
	{ //no shader
		shader[0] = 0;
	}
	trap_Cvar_Set("ui_class_icon", shader);
}

int g_siegedFeederForcedSet = 0;

//[VS2005]
//VS2005's C doesn't assume int type anymore.
void UI_UpdateCvarsForClass(const int team,const int baseClass,const int index)
//void UI_UpdateCvarsForClass(const int team,const baseClass,const int index)
//[/VS2005]
{
	siegeClass_t *holdClass=0;
	char *holdBuf;

	// Is it a valid team
	if ((team == SIEGETEAM_TEAM1) || 
		(team == SIEGETEAM_TEAM2)) 
	{

		// Is it a valid base class?
		if ((baseClass >= SPC_INFANTRY) && (baseClass < SPC_MAX))
		{
			// A valid index?
			if ((index>=0) && (index < BG_SiegeCountBaseClass( team, baseClass )))
			{
				if (!g_siegedFeederForcedSet)
				{
					holdClass = BG_GetClassOnBaseClass( team, baseClass, index);					
					if (holdClass)	//clicked a valid item
					{
						g_UIGloballySelectedSiegeClass = UI_SiegeClassNum(holdClass);
						trap_Cvar_Set("ui_classDesc", g_UIClassDescriptions[g_UIGloballySelectedSiegeClass].desc);
						g_siegedFeederForcedSet = 1;
						Menu_SetFeederSelection(NULL, FEEDER_SIEGE_BASE_CLASS, -1, NULL);
						UI_SiegeSetCvarsForClass(holdClass);

						holdBuf = BG_GetUIPortraitFile(team, baseClass, index);
						if (holdBuf)
						{
							trap_Cvar_Set("ui_classPortrait",holdBuf);
						}
					}
				}
				g_siegedFeederForcedSet = 0;
			}
			else
			{
				trap_Cvar_Set("ui_classDesc", " ");
			}
		}
	}

}


qboolean UI_FeederSelection(float feederFloat, int index, itemDef_t *item) 
{
	static char info[MAX_STRING_CHARS];
	const int feederID = feederFloat;

	if (feederID == FEEDER_Q3HEADS) 
	{
		int actual;
		UI_SelectedTeamHead(index, &actual);
		uiInfo.q3SelectedHead = index;
		trap_Cvar_Set("ui_selectedModelIndex", va("%i", index));
		index = actual;
		if (index >= 0 && index < uiInfo.q3HeadCount) 
		{
			trap_Cvar_Set( "model", uiInfo.q3HeadNames[index]);	//standard model
			trap_Cvar_Set ( "char_color_red", "255" );			//standard colors
			trap_Cvar_Set ( "char_color_green", "255" );
			trap_Cvar_Set ( "char_color_blue", "255" );
		}
	} 
	else if (feederID == FEEDER_MOVES) 
	{
		itemDef_t *item;
		menuDef_t *menu;
		modelDef_t *modelPtr;

		menu = Menus_FindByName("rulesMenu_moves");

		if (menu)
		{
			item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "character");
			if (item)
			{
				modelPtr = (modelDef_t*)item->typeData;
				if (modelPtr)
				{
					char modelPath[MAX_QPATH];
					int animRunLength;

					ItemParse_model_g2anim_go( item,  datapadMoveData[uiInfo.movesTitleIndex][index].anim );

					Com_sprintf( modelPath, sizeof( modelPath ), "models/players/%s/model.glm", UI_Cvar_VariableString ( "ui_char_model" ) );
					ItemParse_asset_model_go( item, modelPath, &animRunLength );
					UI_UpdateCharacterSkin();

					uiInfo.moveAnimTime = uiInfo.uiDC.realTime + animRunLength;

					if (datapadMoveData[uiInfo.movesTitleIndex][index].anim)
					{

						// Play sound for anim
						if (datapadMoveData[uiInfo.movesTitleIndex][index].sound == MDS_FORCE_JUMP)
						{
							trap_S_StartLocalSound( uiInfo.uiDC.Assets.moveJumpSound, CHAN_LOCAL );
						}
						else if (datapadMoveData[uiInfo.movesTitleIndex][index].sound == MDS_ROLL)
						{
							trap_S_StartLocalSound( uiInfo.uiDC.Assets.moveRollSound, CHAN_LOCAL );
						}
						else if (datapadMoveData[uiInfo.movesTitleIndex][index].sound == MDS_SABER)
						{
							// Randomly choose one sound
							int soundI = Q_irand( 1, 6 );
							sfxHandle_t *soundPtr;
							soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound1;
							if (soundI == 2)
							{
								soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound2;
							}
							else if (soundI == 3)
							{
								soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound3;
							}
							else if (soundI == 4)
							{
								soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound4;
							}
							else if (soundI == 5)
							{
								soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound5;
							}
							else if (soundI == 6)
							{
								soundPtr = &uiInfo.uiDC.Assets.datapadmoveSaberSound6;
							}

							trap_S_StartLocalSound( *soundPtr, CHAN_LOCAL );
						}

						if (datapadMoveData[uiInfo.movesTitleIndex][index].desc)
						{
							trap_Cvar_Set( "ui_move_desc", datapadMoveData[uiInfo.movesTitleIndex][index].desc);
						}
					}
					UI_SaberAttachToChar( item );
				}
			}
		}
	} 
	else if (feederID == FEEDER_MOVES_TITLES) 
	{
		itemDef_t *item;
		menuDef_t *menu;
		modelDef_t *modelPtr;

		uiInfo.movesTitleIndex = index;
		uiInfo.movesBaseAnim = datapadMoveTitleBaseAnims[uiInfo.movesTitleIndex];
		menu = Menus_FindByName("rulesMenu_moves");

		if (menu)
		{
			item = (itemDef_t *) Menu_FindItemByName((menuDef_t *) menu, "character");
			if (item)
			{
				modelPtr = (modelDef_t*)item->typeData;
				if (modelPtr)
				{
					char modelPath[MAX_QPATH];
					int	animRunLength;

					uiInfo.movesBaseAnim = datapadMoveTitleBaseAnims[uiInfo.movesTitleIndex];
					ItemParse_model_g2anim_go( item,  uiInfo.movesBaseAnim );

					Com_sprintf( modelPath, sizeof( modelPath ), "models/players/%s/model.glm", UI_Cvar_VariableString ( "ui_char_model" ) );
					ItemParse_asset_model_go( item, modelPath, &animRunLength );

					UI_UpdateCharacterSkin();

				}
			}
		}
	}
	else if (feederID == FEEDER_SIEGE_TEAM1)
	{
		if (!g_siegedFeederForcedSet)
		{
			g_UIGloballySelectedSiegeClass = UI_SiegeClassNum(siegeTeam1->classes[index]);
			trap_Cvar_Set("ui_classDesc", g_UIClassDescriptions[g_UIGloballySelectedSiegeClass].desc);

			//g_siegedFeederForcedSet = 1;
			//Menu_SetFeederSelection(NULL, FEEDER_SIEGE_TEAM2, -1, NULL);

			UI_SiegeSetCvarsForClass(siegeTeam1->classes[index]);
		}
		g_siegedFeederForcedSet = 0;
	}
	else if (feederID == FEEDER_SIEGE_TEAM2)
	{
		if (!g_siegedFeederForcedSet)
		{
			g_UIGloballySelectedSiegeClass = UI_SiegeClassNum(siegeTeam2->classes[index]);
			trap_Cvar_Set("ui_classDesc", g_UIClassDescriptions[g_UIGloballySelectedSiegeClass].desc);

			//g_siegedFeederForcedSet = 1;
			//Menu_SetFeederSelection(NULL, FEEDER_SIEGE_TEAM2, -1, NULL);

			UI_SiegeSetCvarsForClass(siegeTeam2->classes[index]);
		}
		g_siegedFeederForcedSet = 0;
	}
	else if (feederID == FEEDER_FORCECFG) 
	{
		int newindex = index;

		if (uiForceSide == FORCE_LIGHTSIDE)
		{
			newindex += uiInfo.forceConfigLightIndexBegin;
			if (newindex >= uiInfo.forceConfigCount)
			{
				return qfalse;
			}
		}
		else
		{ //else dark
			newindex += uiInfo.forceConfigDarkIndexBegin;
			if (newindex >= uiInfo.forceConfigCount || newindex > uiInfo.forceConfigLightIndexBegin)
			{ //dark gets read in before light
				return qfalse;
			}
		}

		if (index >= 0 && index < uiInfo.forceConfigCount) 
		{
				UI_ForceConfigHandle(uiInfo.forceConfigSelected, index);
				uiInfo.forceConfigSelected = index;
		}
	} 
	else if (feederID == FEEDER_MAPS || feederID == FEEDER_ALLMAPS) 
	{
		int actual, map;
		const char *checkValid = NULL;

		map = (feederID == FEEDER_ALLMAPS) ? ui_currentNetMap.integer : ui_currentMap.integer;
		if (uiInfo.mapList[map].cinematic >= 0) {
		  trap_CIN_StopCinematic(uiInfo.mapList[map].cinematic);
		  uiInfo.mapList[map].cinematic = -1;
		}
		checkValid = UI_SelectedMap(index, &actual);

		if (!checkValid || !checkValid[0])
		{ //this isn't a valid map to select, so reselect the current
			index = ui_mapIndex.integer;
			UI_SelectedMap(index, &actual);
		}

		trap_Cvar_Set("ui_mapIndex", va("%d", index));
		gUISelectedMap = index;
		ui_mapIndex.integer = index;

		if (feederID == FEEDER_MAPS) {
			ui_currentMap.integer = actual;
			trap_Cvar_Set("ui_currentMap", va("%d", actual));
		uiInfo.mapList[ui_currentMap.integer].cinematic = trap_CIN_PlayCinematic(va("%s.roq", uiInfo.mapList[ui_currentMap.integer].mapLoadName), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
			UI_LoadBestScores(uiInfo.mapList[ui_currentMap.integer].mapLoadName, GT_SINGLEPLAYER);
			//trap_Cvar_Set("ui_opponentModel", uiInfo.mapList[ui_currentMap.integer].opponentName);
			//updateOpponentModel = qtrue;
		} else {
			ui_currentNetMap.integer = actual;
			trap_Cvar_Set("ui_currentNetMap", va("%d", actual));
		uiInfo.mapList[ui_currentNetMap.integer].cinematic = trap_CIN_PlayCinematic(va("%s.roq", uiInfo.mapList[ui_currentNetMap.integer].mapLoadName), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
		}

	} else if (feederID == FEEDER_SERVERS) {
		const char *mapName = NULL;
		uiInfo.serverStatus.currentServer = index;
		trap_LAN_GetServerInfo(ui_netSource.integer, uiInfo.serverStatus.displayServers[index], info, MAX_STRING_CHARS);
		uiInfo.serverStatus.currentServerPreview = trap_R_RegisterShaderNoMip(va("levelshots/%s", Info_ValueForKey(info, "mapname")));
		if (uiInfo.serverStatus.currentServerCinematic >= 0) {
		  trap_CIN_StopCinematic(uiInfo.serverStatus.currentServerCinematic);
			uiInfo.serverStatus.currentServerCinematic = -1;
		}
		mapName = Info_ValueForKey(info, "mapname");
		if (mapName && *mapName) {
			uiInfo.serverStatus.currentServerCinematic = trap_CIN_PlayCinematic(va("%s.roq", mapName), 0, 0, 0, 0, (CIN_loop | CIN_silent) );
		}
	} else if (feederID == FEEDER_SERVERSTATUS) {
		//
	} else if (feederID == FEEDER_FINDPLAYER) {
	  uiInfo.currentFoundPlayerServer = index;
	  //
	  if ( index < uiInfo.numFoundPlayerServers-1) {
			// build a new server status for this server
			Q_strncpyz(uiInfo.serverStatusAddress, uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer], sizeof(uiInfo.serverStatusAddress));
			Menu_SetFeederSelection(NULL, FEEDER_SERVERSTATUS, 0, NULL);
			UI_BuildServerStatus(qtrue);
	  }
	} else if (feederID == FEEDER_PLAYER_LIST) {
		uiInfo.playerIndex = index;
	} else if (feederID == FEEDER_ALLBOTS) {
		uiInfo.botIndex = index;
	} else if (feederID == FEEDER_TEAM_LIST) {
		uiInfo.teamIndex = index;
	} else if (feederID == FEEDER_MODS) {
		uiInfo.modIndex = index;
	} else if (feederID == FEEDER_CINEMATICS) {
		uiInfo.movieIndex = index;
		if (uiInfo.previewMovie >= 0) {
		  trap_CIN_StopCinematic(uiInfo.previewMovie);
		}
		uiInfo.previewMovie = -1;
	} else if (feederID == FEEDER_DEMOS) {
		uiInfo.demoIndex = index;
	}
	else if (feederID == FEEDER_COLORCHOICES) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorCount)
		{
			Item_RunScript(item, uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].ColorActionText[index]);
		}
	}
	else if (feederID == FEEDER_PLAYER_SKIN_HEAD) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadCount)
		{
			trap_Cvar_Set("ui_char_skin_head", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinHeadNames[index]);
		}
	} 
	else if (feederID == FEEDER_PLAYER_SKIN_TORSO) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoCount)
		{
			trap_Cvar_Set("ui_char_skin_torso", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinTorsoNames[index]);
		}
	} 
	else if (feederID == FEEDER_PLAYER_SKIN_LEGS) 
	{
		if (index >= 0 && index < uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegCount)
		{
			trap_Cvar_Set("ui_char_skin_legs", uiInfo.playerSpecies[uiInfo.playerSpeciesIndex].SkinLegNames[index]);
		}
	} 
	else if (feederID == FEEDER_PLAYER_SPECIES) 
	{
		uiInfo.playerSpeciesIndex = index;
	} 
	else if (feederID == FEEDER_LANGUAGES) 
	{
		uiInfo.languageCountIndex = index;
	} 
	else if (  feederID == FEEDER_SIEGE_BASE_CLASS )
	{
		int team,baseClass; 

		team = (int)trap_Cvar_VariableValue("ui_team");
		//[SIEGECVARFIX]
		baseClass = (int)siege_Cvar_VariableValue("ui_siege_class");
		//baseClass = (int)trap_Cvar_VariableValue("ui_siege_class");
		//[/SIEGECVARFIX]

		UI_UpdateCvarsForClass(team, baseClass, index);
	}
	else if (feederID == FEEDER_SIEGE_CLASS_WEAPONS) 
	{
//		trap_Cvar_VariableStringBuffer( va("ui_class_weapondesc%i", index), info, sizeof(info) );
//		trap_Cvar_Set( "ui_itemforceinvdesc", info );
	} 
	else if (feederID == FEEDER_SIEGE_CLASS_INVENTORY) 
	{
//		trap_Cvar_VariableStringBuffer( va("ui_class_itemdesc%i", index), info, sizeof(info) );
//		trap_Cvar_Set( "ui_itemforceinvdesc", info );
	} 
	else if (feederID == FEEDER_SIEGE_CLASS_FORCE) 
	{
		int i;
//		int validCnt = 0;

		//[SIEGECVARFIX]
		siege_Cvar_VariableStringBuffer( va("ui_class_power%i", index), info, sizeof(info) );
		//trap_Cvar_VariableStringBuffer( va("ui_class_power%i", index), info, sizeof(info) );
		//[/SIEGECVARFIX]

		//count them up
		for (i=0;i< NUM_FORCE_POWERS;i++)
		{
			if (!strcmp(HolocronIcons[i],info))
			{
				trap_Cvar_Set( "ui_itemforceinvdesc", forcepowerDesc[i] );
			}
		}
	} 

	return qtrue;
}


static qboolean GameType_Parse(char **p, qboolean join) {
	char *token;
	gameTypeInfo entry;
	int *count = join ? &uiInfo.numJoinGameTypes : &uiInfo.numGameTypes;
	gameTypeInfo *list = join ? uiInfo.joinGameTypes : uiInfo.gameTypes;

	token = COM_ParseExt((const char **)p, qtrue);
	if (token[0] != '{') {
		return qfalse;
	}
	*count = 0;
	while (1) {
		token = COM_ParseExt((const char **)p, qtrue);
		if (!Q_stricmp(token, "}")) {
			return qtrue;
		}
		if (token[0] != '{') {
			return qfalse;
		}
		if (!String_Parse(p, &entry.gameType) || !Int_Parse(p, &entry.gtEnum)) {
			return qfalse;
		}
		token = COM_ParseExt((const char **)p, qtrue);
		if (token[0] != '}') {
			return qfalse;
		}
		/* Singleplayer is exclusive to Singleplayer > New Game. */
		if ((entry.gtEnum >= GT_FFA && entry.gtEnum <= GT_CTY) ||
			(join && entry.gtEnum == -1)) {
			if (*count < MAX_GAMETYPES) {
				list[(*count)++] = entry;
			}
		}
	}
}

static qboolean MapList_Parse(char **p) {
	char *token;

	token = COM_ParseExt((const char **)p, qtrue);

	if (token[0] != '{') {
		return qfalse;
	}

	uiInfo.mapCount = 0;

	while ( 1 ) {
		token = COM_ParseExt((const char **)p, qtrue);

		if (Q_stricmp(token, "}") == 0) {
			return qtrue;
		}

		if ( !token || token[0] == 0 ) {
			return qfalse;
		}

		if (token[0] == '{') {
			if (uiInfo.mapCount >= MAX_MAPS) {
				Com_Printf("Too many maps in gameinfo.\n");
				return qfalse;
			}
			if (!String_Parse(p, &uiInfo.mapList[uiInfo.mapCount].mapName) || !String_Parse(p, &uiInfo.mapList[uiInfo.mapCount].mapLoadName) 
				||!Int_Parse(p, &uiInfo.mapList[uiInfo.mapCount].teamMembers) ) {
				return qfalse;
			}

			if (!String_Parse(p, &uiInfo.mapList[uiInfo.mapCount].opponentName)) {
				return qfalse;
			}

			uiInfo.mapList[uiInfo.mapCount].typeBits = 0;

			while (1) {
				int gtEnum;
				token = COM_ParseExt((const char **)p, qtrue);
				if (!Q_stricmp(token, "}")) {
					break;
				}
				if (!UI_ParseGameTypeEnum(token, &gtEnum) ||
					!Int_Parse(p, &uiInfo.mapList[uiInfo.mapCount].timeToBeat[gtEnum])) {
					return qfalse;
				}
				uiInfo.mapList[uiInfo.mapCount].typeBits |= (1 << gtEnum);
			}

			//mapList[mapCount].imageName = String_Alloc(va("levelshots/%s", mapList[mapCount].mapLoadName));
			//if (uiInfo.mapCount == 0) {
			  // only load the first cinematic, selection loads the others
  			//  uiInfo.mapList[uiInfo.mapCount].cinematic = trap_CIN_PlayCinematic(va("%s.roq",uiInfo.mapList[uiInfo.mapCount].mapLoadName), qfalse, qfalse, qtrue, 0, 0, 0, 0);
			//}
  		uiInfo.mapList[uiInfo.mapCount].cinematic = -1;
			uiInfo.mapList[uiInfo.mapCount].levelShot = trap_R_RegisterShaderNoMip(va("levelshots/%s_small", uiInfo.mapList[uiInfo.mapCount].mapLoadName));

			uiInfo.mapCount++;
		}
	}
	return qfalse;
}

static void UI_ParseGameInfo(const char *teamFile) {
	char	*token;
	char *p;
	char *buff = NULL;
	//int mode = 0; TTimo: unused

	buff = GetMenuBuffer(teamFile);
	if (!buff) {
		return;
	}

	p = buff;

	while ( 1 ) {
		token = COM_ParseExt( (const char **)(&p), qtrue );
		if( !token || token[0] == 0 || token[0] == '}') {
			break;
		}

		if ( Q_stricmp( token, "}" ) == 0 ) {
			break;
		}

		if (Q_stricmp(token, "gametypes") == 0) {

			if (GameType_Parse(&p, qfalse)) {
				continue;
			} else {
				break;
			}
		}

		if (Q_stricmp(token, "joingametypes") == 0) {

			if (GameType_Parse(&p, qtrue)) {
				continue;
			} else {
				break;
			}
		}

		if (Q_stricmp(token, "maps") == 0) {
			// start a new menu
			MapList_Parse(&p);
		}

	}
	if (ui_gameType.integer < 0 || ui_gameType.integer >= uiInfo.numGameTypes) {
		ui_gameType.integer = 0;
		trap_Cvar_Set("ui_gametype", "0");
	}
	if (ui_netGameType.integer < 0 || ui_netGameType.integer >= uiInfo.numGameTypes) {
		ui_netGameType.integer = 0;
		trap_Cvar_Set("ui_netGametype", "0");
	}
	if (ui_joinGameType.integer < 0 || ui_joinGameType.integer >= uiInfo.numJoinGameTypes) {
		ui_joinGameType.integer = 0;
		trap_Cvar_Set("ui_joinGametype", "0");
	}

}

static void UI_Pause(qboolean b) {
	if (b) {
		// pause the game and set the ui keycatcher
	  UI_RequestMenuPause(qtrue);
		trap_Key_SetCatcher( KEYCATCH_UI );
	} else {
		// unpause the game and clear the ui keycatcher
		trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
		trap_Key_ClearStates();
		UI_RequestMenuPause(qfalse);
	}
}

static int UI_PlayCinematic(const char *name, float x, float y, float w, float h) {
  return trap_CIN_PlayCinematic(name, x, y, w, h, (CIN_loop | CIN_silent));
}

static void UI_StopCinematic(int handle) {
	if (handle >= 0) {
	  trap_CIN_StopCinematic(handle);
	} else {
		handle = abs(handle);
		if (handle == UI_MAPCINEMATIC) {
			if (uiInfo.mapList[ui_currentMap.integer].cinematic >= 0) {
			  trap_CIN_StopCinematic(uiInfo.mapList[ui_currentMap.integer].cinematic);
			  uiInfo.mapList[ui_currentMap.integer].cinematic = -1;
			}
		} else if (handle == UI_NETMAPCINEMATIC) {
			if (uiInfo.serverStatus.currentServerCinematic >= 0) {
			  trap_CIN_StopCinematic(uiInfo.serverStatus.currentServerCinematic);
				uiInfo.serverStatus.currentServerCinematic = -1;
			}
		} else if (handle == UI_CLANCINEMATIC) {
		  int i = UI_TeamIndexFromName(UI_Cvar_VariableString("ui_teamName"));
		  if (i >= 0 && i < uiInfo.teamCount) {
				if (uiInfo.teamList[i].cinematic >= 0) {
				  trap_CIN_StopCinematic(uiInfo.teamList[i].cinematic);
					uiInfo.teamList[i].cinematic = -1;
				}
			}
		}
	}
}

static void UI_DrawCinematic(int handle, float x, float y, float w, float h) {
	trap_CIN_SetExtents(handle, x, y, w, h);
  trap_CIN_DrawCinematic(handle);
}

static void UI_RunCinematicFrame(int handle) {
  trap_CIN_RunCinematic(handle);
}


/*
=================
UI_LoadForceConfig_List
=================
Looks in the directory for force config files (.fcf) and loads the name in
*/
void UI_LoadForceConfig_List( void )
{
	int			numfiles = 0;
	char		filelist[2048];
	char		configname[128];
	char		*fileptr = NULL;
	int			j = 0;
	int			filelen = 0;
	qboolean	lightSearch = qfalse;

	uiInfo.forceConfigCount = 0;
	Com_sprintf( uiInfo.forceConfigNames[uiInfo.forceConfigCount], sizeof(uiInfo.forceConfigNames[uiInfo.forceConfigCount]), "Custom");
	uiInfo.forceConfigCount++;
	//Always reserve index 0 as the "custom" config

nextSearch:
	if (lightSearch)
	{ //search light side folder
		numfiles = trap_FS_GetFileList("forcecfg/light", "fcf", filelist, 2048 );
		uiInfo.forceConfigLightIndexBegin = uiInfo.forceConfigCount-1;
	}
	else
	{ //search dark side folder
		numfiles = trap_FS_GetFileList("forcecfg/dark", "fcf", filelist, 2048 );
		uiInfo.forceConfigDarkIndexBegin = uiInfo.forceConfigCount-1;
	}

	fileptr = filelist;

	for (j=0; j<numfiles && uiInfo.forceConfigCount < MAX_FORCE_CONFIGS;j++,fileptr+=filelen+1)
	{
		filelen = strlen(fileptr);
		COM_StripExtension(fileptr, configname);

		if (lightSearch)
		{
			uiInfo.forceConfigSide[uiInfo.forceConfigCount] = qtrue; //light side config
		}
		else
		{
			uiInfo.forceConfigSide[uiInfo.forceConfigCount] = qfalse; //dark side config
		}

		Com_sprintf( uiInfo.forceConfigNames[uiInfo.forceConfigCount], sizeof(uiInfo.forceConfigNames[uiInfo.forceConfigCount]), configname);
		uiInfo.forceConfigCount++;
	}

	if (!lightSearch)
	{
		lightSearch = qtrue;
		goto nextSearch;
	}
}


/*
=================
bIsImageFile
builds path and scans for valid image extentions
=================
*/
static qboolean bIsImageFile(const char* dirptr, const char* skinname)
{
	char fpath[MAX_QPATH];
	int f;
	Com_sprintf(fpath, MAX_QPATH, "models/players/%s/icon_%s.jpg", dirptr, skinname);
	trap_FS_FOpenFile(fpath, &f, FS_READ);
#if defined(_DEBUG)
	if (!f)
	{ //not there, try png
		Com_sprintf(fpath, MAX_QPATH, "models/players/%s/icon_%s.png", dirptr, skinname);
		trap_FS_FOpenFile(fpath, &f, FS_READ);
	}
	if (!f)
	{ //not there, try tga
		Com_sprintf(fpath, MAX_QPATH, "models/players/%s/icon_%s.tga", dirptr, skinname);
		trap_FS_FOpenFile(fpath, &f, FS_READ);
	}
#endif
	if (f) 
	{
		trap_FS_FCloseFile(f);
		return qtrue;
	}

	return qfalse;
}


static void UI_AddSkinToFaction(const char *skin, int faction)
{
	int i;

	if (!skin || !skin[0] || faction < 0 || faction >= OBP_SKIN_FACTION_ALL)
	{
		return;
	}

	for (i = 0; i < uiInfo.q3HeadCount; i++)
	{
		if (!Q_stricmp(uiInfo.q3HeadNames[i], skin))
		{
			uiQ3HeadFactionBits[i] |= (1u << faction);
			uiSkinFactionAvailable[faction] = qtrue;
			return;
		}
	}
}

static void UI_LoadSkinFactionFile(int faction)
{
	fileHandle_t f;
	int len;
	char path[MAX_QPATH];
	char *buffer;
	const char *token;
	const char *p;

	if (faction < 0 || faction >= OBP_SKIN_FACTION_ALL)
	{
		return;
	}

	Com_sprintf(path, sizeof(path), "models/factionskins/%s.txt", obpSkinFactions[faction].tag);
	len = trap_FS_FOpenFile(path, &f, FS_READ);
	if (!f || len <= 0)
	{
		return;
	}

	UI_AllocMem((void **)&buffer, len + 1);
	if (!buffer)
	{
		trap_FS_FCloseFile(f);
		return;
	}

	trap_FS_Read(buffer, len, f);
	trap_FS_FCloseFile(f);
	buffer[len] = '\0';

	p = buffer;
	COM_BeginParseSession(path);
	while (p)
	{
		token = COM_ParseExt(&p, qtrue);
		if (!token || !token[0])
		{
			break;
		}

		UI_AddSkinToFaction(token, faction);
	}

	UI_FreeMem(buffer);
}

static void UI_BuildSkinFactionTable(void)
{
	int i;

	memset(uiQ3HeadFactionBits, 0, sizeof(uiQ3HeadFactionBits));
	memset(uiSkinFactionAvailable, 0, sizeof(uiSkinFactionAvailable));

	for (i = 0; i < OBP_SKIN_FACTION_ALL; i++)
	{
		UI_LoadSkinFactionFile(i);
	}

	uiSkinFactionAvailable[OBP_SKIN_FACTION_ALL] = UI_SkinFactionHasSkins(OBP_SKIN_FACTION_ALL);
	UI_EnsureValidSkinFaction();
}

/*
=================
PlayerModel_BuildList
=================
*/
static void UI_BuildQ3Model_List(void)
{
    int numdirs;
    int numfiles;
    char* dirlist;
    char* filelist;
    char skinname[64];
    char* dirptr;
    char* fileptr;
    char* check;
    int i;
    int j, k, p, s;
    int dirlen;
    int filelen;

    // Use UI_AllocMem instead of malloc
    UI_AllocMem((void**)&dirlist, 8192);
    UI_AllocMem((void**)&filelist, 8192);

if (!dirlist || !filelist) {
    if (dirlist) {
        UI_FreeMem(dirlist);
    }
    if (filelist) {
        UI_FreeMem(filelist);
    }
    return;
}

    uiInfo.q3HeadCount = 0;

    // iterate directory of all player models
    numdirs = trap_FS_GetFileList("models/players", "/", dirlist, 8192);
    dirptr = dirlist;
    for (i = 0; i < numdirs && uiInfo.q3HeadCount < MAX_Q3PLAYERMODELS; i++, dirptr += dirlen + 1)
    {
        dirlen = strlen(dirptr);

        if (dirlen && dirptr[dirlen - 1] == '/')
            dirptr[dirlen - 1] = '\0';

        if (!strcmp(dirptr, ".") || !strcmp(dirptr, ".."))
            continue;

        numfiles = trap_FS_GetFileList(va("models/players/%s", dirptr), "skin", filelist, 8192);
        fileptr = filelist;
        for (j = 0; j < numfiles && uiInfo.q3HeadCount < MAX_Q3PLAYERMODELS; j++, fileptr += filelen + 1)
        {
            int skinLen = 0;

            filelen = strlen(fileptr);

            COM_StripExtension(fileptr, skinname);

            skinLen = strlen(skinname);
            k = 0;
            while (k < skinLen && skinname[k] && skinname[k] != '_')
            {
                k++;
            }
            if (skinname[k] == '_')
            {
                p = 0;

                while (skinname[k])
                {
                    skinname[p] = skinname[k];
                    k++;
                    p++;
                }
                skinname[p] = '\0';
            }

            check = &skinname[1];
            if (bIsImageFile(dirptr, check))
            {
                qboolean iconExists = qfalse;

                if (skinname[0] == '_')
                {
                    skinname[0] = '/';
                }

                s = 0;

                while (s < uiInfo.q3HeadCount)
                {
                    if (!Q_stricmp(va("%s%s", dirptr, skinname), uiInfo.q3HeadNames[s]))
                    {
                        iconExists = qtrue;
                        break;
                    }
                    s++;
                }

                if (iconExists)
                {
                    continue;
                }

                Com_sprintf(uiInfo.q3HeadNames[uiInfo.q3HeadCount], sizeof(uiInfo.q3HeadNames[uiInfo.q3HeadCount]), va("%s%s", dirptr, skinname));
                uiInfo.q3HeadIcons[uiInfo.q3HeadCount++] = 0;
            }

            if (uiInfo.q3HeadCount >= MAX_Q3PLAYERMODELS)
            {
                UI_BuildSkinFactionTable();
                UI_FreeMem(dirlist);  // Use UI_FreeMem instead of free
                UI_FreeMem(filelist); // Use UI_FreeMem instead of free
                return;
            }
        }
    }

    UI_BuildSkinFactionTable();

    // Use UI_FreeMem instead of free
    UI_FreeMem(dirlist);
    UI_FreeMem(filelist);
}



void UI_SiegeInit(void)
{
	//[SIEGECVARFIX]
	int i;

	//used to minimize cvar usage
	for(i=0;i<256;i++) 
	{  
		ui_siegeStruct[i] = 0;
	}
	 
	trap_Cvar_Set( "ui_siegeInfo", va("%p",ui_siegeStruct) );
	//[/SIEGECVARFIX]

	//Load the player class types
	BG_SiegeLoadClasses(g_UIClassDescriptions);

	if (!bgNumSiegeClasses)
	{ //We didn't find any?!
		Com_Error(ERR_DROP, "Couldn't find any player classes for Siege");
	}

	//Now load the teams since we have class data.
	BG_SiegeLoadTeams();

	if (!bgNumSiegeTeams)
	{ //React same as with classes.
		Com_Error(ERR_DROP, "Couldn't find any player teams for Siege");
	}
}

/*
=================
UI_ParseColorData
=================
*/
//static qboolean UI_ParseColorData(char* buf, playerSpeciesInfo_t &species)
static qboolean UI_ParseColorData(char* buf, playerSpeciesInfo_t *species,char*	file)
{
	const char	*token;
	const char	*p;

	p = buf;
	COM_BeginParseSession(file);
	species->ColorCount = 0;

	while ( p )
	{
		token = COM_ParseExt( &p, qtrue );	//looking for the shader
		if ( token[0] == 0 )
		{
			return species->ColorCount;
		}
		Q_strncpyz( species->ColorShader[species->ColorCount], token, sizeof(species->ColorShader[0]) );

		token = COM_ParseExt( &p, qtrue );	//looking for action block {
		if ( token[0] != '{' )
		{
			return qfalse;
		}

		assert(!species->ColorActionText[species->ColorCount][0]);
		token = COM_ParseExt( &p, qtrue );	//looking for action commands
		while (token[0] != '}')
		{
			if ( token[0] == 0)
			{	//EOF
				return qfalse;
			}
			assert(species->ColorCount < sizeof(species->ColorActionText)/sizeof(species->ColorActionText[0]) );
			Q_strcat(species->ColorActionText[species->ColorCount], sizeof(species->ColorActionText[0]), token);
			Q_strcat(species->ColorActionText[species->ColorCount], sizeof(species->ColorActionText[0]), " ");
			token = COM_ParseExt( &p, qtrue );	//looking for action commands or final }
		}
		species->ColorCount++;	//next color please
	}
	return qtrue;//never get here
}

/*
=================
UI_BuildPlayerModel_List
=================
*/
static void UI_BuildPlayerModel_List(qboolean inGameLoad)
{
    int numdirs;
    char* dirlist;
    UI_AllocMem((void**)&dirlist, 8192);  // Using UI_AllocMem instead of malloc
    if (!dirlist) {
        Com_Error(ERR_FATAL, "UI_BuildPlayerModel_List: malloc failed for dirlist");
        return;
    }

    char* dirptr;
    int dirlen;
    int i;
    int j;

    uiInfo.playerSpeciesCount = 0;
    uiInfo.playerSpeciesIndex = 0;
    memset(uiInfo.playerSpecies, 0, sizeof(uiInfo.playerSpecies));

    // iterate directory of all player models
    numdirs = trap_FS_GetFileList("models/players", "/", dirlist, 8192);
    dirptr = dirlist;
    for (i = 0; i < numdirs; i++, dirptr += dirlen + 1)
    {
        char* filelist;
        char* buffer;
        char* fpath;

        UI_AllocMem((void**)&filelist, 8192);  // Using UI_AllocMem instead of malloc
        UI_AllocMem((void**)&buffer, 8192);   // Using UI_AllocMem instead of malloc
        UI_AllocMem((void**)&fpath, 8192);    // Using UI_AllocMem instead of malloc

        if (!filelist || !buffer || !fpath) {
            Com_Error(ERR_FATAL, "UI_BuildPlayerModel_List: malloc failed");
            UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
            UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
            UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
            UI_FreeMem(dirlist);   // Using UI_FreeMem instead of free
            return;
        }

        int filelen;
        int f = 0;

        dirlen = strlen(dirptr);

        if (dirlen)
        {
            if (dirptr[dirlen - 1] == '/')
                dirptr[dirlen - 1] = '\0';
        }
        else
        {
            UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
            UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
            UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
            continue;
        }

        if (!strcmp(dirptr, ".") || !strcmp(dirptr, ".."))
        {
            UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
            UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
            UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
            continue;
        }

        Com_sprintf(fpath, 8192, "models/players/%s/PlayerChoice.txt", dirptr);
        filelen = trap_FS_FOpenFile(fpath, &f, FS_READ);

        if (f)
        {
            char skinname[64];
            int numfiles;
            int iSkinParts = 0;

            trap_FS_Read(buffer, filelen, f);
            trap_FS_FCloseFile(f);
            buffer[filelen] = 0; // ensure trailing NULL

            // record this species
            Q_strncpyz(uiInfo.playerSpecies[uiInfo.playerSpeciesCount].Name, dirptr, sizeof(uiInfo.playerSpecies[0].Name));

            if (!UI_ParseColorData(buffer, &uiInfo.playerSpecies[uiInfo.playerSpeciesCount], fpath))
            {
                Com_Printf(S_COLOR_RED "UI_BuildPlayerModel_List: Errors parsing '%s'\n", fpath);
            }

            numfiles = trap_FS_GetFileList(va("models/players/%s", dirptr), ".skin", filelist, 8192);
            char* fileptr = filelist;
            for (j = 0; j < numfiles; j++, fileptr += strlen(fileptr) + 1)
            {
                if (trap_Cvar_VariableValue("fs_copyfiles") > 0)
                {
                    trap_FS_FOpenFile(va("models/players/%s/%s", dirptr, fileptr), &f, FS_READ);
                    if (f)
                        trap_FS_FCloseFile(f);
                }

                COM_StripExtension(fileptr, skinname);

                if (bIsImageFile(dirptr, skinname))
                {
                    if (Q_stricmpn(skinname, "head_", 5) == 0)
                    {
                        if (uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinHeadCount < MAX_PLAYERMODELS)
                        {
                            Q_strncpyz(uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinHeadNames[uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinHeadCount++],
                                skinname,
                                sizeof(uiInfo.playerSpecies[0].SkinHeadNames[0]));
                            iSkinParts |= 1 << 0;
                        }
                    }
                    else if (Q_stricmpn(skinname, "torso_", 6) == 0)
                    {
                        if (uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinTorsoCount < MAX_PLAYERMODELS)
                        {
                            Q_strncpyz(uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinTorsoNames[uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinTorsoCount++],
                                skinname,
                                sizeof(uiInfo.playerSpecies[0].SkinTorsoNames[0]));
                            iSkinParts |= 1 << 1;
                        }
                    }
                    else if (Q_stricmpn(skinname, "lower_", 6) == 0)
                    {
                        if (uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinLegCount < MAX_PLAYERMODELS)
                        {
                            Q_strncpyz(uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinLegNames[uiInfo.playerSpecies[uiInfo.playerSpeciesCount].SkinLegCount++],
                                skinname,
                                sizeof(uiInfo.playerSpecies[0].SkinLegNames[0]));
                            iSkinParts |= 1 << 2;
                        }
                    }
                }
            }
            if (iSkinParts != 7)
            {   // didn't get a skin for each, then skip this model.
                memset(&uiInfo.playerSpecies[uiInfo.playerSpeciesCount], 0, sizeof(uiInfo.playerSpecies[uiInfo.playerSpeciesCount])); //undo the colors
                UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
                UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
                UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
                continue;
            }
            uiInfo.playerSpeciesCount++;
            if (!inGameLoad && ui_PrecacheModels.integer)
            {
                int g2Model;
                void* ghoul2 = 0;
                Com_sprintf(fpath, 8192, "models/players/%s/model.glm", dirptr);
                g2Model = trap_G2API_InitGhoul2Model(&ghoul2, fpath, 0, 0, 0, 0, 0);
                if (g2Model >= 0)
                {
                    trap_G2API_CleanGhoul2Models(&ghoul2);
                }
            }
            if (uiInfo.playerSpeciesCount >= MAX_PLAYERMODELS)
            {
                UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
                UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
                UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
                break;
            }
        }

        UI_FreeMem(filelist);  // Using UI_FreeMem instead of free
        UI_FreeMem(buffer);    // Using UI_FreeMem instead of free
        UI_FreeMem(fpath);     // Using UI_FreeMem instead of free
    }

    UI_FreeMem(dirlist);  // Using UI_FreeMem instead of free
}





extern void BG_ResetAlloc(void);
/*
=================
UI_Init
=================
*/
void _UI_Init( qboolean inGameLoad ) {
	const char *menuSet;
	int start;
	//[CompileFix]
	//int i=0;
	//[/CompileFix]

	//register this freakin thing now
	vmCvar_t siegeTeamSwitch;
	trap_Cvar_Register(&siegeTeamSwitch, "g_siegeTeamSwitch", "1", CVAR_SERVERINFO|CVAR_ARCHIVE);
	BG_ResetAlloc();   // REQUIRED
	// Get the list of possible languages
	uiInfo.languageCount = trap_SP_GetNumLanguages();	// this does a dir scan, so use carefully

	uiInfo.inGameLoad = inGameLoad;

	//initialize all these cvars to "0"
	UI_SiegeSetCvarsForClass(NULL);

	UI_SiegeInit();

	/* Register cvars before rebuilding ranks. Fresh live maps clear archived
	 * manual choices before menus load; an in-map UI reload or saved game keeps
	 * its authoritative profile. Required rules are read from this server. */
	UI_RegisterCvars();
	trap_Cvar_Register(NULL, "ui_spServerSettingsSaved", "0", CVAR_INTERNAL);
	trap_Cvar_Register(NULL, "ui_spSavedMaxClients", "128", CVAR_INTERNAL);
	trap_Cvar_Register(NULL, "ui_spSavedBotMinPlayers", "0", CVAR_INTERNAL);
	trap_Cvar_Register(NULL, "ui_spSavedBotEnable", "1", CVAR_INTERNAL);
	if (!UI_InitMapLoadout(inGameLoad))
	{
		UI_UpdateForcePowers();
	}

	UI_InitMemory();

	// cache redundant calulations
	trap_GetGlconfig( &uiInfo.uiDC.glconfig );

	// for 640x480 virtualized screen
	uiInfo.uiDC.yscale = uiInfo.uiDC.glconfig.vidHeight * (1.0/480.0);
	uiInfo.uiDC.xscale = uiInfo.uiDC.glconfig.vidWidth * (1.0/640.0);
	if ( uiInfo.uiDC.glconfig.vidWidth * 480 > uiInfo.uiDC.glconfig.vidHeight * 640 ) {
		// wide screen
		uiInfo.uiDC.bias = 0.5 * ( uiInfo.uiDC.glconfig.vidWidth - ( uiInfo.uiDC.glconfig.vidHeight * (640.0/480.0) ) );
	}
	else {
		// no wide screen
		uiInfo.uiDC.bias = 0;
	}


  //UI_Load();
	uiInfo.uiDC.registerShaderNoMip = &trap_R_RegisterShaderNoMip;
	uiInfo.uiDC.setColor = &UI_SetColor;
	uiInfo.uiDC.drawHandlePic = &UI_DrawHandlePic;
	uiInfo.uiDC.drawStretchPic = &trap_R_DrawStretchPic;
	uiInfo.uiDC.drawText = &Text_Paint;
	uiInfo.uiDC.textWidth = &Text_Width;
	uiInfo.uiDC.textHeight = &Text_Height;
	uiInfo.uiDC.registerModel = &trap_R_RegisterModel;
	uiInfo.uiDC.modelBounds = &trap_R_ModelBounds;
	uiInfo.uiDC.fillRect = &UI_FillRect;
	uiInfo.uiDC.drawRect = &_UI_DrawRect;
	uiInfo.uiDC.drawSides = &_UI_DrawSides;
	uiInfo.uiDC.drawTopBottom = &_UI_DrawTopBottom;
	uiInfo.uiDC.clearScene = &trap_R_ClearScene;
	uiInfo.uiDC.drawSides = &_UI_DrawSides;
	uiInfo.uiDC.addRefEntityToScene = &trap_R_AddRefEntityToScene;
	uiInfo.uiDC.renderScene = &trap_R_RenderScene;
	uiInfo.uiDC.RegisterFont = &trap_R_RegisterFont;
	uiInfo.uiDC.Font_StrLenPixels = trap_R_Font_StrLenPixels;
	uiInfo.uiDC.Font_StrLenChars = trap_R_Font_StrLenChars;
	uiInfo.uiDC.Font_HeightPixels = trap_R_Font_HeightPixels;
	uiInfo.uiDC.Font_DrawString = trap_R_Font_DrawString;
	uiInfo.uiDC.Language_IsAsian = trap_Language_IsAsian;
	uiInfo.uiDC.Language_UsesSpaces = trap_Language_UsesSpaces;
	uiInfo.uiDC.AnyLanguage_ReadCharFromString = trap_AnyLanguage_ReadCharFromString;
	uiInfo.uiDC.ownerDrawItem = &UI_OwnerDraw;
	uiInfo.uiDC.getValue = &UI_GetValue;
	uiInfo.uiDC.ownerDrawVisible = &UI_OwnerDrawVisible;
	uiInfo.uiDC.runScript = &UI_RunMenuScript;
	uiInfo.uiDC.deferScript = &UI_DeferMenuScript;
	uiInfo.uiDC.getTeamColor = &UI_GetTeamColor;
	uiInfo.uiDC.setCVar = trap_Cvar_Set;
	uiInfo.uiDC.getCVarString = trap_Cvar_VariableStringBuffer;
	uiInfo.uiDC.getCVarValue = trap_Cvar_VariableValue;
	uiInfo.uiDC.drawTextWithCursor = &Text_PaintWithCursor;
	uiInfo.uiDC.setOverstrikeMode = &trap_Key_SetOverstrikeMode;
	uiInfo.uiDC.getOverstrikeMode = &trap_Key_GetOverstrikeMode;
	uiInfo.uiDC.startLocalSound = &trap_S_StartLocalSound;
	uiInfo.uiDC.ownerDrawHandleKey = &UI_OwnerDrawHandleKey;
	uiInfo.uiDC.feederCount = &UI_FeederCount;
	uiInfo.uiDC.feederItemImage = &UI_FeederItemImage;
	uiInfo.uiDC.feederItemText = &UI_FeederItemText;
	uiInfo.uiDC.feederSelection = &UI_FeederSelection;
	uiInfo.uiDC.setBinding = &trap_Key_SetBinding;
	uiInfo.uiDC.getBindingBuf = &trap_Key_GetBindingBuf;
	uiInfo.uiDC.keynumToStringBuf = &trap_Key_KeynumToStringBuf;
	uiInfo.uiDC.executeText = &trap_Cmd_ExecuteText;
	uiInfo.uiDC.Error = &Com_Error; 
	uiInfo.uiDC.Print = &Com_Printf; 
	uiInfo.uiDC.Pause = &UI_Pause;
	uiInfo.uiDC.ownerDrawWidth = &UI_OwnerDrawWidth;
	uiInfo.uiDC.registerSound = &trap_S_RegisterSound;
	uiInfo.uiDC.startBackgroundTrack = &trap_S_StartBackgroundTrack;
	uiInfo.uiDC.stopBackgroundTrack = &trap_S_StopBackgroundTrack;
	uiInfo.uiDC.playCinematic = &UI_PlayCinematic;
	uiInfo.uiDC.stopCinematic = &UI_StopCinematic;
	uiInfo.uiDC.drawCinematic = &UI_DrawCinematic;
	uiInfo.uiDC.runCinematicFrame = &UI_RunCinematicFrame;

	Init_Display(&uiInfo.uiDC);

	UI_BuildPlayerModel_List(inGameLoad);

	String_Init();
  
	uiInfo.uiDC.cursor	= trap_R_RegisterShaderNoMip( "menu/art/3_cursor2" );
	uiInfo.uiDC.whiteShader = trap_R_RegisterShaderNoMip( "white" );

	AssetCache();

	start = trap_Milliseconds();

  uiInfo.teamCount = 0;
  uiInfo.characterCount = 0;
  uiInfo.aliasCount = 0;

	UI_ParseGameInfo("ui/jamp/gameinfo.txt");

	menuSet = UI_Cvar_VariableString("ui_menuFilesMP");
	if (menuSet == NULL || menuSet[0] == '\0') {
		menuSet = "ui/jampmenus.txt";
	}

	if (inGameLoad)
	{
		UI_LoadMenus("ui/jampingame.txt", qtrue);
	}
	else if (!ui_bypassMainMenuLoad.integer)
	{
		UI_LoadMenus(menuSet, qtrue);
	}
	
	trap_Cvar_Register(NULL, "ui_name", UI_Cvar_VariableString("name"), CVAR_INTERNAL );	//get this now, jic the menus change again trying to setName before getName

	Menus_CloseAll();

	trap_LAN_LoadCachedServers();
	UI_LoadBestScores(uiInfo.mapList[ui_currentMap.integer].mapLoadName, uiInfo.gameTypes[ui_gameType.integer].gtEnum);

	UI_BuildQ3Model_List();
	UI_LoadBots();

	UI_LoadForceConfig_List();

	UI_InitForceShaders();

	// sets defaults for ui temp cvars
	uiInfo.effectsColor = /*gamecodetoui[*/(int)trap_Cvar_VariableValue("color1");//-1];
	uiInfo.currentCrosshair = (int)trap_Cvar_VariableValue("cg_drawCrosshair");
	trap_Cvar_Set("ui_mousePitch", (trap_Cvar_VariableValue("m_pitch") >= 0) ? "0" : "1");
	trap_Cvar_Set("ui_mousePitchVeh", (trap_Cvar_VariableValue("m_pitchVeh") >= 0) ? "0" : "1");

	uiInfo.serverStatus.currentServerCinematic = -1;
	uiInfo.previewMovie = -1;

	trap_Cvar_Register(NULL, "debug_protocol", "", 0 );

	if (ui_netGameType.integer < 0 || ui_netGameType.integer >= uiInfo.numGameTypes) {
		ui_netGameType.integer = 0;
		trap_Cvar_Set("ui_netGameType", "0");
	}
	ui_actualNetGameType.integer = uiInfo.numGameTypes > 0 ?
		uiInfo.gameTypes[ui_netGameType.integer].gtEnum : GT_FFA;
	trap_Cvar_Set("ui_actualNetGameType", va("%d", ui_actualNetGameType.integer));
}

/*
=================
UI_KeyEvent
=================
*/
void _UI_KeyEvent( int key, qboolean down ) {

  if (Menu_Count() > 0) {
    menuDef_t *menu = Menu_GetFocused();
		if (menu) {
			if (key == A_ESCAPE && down && !Menus_AnyFullScreenVisible()) {
				if ((!Q_stricmp(menu->window.name, "missionfailed_menu") && UI_CampaignFailureActive()) ||
                    (!Q_stricmp(menu->window.name, "missioncomplete_menu") && UI_CampaignCompleteActive())) return;
				Menus_CloseAll();
                trap_Key_SetCatcher(trap_Key_GetCatcher() & ~KEYCATCH_UI);
                trap_Key_ClearStates();
                UI_RequestMenuPause(qfalse);
			} else {
				Menu_HandleKey(menu, key, down );
			}
		} else {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			UI_RequestMenuPause(qfalse);
		}
  }

  //if ((s > 0) && (s != menu_null_sound)) {
	//  trap_S_StartLocalSound( s, CHAN_LOCAL_SOUND );
  //}
}


/*
=================
UI_MouseEvent
=================
*/
void _UI_MouseEvent( int dx, int dy )
{
	// update mouse screen position
	uiInfo.uiDC.cursorx += dx;
	if (uiInfo.uiDC.cursorx < 0)
		uiInfo.uiDC.cursorx = 0;
	else if (uiInfo.uiDC.cursorx > SCREEN_WIDTH)
		uiInfo.uiDC.cursorx = SCREEN_WIDTH;

	uiInfo.uiDC.cursory += dy;
	if (uiInfo.uiDC.cursory < 0)
		uiInfo.uiDC.cursory = 0;
	else if (uiInfo.uiDC.cursory > SCREEN_HEIGHT)
		uiInfo.uiDC.cursory = SCREEN_HEIGHT;

  if (Menu_Count() > 0) {
    //menuDef_t *menu = Menu_GetFocused();
    //Menu_HandleMouseMove(menu, uiInfo.uiDC.cursorx, uiInfo.uiDC.cursory);
		Display_MouseMove(NULL, uiInfo.uiDC.cursorx, uiInfo.uiDC.cursory);
  }

}

void UI_LoadNonIngame() {
	const char *menuSet = UI_Cvar_VariableString("ui_menuFilesMP");
	if (menuSet == NULL || menuSet[0] == '\0') {
		menuSet = "ui/jampmenus.txt";
	}
	UI_LoadMenus(menuSet, qfalse);
	uiInfo.inGameLoad = qfalse;
}

void _UI_SetActiveMenu( uiMenuCommand_t menu ) {
	char buf[256];

	// this should be the ONLY way the menu system is brought up
	// enusure minumum menu data is cached
  if (Menu_Count() > 0) {
		vec3_t v;
		v[0] = v[1] = v[2] = 0;
	  switch ( menu ) {
	  case UIMENU_NONE:
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			UI_RequestMenuPause(qfalse);
			Menus_CloseAll();

		  return;
	  case UIMENU_MAIN:
		{
			qboolean active = qfalse;
			UI_RequestMenuPause(qfalse);

			//trap_Cvar_Set( "sv_killserver", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			//trap_S_StartLocalSound( trap_S_RegisterSound("sound/misc/menu_background.wav", qfalse) , CHAN_LOCAL_SOUND );
			//trap_S_StartBackgroundTrack("sound/misc/menu_background.wav", NULL);
			if (uiInfo.inGameLoad) 
			{
//				UI_LoadNonIngame();
			}
			
			Menus_CloseAll();
			Menus_ActivateByName("main");
			trap_Cvar_VariableStringBuffer("com_errorMessage", buf, sizeof(buf));
			
			if (buf[0]) 
			{
				if (!ui_singlePlayerActive.integer) 
				{
					Menus_ActivateByName("error_popmenu");
					active = qtrue;
				} 
				else 
				{
					trap_Cvar_Set("com_errorMessage", "");
				}
			}
			return;
		}

	  case UIMENU_TEAM:
			if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER) return;
			trap_Key_SetCatcher( KEYCATCH_UI );
      Menus_ActivateByName("team");
		  return;
	  case UIMENU_POSTGAME:
			UI_RequestMenuPause(qfalse);
			//trap_Cvar_Set( "sv_killserver", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			if (uiInfo.inGameLoad) {
//				UI_LoadNonIngame();
			}
			Menus_CloseAll();
			Menus_ActivateByName("endofgame");
		  //UI_ConfirmMenu( "Bad CD Key", NULL, NeedCDKeyAction );
		  return;
	  case UIMENU_INGAME:
			UI_BuildPlayerList();
		  UI_RequestMenuPause(qtrue);
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("ingame");
		  return;
	  case UIMENU_CAMPAIGN_OBJECTIVES:
			if (!BG_IsCooperativeGametype((int)trap_Cvar_VariableValue("g_gametype"))) return;
			UI_BuildPlayerList();
			UI_RequestMenuPause(qtrue);
			trap_Key_SetCatcher(KEYCATCH_UI);
			Menus_CloseAll();
			Menus_ActivateByName("ingame");
			Menus_ActivateByName("ingame_campaign_objectives");
			return;
	  case UIMENU_CAMPAIGN_FAILED:
			UI_OpenCampaignFailure();
			return;
	  case UIMENU_CAMPAIGN_COMPLETE:
			UI_OpenCampaignComplete();
			return;
	  case UIMENU_PLAYERCONFIG:
			UI_RequestMenuPause(qtrue);
			UI_PrepareCheckpointProfile();
			trap_Key_SetCatcher( KEYCATCH_UI );
			UI_BuildPlayerList();
			Menus_CloseAll();
			Menus_ActivateByName("ingame_player");
			UpdateForceUsed();
		  return;
	  case UIMENU_PLAYERFORCE:
			UI_RequestMenuPause(qtrue);
			trap_Key_SetCatcher( KEYCATCH_UI );
			UI_BuildPlayerList();
			Menus_CloseAll();
			Menus_ActivateByName("ingame_playerforce1");
			Menus_ActivateByName("ingame_playerforce2");
			UpdateForceUsed();
		  return;
	  case UIMENU_SIEGEMESSAGE:
		 // trap_Cvar_Set( "cl_paused", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("siege_popmenu");
		  return;
	  case UIMENU_SIEGEOBJECTIVES:
		 // trap_Cvar_Set( "cl_paused", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("ingame");
			Menus_ActivateByName("ingame_siegeobjectives");
			return;
	  case UIMENU_VOICECHAT:
		 // trap_Cvar_Set( "cl_paused", "1" );
			// No chatin non-siege games.
		 
		  	if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER ||
				!BG_IsTeamGametype((int)trap_Cvar_VariableValue("g_gametype")))
			{
				return;
			}
				 
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("ingame_voicechat");
			return;
	  case UIMENU_CLOSEALL:
			Menus_CloseAll();
			return;
	  case UIMENU_CLASSSEL:
			if (trap_Cvar_VariableValue("g_gametype") == GT_SINGLEPLAYER) return;
			UI_RequestMenuPause(qtrue);
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("ingame_siegeclass");
		  return;
		//[CoOp]
		case UIMENU_BRIEFING:
			trap_Cvar_VariableStringBuffer("ui_menubrief", buf, sizeof(buf) );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			if(!Menus_ActivateByName(buf))
			{//menu not loaded.  Try loading a .menu with the same name as this menu.
				UI_LoadSingleMenuFile(va("ui/%s.menu", buf));
				Menus_ActivateByName(buf);
			}
			return;
		//[/CoOp]
		//[Commander]
			/*
		case UIMENU_BUILDLIST:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_ActivateByName("commander_build");
		  return;
		  */
		//[/Commander]
	  }
  }
}

qboolean _UI_IsFullscreen( void ) {
	return Menus_AnyFullScreenVisible();
}



static connstate_t	lastConnState;
static char			lastLoadingText[MAX_INFO_VALUE];

static void UI_ReadableSize ( char *buf, int bufsize, int value )
{
	if (value > 1024*1024*1024 ) { // gigs
		Com_sprintf( buf, bufsize, "%d", value / (1024*1024*1024) );
		Com_sprintf( buf+strlen(buf), bufsize-strlen(buf), ".%02d GB", 
			(value % (1024*1024*1024))*100 / (1024*1024*1024) );
	} else if (value > 1024*1024 ) { // megs
		Com_sprintf( buf, bufsize, "%d", value / (1024*1024) );
		Com_sprintf( buf+strlen(buf), bufsize-strlen(buf), ".%02d MB", 
			(value % (1024*1024))*100 / (1024*1024) );
	} else if (value > 1024 ) { // kilos
		Com_sprintf( buf, bufsize, "%d KB", value / 1024 );
	} else { // bytes
		Com_sprintf( buf, bufsize, "%d bytes", value );
	}
}

// Assumes time is in msec
static void UI_PrintTime ( char *buf, int bufsize, int time ) {
	time /= 1000;  // change to seconds

	if (time > 3600) { // in the hours range
		Com_sprintf( buf, bufsize, "%d hr %2d min", time / 3600, (time % 3600) / 60 );
	} else if (time > 60) { // mins
		Com_sprintf( buf, bufsize, "%2d min %2d sec", time / 60, time % 60 );
	} else  { // secs
		Com_sprintf( buf, bufsize, "%2d sec", time );
	}
}

void Text_PaintCenter(float x, float y, float scale, vec4_t color, const char *text, float adjust, int iMenuFont) {
	char fitted[1024];
	int len;
	float width = 2.0f * (x < SCREEN_WIDTH - x ? x : SCREEN_WIDTH - x) - 40.0f;
	UI_FitMenuLine(text, fitted, sizeof(fitted), width, scale, iMenuFont);
	len = Text_Width(fitted, scale, iMenuFont);
	Text_Paint(x - len / 2, y, scale, color, fitted, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE, iMenuFont);
}


static void UI_DisplayDownloadInfo( const char *downloadName, float centerPoint, float yStart, float scale, int iMenuFont) {
	char sDownLoading[256];
	char sEstimatedTimeLeft[256];
	char sTransferRate[256];
	char sOf[20];
	char sCopied[256];
	char sSec[20];
	//
	int downloadSize, downloadCount, downloadTime;
	char dlSizeBuf[64], totalSizeBuf[64], xferRateBuf[64], dlTimeBuf[64];
	int xferRate;
	int leftWidth;
	const char *s;

	vec4_t colorLtGreyAlpha = {0, 0, 0, .5};

	UI_FillRect( 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, colorLtGreyAlpha );

	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 0);	// "Downloading:"
	Q_strncpyz( sDownLoading, s?s:"", sizeof(sDownLoading) );	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 1);	// "Estimated time left:"
	Q_strncpyz( sEstimatedTimeLeft, s?s:"", sizeof(sEstimatedTimeLeft) );	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 2);	// "Transfer rate:"
	Q_strncpyz( sTransferRate, s?s:"", sizeof(sTransferRate) );	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 3);	// "of"
	Q_strncpyz( sOf, s?s:"", sizeof(sOf) );	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 4);	// "copied"
	Q_strncpyz( sCopied, s?s:"", sizeof(sCopied) );	s = GetCRDelineatedString("MENUS","DOWNLOAD_STUFF", 5);	// "sec."
	Q_strncpyz( sSec, s?s:"", sizeof(sSec) );
	downloadSize = trap_Cvar_VariableValue( "cl_downloadSize" );
	downloadCount = trap_Cvar_VariableValue( "cl_downloadCount" );
	downloadTime = trap_Cvar_VariableValue( "cl_downloadTime" );

	leftWidth = 320;

	UI_SetColor(colorWhite);

	Text_PaintCenter(centerPoint, yStart + 112, scale, colorWhite, sDownLoading, 0, iMenuFont);
	Text_PaintCenter(centerPoint, yStart + 192, scale, colorWhite, sEstimatedTimeLeft, 0, iMenuFont);
	Text_PaintCenter(centerPoint, yStart + 248, scale, colorWhite, sTransferRate, 0, iMenuFont);

	if (downloadSize > 0) {
		s = va( "%s (%d%%)", downloadName, downloadCount * 100 / downloadSize );
	} else {
		s = downloadName;
	}

	Text_PaintCenter(centerPoint, yStart+136, scale, colorWhite, s, 0, iMenuFont);

	UI_ReadableSize( dlSizeBuf,		sizeof dlSizeBuf,		downloadCount );
	UI_ReadableSize( totalSizeBuf,	sizeof totalSizeBuf,	downloadSize );

	if (downloadCount < 4096 || !downloadTime) {
		Text_PaintCenter(leftWidth, yStart+216, scale, colorWhite, OBP_LocalText("OBP_RUNTIME_ESTIMATING_2B320F111B", "estimating"), 0, iMenuFont);
		Text_PaintCenter(leftWidth, yStart+160, scale, colorWhite, va("(%s %s %s %s)", dlSizeBuf, sOf, totalSizeBuf, sCopied), 0, iMenuFont);
	} else {
		if ((uiInfo.uiDC.realTime - downloadTime) / 1000) {
			xferRate = downloadCount / ((uiInfo.uiDC.realTime - downloadTime) / 1000);
		} else {
			xferRate = 0;
		}
		UI_ReadableSize( xferRateBuf, sizeof xferRateBuf, xferRate );

		// Extrapolate estimated completion time
		if (downloadSize && xferRate) {
			int n = downloadSize / xferRate; // estimated time for entire d/l in secs

			// We do it in K (/1024) because we'd overflow around 4MB
			UI_PrintTime ( dlTimeBuf, sizeof dlTimeBuf, 
				(n - (((downloadCount/1024) * n) / (downloadSize/1024))) * 1000);

			Text_PaintCenter(leftWidth, yStart+216, scale, colorWhite, dlTimeBuf, 0, iMenuFont);
			Text_PaintCenter(leftWidth, yStart+160, scale, colorWhite, va("(%s %s %s %s)", dlSizeBuf, sOf, totalSizeBuf, sCopied), 0, iMenuFont);
		} else {
			Text_PaintCenter(leftWidth, yStart+216, scale, colorWhite, OBP_LocalText("OBP_RUNTIME_ESTIMATING_2B320F111B", "estimating"), 0, iMenuFont);
			if (downloadSize) {
				Text_PaintCenter(leftWidth, yStart+160, scale, colorWhite, va("(%s %s %s %s)", dlSizeBuf, sOf, totalSizeBuf, sCopied), 0, iMenuFont);
			} else {
				Text_PaintCenter(leftWidth, yStart+160, scale, colorWhite, va("(%s %s)", dlSizeBuf, sCopied), 0, iMenuFont);
			}
		}

		if (xferRate) {
			Text_PaintCenter(leftWidth, yStart+272, scale, colorWhite, va("%s/%s", xferRateBuf,sSec), 0, iMenuFont);
		}
	}
}

/*
========================
UI_DrawConnectScreen

This will also be overlaid on the cgame info screen during loading
to prevent it from blinking away too rapidly on local or lan games.
========================
*/
void UI_DrawConnectScreen( qboolean overlay ) {
	const char *s;
	uiClientState_t	cstate;
	char			info[MAX_INFO_VALUE];
	char text[256];
	float centerPoint, yStart, scale;

	char sStringEdTemp[256];

	menuDef_t *menu = Menus_FindByName("Connect");


	if ( !overlay && menu ) {
		Menu_Paint(menu, qtrue);
	}

	if (!overlay) {
		centerPoint = 320;
		yStart = 130;
		scale = OBP_UI_CONTROL_SCALE;	// -ste
	} else {
		centerPoint = 320;
		yStart = 32;
		scale = OBP_UI_CONTROL_SCALE;	// -ste
		return;
	}

	// see what information we should display
	trap_GetClientState( &cstate );


	info[0] = '\0';
	if( trap_GetConfigString( CS_SERVERINFO, info, sizeof(info) ) ) {
		const char *map = Info_ValueForKey(info, "mapname");
		if (map[0]) Text_PaintCenter(centerPoint, yStart, OBP_UI_TITLE_SCALE, colorWhite,
			OBP_LoadingMapName(map, NULL), ITEM_TEXTSTYLE_SHADOWED, FONT_SMALL2);
	}

	if (!Q_stricmp(cstate.servername,"localhost")) {
		trap_SP_GetStringTextString("MENUS_STARTING_UP", sStringEdTemp, sizeof(sStringEdTemp));
		Text_PaintCenter(centerPoint, yStart + 48, scale, colorWhite, sStringEdTemp, ITEM_TEXTSTYLE_SHADOWEDMORE, FONT_SMALL2);
	} else {
		trap_SP_GetStringTextString("MENUS_CONNECTING_TO", sStringEdTemp, sizeof(sStringEdTemp));
		Q_strncpyz( text, va(/*"Connecting to %s"*/sStringEdTemp, cstate.servername), sizeof(text) );		Text_PaintCenter(centerPoint, yStart + 48, scale, colorWhite,text , ITEM_TEXTSTYLE_SHADOWEDMORE, FONT_SMALL2);
	}

	//UI_DrawProportionalString( 320, 96, "Press Esc to abort", UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW, menu_text_color );

	// display global MOTD at bottom
	Text_PaintCenter(centerPoint, 425, OBP_UI_DESCRIPTION_SCALE, colorWhite, Info_ValueForKey( cstate.updateInfoString, "motd" ), 0, FONT_SMALL2);
	// print any server info (server full, bad version, etc)
	if ( cstate.connState < CA_CONNECTED ) {
		Text_PaintCenter(centerPoint, yStart + 176, scale, colorWhite, cstate.messageString, 0, FONT_SMALL2);
	}

	if ( lastConnState > cstate.connState ) {
		lastLoadingText[0] = '\0';
	}
	lastConnState = cstate.connState;

	switch ( cstate.connState ) {
	case CA_CONNECTING:
		{
			trap_SP_GetStringTextString("MENUS_AWAITING_CONNECTION", sStringEdTemp, sizeof(sStringEdTemp));
			s = va(/*"Awaiting connection...%i"*/sStringEdTemp, cstate.connectPacketCount);
		}
		break;
	case CA_CHALLENGING:
		{
			trap_SP_GetStringTextString("MENUS_AWAITING_CHALLENGE", sStringEdTemp, sizeof(sStringEdTemp));
			s = va(/*"Awaiting challenge...%i"*/sStringEdTemp, cstate.connectPacketCount);
		}
		break;
	case CA_CONNECTED: {
		char downloadName[MAX_INFO_VALUE];

			trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof(downloadName) );
			if (*downloadName) {
				UI_DisplayDownloadInfo( downloadName, centerPoint, yStart, scale, FONT_SMALL2 );
				return;
			}
		}
		trap_SP_GetStringTextString("MENUS_AWAITING_GAMESTATE", sStringEdTemp, sizeof(sStringEdTemp));
		s = /*"Awaiting gamestate..."*/sStringEdTemp;
		break;
	case CA_LOADING:
		return;
	case CA_PRIMED:
		return;
	default:
		return;
	}

	if (Q_stricmp(cstate.servername,"localhost")) {
		Text_PaintCenter(centerPoint, yStart + 80, scale, colorWhite, s, 0, FONT_SMALL2);
	}
	// password required / connection rejected information goes here
}


/*
================
cvars
================
*/

typedef struct {
	vmCvar_t	*vmCvar;
	char		*cvarName;
	char		*defaultString;
	int			cvarFlags;
} cvarTable_t;

vmCvar_t	ui_ffa_fraglimit;
vmCvar_t	ui_ffa_timelimit;

vmCvar_t	ui_selectedModelIndex;
vmCvar_t	ui_char_model;
vmCvar_t	ui_char_skin_head;
vmCvar_t	ui_char_skin_torso;
vmCvar_t	ui_char_skin_legs;

vmCvar_t	ui_saber_type;
vmCvar_t	ui_saber;
vmCvar_t	ui_saber2;
vmCvar_t	ui_saber_color;
vmCvar_t	ui_saber2_color;

vmCvar_t	ui_team_fraglimit;
vmCvar_t	ui_team_timelimit;
vmCvar_t	ui_team_friendly;

vmCvar_t	ui_ctf_capturelimit;
vmCvar_t	ui_ctf_timelimit;
vmCvar_t	ui_ctf_friendly;

vmCvar_t	ui_arenasFile;
vmCvar_t	ui_botsFile;
vmCvar_t	ui_spSkill;

//[TABBot]
vmCvar_t	ui_bottype;
vmCvar_t	ui_botList;
//[TABBot]

vmCvar_t	ui_browserMaster;
vmCvar_t	ui_browserGameType;
vmCvar_t	ui_browserSortKey;
vmCvar_t	ui_browserShowFull;
vmCvar_t	ui_browserShowEmpty;

vmCvar_t	ui_drawCrosshair;
vmCvar_t	ui_drawCrosshairNames;
vmCvar_t	ui_marks;

vmCvar_t	ui_redteam;
vmCvar_t	ui_redteam1;
vmCvar_t	ui_redteam2;
vmCvar_t	ui_redteam3;
vmCvar_t	ui_redteam4;
vmCvar_t	ui_redteam5;
vmCvar_t	ui_redteam6;
vmCvar_t	ui_redteam7;
vmCvar_t	ui_redteam8;
vmCvar_t	ui_redteam9;
vmCvar_t	ui_redteam10;
vmCvar_t	ui_redteam11;
vmCvar_t	ui_redteam12;
vmCvar_t	ui_redteam13;
vmCvar_t	ui_redteam14;
vmCvar_t	ui_redteam15;
vmCvar_t	ui_redteam16;
vmCvar_t	ui_redteam17;
vmCvar_t	ui_redteam18;
vmCvar_t	ui_redteam19;
vmCvar_t	ui_redteam20;
vmCvar_t	ui_redteam21;
vmCvar_t	ui_redteam22;
vmCvar_t	ui_redteam23;
vmCvar_t	ui_redteam24;
vmCvar_t	ui_redteam25;
vmCvar_t	ui_redteam26;
vmCvar_t	ui_redteam27;
vmCvar_t	ui_redteam28;
vmCvar_t	ui_redteam29;
vmCvar_t	ui_redteam30;
vmCvar_t	ui_redteam31;
vmCvar_t	ui_redteam32;
vmCvar_t	ui_blueteam;
vmCvar_t	ui_blueteam1;
vmCvar_t	ui_blueteam2;
vmCvar_t	ui_blueteam3;
vmCvar_t	ui_blueteam4;
vmCvar_t	ui_blueteam5;
vmCvar_t	ui_blueteam6;
vmCvar_t	ui_blueteam7;
vmCvar_t	ui_blueteam8;
vmCvar_t	ui_blueteam9;
vmCvar_t	ui_blueteam10;
vmCvar_t	ui_blueteam11;
vmCvar_t	ui_blueteam12;
vmCvar_t	ui_blueteam13;
vmCvar_t	ui_blueteam14;
vmCvar_t	ui_blueteam15;
vmCvar_t	ui_blueteam16;
vmCvar_t	ui_blueteam17;
vmCvar_t	ui_blueteam18;
vmCvar_t	ui_blueteam19;
vmCvar_t	ui_blueteam20;
vmCvar_t	ui_blueteam21;
vmCvar_t	ui_blueteam22;
vmCvar_t	ui_blueteam23;
vmCvar_t	ui_blueteam24;
vmCvar_t	ui_blueteam25;
vmCvar_t	ui_blueteam26;
vmCvar_t	ui_blueteam27;
vmCvar_t	ui_blueteam28;
vmCvar_t	ui_blueteam29;
vmCvar_t	ui_blueteam30;
vmCvar_t	ui_blueteam31;
vmCvar_t	ui_blueteam32;
vmCvar_t	ui_teamName;
vmCvar_t	ui_dedicated;
vmCvar_t	ui_gameType;
vmCvar_t	ui_netGameType;
vmCvar_t	ui_actualNetGameType;
vmCvar_t	ui_joinGameType;
vmCvar_t	ui_netSource;
vmCvar_t	ui_serverFilterType;
vmCvar_t	ui_opponentName;
vmCvar_t	ui_menuFiles;
vmCvar_t	ui_currentMap;
vmCvar_t	ui_currentNetMap;
vmCvar_t	ui_mapIndex;
vmCvar_t	ui_currentOpponent;
vmCvar_t	ui_selectedPlayer;
vmCvar_t	ui_selectedPlayerName;
vmCvar_t	ui_lastServerRefresh_0;
vmCvar_t	ui_lastServerRefresh_1;
vmCvar_t	ui_lastServerRefresh_2;
vmCvar_t	ui_lastServerRefresh_3;
vmCvar_t	ui_singlePlayerActive;
vmCvar_t	ui_scoreAccuracy;
vmCvar_t	ui_scoreImpressives;
vmCvar_t	ui_scoreExcellents;
vmCvar_t	ui_scoreCaptures;
vmCvar_t	ui_scoreDefends;
vmCvar_t	ui_scoreAssists;
vmCvar_t	ui_scoreGauntlets;
vmCvar_t	ui_scoreScore;
vmCvar_t	ui_scorePerfect;
vmCvar_t	ui_scoreTeam;
vmCvar_t	ui_scoreBase;
vmCvar_t	ui_scoreTimeBonus;
vmCvar_t	ui_scoreSkillBonus;
vmCvar_t	ui_scoreShutoutBonus;
vmCvar_t	ui_scoreTime;
vmCvar_t	ui_captureLimit;
vmCvar_t	ui_fragLimit;
vmCvar_t	ui_findPlayer;
vmCvar_t	ui_hudFiles;
vmCvar_t	ui_recordSPDemo;
vmCvar_t	ui_realCaptureLimit;
vmCvar_t	ui_realWarmUp;
vmCvar_t	ui_serverStatusTimeOut;
vmCvar_t	se_language;

vmCvar_t	ui_bypassMainMenuLoad;
vmCvar_t	ui_botRosterPage;

//[SIEGECVARFIX]
vmCvar_t    ui_siegeInfo;
char 		*ui_siegeStruct[1024];
//[/SIEGECVARFIX]

//[RGBSabers]
vmCvar_t	ui_sab1_r;
vmCvar_t	ui_sab1_g;
vmCvar_t	ui_sab1_b;
vmCvar_t	ui_sab2_r;
vmCvar_t	ui_sab2_g;
vmCvar_t	ui_sab2_b;
//[/RGBSabers]


// bk001129 - made static to avoid aliasing
static cvarTable_t		cvarTable[] = {
	{ &ui_ffa_fraglimit, "ui_ffa_fraglimit", "50", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_ffa_timelimit, "ui_ffa_timelimit", "30", CVAR_ARCHIVE|CVAR_INTERNAL },

	{ &ui_selectedModelIndex, "ui_selectedModelIndex", "16", CVAR_ARCHIVE|CVAR_INTERNAL },

	{ &ui_char_model,			"ui_char_model",		"jedi_tf",CVAR_ROM|CVAR_INTERNAL},
	{ &ui_char_skin_head,		"ui_char_skin_head",	"head_a1",CVAR_ROM|CVAR_INTERNAL},
	{ &ui_char_skin_torso,		"ui_char_skin_torso",	"torso_a1",CVAR_ROM|CVAR_INTERNAL}, 
	{ &ui_char_skin_legs,		"ui_char_skin_legs",	"lower_a1",CVAR_ROM|CVAR_INTERNAL}, 

	{ &ui_char_anim,			"ui_char_anim",			"BOTH_WALK1",CVAR_ROM|CVAR_INTERNAL}, 

	{ &ui_saber_type,			"ui_saber_type",		"single",CVAR_ROM|CVAR_INTERNAL},
	{ &ui_saber,				"ui_saber",				"single_1",CVAR_ROM|CVAR_INTERNAL}, 
	{ &ui_saber2,				"ui_saber2",			"none",CVAR_ROM|CVAR_INTERNAL}, 
	{ &ui_saber_color,			"ui_saber_color",		"yellow",CVAR_ROM|CVAR_INTERNAL},
	{ &ui_saber2_color,			"ui_saber2_color",		"yellow",CVAR_ROM|CVAR_INTERNAL},

	{ &ui_char_color_red,		"ui_char_color_red",	"255", CVAR_ROM|CVAR_INTERNAL}, 
	{ &ui_char_color_green,		"ui_char_color_green",	"255", CVAR_ROM|CVAR_INTERNAL}, 
	{ &ui_char_color_blue,		"ui_char_color_blue",	"255", CVAR_ROM|CVAR_INTERNAL}, 

	{ &ui_PrecacheModels,		"ui_PrecacheModels",	"0", CVAR_ARCHIVE}, 

	{ &ui_team_fraglimit, "ui_team_fraglimit", "50", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_team_timelimit, "ui_team_timelimit", "30", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_team_friendly, "ui_team_friendly",  "1", CVAR_ARCHIVE|CVAR_INTERNAL },

	{ &ui_ctf_capturelimit, "ui_ctf_capturelimit", "10", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_ctf_timelimit, "ui_ctf_timelimit", "30", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_ctf_friendly, "ui_ctf_friendly",  "0", CVAR_ARCHIVE|CVAR_INTERNAL },

	{ &ui_botsFile, "g_botsFile", "", CVAR_INIT|CVAR_ROM },
	{ &ui_spSkill, "g_spSkill", "2", CVAR_ARCHIVE|CVAR_INTERNAL },

	//[TABBot]
	{ &ui_bottype, "ui_bottype", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_botList, "ui_botList", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	//[TABBot]

	{ &ui_browserMaster, "ui_browserMaster", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_browserGameType, "ui_browserGameType", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_browserSortKey, "ui_browserSortKey", "4", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_browserShowFull, "ui_browserShowFull", "1", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_browserShowEmpty, "ui_browserShowEmpty", "1", CVAR_ARCHIVE|CVAR_INTERNAL },

	{ &ui_drawCrosshair, "cg_drawCrosshair", "1", CVAR_ARCHIVE },
	{ &ui_drawCrosshairNames, "cg_drawCrosshairNames", "1", CVAR_ARCHIVE },
	{ &ui_marks, "cg_marks", "1", CVAR_ARCHIVE },

	{ &ui_debug, "ui_debug", "0", CVAR_TEMP|CVAR_INTERNAL },
	{ &ui_initialized, "ui_initialized", "0", CVAR_TEMP|CVAR_INTERNAL },
	//{ &ui_teamName, "ui_teamName", "Empire", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_opponentName, "ui_opponentName", "Rebellion", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_rankChange, "ui_rankChange", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_loadoutReset, "ui_loadoutReset", "0", CVAR_INTERNAL },
	{ NULL, "ui_campaignCheckpointProfile", "0", CVAR_INTERNAL },
	{ NULL, "ui_campaignCheckpointReset", "0", CVAR_INTERNAL },
	{ &ui_freeSaber, "ui_freeSaber", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_forcePowerDisable, "ui_forcePowerDisable", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_redteam, "ui_redteam", "Empire", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam, "ui_blueteam", "Rebellion", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_dedicated, "ui_dedicated", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_gameType, "ui_gametype", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_joinGameType, "ui_joinGametype", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_netGameType, "ui_netGametype", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_actualNetGameType, "ui_actualNetGametype", "1", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_redteam1, "ui_redteam1", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART }, //rww - these used to all default to 0 (closed).. I changed them to 1 (human)
	{ &ui_redteam2, "ui_redteam2", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam3, "ui_redteam3", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam4, "ui_redteam4", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam5, "ui_redteam5", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam6, "ui_redteam6", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam7, "ui_redteam7", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam8, "ui_redteam8", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam9, "ui_redteam9", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam10, "ui_redteam10", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam11, "ui_redteam11", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam12, "ui_redteam12", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam13, "ui_redteam13", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam14, "ui_redteam14", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam15, "ui_redteam15", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam16, "ui_redteam16", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam17, "ui_redteam17", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam18, "ui_redteam18", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam19, "ui_redteam19", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam20, "ui_redteam20", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam21, "ui_redteam21", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam22, "ui_redteam22", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam23, "ui_redteam23", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam24, "ui_redteam24", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam25, "ui_redteam25", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam26, "ui_redteam26", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam27, "ui_redteam27", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam28, "ui_redteam28", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam29, "ui_redteam29", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam30, "ui_redteam30", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam31, "ui_redteam31", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_redteam32, "ui_redteam32", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam1, "ui_blueteam1", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam2, "ui_blueteam2", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam3, "ui_blueteam3", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam4, "ui_blueteam4", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam5, "ui_blueteam5", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam6, "ui_blueteam6", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam7, "ui_blueteam7", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam8, "ui_blueteam8", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam9, "ui_blueteam9", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam10, "ui_blueteam10", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam11, "ui_blueteam11", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam12, "ui_blueteam12", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam13, "ui_blueteam13", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam14, "ui_blueteam14", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam15, "ui_blueteam15", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam16, "ui_blueteam16", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam17, "ui_blueteam17", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam18, "ui_blueteam18", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam19, "ui_blueteam19", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam20, "ui_blueteam20", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam21, "ui_blueteam21", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam22, "ui_blueteam22", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam23, "ui_blueteam23", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam24, "ui_blueteam24", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam25, "ui_blueteam25", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam26, "ui_blueteam26", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam27, "ui_blueteam27", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam28, "ui_blueteam28", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam29, "ui_blueteam29", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam30, "ui_blueteam30", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam31, "ui_blueteam31", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_blueteam32, "ui_blueteam32", "1", CVAR_ARCHIVE|CVAR_INTERNAL|CVAR_NORESTART },
	{ &ui_netSource, "ui_netSource", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_serverFilterType, "ui_serverFilterType", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_menuFiles, "ui_menuFilesMP", "ui/jampmenus.txt", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_currentMap, "ui_currentMap", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_currentNetMap, "ui_currentNetMap", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_mapIndex, "ui_mapIndex", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_currentOpponent, "ui_currentOpponent", "0", CVAR_ARCHIVE|CVAR_INTERNAL },
	{ &ui_selectedPlayer, "cg_selectedPlayer", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_selectedPlayerName, "cg_selectedPlayerName", "", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_lastServerRefresh_0, "ui_lastServerRefresh_0", "", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_lastServerRefresh_1, "ui_lastServerRefresh_1", "", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_lastServerRefresh_2, "ui_lastServerRefresh_2", "", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_lastServerRefresh_3, "ui_lastServerRefresh_3", "", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_singlePlayerActive, "ui_singlePlayerActive", "0", CVAR_INTERNAL},
	{ &ui_scoreAccuracy, "ui_scoreAccuracy", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreImpressives, "ui_scoreImpressives", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreExcellents, "ui_scoreExcellents", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreCaptures, "ui_scoreCaptures", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreDefends, "ui_scoreDefends", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreAssists, "ui_scoreAssists", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreGauntlets, "ui_scoreGauntlets", "0",CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreScore, "ui_scoreScore", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scorePerfect, "ui_scorePerfect", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreTeam, "ui_scoreTeam", "0 to 0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreBase, "ui_scoreBase", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreTime, "ui_scoreTime", "00:00", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreTimeBonus, "ui_scoreTimeBonus", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreSkillBonus, "ui_scoreSkillBonus", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_scoreShutoutBonus, "ui_scoreShutoutBonus", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_fragLimit, "ui_fragLimit", "10", CVAR_INTERNAL},
	{ &ui_captureLimit, "ui_captureLimit", "5", CVAR_INTERNAL},
	{ &ui_findPlayer, "ui_findPlayer", "Kyle", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_recordSPDemo, "ui_recordSPDemo", "0", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &ui_realWarmUp, "g_warmup", "20", CVAR_ARCHIVE},
	{ &ui_realCaptureLimit, "capturelimit", "10", CVAR_SERVERINFO | CVAR_ARCHIVE| CVAR_NORESTART},
	{ &ui_serverStatusTimeOut, "ui_serverStatusTimeOut", "7000", CVAR_ARCHIVE|CVAR_INTERNAL},
	{ &se_language, "se_language","english", CVAR_ARCHIVE | CVAR_NORESTART},	//text (string ed)

	{ &ui_bypassMainMenuLoad, "ui_bypassMainMenuLoad", "0", CVAR_INTERNAL },
	{ &ui_botRosterPage, "ui_botRosterPage", "1", CVAR_ARCHIVE|CVAR_INTERNAL },
//[RGBSabers]
	{ &ui_sab1_r,			"ui_sab1_r", "255", CVAR_INTERNAL},
	{ &ui_sab1_g,			"ui_sab1_g", "255", CVAR_INTERNAL},
	{ &ui_sab1_b,			"ui_sab1_b", "255", CVAR_INTERNAL},
	{ &ui_sab2_r,			"ui_sab2_r", "255", CVAR_INTERNAL},
	{ &ui_sab2_g,			"ui_sab2_g", "255", CVAR_INTERNAL},
	{ &ui_sab2_b,			"ui_sab2_b", "255", CVAR_INTERNAL},
//[/RGBSabers]
};

// bk001129 - made static to avoid aliasing
static int		cvarTableSize = sizeof(cvarTable) / sizeof(cvarTable[0]);


/*
=================
UI_RegisterCvars
=================
*/
void UI_RegisterCvars( void ) {
	int			i;
	cvarTable_t	*cv;

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName, cv->defaultString, cv->cvarFlags );
	}
	trap_Cvar_Register(NULL, "ui_armyPreset", "", CVAR_ARCHIVE | CVAR_INTERNAL | CVAR_NORESTART);
	for (i = 33; i <= PLAYERS_PER_TEAM; ++i) {
		trap_Cvar_Register(NULL, va("ui_blueteam%d", (int)i), "1", CVAR_ARCHIVE | CVAR_INTERNAL | CVAR_NORESTART);
		trap_Cvar_Register(NULL, va("ui_redteam%d", (int)i), "1", CVAR_ARCHIVE | CVAR_INTERNAL | CVAR_NORESTART);
	}
}

/*
=================
UI_UpdateCvars
=================
*/
void UI_UpdateCvars( void ) {
	int			i;
	cvarTable_t	*cv;

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		// Named-only cvars register without a VM mirror (for example checkpoint flags).
		// Cvar_Update requires a mirror; these are read and written by name instead.
		if ( cv->vmCvar ) {
			trap_Cvar_Update( cv->vmCvar );
		}
	}
}


/*
=================
ArenaServers_StopRefresh
=================
*/
static void UI_StopServerRefresh( void )
{
	int count;

	if (!uiInfo.serverStatus.refreshActive) {
		// not currently refreshing
		return;
	}
	uiInfo.serverStatus.refreshActive = qfalse;
	Com_Printf("%d servers listed in browser with %d players.\n",
					uiInfo.serverStatus.numDisplayServers,
					uiInfo.serverStatus.numPlayersOnServers);
	count = trap_LAN_GetServerCount(ui_netSource.integer);
	if (count - uiInfo.serverStatus.numDisplayServers > 0) {
		Com_Printf("%d servers not listed due to filters, packet loss, or pings higher than %d\n",
						count - uiInfo.serverStatus.numDisplayServers,
						(int) trap_Cvar_VariableValue("cl_maxPing"));
	}

}


/*
=================
UI_DoServerRefresh
=================
*/
static void UI_DoServerRefresh( void )
{
	qboolean wait = qfalse;

	if (!uiInfo.serverStatus.refreshActive) {
		return;
	}
	if (ui_netSource.integer != AS_FAVORITES) {
		if (ui_netSource.integer == AS_LOCAL) {
			if (!trap_LAN_GetServerCount(ui_netSource.integer)) {
				wait = qtrue;
			}
		} else {
			if (trap_LAN_GetServerCount(ui_netSource.integer) < 0) {
				wait = qtrue;
			}
		}
	}

	if (uiInfo.uiDC.realTime < uiInfo.serverStatus.refreshtime) {
		if (wait) {
			return;
		}
	}

	// if still trying to retrieve pings
	if (trap_LAN_UpdateVisiblePings(ui_netSource.integer)) {
		uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;
	} else if (!wait) {
		// get the last servers in the list
		UI_BuildServerDisplayList(2);
		// stop the refresh
		UI_StopServerRefresh();
	}
	//
	UI_BuildServerDisplayList(qfalse);
}

/*
=================
UI_StartServerRefresh
=================
*/
static void UI_StartServerRefresh(qboolean full)
{
	int		i;
	char	*ptr;

	qtime_t q;
	trap_RealTime(&q);
 	trap_Cvar_Set( va("ui_lastServerRefresh_%i", ui_netSource.integer), va("%s-%i, %i @ %i:%2i", GetMonthAbbrevString(q.tm_mon),q.tm_mday, 1900+q.tm_year,q.tm_hour,q.tm_min));

	if (!full) {
		UI_UpdatePendingPings();
		return;
	}

	uiInfo.serverStatus.refreshActive = qtrue;
	uiInfo.serverStatus.nextDisplayRefresh = uiInfo.uiDC.realTime + 1000;
	// clear number of displayed servers
	uiInfo.serverStatus.numDisplayServers = 0;
	uiInfo.serverStatus.numPlayersOnServers = 0;
	// mark all servers as visible so we store ping updates for them
	trap_LAN_MarkServerVisible(ui_netSource.integer, -1, qtrue);
	// reset all the pings
	trap_LAN_ResetPings(ui_netSource.integer);
	//
	if( ui_netSource.integer == AS_LOCAL ) {
		trap_Cmd_ExecuteText( EXEC_NOW, "localservers\n" );
		uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;
		return;
	}

	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 5000;
	if( ui_netSource.integer == AS_GLOBAL || ui_netSource.integer == AS_MPLAYER ) {
		if( ui_netSource.integer == AS_GLOBAL ) {
			i = 0;
		}
		else {
			i = 1;
		}

		ptr = UI_Cvar_VariableString("debug_protocol");
		if (strlen(ptr)) {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "globalservers %d %s full empty\n", i, ptr));
		}
		else {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "globalservers %d %d full empty\n", i, UI_ServerBrowserProtocol() ) );
		}
	}
}

//[DynamicMemory_Sabers]
void UI_AllocMem(void **ptr, int sze){
	*ptr = malloc(sze);
}
void UI_FreeMem(void *ptr){
	free(ptr);
}
void UI_ReaAllocMem(void** ptr, int sze, int count) {
	void* temp = realloc(*ptr, sze * count);
	if (temp == NULL) {
		// Handle memory allocation failure, if needed
		// You might log an error, exit the function, or return an error code
		// For now, you can leave *ptr as-is (memory is not freed in case of failure)
		return;
	}

	*ptr = temp;
}
//[/DynamicMemory_Sabers]
